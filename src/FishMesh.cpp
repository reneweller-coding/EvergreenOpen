/**
 * @file FishMesh.cpp
 * @brief The catches and the tackle, made in code: a fish is a loft of ellipses along its length with its colours
 *        painted by where on the body a point lies, thin fins on it, a mouth, two eyes with a sparkle.
 * @author Rene Weller
 */
#include "FishMesh.h"

#include "CritterSculpt.h"
#include "Critters.h"
#include "MeshBuilder.h"

#include <cmath>
#include <functional>
#include <vector>

namespace evergreen
{

namespace
{

/** @brief A cut through the body: where, half its height and width, its middle's height. */
struct CutS
{
    float m_z, m_h, m_w, m_y;
};

/** @brief A body's outline and paint. */
struct LoftS
{
    std::vector<CutS> m_cuts;   ///< from the tail's root to the snout

    /** @return the cut at z (smooth through the given ones) */
    CutS at( float z ) const
    {
        const auto &c = m_cuts;
        size_t      i = 0;
        while ( i + 2 < c.size() && z > c[i + 1].m_z ) ++i;
        const float t = clampf( ( z - c[i].m_z ) / std::max( 1e-4f, c[i + 1].m_z - c[i].m_z ), 0.0f, 1.0f );
        const CutS &p0 = c[i > 0 ? i - 1 : i], &p1 = c[i], &p2 = c[i + 1], &p3 = c[std::min( i + 2, c.size() - 1 )];
        auto        cr = [t]( float a, float b, float d, float e )
        {
            return 0.5f * ( 2.0f * b + ( d - a ) * t + ( 2.0f * a - 5.0f * b + 4.0f * d - e ) * t * t +
                            ( 3.0f * b - a - 3.0f * d + e ) * t * t * t );
        };
        return { z, std::max( 0.002f, cr( p0.m_h, p1.m_h, p2.m_h, p3.m_h ) ),
                 std::max( 0.002f, cr( p0.m_w, p1.m_w, p2.m_w, p3.m_w ) ), cr( p0.m_y, p1.m_y, p2.m_y, p3.m_y ) };
    }

    /** @return a point of the skin: z along, a round the body (0 the back, pi the belly, + the left side) */
    Vector3 skin( float z, float a, float out = 0.0f ) const
    {
        const CutS k = at( z );
        return { std::sin( a ) * ( k.m_w + out ), k.m_y + std::cos( a ) * ( k.m_h + out ), z };
    }
};

/// Paint: z along the body (-0.5 .. 0.5), v 1 the back .. -1 the belly, a round the body (rad).
using PaintFn = std::function<Color( float z, float v, float a )>;

/** @brief The body's skin. */
void loft( MeshBuilder &mb, const LoftS &l, const PaintFn &paint, int along = 44, int round = 26 )
{
    const float z0 = l.m_cuts.front().m_z, z1 = l.m_cuts.back().m_z;
    auto        put = [&]( int i, int j )
    {
        // closer cuts towards the snout
        const float   u = static_cast<float>( i ) / along, z = lerpf( z0, z1, 1.0f - std::pow( 1.0f - u, 1.25f ) );
        const float   a = 2.0f * Pi * j / round, e = 0.004f;
        const Vector3 p = l.skin( z, a );
        const Vector3 du = l.skin( std::min( z + e, z1 ), a ) - l.skin( std::max( z - e, z0 ), a ),
                      dv = l.skin( z, a + 0.03f ) - l.skin( z, a - 0.03f );
        Vector3       n = Vector3CrossProduct( du, dv );
        const Vector3 out = { std::sin( a ), std::cos( a ), 0.0f };
        n = Vector3Length( n ) > 1e-9f ? Vector3Normalize( n ) : out;
        if ( Vector3DotProduct( n, out ) < 0.0f ) n = n * -1.0f;
        if ( i == along ) n = { 0.0f, 0.0f, 1.0f };
        mb.vertex( p, n, paint( z, std::cos( a ), a <= Pi ? a : a - 2.0f * Pi ) );
    };
    for ( int i = 0; i < along; ++i )
        for ( int j = 0; j < round; ++j )
        {
            put( i, j ), put( i + 1, j ), put( i + 1, j + 1 );
            put( i, j ), put( i + 1, j + 1 ), put( i, j + 1 );
        }
}

/**
 * @brief A thin fin: a fan from its root to its edge points, both sides, ribbed.
 * @param[in] root  the root's two ends
 * @param[in] edge  the outer edge from the first end to the other
 * @param[in] c     its colour at the root
 * @param[in] c2    ... at the edge
 */
void fin( MeshBuilder &mb, Vector3 r0, Vector3 r1, const std::vector<Vector3> &edge, Color c, Color c2 )
{
    const int     n = static_cast<int>( edge.size() ) - 1;
    const Vector3 nn = Vector3Normalize( Vector3CrossProduct( edge[static_cast<size_t>( n / 2 )] - r0, r1 - r0 ) );
    auto          tri = [&]( Vector3 a, Vector3 b, Vector3 d, Color ca, Color cb, Color cd )
    {
        const Vector3 f = Vector3CrossProduct( b - a, d - a );
        const Vector3 s = Vector3DotProduct( f, nn ) > 0.0f ? nn : nn * -1.0f;
        const Vector3 o = s * 0.004f;
        mb.vertex( a + o, s, ca ), mb.vertex( b + o, s, cb ), mb.vertex( d + o, s, cd );
        mb.vertex( a - o, s * -1.0f, ca ), mb.vertex( d - o, s * -1.0f, cd ), mb.vertex( b - o, s * -1.0f, cb );
    };
    for ( int i = 0; i < n; ++i )
    {
        const float   t0 = static_cast<float>( i ) / n, t1 = static_cast<float>( i + 1 ) / n;
        const Vector3 a = Vector3Lerp( r0, r1, t0 ), b = Vector3Lerp( r0, r1, t1 );
        const float   rib = i % 2 ? 0.90f : 1.0f;
        const Color   ca = scaleColor( c, rib ), cb = scaleColor( c2, rib );
        tri( a, edge[static_cast<size_t>( i )], edge[static_cast<size_t>( i ) + 1], ca, cb, cb );
        tri( a, edge[static_cast<size_t>( i ) + 1], b, ca, cb, ca );
    }
}

/** @brief A fin standing on the back or hanging from the belly between two places; h its height along it (0..1). */
void ridge( MeshBuilder &mb, const LoftS &l, bool back, float z0, float z1, const std::function<float( float )> &h,
            float lean, Color c, Color c2, int n = 9 )
{
    std::vector<Vector3> e;
    const float          sg = back ? 1.0f : -1.0f;
    auto                 on = [&]( float z )
    {
        const CutS k = l.at( z );
        return Vector3{ 0.0f, k.m_y + sg * ( k.m_h - 0.008f ), z };
    };
    for ( int i = 0; i <= n; ++i )
    {
        const float t = static_cast<float>( i ) / n, z = lerpf( z0, z1, t );
        e.push_back( on( z ) + Vector3{ 0.0f, sg * h( t ), -lean * h( t ) } );
    }
    // in short pieces, so that the root follows the body
    for ( int i = 0; i < n; i += 3 )
    {
        const int j = std::min( n, i + 3 );
        fin( mb, on( lerpf( z0, z1, static_cast<float>( i ) / n ) ), on( lerpf( z0, z1, static_cast<float>( j ) / n ) ),
             { e.begin() + i, e.begin() + j + 1 }, c, c2 );
    }
}

/** @brief The tail fin: two lobes, forked or rounded. */
void tail( MeshBuilder &mb, const LoftS &l, float len, float spread, float fork, Color c, Color c2 )
{
    const CutS           k = l.at( l.m_cuts.front().m_z );
    const float          z = k.m_z + 0.02f;
    std::vector<Vector3> e;
    const int            n = 12;
    for ( int i = 0; i <= n; ++i )
    {
        const float t = 2.0f * i / n - 1.0f, a = std::fabs( t );
        e.push_back( { 0.0f, k.m_y + spread * t,
                       z - len * ( 1.0f - fork * ( 1.0f - std::pow( a, 1.4f ) ) - 0.25f * std::pow( a, 6.0f ) ) } );
    }
    fin( mb, { 0.0f, k.m_y - k.m_h * 0.9f, z }, { 0.0f, k.m_y + k.m_h * 0.9f, z }, e, c, c2 );
}

/** @brief A pair of paddle fins at the sides (breast, belly). */
void paddles( MeshBuilder &mb, const LoftS &l, float z, float a, float len, float wide, float out, float down, Color c,
              Color c2 )
{
    for ( float sd : { 1.0f, -1.0f } )
    {
        const Vector3 r0 = l.skin( z + wide * 0.4f, sd * a, -0.006f ), r1 = l.skin( z - wide * 0.4f, sd * a, -0.006f );
        const Vector3 dir = Vector3Normalize( { sd * out, -down, -0.75f } ), across = Vector3{ 0.0f, 0.0f, -1.0f };
        std::vector<Vector3> e;
        for ( int i = 0; i <= 6; ++i )
        {
            const float t = i / 6.0f;
            e.push_back( Vector3Lerp( r0, r1, t ) +
                         dir * ( len * ( 0.35f + 0.65f * std::sin( ( 0.12f + 0.80f * t ) * Pi ) ) ) +
                         across * ( ( t - 0.3f ) * wide * 0.6f ) );
        }
        fin( mb, r0, r1, e, c, c2 );
    }
}

/** @brief The eyes: a light ring, a dark ball with two sparkles; big and kind. */
void eyes( MeshBuilder &body, MeshBuilder &eye, const LoftS &l, float z, float a, float r, Color ring )
{
    for ( float sd : { 1.0f, -1.0f } )
    {
        const Vector3 p = l.skin( z, sd * a, -r * 0.28f );
        const Vector3 n = Vector3Normalize( { sd * std::sin( a ), std::cos( a ) * 0.8f, 0.22f } );
        blob( body, p, { r * 1.02f, r * 1.22f, r * 1.22f }, ring, scaleColor( ring, 0.86f ), 12, 7 );
        blob( eye, p + n * ( r * 0.45f ), { r * 0.80f, r * 0.92f, r * 0.92f }, { 40, 32, 34, 255 }, { 74, 56, 52, 255 },
              12, 8 );
        blob( eye, p + n * ( r * 1.12f ) + Vector3{ 0.0f, r * 0.34f, r * 0.26f }, { r * 0.26f, r * 0.30f, r * 0.30f },
              WHITE, WHITE, 8, 5 );
        blob( eye, p + n * ( r * 1.18f ) + Vector3{ 0.0f, -r * 0.30f, -r * 0.22f }, { r * 0.13f, r * 0.14f, r * 0.14f },
              WHITE, WHITE, 6, 4 );
    }
}

/** @brief A smile round the snout. */
void mouth( MeshBuilder &mb, const LoftS &l, float len, float a, Color c, float r = 0.0055f )
{
    const float z1 = l.m_cuts.back().m_z;
    Vector3     prev{};
    for ( int i = 0; i <= 14; ++i )
    {
        const float   t = 2.0f * i / 14.0f - 1.0f;   // from the left corner round the front to the right one
        const float   z = z1 - 0.004f - len * std::pow( std::fabs( t ), 1.6f );
        const Vector3 p =
            l.skin( z, ( t < 0.0f ? -1.0f : 1.0f ) * ( a - 0.22f * std::fabs( t ) * std::fabs( t ) ), 0.001f );
        if ( i > 0 ) mb.tube( prev, p, r, 5, c );
        prev = p;
    }
}

/** @brief A barbel: a soft bent thread. */
void barbel( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, float r, Color k )
{
    Vector3 prev = a;
    for ( int i = 1; i <= 7; ++i )
    {
        const float   t = i / 7.0f, s = 1.0f - t;
        const Vector3 p = a * ( s * s ) + b * ( 2.0f * s * t ) + c * ( t * t );
        mb.tube( prev, p, r * ( 1.15f - 0.75f * t ), 5, k );
        prev = p;
    }
}

/** @return 0 .. 1 noise that stays put */
float grain( float x, float y )
{
    const float s = std::sin( x * 127.1f + y * 311.7f ) * 43758.547f;
    return s - std::floor( s );
}

/** @return how much a point lies in one of the spots of a jittered grid (0 .. 1) */
float spots( float x, float y, float size, float r, float share )
{
    const float gx = std::floor( x / size ), gy = std::floor( y / size );
    float       w = 0.0f;
    for ( int i = -1; i <= 1; ++i )
        for ( int j = -1; j <= 1; ++j )
        {
            const float cx = gx + i, cy = gy + j;
            if ( grain( cx + 3.0f, cy * 1.7f ) > share ) continue;
            const float px = ( cx + 0.25f + 0.5f * grain( cx, cy ) ) * size,
                        py = ( cy + 0.25f + 0.5f * grain( cy, cx + 9.0f ) ) * size;
            w = std::max( w, clampf( ( r - std::hypot( x - px, y - py ) ) / ( r * 0.45f ), 0.0f, 1.0f ) );
        }
    return w;
}

/** @return back over side over belly, soft */
Color threeTone( Color back, Color side, Color belly, float v )
{
    return v > 0.0f ? mixColor( side, back, clampf( ( v - 0.25f ) / 0.45f, 0.0f, 1.0f ) )
                    : mixColor( side, belly, clampf( ( -v - 0.15f ) / 0.45f, 0.0f, 1.0f ) );
}

/** @brief One of the real fish. */
void swimmer( FishE f, MeshBuilder &b, MeshBuilder &e, float &under )
{
    LoftS       l;
    const Color line = { 70, 50, 48, 255 };
    // a standard comic fish: a round head, a thick shoulder, a slim tail
    auto shape = [&]( float h, float w, float snout = 0.10f, float rootH = 0.035f )
    {
        l.m_cuts = { { -0.34f, rootH, rootH * 0.55f, 0.0f },
                     { -0.22f, h * 0.42f, w * 0.45f, 0.0f },
                     { -0.04f, h * 0.86f, w * 0.85f, 0.0f },
                     { 0.14f, h, w, 0.0f },
                     { 0.30f, h * 0.90f, w * 0.98f, -0.004f },
                     { 0.42f, h * 0.60f, w * 0.75f, -0.012f },
                     { 0.485f, h * 0.26f + snout * 0.1f, w * 0.40f, -0.018f },
                     { 0.505f, 0.006f, 0.006f, -0.018f } };
        under = h;
    };
    switch ( f )
    {
    case FishE::ROACH:
    {
        shape( 0.165f, 0.085f );
        const Color back = { 92, 128, 142, 255 }, side = { 206, 220, 224, 255 }, belly = { 248, 246, 238, 255 },
                    red = { 226, 92, 62, 255 }, red2 = { 244, 142, 96, 255 };
        loft( b, l,
              [&]( float z, float v, float a )
              {
                  return scaleColor(
                      threeTone( back, side, belly, v ),
                      std::fmod(
                          std::fabs( z * 22.0f + ( std::fmod( std::fabs( a * 5.0f ), 2.0f ) < 1.0f ? 0.5f : 0.0f ) ),
                          1.0f ) < 0.22f &&
                              z < 0.24f
                          ? 0.93f
                          : 1.0f );
              } );
        ridge(
            b, l, true, 0.02f, 0.18f, []( float t ) { return 0.10f * std::sin( ( 0.12f + 0.88f * t ) * Pi ) + 0.012f; },
            0.7f, back, red );
        ridge(
            b, l, false, -0.20f, -0.06f, []( float t ) { return 0.07f * std::sin( ( 0.1f + 0.8f * t ) * Pi ); }, 0.6f,
            red2, red );
        paddles( b, l, 0.20f, 2.25f, 0.11f, 0.07f, 0.8f, 0.5f, red2, red );
        paddles( b, l, 0.02f, 2.70f, 0.09f, 0.06f, 0.5f, 0.9f, red2, red );
        tail( b, l, 0.17f, 0.15f, 0.42f, { 214, 120, 90, 255 }, red );
        eyes( b, e, l, 0.375f, 1.16f, 0.036f, { 250, 214, 120, 255 } );
        mouth( b, l, 0.045f, 1.95f, line );
        break;
    }
    case FishE::PERCH:
    {
        shape( 0.185f, 0.095f );
        const Color back = { 84, 112, 60, 255 }, side = { 190, 186, 88, 255 }, belly = { 250, 240, 206, 255 },
                    red = { 232, 98, 44, 255 }, red2 = { 246, 150, 72, 255 };
        loft( b, l,
              [&]( float z, float v, float )
              {
                  const float bar = clampf( ( std::sin( z * 38.0f + 0.4f ) - 0.35f ) * 3.0f, 0.0f, 1.0f ) *
                                    clampf( ( v + 0.45f ) * 2.2f, 0.0f, 1.0f ) * ( z < 0.28f ? 1.0f : 0.0f );
                  return mixColor( threeTone( back, side, belly, v ), { 52, 74, 44, 255 }, bar * 0.85f );
              } );
        // the spiny first fin, the soft second one
        ridge(
            b, l, true, 0.04f, 0.27f,
            []( float t )
            {
                return ( 0.05f + 0.09f * std::sin( ( 0.25f + 0.6f * t ) * Pi ) ) *
                       ( 0.75f + 0.25f * std::fabs( std::cos( t * 9.0f * Pi ) ) ) *
                       std::min( 1.0f, 6.0f * ( 1.0f - t ) + 0.1f );
            },
            0.55f, { 110, 130, 80, 255 }, { 160, 170, 116, 255 }, 18 );
        ridge( b, l, true, -0.18f, 0.01f, []( float t ) { return 0.09f * std::sin( ( 0.15f + 0.75f * t ) * Pi ); },
               0.6f, { 140, 150, 80, 255 }, { 196, 190, 120, 255 } );
        ridge(
            b, l, false, -0.18f, -0.05f, []( float t ) { return 0.08f * std::sin( ( 0.1f + 0.8f * t ) * Pi ); }, 0.6f,
            red2, red );
        paddles( b, l, 0.19f, 2.15f, 0.11f, 0.07f, 0.9f, 0.45f, red2, { 250, 190, 110, 255 } );
        paddles( b, l, 0.10f, 2.70f, 0.11f, 0.07f, 0.5f, 0.9f, red2, red );
        tail( b, l, 0.16f, 0.14f, 0.28f, red2, red );
        eyes( b, e, l, 0.38f, 1.12f, 0.038f, { 246, 196, 90, 255 } );
        mouth( b, l, 0.055f, 1.9f, line );
        break;
    }
    case FishE::CARP:
    {
        shape( 0.205f, 0.125f );
        const Color back = { 122, 88, 44, 255 }, side = { 214, 162, 74, 255 }, belly = { 250, 226, 170, 255 },
                    f1 = { 176, 112, 60, 255 }, f2 = { 210, 142, 84, 255 };
        loft(
            b, l,
            [&]( float z, float v, float a )
            {
                // big scales: rows of arcs
                const float row = a * 4.2f,
                            zz = z * 15.0f + ( std::fmod( std::floor( std::fabs( row ) ), 2.0f ) < 1.0f ? 0.5f : 0.0f );
                const float fx = zz - std::floor( zz ), fy = std::fabs( row ) - std::floor( std::fabs( row ) ) - 0.5f;
                const bool  rim = z < 0.24f && fx < 0.24f + 0.30f * fy * fy * 4.0f;
                return scaleColor( threeTone( back, side, belly, v ), rim ? 0.80f : 1.04f );
            },
            60, 34 );
        ridge(
            b, l, true, -0.16f, 0.17f, []( float t )
            { return 0.055f + 0.065f * t * t * ( t < 0.93f ? 1.0f : 0.4f ) + 0.0f * t; }, 0.6f, f1, f2, 12 );
        ridge(
            b, l, false, -0.19f, -0.08f, []( float t ) { return 0.09f * std::sin( ( 0.1f + 0.8f * t ) * Pi ); }, 0.6f,
            f1, f2 );
        paddles( b, l, 0.21f, 2.25f, 0.13f, 0.08f, 0.8f, 0.5f, f1, f2 );
        paddles( b, l, 0.02f, 2.70f, 0.10f, 0.07f, 0.5f, 0.9f, f1, f2 );
        tail( b, l, 0.18f, 0.17f, 0.40f, f1, f2 );
        eyes( b, e, l, 0.385f, 1.10f, 0.034f, { 252, 224, 150, 255 } );
        mouth( b, l, 0.035f, 2.05f, line, 0.007f );
        for ( float sd : { 1.0f, -1.0f } )
            barbel( b, l.skin( 0.468f, sd * 1.95f ),
                    l.skin( 0.468f, sd * 1.95f ) + Vector3{ sd * 0.03f, -0.02f, 0.02f },
                    l.skin( 0.46f, sd * 1.95f ) + Vector3{ sd * 0.035f, -0.075f, -0.005f }, 0.007f,
                    { 226, 176, 100, 255 } );
        break;
    }
    case FishE::PIKE:
    {
        l.m_cuts = { { -0.37f, 0.030f, 0.018f, 0.0f },   { -0.24f, 0.062f, 0.045f, 0.0f },
                     { 0.00f, 0.095f, 0.072f, 0.0f },    { 0.16f, 0.098f, 0.076f, 0.0f },
                     { 0.28f, 0.084f, 0.070f, 0.0f },    { 0.38f, 0.050f, 0.056f, -0.010f },
                     { 0.47f, 0.028f, 0.046f, -0.020f }, { 0.497f, 0.018f, 0.030f, -0.022f },
                     { 0.505f, 0.005f, 0.008f, -0.022f } };
        under = 0.095f;
        const Color back = { 74, 98, 52, 255 }, side = { 132, 152, 74, 255 }, belly = { 246, 240, 210, 255 },
                    f1 = { 168, 118, 62, 255 }, f2 = { 206, 156, 92, 255 };
        loft(
            b, l,
            [&]( float z, float v, float a )
            {
                const float s = z < 0.30f ? spots( z, a * 0.09f, 0.055f, 0.019f, 0.8f ) *
                                                clampf( ( v + 0.55f ) * 3.0f, 0.0f, 1.0f ) *
                                                clampf( ( 0.8f - v ) * 4.0f, 0.0f, 1.0f )
                                          : 0.0f;
                return mixColor( threeTone( back, side, belly, v ), { 226, 224, 150, 255 }, s * 0.9f );
            },
            64, 34 );
        ridge(
            b, l, true, -0.30f, -0.15f, []( float t ) { return 0.09f * std::sin( ( 0.12f + 0.75f * t ) * Pi ); }, 0.6f,
            f1, f2 );
        ridge(
            b, l, false, -0.30f, -0.16f, []( float t ) { return 0.08f * std::sin( ( 0.12f + 0.75f * t ) * Pi ); }, 0.6f,
            f1, f2 );
        paddles( b, l, 0.24f, 2.3f, 0.09f, 0.06f, 0.8f, 0.5f, f1, f2 );
        paddles( b, l, -0.02f, 2.7f, 0.08f, 0.06f, 0.5f, 0.9f, f1, f2 );
        tail( b, l, 0.14f, 0.11f, 0.45f, f1, f2 );
        eyes( b, e, l, 0.345f, 0.86f, 0.027f, { 250, 214, 96, 255 } );
        mouth( b, l, 0.115f, 1.92f, line, 0.005f );
        break;
    }
    case FishE::TROUT:
    {
        shape( 0.135f, 0.080f, 0.1f, 0.040f );
        const Color back = { 120, 98, 58, 255 }, side = { 214, 176, 96, 255 }, belly = { 252, 240, 206, 255 },
                    f1 = { 204, 156, 90, 255 }, f2 = { 232, 192, 124, 255 };
        loft(
            b, l,
            [&]( float z, float v, float a )
            {
                const float up = clampf( ( v + 0.25f ) * 4.0f, 0.0f, 1.0f );
                Color       c = mixColor( threeTone( back, side, belly, v ), { 74, 54, 44, 255 },
                                          spots( z, a * 0.11f, 0.062f, 0.015f, 0.75f ) * up * 0.9f );
                return mixColor( c, { 232, 78, 54, 255 },
                                 spots( z + 0.03f, a * 0.11f + 0.4f, 0.075f, 0.017f, 0.55f ) *
                                     clampf( ( 0.45f - std::fabs( v ) ) * 5.0f, 0.0f, 1.0f ) *
                                     ( z < 0.3f ? 1.0f : 0.0f ) );
            },
            64, 36 );
        ridge(
            b, l, true, -0.02f, 0.13f, []( float t ) { return 0.09f * std::sin( ( 0.15f + 0.75f * t ) * Pi ); }, 0.6f,
            f1, f2 );
        ridge(
            b, l, true, -0.25f, -0.20f, []( float t ) { return 0.035f * std::sin( ( 0.2f + 0.7f * t ) * Pi ); }, 0.9f,
            f1, { 236, 120, 80, 255 }, 3 );
        ridge(
            b, l, false, -0.20f, -0.10f, []( float t ) { return 0.065f * std::sin( ( 0.1f + 0.8f * t ) * Pi ); }, 0.6f,
            f1, f2 );
        paddles( b, l, 0.21f, 2.3f, 0.10f, 0.06f, 0.8f, 0.5f, f1, f2 );
        paddles( b, l, -0.02f, 2.7f, 0.08f, 0.06f, 0.5f, 0.9f, f1, f2 );
        tail( b, l, 0.14f, 0.13f, 0.20f, f1, f2 );
        eyes( b, e, l, 0.375f, 1.06f, 0.033f, { 252, 226, 150, 255 } );
        mouth( b, l, 0.075f, 1.95f, line );
        break;
    }
    case FishE::CATFISH:
    {
        l.m_cuts = { { -0.44f, 0.018f, 0.010f, 0.0f },    { -0.30f, 0.045f, 0.026f, 0.0f },
                     { -0.08f, 0.072f, 0.055f, -0.004f }, { 0.10f, 0.092f, 0.088f, -0.006f },
                     { 0.26f, 0.098f, 0.122f, -0.008f },  { 0.38f, 0.080f, 0.130f, -0.014f },
                     { 0.465f, 0.048f, 0.105f, -0.020f }, { 0.495f, 0.022f, 0.066f, -0.022f },
                     { 0.505f, 0.006f, 0.020f, -0.022f } };
        under = 0.098f;
        const Color back = { 66, 74, 84, 255 }, side = { 104, 112, 112, 255 }, belly = { 236, 226, 206, 255 },
                    f1 = { 82, 86, 94, 255 }, f2 = { 124, 126, 126, 255 };
        loft(
            b, l,
            [&]( float z, float v, float a )
            {
                return mixColor( threeTone( back, side, belly, v + 0.1f ), { 58, 62, 70, 255 },
                                 spots( z, a * 0.12f, 0.08f, 0.030f, 0.7f ) *
                                     clampf( ( v + 0.3f ) * 3.0f, 0.0f, 1.0f ) * 0.55f );
            },
            56, 32 );
        ridge(
            b, l, true, 0.10f, 0.16f, []( float t ) { return 0.055f * std::sin( ( 0.2f + 0.7f * t ) * Pi ); }, 0.7f, f1,
            f2, 3 );
        ridge(
            b, l, false, -0.40f, 0.02f, []( float t )
            { return 0.050f * std::min( 1.0f, 5.0f * t + 0.3f ) * std::min( 1.0f, 5.0f * ( 1.0f - t ) + 0.2f ); }, 0.4f,
            f1, f2, 15 );
        paddles( b, l, 0.21f, 2.0f, 0.11f, 0.07f, 1.0f, 0.3f, f1, f2 );
        tail( b, l, 0.09f, 0.065f, -0.15f, f1, f2 );
        eyes( b, e, l, 0.415f, 0.92f, 0.024f, { 240, 206, 120, 255 } );
        mouth( b, l, 0.075f, 1.80f, { 60, 46, 48, 255 }, 0.0065f );
        for ( float sd : { 1.0f, -1.0f } )
        {
            const Vector3 r = l.skin( 0.475f, sd * 1.35f );
            barbel( b, r, r + Vector3{ sd * 0.14f, 0.05f, 0.05f }, r + Vector3{ sd * 0.24f, -0.05f, -0.06f }, 0.010f,
                    side );
            const Vector3 q = l.skin( 0.45f, sd * 2.6f );
            barbel( b, q, q + Vector3{ sd * 0.02f, -0.05f, 0.03f }, q + Vector3{ sd * 0.03f, -0.09f, -0.01f }, 0.006f,
                    belly );
        }
        break;
    }
    case FishE::KOI:
    {
        shape( 0.160f, 0.120f );
        const Color white = { 254, 248, 240, 255 }, orange = { 240, 104, 44, 255 }, black = { 62, 56, 66, 255 },
                    f1 = { 255, 246, 236, 255 }, f2 = { 255, 214, 190, 255 };
        loft(
            b, l,
            [&]( float z, float v, float a )
            {
                // patches: a cap on the head, a saddle, one before the tail; a few ink spots
                auto patch = [&]( float pz, float pa, float rz, float ra )
                {
                    return clampf( ( 1.0f - std::hypot( ( z - pz ) / rz, ( a - pa ) / ra ) -
                                     0.12f * std::sin( z * 60.0f + a * 4.0f ) ) *
                                       5.0f,
                                   0.0f, 1.0f );
                };
                const float o = std::max( { patch( 0.33f, 0.15f, 0.09f, 0.95f ), patch( 0.10f, -0.35f, 0.13f, 1.35f ),
                                            patch( -0.19f, 0.25f, 0.10f, 1.5f ) } );
                const float k = std::max( { patch( 0.21f, 0.95f, 0.045f, 0.42f ), patch( -0.04f, 0.75f, 0.05f, 0.40f ),
                                            patch( -0.05f, -1.35f, 0.035f, 0.35f ) } );
                Color       c = mixColor( white, { 250, 228, 214, 255 }, clampf( -v, 0.0f, 1.0f ) * 0.5f );
                return mixColor( mixColor( c, orange, o ), black, k * 0.92f );
            },
            64, 36 );
        ridge(
            b, l, true, -0.10f, 0.17f, []( float t ) { return 0.045f + 0.055f * t * ( t < 0.93f ? 1.0f : 0.4f ); },
            0.6f, { 250, 150, 96, 255 }, f2, 12 );
        ridge(
            b, l, false, -0.19f, -0.09f, []( float t ) { return 0.08f * std::sin( ( 0.1f + 0.8f * t ) * Pi ); }, 0.6f,
            f1, f2 );
        paddles( b, l, 0.21f, 2.15f, 0.15f, 0.09f, 0.95f, 0.35f, f1, f2 );
        paddles( b, l, 0.01f, 2.70f, 0.10f, 0.07f, 0.5f, 0.9f, f1, f2 );
        tail( b, l, 0.21f, 0.16f, 0.46f, { 248, 150, 100, 255 }, f2 );
        eyes( b, e, l, 0.390f, 1.18f, 0.032f, { 236, 236, 240, 255 } );
        mouth( b, l, 0.030f, 2.05f, { 150, 76, 60, 255 }, 0.0065f );
        for ( float sd : { 1.0f, -1.0f } )
            barbel(
                b, l.skin( 0.472f, sd * 1.95f ), l.skin( 0.472f, sd * 1.95f ) + Vector3{ sd * 0.03f, -0.015f, 0.02f },
                l.skin( 0.466f, sd * 1.95f ) + Vector3{ sd * 0.035f, -0.065f, 0.0f }, 0.006f, { 255, 220, 190, 255 } );
        break;
    }
    case FishE::MACKEREL:
    {
        shape( 0.115f, 0.085f, 0.0f, 0.020f );
        const Color back = { 44, 128, 142, 255 }, side = { 196, 220, 224, 255 }, belly = { 252, 250, 244, 255 },
                    f1 = { 90, 130, 140, 255 }, f2 = { 150, 186, 190, 255 };
        loft(
            b, l,
            [&]( float z, float v, float a )
            {
                const float wave = std::sin( z * 62.0f + 1.6f * std::sin( std::fabs( a ) * 5.0f ) );
                const float s = clampf( ( wave - 0.15f ) * 3.0f, 0.0f, 1.0f ) *
                                clampf( ( v - 0.18f ) * 5.0f, 0.0f, 1.0f ) * ( z < 0.33f ? 1.0f : 0.0f );
                return mixColor( threeTone( back, side, belly, v ), { 24, 52, 74, 255 }, s * 0.9f );
            },
            72, 34 );
        ridge(
            b, l, true, 0.12f, 0.24f, []( float t ) { return 0.075f * std::sin( ( 0.2f + 0.7f * t ) * Pi ); }, 0.6f, f1,
            f2, 6 );
        ridge(
            b, l, true, -0.11f, 0.00f, []( float t ) { return 0.050f * std::sin( ( 0.15f + 0.8f * t ) * Pi ); }, 0.6f,
            f1, f2, 6 );
        ridge(
            b, l, false, -0.12f, -0.02f, []( float t ) { return 0.045f * std::sin( ( 0.15f + 0.8f * t ) * Pi ); }, 0.6f,
            f1, f2, 6 );
        for ( int i = 0; i < 4; ++i )   // the finlets before the tail
            for ( bool up : { true, false } )
                ridge(
                    b, l, up, -0.30f + 0.04f * i, -0.275f + 0.04f * i,
                    []( float t ) { return 0.020f * std::sin( ( 0.2f + 0.7f * t ) * Pi ); }, 1.0f, f1, f2, 3 );
        paddles( b, l, 0.23f, 1.9f, 0.08f, 0.05f, 0.9f, 0.3f, f1, f2 );
        tail( b, l, 0.17f, 0.15f, 0.66f, f1, f2 );
        eyes( b, e, l, 0.390f, 1.20f, 0.031f, { 250, 236, 170, 255 } );
        mouth( b, l, 0.060f, 1.95f, line );
        break;
    }
    default:   // the flounder: flat on its side, both eyes on top, a frill of fins all round
    {
        l.m_cuts = { { -0.33f, 0.016f, 0.040f, 0.0f }, { -0.22f, 0.026f, 0.120f, 0.0f },
                     { -0.04f, 0.042f, 0.215f, 0.0f }, { 0.14f, 0.048f, 0.235f, 0.0f },
                     { 0.30f, 0.044f, 0.180f, 0.0f },  { 0.42f, 0.034f, 0.105f, 0.0f },
                     { 0.485f, 0.022f, 0.052f, 0.0f }, { 0.503f, 0.006f, 0.012f, 0.0f } };
        under = 0.05f;
        const Color top = { 158, 128, 84, 255 }, topD = { 118, 94, 62, 255 }, belly = { 252, 246, 234, 255 },
                    f1 = { 176, 146, 98, 255 }, f2 = { 212, 186, 138, 255 };
        loft(
            b, l,
            [&]( float z, float v, float a )
            {
                if ( v < -0.05f ) return belly;
                const float x = std::sin( a ) * l.at( z ).m_w;
                Color       c = mixColor( top, topD, spots( z, x, 0.10f, 0.034f, 0.75f ) * 0.65f );
                return mixColor( c, { 238, 134, 58, 255 }, spots( z + 0.05f, x + 0.03f, 0.105f, 0.017f, 0.7f ) );
            },
            56, 44 );
        for ( float sd : { 1.0f, -1.0f } )
        {
            std::vector<Vector3> edge;
            const float          z0 = -0.25f, z1 = 0.36f;
            const int            n = 24;
            auto                 on = [&]( float z ) { return Vector3{ sd * ( l.at( z ).m_w - 0.006f ), 0.0f, z }; };
            for ( int i = 0; i <= n; ++i )
            {
                const float t = static_cast<float>( i ) / n, z = lerpf( z0, z1, t ),
                            h = 0.055f * std::pow( std::sin( ( 0.06f + 0.88f * t ) * Pi ), 0.6f ) *
                                ( 1.0f + 0.10f * std::cos( i * Pi ) );
                edge.push_back( on( z ) + Vector3{ sd * h, 0.006f * std::sin( i * 1.3f ), -0.35f * h } );
            }
            for ( int i = 0; i < n; i += 2 )
                fin( b, on( lerpf( z0, z1, static_cast<float>( i ) / n ) ),
                     on( lerpf( z0, z1, static_cast<float>( i + 2 ) / n ) ), { edge.begin() + i, edge.begin() + i + 3 },
                     f1, f2 );
        }
        {
            // the tail lies flat too
            std::vector<Vector3> edge;
            for ( int i = 0; i <= 8; ++i )
            {
                const float t = i / 4.0f - 1.0f;
                edge.push_back( { 0.105f * t, 0.0f, -0.32f - 0.15f * ( 1.0f - 0.22f * t * t ) } );
            }
            fin( b, { -0.036f, 0.0f, -0.32f }, { 0.036f, 0.0f, -0.32f }, edge, f1, f2 );
        }
        // both eyes on the upper side, standing up a little, close together
        for ( float x : { 0.022f, -0.050f } )
        {
            const float   r = 0.030f;
            const Vector3 p = { x, l.at( 0.385f ).m_h * 0.72f + 0.006f, 0.385f + ( x > 0.0f ? 0.012f : -0.010f ) };
            blob( b, p, { r * 1.15f, r * 0.95f, r * 1.15f }, { 196, 166, 112, 255 }, topD, 12, 7 );
            blob( e, p + Vector3{ 0.0f, r * 0.50f, r * 0.35f }, { r * 0.82f, r * 0.72f, r * 0.82f },
                  { 40, 32, 34, 255 }, { 74, 56, 52, 255 }, 12, 8 );
            blob( e, p + Vector3{ r * 0.24f, r * 1.10f, r * 0.72f }, { r * 0.25f, r * 0.20f, r * 0.25f }, WHITE, WHITE,
                  8, 5 );
        }
        mouth( b, l, 0.05f, 1.35f, line, 0.005f );
        break;
    }
    }
}

/** @brief An old lace-up shoe, long along z, its toe in front. */
void shoe( MeshBuilder &mb, float &under )
{
    const Color brown = { 150, 98, 60, 255 }, dark = { 100, 64, 44, 255 }, sole = { 70, 54, 48, 255 },
                lace = { 240, 226, 190, 255 }, weed = { 104, 158, 76, 255 };
    Sculpt s;
    s.ellipsoid( { 0.0f, 0.02f, 0.26f }, { 0.155f, 0.125f, 0.22f }, brown );                    // the toe
    s.box( { 0.0f, 0.03f, -0.10f }, { 0.13f, 0.12f, 0.36f }, 0.10f, brown, 0.08f );             // the middle, the heel
    s.cone( { 0.0f, 0.06f, -0.27f }, { 0.0f, 0.32f, -0.30f }, 0.145f, 0.135f, brown, 0.05f );   // the shaft
    s.carve( { 0.0f, 0.46f, -0.30f }, { 0.105f, 0.22f, 0.115f }, 0.01f );
    s.box( { 0.0f, -0.115f, 0.02f }, { 0.150f, 0.035f, 0.46f }, 0.03f, sole, 0.0f );
    s.box( { 0.0f, -0.155f, -0.33f }, { 0.120f, 0.030f, 0.11f }, 0.02f, sole, 0.0f );
    s.paint( { 0.0f, 0.10f, 0.40f }, { 0.20f, 0.14f, 0.14f }, dark, 0.3f );                          // the cap
    s.paint( { 0.0f, 0.44f, -0.30f }, { 0.2f, 0.05f, 0.2f }, dark, 0.3f );                           // the rim
    s.ellipsoid( { 0.03f, 0.145f, 0.37f }, { 0.035f, 0.02f, 0.035f }, { 60, 44, 40, 255 }, 0.0f );   // a hole
    MeshBuilder m2;
    s.build( mb, 44 );
    for ( int i = 0; i < 4; ++i )
    {
        const float z = 0.13f - 0.075f * i, y = 0.155f + 0.035f * i;
        mb.tube( { -0.06f, y, z }, { 0.065f, y + 0.012f, z - 0.03f }, 0.013f, 6, lace );
        mb.tube( { 0.06f, y, z }, { -0.065f, y + 0.012f, z - 0.03f }, 0.013f, 6, lace );
    }
    // a strand of water weed over it
    barbel( mb, { 0.14f, 0.10f, 0.12f }, { 0.02f, 0.26f, 0.12f }, { -0.16f, -0.10f, 0.20f }, 0.020f, weed );
    barbel( mb, { 0.12f, 0.36f, -0.30f }, { 0.22f, 0.40f, -0.26f }, { 0.18f, 0.02f, -0.22f }, 0.018f, weed );
    under = 0.18f;
}

/** @brief A lost golf ball: dimples, moss on one side (radius 0.5). */
void ball( MeshBuilder &mb, float &under )
{
    const int rings = 26, seg = 40;
    auto      put = [&]( int i, int j )
    {
        const float   th = Pi * i / rings, ph = 2.0f * Pi * j / seg;
        const Vector3 n = { std::sin( th ) * std::cos( ph ), std::cos( th ), std::sin( th ) * std::sin( ph ) };
        const float   dimple = std::sin( th * 11.0f ) * std::sin( ph * 11.0f * std::max( 0.3f, std::sin( th ) ) );
        Color         c = scaleColor( { 250, 248, 240, 255 }, dimple > 0.35f ? 0.88f : 1.0f );
        c = mixColor( c, { 118, 160, 84, 255 },
                      clampf( ( n.x * 0.55f - n.y * 0.65f + 0.3f * std::sin( ph * 3.0f + th * 5.0f ) - 0.15f ) * 3.0f,
                              0.0f, 0.85f ) );
        mb.vertex( n * 0.5f, n, c );
    };
    for ( int i = 0; i < rings; ++i )
        for ( int j = 0; j < seg; ++j )
        {
            put( i, j ), put( i, j + 1 ), put( i + 1, j + 1 );
            put( i, j ), put( i + 1, j + 1 ), put( i + 1, j );
        }
    under = 0.5f;
}

/** @brief A corked bottle with a rolled letter in it, long along z. */
void bottle( MeshBuilder &mb, float &under )
{
    const Color glass = { 128, 190, 150, 255 }, glassD = { 84, 150, 116, 255 }, cork = { 206, 158, 104, 255 },
                paper = { 250, 238, 206, 255 }, red = { 214, 70, 62, 255 };
    LoftS l;
    l.m_cuts = { { -0.50f, 0.03f, 0.03f, 0.0f },  { -0.495f, 0.12f, 0.12f, 0.0f }, { -0.46f, 0.145f, 0.145f, 0.0f },
                 { 0.08f, 0.145f, 0.145f, 0.0f }, { 0.20f, 0.105f, 0.105f, 0.0f }, { 0.28f, 0.058f, 0.058f, 0.0f },
                 { 0.40f, 0.055f, 0.055f, 0.0f } };
    loft(
        mb, l,
        [&]( float z, float v, float a )
        {
            // the letter seen through the glass: a pale roll with a red ribbon
            const float in = clampf( ( 0.30f - std::fabs( z + 0.16f ) ) * 14.0f, 0.0f, 1.0f ) *
                             clampf( ( 0.72f - std::fabs( v ) ) * 5.0f, 0.0f, 1.0f );
            Color c = mixColor( glassD, glass, clampf( v * 0.5f + 0.5f, 0.0f, 1.0f ) );
            c = mixColor( c, std::fabs( z + 0.16f ) < 0.035f ? red : paper, in * 0.82f );
            const bool shine = std::fabs( a - 0.75f ) < 0.13f && z > -0.42f && z < 0.06f;
            return shine ? mixColor( c, WHITE, 0.75f ) : c;
        },
        60, 40 );
    LoftS r;
    r.m_cuts = { { 0.355f, 0.05f, 0.05f, 0.0f },
                 { 0.362f, 0.072f, 0.072f, 0.0f },
                 { 0.395f, 0.072f, 0.072f, 0.0f },
                 { 0.402f, 0.045f, 0.045f, 0.0f } };
    loft( mb, r, [&]( float, float, float ) { return glass; }, 8, 20 );
    LoftS c;
    c.m_cuts = { { 0.39f, 0.044f, 0.044f, 0.0f }, { 0.49f, 0.050f, 0.050f, 0.0f }, { 0.50f, 0.005f, 0.005f, 0.0f } };
    loft( mb, c, [&]( float, float, float ) { return cork; }, 8, 16 );
    under = 0.145f;
}

/** @return a cylinder along +y, 1 m, with smooth sides */
Mesh pole( float r0, float r1, int sides, const std::function<Color( float )> &paint, int rows )
{
    MeshBuilder mb;
    auto        put = [&]( int i, int j )
    {
        const float t = static_cast<float>( i ) / rows, a = 2.0f * Pi * j / sides, r = lerpf( r0, r1, t );
        mb.vertex( { std::cos( a ) * r, t, std::sin( a ) * r }, { std::cos( a ), 0.0f, std::sin( a ) }, paint( t ) );
    };
    for ( int i = 0; i < rows; ++i )
        for ( int j = 0; j < sides; ++j )
        {
            put( i, j ), put( i + 1, j + 1 ), put( i, j + 1 );
            put( i, j ), put( i + 1, j ), put( i + 1, j + 1 );
        }
    return mb.build();
}

}   // namespace

FishMeshS makeFish( int f )
{
    FishMeshS   m;
    MeshBuilder b, e;
    switch ( static_cast<FishE>( std::clamp( f, 0, FishCount - 1 ) ) )
    {
    case FishE::SHOE: shoe( b, m.m_under ); break;
    case FishE::GOLF_BALL: ball( b, m.m_under ); break;
    case FishE::BOTTLE: bottle( b, m.m_under ); break;
    default: swimmer( static_cast<FishE>( std::clamp( f, 0, FishCount - 1 ) ), b, e, m.m_under ); break;
    }
    m.m_body = b.build();
    if ( !e.empty() ) m.m_eyes = e.build();
    return m;
}

TackleS makeTackle()
{
    TackleS     t;
    const Color cane = { 222, 172, 96, 255 }, node = { 150, 100, 54, 255 };
    t.m_segment = pole( 1.0f, 0.86f, 7, [&]( float u ) { return u > 0.86f ? node : cane; }, 7 );
    t.m_line = pole( 1.0f, 1.0f, 4, []( float ) { return Color{ 250, 250, 246, 255 }; }, 1 );
    {
        Sculpt s;   // cork with two dark rings, a rounded butt
        s.cone( { 0.0f, -0.20f, 0.0f }, { 0.0f, 0.10f, 0.0f }, 0.0165f, 0.0135f, { 224, 178, 122, 255 } );
        s.ellipsoid( { 0.0f, -0.205f, 0.0f }, { 0.021f, 0.018f, 0.021f }, { 120, 62, 48, 255 }, 0.004f );
        for ( float y : { -0.085f, 0.105f } )
            s.cone( { 0.0f, y - 0.004f, 0.0f }, { 0.0f, y + 0.004f, 0.0f }, 0.0175f, 0.0175f, { 120, 62, 48, 255 },
                    0.002f );
        MeshBuilder mb;
        s.build( mb, 60 );
        t.m_grip = mb.build();
    }
    {
        Sculpt s;   // a round brass reel hanging under the grip (towards -z), its spool pale
        s.cone( { -0.020f, 0.0f, 0.0f }, { 0.020f, 0.0f, 0.0f }, 0.036f, 0.036f, { 214, 168, 82, 255 }, 0.0f );
        s.carveBox( { -0.066f, 0.0f, 0.0f }, { 0.040f, 0.06f, 0.06f } );
        s.carveBox( { 0.066f, 0.0f, 0.0f }, { 0.040f, 0.06f, 0.06f } );
        s.paint( { 0.0f, 0.0f, 0.0f }, { 0.012f, 0.05f, 0.05f }, { 250, 246, 232, 255 }, 0.1f );
        s.cone( { 0.0f, 0.0f, 0.03f }, { 0.0f, 0.0f, 0.058f }, 0.008f, 0.010f, { 176, 130, 66, 255 },
                0.004f );   // its foot
        MeshBuilder mb;
        s.build( mb, 34 );
        t.m_reel = mb.build();
        MeshBuilder c;
        c.tube( { -0.026f, 0.0f, 0.0f }, { -0.034f, 0.0f, 0.0f }, 0.006f, 6, { 176, 130, 66, 255 } );
        c.tube( { -0.034f, 0.0f, 0.0f }, { -0.034f, 0.030f, 0.0f }, 0.005f, 6, { 176, 130, 66, 255 } );
        c.tube( { -0.032f, 0.030f, 0.0f }, { -0.058f, 0.030f, 0.0f }, 0.008f, 6, { 120, 62, 48, 255 } );
        t.m_crank = c.build();
    }
    {
        Sculpt s;   // red above, white below, a fine tip with a yellow head
        s.ellipsoid( { 0.0f, 0.0f, 0.0f }, { 0.040f, 0.055f, 0.040f }, { 250, 248, 240, 255 } );
        s.paint( { 0.0f, 0.055f, 0.0f }, { 0.09f, 0.052f, 0.09f }, { 226, 58, 48, 255 }, 0.02f );
        s.cone( { 0.0f, 0.05f, 0.0f }, { 0.0f, 0.125f, 0.0f }, 0.0075f, 0.0065f, { 226, 58, 48, 255 }, 0.004f );
        s.ellipsoid( { 0.0f, 0.132f, 0.0f }, { 0.014f, 0.014f, 0.014f }, { 255, 210, 70, 255 }, 0.0f );
        s.cone( { 0.0f, -0.05f, 0.0f }, { 0.0f, -0.09f, 0.0f }, 0.006f, 0.004f, { 90, 70, 60, 255 }, 0.003f );
        MeshBuilder mb;
        s.build( mb, 46 );
        t.m_float = mb.build();
    }
    {
        Sculpt      s;   // a hazel fork, 0.5 m above the ground
        const Color bark = { 146, 104, 70, 255 }, cut = { 232, 204, 160, 255 };
        s.cone( { 0.0f, -0.15f, 0.0f }, { 0.0f, 0.34f, 0.0f }, 0.013f, 0.012f, bark );
        s.cone( { 0.0f, 0.34f, 0.0f }, { 0.050f, 0.44f, 0.0f }, 0.011f, 0.009f, bark, 0.008f );
        s.cone( { 0.0f, 0.34f, 0.0f }, { -0.050f, 0.44f, 0.0f }, 0.011f, 0.009f, bark, 0.008f );
        for ( float sd : { 1.0f, -1.0f } )
            s.paint( { sd * 0.055f, 0.450f, 0.0f }, { 0.012f, 0.010f, 0.012f }, cut, 0.1f );
        MeshBuilder mb;
        s.build( mb, 56 );
        t.m_fork = mb.build();
    }
    {
        // The bucket: a tin pail, painted blue, a cream band with a fish on it, water in it, its handle.
        const Color blue = { 78, 142, 190, 255 }, blueD = { 58, 112, 156, 255 }, cream = { 250, 240, 212, 255 },
                    steel = { 190, 194, 196, 255 };
        MeshBuilder mb;
        const int   sides = 26;
        auto        rad = []( float y ) { return 0.105f + 0.032f * y / 0.22f; };
        auto        ring = [&]( float y0, float y1, float o0, float o1, Color c, bool in )
        {
            for ( int j = 0; j < sides; ++j )
            {
                const float a = 2.0f * Pi * j / sides, b = 2.0f * Pi * ( j + 1 ) / sides, r0 = rad( y0 ) + o0,
                            r1 = rad( y1 ) + o1, sg = in ? -1.0f : 1.0f;
                const Vector3 p[4] = { { std::sin( a ) * r0, y0, std::cos( a ) * r0 },
                                       { std::sin( b ) * r0, y0, std::cos( b ) * r0 },
                                       { std::sin( b ) * r1, y1, std::cos( b ) * r1 },
                                       { std::sin( a ) * r1, y1, std::cos( a ) * r1 } };
                const Vector3 na = { sg * std::sin( a ), 0.0f, sg * std::cos( a ) },
                              nb = { sg * std::sin( b ), 0.0f, sg * std::cos( b ) };
                if ( in )
                    mb.vertex( p[0], na, c ), mb.vertex( p[2], nb, c ), mb.vertex( p[1], nb, c ),
                        mb.vertex( p[0], na, c ), mb.vertex( p[3], na, c ), mb.vertex( p[2], nb, c );
                else
                    mb.vertex( p[0], na, c ), mb.vertex( p[1], nb, c ), mb.vertex( p[2], nb, c ),
                        mb.vertex( p[0], na, c ), mb.vertex( p[2], nb, c ), mb.vertex( p[3], na, c );
            }
        };
        ring( 0.0f, 0.055f, 0.0f, 0.0f, blueD, false );
        ring( 0.055f, 0.165f, 0.0f, 0.0f, cream, false );
        ring( 0.165f, 0.22f, 0.0f, 0.0f, blue, false );
        ring( 0.212f, 0.228f, 0.007f, 0.007f, steel, false );
        ring( 0.12f, 0.226f, -0.006f, -0.006f, blueD, true );
        for ( int j = 0; j < sides; ++j )
        {
            const float a = 2.0f * Pi * j / sides, b = 2.0f * Pi * ( j + 1 ) / sides, r = rad( 0.16f ) - 0.004f;
            for ( const Vector3 &p :
                  { Vector3{ 0.0f, 0.165f, 0.0f }, Vector3{ std::sin( a ) * r, 0.165f, std::cos( a ) * r },
                    Vector3{ std::sin( b ) * r, 0.165f, std::cos( b ) * r } } )
                mb.vertex( p, { 0.0f, 1.0f, 0.0f }, { 120, 196, 214, 255 } );
            const float   ra = rad( 0.228f ) + 0.007f, ri = rad( 0.228f ) - 0.006f;   // the rim's top
            const Vector3 q[4] = { { std::sin( a ) * ri, 0.228f, std::cos( a ) * ri },
                                   { std::sin( a ) * ra, 0.228f, std::cos( a ) * ra },
                                   { std::sin( b ) * ra, 0.228f, std::cos( b ) * ra },
                                   { std::sin( b ) * ri, 0.228f, std::cos( b ) * ri } };
            for ( int k : { 0, 1, 2, 0, 2, 3 } ) mb.vertex( q[k], { 0.0f, 1.0f, 0.0f }, steel );
        }
        // the painted fish, on three sides
        for ( int k = 0; k < 3; ++k )
        {
            const float mid = k * 2.0f * Pi / 3.0f, r = rad( 0.11f ) + 0.0035f;
            auto        at = [&]( float x, float y )
            {
                const float a = mid + x / r;
                return Vector3{ std::sin( a ) * ( rad( 0.11f + y ) + 0.0035f ), 0.11f + y,
                                std::cos( a ) * ( rad( 0.11f + y ) + 0.0035f ) };
            };
            const Vector3 n = { std::sin( mid ), 0.0f, std::cos( mid ) };
            const Color   fc = { 232, 112, 70, 255 };
            for ( int i = 0; i < 16; ++i )
            {
                const float a = 2.0f * Pi * i / 16, b = 2.0f * Pi * ( i + 1 ) / 16;
                mb.vertex( at( 0.008f, 0.0f ), n, fc ),
                    mb.vertex( at( 0.008f + 0.042f * std::cos( a ), 0.024f * std::sin( a ) ), n, fc ),
                    mb.vertex( at( 0.008f + 0.042f * std::cos( b ), 0.024f * std::sin( b ) ), n, fc );
            }
            mb.vertex( at( -0.026f, 0.0f ), n, fc ), mb.vertex( at( -0.062f, 0.026f ), n, fc ),
                mb.vertex( at( -0.062f, -0.026f ), n, fc );
        }
        // the handle, folded to one side
        Vector3 prev{};
        for ( int i = 0; i <= 12; ++i )
        {
            const float   a = Pi * i / 12.0f, r = rad( 0.22f ) + 0.008f;
            const Vector3 p = { std::cos( a ) * r, 0.222f + 0.035f * std::sin( a ), std::sin( a ) * r * 0.98f + 0.01f };
            if ( i > 0 )
                mb.tube( prev, p, i == 6 || i == 7 ? 0.0095f : 0.0045f, 6,
                         i == 6 || i == 7 ? Color{ 176, 120, 76, 255 } : steel );
            prev = p;
        }
        t.m_bucket = mb.build();
    }
    {
        MeshBuilder mb;   // a flat ring, brightest in its middle line, soft inside and out
        const int   n = 40;
        for ( int j = 0; j < n; ++j )
        {
            const float a = 2.0f * Pi * j / n, b = 2.0f * Pi * ( j + 1 ) / n;
            auto p = [&]( float an, float r ) { return Vector3{ std::sin( an ) * r, 0.0f, std::cos( an ) * r }; };
            const Vector3 up = { 0.0f, 1.0f, 0.0f };
            mb.vertex( p( a, 0.90f ), up, WHITE ), mb.vertex( p( a, 1.0f ), up, WHITE ),
                mb.vertex( p( b, 1.0f ), up, WHITE );
            mb.vertex( p( a, 0.90f ), up, WHITE ), mb.vertex( p( b, 1.0f ), up, WHITE ),
                mb.vertex( p( b, 0.90f ), up, WHITE );
        }
        t.m_ring = mb.build();
        MeshBuilder d;
        blob( d, {}, { 1.0f, 1.0f, 1.0f }, WHITE, { 214, 236, 246, 255 }, 8, 6 );
        t.m_drop = d.build();
    }
    return t;
}

void freeFish( FishMeshS &m )
{
    for ( Mesh *q : { &m.m_body, &m.m_eyes } )
        if ( q->vertexCount > 0 ) UnloadMesh( *q ), *q = Mesh{};
}

void freeTackle( TackleS &t )
{
    for ( Mesh *q : { &t.m_segment, &t.m_grip, &t.m_reel, &t.m_crank, &t.m_line, &t.m_float, &t.m_fork, &t.m_bucket,
                      &t.m_ring, &t.m_drop } )
        if ( q->vertexCount > 0 ) UnloadMesh( *q ), *q = Mesh{};
}

}   // namespace evergreen
