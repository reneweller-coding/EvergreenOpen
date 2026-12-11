/**
 * @file FigureMesh.h
 * @brief The pieces the golfers' bodies, clothes and headwear are built from: a builder of skinned triangles (one to
 *        four bones per vertex, a colour, a kind for the shader, an outline factor), smooth surfaces from grids of
 *        vertices, lofts of rings, ellipsoids, tubes along a limb, shells over the head's ball.
 * @author Rene Weller
 */
#pragma once

#include "FigureBody.h"
#include "MathUtil.h"

#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace evergreen
{

namespace fig
{


/** @brief Up to four bones and their weights. */
struct WeightS
{
    int   m_b[4] = { 0, 0, 0, 0 };              ///< the bones
    float m_w[4] = { 1.0f, 0.0f, 0.0f, 0.0f };  ///< their weights (summing to 1)
};

/** @return all on one bone */
inline WeightS w1( int a )
{
    WeightS r;
    r.m_b[0] = a;
    return r;
}

/** @return a blend of two bones (t: the second's share) */
inline WeightS w2( int a, int b, float t )
{
    t = clampf( t, 0.0f, 1.0f );
    WeightS r;
    r.m_b[0] = a, r.m_b[1] = b;
    r.m_w[0] = 1.0f - t, r.m_w[1] = t;
    return r;
}

/** @return a blend of three bones (weights normalized) */
inline WeightS w3( int a, int b, int c, float wa, float wb, float wc )
{
    const float s = std::max( wa + wb + wc, 1e-6f );
    WeightS     r;
    r.m_b[0] = a, r.m_b[1] = b, r.m_b[2] = c;
    r.m_w[0] = wa / s, r.m_w[1] = wb / s, r.m_w[2] = wc / s;
    return r;
}

/** @brief What the shader does with a vertex (its first texture coordinate). */
enum KindE : int
{
    PLAIN = 0,   ///< the vertex colour
    TOP = 1,     ///< the top's pattern (by height)
    FACE = 2,    ///< the head's skin: the painted face
    HAIR = 3,    ///< hair: strands and a sheen
    SLEEVE = 4,  ///< the top's pattern on a sleeve (across the arm)
    SOCK = 5     ///< socks with rings
};

/** @brief A vertex before its normal is known. */
struct VtxS
{
    Vector3 m_p{};             ///< position (rest space)
    WeightS m_w;               ///< bones
    Color   m_c = WHITE;       ///< colour
    float   m_kind = 0.0f;     ///< KindE
    float   m_line = 1.0f;     ///< the outline's width factor
};

/** @brief Collects skinned triangles. */
class SkinMeshBuilder
{
public:
    /**
     * @brief Adds a grid of vertices as a smooth surface: normals from the faces round each vertex, turned outwards
     *        (away from each row's middle), poles (rows that shrink to a point) given one normal.
     * @param[in] g          rows * cols vertices, row by row
     * @param[in] rows       rows (along the surface)
     * @param[in] cols       columns (round it)
     * @param[in] wrap       the last column joins the first
     * @param[in] twoSided   also the back (a thin cloth seen from both sides)
     */
    void surface( const std::vector<VtxS> &g, int rows, int cols, bool wrap, bool twoSided = false )
    {
        if ( rows < 2 || cols < 2 ) return;
        std::vector<Vector3> n( g.size(), Vector3{ 0, 0, 0 } );
        std::vector<Vector3> mid( rows, Vector3{ 0, 0, 0 } );
        for ( int r = 0; r < rows; ++r )
        {
            for ( int c = 0; c < cols; ++c ) mid[r] = mid[r] + g[r * cols + c].m_p;
            mid[r] = mid[r] * ( 1.0f / cols );
        }
        const int cEnd = wrap ? cols : cols - 1;
        // Which way round: the faces should point away from their rows' middles.
        float out = 0.0f;
        for ( int r = 0; r + 1 < rows; ++r )
            for ( int c = 0; c < cEnd; ++c )
            {
                const int     c1 = ( c + 1 ) % cols;
                const Vector3 a = g[r * cols + c].m_p, b = g[r * cols + c1].m_p, d = g[( r + 1 ) * cols + c1].m_p, e = g[( r + 1 ) * cols + c].m_p;
                const Vector3 fn = Vector3CrossProduct( b - a, d - a ) + Vector3CrossProduct( d - a, e - a );
                out += Vector3DotProduct( fn, ( a + b + d + e ) * 0.25f - ( mid[r] + mid[r + 1] ) * 0.5f );
            }
        const bool flip = out < 0.0f;
        auto       face = [&]( int i, int j, int k )
        {
            Vector3 fn = Vector3CrossProduct( g[j].m_p - g[i].m_p, g[k].m_p - g[i].m_p );
            if ( flip ) fn = fn * -1.0f;
            n[i] = n[i] + fn, n[j] = n[j] + fn, n[k] = n[k] + fn;
        };
        for ( int r = 0; r + 1 < rows; ++r )
            for ( int c = 0; c < cEnd; ++c )
            {
                const int c1 = ( c + 1 ) % cols;
                face( r * cols + c, r * cols + c1, ( r + 1 ) * cols + c1 );
                face( r * cols + c, ( r + 1 ) * cols + c1, ( r + 1 ) * cols + c );
            }
        // Poles: a row shrunk to a point shares one normal.
        for ( int r = 0; r < rows; ++r )
        {
            float spread = 0.0f;
            for ( int c = 0; c < cols; ++c ) spread = std::max( spread, Vector3Distance( g[r * cols + c].m_p, mid[r] ) );
            if ( spread > 1e-5f ) continue;
            Vector3 s = { 0, 0, 0 };
            for ( int c = 0; c < cols; ++c ) s = s + n[r * cols + c];
            for ( int c = 0; c < cols; ++c ) n[r * cols + c] = s;
        }
        for ( Vector3 &v : n ) v = Vector3Length( v ) > 1e-12f ? Vector3Normalize( v ) : Vector3{ 0, 1, 0 };
        auto tri = [&]( int i, int j, int k )
        {
            const Vector3 fn = Vector3CrossProduct( g[j].m_p - g[i].m_p, g[k].m_p - g[i].m_p );
            if ( Vector3Length( fn ) < 1e-12f ) return;
            if ( flip ) std::swap( j, k );
            add( g[i], n[i] ), add( g[j], n[j] ), add( g[k], n[k] );
            if ( twoSided )
            {
                const float in = -0.0015f;
                VtxS        a = g[i], b = g[j], c = g[k];
                a.m_p = a.m_p + n[i] * in, b.m_p = b.m_p + n[j] * in, c.m_p = c.m_p + n[k] * in;
                add( a, n[i] * -1.0f ), add( c, n[k] * -1.0f ), add( b, n[j] * -1.0f );
            }
        };
        for ( int r = 0; r + 1 < rows; ++r )
            for ( int c = 0; c < cEnd; ++c )
            {
                const int c1 = ( c + 1 ) % cols;
                tri( r * cols + c, r * cols + c1, ( r + 1 ) * cols + c1 );
                tri( r * cols + c, ( r + 1 ) * cols + c1, ( r + 1 ) * cols + c );
            }
    }

    /** @return the mesh, uploaded */
    Mesh build() const
    {
        Mesh mesh = {};
        mesh.vertexCount = static_cast<int>( m_pos.size() / 3 );
        mesh.triangleCount = mesh.vertexCount / 3;
        if ( mesh.vertexCount == 0 ) return mesh;
        auto copy = []( const auto &v )
        {
            using T = typename std::decay_t<decltype( v )>::value_type;
            T *p = static_cast<T *>( MemAlloc( static_cast<unsigned>( v.size() * sizeof( T ) ) ) );
            std::memcpy( p, v.data(), v.size() * sizeof( T ) );
            return p;
        };
        mesh.vertices = copy( m_pos );
        mesh.normals = copy( m_nrm );
        mesh.texcoords = copy( m_uv );
        mesh.colors = copy( m_col );
        mesh.boneIds = copy( m_ids );
        mesh.boneWeights = copy( m_wts );
        UploadMesh( &mesh, false );
        return mesh;
    }

    /** @return the triangles so far */
    int triangles() const { return static_cast<int>( m_pos.size() / 9 ); }

private:
    void add( const VtxS &v, Vector3 n )
    {
        m_pos.insert( m_pos.end(), { v.m_p.x, v.m_p.y, v.m_p.z } );
        m_nrm.insert( m_nrm.end(), { n.x, n.y, n.z } );
        m_uv.insert( m_uv.end(), { v.m_kind, v.m_line } );
        m_col.insert( m_col.end(), { v.m_c.r, v.m_c.g, v.m_c.b, v.m_c.a } );
        for ( int i = 0; i < 4; ++i )
        {
            m_ids.push_back( static_cast<unsigned char>( v.m_w.m_b[i] ) );
            m_wts.push_back( v.m_w.m_w[i] );
        }
    }

    std::vector<float>         m_pos, m_nrm, m_uv, m_wts;
    std::vector<unsigned char> m_col, m_ids;
};

/** @brief A ring of a loft: an ellipse (its lower half may have a radius of its own, for flat soles). */
struct RingS
{
    Vector3 m_c{};           ///< middle
    Vector3 m_x{ 1, 0, 0 };  ///< first axis (unit)
    Vector3 m_y{ 0, 1, 0 };  ///< second axis (unit)
    float   m_rx = 0.0f;     ///< radius along the first
    float   m_ry = 0.0f;     ///< ... along the second (its + side)
    float   m_ryLow = -1.0f; ///< ... along the second's - side (< 0: as m_ry)
    WeightS m_w;             ///< bones (unless the loft has a weight function)
    Color   m_col = WHITE;   ///< colour
    float   m_kind = 0.0f;   ///< KindE
    float   m_line = 1.0f;   ///< outline factor
};

using WeightFn = std::function<WeightS( Vector3 )>;

/** @brief Lofts rings into a closed tube (each ring round). */
inline void loft( SkinMeshBuilder &sb, const std::vector<RingS> &rings, int segs, const WeightFn &wf = nullptr, bool twoSided = false,
           float phase = 0.0f )
{
    std::vector<VtxS> g;
    g.reserve( rings.size() * segs );
    for ( const RingS &r : rings )
        for ( int j = 0; j < segs; ++j )
        {
            const float a = phase + 2.0f * Pi * j / segs;
            const float s = std::sin( a ), c = std::cos( a );
            const float ry = s < 0.0f && r.m_ryLow >= 0.0f ? r.m_ryLow : r.m_ry;
            VtxS        v;
            v.m_p = r.m_c + r.m_x * ( r.m_rx * c ) + r.m_y * ( ry * s );
            v.m_w = wf ? wf( v.m_p ) : r.m_w;
            v.m_c = r.m_col, v.m_kind = r.m_kind, v.m_line = r.m_line;
            g.push_back( v );
        }
    sb.surface( g, static_cast<int>( rings.size() ), segs, true, twoSided );
}

/** @brief An ellipsoid: semi-axes along three unit axes (the poles on the second). */
inline void ellipsoid( SkinMeshBuilder &sb, Vector3 c, Vector3 ax, Vector3 ay, Vector3 az, float rx, float ry, float rz, WeightS w, Color col,
                float kind, float line, int rings, int segs )
{
    std::vector<RingS> rs;
    for ( int i = 0; i <= rings; ++i )
    {
        const float th = Pi * i / rings;
        RingS       r;
        r.m_c = c + ay * ( ry * std::cos( th ) );
        r.m_x = ax, r.m_y = az;
        r.m_rx = rx * std::sin( th ), r.m_ry = rz * std::sin( th );
        r.m_w = w, r.m_col = col, r.m_kind = kind, r.m_line = line;
        rs.push_back( r );
    }
    loft( sb, rs, segs );
}

/** @brief Two unit axes across a direction. */
inline void across( Vector3 t, Vector3 &x, Vector3 &y )
{
    const Vector3 ref = std::fabs( t.z ) > 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 0, 0, 1 };
    x = Vector3Normalize( Vector3CrossProduct( t, ref ) );
    y = Vector3CrossProduct( t, x );
}

/** @brief A path of joints (a limb) with its length along. */
struct PathS
{
    std::vector<Vector3> m_p;   ///< the joints
    std::vector<float>   m_s;   ///< their distance along

    explicit PathS( std::vector<Vector3> p ) : m_p( std::move( p ) )
    {
        m_s.push_back( 0.0f );
        for ( size_t i = 1; i < m_p.size(); ++i ) m_s.push_back( m_s.back() + Vector3Distance( m_p[i - 1], m_p[i] ) );
    }
    float length() const { return m_s.back(); }
    /** @return the segment at a distance */
    int seg( float s ) const
    {
        int i = 0;
        while ( i + 2 < static_cast<int>( m_p.size() ) && s > m_s[i + 1] ) ++i;
        return i;
    }
    Vector3 at( float s ) const
    {
        const int i = seg( s );
        return m_p[i] + Vector3Normalize( m_p[i + 1] - m_p[i] ) * ( s - m_s[i] );
    }
    /** @return the direction (blended over the joints) */
    Vector3 dir( float s ) const
    {
        const int     i = seg( s );
        const Vector3 d = Vector3Normalize( m_p[i + 1] - m_p[i] );
        const float   blend = 0.03f;
        if ( i + 2 < static_cast<int>( m_p.size() ) && s > m_s[i + 1] - blend )
        {
            const Vector3 e = Vector3Normalize( m_p[i + 2] - m_p[i + 1] );
            return Vector3Normalize( Vector3Lerp( d, e, 0.5f * ( s - m_s[i + 1] + blend ) / blend ) );
        }
        if ( i > 0 && s < m_s[i] + blend )
        {
            const Vector3 e = Vector3Normalize( m_p[i] - m_p[i - 1] );
            return Vector3Normalize( Vector3Lerp( e, d, 0.5f + 0.5f * ( s - m_s[i] ) / blend ) );
        }
        return d;
    }
};

/** @brief How a tube ends. */
enum class EndE
{
    CAP,   ///< a round cap
    HEM,   ///< open, with a turned-in hem (cloth)
    OPEN   ///< open (inside something else)
};

/**
 * @brief A tube along a path from s0 to s1: its radius a function of the distance, round caps or hems at the ends.
 * @param[in,out] sb      the builder
 * @param[in]     path    the path
 * @param[in]     s0      start
 * @param[in]     s1      end
 * @param[in]     radius  the radius at a distance
 * @param[in]     weight  the bones at a distance
 * @param[in]     col     colour
 * @param[in]     kind    KindE
 * @param[in]     start   how it starts
 * @param[in]     end     how it ends
 * @param[in]     segs    segments round
 * @param[in]     line    outline factor
 */
inline void tube( SkinMeshBuilder &sb, const PathS &path, float s0, float s1, const std::function<float( float )> &radius,
           const std::function<WeightS( float )> &weight, Color col, float kind, EndE start, EndE end, int segs = 14, float line = 1.0f )
{
    std::vector<RingS> rs;
    auto ring = [&]( float s, Vector3 c, float r, Color cc = { 0, 0, 0, 0 } )
    {
        RingS rg;
        across( path.dir( s ), rg.m_x, rg.m_y );
        rg.m_c = c, rg.m_rx = rg.m_ry = r, rg.m_w = weight( s ), rg.m_col = cc.a ? cc : col, rg.m_kind = kind, rg.m_line = line;
        rs.push_back( rg );
    };
    const float hemT = 0.010f;
    if ( start == EndE::CAP )
        for ( int k = 0; k < 4; ++k )
        {
            const float a = 0.5f * Pi * k / 4, r = radius( s0 );
            ring( s0, path.at( s0 ) - path.dir( s0 ) * ( r * std::cos( a ) ), r * std::sin( a ) );
        }
    else if ( start == EndE::HEM )
    {
        const float r = radius( s0 );
        ring( s0, path.at( s0 + 0.025f ), r - hemT, scaleColor( col, 0.7f ) );
        ring( s0, path.at( s0 ), r - hemT, scaleColor( col, 0.8f ) );
    }
    const int n = std::max( 2, static_cast<int>( std::ceil( ( s1 - s0 ) / 0.04f ) ) );
    for ( int i = 0; i <= n; ++i )
    {
        const float s = s0 + ( s1 - s0 ) * i / n;
        ring( s, path.at( s ), radius( s ) );
    }
    if ( end == EndE::CAP )
        for ( int k = 3; k >= 0; --k )
        {
            const float a = 0.5f * Pi * k / 4, r = radius( s1 );
            ring( s1, path.at( s1 ) + path.dir( s1 ) * ( r * std::cos( a ) ), r * std::sin( a ) );
        }
    else if ( end == EndE::HEM )
    {
        const float r = radius( s1 );
        ring( s1, path.at( s1 ) + path.dir( s1 ) * 0.003f, r - hemT * 0.5f );
        ring( s1, path.at( s1 ), r - hemT, scaleColor( col, 0.8f ) );
        ring( s1, path.at( s1 - 0.025f ), r - hemT, scaleColor( col, 0.7f ) );
    }
    loft( sb, rs, segs );
}

/** @return a smooth step from 0 at a to 1 at b */
inline float sstep( float a, float b, float x )
{
    return smooth01( ( x - a ) / ( b - a ) );
}

/** @return Catmull-Rom through (ts, vs) at t (clamped ends) */
inline float curve( const float *ts, const float *vs, int n, float t )
{
    t = clampf( t, ts[0], ts[n - 1] );
    int i = 0;
    while ( i + 2 < n && t > ts[i + 1] ) ++i;
    const float u = ( t - ts[i] ) / ( ts[i + 1] - ts[i] );
    const float p0 = vs[std::max( i - 1, 0 )], p1 = vs[i], p2 = vs[i + 1], p3 = vs[std::min( i + 2, n - 1 )];
    const float u2 = u * u, u3 = u2 * u;
    return 0.5f * ( 2.0f * p1 + ( p2 - p0 ) * u + ( 2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 ) * u2 + ( 3.0f * p1 - p0 - 3.0f * p2 + p3 ) * u3 );
}

/** @return a colour from a vector of 0..255 values scaled */
inline Color tint( Color c, float k )
{
    return scaleColor( c, k );
}

/** @return a point on the head's ball from the crown (theta) round the vertical (phi: 0 the face, + the left) */
inline Vector3 fromCrown( const HeadBallS &h, float theta, float phi, float scale )
{
    const Vector3 d = { std::sin( theta ) * std::sin( phi ), std::cos( theta ), std::sin( theta ) * std::cos( phi ) };
    return h.m_centre + Vector3{ d.x * h.m_radii.x, d.y * h.m_radii.y, d.z * h.m_radii.z } * scale;
}

/**
 * @brief A cloth-like shell over the head's ball (hair, a beard): from a pole down to an edge that depends on the
 *        direction round, its outer scale a function of both, the edge rolled in towards the skin.
 * @param[in,out] sb      the builder
 * @param[in]     h       the head
 * @param[in]     edge    the edge's angle from the pole at a direction phi
 * @param[in]     scale   the outer scale at (theta, phi)
 * @param[in]     w       the bones
 * @param[in]     col     colour
 * @param[in]     kind    KindE
 * @param[in]     bottom  the pole is the chin's (a beard), not the crown
 */
inline void shell( SkinMeshBuilder &sb, const HeadBallS &h, const std::function<float( float )> &edge, const std::function<float( float, float )> &scale,
            WeightS w, Color col, float kind, bool bottom = false )
{
    const int         rows = 7, cols = 24;
    std::vector<VtxS> g;
    Color             shade = col;
    auto              put = [&]( float th, float ph, float s )
    {
        VtxS v;
        Vector3 p = fromCrown( h, th, ph, s );
        if ( bottom ) p.y = 2.0f * h.m_centre.y - p.y;
        v.m_p = p, v.m_w = w, v.m_c = shade, v.m_kind = kind, v.m_line = 1.0f;
        g.push_back( v );
    };
    for ( int i = 0; i <= rows; ++i )
        for ( int j = 0; j < cols; ++j )
        {
            const float ph = 2.0f * Pi * j / cols, th = edge( ph ) * i / rows;
            put( th, ph, scale( th, ph ) );
        }
    // The rolled edge: out, round, and in under the skin.
    for ( int k = 1; k <= 3; ++k )
        for ( int j = 0; j < cols; ++j )
        {
            const float ph = 2.0f * Pi * j / cols, th = edge( ph ), s = scale( th, ph );
            const float dth[4] = { 0.0f, 0.03f, 0.05f, 0.05f }, ds[4] = { 0.0f, 0.65f, 0.15f, 0.0f };
            shade = k >= 2 ? scaleColor( col, 0.62f ) : col;   // the turned-in edge in its own shade
            put( th + dth[k], ph, k == 3 ? 0.97f : 1.0f + ( s - 1.0f ) * ds[k] );
        }
    sb.surface( g, rows + 4, cols, true );
}

}   // namespace fig

}   // namespace evergreen
