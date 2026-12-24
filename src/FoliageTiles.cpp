/**
 * @file FoliageTiles.cpp
 * @brief The leaf texture: every picture in it painted by the program at the start.
 * @author Rene Weller
 */
#include "FoliageTiles.h"

#include "Foliage.h"
#include "Platform.h"
#include "Rng.h"

#include <rlgl.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

namespace evergreen
{

namespace
{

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

    /** @brief A twig: a thin line of a shade (warm: what it leaves in g). */
    void twig( Vector2 a, Vector2 b, float wide, float shade, float warm = 0.0f )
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
                    m_r[k] = shade, m_g[k] = warm, m_b[k] = 0.0f, m_a[k] = 1.0f;
                }
        }
    }
};

/** @return a cluster of round leaves: rings of them from the rim to the middle, all pointing outwards */
TileS broadTile( int n, Rng &rng )
{
    TileS         t( n );
    const Vector2 c = { 0.5f, 0.5f };
    const auto    ring = [&]( Vector2 at, int count, float out, float len, float shade, float stray )
    {
        const float turn = rng.range( 0.0f, 6.28f );
        for ( int k = 0; k < count; ++k )
        {
            const float a = turn + 2.0f * Pi * ( k + rng.range( -0.3f, 0.3f ) ) / count,
                        l = len * rng.range( 0.82f, 1.05f );
            t.leaf( at + Vector2{ std::cos( a ), std::sin( a ) } * ( out * rng.range( 0.75f, 1.06f ) ),
                    a + rng.range( -stray, stray ), l, l * rng.range( 0.27f, 0.34f ), shade * rng.range( 0.82f, 1.16f ),
                    rng.range( 0.0f, 0.45f ), 0.55f );
        }
    };
    // Big leaves behind all others (no gaps but at the rim), the rim, then small bunches side by side: one bunch round
    // the middle alone looks like a rosette from close by.
    ring( c, 11, 0.02f, 0.36f, 0.33f, 0.3f );
    ring( c, 21, 0.300f, 0.165f, 0.38f, 0.5f );
    const int   bunches = 6;
    const float turn = rng.range( 0.0f, 6.28f );
    for ( int b = 0; b <= bunches; ++b )
    {
        const bool    last = b == bunches;
        const float   a = turn + 2.0f * Pi * ( ( b * 5 ) % bunches ) / bunches + rng.range( -0.2f, 0.2f );
        const float   out = last ? 0.03f : rng.range( 0.18f, 0.235f ), light = rng.range( -0.05f, 0.05f );
        const Vector2 at = c + Vector2{ std::cos( a ), std::sin( a ) } * out;
        ring( at, 9, 0.052f, 0.135f, 0.47f + light, 0.5f );
        ring( at, 6, 0.018f, 0.118f, 0.58f + light, 0.5f );
        ring( at, 2, 0.0f, 0.085f, 0.68f + light, 0.6f );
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

/** @return cherry blossom: round flowers of five petals crowded together, a yellow dot in each */
TileS blossomTile( int n, Rng &rng )
{
    TileS         t( n, 0.62f );
    const Vector2 c = { 0.5f, 0.5f };
    struct RingS
    {
        int   m_count;
        float m_at;
    };
    for ( const RingS &r :
          { RingS{ 15, 0.37f }, RingS{ 12, 0.27f }, RingS{ 8, 0.17f }, RingS{ 5, 0.075f }, RingS{ 1, 0.0f } } )
    {
        const float turn = rng.range( 0.0f, 6.28f );
        for ( int k = 0; k < r.m_count; ++k )
        {
            const float   a = turn + 2.0f * Pi * ( k + rng.range( -0.25f, 0.25f ) ) / r.m_count;
            const Vector2 at = c + Vector2{ std::cos( a ), std::sin( a ) } * ( r.m_at * rng.range( 0.85f, 1.08f ) );
            const float   spin = rng.range( 0.0f, 6.28f ), len = rng.range( 0.066f, 0.086f ),
                          shade = rng.range( 0.60f, 0.82f );
            for ( int p = 0; p < 5; ++p )
                t.leaf( at, spin + 1.2566f * p, len, len * 0.40f, shade * rng.range( 0.95f, 1.05f ), 0.0f, 1.0f );
            t.leaf( at + Vector2{ -0.008f, 0.0f }, 0.0f, 0.018f, 0.009f, 0.5f, 1.0f, 1.0f );
        }
    }
    return t;
}

/** @return a pine's needles: tufts of long, stout ones spreading from a few points */
TileS needleTile( int n, Rng &rng )
{
    TileS t( n, 0.30f );
    for ( int k = 0; k < 11; ++k )
    {
        const float   a = 2.39996f * k + rng.range( -0.2f, 0.2f ), r = 0.31f * std::sqrt( ( 10.5f - k ) / 10.5f );
        const Vector2 at = { 0.5f + std::cos( a ) * r, 0.46f + std::sin( a ) * r };
        const int     count = 17;
        for ( int i = 0; i < count; ++i )
        {
            const float b = 2.0f * Pi * ( i + rng.range( -0.3f, 0.3f ) ) / count,
                        len = rng.range( 0.15f, 0.205f ) * ( 0.85f + 0.2f * std::sin( b ) );
            t.leaf( at, b, len, 0.015f, 0.42f + 0.16f * std::sin( b ) + rng.range( -0.06f, 0.06f ),
                    rng.range( 0.0f, 0.2f ), 0.9f );
        }
    }
    return t;
}

/** @return a spray of small leaves growing upwards (poplar, juniper) */
TileS sprayTile( int n, Rng &rng )
{
    TileS t( n );
    for ( int k = 0; k < 150; ++k )
    {
        // From the top down, so that the lower leaves lie before the upper ones' feet; an upright oval.
        const float f = 1.0f - k / 149.0f, y = 0.07f + 0.76f * f;
        const float wide =
            0.36f * std::sqrt( std::max( 0.0f, 1.0f - std::pow( std::fabs( f - 0.42f ) / 0.6f, 2.2f ) ) );
        const float x = rng.range( -1.0f, 1.0f ), len = rng.range( 0.10f, 0.14f );
        t.leaf( { 0.5f + x * wide, y }, 0.5f * Pi - x * 0.75f + rng.range( -0.25f, 0.25f ), len,
                len * rng.range( 0.24f, 0.31f ), rng.range( 0.38f, 0.66f ), rng.range( -0.1f, 0.25f ), 0.5f );
    }
    return t;
}

/** @return a willow's curtain: long twigs hanging from the upper edge, narrow leaves along them */
TileS willowTile( int n, Rng &rng )
{
    TileS t( n );
    for ( int k = 0; k < 8; ++k )
    {
        const float   x = 0.105f + 0.108f * ( ( k * 3 ) % 8 ) + rng.range( -0.02f, 0.02f ),
                      low = rng.range( 0.03f, 0.22f );
        const Vector2 a = { x, 0.97f }, b = { x + rng.range( -0.05f, 0.05f ), low };
        t.twig( a, b, 0.004f, 0.3f );
        const int leaves = 21;
        for ( int i = 0; i < leaves; ++i )
        {
            const Vector2 p = Vector2Lerp( a, b, ( i + rng.uniform() * 0.6f ) / leaves );
            const float   side = i % 2 == 0 ? 1.0f : -1.0f, len = rng.range( 0.10f, 0.14f );
            if ( p.x < 0.07f || p.x > 0.94f || p.y < 0.13f ) continue;
            t.leaf( p, -0.5f * Pi + side * rng.range( 0.22f, 0.62f ), len, len * 0.17f, rng.range( 0.40f, 0.66f ),
                    rng.range( 0.0f, 0.2f ), 0.1f );
        }
    }
    return t;
}

/** @return a bunch of vine leaves: big, of three lobes each, some turning */
TileS vineTile( int n, Rng &rng )
{
    TileS         t( n );
    const Vector2 c = { 0.5f, 0.5f };
    for ( int k = 0; k < 24; ++k )
    {
        const float   a = 2.39996f * k, r = 0.31f * std::sqrt( ( 23.0f - k ) / 23.0f );
        const Vector2 at = c + Vector2{ std::cos( a ), std::sin( a ) } * r;
        const float   way = k > 17 ? rng.range( 0.0f, 6.28f ) : a + rng.range( -0.9f, 0.9f ),
                      len = rng.range( 0.12f, 0.15f ), shade = rng.range( 0.38f, 0.66f ),
                      warm = rng.uniform() < 0.3f ? 0.7f : rng.range( 0.0f, 0.3f );
        for ( float lobe : { -0.95f, 0.95f, 0.0f } )
            t.leaf( at, way + lobe, len * ( lobe == 0.0f ? 1.0f : 0.8f ), len * 0.36f, shade, warm, 0.7f );
    }
    return t;
}

/** @brief Bare twigs forking from a point (snow along their upper sides goes into g). */
void fork( TileS &t, Rng &rng, Vector2 from, float angle, float len, float wide, int depth, bool snow )
{
    const Vector2 to = from + Vector2{ std::cos( angle ), std::sin( angle ) } * len;
    t.twig( from, to, wide, 0.42f );
    if ( snow && std::fabs( std::cos( angle ) ) > 0.25f )
        t.twig( from + Vector2{ 0.0f, wide * 1.1f }, to + Vector2{ 0.0f, wide * 0.8f }, wide * 0.75f, 0.8f, 1.0f );
    if ( depth <= 0 ) return;
    const int count = depth > 1 ? 3 : 2;
    for ( int k = 0; k < count; ++k )
    {
        const float   side = ( k - ( count - 1 ) * 0.5f ) * 0.62f + rng.range( -0.16f, 0.16f );
        const Vector2 at = Vector2Lerp( from, to, k == count / 2 ? 1.0f : rng.range( 0.55f, 0.95f ) );
        fork( t, rng, at, angle + side, len * rng.range( 0.66f, 0.82f ), wide * 0.72f, depth - 1, snow );
    }
}

/** @return a fan of bare twigs growing up from the middle of the lower edge */
TileS twigTile( int n, Rng &rng )
{
    TileS t( n, 0.42f );
    for ( float a : { 0.75f, 1.57f, 2.39f } )
        fork( t, rng, { 0.5f, 0.04f }, a + rng.range( -0.1f, 0.1f ), 0.24f, 0.013f, 4, true );
    return t;
}

/** @return a whole crown as the sun sees it: leaves close together in the middle, gaps and tufts to its rim (0.47 wide) */
TileS shadeTile( int n, Rng &rng, float full )
{
    TileS     t( n );
    const int heaps = 9, leaves = static_cast<int>( 46.0f * full );
    for ( int h = 0; h <= heaps; ++h )
    {
        const float   a = 2.0f * Pi * h / heaps + rng.range( -0.2f, 0.2f ),
                      out = h == heaps ? 0.0f : rng.range( 0.24f, 0.29f );
        const Vector2 c = Vector2{ 0.5f, 0.5f } + Vector2{ std::cos( a ), std::sin( a ) } * out;
        const float   r = h == heaps ? 0.24f : rng.range( 0.13f, 0.17f );
        for ( int k = 0; k < leaves * ( h == heaps ? 2 : 1 ); ++k )
        {
            const float   b = 2.39996f * k, q = r * std::sqrt( ( k + 0.5f ) / ( leaves * ( h == heaps ? 2 : 1 ) ) );
            const Vector2 p = c + Vector2{ std::cos( b ), std::sin( b ) } * q;
            t.leaf( p, h == heaps ? rng.range( 0.0f, 6.28f ) : b + rng.range( -0.8f, 0.8f ), 0.062f, 0.021f, 0.5f, 0.0f,
                    0.6f );
        }
    }
    return t;
}

/** @return a bare crown as the sun sees it: limbs from its foot, forking to its rim */
TileS bareShadeTile( int n, Rng &rng )
{
    TileS t( n );
    for ( int k = 0; k < 7; ++k )
        fork( t, rng, { 0.5f, 0.12f }, 0.35f + 2.45f * k / 6.0f + rng.range( -0.1f, 0.1f ), k % 6 == 0 ? 0.18f : 0.27f,
              0.014f, 4, false );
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

}   // namespace

Texture2D makeLeafTexture( int size )
{
    const int          tile = size / LeafTilesAcross, tiles = LeafTilesAcross * LeafTilesDown;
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
        else if ( k >= TILE_WILLOW && k < TILE_WILLOW + 2 )
            out = willowTile( tile, rng );
        else if ( k >= TILE_BLOSSOM && k < TILE_BLOSSOM + 2 )
            out = blossomTile( tile, rng );
        else if ( k >= TILE_TWIGS && k < TILE_TWIGS + 2 )
            out = twigTile( tile, rng );
        else if ( k >= TILE_SHADE && k < TILE_SHADE + 2 )
            out = shadeTile( tile, rng, 1.0f );
        else if ( k == TILE_SHADE_AIRY )
            out = shadeTile( tile, rng, 0.6f );
        else if ( k == TILE_SHADE_BARE )
            out = bareShadeTile( tile, rng );
        else if ( k >= TILE_NEEDLES && k < TILE_NEEDLES + 2 )
            out = needleTile( tile, rng );
        else if ( k >= TILE_VINE && k < TILE_VINE + 2 )
            out = vineTile( tile, rng );
        else if ( k >= TILE_SPRAY && k < TILE_SPRAY + 2 )
            out = sprayTile( tile, rng );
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
    // Down to one pixel (a copy that would be missing makes the whole texture count as unfinished).
    for ( int w = size, h = size * 2; h >= 1; h /= 2, ++mips )
    {
        const int    n = std::max( 1, w / LeafTilesAcross );
        const size_t at = data.size();
        data.resize( at + static_cast<size_t>( w ) * h * 4 );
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
                    const int px = ( k % LeafTilesAcross ) * n + x, py = ( k / LeafTilesAcross ) * n + y;
                    if ( px >= w || py >= h ) continue;   // the last copies are smaller than the tiles' grid
                    unsigned char *q = &data[at + ( static_cast<size_t>( py ) * w + px ) * 4];
                    const size_t   s = static_cast<size_t>( y ) * t.m_n + x;
                    auto           b = []( float v )
                    { return static_cast<unsigned char>( 255.0f * clampf( v, 0.0f, 1.0f ) + 0.5f ); };
                    q[0] = b( t.m_r[s] ), q[1] = b( t.m_g[s] ), q[2] = b( t.m_b[s] ), q[3] = b( t.m_a[s] * lo );
                }
        }
        for ( TileS &t : level ) t = halved( t );
        w = std::max( 1, w / 2 );
    }
    if ( const std::string dump = debugSwitch( "leafdump" ); !dump.empty() )
    {
        Image img = { data.data(), size, size * 2, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        ExportImage( img, dump.c_str() );
    }
    Texture2D t = {};
    t.id = rlLoadTexture( data.data(), size, size * 2, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, mips );
    t.width = size;
    t.height = size * 2;
    t.mipmaps = mips;
    t.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    SetTextureFilter( t, TEXTURE_FILTER_TRILINEAR );
    SetTextureWrap( t, TEXTURE_WRAP_CLAMP );
    return t;
}

}   // namespace evergreen
