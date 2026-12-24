/**
 * @file Foliage.cpp
 * @brief The leaf texture and the crowns of leaf clusters.
 * @author Rene Weller
 */
#include "Foliage.h"

#include "Platform.h"
#include "Rng.h"

#include <rlgl.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace evergreen
{

namespace
{

constexpr int TilesAcross = 4;   ///< the leaf texture holds 4 x 4 tiles

/** @brief The tiles of the leaf texture. */
enum TileE : int
{
    TILE_SOLID = 0,
    TILE_BARK,
    TILE_BIRCH_BARK,
    TILE_BROAD = 4,   ///< four clusters of round leaves
    TILE_BIRCH = 8,   ///< two twigs of small leaves
    TILE_FIR = 12,    ///< two boughs
    TILE_FIR_TOP = 14
};

/// What uv2.x says about a vertex that is no card (FoliageShaders.h).
constexpr float KindBark = 9.0f, KindCore = 10.0f, KindBough = 11.0f;

/** @brief A tile being painted: four channels of floats. */
struct TileS
{
    int                m_n = 0;   ///< pixels across
    std::vector<float> m_r, m_g, m_b, m_a;

    /** @brief An empty tile of n x n pixels. */
    explicit TileS( int n, float shade = 0.42f )
        : m_n( n ), m_r( static_cast<size_t>( n ) * n, shade ), m_g( m_r.size(), 0.0f ), m_b( m_r.size(), 0.5f ),
          m_a( m_r.size(), 0.0f )
    {
    }

    /**
     * @brief Paints a leaf over what is there: pointed at its tip, folded along its middle, a soft shade beneath it.
     * @param[in] foot   where it hangs on (0..1 across the tile)
     * @param[in] angle  where it points (rad)
     * @param[in] len    its length
     * @param[in] wide   its half width
     * @param[in] shade  its brightness
     * @param[in] warm   how yellow
     * @param[in] blunt  0 a long pointed shape .. 1 round
     */
    void leaf( Vector2 foot, float angle, float len, float wide, float shade, float warm, float blunt )
    {
        const Vector2 d = { std::cos( angle ), std::sin( angle ) }, s = { -d.y, d.x };
        const float   reach = std::max( len, wide ) + 0.05f, soft = 1.4f / m_n;
        const Vector2 mid = foot + d * ( len * 0.5f );
        const int     x0 = std::max( 0, static_cast<int>( ( mid.x - reach ) * m_n ) ),
                      x1 = std::min( m_n - 1, static_cast<int>( ( mid.x + reach ) * m_n ) );
        const int     y0 = std::max( 0, static_cast<int>( ( mid.y - reach ) * m_n ) ),
                      y1 = std::min( m_n - 1, static_cast<int>( ( mid.y + reach ) * m_n ) );
        for ( int y = y0; y <= y1; ++y )
            for ( int x = x0; x <= x1; ++x )
            {
                const Vector2 q = Vector2{ ( x + 0.5f ) / m_n, ( y + 0.5f ) / m_n } - foot;
                const float   u = Vector2DotProduct( q, d ) / len, v = Vector2DotProduct( q, s );
                const float   uc = clampf( u, 0.0f, 1.0f );
                // The outline: widest before the middle, a short point.
                const float  w = wide * std::pow( std::max( std::sin( Pi * std::pow( uc, 0.78f ) ), 0.0f ),
                                                  lerpf( 0.85f, 0.55f, blunt ) );
                const float  past = u < 0.0f ? -u * len : u > 1.0f ? ( u - 1.0f ) * len : 0.0f;
                const float  dist = std::max( std::fabs( v ) - w, past );
                const size_t k = static_cast<size_t>( y ) * m_n + x;
                // The shade it throws on the leaves beneath.
                const float under = clampf( 1.0f - dist / 0.035f, 0.0f, 1.0f );
                const float in = clampf( 0.5f - dist / ( 2.0f * soft ), 0.0f, 1.0f );
                m_r[k] *= 1.0f - 0.3f * under * ( 1.0f - in );
                if ( in <= 0.0f ) continue;
                const float fold = v > 0.0f ? 0.05f : -0.05f;
                const float rib =
                    0.10f * clampf( 1.0f - std::fabs( v ) / ( 0.012f + 0.4f * soft ), 0.0f, 1.0f ) * ( 1.0f - uc );
                const float edge = clampf( -dist / std::max( wide, 1e-3f ), 0.0f, 1.0f );
                const float r = shade * ( 0.72f + 0.5f * uc ) + fold + rib + 0.07f * ( 1.0f - smooth01( edge * 3.0f ) );
                m_r[k] = lerpf( m_r[k], clampf( r, 0.0f, 1.0f ), in );
                m_g[k] = lerpf( m_g[k], clampf( warm + 0.25f * uc, 0.0f, 1.0f ), in );
                m_b[k] = lerpf( m_b[k], clampf( 0.35f + 0.65f * uc, 0.0f, 1.0f ), in );
                m_a[k] = std::max( m_a[k], in );
            }
    }

    /** @brief A twig: a thin dark line. */
    void twig( Vector2 a, Vector2 b, float wide, float shade )
    {
        const int   steps = static_cast<int>( Vector2Distance( a, b ) * m_n * 1.5f ) + 1;
        const float r = std::max( wide, 0.9f / m_n );
        for ( int i = 0; i <= steps; ++i )
        {
            const Vector2 p = Vector2Lerp( a, b, static_cast<float>( i ) / steps );
            for ( int y = static_cast<int>( ( p.y - r ) * m_n ); y <= static_cast<int>( ( p.y + r ) * m_n ); ++y )
                for ( int x = static_cast<int>( ( p.x - r ) * m_n ); x <= static_cast<int>( ( p.x + r ) * m_n ); ++x )
                {
                    if ( x < 0 || y < 0 || x >= m_n || y >= m_n ) continue;
                    if ( Vector2Distance( { ( x + 0.5f ) / m_n, ( y + 0.5f ) / m_n }, p ) > r ) continue;
                    const size_t k = static_cast<size_t>( y ) * m_n + x;
                    m_r[k] = shade, m_g[k] = 0.0f, m_b[k] = 0.0f, m_a[k] = 1.0f;
                }
        }
    }
};

/** @return a cluster of round leaves: rings of them from the rim to the middle, all pointing outwards */
TileS broadTile( int n, Rng &rng )
{
    TileS         t( n );
    const Vector2 c = { 0.5f, 0.5f };
    struct RingS
    {
        int   m_count;
        float m_at, m_len, m_shade;
    };
    for ( const RingS &r : { RingS{ 13, 0.235f, 0.235f, 0.40f }, RingS{ 10, 0.13f, 0.25f, 0.50f },
                             RingS{ 7, 0.05f, 0.22f, 0.60f }, RingS{ 3, 0.0f, 0.15f, 0.70f } } )
    {
        const float turn = rng.range( 0.0f, 6.28f );
        for ( int k = 0; k < r.m_count; ++k )
        {
            const float a = turn + 2.0f * Pi * ( k + rng.range( -0.3f, 0.3f ) ) / r.m_count;
            const float at = r.m_at * rng.range( 0.75f, 1.06f ), len = r.m_len * rng.range( 0.82f, 1.04f );
            t.leaf( c + Vector2{ std::cos( a ), std::sin( a ) } * at, a + rng.range( -0.45f, 0.45f ), len,
                    len * rng.range( 0.27f, 0.34f ), r.m_shade * rng.range( 0.82f, 1.16f ), rng.range( 0.0f, 0.45f ),
                    0.55f );
        }
    }
    return t;
}

/** @return a birch's twigs: small leaves on thin lines that hang down */
TileS birchTile( int n, Rng &rng )
{
    TileS         t( n );
    const Vector2 top = { 0.5f, 0.9f };
    for ( int k = 0; k < 7; ++k )
    {
        const float   f = ( k - 3 ) / 3.0f;
        const Vector2 mid = { 0.5f + f * 0.26f + rng.range( -0.03f, 0.03f ), 0.66f - std::fabs( f ) * 0.08f };
        const Vector2 end = { 0.5f + f * 0.37f + rng.range( -0.03f, 0.03f ),
                              0.13f + std::fabs( f ) * 0.2f + rng.range( 0.0f, 0.1f ) };
        t.twig( top, mid, 0.005f, 0.25f );
        t.twig( mid, end, 0.004f, 0.25f );
        const int leaves = 15;
        for ( int i = 0; i < leaves; ++i )
        {
            const float   u = ( i + rng.uniform() * 0.6f ) / leaves;
            const Vector2 p =
                u < 0.4f ? Vector2Lerp( top, mid, u / 0.4f ) : Vector2Lerp( mid, end, ( u - 0.4f ) / 0.6f );
            const float side = i % 2 == 0 ? 1.0f : -1.0f, len = rng.range( 0.068f, 0.095f );
            const float a = -0.5f * Pi + side * rng.range( 0.35f, 1.1f );
            if ( p.x < 0.1f || p.x > 0.9f || p.y < 0.12f ) continue;
            t.leaf( p, a, len, len * rng.range( 0.34f, 0.42f ), rng.range( 0.40f, 0.68f ), rng.range( -0.2f, 0.15f ),
                    0.2f );
        }
    }
    return t;
}

/** @return a fir's bough from its foot (v 0) to its tip (v 1): fingers of needles off a middle twig, lighter to their ends */
TileS firTile( int n, Rng &rng, bool top )
{
    TileS     t( n, 0.34f );
    const int pairs = top ? 9 : 10;
    auto      profile = [&]( float v )
    { return top ? 0.34f * ( 1.0f - v ) + 0.03f : 0.44f * std::sqrt( std::max( 0.0f, 1.0f - std::pow( v, 2.4f ) ) ); };
    // From the foot to the tip, so that the outer fingers lie over the inner ones as shingles do.
    for ( int k = 0; k < pairs; ++k )
    {
        const float v = 0.02f + 0.82f * k / ( pairs - 1 );
        for ( float side : { -1.0f, 1.0f } )
        {
            const float   vv = v + rng.range( -0.02f, 0.02f );
            const float   len = std::max( 0.12f, profile( vv ) * rng.range( 0.92f, 1.1f ) );
            const float   a = 0.5f * Pi - side * ( top ? 1.75f : 1.0f - 0.35f * vv ) * rng.range( 0.9f, 1.08f );
            const Vector2 foot = { 0.5f, vv };
            t.leaf( foot, a, std::min( len * 1.12f, 0.5f ), top ? 0.045f : 0.062f, 0.46f * rng.range( 0.85f, 1.15f ),
                    rng.range( 0.0f, 0.25f ), 0.75f );
        }
    }
    t.leaf( { 0.5f, 0.70f }, 0.5f * Pi, 0.285f, top ? 0.03f : 0.06f, 0.6f, 0.2f, 0.7f );
    // Needles: fine streaks along the fingers.
    for ( int y = 0; y < n; ++y )
        for ( int x = 0; x < n; ++x )
        {
            const float u = ( x + 0.5f ) / n - 0.5f, v = ( y + 0.5f ) / n;
            const float s = std::sin( ( v * 1.0f + std::fabs( u ) * 1.25f ) * 150.0f ) * 0.045f;
            t.m_r[static_cast<size_t>( y ) * n + x] = clampf( t.m_r[static_cast<size_t>( y ) * n + x] + s, 0.0f, 1.0f );
        }
    return t;
}

/** @return bark: upright ridges (a birch: pale paper with dark lens marks); it runs on at its left and right edge */
TileS barkTile( int n, Rng &rng, bool birch )
{
    TileS       t( n, 0.5f );
    const float turn = rng.range( 0.0f, 50.0f );
    for ( int y = 0; y < n; ++y )
        for ( int x = 0; x < n; ++x )
        {
            const float  u = ( x + 0.5f ) / n, v = ( y + 0.5f ) / n, a = u * 2.0f * Pi;
            const size_t k = static_cast<size_t>( y ) * n + x;
            const float  cx = std::cos( a ), cy = std::sin( a );
            float        r = 0.0f;
            if ( birch )
            {
                r = 0.60f + 0.08f * ( valueNoise( cx * 2.0f + turn, cy * 2.0f + v * 22.0f ) - 0.5f );
                const float mark = valueNoise( cx * 1.6f + 9.0f + turn, cy * 1.6f + v * 26.0f );
                r = lerpf( r, 0.06f, smooth01( ( mark - 0.63f ) / 0.05f ) );
            }
            else
            {
                const float w = fbm( cx * 1.5f + turn, cy * 1.5f + v * 3.0f ) * 5.0f;
                const float ridge = 0.5f + 0.5f * std::sin( a * 7.0f + w );
                r = 0.34f + 0.26f * smooth01( ridge ) +
                    0.12f * ( fbm( cx * 4.0f + turn, cy * 4.0f + v * 10.0f ) - 0.5f );
            }
            t.m_r[k] = clampf( r, 0.0f, 1.0f ), t.m_g[k] = 0.0f, t.m_b[k] = 0.0f, t.m_a[k] = 1.0f;
        }
    return t;
}

/** @return a tile halved; the colours count by how much is covered, so no background creeps into the edges */
TileS halved( const TileS &t )
{
    const int n = std::max( 1, t.m_n / 2 );
    TileS     h( n );
    if ( t.m_n < 2 ) return t;
    for ( int y = 0; y < n; ++y )
        for ( int x = 0; x < n; ++x )
        {
            float r = 0, g = 0, b = 0, a = 0, w = 0;
            for ( int j = 0; j < 2; ++j )
                for ( int i = 0; i < 2; ++i )
                {
                    const size_t q = static_cast<size_t>( y * 2 + j ) * t.m_n + x * 2 + i;
                    const float  k = t.m_a[q] + 0.02f;
                    r += t.m_r[q] * k, g += t.m_g[q] * k, b += t.m_b[q] * k, a += t.m_a[q], w += k;
                }
            const size_t q = static_cast<size_t>( y ) * n + x;
            h.m_r[q] = r / w, h.m_g[q] = g / w, h.m_b[q] = b / w, h.m_a[q] = a * 0.25f;
        }
    return h;
}

/** @return the share of a tile a cut at one half leaves standing, its shape scaled by a factor */
float standing( const TileS &t, float scale )
{
    size_t in = 0;
    for ( float a : t.m_a ) in += a * scale >= 0.5f ? 1 : 0;
    return static_cast<float>( in ) / static_cast<float>( t.m_a.size() );
}

/** @brief A tree's parts as they are put together. */
class Grower
{
public:
    /**
     * @brief Starts a tree.
     * @param[in,out] mb      where its triangles go
     * @param[in]     spec    the tree
     * @param[in]     detail  how finely
     */
    Grower( MeshBuilder &mb, const FoliageSpecS &spec, FoliageDetailE detail )
        : m_mb( mb ), m_spec( spec ), m_detail( detail ), m_rng( spec.m_seed * 977u + 13u )
    {
    }

    /** @brief Builds it. */
    void grow()
    {
        switch ( m_spec.m_kind )
        {
        case FoliageE::BROAD: broad(); break;
        case FoliageE::BIRCH: birch(); break;
        case FoliageE::FIR: fir(); break;
        case FoliageE::BUSH: bush(); break;
        }
    }

private:
    MeshBuilder        &m_mb;
    const FoliageSpecS &m_spec;
    FoliageDetailE      m_detail;
    Rng                 m_rng;

    /** @return a place in a tile: u, v from 0 to 1 */
    static Vector2 inTile( int tile, float u, float v )
    {
        const float s = 1.0f / TilesAcross, e = 0.004f;   // a hair inside: the neighbours stay out of the picture
        return { ( tile % TilesAcross + e + u * ( 1.0f - 2.0f * e ) ) * s,
                 ( tile / TilesAcross + e + v * ( 1.0f - 2.0f * e ) ) * s };
    }

    /** @return the leaves' colour at a height of the crown (0 its foot .. 1 its top), a little different every time */
    Color leafColor( float t, float occ )
    {
        Color       c = mixColor( m_spec.m_lo, m_spec.m_hi,
                                  clampf( 0.12f + 0.72f * t + m_rng.range( -0.09f, 0.09f ), 0.0f, 1.0f ) );
        const float k = m_rng.range( 0.94f, 1.06f );
        c = scaleColor( c, k );
        c.a = static_cast<unsigned char>( 255.0f * clampf( occ, 0.0f, 1.0f ) );
        return c;
    }

    /**
     * @brief A leaf cluster.
     * @param[in] at    its middle
     * @param[in] n     its normal (the crown's round shape)
     * @param[in] half  half its width
     * @param[in] c     its colour
     * @param[in] tile  its picture
     * @param[in] turn  turned in its plane (rad)
     * @param[in] tall  its height to its width
     */
    void card( Vector3 at, Vector3 n, float half, Color c, int tile, float turn, float tall = 1.0f )
    {
        const float ca = std::cos( turn ) * half, sa = std::sin( turn ) * half;
        const bool  flip = m_rng.uniform() < 0.5f;
        auto        v = [&]( float x, float y )
        {
            m_mb.vertex2( at, n, c, inTile( tile, flip ? 0.5f - 0.5f * x : 0.5f + 0.5f * x, 0.5f + 0.5f * y ),
                          { x * ca - y * tall * sa, x * sa + y * tall * ca } );
        };
        v( -1, -1 ), v( 1, -1 ), v( 1, 1 );
        v( -1, -1 ), v( 1, 1 ), v( -1, 1 );
    }

    /** @brief A plain round body (a crown's dark core): smooth normals, the leaves' colour in the shade. */
    void core( Vector3 c, float r, float squash, Color lo, Color hi, int rings, int segs )
    {
        const Vector2 uv = inTile( TILE_SOLID, 0.5f, 0.5f );
        auto          at = [&]( int i, int j )
        {
            const float   th = Pi * i / rings, ph = 2.0f * Pi * ( j % segs ) / segs + ( i % 2 ) * 0.4f;
            const Vector3 n = { std::sin( th ) * std::cos( ph ), std::cos( th ), std::sin( th ) * std::sin( ph ) };
            Color         k = mixColor( lo, hi, 0.5f + 0.5f * n.y );
            k.a = static_cast<unsigned char>( 40.0f + 50.0f * ( 0.5f + 0.5f * n.y ) );
            m_mb.vertex2( c + Vector3{ n.x * r, n.y * r * squash, n.z * r }, n, k, uv, { KindCore, 0.0f } );
        };
        for ( int i = 0; i < rings; ++i )
            for ( int j = 0; j < segs; ++j )
            {
                if ( i > 0 ) at( i, j ), at( i, j + 1 ), at( i + 1, j + 1 );
                if ( i + 1 < rings ) at( i, j ), at( i + 1, j + 1 ), at( i + 1, j );
            }
    }

    /** @brief A piece of trunk or limb with bark on it. */
    void limb( Vector3 a, Vector3 b, float ra, float rb, int sides, Color c, int tile, float v0, float v1,
               float shadeA = 1.0f, float shadeB = 1.0f )
    {
        const Vector3 d = Vector3Normalize( b - a );
        const Vector3 x = Vector3Normalize( std::fabs( d.y ) > 0.95f ? Vector3CrossProduct( d, { 0, 0, 1 } )
                                                                     : Vector3CrossProduct( d, { 0, 1, 0 } ) );
        const Vector3 z = Vector3CrossProduct( x, d );
        const Color   ca = scaleColor( c, shadeA ), cb = scaleColor( c, shadeB );
        auto          v = [&]( int k, bool end )
        {
            const float   t = 2.0f * Pi * k / sides;
            const Vector3 n = x * std::cos( t ) + z * std::sin( t );
            Color         col = end ? cb : ca;
            col.a = static_cast<unsigned char>( 255.0f * clampf( end ? shadeB : shadeA, 0.0f, 1.0f ) );
            m_mb.vertex2( ( end ? b : a ) + n * ( end ? rb : ra ), n, col,
                          inTile( tile, static_cast<float>( k ) / sides, end ? v1 : v0 ), { KindBark, 0.0f } );
        };
        for ( int k = 0; k < sides; ++k )
        {
            v( k, false ), v( k + 1, true ), v( k + 1, false );
            v( k, false ), v( k, true ), v( k + 1, true );
        }
    }

    /** @brief A trunk with a flaring foot, a little dark at the ground, up to a height. */
    void trunk( float top, float r, float rTop, Color c, int tile )
    {
        const bool near = m_detail == FoliageDetailE::NEAR_VIEW;
        const int  sides = near ? 8 : 5;
        if ( near )
            limb( { 0, -0.01f, 0 }, { 0, 0.045f, 0 }, r * 1.75f, r * 1.08f, sides, c, tile, 0.0f, 0.1f, 0.55f, 0.95f );
        limb( { 0, near ? 0.045f : 0.0f, 0 }, { 0, top, 0 }, near ? r * 1.08f : r * 1.2f, rTop, sides, c, tile, 0.1f,
              1.0f, near ? 0.95f : 0.8f, 0.7f );
    }

    /**
     * @brief A heap of clusters, part of a crown.
     * @param[in] c      its middle
     * @param[in] r      its radius
     * @param[in] count  how many clusters
     * @param[in] size   half a cluster's width, in radii of the heap
     */
    void heap( Vector3 c, float r, int count, float size )
    {
        const Vector3 crown = m_spec.m_crown;
        const float   R = m_spec.m_radius, sq = m_spec.m_squash;
        const Vector3 away =
            Vector3Normalize( Vector3{ c.x - crown.x, ( c.y - crown.y ) / sq + 0.02f, c.z - crown.z } );
        // The directions: an even spiral over the ball, the ones that look into the crown left out.
        const int                              total = count * 8 / 5;
        const float                            turn = m_rng.range( 0.0f, 6.28f );
        std::vector<std::pair<float, Vector3>> dirs;
        for ( int i = 0; i < total; ++i )
        {
            const float y = 1.0f - 2.0f * ( i + 0.5f ) / total, s = std::sqrt( 1.0f - y * y ), a = turn + 2.39996f * i;
            const Vector3 d = { std::cos( a ) * s, y, std::sin( a ) * s };
            dirs.push_back( { -Vector3DotProduct( d, away ), d } );
        }
        std::sort( dirs.begin(), dirs.end(), []( const auto &p, const auto &q ) { return p.first < q.first; } );
        for ( int i = 0; i < count && i < static_cast<int>( dirs.size() ); ++i )
        {
            const Vector3 d = dirs[static_cast<size_t>( i )].second;
            const Vector3 at = c + Vector3{ d.x * r * 0.66f, d.y * r * 0.66f * sq, d.z * r * 0.66f };
            const Vector3 fromCrown =
                Vector3Normalize( Vector3{ at.x - crown.x, ( at.y - crown.y ) / sq + 0.01f, at.z - crown.z } );
            const Vector3 n = Vector3Normalize( d * 0.6f + fromCrown * 0.5f );
            const float   t = ( at.y - ( crown.y - R * sq ) ) / ( 2.0f * R * sq );
            const float   far = Vector3Length( Vector3{ at.x - crown.x, ( at.y - crown.y ) / sq, at.z - crown.z } ) / R;
            // Dark where heaps meet and on their undersides, open at their tops and at the crown's rim.
            const float occ =
                clampf( 0.18f + 0.55f * smooth01( ( far - 0.35f ) / 0.5f ) + 0.32f * d.y + 0.12f, 0.08f, 1.0f );
            card( at, n, r * size * m_rng.range( 0.9f, 1.1f ), leafColor( t, occ ), TILE_BROAD + m_rng.below( 4 ),
                  m_rng.range( 0.0f, 6.28f ) );
        }
    }

    /** @brief A broadleaf. */
    void broad()
    {
        const Vector3 c = m_spec.m_crown;
        const float   R = m_spec.m_radius, sq = m_spec.m_squash;
        const bool    near = m_detail == FoliageDetailE::NEAR_VIEW, shadow = m_detail == FoliageDetailE::SHADOW;
        const Color   dark = scaleColor( mixColor( m_spec.m_lo, m_spec.m_hi, 0.10f ), 0.62f ),
                      dim = scaleColor( mixColor( m_spec.m_lo, m_spec.m_hi, 0.30f ), 0.8f );
        trunk( c.y - R * sq * 0.55f + 0.08f, 0.036f, 0.022f, m_spec.m_bark, TILE_BARK );
        for ( int k = 0; k < 3; ++k )
        {
            const float a = 2.1f * k + m_rng.range( 0.0f, 0.8f );
            if ( near )
                limb( { 0, 0.3f + 0.03f * k, 0 }, { std::cos( a ) * 0.13f, 0.52f, std::sin( a ) * 0.13f }, 0.014f,
                      0.007f, 5, m_spec.m_bark, TILE_BARK, 0.2f, 0.6f, 0.8f, 0.4f );
        }
        // The heaps: a ring round the crown, a few on top; the far version has the same ones, so its shape stays.
        struct HeapS
        {
            Vector3 m_at;
            float   m_r;
        };
        std::vector<HeapS> heaps;
        const int          ring = m_spec.m_heaps;
        for ( int k = 0; k < ring; ++k )
        {
            const float a = 2.0f * Pi * k / ring + m_rng.range( -0.22f, 0.22f );
            const float y = ( k % 2 == 0 ? -0.22f : 0.14f ) + m_rng.range( -0.1f, 0.1f );
            heaps.push_back( { c + Vector3{ std::cos( a ) * R * 0.55f, y * R * sq, std::sin( a ) * R * 0.55f },
                               R * m_rng.range( 0.45f, 0.54f ) } );
        }
        for ( int k = 0; k < 3; ++k )
        {
            const float a = 2.0f * Pi * k / 3 + m_rng.range( 0.0f, 1.0f ), o = 0.27f;
            heaps.push_back( { c + Vector3{ std::cos( a ) * R * o, R * sq * 0.55f, std::sin( a ) * R * o },
                               R * m_rng.range( 0.43f, 0.5f ) } );
        }
        if ( !shadow )
        {
            // Far away it shows between fewer clusters: the leaves' own colour, not their shade.
            if ( near )
                core( c, R * 0.62f, sq, dark, dim, 5, 8 );
            else
                core( c, R * 0.72f, sq, scaleColor( dark, 1.3f ), scaleColor( dim, 1.25f ), 4, 7 );
            if ( near )
                for ( const HeapS &h : heaps ) core( h.m_at, h.m_r * 0.68f, sq, dark, dim, 4, 6 );
        }
        for ( const HeapS &h : heaps ) heap( h.m_at, h.m_r, near ? 9 : 4, near ? 0.56f : 0.76f );
    }

    /** @brief A birch: a white trunk that shows through, hanging twigs of small leaves. */
    void birch()
    {
        const Vector3 c = m_spec.m_crown;
        const bool    near = m_detail == FoliageDetailE::NEAR_VIEW, shadow = m_detail == FoliageDetailE::SHADOW;
        const Color   white = { 255, 246, 228, 255 }, black = { 58, 52, 50, 255 };
        const int     sides = near ? 8 : 5;
        // The dark rings: built, not painted, so they stay clear from far away.
        auto ring = [&]( float y, float half )
        {
            const float t = ( y - 0.05f ) / 0.45f, r = lerpf( 0.021f, 0.015f, t ) * 1.05f;
            limb( { 0.008f * t, y - half, 0 }, { 0.008f * t, y + half, 0 }, r, r, sides, black, TILE_BIRCH_BARK, 0.0f,
                  0.1f, 1.0f, 1.0f );
        };
        if ( !shadow )
        {
            ring( 0.10f, 0.0035f ), ring( 0.185f, 0.0030f ), ring( 0.255f, 0.0040f ), ring( 0.35f, 0.0030f );
        }
        limb( { 0, -0.01f, 0 }, { 0, 0.05f, 0 }, 0.030f, 0.021f, sides, { 150, 142, 130, 255 }, TILE_BIRCH_BARK, 0.0f,
              0.1f, 0.7f, 1.0f );
        limb( { 0, 0.05f, 0 }, { 0.008f, 0.5f, 0.0f }, 0.021f, 0.015f, sides, white, TILE_BIRCH_BARK, 0.05f, 0.75f,
              1.0f, 0.95f );
        limb( { 0.008f, 0.5f, 0.0f }, { 0, 0.9f, 0 }, 0.015f, 0.004f, near ? 6 : 4, white, TILE_BIRCH_BARK, 0.2f, 0.9f,
              0.95f, 0.7f );
        const int levels = near ? 6 : 5;
        for ( int l = 0; l < levels; ++l )
        {
            // A slender egg: widest below its middle, lower twigs hanging further out.
            const float f = ( l + 0.5f ) / levels, y = 0.42f + 0.52f * f;
            const float wide = m_spec.m_radius * std::sin( Pi * std::pow( 1.0f - f * 0.93f, 0.8f ) ) * 0.98f;
            const int   around = std::max( 3, static_cast<int>( ( near     ? 9.0f
                                                                  : shadow ? 5.0f
                                                                           : 4.0f ) *
                                                                    ( 0.45f + 0.55f * wide / m_spec.m_radius ) +
                                                                0.5f ) );
            const float turn = m_rng.range( 0.0f, 6.28f );
            for ( int k = 0; k < around; ++k )
            {
                const float   a = turn + 2.0f * Pi * ( k + m_rng.range( -0.25f, 0.25f ) ) / around,
                              r = wide * m_rng.range( 0.6f, 0.78f );
                const Vector3 d = { std::cos( a ), 0.0f, std::sin( a ) };
                const Vector3 at = { c.x + d.x * r, y + m_rng.range( -0.03f, 0.03f ), c.z + d.z * r };
                if ( near && k % 2 == 0 && l < 5 )
                    limb( { 0, y - 0.03f, 0 }, at + Vector3{ 0, 0.05f, 0 }, 0.006f, 0.002f, 3, { 150, 140, 128, 255 },
                          TILE_BARK, 0.2f, 0.6f, 0.8f, 0.7f );
                const Vector3 n = Vector3Normalize( d * 0.8f + Vector3{ 0, ( f - 0.35f ) * 1.6f, 0 } );
                // The twigs hang: taller than wide, the lowest ones most.
                const float half = ( near ? 0.088f : 0.118f ) * ( 0.75f + 0.35f * wide / m_spec.m_radius ),
                            tall = 1.55f - 0.6f * f;
                card( at + Vector3{ 0, -0.3f * half * ( tall - 1.0f ), 0 }, n, half, leafColor( f, 0.55f + 0.45f * f ),
                      TILE_BIRCH + m_rng.below( 2 ), m_rng.range( -0.22f, 0.22f ), tall );
                if ( near && k % 2 == 1 )   // the inner twigs, in the shade
                    card( { c.x + d.x * r * 0.35f, at.y + 0.02f, c.z + d.z * r * 0.35f }, n, half * 0.9f,
                          leafColor( f * 0.6f, 0.25f ), TILE_BIRCH + m_rng.below( 2 ), m_rng.range( -0.3f, 0.3f ) );
            }
        }
        card( { 0, 0.92f, 0 }, { 0, 1, 0 }, 0.075f, leafColor( 1.0f, 1.0f ), TILE_BIRCH, 0.0f );
    }

    /**
     * @brief One bough of a fir: a strip from the trunk out and down, its tip lifted a little.
     * @param[in] a      its direction round the trunk (rad)
     * @param[in] y      the height of its tip's bow
     * @param[in] rise   how much higher it starts at the trunk
     * @param[in] r      how far it reaches
     * @param[in] wide   half its width
     * @param[in] t      0 the lowest tier .. 1 the top
     */
    void bough( float a, float y, float rise, float r, float wide, float t )
    {
        const Vector3 d = { std::cos( a ), 0.0f, std::sin( a ) }, s = { -d.z, 0.0f, d.x };
        const int     tile = TILE_FIR + m_rng.below( 2 );
        const int     rows = m_detail == FoliageDetailE::NEAR_VIEW ? 3 : 2;
        // Along the bough: how far out, how high, its light.
        const float  out3[4] = { 0.06f, 0.42f, 0.78f, 1.0f }, up3[4] = { 1.0f, 0.60f, 0.16f, 0.0f };
        const float  out2[3] = { 0.06f, 0.6f, 1.0f }, up2[3] = { 1.0f, 0.42f, 0.0f };
        const float *o = rows == 3 ? out3 : out2, *u = rows == 3 ? up3 : up2;
        const float  bow = 0.14f * wide;   // the sides hang lower than the middle: a roof, not a board
        auto         v = [&]( int row, float side )
        {
            const float   k = o[row];
            const Vector3 p = d * ( r * k ) + s * ( wide * side * ( 0.55f + 0.45f * k ) ) +
                              Vector3{ 0.0f, y + rise * u[row] - bow * std::fabs( side ), 0.0f };
            const Vector3 n =
                Vector3Normalize( d * ( 0.55f + 0.25f * k ) + s * ( 0.35f * side ) + Vector3{ 0.0f, 0.75f, 0.0f } );
            Color c = mixColor( m_spec.m_lo, m_spec.m_hi, clampf( 0.05f + 0.55f * k + 0.35f * t, 0.0f, 1.0f ) );
            c.a = static_cast<unsigned char>( 255.0f * clampf( 0.10f + 0.80f * k * k + 0.15f * t, 0.0f, 1.0f ) );
            m_mb.vertex2( p, n, c, inTile( tile, 0.5f + 0.5f * side, k ), { KindBough, 0.0f } );
        };
        for ( int i = 0; i < rows; ++i )
        {
            v( i, -1.0f ), v( i + 1, 1.0f ), v( i + 1, -1.0f );
            v( i, -1.0f ), v( i, 1.0f ), v( i + 1, 1.0f );
        }
    }

    /** @brief A fir: tiers of drooping boughs round a dark cone (the tiers' places are the plain conifer's). */
    void fir()
    {
        const bool  near = m_detail == FoliageDetailE::NEAR_VIEW, shadow = m_detail == FoliageDetailE::SHADOW;
        const int   tiers = shadow ? 4 : m_spec.m_heaps;
        const float tipTier = static_cast<float>( m_spec.m_heaps - 1 ) / m_spec.m_heaps,
                    tip = 0.13f + 0.7f * tipTier + 0.27f - 0.09f * tipTier;   // XmasProps.h coniferTip()
        trunk( 0.3f, 0.028f, 0.02f, m_spec.m_bark, TILE_BARK );
        const Color dark = scaleColor( m_spec.m_lo, 0.5f ), dim = scaleColor( m_spec.m_lo, 0.7f );
        if ( !shadow )
        {
            // The dark heart: a cone under the boughs, so that no light shows between them.
            const Vector2 uv = inTile( TILE_SOLID, 0.5f, 0.5f );
            const int     sides = near ? 8 : 6;
            for ( int k = 0; k < sides; ++k )
            {
                auto v = [&]( int j, bool top )
                {
                    const float   a = 2.0f * Pi * j / sides;
                    const Vector3 n = Vector3Normalize( { std::cos( a ), 0.35f, std::sin( a ) } );
                    Color         c = top ? dim : dark;
                    c.a = top ? 90 : 40;
                    m_mb.vertex2( top ? Vector3{ 0.0f, tip - 0.05f, 0.0f } : Vector3{ n.x * 0.16f, 0.15f, n.z * 0.16f },
                                  n, c, uv, { KindCore, 0.0f } );
                };
                v( k, false ), v( k, true ), v( k + 1, false );
            }
        }
        for ( int k = 0; k < tiers; ++k )
        {
            const float f = static_cast<float>( k ) / tiers;
            const float y0 = 0.125f + f * 0.70f, r = m_spec.m_radius * ( 1.0f - f * 0.80f );
            const float rise = ( shadow ? 0.24f : 0.17f ) * ( 1.0f - 0.35f * f );
            const int   n = std::max( 5, ( near ? 10 : 7 ) - static_cast<int>( f * ( near ? 4.0f : 2.5f ) ) );
            const float turn = m_rng.range( 0.0f, 6.28f );
            for ( int i = 0; i < n; ++i )
            {
                const float reach = r * m_rng.range( 0.9f, 1.07f );
                bough( turn + 2.0f * Pi * ( i + m_rng.range( -0.18f, 0.18f ) ) / n, y0 - m_rng.range( 0.0f, 0.10f ) * r,
                       rise, reach, Pi * r / n * ( near ? 1.35f : 1.45f ), f );
            }
        }
        // The top: two upright pictures of the leader crossed.
        const float yb = tip - 0.17f, half = 0.06f;
        for ( int k = 0; k < 2; ++k )
        {
            const Vector3 s = k == 0 ? Vector3{ half, 0, 0 } : Vector3{ 0, 0, half };
            Color         c = mixColor( m_spec.m_lo, m_spec.m_hi, 0.75f );
            c.a = 150;
            auto v = [&]( float x, float y )
            {
                m_mb.vertex2( s * x + Vector3{ 0, lerpf( yb, tip, y ), 0 },
                              Vector3Normalize( Vector3{ 0, 1, 0 } + s * ( x * 8.0f ) ), c,
                              inTile( TILE_FIR_TOP, 0.5f + 0.5f * x, y ), { KindBough - 0.8f, 0.0f } );
            };
            v( -1, 0 ), v( 1, 0 ), v( 1, 1 );
            v( -1, 0 ), v( 1, 1 ), v( -1, 1 );
        }
    }

    /** @brief A bush. */
    void bush()
    {
        const Vector3 c = m_spec.m_crown;
        const float   R = m_spec.m_radius;
        const bool    near = m_detail == FoliageDetailE::NEAR_VIEW;
        const Color   dark = scaleColor( m_spec.m_lo, 0.6f ),
                      dim = scaleColor( mixColor( m_spec.m_lo, m_spec.m_hi, 0.3f ), 0.8f );
        if ( m_detail != FoliageDetailE::SHADOW ) core( c, R * 0.72f, 0.9f, dark, dim, 4, 7 );
        const int n = near ? 5 : 3;
        heap( c + Vector3{ 0, R * 0.35f, 0 }, R * 0.62f, near ? 6 : 4, near ? 0.6f : 0.8f );
        for ( int k = 0; k < n; ++k )
        {
            const float a = 2.0f * Pi * k / n + m_rng.range( -0.3f, 0.3f );
            heap( c + Vector3{ std::cos( a ) * R * 0.5f, m_rng.range( -0.28f, 0.05f ) * R, std::sin( a ) * R * 0.5f },
                  R * m_rng.range( 0.5f, 0.58f ), near ? 6 : 4, near ? 0.6f : 0.8f );
        }
    }
};

}   // namespace

void buildFoliage( MeshBuilder &mb, const FoliageSpecS &spec, FoliageDetailE detail )
{
    Grower( mb, spec, detail ).grow();
}

std::vector<Vector3> foliageShape( const MeshBuilder &mb )
{
    const std::vector<float> &p = mb.positions(), &o = mb.offsets();
    std::vector<Vector3>      out;
    out.reserve( p.size() / 3 );
    for ( size_t k = 0; k * 3 + 2 < p.size(); ++k )
    {
        Vector3     q = { p[k * 3], p[k * 3 + 1], p[k * 3 + 2] };
        const float ox = o[k * 2], oy = o[k * 2 + 1];
        if ( ox < 8.0f )
        {
            // The leaves fill a round of the card, not its corners.
            const float   fill = 0.68f, r = std::hypot( q.x, q.z );
            const Vector2 d = r > 1e-4f ? Vector2{ q.x / r, q.z / r } : Vector2{ 1.0f, 0.0f };
            q = q + Vector3{ d.x * std::fabs( ox ) * fill, oy * fill, d.y * std::fabs( ox ) * fill };
        }
        out.push_back( q );
    }
    return out;
}

Texture2D makeLeafTexture( int size )
{
    const int          tile = size / TilesAcross, tiles = TilesAcross * TilesAcross;
    std::vector<TileS> level( static_cast<size_t>( tiles ), TileS( 1 ) );
    std::vector<float> stands(
        level.size() );   // how much of each tile the cut leaves at full size: the smaller copies keep it
    // Each tile its own dice, so they may be painted side by side.
    auto paint = [&]( int k )
    {
        Rng    rng( 5100u + 37u * k );
        TileS &out = level[static_cast<size_t>( k )];
        if ( k == TILE_BARK || k == TILE_BIRCH_BARK )
            out = barkTile( tile, rng, k == TILE_BIRCH_BARK );
        else if ( k >= TILE_BROAD && k < TILE_BROAD + 4 )
            out = broadTile( tile, rng );
        else if ( k >= TILE_BIRCH && k < TILE_BIRCH + 2 )
            out = birchTile( tile, rng );
        else if ( k >= TILE_FIR && k < TILE_FIR + 2 )
            out = firTile( tile, rng, false );
        else if ( k == TILE_FIR_TOP )
            out = firTile( tile, rng, true );
        else
        {
            out = TileS( tile, 0.5f );
            std::fill( out.m_a.begin(), out.m_a.end(), 1.0f );
        }
        stands[static_cast<size_t>( k )] = standing( out, 1.0f );
    };
    const int                threads = std::clamp( static_cast<int>( std::thread::hardware_concurrency() ), 1, 8 );
    std::atomic<int>         next{ 0 };
    std::vector<std::thread> pool;
    auto                     work = [&]
    {
        for ( int k = next++; k < tiles; k = next++ ) paint( k );
    };
    for ( int i = 1; i < threads; ++i ) pool.emplace_back( work );
    work();
    for ( std::thread &t : pool ) t.join();
    std::vector<unsigned char> data;
    int                        mips = 0;
    for ( int w = size; w >= 1; w /= 2, ++mips )
    {
        const int    n = std::max( 1, w / TilesAcross );
        const size_t at = data.size();
        data.resize( at + static_cast<size_t>( w ) * w * 4 );
        for ( int k = 0; k < tiles; ++k )
        {
            const TileS &t = level[static_cast<size_t>( k )];
            float        lo = 1.0f, hi = 6.0f;
            for ( int i = 0; i < 8 && mips > 0 && stands[static_cast<size_t>( k )] < 0.99f; ++i )
            {
                const float m = 0.5f * ( lo + hi );
                ( standing( t, m ) < stands[static_cast<size_t>( k )] ? lo : hi ) = m;
            }
            for ( int y = 0; y < n; ++y )
                for ( int x = 0; x < n; ++x )
                {
                    const int px = ( k % TilesAcross ) * n + x, py = ( k / TilesAcross ) * n + y;
                    if ( px >= w || py >= w ) continue;   // the last copies are smaller than the tiles' grid
                    unsigned char *q = &data[at + ( static_cast<size_t>( py ) * w + px ) * 4];
                    const size_t   s = static_cast<size_t>( y ) * t.m_n + x;
                    auto           b = []( float v )
                    { return static_cast<unsigned char>( 255.0f * clampf( v, 0.0f, 1.0f ) + 0.5f ); };
                    q[0] = b( t.m_r[s] ), q[1] = b( t.m_g[s] ), q[2] = b( t.m_b[s] ), q[3] = b( t.m_a[s] * lo );
                }
        }
        for ( TileS &t : level ) t = halved( t );
    }
    if ( const std::string dump = debugSwitch( "leafdump" ); !dump.empty() )
    {
        Image img = { data.data(), size, size, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        ExportImage( img, dump.c_str() );
    }
    Texture2D t = {};
    t.id = rlLoadTexture( data.data(), size, size, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, mips );
    t.width = t.height = size;
    t.mipmaps = mips;
    t.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    SetTextureFilter( t, TEXTURE_FILTER_TRILINEAR );
    SetTextureWrap( t, TEXTURE_WRAP_CLAMP );
    return t;
}

}   // namespace evergreen
