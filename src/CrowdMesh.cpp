/**
 * @file CrowdMesh.cpp
 * @brief The spectators' pieces (CrowdMesh.h): grids of vertices bent into balls, tubes and shells.
 * @author Rene Weller
 */
#include "CrowdMesh.h"

#include "FigureMesh.h"
#include "MathUtil.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <vector>

namespace evergreen
{

namespace
{

/** @brief How a surface is drawn. */
struct SkinS
{
    int   m_role = ROLE_TOP;    ///< palette column
    int   m_part = PART_BODY;   ///< what it moves with
    float m_kind = 0.0f;        ///< the shader's kind
    float m_line = 1.0f;        ///< the outline's width
    float m_shade = 1.0f;       ///< the colour's factor (up to 1.25)
};

/** @brief Collects smooth surfaces into an indexed mesh. */
class Pieces
{
public:
    /**
     * @brief A grid of points as a smooth surface; its normals turn away from the rows' middles.
     * @param[in] rows   rows
     * @param[in] cols   points in a row
     * @param[in] wrap   a row closes to a ring
     * @param[in] s      how it is drawn
     * @param[in] at     the point of a row and a column
     * @param[in] along  on an arm: how far along a row is (0..1), else nullptr
     * @param[in] face   an open patch: 1 it is seen from above, -1 from below; 0 away from the rows' middles
     * @param[in] arm    a sleeve: the points lie along z only for their normals (the shader puts them on the bent arm)
     */
    void grid( int rows, int cols, bool wrap, const SkinS &s, const std::function<Vector3( int, int )> &at,
               const std::function<float( int )> &along = nullptr, int face = 0, bool arm = false )
    {
        std::vector<Vector3> p( static_cast<size_t>( rows * cols ) ), n( p.size(), Vector3{} ),
            mid( static_cast<size_t>( rows ), Vector3{} );
        for ( int r = 0; r < rows; ++r )
            for ( int c = 0; c < cols; ++c )
            {
                p[idx( r, c, cols )] = at( r, c );
                mid[static_cast<size_t>( r )] =
                    mid[static_cast<size_t>( r )] + p[idx( r, c, cols )] * ( 1.0f / static_cast<float>( cols ) );
            }
        const int cEnd = wrap ? cols : cols - 1;
        float     out = 0.0f;
        for ( int r = 0; r + 1 < rows; ++r )
            for ( int c = 0; c < cEnd; ++c )
            {
                const Vector3 a = p[idx( r, c, cols )], b = p[idx( r, ( c + 1 ) % cols, cols )],
                              d = p[idx( r + 1, ( c + 1 ) % cols, cols )], e = p[idx( r + 1, c, cols )];
                const Vector3 fn = Vector3CrossProduct( b - a, d - a ) + Vector3CrossProduct( d - a, e - a );
                out += face != 0
                           ? fn.y * static_cast<float>( face )
                           : Vector3DotProduct(
                                 fn, ( a + b + d + e ) * 0.25f -
                                         ( mid[static_cast<size_t>( r )] + mid[static_cast<size_t>( r ) + 1] ) * 0.5f );
                n[idx( r, c, cols )] = n[idx( r, c, cols )] + fn,
                                  n[idx( r, ( c + 1 ) % cols, cols )] = n[idx( r, ( c + 1 ) % cols, cols )] + fn;
                n[idx( r + 1, ( c + 1 ) % cols, cols )] = n[idx( r + 1, ( c + 1 ) % cols, cols )] + fn,
                                                     n[idx( r + 1, c, cols )] = n[idx( r + 1, c, cols )] + fn;
            }
        const float turn = out < 0.0f ? -1.0f : 1.0f;
        // A row shrunk to a point has one normal.
        for ( int r = 0; r < rows; ++r )
        {
            float spread = 0.0f;
            for ( int c = 0; c < cols; ++c )
                spread = std::max( spread, Vector3Distance( p[idx( r, c, cols )], mid[static_cast<size_t>( r )] ) );
            if ( spread > 1e-4f ) continue;
            Vector3 sum{};
            for ( int c = 0; c < cols; ++c ) sum = sum + n[idx( r, c, cols )];
            for ( int c = 0; c < cols; ++c ) n[idx( r, c, cols )] = sum;
        }
        const size_t base = m_pos.size() / 3;
        for ( int r = 0; r < rows; ++r )
            for ( int c = 0; c < cols; ++c )
            {
                Vector3 v = n[idx( r, c, cols )] * turn;
                v = Vector3Length( v ) > 1e-12f ? Vector3Normalize( v ) : Vector3{ 0, 1, 0 };
                Vector3 q = p[idx( r, c, cols )];
                if ( arm ) q.z = 0.0f;
                vertex( q, v, s, along ? along( r ) : 0.0f );
            }
        for ( int r = 0; r + 1 < rows; ++r )
            for ( int c = 0; c < cEnd; ++c )
            {
                const size_t a = base + idx( r, c, cols ), b = base + idx( r, ( c + 1 ) % cols, cols ),
                             d = base + idx( r + 1, ( c + 1 ) % cols, cols ), e = base + idx( r + 1, c, cols );
                if ( turn > 0.0f )
                    tri( a, b, d ), tri( a, d, e );
                else
                    tri( a, d, b ), tri( a, e, d );
            }
    }

    /** @brief A ball (or an egg), the poles above and below. */
    void ball( Vector3 c, Vector3 r, int rows, int cols, const SkinS &s, float along = 0.0f )
    {
        grid(
            rows, cols, true, s,
            [&]( int i, int j )
            {
                const float el = -Pi / 2.0f + Pi * static_cast<float>( i ) / static_cast<float>( rows - 1 ),
                            az = 2.0f * Pi * static_cast<float>( j ) / static_cast<float>( cols );
                return Vector3{ c.x + r.x * std::cos( el ) * std::sin( az ), c.y + r.y * std::sin( el ),
                                c.z + r.z * std::cos( el ) * std::cos( az ) };
            },
            [along]( int ) { return along; } );
    }

    /** @brief A ring of a turned shape: its middle and its half widths. */
    struct RingS
    {
        Vector3 m_c;          ///< the middle
        float   m_rx, m_rz;   ///< half widths
    };

    /** @brief A turned shape standing upright, closed where its first and last ring shrink to a point. */
    void loft( const std::vector<RingS> &rings, int cols, const SkinS &s )
    {
        grid( static_cast<int>( rings.size() ), cols, true, s,
              [&]( int i, int j )
              {
                  const RingS &k = rings[static_cast<size_t>( i )];
                  const float  az = 2.0f * Pi * static_cast<float>( j ) / static_cast<float>( cols );
                  return Vector3{ k.m_c.x + k.m_rx * std::sin( az ), k.m_c.y, k.m_c.z + k.m_rz * std::cos( az ) };
              } );
    }

    /** @brief A tube along points, closed at its ends. */
    void tube( const std::vector<Vector3> &path, const std::vector<float> &radii, int cols, const SkinS &s )
    {
        const int n = static_cast<int>( path.size() );
        grid( n + 2, cols, true, s,
              [&]( int i, int j )
              {
                  const int     k = std::clamp( i - 1, 0, n - 1 );
                  const Vector3 t = Vector3Normalize( path[static_cast<size_t>( std::min( k + 1, n - 1 ) )] -
                                                      path[static_cast<size_t>( std::max( k - 1, 0 ) )] );
                  const Vector3 any = std::fabs( t.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 1, 0, 0 };
                  const Vector3 u = Vector3Normalize( Vector3CrossProduct( any, t ) ), v = Vector3CrossProduct( t, u );
                  const float   az = 2.0f * Pi * static_cast<float>( j ) / static_cast<float>( cols ),
                                r = i == 0 || i == n + 1 ? 0.0f : radii[static_cast<size_t>( k )];
                  return path[static_cast<size_t>( k )] + u * ( std::sin( az ) * r ) + v * ( std::cos( az ) * r );
              } );
    }

    /**
     * @brief A shell over the head's ball: hair, a hat's crown, a beard.
     * @param[in] rows    rows from the lowest to the crown
     * @param[in] cols    round it
     * @param[in] lowest  the lowest elevation of the grid (rad)
     * @param[in] s       how it is drawn
     * @param[in] reach   the radius (1: the head's skin) at an azimuth (0 in front, +-pi behind) and an elevation
     */
    void shell( int rows, int cols, float lowest, const SkinS &s, const std::function<float( float, float )> &reach )
    {
        grid( rows, cols, true, s,
              [&]( int i, int j )
              {
                  const float el =
                      lowest + ( Pi / 2.0f - lowest ) * static_cast<float>( i ) / static_cast<float>( rows - 1 );
                  float az = 2.0f * Pi * static_cast<float>( j ) / static_cast<float>( cols );
                  if ( az > Pi ) az -= 2.0f * Pi;
                  const float r = CrowdHeadR * reach( az, el );
                  return Vector3{ r * std::cos( el ) * std::sin( az ), CrowdHeadY + r * std::sin( el ),
                                  r * std::cos( el ) * std::cos( az ) };
              } );
    }

    /** @brief A flat patch seen from both sides, its corners in a row. */
    void cloth( Vector3 a, Vector3 b, Vector3 c, Vector3 d, int rows, int cols, const SkinS &s )
    {
        const Vector3 n = Vector3Normalize( Vector3CrossProduct( b - a, d - a ) );
        for ( const float side : { 1.0f, -1.0f } )
        {
            const size_t base = m_pos.size() / 3;
            for ( int i = 0; i < rows; ++i )
                for ( int j = 0; j < cols; ++j )
                {
                    const float u = static_cast<float>( j ) / static_cast<float>( cols - 1 ),
                                v = static_cast<float>( i ) / static_cast<float>( rows - 1 );
                    vertex( Vector3Lerp( Vector3Lerp( a, b, u ), Vector3Lerp( d, c, u ), v ) + n * ( 0.002f * side ),
                            n * side, s, 0.0f );
                }
            for ( int i = 0; i + 1 < rows; ++i )
                for ( int j = 0; j + 1 < cols; ++j )
                {
                    const size_t p = base + idx( i, j, cols ), q = p + 1, r = q + static_cast<size_t>( cols ),
                                 t = p + static_cast<size_t>( cols );
                    if ( side > 0.0f )
                        tri( p, q, r ), tri( p, r, t );
                    else
                        tri( p, r, q ), tri( p, t, r );
                }
        }
    }

    /** @return the mesh */
    Mesh build( bool upload ) const
    {
        Mesh m{};
        m.vertexCount = static_cast<int>( m_pos.size() / 3 );
        m.triangleCount = static_cast<int>( m_idx.size() / 3 );
        if ( m.vertexCount == 0 ) return m;
        auto keep = []( const auto &v )
        {
            using T = typename std::decay_t<decltype( v )>::value_type;
            T *q = static_cast<T *>( MemAlloc( static_cast<unsigned>( v.size() * sizeof( T ) ) ) );
            std::memcpy( q, v.data(), v.size() * sizeof( T ) );
            return q;
        };
        m.vertices = keep( m_pos ), m.normals = keep( m_nrm ), m.texcoords = keep( m_uv ), m.colors = keep( m_col ),
        m.indices = keep( m_idx );
        if ( upload ) UploadMesh( &m, false );
        return m;
    }

private:
    std::vector<float>          m_pos, m_nrm, m_uv;   ///< the vertices
    std::vector<unsigned char>  m_col;                ///< palette column, shade, part, along
    std::vector<unsigned short> m_idx;                ///< triangles

    static size_t idx( int r, int c, int cols ) { return static_cast<size_t>( r * cols + c ); }

    void vertex( Vector3 p, Vector3 n, const SkinS &s, float along )
    {
        m_pos.insert( m_pos.end(), { p.x, p.y, p.z } );
        m_nrm.insert( m_nrm.end(), { n.x, n.y, n.z } );
        m_uv.insert( m_uv.end(), { s.m_kind, s.m_line } );
        m_col.insert( m_col.end(), { static_cast<unsigned char>( s.m_role ),
                                     static_cast<unsigned char>( clampf( s.m_shade * 200.0f, 0.0f, 255.0f ) ),
                                     static_cast<unsigned char>( s.m_part ),
                                     static_cast<unsigned char>( clampf( along * 255.0f, 0.0f, 255.0f ) ) } );
    }

    void tri( size_t a, size_t b, size_t c )
    {
        m_idx.push_back( static_cast<unsigned short>( a ) ), m_idx.push_back( static_cast<unsigned short>( b ) ),
            m_idx.push_back( static_cast<unsigned short>( c ) );
    }
};

/** @return 0 below a, 1 above b, smooth between */
float step2( float a, float b, float x )
{
    const float t = clampf( ( x - a ) / ( b - a ), 0.0f, 1.0f );
    return t * t * ( 3.0f - 2.0f * t );
}

void torso( Pieces &p )
{
    const SkinS top{ ROLE_TOP, PART_BODY, fig::TOP, 1.0f, 1.0f };
    p.loft( { { { 0, 0.285f, 0 }, 0.0f, 0.0f },
              { { 0, 0.290f, 0 }, 0.090f, 0.080f },
              { { 0, 0.325f, 0 }, 0.146f, 0.130f },
              { { 0, 0.405f, 0.008f }, 0.168f, 0.154f },
              { { 0, 0.500f, 0.008f }, 0.163f, 0.148f },
              { { 0, 0.600f, 0.002f }, 0.143f, 0.124f },
              { { 0, 0.680f, 0 }, 0.118f, 0.098f },
              { { 0, 0.735f, 0 }, 0.070f, 0.066f },
              { { 0, 0.770f, 0 }, 0.045f, 0.045f },
              { { 0, 0.775f, 0 }, 0.0f, 0.0f } },
            14, top );
    // the collar
    p.loft( { { { 0, 0.700f, 0 }, 0.078f, 0.072f },
              { { 0, 0.708f, 0 }, 0.094f, 0.088f },
              { { 0, 0.734f, 0 }, 0.084f, 0.080f },
              { { 0, 0.742f, 0 }, 0.060f, 0.058f } },
            12, { ROLE_TOP2, PART_BODY, fig::PLAIN, 0.7f, 1.0f } );
}

void legs( Pieces &p, CrowdLegsE kind )
{
    const SkinS cloth{ ROLE_LEGS }, shoe{ ROLE_SHOES }, shin{ ROLE_SHIN };
    if ( kind == CrowdLegsE::SITTING )
    {
        // Cross-legged: the thighs out, the shins across. Built for hips at the standing height: the whole person sinks by CrowdSeat.
        const float g = CrowdSeat;
        p.ball( { 0, g + 0.085f, -0.01f }, { 0.150f, 0.085f, 0.135f }, 6, 12, cloth );
        for ( const float s : { 1.0f, -1.0f } )
        {
            p.tube( { { 0.06f * s, g + 0.080f, 0.02f },
                      { 0.16f * s, g + 0.085f, 0.12f },
                      { 0.235f * s, g + 0.075f, 0.175f },
                      { 0.15f * s, g + 0.055f, 0.215f + 0.01f * s },
                      { 0.02f * s, g + 0.045f, 0.215f + 0.03f * s } },
                    { 0.070f, 0.066f, 0.058f, 0.050f, 0.044f }, 8, cloth );
            p.ball( { -0.075f * s, g + 0.042f, 0.205f + 0.035f * s }, { 0.075f, 0.040f, 0.045f }, 6, 8, shoe );
        }
        return;
    }
    for ( const float s : { 1.0f, -1.0f } )
    {
        const float x = 0.068f * s;
        p.ball( { x * 1.04f, 0.038f, 0.026f }, { 0.052f, 0.040f, 0.088f }, 6, 10, shoe );
        if ( kind == CrowdLegsE::TROUSERS )
            p.loft( { { { x, 0.045f, 0.002f }, 0.0f, 0.0f },
                      { { x, 0.050f, 0.002f }, 0.053f, 0.057f },
                      { { x, 0.170f, 0.002f }, 0.057f, 0.060f },
                      { { x * 0.98f, 0.300f, 0 }, 0.070f, 0.078f },
                      { { x * 0.9f, 0.360f, 0 }, 0.070f, 0.085f } },
                    8, cloth );
        else
        {
            p.loft( { { { x, 0.045f, 0 }, 0.036f, 0.038f },
                      { { x, 0.130f, 0 }, 0.044f, 0.046f },
                      { { x, 0.250f, 0 }, 0.050f, 0.052f } },
                    8, shin );
            if ( kind == CrowdLegsE::SHORTS )
                p.loft( { { { x, 0.185f, 0.002f }, 0.040f, 0.044f },
                          { { x, 0.180f, 0.002f }, 0.066f, 0.072f },
                          { { x * 0.98f, 0.300f, 0 }, 0.074f, 0.082f },
                          { { x * 0.9f, 0.360f, 0 }, 0.072f, 0.086f } },
                        8, cloth );
        }
    }
    if ( kind == CrowdLegsE::SKIRT )
        p.loft( { { { 0, 0.160f, 0 }, 0.150f, 0.140f },
                  { { 0, 0.150f, 0 }, 0.212f, 0.200f },
                  { { 0, 0.175f, 0 }, 0.210f, 0.198f },
                  { { 0, 0.290f, 0 }, 0.172f, 0.160f },
                  { { 0, 0.385f, 0 }, 0.140f, 0.128f } },
                14, cloth );
}

void arms( Pieces &p, bool sleeves )
{
    // Built along the arm: x and y across it, z ahead of the hand; the shader bends it from the shoulder to the hand.
    for ( const int part : { PART_ARM_L, PART_ARM_R } )
    {
        const float cuff = sleeves ? 0.94f : 0.46f;
        auto        tube = [&]( float t0, float t1, float r0, float r1, const SkinS &s, int rows )
        {
            auto at = [=]( int i )
            { return t0 + ( t1 - t0 ) * static_cast<float>( std::max( i - 1, 0 ) ) / static_cast<float>( rows - 1 ); };
            p.grid(
                rows + 1, 8, true, s,
                [&]( int i, int j )
                {
                    // the first row closes the shoulder's end
                    if ( i == 0 ) return Vector3{ 0.0f, 0.0f, -0.4f * r0 };
                    const float k = static_cast<float>( i - 1 ) / static_cast<float>( rows - 1 ),
                                az = 2.0f * Pi * static_cast<float>( j ) / 8.0f, r = r0 + ( r1 - r0 ) * k;
                    return Vector3{ r * std::sin( az ), r * std::cos( az ), CrowdArm * k };
                },
                at, 0, true );
        };
        tube( 0.0f, cuff, 0.047f, sleeves ? 0.041f : 0.052f, { ROLE_TOP, part, fig::SLEEVE }, sleeves ? 8 : 5 );
        if ( !sleeves ) tube( cuff - 0.06f, 1.0f, 0.036f, 0.030f, { ROLE_SKIN, part, fig::PLAIN }, 5 );
        const float thumb = part == PART_ARM_L ? -1.0f : 1.0f;
        p.ball( { 0, 0, 0.020f }, { 0.036f, 0.042f, 0.048f }, 6, 8, { ROLE_HAND, part, fig::PLAIN }, 1.0f );
        p.ball( { 0.032f * thumb, 0.018f, 0.022f }, { 0.016f, 0.016f, 0.026f }, 5, 6,
                { ROLE_HAND, part, fig::PLAIN, 0.8f }, 1.0f );
    }
}

void head( Pieces &p )
{
    p.ball( { 0, CrowdHeadY, 0 }, { CrowdHeadR, CrowdHeadR, CrowdHeadR }, 15, 22, { ROLE_SKIN, PART_HEAD, fig::FACE } );
    p.ball( { 0, CrowdHeadY - 0.050f, CrowdHeadR * 0.985f }, { 0.021f, 0.018f, 0.021f }, 6, 8,
            { ROLE_SKIN, PART_HEAD, fig::PLAIN, 0.0f, 1.04f } );
    for ( const float s : { 1.0f, -1.0f } )
        p.ball( { s * CrowdHeadR * 0.985f, CrowdHeadY - 0.030f, -0.005f }, { 0.022f, 0.036f, 0.026f }, 6, 8,
                { ROLE_SKIN, PART_HEAD, fig::PLAIN, 0.9f, 0.97f } );
}

void hair( Pieces &p, CrowdHairE kind )
{
    const SkinS s{ ROLE_HAIR, PART_HEAD, fig::HAIR };
    // The hairline: the elevation above which there is hair, by the azimuth.
    auto line = [kind]( float az )
    {
        const float a = std::fabs( az );
        switch ( kind )
        {
        case CrowdHairE::BOB: return lerpf( 0.36f + 0.05f * std::cos( az * 9.0f ), -0.72f, step2( 0.62f, 0.86f, a ) );
        case CrowdHairE::LONG: return lerpf( 0.42f + 0.16f * az, -0.80f, step2( 0.70f, 0.95f, a ) );
        case CrowdHairE::RIM: return lerpf( 2.0f, -0.55f, step2( 1.15f, 1.35f, a ) );
        case CrowdHairE::CURLS: return lerpf( 0.46f, -0.50f, step2( 0.75f, 1.25f, a ) );
        case CrowdHairE::SHORT:
            return lerpf( 0.50f - 0.22f * az, -0.10f, step2( 0.85f, 1.15f, a ) ) - 0.42f * step2( 1.65f, 2.1f, a );
        default: return lerpf( 0.52f, -0.08f, step2( 0.80f, 1.2f, a ) ) - 0.44f * step2( 1.65f, 2.1f, a );
        }
    };
    const float thick = kind == CrowdHairE::CURLS                             ? 1.17f
                        : kind == CrowdHairE::BOB || kind == CrowdHairE::LONG ? 1.115f
                                                                              : 1.075f;
    p.shell( 15, 24, -0.95f, s,
             [&]( float az, float el )
             {
                 const float in = step2( line( az ) - 0.05f, line( az ) + 0.09f, el );
                 float       r = lerpf( 0.90f, thick, in );
                 if ( kind == CrowdHairE::RIM ) r = lerpf( r, 0.90f, step2( 0.10f, 0.26f, el ) );
                 if ( kind == CrowdHairE::CURLS )
                     r += in * 0.035f * std::sin( az * 7.0f ) * std::sin( el * 8.0f + 1.0f );
                 if ( kind == CrowdHairE::SHORT ) r += in * 0.05f * step2( 0.5f, 1.1f, el ) * std::cos( az - 0.5f );
                 if ( kind == CrowdHairE::BOB ) r += in * 0.05f * step2( 0.1f, -0.6f, el );
                 return r;
             } );
    if ( kind == CrowdHairE::LONG )
        // Down the back to the shoulders.
        p.loft( { { { 0, CrowdHeadY + 0.02f, -0.075f }, 0.185f, 0.120f },
                  { { 0, CrowdHeadY - 0.10f, -0.085f }, 0.192f, 0.115f },
                  { { 0, CrowdHeadY - 0.20f, -0.090f }, 0.175f, 0.095f },
                  { { 0, CrowdHeadY - 0.27f, -0.092f }, 0.140f, 0.070f },
                  { { 0, CrowdHeadY - 0.285f, -0.09f }, 0.0f, 0.0f } },
                14, s );
    if ( kind == CrowdHairE::BUNS )
        for ( const float k : { 1.0f, -1.0f } )
            p.ball( { 0.135f * k, CrowdHeadY + 0.175f, -0.03f }, { 0.068f, 0.066f, 0.066f }, 8, 10, s );
    if ( kind == CrowdHairE::TAIL )
    {
        p.tube( { { 0, CrowdHeadY + 0.10f, -0.17f },
                  { 0, CrowdHeadY + 0.11f, -0.245f },
                  { 0, CrowdHeadY + 0.02f, -0.290f },
                  { 0, CrowdHeadY - 0.10f, -0.275f },
                  { 0, CrowdHeadY - 0.18f, -0.25f } },
                { 0.030f, 0.046f, 0.052f, 0.040f, 0.014f }, 8, s );
        p.ball( { 0, CrowdHeadY + 0.105f, -0.195f }, { 0.036f, 0.036f, 0.018f }, 5, 8,
                { ROLE_ACC, PART_HEAD, fig::PLAIN, 0.7f } );
    }
}

void hat( Pieces &p, CrowdHatE kind )
{
    const SkinS a{ ROLE_HAT, PART_HEAD }, b{ ROLE_HAT2, PART_HEAD };
    const float y = CrowdHeadY;
    // The crown over the hair, down to a level.
    auto crown = [&]( float from, float r, float back )
    {
        p.shell( 9, 18, from - 0.28f, a,
                 [=]( float az, float el )
                 {
                     return lerpf( 0.93f, r,
                                   step2( from - 0.10f, from + 0.03f, el + back * ( 1.0f - std::cos( az ) ) * 0.5f ) );
                 } );
    };
    switch ( kind )
    {
    case CrowdHatE::CAP:
        crown( 0.36f, 1.135f, 0.22f );
        // the peak: a flat tongue in front
        for ( const int side : { 1, -1 } )
            p.grid(
                3, 9, false, a,
                [=]( int i, int j )
                {
                    const float u = ( static_cast<float>( j ) / 8.0f - 0.5f ) * 1.9f,
                                k = static_cast<float>( i ) / 2.0f, r = 0.185f + 0.125f * k * std::cos( u * 0.95f );
                    return Vector3{ r * std::sin( u ),
                                    y + 0.082f - 0.045f * k + ( side > 0 ? 0.010f * ( 1.0f - 0.6f * k ) : 0.0f ) -
                                        0.012f * u * u,
                                    r * std::cos( u ) };
                },
                nullptr, side );
        p.ball( { 0, y + 0.218f, 0 }, { 0.018f, 0.010f, 0.018f }, 4, 8, b );
        break;
    case CrowdHatE::BOBBLE:
    {
        crown( 0.24f, 1.17f, 0.35f );
        p.loft( { { { 0, y + 0.020f, -0.012f }, 0.196f, 0.198f },
                  { { 0, y + 0.026f, -0.012f }, 0.224f, 0.226f },
                  { { 0, y + 0.060f, -0.010f }, 0.230f, 0.232f },
                  { { 0, y + 0.088f, -0.008f }, 0.222f, 0.224f },
                  { { 0, y + 0.092f, -0.006f }, 0.196f, 0.198f } },
                18, b );
        p.ball( { 0, y + 0.255f, -0.01f }, { 0.056f, 0.054f, 0.056f }, 7, 10, b );
        break;
    }
    case CrowdHatE::STRAW:
    case CrowdHatE::BUCKET:
    {
        const bool  straw = kind == CrowdHatE::STRAW;
        const float w = straw ? 0.345f : 0.272f, drop = straw ? 0.012f : 0.070f;
        crown( 0.34f, 1.15f, 0.0f );
        p.loft( { { { 0, y + 0.068f, 0 }, 0.195f, 0.195f },
                  { { 0, y + 0.064f - drop, 0 }, w, w },
                  { { 0, y + 0.076f - drop, 0 }, w * 1.01f, w * 1.01f },
                  { { 0, y + 0.092f, 0 }, 0.200f, 0.200f } },
                20, a );
        p.loft( { { { 0, y + 0.086f, 0 }, 0.204f, 0.204f },
                  { { 0, y + 0.090f, 0 }, 0.212f, 0.212f },
                  { { 0, y + 0.122f, 0 }, 0.198f, 0.198f },
                  { { 0, y + 0.126f, 0 }, 0.188f, 0.188f } },
                18, { ROLE_HAT2, PART_HEAD, 0.0f, 0.5f } );
        break;
    }
    case CrowdHatE::FLATCAP:
        p.ball( { 0, y + 0.118f, 0.016f }, { 0.214f, 0.092f, 0.226f }, 8, 16, a );
        p.ball( { 0, y + 0.082f, 0.175f }, { 0.135f, 0.022f, 0.085f }, 6, 12, a );
        break;
    case CrowdHatE::POINTED:
    {
        p.loft( { { { 0, y + 0.040f, -0.01f }, 0.196f, 0.198f },
                  { { 0, y + 0.046f, -0.01f }, 0.224f, 0.226f },
                  { { 0, y + 0.074f, -0.008f }, 0.230f, 0.232f },
                  { { 0, y + 0.100f, -0.006f }, 0.222f, 0.224f },
                  { { 0, y + 0.104f, -0.004f }, 0.190f, 0.192f } },
                18, b );
        p.loft( { { { 0, y + 0.085f, -0.005f }, 0.206f, 0.208f },
                  { { 0.004f, y + 0.165f, -0.012f }, 0.172f, 0.176f },
                  { { 0.020f, y + 0.245f, -0.03f }, 0.118f, 0.122f },
                  { { 0.055f, y + 0.305f, -0.05f }, 0.074f, 0.074f },
                  { { 0.105f, y + 0.325f, -0.062f }, 0.046f, 0.040f },
                  { { 0.13f, y + 0.322f, -0.066f }, 0.0f, 0.0f } },
                14, a );
        p.ball( { 0.150f, y + 0.300f, -0.068f }, { 0.040f, 0.040f, 0.040f }, 6, 8, b );
        break;
    }
    case CrowdHatE::PARTY:
        p.loft( { { { 0.03f, y + 0.165f, 0.01f }, 0.098f, 0.098f }, { { 0.036f, y + 0.23f, 0.01f }, 0.072f, 0.072f } },
                12, a );
        p.loft( { { { 0.036f, y + 0.23f, 0.01f }, 0.072f, 0.072f }, { { 0.042f, y + 0.29f, 0.01f }, 0.048f, 0.048f } },
                12, b );
        p.loft( { { { 0.042f, y + 0.29f, 0.01f }, 0.048f, 0.048f }, { { 0.050f, y + 0.375f, 0.01f }, 0.012f, 0.012f } },
                12, a );
        p.ball( { 0.051f, y + 0.385f, 0.01f }, { 0.028f, 0.028f, 0.028f }, 6, 8, b );
        break;
    case CrowdHatE::MUFFS:
        p.tube( { { 0.205f, y + 0.00f, 0 },
                  { 0.19f, y + 0.12f, 0 },
                  { 0.115f, y + 0.205f, 0 },
                  { 0, y + 0.235f, 0 },
                  { -0.115f, y + 0.205f, 0 },
                  { -0.19f, y + 0.12f, 0 },
                  { -0.205f, y + 0.00f, 0 } },
                { 0.014f, 0.014f, 0.014f, 0.014f, 0.014f, 0.014f, 0.014f }, 6, b );
        for ( const float s : { 1.0f, -1.0f } )
            p.ball( { s * 0.212f, y - 0.028f, 0 }, { 0.040f, 0.062f, 0.060f }, 7, 10, a );
        break;
    default: break;
    }
}

void beard( Pieces &p )
{
    p.shell( 13, 24, -1.35f, { ROLE_HAIR, PART_HEAD, fig::HAIR },
             []( float az, float el )
             {
                 const float a = std::fabs( az );
                 // Below the mouth in front, up to the ears at the sides.
                 const float upper =
                     lerpf( -0.56f, -0.24f, step2( 0.26f, 0.62f, a ) ) + 0.32f * step2( 0.9f, 1.25f, a );
                 const float in =
                     ( 1.0f - step2( upper - 0.10f, upper + 0.03f, el ) ) * ( 1.0f - step2( 1.30f, 1.50f, a ) );
                 return lerpf( 0.90f, 1.10f, in );
             } );
}

void glasses( Pieces &p )
{
    const SkinS s{ ROLE_ACC, PART_HEAD, 0.0f, 0.0f };
    for ( const float k : { 1.0f, -1.0f } )
    {
        std::vector<Vector3> ring;
        std::vector<float>   r;
        for ( int i = 0; i <= 14; ++i )
        {
            const float a = 2.0f * Pi * static_cast<float>( i ) / 14.0f, q = 0.345f * k + 0.215f * std::cos( a ),
                        e = -0.115f + 0.215f * std::sin( a ), d = CrowdHeadR * 1.055f;
            ring.push_back( { d * std::cos( e ) * std::sin( q ), CrowdHeadY + d * std::sin( e ),
                              d * std::cos( e ) * std::cos( q ) } );
            r.push_back( 0.0065f );
        }
        p.tube( ring, r, 5, s );
        p.tube( { { k * 0.108f, CrowdHeadY - 0.015f, CrowdHeadR * 0.90f },
                  { k * 0.178f, CrowdHeadY - 0.012f, 0.095f },
                  { k * 0.200f, CrowdHeadY - 0.012f, 0.0f } },
                { 0.005f, 0.005f, 0.005f }, 4, s );
    }
    p.tube( { { -0.030f, CrowdHeadY - 0.018f, 0.198f },
              { 0.0f, CrowdHeadY - 0.012f, 0.203f },
              { 0.030f, CrowdHeadY - 0.018f, 0.198f } },
            { 0.005f, 0.005f, 0.005f }, 4, s );
}

void scarf( Pieces &p )
{
    const SkinS a{ ROLE_ACC }, b{ ROLE_ACC2 };
    p.loft( { { { 0, 0.690f, 0 }, 0.070f, 0.066f },
              { { 0, 0.692f, 0.004f }, 0.118f, 0.112f },
              { { 0, 0.725f, 0.006f }, 0.126f, 0.122f },
              { { 0, 0.758f, 0.004f }, 0.112f, 0.110f },
              { { 0, 0.762f, 0 }, 0.070f, 0.066f } },
            14, a );
    auto strip = [&]( float y0, float y1, float z0, float z1, const SkinS &s )
    {
        p.loft( { { { 0.058f, y1, z1 }, 0.0f, 0.0f },
                  { { 0.058f, y1, z1 }, 0.036f, 0.018f },
                  { { 0.055f, y0, z0 }, 0.034f, 0.020f },
                  { { 0.055f, y0, z0 }, 0.0f, 0.0f } },
                8, s );
    };
    strip( 0.735f, 0.600f, 0.105f, 0.142f, a );
    strip( 0.602f, 0.560f, 0.142f, 0.150f, b );
    strip( 0.562f, 0.500f, 0.150f, 0.158f, a );
}

void prop( Pieces &p, CrowdPropE kind )
{
    const SkinS a{ ROLE_PROP, PART_HELD }, b{ ROLE_PROP2, PART_HELD };
    switch ( kind )
    {
    case CrowdPropE::FLAG:
        p.tube( { { 0, -0.07f, 0.02f }, { 0, 0.18f, 0.02f }, { 0, 0.42f, 0.02f } }, { 0.008f, 0.008f, 0.008f }, 5,
                { ROLE_PROP2, PART_HELD, 0.0f, 0.5f, 0.92f } );
        p.cloth( { 0, 0.415f, 0.02f }, { -0.25f, 0.405f, 0.02f }, { -0.25f, 0.27f, 0.02f }, { 0, 0.26f, 0.02f }, 3, 7,
                 { ROLE_PROP, PART_HELD, KindCloth, 0.0f } );
        p.cloth( { -0.085f, 0.372f, 0.0225f }, { -0.165f, 0.370f, 0.0225f }, { -0.165f, 0.306f, 0.0225f },
                 { -0.085f, 0.304f, 0.0225f }, 2, 3, { ROLE_PROP2, PART_HELD, KindCloth, 0.0f } );
        p.cloth( { -0.085f, 0.372f, 0.0175f }, { -0.165f, 0.370f, 0.0175f }, { -0.165f, 0.306f, 0.0175f },
                 { -0.085f, 0.304f, 0.0175f }, 2, 3, { ROLE_PROP2, PART_HELD, KindCloth, 0.0f } );
        p.ball( { 0, 0.425f, 0.02f }, { 0.013f, 0.013f, 0.013f }, 5, 6, b );
        break;
    case CrowdPropE::CUP:
        p.loft( { { { 0, -0.012f, 0.045f }, 0.0f, 0.0f },
                  { { 0, -0.010f, 0.045f }, 0.026f, 0.026f },
                  { { 0, 0.050f, 0.045f }, 0.034f, 0.034f },
                  { { 0, 0.050f, 0.045f }, 0.027f, 0.027f } },
                10, a );
        p.loft( { { { 0, 0.044f, 0.045f }, 0.029f, 0.029f }, { { 0, 0.0442f, 0.045f }, 0.0f, 0.0f } }, 10,
                { ROLE_PROP2, PART_HELD, 0.0f, 0.0f } );
        break;
    case CrowdPropE::UMBRELLA:
    {
        p.tube( { { 0, -0.06f, 0.02f }, { 0, 0.36f, 0.02f }, { 0, 0.72f, 0.02f } }, { 0.009f, 0.008f, 0.007f }, 5,
                { ROLE_PROP2, PART_HELD, 0.0f, 0.5f, 0.8f } );
        // Eight panels, two colours in turn; the ribs' ends hang a little lower than the cloth between them.
        for ( const int side : { 1, -1 } )
            for ( int k = 0; k < 8; ++k )
            {
                const SkinS s{ k % 2 ? ROLE_PROP : ROLE_PROP2, PART_HELD, 0.0f, side < 0 ? 0.0f : 0.8f,
                               side < 0 ? 0.72f : 1.0f };
                p.grid(
                    5, 5, false, s,
                    [=]( int i, int j )
                    {
                        const float t = static_cast<float>( i ) / 4.0f, u = static_cast<float>( j ) / 4.0f,
                                    az = ( static_cast<float>( k ) + u ) * Pi / 4.0f, r = 0.43f * t;
                        return Vector3{ r * std::sin( az ),
                                        0.70f - 0.175f * t * t - 0.028f * t * std::fabs( 2.0f * u - 1.0f ) +
                                            0.002f * static_cast<float>( side ),
                                        0.02f + r * std::cos( az ) };
                    },
                    nullptr, side );
            }
        p.ball( { 0, 0.725f, 0.02f }, { 0.012f, 0.030f, 0.012f }, 5, 6, a );
        break;
    }
    case CrowdPropE::LANTERN:
        // Hangs below the hand: a frame round a warm light.
        p.tube( { { -0.022f, -0.035f, 0.03f }, { 0, 0.012f, 0.03f }, { 0.022f, -0.035f, 0.03f } },
                { 0.005f, 0.005f, 0.005f }, 4, b );
        p.loft( { { { 0, -0.030f, 0.03f }, 0.0f, 0.0f },
                  { { 0, -0.045f, 0.03f }, 0.044f, 0.044f },
                  { { 0, -0.055f, 0.03f }, 0.040f, 0.040f } },
                8, b );
        p.loft( { { { 0, -0.055f, 0.03f }, 0.033f, 0.033f },
                  { { 0, -0.095f, 0.03f }, 0.037f, 0.037f },
                  { { 0, -0.135f, 0.03f }, 0.033f, 0.033f } },
                8, { ROLE_PROP, PART_HELD, KindGlow, 0.0f } );
        p.loft( { { { 0, -0.133f, 0.03f }, 0.040f, 0.040f },
                  { { 0, -0.148f, 0.03f }, 0.044f, 0.044f },
                  { { 0, -0.150f, 0.03f }, 0.0f, 0.0f } },
                8, b );
        break;
    case CrowdPropE::PAPER:
        // A stick reaching ahead and up, a round paper lantern hanging from its tip.
        p.tube( { { 0, -0.05f, -0.03f }, { 0, 0.10f, 0.08f }, { 0, 0.24f, 0.19f } }, { 0.008f, 0.008f, 0.007f }, 5, b );
        p.tube( { { 0, 0.24f, 0.19f }, { 0, 0.20f, 0.19f }, { 0, 0.16f, 0.19f } }, { 0.003f, 0.003f, 0.003f }, 4, b );
        p.ball( { 0, 0.075f, 0.19f }, { 0.088f, 0.078f, 0.088f }, 9, 12, { ROLE_PROP, PART_HELD, KindGlow, 0.8f } );
        p.loft( { { { 0, 0.150f, 0.19f }, 0.030f, 0.030f },
                  { { 0, 0.158f, 0.19f }, 0.032f, 0.032f },
                  { { 0, 0.162f, 0.19f }, 0.0f, 0.0f } },
                8, b );
        break;
    default: break;
    }
}

void dog( Pieces &p )
{
    const SkinS fur{ ROLE_TOP }, light{ ROLE_TOP2 }, paw{ ROLE_TOP2, PART_BODY, 0.0f, 0.8f };
    // Sitting: the haunches on the ground, the chest up.
    p.tube( { { 0, 0.075f, -0.11f },
              { 0, 0.085f, -0.07f },
              { 0, 0.125f, -0.02f },
              { 0, 0.180f, 0.035f },
              { 0, 0.235f, 0.062f } },
            { 0.050f, 0.086f, 0.086f, 0.072f, 0.054f }, 10, fur );
    p.ball( { 0, 0.150f, 0.052f }, { 0.052f, 0.075f, 0.045f }, 7, 10, light );
    for ( const float s : { 1.0f, -1.0f } )
    {
        p.ball( { 0.066f * s, 0.055f, -0.055f }, { 0.042f, 0.056f, 0.066f }, 7, 8, fur );
        p.ball( { 0.076f * s, 0.018f, 0.002f }, { 0.024f, 0.018f, 0.040f }, 5, 8, paw );
        p.tube( { { 0.038f * s, 0.150f, 0.066f }, { 0.040f * s, 0.080f, 0.082f }, { 0.040f * s, 0.022f, 0.086f } },
                { 0.028f, 0.022f, 0.021f }, 7, fur );
        p.ball( { 0.040f * s, 0.017f, 0.098f }, { 0.024f, 0.017f, 0.032f }, 5, 8, paw );
    }
    p.loft( { { { 0, 0.222f, 0.052f }, 0.050f, 0.050f },
              { { 0, 0.226f, 0.054f }, 0.064f, 0.064f },
              { { 0, 0.246f, 0.060f }, 0.062f, 0.062f },
              { { 0, 0.250f, 0.062f }, 0.046f, 0.046f } },
            12, { ROLE_HAT, PART_BODY, 0.0f, 0.5f } );
}

void dogHead( Pieces &p )
{
    const SkinS fur{ ROLE_TOP, PART_HEAD }, light{ ROLE_TOP2, PART_HEAD }, dark{ ROLE_IRIS, PART_HEAD, 0.0f, 0.0f },
        ear{ ROLE_SHOES, PART_HEAD };
    p.ball( { 0, 0.310f, 0.085f }, { 0.074f, 0.070f, 0.074f }, 9, 12, fur );
    p.tube( { { 0, 0.300f, 0.120f }, { 0, 0.290f, 0.165f }, { 0, 0.287f, 0.200f } }, { 0.050f, 0.040f, 0.031f }, 9,
            light );
    p.ball( { 0, 0.302f, 0.228f }, { 0.019f, 0.015f, 0.014f }, 6, 8, dark );
    for ( const float s : { 1.0f, -1.0f } )
    {
        p.ball( { 0.033f * s, 0.330f, 0.147f }, { 0.0135f, 0.0165f, 0.009f }, 6, 8, dark );
        p.ball( { 0.029f * s, 0.336f, 0.1555f }, { 0.0045f, 0.0050f, 0.003f }, 4, 6,
                { ROLE_PROP2, PART_HEAD, 0.0f, 0.0f, 1.1f } );
        // hanging ears
        p.tube( { { 0.055f * s, 0.362f, 0.070f },
                  { 0.084f * s, 0.330f, 0.074f },
                  { 0.092f * s, 0.275f, 0.082f },
                  { 0.088f * s, 0.240f, 0.088f } },
                { 0.018f, 0.026f, 0.030f, 0.018f }, 7, ear );
    }
}

}   // namespace

Mesh crowdPiece( int piece, bool upload )
{
    Pieces p;
    auto   variant = [piece]( CrowdPieceE first ) { return piece - static_cast<int>( first ); };
    if ( piece < 0 || piece >= static_cast<int>( CrowdPieceE::COUNT ) ) return Mesh{};
    if ( piece == static_cast<int>( CrowdPieceE::TORSO ) )
        torso( p );
    else if ( piece < static_cast<int>( CrowdPieceE::ARMS_SHORT ) )
        legs( p, static_cast<CrowdLegsE>( variant( CrowdPieceE::LEGS ) ) );
    else if ( piece < static_cast<int>( CrowdPieceE::HEAD ) )
        arms( p, piece == static_cast<int>( CrowdPieceE::ARMS_LONG ) );
    else if ( piece == static_cast<int>( CrowdPieceE::HEAD ) )
        head( p );
    else if ( piece < static_cast<int>( CrowdPieceE::HAT ) )
        hair( p, static_cast<CrowdHairE>( variant( CrowdPieceE::HAIR ) ) );
    else if ( piece < static_cast<int>( CrowdPieceE::BEARD ) )
        hat( p, static_cast<CrowdHatE>( variant( CrowdPieceE::HAT ) + 1 ) );
    else if ( piece == static_cast<int>( CrowdPieceE::BEARD ) )
        beard( p );
    else if ( piece == static_cast<int>( CrowdPieceE::GLASSES ) )
        glasses( p );
    else if ( piece == static_cast<int>( CrowdPieceE::SCARF ) )
        scarf( p );
    else if ( piece < static_cast<int>( CrowdPieceE::DOG ) )
        prop( p, static_cast<CrowdPropE>( variant( CrowdPieceE::PROP ) + 1 ) );
    else if ( piece == static_cast<int>( CrowdPieceE::DOG ) )
        dog( p );
    else if ( piece == static_cast<int>( CrowdPieceE::DOG_HEAD ) )
        dogHead( p );
    else
        p.tube( { { 0, 0, 0 }, { 0, 0.03f, -0.05f }, { 0, 0.09f, -0.09f }, { 0, 0.155f, -0.10f } },
                { 0.022f, 0.020f, 0.015f, 0.008f }, 7, { ROLE_TOP, PART_HELD } );
    return p.build( upload );
}

Mesh crowdStandMesh( const CrowdStandS &s, const std::function<float( float, float )> &height, bool upload )
{
    Pieces      p;
    const float c = std::cos( s.m_yaw ), k = std::sin( s.m_yaw );
    // A place in the stand's own frame (x to its left, z ahead) on the ground, y above it; seen from the stand's middle.
    auto at = [&]( float x, float y, float z )
    {
        const float wx = s.m_at.x + x * c + z * k, wz = s.m_at.z - x * k + z * c;
        return Vector3{ wx - s.m_at.x, height( wx, wz ) + y - s.m_at.y, wz - s.m_at.z };
    };
    if ( s.m_rope )
    {
        const float z = CrowdRope, half = s.m_halfX - 0.05f;
        const int   n = std::max( 2, static_cast<int>( std::lround( half * 2.0f / 1.5f ) ) + 1 );
        for ( int i = 0; i < n; ++i )
        {
            const float   x = -half + 2.0f * half * static_cast<float>( i ) / static_cast<float>( n - 1 );
            const Vector3 g = at( x, 0.0f, z );
            p.loft( { { { g.x, g.y - 0.06f, g.z }, 0.030f, 0.030f },
                      { { g.x, g.y + 0.40f, g.z }, 0.026f, 0.026f },
                      { { g.x, g.y + 0.41f, g.z }, 0.0f, 0.0f } },
                    8, { ROLE_LEGS } );
            p.ball( { g.x, g.y + 0.425f, g.z }, { 0.040f, 0.036f, 0.040f }, 6, 10, { ROLE_TOP2 } );
            if ( i + 1 == n ) break;
            const float          x1 = -half + 2.0f * half * static_cast<float>( i + 1 ) / static_cast<float>( n - 1 );
            std::vector<Vector3> rope;
            std::vector<float>   r;
            const Vector3        a = at( x, 0.36f, z ), b = at( x1, 0.36f, z );
            for ( int j = 0; j <= 6; ++j )
            {
                const float t = static_cast<float>( j ) / 6.0f;
                Vector3     q = Vector3Lerp( a, b, t );
                q.y -= 0.10f * 4.0f * t * ( 1.0f - t );
                rope.push_back( q ), r.push_back( 0.014f );
            }
            p.tube( rope, r, 6, { ROLE_ACC, PART_BODY, 0.0f, 0.8f } );
        }
    }
    if ( s.m_picnic )
    {
        // A checked blanket that follows the ground, a basket, a plate with a cake, a flask.
        const int   nx = 10, nz = 7;
        const float hx = s.m_halfX + 0.05f, hz = s.m_halfZ - 0.02f;
        auto        cloth = [&]( float u, float v ) { return at( -hx + 2.0f * hx * u, 0.022f, -hz + 2.0f * hz * v ); };
        for ( int i = 0; i < nz; ++i )
            for ( int j = 0; j < nx; ++j )
            {
                const bool edge = i == 0 || j == 0 || i == nz - 1 || j == nx - 1;
                p.grid(
                    2, 2, false,
                    { ( i + j ) % 2 || edge ? ROLE_TOP : ROLE_TOP2, PART_BODY, 0.0f, 0.0f, edge ? 0.92f : 1.0f },
                    [&]( int a, int b )
                    { return cloth( static_cast<float>( j + b ) / nx, static_cast<float>( i + a ) / nz ); }, nullptr,
                    1 );
            }
        const Vector3 b = at( -hx + 0.28f, 0.02f, hz - 0.30f );
        p.loft( { { { b.x, b.y, b.z }, 0.0f, 0.0f },
                  { { b.x, b.y, b.z }, 0.130f, 0.105f },
                  { { b.x, b.y + 0.14f, b.z }, 0.155f, 0.125f },
                  { { b.x, b.y + 0.16f, b.z }, 0.160f, 0.130f },
                  { { b.x, b.y + 0.175f, b.z }, 0.120f, 0.095f },
                  { { b.x, b.y + 0.18f, b.z }, 0.0f, 0.0f } },
                14, { ROLE_HAIR } );
        p.tube( { { b.x - 0.14f, b.y + 0.14f, b.z },
                  { b.x - 0.10f, b.y + 0.27f, b.z },
                  { b.x, b.y + 0.32f, b.z },
                  { b.x + 0.10f, b.y + 0.27f, b.z },
                  { b.x + 0.14f, b.y + 0.14f, b.z } },
                { 0.012f, 0.012f, 0.012f, 0.012f, 0.012f }, 6, { ROLE_HAIR, PART_BODY, 0.0f, 0.9f, 0.85f } );
        const Vector3 d = at( 0.36f, 0.02f, hz - 0.28f );
        p.loft( { { { d.x, d.y, d.z }, 0.0f, 0.0f },
                  { { d.x, d.y, d.z }, 0.090f, 0.090f },
                  { { d.x, d.y + 0.012f, d.z }, 0.112f, 0.112f },
                  { { d.x, d.y + 0.014f, d.z }, 0.0f, 0.0f } },
                14, { ROLE_TOP2 } );
        p.loft( { { { d.x, d.y + 0.012f, d.z }, 0.076f, 0.076f },
                  { { d.x, d.y + 0.062f, d.z }, 0.074f, 0.074f },
                  { { d.x, d.y + 0.066f, d.z }, 0.066f, 0.066f },
                  { { d.x, d.y + 0.068f, d.z }, 0.0f, 0.0f } },
                14, { ROLE_HAT } );
        for ( int i = 0; i < 6; ++i )
        {
            const float a = Pi / 3.0f * static_cast<float>( i );
            p.ball( { d.x + 0.050f * std::cos( a ), d.y + 0.074f, d.z + 0.050f * std::sin( a ) },
                    { 0.013f, 0.012f, 0.013f }, 5, 6, { ROLE_ACC } );
        }
        const Vector3 f = at( 0.62f, 0.02f, hz - 0.24f );
        p.loft( { { { f.x, f.y, f.z }, 0.0f, 0.0f },
                  { { f.x, f.y, f.z }, 0.038f, 0.038f },
                  { { f.x, f.y + 0.17f, f.z }, 0.038f, 0.038f },
                  { { f.x, f.y + 0.185f, f.z }, 0.024f, 0.024f } },
                10, { ROLE_HAT2 } );
        p.loft( { { { f.x, f.y + 0.18f, f.z }, 0.030f, 0.030f },
                  { { f.x, f.y + 0.225f, f.z }, 0.028f, 0.028f },
                  { { f.x, f.y + 0.23f, f.z }, 0.0f, 0.0f } },
                10, { ROLE_TOP2 } );
    }
    return p.build( upload );
}

void crowdPieceFree( Mesh &m )
{
    for ( void *q :
          { static_cast<void *>( m.vertices ), static_cast<void *>( m.normals ), static_cast<void *>( m.texcoords ),
            static_cast<void *>( m.colors ), static_cast<void *>( m.indices ) } )
        if ( q ) MemFree( q );
    m = Mesh{};
}

}   // namespace evergreen
