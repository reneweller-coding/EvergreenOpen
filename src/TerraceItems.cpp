/**
 * @file TerraceItems.cpp
 * @brief The terrace's pieces: furniture, pots and flowers, lamps, the companions' beds, the fun things.
 * @author Rene Weller
 */
#include "TerraceItems.h"

#include "CritterSculpt.h"
#include "Critters.h"
#include "MathUtil.h"
#include "Terrace.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

// The clubhouse's palette (Clubhouse.cpp) and a few more.
const Color WoodLight = { 214, 168, 116, 255 };
const Color WoodMid = { 190, 138, 90, 255 };
const Color WoodDark = { 138, 92, 60, 255 };
const Color Clay = { 200, 112, 74, 255 };
const Color Leaf = { 96, 150, 72, 255 };
const Color LeafDark = { 66, 118, 64, 255 };
const Color Cream = { 246, 240, 226, 255 };
const Color Glow = { 255, 194, 110, 255 };
const Color Snow = { 246, 248, 252, 255 };
const Color Iron = { 70, 74, 80, 255 };
const Color Zinc = { 176, 186, 192, 255 };
const Color Brass = { 232, 186, 84, 255 };
const Color Red = { 214, 66, 62, 255 };
const Color Blue = { 84, 140, 204, 255 };
const Color White = { 252, 250, 244, 255 };
const Color Wicker = { 206, 160, 100, 255 };
const Color WickerDark = { 172, 124, 74, 255 };
const Color Earth = { 104, 76, 56, 255 };

constexpr int SPRING = 0, SUMMER = 1, AUTUMN = 2, WINTER = 3;

/** @return a fixed dice 0..1 */
float hash( int i )
{
    return static_cast<float>( ( static_cast<unsigned>( i ) * 2654435761u ) >> 8 & 1023u ) / 1023.0f;
}

/** @return a point turned about y */
Vector3 turnY( Vector3 v, float yaw )
{
    const float c = std::cos( yaw ), s = std::sin( yaw );
    return { v.x * c + v.z * s, v.y, -v.x * s + v.z * c };
}

/** @brief A box turned about y (half extents along its own x, y, z). */
void obox( MeshBuilder &mb, Vector3 c, float yaw, Vector3 half, Color col )
{
    mb.box( c, turnY( { half.x, 0, 0 }, yaw ), { 0, half.y, 0 }, turnY( { 0, 0, half.z }, yaw ), col );
}

/** @brief A bar from a to b with a rectangular section (half width along side, half thickness across). */
void bar( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 side, float halfW, float halfT, Color col )
{
    const Vector3 d = b - a;
    const Vector3 ax = Vector3Normalize( d ), s = Vector3Normalize( side ),
                  n = Vector3Normalize( Vector3CrossProduct( s, ax ) );
    mb.box( ( a + b ) * 0.5f, s * halfW, d * 0.5f, n * -halfT, col );
}

/** @brief A triangle seen from both sides. */
void tri2( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Color col )
{
    mb.triangle( a, b, c, col );
    mb.triangle( a, c, b, col );
}

/** @brief A quad seen from both sides. */
void quad2( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col )
{
    tri2( mb, a, b, c, col );
    tri2( mb, a, c, d, col );
}

/** @brief A ring (rx, rz round the centre, r thick), its colour going to and fro between two (wicker). */
void ring( MeshBuilder &mb, Vector3 c, float rx, float rz, float r, Color a, Color b, int seg = 26, int sides = 7,
           float from = 0.0f, float to = 2.0f * Pi )
{
    auto point = [&]( int i, int k, Vector3 &n )
    {
        const float   t = from + ( to - from ) * i / seg, u = 2.0f * Pi * k / sides;
        const Vector3 out = Vector3Normalize( { std::sin( t ) * rz, 0, std::cos( t ) * rx } );
        n = out * std::cos( u ) + Vector3{ 0, std::sin( u ), 0 };
        return c + Vector3{ std::sin( t ) * rx, 0, std::cos( t ) * rz } + n * r;
    };
    for ( int i = 0; i < seg; ++i )
        for ( int k = 0; k < sides; ++k )
        {
            Vector3       n0, n1, n2, n3;
            const Vector3 p0 = point( i, k, n0 ), p1 = point( i + 1, k, n1 ), p2 = point( i + 1, k + 1, n2 ),
                          p3 = point( i, k + 1, n3 );
            const Color   col = ( i + k / 2 ) % 2 ? a : b;
            mb.vertex( p0, n0, col ), mb.vertex( p1, n1, col ), mb.vertex( p2, n2, col );
            mb.vertex( p0, n0, col ), mb.vertex( p2, n2, col ), mb.vertex( p3, n3, col );
        }
}

/** @brief A basket's wall: rings on top of each other from y0 to y1, wider at the top; low in front over an angle. */
void basketWall( MeshBuilder &mb, float rx, float rz, float y0, float y1, float flare, int rows, float gate,
                 Color a = Wicker, Color b = WickerDark )
{
    const float r = ( y1 - y0 ) / rows * 0.62f;
    for ( int i = 0; i < rows; ++i )
    {
        const float k = rows > 1 ? static_cast<float>( i ) / ( rows - 1 ) : 0.0f, w = 1.0f + flare * k;
        const float g = i < rows / 2 ? 0.0f : gate;   // the way in: only the lower rows go across
        ring( mb, { 0, y0 + r + ( y1 - y0 - 2.0f * r ) * k, 0 }, rx * w, rz * w, r, i % 2 ? a : b, i % 2 ? b : a, 28, 7,
              g, 2.0f * Pi - g );
        if ( g > 0.0f )
            for ( float s : { g, 2.0f * Pi - g } )
                blob( mb, { std::sin( s ) * rx * w, y0 + r + ( y1 - y0 - 2.0f * r ) * k, std::cos( s ) * rz * w },
                      { r, r, r }, a, 7, 5 );
    }
}

/** @brief A blossom: petals round a centre, facing n. */
void blossom( MeshBuilder &mb, Vector3 p, Vector3 n, float r, int petals, Color petal, Color centre, float cup = 0.25f )
{
    n = Vector3Normalize( n );
    const Vector3 helper = std::fabs( n.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 1, 0, 0 };
    const Vector3 u = Vector3Normalize( Vector3CrossProduct( n, helper ) ), v = Vector3CrossProduct( n, u );
    for ( int i = 0; i < petals; ++i )
    {
        const float   a = 2.0f * Pi * i / petals, h = Pi / petals * 0.92f;
        const Vector3 mid = u * std::cos( a ) + v * std::sin( a ), l = u * std::cos( a - h ) + v * std::sin( a - h ),
                      q = u * std::cos( a + h ) + v * std::sin( a + h );
        const Vector3 tip = p + mid * r + n * ( r * cup ), b0 = p + l * ( r * 0.62f ) + n * ( r * cup * 0.4f ),
                      b1 = p + q * ( r * 0.62f ) + n * ( r * cup * 0.4f );
        const Color   c = i % 2 ? petal : scaleColor( petal, 0.92f );
        tri2( mb, p, b0, b1, c );
        tri2( mb, b0, tip, b1, c );
    }
    blob( mb, p + n * ( r * 0.08f ), { r * 0.34f, r * 0.34f, r * 0.34f }, centre, 7, 4 );
}

/** @brief A slim leaf from a to its tip, bent, seen from both sides. */
void blade( MeshBuilder &mb, Vector3 a, Vector3 tip, float w, Color c )
{
    const Vector3 d = tip - a;
    Vector3       s = Vector3CrossProduct( d, { 0, 1, 0 } );
    s = Vector3Length( s ) < 1e-4f ? Vector3{ 1, 0, 0 } : Vector3Normalize( s );
    const Vector3 m = a + d * 0.45f + Vector3{ 0, 0.06f * Vector3Length( d ), 0 };
    tri2( mb, a, m - s * w, m + s * w, c );
    tri2( mb, m - s * w, tip, m + s * w, scaleColor( c, 1.08f ) );
}

/** @brief A terracotta pot with a rim, the earth in it. */
void clayPot( MeshBuilder &mb, float r, float h, Color c = Clay )
{
    mb.frustum( { 0, 0, 0 }, h * 0.84f, r * 0.72f, r * 0.94f, 16, scaleColor( c, 0.92f ), c, false );
    mb.frustum( { 0, h * 0.8f, 0 }, h * 0.2f, r, r * 1.02f, 16, scaleColor( c, 1.06f ), scaleColor( c, 1.1f ), true );
    mb.frustum( { 0, h * 0.985f, 0 }, h * 0.02f, r * 0.88f, r * 0.88f, 14, Earth, Earth, true );
}

/** @brief The season's flower colours. */
const Color *flowerColours( int season )
{
    static const Color c[4][4] = {
        { { 250, 170, 196, 255 }, { 252, 222, 90, 255 }, { 250, 250, 240, 255 }, { 196, 160, 232, 255 } },
        { { 226, 64, 70, 255 }, { 240, 110, 150, 255 }, { 250, 250, 240, 255 }, { 250, 206, 80, 255 } },
        { { 236, 132, 40, 255 }, { 204, 84, 54, 255 }, { 246, 196, 70, 255 }, { 176, 80, 120, 255 } },
        { { 210, 44, 44, 255 }, { 250, 250, 246, 255 }, { 210, 44, 44, 255 }, { 246, 220, 220, 255 } }
    };
    return c[std::clamp( season, 0, 3 )];
}

/** @brief A cushion of leaves with the season's flowers in it (a hanging basket's, a barrow's); winter: fir, berries, snow. */
void flowerBed( MeshBuilder &soft, MeshBuilder &plain, Vector3 c, float rx, float rz, float h, int season, int n,
                int seed )
{
    const Color *pal = flowerColours( season );
    if ( season == WINTER )
    {
        for ( int i = 0; i < n; ++i )
        {
            const float   a = 2.4f * i, r = std::sqrt( ( i + 0.5f ) / n );
            const Vector3 p = c + Vector3{ std::cos( a ) * r * rx * 0.86f, 0, std::sin( a ) * r * rz * 0.86f };
            plain.frustum( p, h * ( 1.35f - 0.4f * r ), 0.055f, 0.0f, 6, { 50, 96, 66, 255 }, { 76, 126, 84, 255 } );
            if ( i % 2 == 0 )
                blob( soft, p + Vector3{ 0.03f, h * 0.55f, 0.03f }, { 0.018f, 0.018f, 0.018f }, pal[0], 6, 4 );
        }
        blob( soft, c + Vector3{ 0, h * 0.18f, 0 }, { rx * 0.9f, h * 0.36f, rz * 0.9f }, Snow, { 220, 230, 244, 255 },
              14, 6 );
        return;
    }
    blob( soft, c + Vector3{ 0, h * 0.1f, 0 }, { rx, h * 0.62f, rz }, Leaf, LeafDark, 14, 7 );
    for ( int i = 0; i < n; ++i )
    {
        const float   a = 2.4f * i + seed, r = std::sqrt( ( i + 0.5f ) / n );
        const Vector3 d = { std::cos( a ) * r, 0.0f, std::sin( a ) * r };
        const float   up = std::sqrt( std::max( 0.05f, 1.0f - r * r * 0.9f ) );
        const Vector3 p = c + Vector3{ d.x * rx, h * ( 0.1f + 0.68f * up ), d.z * rz };
        blossom( plain, p, { d.x, 0.7f + up, d.z }, 0.042f + 0.012f * hash( i + seed ), 5, pal[( i + seed ) % 4],
                 ( i + seed ) % 4 == 1 ? Color{ 176, 110, 50, 255 } : Color{ 252, 214, 90, 255 } );
    }
}

/** @brief A soft cap of snow. */
void snowOn( MeshBuilder &soft, Vector3 c, float rx, float rz, float h )
{
    blob( soft, c, { rx, h, rz }, Snow, { 222, 232, 246, 255 }, 14, 6 );
}

/** @brief A candle with a flame that glows at dusk. */
void candle( TerraceShapeS &o, Vector3 at, float h )
{
    o.m_plain.frustum( at, h, 0.024f, 0.022f, 10, Cream, White, true );
    blob( o.m_lamp, at + Vector3{ 0, h + 0.022f, 0 }, { 0.011f, 0.024f, 0.011f }, { 255, 214, 120, 255 },
          { 255, 170, 70, 255 }, 7, 5 );
    o.m_glow.push_back( { at + Vector3{ 0, h + 0.022f, 0 }, 0.3f, { 255, 190, 104, 120 }, false, true } );
}

// ---- Furniture ----

/** @brief The garden bench of the terrace as it was (0.1 m forward in its place: it stands where it stood). */
void bench( MeshBuilder &mb, float len, Color seat, Color frame )
{
    const float z = 0.1f;
    obox( mb, { 0, 0.44f, z }, 0.0f, { len * 0.5f, 0.04f, 0.22f }, seat );
    obox( mb, { 0, 0.82f, z - 0.2f }, 0.0f, { len * 0.5f, 0.12f, 0.03f }, seat );
    for ( float s : { -1.0f, 1.0f } )
    {
        obox( mb, { s * ( len * 0.5f - 0.12f ), 0.21f, z }, 0.0f, { 0.04f, 0.21f, 0.2f }, frame );
        obox( mb, { s * ( len * 0.5f - 0.12f ), 0.62f, z - 0.2f }, 0.0f, { 0.035f, 0.2f, 0.03f }, frame );
    }
}

/** @brief A round cushion standing or lying (r its radii). */
void cushion( MeshBuilder &soft, Vector3 c, Vector3 half, Color col, Color piping, Vector3 rot = {} )
{
    Sculpt s;
    s.box( {}, half, std::min( { half.x, half.y, half.z } ) * 0.92f, col, 0.0f );
    s.ellipsoid(
        {},
        { half.x * 0.86f, half.y * ( half.y < half.z ? 1.25f : 0.9f ), half.z * ( half.y < half.z ? 0.9f : 1.25f ) },
        col, 0.02f );
    // a heart in the middle of its face
    if ( piping.a > 0 )
    {
        const bool  lying = half.y < half.z;
        const float r = std::min( half.x, lying ? half.z : half.y ) * 0.3f;
        for ( float sd : { -0.5f, 0.5f } )
            s.paint( lying ? Vector3{ sd * r, half.y, -r * 0.3f } : Vector3{ sd * r, r * 0.3f, half.z },
                     lying ? Vector3{ r * 0.62f, half.y, r * 0.62f } : Vector3{ r * 0.62f, r * 0.62f, half.z }, piping,
                     0.15f );
        s.paint( lying ? Vector3{ 0, half.y, r * 0.3f } : Vector3{ 0, -r * 0.3f, half.z },
                 lying ? Vector3{ r * 0.62f, half.y, r * 0.75f } : Vector3{ r * 0.62f, r * 0.75f, half.z }, piping,
                 0.15f );
    }
    MeshBuilder m;
    s.build( m, 24 );
    const Matrix at = MatrixMultiply(
        MatrixMultiply( MatrixMultiply( MatrixRotateX( rot.x ), MatrixRotateY( rot.y ) ), MatrixRotateZ( rot.z ) ),
        MatrixTranslate( c.x, c.y, c.z ) );
    soft.append( m, at );
}

void rocker( TerraceShapeS &o, int season )
{
    // The whole chair rocks: its frame's origin is the runners' middle on the floor, the pivot their circle's centre.
    TerraceMoverS   m;
    constexpr float Rad = 0.95f;
    MeshBuilder    &mb = m.m_mesh;
    const Color     wood = { 176, 116, 74, 255 }, dark = WoodDark;
    auto            low = [&]( Vector3 p ) { return p - Vector3{ 0, Rad, 0 }; };
    for ( float s : { -1.0f, 1.0f } )
    {
        for ( int i = 0; i < 8; ++i )   // the runner: an arc
        {
            const float a0 = -0.37f + 0.0925f * i, a1 = a0 + 0.0925f;
            bar( mb, { s * 0.185f, -std::cos( a0 ) * ( Rad - 0.022f ), std::sin( a0 ) * Rad },
                 { s * 0.185f, -std::cos( a1 ) * ( Rad - 0.022f ), std::sin( a1 ) * Rad }, { 1, 0, 0 }, 0.02f, 0.02f,
                 dark );
        }
        bar( mb, low( { s * 0.185f, 0.05f, 0.17f } ), low( { s * 0.185f, 0.6f, 0.16f } ), { 1, 0, 0 }, 0.02f, 0.02f,
             dark );
        bar( mb, low( { s * 0.185f, 0.05f, -0.16f } ), low( { s * 0.185f, 1.0f, -0.29f } ), { 1, 0, 0 }, 0.02f, 0.022f,
             dark );
        bar( mb, low( { s * 0.185f, 0.6f, 0.2f } ), low( { s * 0.185f, 0.62f, -0.24f } ), { 1, 0, 0 }, 0.03f, 0.014f,
             wood );
    }
    bar( mb, low( { 0, 0.38f, 0.2f } ), low( { 0, 0.36f, -0.2f } ), { 1, 0, 0 }, 0.18f, 0.02f, wood );
    for ( int i = 0; i < 5; ++i )
        bar( mb, low( { -0.12f + 0.06f * i, 0.42f, -0.215f } ), low( { -0.12f + 0.06f * i, 0.93f, -0.283f } ),
             { 1, 0, 0 }, 0.014f, 0.01f, wood );
    bar( mb, low( { 0, 0.9f, -0.278f } ), low( { 0, 1.02f, -0.294f } ), { 1, 0, 0 }, 0.2f, 0.018f, wood );
    m.m_look = 0;
    m.m_pivot = { 0, Rad, 0.03f };
    m.m_mode = TerraceMoveE::ROCK;
    m.m_amount = 0.09f, m.m_speed = 2.2f;
    TerraceMoverS c;
    c.m_look = 1, c.m_pivot = m.m_pivot, c.m_mode = m.m_mode, c.m_amount = m.m_amount, c.m_speed = m.m_speed;
    cushion( c.m_mesh, low( { 0, 0.42f, -0.0f } ), { 0.165f, 0.035f, 0.17f },
             season == WINTER ? Color{ 196, 60, 60, 255 } : Color{ 120, 176, 150, 255 }, White );
    // a knitted blanket over the back
    Sculpt      b;
    const Color wool = season == WINTER || season == AUTUMN ? Color{ 236, 206, 120, 255 } : Color{ 240, 220, 200, 255 };
    b.box( low( { 0, 0.86f, -0.245f } ), { 0.15f, 0.12f, 0.016f }, 0.012f, wool, 0.0f, { -0.13f, 0, 0 } );
    b.box( low( { 0, 0.985f, -0.285f } ), { 0.15f, 0.02f, 0.05f }, 0.016f, wool, 0.015f );
    for ( int i = -2; i <= 2; ++i )
        b.paint( low( { i * 0.066f, 0.86f, -0.22f } ), { 0.012f, 0.2f, 0.08f }, { 206, 90, 80, 255 }, 0.2f );
    b.build( c.m_mesh, 30 );
    o.m_movers.push_back( std::move( m ) );
    o.m_movers.push_back( std::move( c ) );
}

void swingSeat( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  frame = { 236, 232, 222, 255 }, green = { 104, 152, 116, 255 };
    for ( float s : { -1.0f, 1.0f } )
    {
        for ( float z : { -1.0f, 1.0f } )
            bar( mb, { s * 0.84f, 0.0f, z * 0.44f }, { s * 0.8f, 1.62f, z * 0.06f }, { 1, 0, 0 }, 0.03f, 0.03f, frame );
        bar( mb, { s * 0.82f, 0.4f, -0.36f }, { s * 0.82f, 0.4f, 0.36f }, { 1, 0, 0 }, 0.022f, 0.022f, frame );
    }
    mb.cube( { 0, 1.62f, 0 }, { 1.72f, 0.06f, 0.07f }, frame );
    // the striped roof with a scalloped edge, a shallow gable
    const int n = 8;
    for ( int i = 0; i < n; ++i )
    {
        const float x0 = -0.88f + 1.76f * i / n, x1 = x0 + 1.76f / n;
        const Color c = i % 2 ? White : green;
        for ( float s : { -1.0f, 1.0f } )
        {
            quad2( mb, { x0, 1.76f, 0 }, { x1, 1.76f, 0 }, { x1, 1.6f, s * 0.46f }, { x0, 1.6f, s * 0.46f }, c );
            quad2( mb, { x0, 1.6f, s * 0.46f }, { x1, 1.6f, s * 0.46f }, { x1 - 0.03f, 1.5f, s * 0.465f },
                   { x0 + 0.03f, 1.5f, s * 0.465f }, scaleColor( c, 0.94f ) );
        }
    }
    if ( season == WINTER )
        for ( float s : { -1.0f, 1.0f } )
            blob( o.m_soft, { 0, 1.7f, s * 0.21f }, { 0.86f, 0.09f, 0.25f }, Snow, { 224, 232, 246, 255 }, 18, 6 );
    // the seat hangs from the beam
    TerraceMoverS m, c;
    const Color   wood = WoodLight;
    auto          low = []( Vector3 p ) { return p - Vector3{ 0, 1.6f, 0 }; };
    for ( float s : { -1.0f, 1.0f } )
        for ( float z : { -0.2f, 0.2f } )
            m.m_mesh.tube( low( { s * 0.68f, 1.6f, 0 } ), low( { s * 0.68f, 0.46f, z } ), 0.011f, 6, Iron );
    m.m_mesh.cube( low( { 0, 0.43f, 0 } ), { 1.42f, 0.05f, 0.46f }, wood );
    m.m_mesh.box( low( { 0, 0.72f, -0.25f } ), { 0.71f, 0, 0 }, { 0, 0.24f, -0.05f }, { 0, 0.005f, 0.018f }, wood );
    for ( float s : { -1.0f, 1.0f } ) m.m_mesh.cube( low( { s * 0.68f, 0.62f, 0.0f } ), { 0.05f, 0.04f, 0.44f }, wood );
    m.m_pivot = { 0, 1.6f, 0 };
    m.m_mode = TerraceMoveE::SWING_X, m.m_amount = 0.055f, m.m_speed = 1.35f;
    c.m_look = 1, c.m_pivot = m.m_pivot, c.m_mode = m.m_mode, c.m_amount = m.m_amount, c.m_speed = m.m_speed;
    const Color seat = season == AUTUMN   ? Color{ 226, 150, 86, 255 }
                       : season == WINTER ? Color{ 200, 70, 70, 255 }
                                          : Color{ 244, 208, 120, 255 };
    for ( float s : { -1.0f, 1.0f } )
        cushion( c.m_mesh, low( { s * 0.34f, 0.5f, 0.02f } ), { 0.33f, 0.05f, 0.21f }, seat, BLANK );
    cushion( c.m_mesh, low( { -0.36f, 0.68f, -0.14f } ), { 0.17f, 0.16f, 0.06f }, White, Red, { -0.2f, 0, 0.12f } );
    o.m_movers.push_back( std::move( m ) );
    o.m_movers.push_back( std::move( c ) );
}

void strandkorb( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  frame = White;
    auto         stripe = []( int i ) { return i % 2 ? Color{ 252, 250, 244, 255 } : Color{ 92, 146, 206, 255 }; };
    // the wicker box and the seat
    for ( float s : { -1.0f, 1.0f } )
        for ( int i = 0; i < 6; ++i )
        {
            mb.cube( { s * 0.51f, 0.08f + 0.095f * i, 0.04f }, { 0.06f, 0.085f, 0.62f }, i % 2 ? Wicker : WickerDark );
            if ( i < 4 && s > 0 )
                mb.cube( { 0, 0.08f + 0.095f * i, 0.33f }, { 0.98f, 0.085f, 0.05f }, i % 2 ? WickerDark : Wicker );
        }
    mb.cube( { 0, 0.03f, 0.03f }, { 1.1f, 0.06f, 0.68f }, frame );
    for ( float s : { -1.0f, 1.0f } ) mb.cube( { s * 0.51f, 0.64f, 0.05f }, { 0.12f, 0.035f, 0.66f }, WoodLight );
    for ( int i = 0; i < 8; ++i )   // the seat's and the back's stripes
    {
        const float x = -0.42f + 0.12f * i;
        mb.cube( { x, 0.45f, 0.08f }, { 0.12f, 0.1f, 0.52f }, stripe( i ) );
        mb.box( { x, 0.86f, -0.25f }, { 0.06f, 0, 0 }, { 0, 0.4f, -0.08f }, { 0, 0.01f, 0.05f }, stripe( i ) );
    }
    // the hood: an arc over the back, lined with the stripes, wicker outside
    const int   seg = 7;
    const float r = 0.52f;
    for ( int i = 0; i < seg; ++i )
    {
        const float   a0 = -1.75f + 1.85f * i / seg, a1 = -1.75f + 1.85f * ( i + 1 ) / seg;
        const Vector3 c = { 0, 0.98f, 0.02f };
        const Vector3 p0 = c + Vector3{ 0, std::cos( a0 ) * r, std::sin( a0 ) * r * 0.72f },
                      p1 = c + Vector3{ 0, std::cos( a1 ) * r, std::sin( a1 ) * r * 0.72f };
        const Vector3 out0 = ( p0 - c ) * 1.07f + c, out1 = ( p1 - c ) * 1.07f + c;
        const Vector3 X = { 0.54f, 0, 0 };
        mb.quad( out0 - X, out1 - X, out1 + X, out0 + X, i % 2 ? Wicker : WickerDark );
        mb.quad( out0 + X, out1 + X, out1 - X, out0 - X, WickerDark );
        for ( int k = 0; k < 8; ++k )
        {
            const float x = -0.48f + 0.12f * k;
            mb.quad( p0 + Vector3{ x + 0.12f, 0, 0 }, p1 + Vector3{ x + 0.12f, 0, 0 }, p1 + Vector3{ x, 0, 0 },
                     p0 + Vector3{ x, 0, 0 }, scaleColor( stripe( k ), 0.94f ) );
        }
        for ( float s : { -1.0f, 1.0f } )   // the hood's sides
            tri2( mb, c + Vector3{ s * 0.53f, -0.02f, -0.02f }, out0 + Vector3{ s * 0.53f, 0, 0 },
                  out1 + Vector3{ s * 0.53f, 0, 0 }, i % 2 ? Wicker : scaleColor( Wicker, 0.94f ) );
        if ( i == seg - 1 ) mb.cube( ( out1 + p1 ) * 0.5f, { 1.1f, 0.05f, 0.05f }, frame );
    }
    cushion( o.m_soft, { 0.3f, 0.6f, -0.06f }, { 0.16f, 0.15f, 0.06f }, { 246, 206, 100, 255 }, Red,
             { -0.3f, 0, -0.12f } );
    if ( season == WINTER )
        blob( o.m_soft, { 0, 1.53f, -0.02f }, { 0.55f, 0.07f, 0.27f }, Snow, { 224, 232, 246, 255 }, 16, 6 );
    if ( season == WINTER )
        cushion( o.m_soft, { -0.12f, 0.55f, 0.1f }, { 0.34f, 0.05f, 0.24f }, { 196, 66, 66, 255 },
                 White );   // a warm blanket
}

void deckchair( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  wood = WoodLight;
    const float  off = -0.16f;
    for ( float s : { -1.0f, 1.0f } )
    {
        bar( mb, { off + s * 0.3f, 0.02f, 0.5f }, { off + s * 0.3f, 0.98f, -0.52f }, { 1, 0, 0 }, 0.02f, 0.024f,
             wood );   // the long frame
        bar( mb, { off + s * 0.26f, 0.02f, -0.5f }, { off + s * 0.26f, 0.5f, 0.5f }, { 1, 0, 0 }, 0.02f, 0.024f,
             WoodMid );   // the short one
        bar( mb, { off + s * 0.33f, 0.56f, 0.2f }, { off + s * 0.33f, 0.58f, -0.3f }, { 1, 0, 0 }, 0.03f, 0.014f,
             wood );   // the arm
        bar( mb, { off + s * 0.33f, 0.56f, 0.18f }, { off + s * 0.33f, 0.4f, 0.12f }, { 1, 0, 0 }, 0.016f, 0.016f,
             wood );
    }
    mb.tube( { off - 0.32f, 0.97f, -0.51f }, { off + 0.32f, 0.97f, -0.51f }, 0.022f, 8, wood );
    mb.tube( { off - 0.29f, 0.5f, 0.5f }, { off + 0.29f, 0.5f, 0.5f }, 0.022f, 8, wood );
    // the canvas sags from the upper bar to the front bar
    const int n = 12, stripes = 7;
    auto      cloth = [&]( float t )
    {
        const Vector3 a = { 0, 0.98f, -0.49f }, b = { 0, 0.5f, 0.5f };
        const Vector3 p = Vector3Lerp( a, b, t );
        return Vector3{ 0, p.y - 0.34f * std::sin( Pi * std::pow( t, 0.8f ) ) * ( 0.7f + 0.3f * t ),
                        p.z - 0.04f * std::sin( Pi * t ) };
    };
    for ( int i = 0; i < n; ++i )
        for ( int k = 0; k < stripes; ++k )
        {
            const float   x0 = off - 0.25f + 0.5f * k / stripes, x1 = x0 + 0.5f / stripes;
            const Vector3 p = cloth( static_cast<float>( i ) / n ), q = cloth( static_cast<float>( i + 1 ) / n );
            const Color   c = k % 2              ? Cream
                              : season == AUTUMN ? Color{ 222, 130, 70, 255 }
                              : season == WINTER ? Color{ 90, 130, 180, 255 }
                                                 : Color{ 232, 104, 96, 255 };
            quad2( mb, { x0, p.y, p.z }, { x1, p.y, p.z }, { x1, q.y, q.z }, { x0, q.y, q.z }, c );
        }
    // a stool with a lemonade (winter: a steaming mug)
    const Vector3 st = { 0.5f, 0, 0.12f };
    mb.frustum( st + Vector3{ 0, 0.36f, 0 }, 0.035f, 0.17f, 0.17f, 14, WoodMid, wood, true );
    for ( int i = 0; i < 3; ++i )
    {
        const float a = 0.5f + i * 2.094f;
        mb.tube( st + Vector3{ std::cos( a ) * 0.13f, 0, std::sin( a ) * 0.13f },
                 st + Vector3{ std::cos( a ) * 0.08f, 0.37f, std::sin( a ) * 0.08f }, 0.016f, 6, WoodDark );
    }
    if ( season == WINTER )
    {
        mb.frustum( st + Vector3{ 0, 0.395f, 0 }, 0.09f, 0.04f, 0.042f, 12, Red, Red, true );
        mb.frustum( st + Vector3{ 0, 0.483f, 0 }, 0.004f, 0.034f, 0.034f, 10, { 110, 70, 50, 255 },
                    { 110, 70, 50, 255 }, true );
        cushion( o.m_soft, { off, 0.4f, 0.12f }, { 0.23f, 0.05f, 0.24f }, { 200, 74, 74, 255 }, White,
                 { -0.25f, 0, 0 } );
    }
    else
    {
        mb.frustum( st + Vector3{ 0, 0.395f, 0 }, 0.12f, 0.03f, 0.038f, 12, { 255, 226, 120, 255 },
                    { 255, 238, 170, 255 }, true );
        mb.tube( st + Vector3{ 0.0f, 0.42f, 0 }, st + Vector3{ 0.035f, 0.6f, 0.01f }, 0.006f, 5, Red );
        blob( o.m_soft, st + Vector3{ -0.035f, 0.52f, 0.0f }, { 0.012f, 0.028f, 0.028f }, { 250, 220, 70, 255 }, 8, 5 );
    }
}

void parasol( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  a = season == AUTUMN ? Color{ 226, 126, 62, 255 } : Color{ 226, 92, 92, 255 }, b = Cream;
    mb.frustum( { 0, 0, 0 }, 0.08f, 0.2f, 0.17f, 16, { 150, 146, 140, 255 }, { 176, 172, 166, 255 }, true );
    mb.tube( { 0, 0.06f, 0 }, { 0, 1.98f, 0 }, 0.022f, 8, WoodLight );
    // the little table round the pole
    mb.frustum( { 0, 0.62f, 0 }, 0.035f, 0.36f, 0.36f, 18, WoodMid, WoodLight, true );
    for ( int i = 0; i < 3; ++i )
    {
        const float t = 0.4f + i * 2.094f;
        mb.tube( { std::cos( t ) * 0.3f, 0, std::sin( t ) * 0.3f },
                 { std::cos( t ) * 0.2f, 0.63f, std::sin( t ) * 0.2f }, 0.018f, 6, WoodDark );
    }
    if ( season == WINTER )
    {
        // folded for the winter, a cap of snow on it and on the table
        const int n = 10;
        for ( int i = 0; i < n; ++i )
        {
            const float   t0 = 2.0f * Pi * i / n, t1 = 2.0f * Pi * ( i + 1 ) / n;
            const Vector3 top = { 0, 2.0f, 0 };
            const Vector3 p0 = { std::cos( t0 ) * 0.14f, 1.0f + ( i % 2 ) * 0.05f, std::sin( t0 ) * 0.14f },
                          p1 = { std::cos( t1 ) * 0.14f, 1.0f + ( ( i + 1 ) % 2 ) * 0.05f, std::sin( t1 ) * 0.14f };
            tri2( mb, top, p1, p0, i % 2 ? a : b );
        }
        ring( mb, { 0, 1.32f, 0 }, 0.105f, 0.105f, 0.012f, White, White, 14, 5 );
        snowOn( o.m_soft, { 0, 2.0f, 0 }, 0.06f, 0.06f, 0.05f );
        snowOn( o.m_soft, { 0, 0.66f, 0 }, 0.34f, 0.34f, 0.05f );
        return;
    }
    const int     n = 12;
    const float   R = 1.02f;
    const Vector3 top = { 0, 2.05f, 0 };
    for ( int i = 0; i < n; ++i )
    {
        const float   t0 = 2.0f * Pi * i / n, t1 = 2.0f * Pi * ( i + 1 ) / n;
        const Vector3 d0 = { std::cos( t0 ), 0, std::sin( t0 ) }, d1 = { std::cos( t1 ), 0, std::sin( t1 ) };
        const Vector3 m0 = d0 * ( R * 0.55f ) + Vector3{ 0, 1.92f, 0 },
                      m1 = d1 * ( R * 0.55f ) + Vector3{ 0, 1.92f, 0 };
        const Vector3 e0 = d0 * R + Vector3{ 0, 1.68f, 0 }, e1 = d1 * R + Vector3{ 0, 1.68f, 0 };
        const Color   c = i % 2 ? a : b, in = scaleColor( c, 0.8f );
        mb.triangle( top, m1, m0, c ), mb.triangle( top - Vector3{ 0, 0.01f, 0 }, m0, m1, in );
        mb.quad( m0, m1, e1, e0, c ), mb.quad( m0, e0, e1, m1, in );
        const Vector3 drop = { 0, -0.1f, 0 }, mid = ( e0 + e1 ) * 0.5f + drop;   // the scallop
        tri2( mb, e0, e1, mid, scaleColor( c, 0.93f ) );
        mb.tube( { 0, 1.72f, 0 }, m0 - Vector3{ 0, 0.02f, 0 }, 0.007f, 4, WoodLight );
    }
    blob( o.m_soft, { 0, 2.07f, 0 }, { 0.035f, 0.045f, 0.035f }, Brass, 8, 5 );
    for ( float s : { -1.0f, 1.0f } )   // two glasses, a bowl of cherries
    {
        mb.frustum( { s * 0.2f, 0.655f, 0.12f }, 0.1f, 0.027f, 0.034f, 10, { 255, 200, 120, 255 },
                    { 255, 226, 170, 255 }, true );
        mb.tube( { s * 0.2f, 0.69f, 0.12f }, { s * 0.2f + 0.03f, 0.83f, 0.12f }, 0.005f, 5, s > 0 ? Red : Blue );
    }
    mb.frustum( { 0, 0.655f, 0.23f }, 0.045f, 0.04f, 0.075f, 12, Blue, White, true );
    for ( int i = 0; i < 6; ++i )
        blob( o.m_soft, { std::cos( i * 1.05f ) * 0.035f, 0.71f, 0.23f + std::sin( i * 1.05f ) * 0.035f },
              { 0.02f, 0.02f, 0.02f }, { 200, 34, 50, 255 }, 7, 4 );
}

void hammock( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    for ( float s : { -1.0f, 1.0f } )
    {
        bar( mb, { s * 0.7f, 0.03f, 0 }, { s * 0.88f, 1.12f, 0 }, { 0, 0, 1 }, 0.035f, 0.035f, WoodMid );
        mb.cube( { s * 0.72f, 0.03f, 0 }, { 0.09f, 0.06f, 0.56f }, WoodDark );
        blob( mb, { s * 0.882f, 1.14f, 0 }, { 0.045f, 0.045f, 0.045f }, WoodLight, 8, 5 );
    }
    mb.cube( { 0, 0.05f, 0 }, { 1.4f, 0.05f, 0.07f }, WoodDark );
    TerraceMoverS m, c;
    auto          low = []( Vector3 p ) { return p - Vector3{ 0, 1.02f, 0 }; };
    const int     n = 14, stripes = 6;
    const Color   pal[3] = { { 236, 120, 90, 255 }, { 250, 214, 120, 255 }, { 96, 168, 170, 255 } };
    auto          sag = []( float t ) { return 1.0f - 0.52f * std::sin( Pi * t ); };
    auto          width = []( float t )
    { return 0.05f + 0.21f * std::pow( std::sin( Pi * std::clamp( t, 0.0f, 1.0f ) ), 0.55f ); };
    for ( int i = 0; i < n; ++i )
        for ( int k = 0; k < stripes; ++k )
        {
            const float t0 = static_cast<float>( i ) / n, t1 = static_cast<float>( i + 1 ) / n;
            auto        p = [&]( float t, int kk )
            {
                const float u = -1.0f + 2.0f * kk / stripes, w = width( t );
                return low( { -0.82f + 1.64f * t, sag( t ) * 1.02f + 0.09f * u * u * std::sin( Pi * t ), u * w } );
            };
            quad2( m.m_mesh, p( t0, k ), p( t1, k ), p( t1, k + 1 ), p( t0, k + 1 ), pal[k % 3] );
        }
    m.m_pivot = { 0, 1.02f, 0 };
    m.m_mode = TerraceMoveE::SWING_X, m.m_amount = 0.05f, m.m_speed = 1.1f;
    c.m_look = 1, c.m_pivot = m.m_pivot, c.m_mode = m.m_mode, c.m_amount = m.m_amount, c.m_speed = m.m_speed;
    cushion( c.m_mesh, low( { -0.42f, 0.7f, 0.0f } ), { 0.13f, 0.05f, 0.14f }, White,
             season == WINTER ? Color{ 200, 60, 60, 255 } : Color{ 110, 170, 190, 255 }, { 0, 0, -0.5f } );
    if ( season == WINTER )
        blob( c.m_mesh, low( { 0.2f, 0.56f, 0 } ), { 0.36f, 0.06f, 0.19f }, Snow, { 224, 232, 246, 255 }, 14, 6 );
    o.m_movers.push_back( std::move( m ) );
    o.m_movers.push_back( std::move( c ) );
}

void barrel( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const float  h = 0.62f;
    auto         rad = []( float t ) { return 0.215f + 0.055f * std::sin( Pi * t ); };
    const int    n = 6, staves = 18;
    for ( int i = 0; i < n; ++i )
        for ( int k = 0; k < staves; ++k )
        {
            const float   t0 = static_cast<float>( i ) / n, t1 = static_cast<float>( i + 1 ) / n,
                          a0 = 2.0f * Pi * k / staves, a1 = 2.0f * Pi * ( k + 1 ) / staves;
            const Vector3 p0 = { std::cos( a0 ) * rad( t0 ), h * t0, std::sin( a0 ) * rad( t0 ) },
                          p1 = { std::cos( a1 ) * rad( t0 ), h * t0, std::sin( a1 ) * rad( t0 ) };
            const Vector3 p2 = { std::cos( a1 ) * rad( t1 ), h * t1, std::sin( a1 ) * rad( t1 ) },
                          p3 = { std::cos( a0 ) * rad( t1 ), h * t1, std::sin( a0 ) * rad( t1 ) };
            mb.quad( p0, p3, p2, p1, mixColor( WoodMid, WoodDark, 0.2f + 0.45f * hash( k * 7 ) ) );
        }
    for ( float t : { 0.1f, 0.33f, 0.67f, 0.9f } )
        mb.frustum( { 0, h * t - 0.02f, 0 }, 0.04f, rad( t ) + 0.006f, rad( t ) + 0.006f, 18, Iron, Iron, false );
    mb.frustum( { 0, h - 0.02f, 0 }, 0.02f, 0.21f, 0.21f, 18, WoodDark, WoodLight, true );
    // the board, a game under way
    mb.cube( { 0, h + 0.012f, 0 }, { 0.36f, 0.024f, 0.36f }, WoodDark );
    for ( int x = 0; x < 6; ++x )
        for ( int z = 0; z < 6; ++z )
            mb.cube( { -0.1375f + 0.055f * x, h + 0.0255f, -0.1375f + 0.055f * z }, { 0.055f, 0.004f, 0.055f },
                     ( x + z ) % 2 ? Color{ 96, 62, 44, 255 } : Color{ 240, 218, 178, 255 } );
    const int spots[9][3] = { { 1, 0, 0 }, { 3, 0, 0 }, { 5, 0, 0 }, { 0, 1, 0 }, { 2, 3, 0 },
                              { 1, 4, 1 }, { 3, 4, 1 }, { 0, 5, 1 }, { 4, 5, 1 } };
    for ( const auto &s : spots )
        mb.frustum( { -0.1375f + 0.055f * s[0], h + 0.0275f, -0.1375f + 0.055f * s[1] }, 0.016f, 0.021f, 0.02f, 10,
                    s[2] ? Color{ 236, 226, 206, 255 } : Color{ 190, 62, 54, 255 },
                    s[2] ? White : Color{ 212, 78, 66, 255 }, true );
    if ( season == WINTER ) snowOn( o.m_soft, { 0.13f, h + 0.02f, -0.13f }, 0.09f, 0.08f, 0.028f );
}

void roseBench( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    bench( mb, 1.5f, { 232, 226, 212, 255 }, { 206, 198, 182, 255 } );
    // the arch behind it: two lattice posts and a bow, low enough for the feasts' strings above it
    const Color white = { 246, 242, 232, 255 };
    const float z0 = -0.19f, post = 0.98f, bow = 0.64f;
    auto        arch = [&]( float t, float r )
    { return Vector3{ -std::cos( Pi * t ) * r, post + std::sin( Pi * t ) * bow * r / 0.84f, z0 }; };
    for ( float zz : { -0.05f, 0.05f } )
        for ( float r : { 0.84f } )
        {
            for ( float s : { -1.0f, 1.0f } ) mb.cube( { s * r, post * 0.5f, z0 + zz }, { 0.03f, post, 0.03f }, white );
            for ( int i = 0; i < 12; ++i )
                mb.tube( arch( i / 12.0f, r ) + Vector3{ 0, 0, zz }, arch( ( i + 1 ) / 12.0f, r ) + Vector3{ 0, 0, zz },
                         0.015f, 6, white );
        }
    for ( int i = 0; i <= 12; ++i )
        mb.tube( arch( i / 12.0f, 0.84f ) - Vector3{ 0, 0, 0.05f }, arch( i / 12.0f, 0.84f ) + Vector3{ 0, 0, 0.05f },
                 0.01f, 5, white );
    for ( float s : { -1.0f, 1.0f } )
        for ( int i = 0; i < 5; ++i ) mb.cube( { s * 0.84f, 0.14f + 0.19f * i, z0 }, { 0.02f, 0.02f, 0.1f }, white );
    // the roses climb up both sides and over
    const Color bloom = season == SPRING   ? Color{ 250, 190, 206, 255 }
                        : season == AUTUMN ? Color{ 236, 128, 90, 255 }
                                           : Color{ 232, 84, 112, 255 };
    const Color leaf = season == AUTUMN ? Color{ 150, 140, 70, 255 } : Leaf;
    for ( int i = 0; i < 34; ++i )
    {
        const float   t = i / 33.0f;
        const Vector3 p = t < 0.3f   ? Vector3{ -0.84f, post * t / 0.3f, z0 }
                          : t > 0.7f ? Vector3{ 0.84f, post * ( 1.0f - t ) / 0.3f, z0 }
                                     : arch( ( t - 0.3f ) / 0.4f, 0.84f );
        const Vector3 q = p + Vector3{ ( hash( i ) - 0.5f ) * 0.07f, 0.02f + ( hash( i + 40 ) - 0.5f ) * 0.05f,
                                       ( hash( i + 80 ) - 0.5f ) * 0.05f + 0.02f };
        if ( season == WINTER )
        {
            blob( o.m_soft, q, { 0.045f, 0.04f, 0.045f }, { 96, 112, 84, 255 }, 7, 5 );
            if ( i % 3 == 0 )
                blob( o.m_soft, q + Vector3{ 0, 0.01f, 0.05f }, { 0.016f, 0.018f, 0.016f }, Red, 6, 4 );   // rose hips
            if ( t > 0.3f && t < 0.7f )
                blob( o.m_soft, q + Vector3{ 0, 0.035f, 0 }, { 0.06f, 0.028f, 0.05f }, Snow, 8, 4 );
            continue;
        }
        blob( o.m_soft, q, { 0.065f, 0.055f, 0.055f }, leaf, scaleColor( leaf, 0.75f ), 8, 5 );
        if ( i % 2 == 0 )
            blob( o.m_soft, q + Vector3{ ( hash( i + 9 ) - 0.5f ) * 0.05f, 0.02f, 0.055f }, { 0.034f, 0.032f, 0.026f },
                  bloom, scaleColor( bloom, 0.84f ), 8, 5 );
        else if ( season == SPRING )
            blob( o.m_soft, q + Vector3{ 0, 0.02f, 0.05f }, { 0.016f, 0.02f, 0.014f }, bloom, 6, 4 );
    }
    cushion( o.m_soft, { 0.42f, 0.62f, 0.02f }, { 0.15f, 0.14f, 0.05f }, bloom, White, { -0.28f, 0, -0.1f } );
}

// ---- Pots, flowers ----

/** @brief The bush in its pot as it was, in winter with a cap of snow. */
void bush( TerraceShapeS &o, int season )
{
    o.m_plain.frustum( {}, 0.42f, 0.2f, 0.27f, 12, Clay, scaleColor( Clay, 1.1f ), true );
    const float top =
        season == WINTER ? 0.305f : 0.32f;   // the snow weighs on it: with its cap it is as high as without
    blob( o.m_plain, { 0, 0.68f, 0 }, { 0.34f, top, 0.34f }, Leaf, scaleColor( Leaf, 0.7f ), 12, 8 );
    if ( season == WINTER ) snowOn( o.m_soft, { 0.01f, 0.938f, 0.01f }, 0.2f, 0.19f, 0.06f );
}

/** @brief The flower box as it was (Clubhouse.cpp's second box of the rail, seen from the terrace). */
void flowerBox( MeshBuilder &mb, int season )
{
    mb.cube( { 0, 0.1f, 0 }, { 1.1f, 0.2f, 0.24f }, WoodMid );
    const Color spring[3] = { { 250, 170, 196, 255 }, { 252, 222, 90, 255 }, { 250, 250, 240, 255 } };
    const Color summer[3] = { { 222, 60, 60, 255 }, { 240, 90, 120, 255 }, { 250, 250, 240, 255 } };
    const Color autumn[3] = { { 236, 132, 40, 255 }, { 200, 80, 50, 255 }, { 246, 196, 70, 255 } };
    for ( int i = 0; i < 7; ++i )
    {
        const Vector3 p = { 0.42f - 0.14f * i, 0.24f + 0.03f * hash( i + 7 ), 0 };
        if ( season == WINTER )
        {
            mb.frustum( p - Vector3{ 0, 0.02f, 0 }, 0.2f, 0.07f, 0.0f, 6, { 50, 96, 66, 255 }, { 70, 120, 80, 255 } );
            if ( i % 2 == 0 )
                blob( mb, p + Vector3{ -0.03f, 0.08f, -0.03f }, { 0.025f, 0.025f, 0.025f }, { 210, 40, 40, 255 }, 5,
                      3 );
            continue;
        }
        blob( mb, p, { 0.07f, 0.06f, 0.07f }, Leaf, scaleColor( Leaf, 0.8f ), 6, 4 );
        const Color *pal = season == SPRING ? spring : season == SUMMER ? summer : autumn;
        blob( mb, p + Vector3{ 0, 0.08f, 0 }, { 0.055f, 0.045f, 0.055f }, pal[( i + 1 ) % 3],
              scaleColor( pal[( i + 1 ) % 3], 0.85f ), 7, 4 );
    }
}

void sunflowers( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    clayPot( mb, 0.24f, 0.36f, { 96, 140, 176, 255 } );
    ring( mb, { 0, 0.2f, 0 }, 0.212f, 0.212f, 0.012f, White, White, 20, 5 );
    if ( season == SPRING )
    {
        // tulips
        const Color t[4] = {
            { 236, 84, 90, 255 }, { 252, 204, 84, 255 }, { 246, 150, 190, 255 }, { 250, 246, 240, 255 }
        };
        for ( int i = 0; i < 9; ++i )
        {
            const float   a = 2.4f * i, r = 0.15f * std::sqrt( ( i + 0.4f ) / 9.0f );
            const Vector3 b = { std::cos( a ) * r, 0.36f, std::sin( a ) * r },
                          h = { std::cos( a ) * r * 1.5f, 0.64f + 0.12f * hash( i + 3 ), std::sin( a ) * r * 1.5f };
            mb.tube( b, h, 0.009f, 5, Leaf );
            blade( mb, b, b + Vector3{ std::cos( a + 0.6f ) * 0.09f, 0.21f, std::sin( a + 0.6f ) * 0.09f }, 0.022f,
                   Leaf );
            blob( o.m_soft, h + Vector3{ 0, 0.03f, 0 }, { 0.036f, 0.05f, 0.036f }, scaleColor( t[i % 4], 1.05f ),
                  scaleColor( t[i % 4], 0.86f ), 8, 6 );
        }
        return;
    }
    const float hs[3] = { 1.16f, 0.94f, 0.76f }, xs[3] = { 0.02f, -0.15f, 0.15f }, zs[3] = { -0.06f, 0.04f, 0.08f };
    for ( int i = 0; i < 3; ++i )
    {
        const bool    dry = season == WINTER, late = season == AUTUMN;
        const Vector3 b = { xs[i] * 0.6f, 0.35f, zs[i] * 0.6f }, h = { xs[i] * 1.1f, hs[i], zs[i] + 0.02f };
        const Color   stem = dry ? Color{ 150, 130, 86, 255 } : Color{ 104, 150, 70, 255 };
        mb.tube( b, h - Vector3{ 0, 0.0f, 0.02f }, 0.014f, 6, stem );
        if ( !dry )
            for ( int k = 0; k < 3; ++k )
            {
                const float   t = 0.25f + 0.22f * k, a = k * 2.2f + i;
                const Vector3 p = Vector3Lerp( b, h, t );
                blade( mb, p, p + Vector3{ std::cos( a ) * 0.13f, 0.03f, std::sin( a ) * 0.13f }, 0.04f,
                       late ? Color{ 150, 150, 70, 255 } : Leaf );
            }
        const Vector3 n = { xs[i] * 0.8f, dry ? -0.55f : late ? -0.12f : 0.25f, 1.0f };
        if ( !dry )
            blossom( mb, h, n, 0.115f, 14, late ? Color{ 226, 160, 50, 255 } : Color{ 255, 206, 54, 255 },
                     { 110, 72, 44, 255 }, 0.12f );
        blob( o.m_soft, h + Vector3Normalize( n ) * 0.012f, { 0.055f, 0.055f, 0.028f }, { 116, 76, 46, 255 },
              { 84, 54, 36, 255 }, 10, 6 );
        if ( dry ) snowOn( o.m_soft, h + Vector3{ 0, 0.045f, 0 }, 0.05f, 0.036f, 0.022f );
    }
    if ( season == WINTER ) snowOn( o.m_soft, { 0, 0.36f, 0 }, 0.2f, 0.2f, 0.05f );
}

void lemon( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const bool   winter = season == WINTER;
    if ( winter )
    {
        // a jute sack round the pot, tied with a red ribbon
        Sculpt      s;
        const Color jute = { 208, 176, 124, 255 };
        s.cone( { 0, 0.12f, 0 }, { 0, 0.26f, 0 }, 0.2f, 0.22f, jute, 0.0f );
        s.cone( { 0, 0.3f, 0 }, { 0, 0.42f, 0 }, 0.17f, 0.13f, jute, 0.05f );
        for ( int i = 0; i < 9; ++i )
            s.ellipsoid( { std::cos( i * 0.698f ) * 0.12f, 0.47f, std::sin( i * 0.698f ) * 0.12f },
                         { 0.045f, 0.05f, 0.045f }, scaleColor( jute, 1.06f ), 0.03f );
        s.carveBox( { 0, -0.2f, 0 }, { 0.5f, 0.2f, 0.5f } );
        s.build( o.m_soft, 34 );
        ring( o.m_soft, { 0, 0.415f, 0 }, 0.142f, 0.142f, 0.016f, Red, Red, 20, 6 );
        for ( float sd : { -1.0f, 1.0f } )
            blob( o.m_soft, { sd * 0.045f, 0.43f, 0.16f }, { 0.045f, 0.028f, 0.018f }, Red, 8, 5 );
    }
    else
        clayPot( mb, 0.21f, 0.34f );
    mb.tube( { 0, 0.33f, 0 }, { 0.01f, 0.86f, 0 }, 0.022f, 8, WoodDark );
    const Color green = { 76, 140, 72, 255 };
    blob( o.m_soft, { 0, 1.06f, 0 }, { 0.27f, 0.26f, 0.27f }, scaleColor( green, 1.1f ), scaleColor( green, 0.72f ), 14,
          9 );
    for ( int i = 0; i < 7; ++i )
        blob( o.m_soft,
              { std::cos( i * 0.9f ) * 0.19f, 1.0f + 0.14f * std::sin( i * 1.7f ), std::sin( i * 0.9f ) * 0.19f },
              { 0.12f, 0.11f, 0.12f }, scaleColor( green, 1.12f ), scaleColor( green, 0.78f ), 9, 6 );
    if ( winter )
    {
        snowOn( o.m_soft, { 0, 1.25f, 0 }, 0.2f, 0.2f, 0.09f );
        return;
    }
    for ( int i = 0; i < 9; ++i )
    {
        const float   a = 0.4f + i * 0.72f, up = 0.12f * std::sin( i * 2.3f );
        const Vector3 p = { std::sin( a ) * 0.275f, 1.03f + up, std::cos( a ) * 0.275f };
        if ( season == SPRING )
            blossom( mb, p * 1.0f + Vector3{ std::sin( a ), 0.2f, std::cos( a ) } * 0.02f,
                     { std::sin( a ), 0.3f, std::cos( a ) }, 0.036f, 5, White, { 252, 220, 90, 255 } );
        else
            blob( o.m_soft, p - Vector3{ 0, 0.02f, 0 }, { 0.034f, 0.044f, 0.034f }, { 255, 226, 70, 255 },
                  { 240, 190, 40, 255 }, 9, 6 );
    }
}

void lavender( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    mb.frustum( {}, 0.3f, 0.19f, 0.24f, 18, scaleColor( Zinc, 0.9f ), Zinc, false );
    ring( mb, { 0, 0.3f, 0 }, 0.24f, 0.24f, 0.013f, scaleColor( Zinc, 1.08f ), Zinc, 20, 6 );
    mb.frustum( { 0, 0.28f, 0 }, 0.01f, 0.23f, 0.23f, 14, Earth, Earth, true );
    for ( float s : { -1.0f, 1.0f } ) ring( mb, { s * 0.235f, 0.24f, 0 }, 0.03f, 0.04f, 0.009f, Zinc, Zinc, 10, 5 );
    const Color grey = { 126, 156, 116, 255 };
    blob( o.m_soft, { 0, 0.33f, 0 }, { 0.22f, 0.13f, 0.22f }, grey, scaleColor( grey, 0.74f ), 14, 7 );
    if ( season == WINTER )
    {
        snowOn( o.m_soft, { 0, 0.42f, 0 }, 0.19f, 0.19f, 0.07f );
        return;
    }
    const Color flower = season == SPRING   ? Color{ 172, 176, 210, 255 }
                         : season == AUTUMN ? Color{ 200, 104, 160, 255 }
                                            : Color{ 146, 112, 206, 255 };
    for ( int i = 0; i < 30; ++i )
    {
        const float   a = 2.4f * i, r = std::sqrt( ( i + 0.5f ) / 30.0f );
        const Vector3 b = { std::cos( a ) * r * 0.17f, 0.36f, std::sin( a ) * r * 0.17f };
        const Vector3 d = Vector3Normalize( { std::cos( a ) * r * 0.55f, 1.0f, std::sin( a ) * r * 0.55f } );
        const float   len = ( season == SPRING ? 0.13f : 0.24f ) + 0.06f * hash( i );
        mb.tube( b, b + d * len, 0.005f, 4, grey );
        blob( o.m_soft, b + d * ( len + 0.025f ), { 0.018f, 0.045f, 0.018f }, scaleColor( flower, 1.1f ),
              scaleColor( flower, 0.86f ), 6, 5 );
    }
}

void herbs( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const float  w = 0.38f, d = 0.13f;
    for ( float s : { -1.0f, 1.0f } )
    {
        for ( int i = 0; i < 2; ++i )
        {
            mb.cube( { 0, 0.05f + 0.095f * i, s * d }, { 2 * w, 0.085f, 0.018f },
                     mixColor( WoodLight, WoodMid, 0.3f + 0.4f * i ) );
            mb.cube( { s * w, 0.05f + 0.095f * i, 0 }, { 0.018f, 0.085f, 2 * d }, WoodMid );
        }
        for ( float x : { -1.0f, 1.0f } )
            mb.cube( { x * ( w - 0.02f ), 0.1f, s * ( d - 0.02f ) }, { 0.03f, 0.2f, 0.03f }, WoodDark );
    }
    mb.cube( { 0, 0.14f, 0 }, { 2 * w - 0.02f, 0.02f, 2 * d - 0.02f }, Earth );
    if ( season == WINTER )
    {
        for ( int i = 0; i < 3; ++i )   // ornamental cabbages under a little snow
        {
            const Vector3 c = { -0.25f + 0.25f * i, 0.16f, 0 };
            const Color   in = i % 2 ? Color{ 246, 236, 220, 255 } : Color{ 196, 96, 156, 255 };
            blossom( mb, c, { 0, 1, 0.1f }, 0.115f, 9, { 110, 150, 112, 255 }, in, 0.35f );
            blossom( mb, c + Vector3{ 0, 0.03f, 0 }, { 0, 1, 0.1f }, 0.08f, 8, in, in, 0.45f );
            snowOn( o.m_soft, c + Vector3{ 0.045f, 0.055f, -0.02f }, 0.04f, 0.035f, 0.016f );
        }
        return;
    }
    const Color g[3] = { { 84, 154, 70, 255 }, { 110, 170, 86, 255 }, { 120, 184, 90, 255 } };
    for ( int i = 0; i < 6; ++i )
        blob( o.m_soft,
              { -0.26f + 0.05f * std::cos( i * 1.05f ), 0.2f + 0.02f * ( i % 2 ), 0.05f * std::sin( i * 1.05f ) },
              { 0.055f, 0.06f, 0.055f }, g[0], scaleColor( g[0], 0.75f ), 7, 5 );
    for ( int i = 0; i < 16; ++i )   // chives, with violet pompoms in summer
    {
        const float   a = 2.4f * i, r = 0.05f * std::sqrt( ( i + 0.5f ) / 16.0f );
        const Vector3 b = { std::cos( a ) * r, 0.14f, std::sin( a ) * r },
                      t = { std::cos( a ) * r * 2.4f, 0.34f + 0.05f * hash( i ), std::sin( a ) * r * 1.9f };
        mb.tube( b, t, 0.0055f, 4, g[1] );
        if ( season == SUMMER && i % 4 == 0 )
            blob( o.m_soft, t, { 0.02f, 0.02f, 0.02f }, { 180, 130, 210, 255 }, 7, 5 );
    }
    for ( int i = 0; i < 8; ++i )   // basil: big shiny leaves
        blob( o.m_soft,
              { 0.26f + 0.055f * std::cos( i * 0.785f ), 0.2f + 0.045f * ( i % 3 ), 0.055f * std::sin( i * 0.785f ) },
              { 0.04f, 0.02f, 0.032f }, g[2], scaleColor( g[2], 0.82f ), 8, 5 );
    for ( int i = 0; i < 3; ++i )   // name labels
    {
        mb.cube( { -0.17f + 0.25f * i - ( i == 2 ? 0.05f : 0.0f ), 0.2f, 0.1f }, { 0.012f, 0.14f, 0.006f }, WoodLight );
        mb.cube( { -0.17f + 0.25f * i - ( i == 2 ? 0.05f : 0.0f ), 0.26f, 0.106f }, { 0.07f, 0.04f, 0.006f }, White );
    }
}

void hangBasket( TerraceShapeS &o, int season )
{
    TerraceMoverS m, s;
    for ( int i = 0; i < 3; ++i )
    {
        const float a = 0.5f + i * 2.094f;
        m.m_mesh.tube( { 0, 0, 0 }, { std::cos( a ) * 0.16f, -0.42f, std::sin( a ) * 0.16f }, 0.006f, 4, WoodDark );
    }
    ring( m.m_mesh, { 0, -0.42f, 0 }, 0.17f, 0.17f, 0.018f, Wicker, WickerDark, 22, 6 );
    ring( m.m_mesh, { 0, -0.46f, 0 }, 0.155f, 0.155f, 0.02f, WickerDark, Wicker, 22, 6 );
    ring( m.m_mesh, { 0, -0.5f, 0 }, 0.12f, 0.12f, 0.022f, Wicker, WickerDark, 20, 6 );
    blob( m.m_mesh, { 0, -0.5f, 0 }, { 0.12f, 0.055f, 0.12f }, WickerDark, 12, 6 );
    flowerBed( s.m_mesh, m.m_mesh, { 0, -0.41f, 0 }, 0.2f, 0.2f, 0.12f, season, 16, 3 );
    if ( season != WINTER )
        for ( int i = 0; i < 9; ++i )   // trailing
        {
            const float a = i * 0.7f + 0.2f, len = 0.14f + 0.12f * hash( i + 5 );
            for ( int k = 0; k < 4; ++k )
            {
                const Vector3 p = { std::sin( a ) * ( 0.19f + 0.012f * k ), -0.43f - len * k / 3.0f,
                                    std::cos( a ) * ( 0.19f + 0.012f * k ) };
                blob( s.m_mesh, p, { 0.026f, 0.024f, 0.026f }, Leaf, LeafDark, 6, 4 );
                if ( k == 3 || ( k == 1 && i % 2 ) )
                    blob( s.m_mesh, p + Vector3{ std::sin( a ) * 0.02f, 0, std::cos( a ) * 0.02f },
                          { 0.02f, 0.02f, 0.02f }, flowerColours( season )[i % 4], 6, 4 );
            }
        }
    m.m_mode = s.m_mode = TerraceMoveE::SWING_Z;
    m.m_amount = s.m_amount = 0.035f;
    m.m_speed = s.m_speed = 1.2f;
    s.m_look = 1;
    o.m_movers.push_back( std::move( m ) );
    o.m_movers.push_back( std::move( s ) );
}

void bouquet( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    // a white jug with a blue band and a handle
    mb.frustum( {}, 0.09f, 0.055f, 0.078f, 16, White, White, false );
    mb.frustum( { 0, 0.09f, 0 }, 0.07f, 0.078f, 0.05f, 16, White, White, false );
    mb.frustum( { 0, 0.075f, 0 }, 0.03f, 0.078f, 0.0785f, 16, Blue, Blue, false );
    ring( mb, { 0, 0.165f, 0 }, 0.05f, 0.05f, 0.007f, White, White, 16, 5 );
    for ( int i = 0; i < 6; ++i )
    {
        const float a = -1.1f + 0.44f * i, b = a + 0.44f;
        mb.tube( { 0.07f + 0.035f * std::cos( a ), 0.1f + 0.045f * std::sin( a ), 0 },
                 { 0.07f + 0.035f * std::cos( b ), 0.1f + 0.045f * std::sin( b ), 0 }, 0.007f, 5, White );
    }
    const Color *pal = flowerColours( season );
    for ( int i = 0; i < 13; ++i )
    {
        const float   a = 2.4f * i, r = std::sqrt( ( i + 0.4f ) / 13.0f );
        const Vector3 t = { std::cos( a ) * r * 0.15f, 0.4f - 0.13f * r * r + 0.03f * hash( i ),
                            std::sin( a ) * r * 0.15f },
                      d = { std::cos( a ) * r, 0.8f, std::sin( a ) * r };
        mb.tube( { std::cos( a ) * 0.02f, 0.14f, std::sin( a ) * 0.02f }, t, 0.005f, 4, Leaf );
        if ( season == WINTER )
        {
            if ( i % 3 == 0 )
                blob( o.m_soft, t, { 0.026f, 0.026f, 0.026f }, Red, 7, 5 ),
                    blob( o.m_soft, t + Vector3{ 0.03f, -0.02f, 0.01f }, { 0.02f, 0.02f, 0.02f }, Red, 7, 5 );
            else
                mb.frustum( t - Vector3{ 0, 0.1f, 0 }, 0.15f, 0.045f, 0.0f, 6, { 56, 104, 70, 255 },
                            { 84, 134, 92, 255 } );
            continue;
        }
        if ( season == SPRING )
            blob( o.m_soft, t, { 0.03f, 0.042f, 0.03f }, scaleColor( pal[i % 4], 1.05f ),
                  scaleColor( pal[i % 4], 0.86f ), 8, 6 );
        else
            blossom( mb, t, d, 0.052f, season == AUTUMN ? 9 : 6, pal[i % 4],
                     season == AUTUMN ? Color{ 130, 80, 40, 255 } : Color{ 252, 214, 90, 255 }, 0.3f );
        if ( i > 6 )
            blade( mb, { t.x * 0.5f, 0.24f, t.z * 0.5f }, { t.x * 1.15f, t.y - 0.05f, t.z * 1.15f }, 0.022f, Leaf );
    }
}

void barrow( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  green = { 90, 146, 128, 255 };
    // the tray, wider at the top, the wheel in front, two handles behind
    const float   y0 = 0.24f, y1 = 0.44f;
    const Vector3 b[4] = { { -0.15f, y0, 0.24f }, { 0.15f, y0, 0.24f }, { 0.19f, y0, -0.2f }, { -0.19f, y0, -0.2f } },
                  t[4] = { { -0.22f, y1, 0.36f }, { 0.22f, y1, 0.36f }, { 0.26f, y1, -0.26f }, { -0.26f, y1, -0.26f } };
    for ( int i = 0; i < 4; ++i )
        quad2( mb, b[i], b[( i + 1 ) % 4], t[( i + 1 ) % 4], t[i], i % 2 ? green : scaleColor( green, 0.93f ) );
    quad2( mb, b[0], b[1], b[2], b[3], scaleColor( green, 0.8f ) );
    for ( int i = 0; i < 4; ++i ) mb.tube( t[i], t[( i + 1 ) % 4], 0.012f, 6, scaleColor( green, 1.12f ) );
    for ( float s : { -1.0f, 1.0f } )
    {
        mb.tube( { s * 0.05f, 0.11f, 0.41f }, { s * 0.2f, 0.27f, -0.25f }, 0.018f, 6, WoodMid );
        mb.tube( { s * 0.2f, 0.27f, -0.25f }, { s * 0.22f, 0.36f, -0.52f }, 0.018f, 6, WoodMid );
        mb.tube( { s * 0.22f, 0.355f, -0.5f }, { s * 0.222f, 0.375f, -0.565f }, 0.024f, 7, Red );
        mb.tube( { s * 0.18f, 0.26f, -0.18f }, { s * 0.2f, 0.0f, -0.22f }, 0.016f, 6, Iron );
    }
    // the wheel: a tyre upright (about x) with spokes
    const Vector3 w = { 0, 0.115f, 0.42f };
    MeshBuilder   tyre;
    ring( tyre, {}, 0.092f, 0.092f, 0.023f, Iron, Iron, 18, 6 );
    mb.append( tyre, MatrixMultiply( MatrixRotateZ( Pi * 0.5f ), MatrixTranslate( w.x, w.y, w.z ) ) );
    for ( int i = 0; i < 3; ++i )
    {
        const Vector3 d = { 0, std::cos( i * 1.047f ) * 0.09f, std::sin( i * 1.047f ) * 0.09f };
        mb.tube( w - d, w + d, 0.007f, 4, Red );
    }
    mb.tube( w - Vector3{ 0.06f, 0, 0 }, w + Vector3{ 0.06f, 0, 0 }, 0.014f, 6, Red );
    flowerBed( o.m_soft, mb, { 0, 0.43f, 0.04f }, 0.21f, 0.28f, 0.16f, season, 20, 1 );
}

// ---- Lamps ----

void lantern( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  metal = { 62, 84, 92, 255 };
    mb.cube( { 0, 0.02f, 0 }, { 0.24f, 0.04f, 0.24f }, metal );
    for ( float x : { -1.0f, 1.0f } )
        for ( float z : { -1.0f, 1.0f } )
        {
            mb.cube( { x * 0.1f, 0.2f, z * 0.1f }, { 0.018f, 0.34f, 0.018f }, metal );
            mb.cube( { x * 0.1f, 0.035f, z * 0.1f }, { 0.03f, 0.03f, 0.03f }, metal );
        }
    mb.cube( { 0, 0.37f, 0 }, { 0.25f, 0.025f, 0.25f }, metal );
    mb.frustum( { 0, 0.382f, 0 }, 0.07f, 0.168f, 0.05f, 4, metal, scaleColor( metal, 1.2f ), true );
    mb.frustum( { 0, 0.45f, 0 }, 0.03f, 0.03f, 0.03f, 8, metal, metal, true );
    MeshBuilder handle;
    ring( handle, {}, 0.035f, 0.035f, 0.006f, metal, metal, 14, 5 );
    mb.append( handle, MatrixMultiply( MatrixRotateX( Pi * 0.5f ), MatrixTranslate( 0, 0.51f, 0 ) ) );
    candle( o, { 0, 0.04f, 0 }, 0.14f );
    for ( float s : { -1.0f, 1.0f } )   // the panes' rims hint the glass
    {
        mb.cube( { s * 0.1f, 0.2f, 0 }, { 0.006f, 0.006f, 0.2f }, metal );
        mb.cube( { 0, 0.2f, s * 0.1f }, { 0.2f, 0.006f, 0.006f }, metal );
    }
    if ( season == WINTER ) snowOn( o.m_soft, { 0, 0.43f, 0 }, 0.11f, 0.11f, 0.035f );
}

void wallLamp( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    mb.cube( { 0, 0.06f, 0.012f }, { 0.11f, 0.3f, 0.024f }, Iron );
    mb.tube( { 0, 0.14f, 0.02f }, { 0, 0.2f, 0.12f }, 0.012f, 6, Iron );
    mb.tube( { 0, 0.2f, 0.12f }, { 0, 0.16f, 0.19f }, 0.012f, 6, Iron );
    for ( int i = 0; i < 7; ++i )   // a curl under the arm
    {
        const float a = i * 0.75f, b = a + 0.75f, r0 = 0.05f - 0.006f * i, r1 = 0.044f - 0.006f * i;
        mb.tube( { 0, 0.09f + std::sin( a ) * r0, 0.075f - std::cos( a ) * r0 },
                 { 0, 0.09f + std::sin( b ) * r1, 0.075f - std::cos( b ) * r1 }, 0.007f, 5, Iron );
    }
    const Vector3 c = { 0, 0, 0.19f };
    mb.frustum( c + Vector3{ 0, 0.1f, 0 }, 0.07f, 0.11f, 0.02f, 6, Iron, scaleColor( Iron, 1.2f ), true );
    o.m_lamp.frustum( c + Vector3{ 0, -0.1f, 0 }, 0.2f, 0.055f, 0.085f, 6, Glow, Glow, true );
    mb.frustum( c + Vector3{ 0, -0.125f, 0 }, 0.03f, 0.035f, 0.06f, 6, Iron, Iron, true );
    for ( int i = 0; i < 6; ++i )
    {
        const float a = i * 1.047f;
        mb.tube( c + Vector3{ std::cos( a ) * 0.057f, -0.1f, std::sin( a ) * 0.057f },
                 c + Vector3{ std::cos( a ) * 0.087f, 0.1f, std::sin( a ) * 0.087f }, 0.006f, 4, Iron );
    }
    blob( mb, c + Vector3{ 0, -0.14f, 0 }, { 0.016f, 0.02f, 0.016f }, Iron, 6, 4 );
    o.m_glow.push_back( { c, 0.42f, { 255, 196, 112, 120 } } );
    if ( season == WINTER ) snowOn( o.m_soft, c + Vector3{ 0, 0.15f, 0 }, 0.075f, 0.075f, 0.03f );
}

void paperLamps( TerraceShapeS &o )
{
    const struct
    {
        Vector3 m_at;
        float   m_r, m_drop;
        Color   m_c;
    } lamps[2] = { { { -0.12f, 0, 0.02f }, 0.145f, 0.3f, { 248, 128, 66, 255 } },
                   { { 0.14f, 0, -0.03f }, 0.115f, 0.5f, { 255, 214, 120, 255 } } };
    for ( const auto &l : lamps )
    {
        TerraceMoverS body, wire;
        body.m_look = 2;
        const Vector3 c = { 0, -l.m_drop - l.m_r * 0.9f, 0 };
        const int     rib = 9, seg = 16;
        for ( int i = 0; i < rib; ++i )
            for ( int k = 0; k < seg; ++k )
            {
                // a ribbed ball: each rib bulges
                auto p = [&]( float t, int kk, Vector3 &n )
                {
                    const float a = Pi * ( 0.1f + 0.8f * t ), b = 2.0f * Pi * kk / seg,
                                bulge = 1.0f + 0.05f * std::fabs( std::sin( t * rib * Pi ) );
                    n = Vector3Normalize(
                        { std::sin( a ) * std::cos( b ), std::cos( a ), std::sin( a ) * std::sin( b ) } );
                    return c + Vector3{ n.x * l.m_r * bulge, n.y * l.m_r * 0.92f, n.z * l.m_r * bulge };
                };
                const float t0 = static_cast<float>( i ) / rib, tm = ( i + 0.5f ) / rib,
                            t1 = static_cast<float>( i + 1 ) / rib;
                Vector3     n0, n1, n2, n3;
                for ( int h = 0; h < 2; ++h )
                {
                    const float   u0 = h ? tm : t0, u1 = h ? t1 : tm;
                    const Vector3 p0 = p( u0, k, n0 ), p1 = p( u0, k + 1, n1 ), p2 = p( u1, k + 1, n2 ),
                                  p3 = p( u1, k, n3 );
                    const Color   col = scaleColor( l.m_c, h ? 0.84f : 0.98f );   // the ribs show when it glows, too
                    body.m_mesh.vertex( p0, n0, col ), body.m_mesh.vertex( p1, n1, col ),
                        body.m_mesh.vertex( p2, n2, col );
                    body.m_mesh.vertex( p0, n0, col ), body.m_mesh.vertex( p2, n2, col ),
                        body.m_mesh.vertex( p3, n3, col );
                }
            }
        wire.m_mesh.tube( {}, c + Vector3{ 0, l.m_r * 0.86f, 0 }, 0.005f, 4, WoodDark );
        for ( float s : { 0.88f, -0.92f } )
            wire.m_mesh.frustum( c + Vector3{ 0, l.m_r * s - 0.008f, 0 }, 0.02f, l.m_r * 0.34f, l.m_r * 0.34f, 12, Red,
                                 Red, true );
        wire.m_mesh.tube( c - Vector3{ 0, l.m_r * 0.9f, 0 }, c - Vector3{ 0, l.m_r * 0.9f + 0.07f, 0 }, 0.007f, 5,
                          Red );
        body.m_pivot = wire.m_pivot = l.m_at;
        body.m_mode = wire.m_mode = TerraceMoveE::SWING_Z;
        body.m_amount = wire.m_amount = 0.05f, body.m_speed = wire.m_speed = 1.0f + l.m_drop,
        body.m_phase = wire.m_phase = l.m_drop * 9.0f;
        o.m_glow.push_back( { l.m_at + c, l.m_r * 2.5f, { l.m_c.r, l.m_c.g, l.m_c.b, 56 } } );
        o.m_movers.push_back( std::move( body ) );
        o.m_movers.push_back( std::move( wire ) );
    }
}

void fireflies( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  glass = { 214, 236, 236, 255 };
    // the glass is hinted: its foot, its rim and a few bright lines; grass and a twig inside
    mb.frustum( {}, 0.012f, 0.085f, 0.09f, 18, glass, glass, true );
    for ( int i = 0; i < 6; ++i )
    {
        const float a = i * 1.047f + 0.2f, c = std::cos( a ), s = std::sin( a );
        mb.tube( { c * 0.09f, 0.01f, s * 0.09f }, { c * 0.095f, 0.17f, s * 0.095f }, 0.0028f, 4, White );
        mb.tube( { c * 0.095f, 0.17f, s * 0.095f }, { c * 0.066f, 0.21f, s * 0.066f }, 0.0028f, 4, White );
    }
    for ( float y : { 0.012f, 0.17f } )
        ring( mb, { 0, y, 0 }, y < 0.1f ? 0.09f : 0.095f, y < 0.1f ? 0.09f : 0.095f, 0.004f, glass, White, 20, 4 );
    ring( mb, { 0, 0.215f, 0 }, 0.066f, 0.066f, 0.008f, White, glass, 18, 5 );
    ring( mb, { 0, 0.2f, 0 }, 0.068f, 0.068f, 0.006f, Red, White, 18, 5 );   // a twine
    blob( o.m_soft, { 0, 0.02f, 0 }, { 0.076f, 0.026f, 0.076f }, season == WINTER ? Snow : Color{ 120, 170, 84, 255 },
          season == WINTER ? Snow : LeafDark, 12, 5 );
    for ( int i = 0; i < 7; ++i )
        blade( mb, { std::cos( i * 0.9f ) * 0.04f, 0.03f, std::sin( i * 0.9f ) * 0.04f },
               { std::cos( i * 0.9f ) * 0.055f, 0.09f + 0.04f * hash( i ), std::sin( i * 0.9f ) * 0.055f }, 0.006f,
               Leaf );
    // the lid leans at the glass
    MeshBuilder lid;
    lid.frustum( {}, 0.02f, 0.07f, 0.07f, 16, Brass, scaleColor( Brass, 1.1f ), true );
    mb.append( lid, MatrixMultiply( MatrixRotateZ( 1.25f ), MatrixTranslate( -0.115f, 0.066f, 0.06f ) ) );
    for ( int i = 0; i < 7; ++i )
        o.m_glow.push_back( { { 0.045f * std::cos( i * 2.4f ), 0.07f + 0.02f * i, 0.045f * std::sin( i * 2.4f ) },
                              0.034f,
                              { 226, 255, 120, 235 },
                              true } );
    o.m_glow.push_back( { { 0, 0.11f, 0 }, 0.26f, { 214, 250, 130, 66 } } );
}

void fireBowl( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  stone = { 168, 162, 154, 255 }, rust = { 122, 84, 66, 255 };
    for ( int i = 0; i < 9; ++i )   // a ring of field stones on a slab, so the boards stay cool
    {
        const float a = i * 0.698f;
        blob( o.m_soft, { std::cos( a ) * 0.32f, 0.055f, std::sin( a ) * 0.32f }, { 0.09f, 0.05f, 0.075f },
              scaleColor( stone, 0.92f + 0.2f * hash( i ) ), scaleColor( stone, 0.7f ), 9, 6 );
    }
    mb.frustum( {}, 0.03f, 0.36f, 0.34f, 20, scaleColor( stone, 0.8f ), scaleColor( stone, 0.9f ), true );
    for ( int i = 0; i < 3; ++i )
    {
        const float a = 0.6f + i * 2.094f;
        mb.tube( { std::cos( a ) * 0.2f, 0.03f, std::sin( a ) * 0.2f },
                 { std::cos( a ) * 0.13f, 0.24f, std::sin( a ) * 0.13f }, 0.014f, 6, Iron );
    }
    mb.frustum( { 0, 0.2f, 0 }, 0.06f, 0.1f, 0.21f, 18, rust, rust, false );
    mb.frustum( { 0, 0.26f, 0 }, 0.07f, 0.21f, 0.27f, 18, rust, scaleColor( rust, 1.15f ), false );
    mb.frustum( { 0, 0.262f, 0 }, 0.0f, 0.22f, 0.22f, 16, { 60, 46, 42, 255 }, { 60, 46, 42, 255 }, true );
    mb.frustum( { 0, 0.258f, 0 }, 0.012f, 0.22f, 0.22f, 16, { 60, 46, 42, 255 }, { 60, 46, 42, 255 }, true );
    ring( mb, { 0, 0.33f, 0 }, 0.27f, 0.27f, 0.013f, scaleColor( rust, 1.25f ), scaleColor( rust, 1.1f ), 22, 6 );
    for ( int i = 0; i < 5; ++i )
    {
        const float a = i * 1.257f;
        mb.tube( { std::cos( a ) * 0.18f, 0.29f, std::sin( a ) * 0.18f },
                 { std::cos( a + 2.6f ) * 0.05f, 0.41f, std::sin( a + 2.6f ) * 0.05f }, 0.03f, 7,
                 i % 2 ? WoodDark : WoodMid );
    }
    if ( season == WINTER ) blob( o.m_soft, { 0.23f, 0.09f, 0.2f }, { 0.1f, 0.03f, 0.08f }, Snow, 9, 5 );
    const Color flame[3] = { { 255, 120, 50, 255 }, { 255, 176, 70, 255 }, { 255, 226, 130, 255 } };
    for ( int i = 0; i < 6; ++i )
    {
        TerraceMoverS f;
        const float   a = i * 1.047f, r = i == 5 ? 0.0f : 0.085f, h = i == 5 ? 0.3f : 0.17f + 0.06f * hash( i );
        f.m_look = 2;
        const Color c = flame[i % 3];
        blob( f.m_mesh, { 0, h * 0.28f, 0 }, { 0.055f, h * 0.3f, 0.055f }, c, scaleColor( c, 0.9f ), 9, 6 );
        f.m_mesh.frustum( { 0, h * 0.36f, 0 }, h * 0.64f, 0.05f, 0.0f, 9, c, flame[2] );
        f.m_pivot = { std::cos( a ) * r, 0.33f, std::sin( a ) * r };
        f.m_mode = TerraceMoveE::FLAME, f.m_amount = 0.22f, f.m_speed = 7.0f + 1.7f * i, f.m_phase = i * 1.9f;
        o.m_movers.push_back( std::move( f ) );
    }
    o.m_glow.push_back( { { 0, 0.5f, 0 }, 0.75f, { 255, 156, 70, 120 }, false, true } );
}

void moonLamp( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    mb.frustum( {}, 0.05f, 0.17f, 0.15f, 18, WoodDark, WoodMid, true );
    mb.tube( { 0, 0.05f, 0 }, { 0, 0.66f, 0 }, 0.018f, 8, WoodMid );
    // a plump crescent, open to the right, with a sleepy smile
    const Vector3 c = { 0, 0.9f, 0 };
    Sculpt        s;
    const Color   moon = { 255, 224, 150, 255 };
    s.ellipsoid( c, { 0.25f, 0.25f, 0.085f }, moon, 0.0f );
    s.carve( c + Vector3{ 0.13f, 0.055f, 0 }, { 0.2f, 0.2f, 0.3f }, 0.02f );
    s.paint( c + Vector3{ -0.13f, 0.02f, 0.08f }, { 0.035f, 0.01f, 0.05f }, { 150, 96, 60, 255 }, 0.2f,
             { 0, 0, 0.25f } );
    s.paint( c + Vector3{ -0.1f, -0.07f, 0.08f }, { 0.04f, 0.009f, 0.05f }, { 190, 100, 80, 255 }, 0.2f,
             { 0, 0, -0.5f } );
    s.paint( c + Vector3{ -0.165f, -0.045f, 0.07f }, { 0.024f, 0.02f, 0.05f }, { 255, 170, 130, 255 }, 0.6f );
    s.build( o.m_lamp, 40 );
    // a star hangs from its upper tip
    TerraceMoverS st;
    st.m_look = 2;
    const Vector3 hook = c + Vector3{ 0.055f, 0.235f, 0 };
    for ( int i = 0; i < 5; ++i )
    {
        const float   a0 = i * 1.2566f, a1 = a0 + 0.6283f, a2 = a0 - 0.6283f;
        const Vector3 q = { 0, -0.2f, 0 };
        const Vector3 tip = q + Vector3{ std::sin( a0 ) * 0.06f, std::cos( a0 ) * 0.06f, 0 },
                      l = q + Vector3{ std::sin( a1 ) * 0.026f, std::cos( a1 ) * 0.026f, 0 },
                      r = q + Vector3{ std::sin( a2 ) * 0.026f, std::cos( a2 ) * 0.026f, 0 };
        for ( float z : { 0.02f, -0.02f } )
        {
            tri2( st.m_mesh, q + Vector3{ 0, 0, z }, tip, l, { 255, 236, 170, 255 } );
            tri2( st.m_mesh, q + Vector3{ 0, 0, z }, r, tip, { 255, 226, 150, 255 } );
        }
    }
    st.m_mesh.tube( {}, { 0, -0.145f, 0 }, 0.003f, 4, WoodDark );
    st.m_pivot = hook, st.m_mode = TerraceMoveE::SWING_Z, st.m_amount = 0.12f, st.m_speed = 1.7f;
    o.m_movers.push_back( std::move( st ) );
    o.m_glow.push_back( { c + Vector3{ -0.08f, 0, 0 }, 0.52f, { 255, 206, 116, 64 } } );
    if ( season == WINTER ) snowOn( o.m_soft, c + Vector3{ -0.04f, 0.245f, 0 }, 0.07f, 0.06f, 0.026f );
}

// ---- Beds ----

/** @brief A mattress to lie on. */
void mattress( MeshBuilder &soft, Vector3 c, Vector3 r, Color a, Color b, bool chequered )
{
    Sculpt s;
    s.ellipsoid( c, r, a, 0.0f );
    s.carve( c + Vector3{ 0, r.y * 1.55f, 0 }, { r.x * 0.86f, r.y * 0.95f, r.z * 0.86f }, 0.03f );
    if ( chequered )
        for ( int i = -3; i <= 3; ++i )
        {
            s.paint( c + Vector3{ i * r.x * 0.28f, 0, 0 }, { r.x * 0.055f, r.y * 2.0f, r.z * 1.5f }, b, 0.1f );
            s.paint( c + Vector3{ 0, 0, i * r.z * 0.28f }, { r.x * 1.5f, r.y * 2.0f, r.z * 0.055f }, b, 0.1f );
        }
    s.build( soft, 44 );
}

void bedDachshund( TerraceShapeS &o )
{
    basketWall( o.m_soft, 0.35f, 0.29f, 0.0f, 0.24f, 0.09f, 5, 0.62f );
    o.m_plain.frustum( { 0, 0, 0 }, 0.03f, 0.29f, 0.29f, 20, WickerDark, WickerDark, true );
    mattress( o.m_soft, { 0, 0.08f, 0 }, { 0.32f, 0.075f, 0.26f }, { 250, 244, 232, 255 }, { 214, 72, 72, 255 }, true );
    // a bone as a name plate
    const Vector3 p = { 0, 0.085f, 0.325f };
    for ( float x : { -0.05f, 0.05f } )
        for ( float y : { -0.014f, 0.014f } )
            blob( o.m_soft, p + Vector3{ x, y, 0 }, { 0.02f, 0.02f, 0.014f }, White, 8, 5 );
    o.m_soft.tube( p - Vector3{ 0.05f, 0, 0 }, p + Vector3{ 0.05f, 0, 0 }, 0.014f, 8, White );
    o.m_bed = { 0, 0.095f, 0.0f };
}

void bedBadger( TerraceShapeS &o, int season )
{
    // a mound of earth with a round doorway and grass on top; the bed of moss before the door
    Sculpt      s;
    const Color earth = { 150, 108, 76, 255 }, turf = season == WINTER   ? Snow
                                                      : season == AUTUMN ? Color{ 158, 150, 80, 255 }
                                                                         : Color{ 112, 164, 78, 255 };
    s.ellipsoid( { 0, 0.08f, -0.17f }, { 0.4f, 0.5f, 0.25f }, earth, 0.0f );
    s.ellipsoid( { -0.22f, 0.05f, -0.1f }, { 0.18f, 0.22f, 0.2f }, earth, 0.08f );
    s.ellipsoid( { 0.24f, 0.04f, -0.12f }, { 0.17f, 0.18f, 0.19f }, earth, 0.08f );
    s.paint( { 0, 0.6f, -0.2f }, { 0.6f, 0.3f, 0.5f }, turf, 0.2f );
    s.carve( { 0, 0.2f, 0.12f }, { 0.17f, 0.2f, 0.24f }, 0.02f );
    s.paint( { 0, 0.2f, 0.0f }, { 0.165f, 0.195f, 0.19f }, { 78, 54, 42, 255 }, 0.15f );
    s.carveBox( { 0, -0.5f, 0 }, { 1.0f, 0.5f, 1.0f } );
    s.build( o.m_soft, 54 );
    MeshBuilder full;
    ring( full, {}, 0.18f, 0.205f, 0.021f, WoodLight, WoodMid, 22, 6 );
    o.m_soft.append( full, MatrixMultiply( MatrixRotateX( Pi * 0.5f - 0.16f ), MatrixTranslate( 0, 0.2f, 0.055f ) ) );
    const Color moss = season == AUTUMN ? Color{ 150, 160, 84, 255 } : Color{ 126, 170, 92, 255 };
    mattress( o.m_soft, { 0, 0.05f, 0.16f }, { 0.31f, 0.06f, 0.25f }, moss, moss, false );
    for ( int i = 0; i < 12; ++i )
    {
        const float a = i * 0.524f;
        blob( o.m_soft, { std::sin( a ) * 0.3f, 0.035f, 0.16f + std::cos( a ) * 0.24f }, { 0.06f, 0.045f, 0.05f },
              scaleColor( moss, 0.95f + 0.15f * hash( i ) ), scaleColor( moss, 0.75f ), 8, 5 );
    }
    if ( season != WINTER )
        for ( int i = 0; i < 3; ++i )   // toadstools
        {
            const Vector3 p = { i == 0 ? -0.31f : i == 1 ? -0.24f : 0.32f, 0.02f, i == 2 ? 0.1f : 0.13f - 0.06f * i };
            o.m_soft.tube( p, p + Vector3{ 0, 0.08f + 0.02f * i, 0 }, 0.016f, 7, Cream );
            blob( o.m_soft, p + Vector3{ 0, 0.09f + 0.02f * i, 0 }, { 0.045f, 0.03f, 0.045f }, Red,
                  scaleColor( Red, 0.8f ), 10, 6 );
            blob( o.m_soft, p + Vector3{ 0.01f, 0.115f + 0.02f * i, 0.015f }, { 0.01f, 0.007f, 0.01f }, White, 6, 4 );
        }
    o.m_bed = { 0, 0.07f, 0.16f };
}

void bedFox( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    // a little tent: four poles crossing at the top, canvas on three sides, the front open with the flaps tied back
    const Color   canvas = Cream, band = season == WINTER ? Color{ 196, 66, 66, 255 } : Color{ 232, 128, 66, 255 };
    const Vector3 top = { 0, 0.92f, -0.02f };
    const Vector3 f[6] = { { 0.33f, 0, 0.22f },   { 0.41f, 0, -0.06f },  { 0.22f, 0, -0.36f },
                           { -0.22f, 0, -0.36f }, { -0.41f, 0, -0.06f }, { -0.33f, 0, 0.22f } };
    auto          up = [&]( Vector3 a, float t ) { return Vector3Lerp( a, top, t ); };
    for ( int i = 0; i < 5; ++i )
        for ( int k = 0; k < 6; ++k )
        {
            const float t0 = k * 0.155f, t1 = std::min( 0.93f, t0 + 0.155f );
            const Color c = k == 1 || k == 4 ? band : canvas;
            mb.quad( up( f[i], t0 ), up( f[i], t1 ), up( f[i + 1], t1 ), up( f[i + 1], t0 ),
                     scaleColor( c, i % 2 ? 1.0f : 0.95f ) );
            mb.quad( up( f[i], t0 ), up( f[i + 1], t0 ), up( f[i + 1], t1 ), up( f[i], t1 ), scaleColor( c, 0.78f ) );
        }
    for ( const Vector3 &a : { f[0], f[2], f[3], f[5] } ) mb.tube( a, a + ( top - a ) * 1.12f, 0.013f, 6, WoodMid );
    // the front closes above; the flaps
    quad2( mb, up( f[5], 0.55f ), up( f[0], 0.55f ), up( f[0], 0.93f ), up( f[5], 0.93f ), canvas );
    for ( float s : { -1.0f, 1.0f } )
    {
        const Vector3 a = s > 0 ? f[0] : f[5];
        tri2( mb, up( a, 0.55f ), Vector3{ a.x * 0.35f, 0.56f, 0.17f },
              up( a, 0.16f ) + Vector3{ -s * 0.02f, 0, 0.03f }, scaleColor( canvas, 0.97f ) );
        blob( o.m_soft, up( a, 0.2f ) + Vector3{ 0, 0, 0.02f }, { 0.022f, 0.03f, 0.022f }, band, 8, 5 );
    }
    // a flag, a string of felt triangles over the way in
    tri2( mb, top + Vector3{ 0, 0.1f, 0 }, top + Vector3{ 0, 0.03f, 0 }, top + Vector3{ 0.11f, 0.065f, 0.01f }, band );
    mattress( o.m_soft, { 0, 0.06f, 0.0f }, { 0.31f, 0.065f, 0.27f }, { 252, 226, 190, 255 }, band, false );
    for ( int i = 0; i < 5; ++i )
        blob( o.m_soft, { -0.2f + 0.1f * i, 0.045f, 0.262f - 0.02f * std::fabs( i - 2.0f ) },
              { 0.018f, 0.018f, 0.012f }, i % 2 ? band : White, 7, 4 );
    if ( season == WINTER ) snowOn( o.m_soft, top - Vector3{ 0, 0.05f, 0 }, 0.075f, 0.075f, 0.05f );
    o.m_bed = { 0, 0.085f, 0.0f };
}

void bedHedgehog( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  wall = { 206, 156, 104, 255 }, roof = { 160, 72, 58, 255 };
    // the house behind: boards, a round door, a steep roof with moss on it
    const float w = 0.27f, h = 0.32f, zb = -0.33f, zf = -0.06f;
    for ( int i = 0; i < 4; ++i )
    {
        const Color c = i % 2 ? wall : scaleColor( wall, 0.92f );
        mb.cube( { 0, h * ( i + 0.5f ) / 4.0f, zb + 0.01f }, { 2 * w, h / 4.0f - 0.004f, 0.02f }, c );
        for ( float s : { -1.0f, 1.0f } )
        {
            mb.cube( { s * w, h * ( i + 0.5f ) / 4.0f, ( zb + zf ) * 0.5f }, { 0.02f, h / 4.0f - 0.004f, zf - zb }, c );
            mb.cube( { s * ( w - 0.05f ), h * ( i + 0.5f ) / 4.0f, zf }, { 0.12f, h / 4.0f - 0.004f, 0.02f }, c );
        }
    }
    const float ridge = 0.58f;
    for ( float z : { zb + 0.01f, zf } ) tri2( mb, { -w, h, z }, { w, h, z }, { 0, ridge - 0.02f, z }, wall );
    for ( float s : { -1.0f, 1.0f } )
        for ( int i = 0; i < 4; ++i )
        {
            const float   t0 = i / 4.0f, t1 = ( i + 1.15f ) / 4.0f;
            const Vector3 a = { s * ( w + 0.08f ), h - 0.07f, 0 }, b = { 0, ridge, 0 };
            const Vector3 p = Vector3Lerp( a, b, t0 ), q = Vector3Lerp( a, b, std::min( 1.0f, t1 ) );
            bar( mb, { p.x, p.y + 0.014f * ( 1 - t0 ), ( zb + zf ) * 0.5f + 0.02f },
                 { q.x, q.y, ( zb + zf ) * 0.5f + 0.02f }, { 0, 0, 1 }, ( zf - zb ) * 0.5f + 0.05f, 0.012f,
                 i % 2 ? roof : scaleColor( roof, 1.14f ) );
        }
    for ( int i = 0; i < 9; ++i )   // the doorway's arch
    {
        const float a = Pi * i / 9.0f, b = Pi * ( i + 1 ) / 9.0f;
        mb.tube( { -std::cos( a ) * 0.165f, 0.12f + std::sin( a ) * 0.165f, zf + 0.012f },
                 { -std::cos( b ) * 0.165f, 0.12f + std::sin( b ) * 0.165f, zf + 0.012f }, 0.016f, 6, White );
    }
    for ( float s : { -1.0f, 1.0f } )
        mb.tube( { s * 0.165f, 0.0f, zf + 0.012f }, { s * 0.165f, 0.12f, zf + 0.012f }, 0.016f, 6, White );
    // the gable's heart
    for ( float s : { -1.0f, 1.0f } )
        blob( o.m_soft, { s * 0.014f, 0.415f, zf + 0.015f }, { 0.019f, 0.019f, 0.008f }, Red, 8, 5 );
    blob( o.m_soft, { 0, 0.398f, zf + 0.015f }, { 0.014f, 0.022f, 0.008f }, Red, 8, 5 );
    // leaves: a soft heap to lie on, single ones round it
    const Color leaf[4] = { { 226, 142, 60, 255 }, { 206, 96, 54, 255 }, { 240, 188, 84, 255 }, { 176, 116, 66, 255 } };
    mattress( o.m_soft, { 0, 0.045f, 0.12f }, { 0.3f, 0.055f, 0.25f }, { 214, 134, 66, 255 }, leaf[1], false );
    for ( int i = 0; i < 74; ++i )
    {
        const float   a = 2.4f * i, r = 0.62f + 0.42f * hash( i + 11 );
        const Vector3 p = { std::cos( a ) * r * 0.3f, 0.075f * ( 1.25f - r ) + 0.03f + 0.02f * hash( i + 3 ),
                            0.12f + std::sin( a ) * r * 0.25f };
        const float   t = hash( i + 31 ) * 6.0f;
        const Vector3 u = { std::cos( t ) * 0.042f, 0.012f * ( hash( i + 7 ) - 0.3f ), std::sin( t ) * 0.042f },
                      v = { -std::sin( t ) * 0.024f, 0.012f * hash( i + 2 ), std::cos( t ) * 0.024f };
        quad2( mb, p - u, p + v, p + u, p - v, leaf[i % 4] );
    }
    if ( season == WINTER )
        for ( float s : { -1.0f, 1.0f } )
            blob( o.m_soft, { s * 0.15f, 0.49f, -0.18f }, { 0.17f, 0.05f, 0.18f }, Snow, { 222, 232, 246, 255 }, 12,
                  6 );
    else
        blob( o.m_soft, { 0.17f, 0.46f, -0.2f }, { 0.1f, 0.04f, 0.1f }, { 126, 170, 92, 255 }, 9, 5 );
    o.m_bed = { 0, 0.065f, 0.12f };
}

void bedDuck( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  straw = { 226, 196, 122, 255 }, straw2 = { 196, 160, 92, 255 };
    basketWall( o.m_soft, 0.3f, 0.27f, 0.0f, 0.17f, 0.13f, 4, 0.0f, straw, straw2 );
    for ( int i = 0; i < 46; ++i )   // loose stalks stick out
    {
        const float   a = 2.4f * i, r = 0.3f + 0.03f * hash( i );
        const Vector3 p = { std::cos( a ) * r, 0.05f + 0.11f * hash( i + 6 ), std::sin( a ) * r * 0.92f };
        const Vector3 d = Vector3Normalize( { -std::sin( a ) + 0.35f * std::cos( a ), 0.25f * ( hash( i + 9 ) - 0.3f ),
                                              std::cos( a ) + 0.35f * std::sin( a ) } );
        mb.tube( p - d * 0.07f, p + d * 0.07f, 0.005f, 4, i % 2 ? straw : straw2 );
    }
    mattress( o.m_soft, { 0, 0.065f, 0 }, { 0.29f, 0.06f, 0.26f }, { 250, 240, 214, 255 }, straw, false );
    // bulrushes and reeds behind
    for ( int i = 0; i < 7; ++i )
    {
        const float a = -0.75f + 0.25f * i, x = std::sin( a ) * 0.35f, z = -std::cos( a ) * 0.32f;
        const float h = 0.62f + 0.3f * hash( i + 4 );
        const Color reed =
            season == AUTUMN || season == WINTER ? Color{ 186, 166, 96, 255 } : Color{ 116, 164, 86, 255 };
        const Vector3 t = { x * 1.12f, h, z * 1.06f };
        mb.tube( { x, 0, z }, t, 0.007f, 5, reed );
        if ( i % 2 == 0 )
        {
            blob( o.m_soft, t - Vector3{ 0, 0.05f, 0 }, { 0.022f, 0.065f, 0.022f }, { 134, 86, 54, 255 },
                  { 106, 66, 44, 255 }, 9, 7 );
            mb.tube( t, t + Vector3{ 0, 0.05f, 0 }, 0.004f, 4, reed );
            if ( season == WINTER ) snowOn( o.m_soft, t + Vector3{ 0, 0.015f, 0 }, 0.022f, 0.022f, 0.016f );
        }
        blade( mb, { x, 0, z }, { x * 1.25f, h * 0.8f, z * 1.1f }, 0.014f, scaleColor( reed, 1.08f ) );
    }
    // a water lily on a leaf beside it
    const Vector3 l = { 0.3f, 0.012f, 0.28f };
    if ( season != WINTER )
    {
        mb.frustum( l - Vector3{ 0, 0.01f, 0 }, 0.012f, 0.085f, 0.09f, 14, LeafDark, Leaf, true );
        blossom( mb, l + Vector3{ 0, 0.012f, 0 }, { 0, 1, 0 }, 0.055f, 8, { 252, 190, 214, 255 },
                 { 255, 226, 110, 255 }, 0.6f );
    }
    o.m_bed = { 0, 0.08f, 0.0f };
}

void bedLamb( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  white = { 248, 244, 234, 255 }, hay = { 238, 208, 120, 255 };
    // a little picket fence round three sides
    auto picket = [&]( Vector3 p, float yaw, float h )
    {
        obox( mb, p + Vector3{ 0, h * 0.5f, 0 }, yaw, { 0.024f, h * 0.5f, 0.009f }, white );
        const Vector3 u = turnY( { 0.024f, 0, 0 }, yaw ), n = turnY( { 0, 0, 0.009f }, yaw );
        tri2( mb, p + Vector3{ 0, h, 0 } - u + n, p + Vector3{ 0, h, 0 } + u + n, p + Vector3{ 0, h + 0.03f, 0 } + n,
              white );
        tri2( mb, p + Vector3{ 0, h, 0 } - u - n, p + Vector3{ 0, h, 0 } + u - n, p + Vector3{ 0, h + 0.03f, 0 } - n,
              white );
    };
    for ( int i = 0; i < 8; ++i )
        picket( { -0.315f + 0.09f * i, 0, -0.29f }, 0.0f, 0.36f + 0.03f * std::sin( Pi * i / 7.0f ) );
    for ( float s : { -1.0f, 1.0f } )
        for ( int i = 0; i < 5; ++i ) picket( { s * 0.345f, 0, -0.25f + 0.1f * i }, Pi * 0.5f, 0.34f - 0.03f * i );
    for ( float y : { 0.1f, 0.25f } )
    {
        mb.cube( { 0, y, -0.278f }, { 0.7f, 0.03f, 0.014f }, scaleColor( white, 0.94f ) );
        for ( float s : { -1.0f, 1.0f } )
            mb.cube( { s * 0.332f, y, -0.06f }, { 0.014f, 0.03f, 0.44f }, scaleColor( white, 0.94f ) );
    }
    mattress( o.m_soft, { 0, 0.07f, 0.02f }, { 0.31f, 0.085f, 0.27f }, hay, hay, false );
    for ( int i = 0; i < 90; ++i )
    {
        const float   a = 2.4f * i, r = 0.5f + 0.5f * hash( i + 17 ), t = hash( i + 5 ) * 6.283f;
        const Vector3 p = { std::cos( a ) * r * 0.29f, 0.05f + 0.07f * hash( i + 2 ),
                            0.02f + std::sin( a ) * r * 0.27f };
        const Vector3 d = { std::cos( t ) * 0.055f, 0.03f * ( hash( i + 8 ) - 0.35f ), std::sin( t ) * 0.055f };
        mb.tube( p - d, p + d, 0.0042f, 3, i % 3 ? hay : Color{ 214, 176, 88, 255 } );
    }
    // a bottle of milk; clover (winter: a red bow at the fence)
    const Vector3 b = { -0.29f, 0, 0.27f };
    mb.frustum( b, 0.1f, 0.034f, 0.034f, 12, White, White, false );
    mb.frustum( b + Vector3{ 0, 0.1f, 0 }, 0.04f, 0.034f, 0.016f, 12, White, White, true );
    blob( o.m_soft, b + Vector3{ 0, 0.155f, 0 }, { 0.014f, 0.022f, 0.014f }, { 240, 160, 130, 255 }, 8, 5 );
    if ( season == WINTER )
    {
        for ( float s : { -1.0f, 1.0f } )
            blob( o.m_soft, { s * 0.045f, 0.34f, -0.265f }, { 0.045f, 0.03f, 0.018f }, Red, 8, 5 );
        for ( int i = 0; i < 4; ++i )
            blob( o.m_soft, { -0.27f + 0.18f * i, 0.41f, -0.29f }, { 0.07f, 0.018f, 0.024f }, Snow, 8, 4 );
    }
    else
        for ( int i = 0; i < 3; ++i )
            blossom( mb, { 0.27f + 0.03f * i, 0.05f + 0.02f * i, 0.29f - 0.02f * i }, { 0, 1, 0.4f }, 0.024f, 6,
                     { 246, 220, 232, 255 }, { 240, 150, 180, 255 } );
    o.m_bed = { 0, 0.105f, 0.02f };
}

// ---- Fun ----

void golfBag( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  hide = { 150, 96, 62, 255 }, cream = { 240, 224, 192, 255 };
    // the bag leans on its two thin legs
    MeshBuilder b;
    b.frustum( {}, 0.05f, 0.115f, 0.12f, 16, { 80, 54, 40, 255 }, { 80, 54, 40, 255 }, true );
    b.frustum( { 0, 0.05f, 0 }, 0.5f, 0.11f, 0.118f, 16, hide, scaleColor( hide, 1.1f ), false );
    b.frustum( { 0, 0.55f, 0 }, 0.06f, 0.126f, 0.13f, 16, cream, cream, false );
    b.frustum( { 0, 0.585f, 0 }, 0.004f, 0.118f, 0.118f, 14, { 58, 44, 40, 255 }, { 58, 44, 40, 255 }, true );
    b.frustum( { 0, 0.3f, 0 }, 0.035f, 0.121f, 0.122f, 16, cream, cream, false );
    b.cube( { 0, 0.17f, 0.115f }, { 0.13f, 0.17f, 0.06f }, scaleColor( hide, 1.18f ) );
    b.cube( { 0, 0.245f, 0.12f }, { 0.14f, 0.035f, 0.065f }, cream );
    b.cube( { 0, 0.43f, 0.115f }, { 0.11f, 0.1f, 0.035f }, scaleColor( hide, 1.18f ) );
    const struct
    {
        float m_x, m_z, m_h;
        int   m_kind;
    } clubs[5] = { { -0.05f, 0.03f, 0.27f, 0 },
                   { 0.045f, 0.04f, 0.23f, 1 },
                   { 0.0f, -0.05f, 0.31f, 0 },
                   { -0.045f, -0.04f, 0.21f, 1 },
                   { 0.055f, -0.035f, 0.26f, 1 } };
    for ( const auto &c : clubs )
    {
        const Vector3 p = { c.m_x, 0.56f, c.m_z }, q = { c.m_x * 1.4f, 0.56f + c.m_h, c.m_z * 1.4f };
        b.tube( p, q, 0.006f, 5, Zinc );
        if ( c.m_kind == 0 )
        {
            blob( b, q + Vector3{ 0.0f, 0.02f, 0.0f }, { 0.036f, 0.045f, 0.036f },
                  c.m_x < 0 ? Red : Color{ 70, 120, 90, 255 }, 10, 6 );   // a knitted cover
            blob( b, q + Vector3{ 0.0f, 0.066f, 0.0f }, { 0.016f, 0.016f, 0.016f }, White, 7, 4 );
        }
        else
            obox( b, q + Vector3{ 0.018f, 0.012f, 0 }, c.m_z * 9.0f, { 0.028f, 0.018f, 0.007f },
                  { 206, 214, 220, 255 } );
    }
    const float lean = -0.2f;   // leaning back
    mb.append( b, MatrixMultiply( MatrixRotateX( lean ), MatrixTranslate( 0, 0.024f, 0.07f ) ) );
    for ( float s : { -1.0f, 1.0f } )
        mb.tube( { s * 0.17f, 0.0f, -0.26f }, { s * 0.07f, 0.5f, -0.12f }, 0.009f, 5, Iron );
    for ( int i = 0; i < 3; ++i )
        blob( o.m_soft, { 0.16f + 0.05f * ( i % 2 ), 0.025f, 0.12f + 0.055f * i }, { 0.025f, 0.025f, 0.025f },
              i == 1 ? Color{ 250, 226, 110, 255 } : White, 9, 6 );
    if ( season == WINTER ) snowOn( o.m_soft, { 0, 0.03f, 0.21f }, 0.08f, 0.05f, 0.03f );
}

void birdBath( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  stone = { 190, 184, 172, 255 };
    mb.frustum( {}, 0.05f, 0.18f, 0.17f, 16, scaleColor( stone, 0.85f ), stone, true );
    mb.frustum( { 0, 0.05f, 0 }, 0.05f, 0.13f, 0.085f, 14, stone, stone, false );
    mb.frustum( { 0, 0.1f, 0 }, 0.4f, 0.07f, 0.06f, 14, scaleColor( stone, 0.92f ), stone, false );
    mb.frustum( { 0, 0.5f, 0 }, 0.05f, 0.06f, 0.13f, 14, stone, stone, false );
    mb.frustum( { 0, 0.55f, 0 }, 0.09f, 0.13f, 0.27f, 20, scaleColor( stone, 0.92f ), stone, false );
    ring( mb, { 0, 0.64f, 0 }, 0.27f, 0.27f, 0.022f, stone, scaleColor( stone, 1.05f ), 26, 7 );
    const bool ice = season == WINTER;
    mb.frustum( { 0, 0.612f, 0 }, 0.012f, 0.24f, 0.25f, 20,
                ice ? Color{ 214, 236, 248, 255 } : Color{ 104, 176, 212, 255 },
                ice ? Color{ 226, 242, 250, 255 } : Color{ 126, 196, 226, 255 }, true );
    if ( ice )
    {
        for ( int i = 0; i < 7; ++i )
            blob( o.m_soft, { std::cos( i * 0.9f ) * 0.265f, 0.665f, std::sin( i * 0.9f ) * 0.265f },
                  { 0.11f, 0.022f, 0.045f }, Snow, 9, 5 );
        snowOn( o.m_soft, { 0, 0.055f, 0.02f }, 0.17f, 0.16f, 0.045f );
    }
    else
        for ( int i = 0; i < 2; ++i )
            ring( mb, { -0.05f, 0.626f, 0.03f }, 0.05f + 0.05f * i, 0.05f + 0.05f * i, 0.0035f, { 220, 242, 250, 255 },
                  { 200, 232, 246, 255 }, 20, 4 );
    // a robin on the rim, looking in
    const Vector3 p = { -0.2f, 0.66f, 0.17f };
    Sculpt        s;
    const Color   brown = { 150, 118, 86, 255 };
    s.ellipsoid( p + Vector3{ 0, 0.045f, 0 }, { 0.036f, 0.04f, 0.046f }, brown, 0.0f );
    s.ellipsoid( p + Vector3{ 0.012f, 0.092f, 0.012f }, { 0.03f, 0.029f, 0.03f }, brown, 0.012f );
    s.ellipsoid( p + Vector3{ -0.03f, 0.05f, -0.06f }, { 0.012f, 0.007f, 0.035f }, scaleColor( brown, 0.85f ), 0.01f,
                 { 0, 0.5f, 0 } );
    s.paint( p + Vector3{ 0.02f, 0.06f, 0.04f }, { 0.035f, 0.05f, 0.035f }, { 240, 126, 64, 255 }, 0.25f );
    s.paint( p + Vector3{ 0.01f, 0.018f, 0.02f }, { 0.04f, 0.02f, 0.04f }, White, 0.4f );
    s.build( o.m_soft, 30 );
    o.m_soft.tube( p + Vector3{ 0.02f, 0.09f, 0.038f }, p + Vector3{ 0.03f, 0.087f, 0.056f }, 0.005f, 5,
                   { 90, 80, 70, 255 } );
    for ( float sd : { -1.0f, 1.0f } )
        blob( o.m_soft, p + Vector3{ 0.018f + sd * 0.02f, 0.099f, 0.032f - sd * 0.01f }, { 0.0055f, 0.0065f, 0.005f },
              { 24, 20, 18, 255 }, 6, 4 );
    for ( float sd : { -1.0f, 1.0f } )
        mb.tube( p + Vector3{ sd * 0.012f, 0.0f, 0 }, p + Vector3{ sd * 0.012f, 0.012f, 0 }, 0.003f, 4, Iron );
}

void gnome( TerraceShapeS &o, int season )
{
    const Color blue = { 78, 124, 190, 255 }, green = { 92, 120, 70, 255 }, skin = { 250, 206, 170, 255 },
                beard = { 250, 248, 242, 255 }, boot = { 104, 70, 50, 255 };
    Sculpt      s;
    for ( float sd : { -1.0f, 1.0f } )
    {
        s.ellipsoid( { sd * 0.065f, 0.035f, 0.035f }, { 0.05f, 0.036f, 0.075f }, boot, 0.0f );
        s.cone( { sd * 0.055f, 0.06f, 0.0f }, { sd * 0.05f, 0.16f, 0.0f }, 0.05f, 0.056f, green, 0.012f );
    }
    s.ellipsoid( { 0, 0.235f, 0 }, { 0.115f, 0.125f, 0.1f }, blue, 0.03f );
    s.paint( { 0, 0.165f, 0 }, { 0.2f, 0.018f, 0.2f }, { 70, 50, 40, 255 }, 0.15f );
    s.paint( { 0, 0.165f, 0.1f }, { 0.022f, 0.022f, 0.04f }, Brass, 0.15f );
    s.ellipsoid( { 0, 0.385f, 0.005f }, { 0.083f, 0.078f, 0.078f }, skin, 0.015f );
    s.ellipsoid( { 0, 0.385f, 0.088f }, { 0.024f, 0.022f, 0.022f }, { 246, 176, 146, 255 }, 0.008f );   // the nose
    s.ellipsoid( { 0, 0.31f, 0.055f }, { 0.078f, 0.085f, 0.052f }, beard, 0.012f );
    s.ellipsoid( { 0, 0.235f, 0.078f }, { 0.045f, 0.06f, 0.034f }, beard, 0.03f );
    for ( float sd : { -1.0f, 1.0f } )
    {
        s.ellipsoid( { sd * 0.036f, 0.358f, 0.086f }, { 0.036f, 0.015f, 0.016f }, beard, 0.006f,
                     { 0, 0, sd * -0.35f } );   // the moustache
        s.paint( { sd * 0.05f, 0.38f, 0.07f }, { 0.02f, 0.016f, 0.03f }, { 250, 160, 140, 255 }, 0.6f );
        s.ellipsoid( { sd * 0.034f, 0.425f, 0.074f }, { 0.018f, 0.007f, 0.01f }, beard, 0.004f,
                     { 0, 0, sd * 0.2f } );   // the brows
        // the arms go to the grip in front of the belly
        s.cone( { sd * 0.105f, 0.29f, 0.0f }, { sd * 0.12f, 0.215f, 0.065f }, 0.038f, 0.032f, blue, 0.012f );
        s.cone( { sd * 0.12f, 0.215f, 0.065f }, { sd * 0.03f, 0.19f, 0.128f }, 0.031f, 0.028f, blue, 0.01f );
        s.ellipsoid( { sd * 0.012f, 0.188f + sd * 0.014f, 0.138f }, { 0.026f, 0.024f, 0.024f }, skin, 0.006f );
    }
    s.cone( { 0, 0.45f, -0.01f }, { 0.0f, 0.56f, -0.03f }, 0.088f, 0.05f, Red, 0.01f );
    s.cone( { 0.0f, 0.56f, -0.03f }, { 0.02f, 0.68f, -0.055f }, 0.05f, 0.014f, Red, 0.03f );
    for ( int i = 0; i < 14; ++i )
        s.ellipsoid( { std::cos( i * 0.449f ) * 0.082f, 0.432f + 0.006f * std::sin( i * 0.449f ),
                       -0.004f + std::sin( i * 0.449f ) * 0.078f },
                     { 0.018f, 0.014f, 0.018f }, scaleColor( Red, 0.9f ), 0.012f );
    s.build( o.m_soft, 62 );
    for ( float sd : { -1.0f, 1.0f } )
        blob( o.m_soft, { sd * 0.032f, 0.401f, 0.0795f }, { 0.009f, 0.012f, 0.006f }, { 34, 26, 24, 255 }, 8, 5 );
    // the club, its head on the ground before him, a ball waiting
    o.m_plain.tube( { 0.0f, 0.22f, 0.135f }, { 0.0f, 0.02f, 0.215f }, 0.0065f, 6, Zinc );
    o.m_plain.tube( { 0.0f, 0.235f, 0.128f }, { 0.0f, 0.15f, 0.163f }, 0.01f, 6, { 60, 56, 60, 255 } );
    blob( o.m_soft, { 0.022f, 0.022f, 0.222f }, { 0.036f, 0.021f, 0.024f }, { 120, 60, 44, 255 }, 9, 6 );
    blob( o.m_soft, { -0.05f, 0.02f, 0.225f }, { 0.02f, 0.02f, 0.02f }, White, 9, 6 );
    if ( season == WINTER ) snowOn( o.m_soft, { 0.02f, 0.655f, -0.052f }, 0.03f, 0.03f, 0.03f );
}

void windChime( TerraceShapeS &o )
{
    TerraceMoverS top;
    top.m_mesh.tube( {}, { 0, -0.24f, 0 }, 0.004f, 4, WoodDark );
    top.m_mesh.frustum( { 0, -0.26f, 0 }, 0.022f, 0.1f, 0.095f, 16, WoodMid, WoodLight, true );
    top.m_mode = TerraceMoveE::SWING_Z, top.m_amount = 0.03f, top.m_speed = 1.1f;
    const Color metal[2] = { { 214, 222, 228, 255 }, { 236, 200, 110, 255 } };
    for ( int i = 0; i < 6; ++i )
    {
        TerraceMoverS t;
        const float   a = i * 1.047f, len = 0.2f + 0.034f * i;
        t.m_mesh.tube( {}, { 0, -0.05f, 0 }, 0.0025f, 3, WoodDark );
        t.m_mesh.tube( { 0, -0.05f, 0 }, { 0, -0.05f - len, 0 }, 0.0125f, 8, metal[i % 2] );
        t.m_mesh.frustum( { 0, -0.05f, 0 }, 0.0f, 0.0125f, 0.0125f, 8, metal[i % 2], metal[i % 2], true );
        t.m_pivot = { std::cos( a ) * 0.075f, -0.255f, std::sin( a ) * 0.075f };
        t.m_mode = i % 2 ? TerraceMoveE::SWING_X : TerraceMoveE::SWING_Z, t.m_amount = 0.075f,
        t.m_speed = 1.9f + 0.23f * i, t.m_phase = i * 1.3f;
        o.m_movers.push_back( std::move( t ) );
    }
    TerraceMoverS c;   // the clapper and its sail, a little fish
    c.m_mesh.tube( {}, { 0, -0.36f, 0 }, 0.003f, 4, WoodDark );
    c.m_mesh.frustum( { 0, -0.17f, 0 }, 0.02f, 0.032f, 0.032f, 12, WoodDark, WoodMid, true );
    blob( c.m_mesh, { 0, -0.41f, 0 }, { 0.055f, 0.032f, 0.012f }, { 104, 172, 190, 255 }, 12, 6 );
    tri2( c.m_mesh, { 0.045f, -0.41f, 0 }, { 0.085f, -0.38f, 0 }, { 0.085f, -0.44f, 0 }, { 84, 150, 172, 255 } );
    c.m_pivot = { 0, -0.255f, 0 }, c.m_mode = TerraceMoveE::SWING_Z, c.m_amount = 0.11f, c.m_speed = 1.45f;
    o.m_movers.push_back( std::move( c ) );
    o.m_movers.push_back( std::move( top ) );
}

void radio( TerraceShapeS &o )
{
    MeshBuilder &mb = o.m_plain;
    const Color  wood = { 150, 86, 52, 255 };
    Sculpt       s;
    s.box( { 0, 0.115f, 0 }, { 0.17f, 0.105f, 0.075f }, 0.04f, wood );
    s.box( { 0, 0.115f, 0.03f }, { 0.15f, 0.085f, 0.051f }, 0.02f, { 236, 214, 170, 255 }, 0.003f );
    s.carveBox( { 0, -0.09f, 0 }, { 0.4f, 0.1f, 0.4f } );
    s.build( o.m_soft, 44 );
    for ( int i = 0; i < 7; ++i )
        mb.cube( { -0.062f, 0.05f + 0.02f * i, 0.082f }, { 0.13f, 0.008f, 0.004f }, { 150, 110, 76, 255 } );
    o.m_lamp.cube( { 0.075f, 0.155f, 0.08f }, { 0.1f, 0.05f, 0.008f }, { 255, 214, 130, 255 } );
    mb.cube( { 0.085f, 0.155f, 0.0855f }, { 0.004f, 0.045f, 0.003f }, Red );
    for ( float x : { 0.045f, 0.105f } )
    {
        MeshBuilder k;
        k.frustum( {}, 0.018f, 0.021f, 0.018f, 12, Brass, scaleColor( Brass, 1.1f ), true );
        mb.append( k, MatrixMultiply( MatrixRotateX( Pi * 0.5f ), MatrixTranslate( x, 0.082f, 0.079f ) ) );
    }
    mb.tube( { -0.11f, 0.215f, -0.03f }, { -0.2f, 0.45f, -0.06f }, 0.004f, 5, Zinc );
    blob( mb, { -0.2f, 0.455f, -0.06f }, { 0.009f, 0.009f, 0.009f }, Zinc, 6, 4 );
    for ( float x : { -1.0f, 1.0f } ) mb.cube( { x * 0.12f, 0.006f, 0 }, { 0.04f, 0.012f, 0.1f }, WoodDark );
    o.m_glow.push_back( { { 0.075f, 0.155f, 0.1f }, 0.14f, { 255, 206, 120, 90 } } );
    for ( int i = 0; i < 2; ++i )   // the notes that float out of it
    {
        TerraceMoverS n;
        n.m_look = 1;
        const Color c = i ? Color{ 90, 150, 200, 255 } : Color{ 232, 104, 120, 255 };
        blob( n.m_mesh, { -0.012f, 0, 0 }, { 0.02f, 0.015f, 0.012f }, c, 9, 6 );
        n.m_mesh.tube( { 0.005f, 0.0f, 0 }, { 0.005f, 0.07f, 0 }, 0.004f, 5, c );
        n.m_mesh.tube( { 0.005f, 0.07f, 0 }, { 0.032f, 0.05f, 0 }, 0.006f, 5, c );
        n.m_pivot = { 0.06f - 0.14f * i, 0.25f, 0.03f }, n.m_mode = TerraceMoveE::NOTE, n.m_amount = 0.26f,
        n.m_speed = 0.32f, n.m_phase = i * 0.5f;
        o.m_movers.push_back( std::move( n ) );
    }
}

void windmill( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    const Color  white = { 246, 240, 228, 255 }, brick = { 188, 98, 74, 255 }, cap = { 84, 116, 104, 255 };
    mb.frustum( {}, 0.2f, 0.2f, 0.185f, 8, brick, scaleColor( brick, 1.1f ), false );
    mb.frustum( { 0, 0.2f, 0 }, 0.025f, 0.22f, 0.22f, 8, WoodDark, WoodMid, true );
    mb.frustum( { 0, 0.225f, 0 }, 0.42f, 0.175f, 0.11f, 8, white, white, false );
    mb.frustum( { 0, 0.645f, 0 }, 0.03f, 0.125f, 0.125f, 8, WoodDark, WoodMid, true );
    mb.frustum( { 0, 0.675f, 0 }, 0.13f, 0.12f, 0.03f, 8, cap, scaleColor( cap, 1.15f ), true );
    mb.cube( { 0, 0.08f, 0.185f }, { 0.08f, 0.15f, 0.02f }, WoodDark );
    mb.cube( { 0, 0.165f, 0.185f }, { 0.1f, 0.018f, 0.026f }, White );
    for ( float y : { 0.36f, 0.5f } )
    {
        const float z = 0.175f * 0.924f - ( y - 0.225f ) / 0.42f * 0.065f * 0.924f;
        mb.cube( { 0, y, z + 0.004f }, { 0.06f, 0.07f, 0.014f }, WoodDark );
        o.m_lamp.cube( { 0, y, z + 0.01f }, { 0.044f, 0.054f, 0.012f }, Glow );
    }
    mb.tube( { 0, 0.62f, 0.08f }, { 0, 0.62f, 0.205f }, 0.014f, 7, WoodDark );
    TerraceMoverS sails;
    for ( int i = 0; i < 4; ++i )
    {
        const float   a = i * Pi * 0.5f + 0.3f;
        const Vector3 d = { std::cos( a ), std::sin( a ), 0 }, e = { -std::sin( a ), std::cos( a ), 0 };
        sails.m_mesh.tube( {}, d * 0.4f, 0.009f, 5, WoodDark );
        quad2( sails.m_mesh, d * 0.1f + e * 0.004f, d * 0.39f + e * 0.004f,
               d * 0.39f + e * 0.1f + Vector3{ 0, 0, 0.014f }, d * 0.1f + e * 0.085f + Vector3{ 0, 0, 0.014f },
               season == WINTER ? Snow : White );
        for ( int k = 0; k < 4; ++k )
            sails.m_mesh.tube( d * ( 0.12f + 0.088f * k ),
                               d * ( 0.12f + 0.088f * k ) + e * 0.098f + Vector3{ 0, 0, 0.016f }, 0.004f, 4, Red );
        sails.m_mesh.tube( d * 0.1f + e * 0.09f + Vector3{ 0, 0, 0.015f },
                           d * 0.4f + e * 0.1f + Vector3{ 0, 0, 0.015f }, 0.004f, 4, Red );
    }
    blob( sails.m_mesh, { 0, 0, 0.012f }, { 0.028f, 0.028f, 0.02f }, Red, 9, 6 );
    sails.m_pivot = { 0, 0.62f, 0.215f }, sails.m_mode = TerraceMoveE::SPIN_Z, sails.m_speed = 0.7f;
    o.m_movers.push_back( std::move( sails ) );
    o.m_glow.push_back( { { 0, 0.43f, 0.18f }, 0.2f, { 255, 200, 120, 90 } } );
    if ( season == WINTER )
        snowOn( o.m_soft, { 0, 0.79f, 0 }, 0.07f, 0.07f, 0.035f ),
            snowOn( o.m_soft, { 0, 0.225f, -0.03f }, 0.2f, 0.19f, 0.03f );
}

void telescope( TerraceShapeS &o, int season )
{
    MeshBuilder  &mb = o.m_plain;
    const Vector3 head = { 0, 0.98f, 0 };
    for ( int i = 0; i < 3; ++i )
    {
        const float   a = 0.52f + i * 2.094f;
        const Vector3 f = { std::sin( a ) * 0.34f, 0, std::cos( a ) * 0.34f };
        bar( mb, f, head + Vector3{ std::sin( a ) * 0.03f, -0.03f, std::cos( a ) * 0.03f },
             { std::cos( a ), 0, -std::sin( a ) }, 0.018f, 0.014f, WoodMid );
        const Vector3 m = Vector3Lerp( f, head, 0.42f );
        mb.tube( m, { 0, 0.44f, 0 }, 0.006f, 4, Brass );
    }
    blob( mb, { 0, 0.44f, 0 }, { 0.025f, 0.02f, 0.025f }, Brass, 8, 5 );
    mb.frustum( head - Vector3{ 0, 0.05f, 0 }, 0.09f, 0.045f, 0.03f, 12, Brass, Brass, true );
    // the tube looks out over the course (its own back is the terrace), a little up
    const Vector3 d = Vector3Normalize( { 0, 0.34f, -1.0f } ), c = head + Vector3{ 0, 0.07f, 0 };
    MeshBuilder   t;
    t.frustum( { 0, -0.24f, 0 }, 0.26f, 0.036f, 0.036f, 14, Brass, Brass, true );
    t.frustum( { 0, 0.0f, 0 }, 0.28f, 0.045f, 0.05f, 14, { 120, 66, 50, 255 }, { 136, 76, 58, 255 }, true );
    t.frustum( { 0, 0.26f, 0 }, 0.05f, 0.058f, 0.058f, 14, Brass, Brass, true );
    t.frustum( { 0, 0.309f, 0 }, 0.003f, 0.05f, 0.05f, 14, { 150, 200, 226, 255 }, { 170, 214, 236, 255 }, true );
    t.frustum( { 0, -0.01f, 0 }, 0.03f, 0.052f, 0.052f, 14, Brass, Brass, true );
    t.frustum( { 0, -0.33f, 0 }, 0.1f, 0.026f, 0.026f, 12, { 60, 56, 60, 255 }, { 60, 56, 60, 255 }, true );
    t.frustum( { 0, -0.345f, 0 }, 0.02f, 0.036f, 0.034f, 12, { 50, 46, 50, 255 }, { 50, 46, 50, 255 }, false );
    const float pitch = std::acos( std::clamp( d.y, -1.0f, 1.0f ) );   // +y onto d
    mb.append( t, MatrixMultiply( MatrixRotateX( -pitch ), MatrixTranslate( c.x, c.y, c.z ) ) );
    if ( season == WINTER ) snowOn( o.m_soft, c + Vector3{ 0, 0.075f, -0.12f }, 0.04f, 0.12f, 0.022f );
}

void cuckoo( TerraceShapeS &o )
{
    MeshBuilder &mb = o.m_plain;
    const Color  wood = { 132, 84, 54, 255 };
    mb.cube( { 0, 0.1f, 0.08f }, { 0.3f, 0.3f, 0.14f }, wood );
    tri2( mb, { -0.15f, 0.25f, 0.15f }, { 0.15f, 0.25f, 0.15f }, { 0, 0.41f, 0.15f }, wood );
    for ( float s : { -1.0f, 1.0f } )
        bar( mb, { s * 0.2f, 0.21f, 0.09f }, { 0, 0.43f, 0.09f }, { 0, 0, 1 }, 0.095f, 0.013f, { 96, 60, 42, 255 } );
    // the dial
    auto disc = [&]( Vector3 c, float r, Color col )
    {
        for ( int i = 0; i < 20; ++i )
            mb.triangle( c, c + Vector3{ std::cos( 0.3142f * i ) * r, std::sin( 0.3142f * i ) * r, 0 },
                         c + Vector3{ std::cos( 0.3142f * ( i + 1 ) ) * r, std::sin( 0.3142f * ( i + 1 ) ) * r, 0 },
                         col );
    };
    disc( { 0, 0.08f, 0.153f }, 0.098f, { 96, 60, 42, 255 } );
    disc( { 0, 0.08f, 0.156f }, 0.082f, Cream );
    for ( int i = 0; i < 12; ++i )
        mb.cube( { std::sin( i * 0.5236f ) * 0.068f, 0.08f + std::cos( i * 0.5236f ) * 0.068f, 0.158f },
                 { i % 3 ? 0.006f : 0.011f, i % 3 ? 0.006f : 0.011f, 0.003f }, { 96, 60, 42, 255 } );
    mb.tube( { 0, 0.08f, 0.16f }, { 0.034f, 0.1f, 0.16f }, 0.004f, 4, { 60, 40, 34, 255 } );
    mb.tube( { 0, 0.08f, 0.161f }, { -0.012f, 0.14f, 0.161f }, 0.003f, 4, { 60, 40, 34, 255 } );
    // the cuckoo looks out of its door
    mb.cube( { 0, 0.265f, 0.152f }, { 0.085f, 0.09f, 0.012f }, { 60, 40, 34, 255 } );
    for ( float s : { -1.0f, 1.0f } )
        obox( mb, { s * 0.066f, 0.265f, 0.17f }, s * 1.1f, { 0.024f, 0.045f, 0.005f }, Red );
    blob( o.m_soft, { 0, 0.255f, 0.175f }, { 0.024f, 0.024f, 0.03f }, { 120, 160, 200, 255 }, { 236, 236, 226, 255 }, 9,
          6 );
    blob( o.m_soft, { 0, 0.282f, 0.19f }, { 0.019f, 0.018f, 0.019f }, { 120, 160, 200, 255 }, 9, 6 );
    o.m_soft.tube( { 0, 0.28f, 0.205f }, { 0, 0.276f, 0.226f }, 0.005f, 5, { 250, 180, 60, 255 } );
    for ( float s : { -1.0f, 1.0f } )
        blob( o.m_soft, { s * 0.013f, 0.287f, 0.202f }, { 0.004f, 0.005f, 0.004f }, { 24, 20, 18, 255 }, 5, 3 );
    // carved leaves at the corners and on the gable
    for ( float s : { -1.0f, 1.0f } )
        for ( int i = 0; i < 3; ++i )
            blob( o.m_soft, { s * ( 0.15f + 0.02f * i ), -0.03f + 0.09f * i, 0.13f }, { 0.036f, 0.026f, 0.02f },
                  { 110, 150, 84, 255 }, { 80, 116, 66, 255 }, 8, 5 );
    for ( int i = -1; i <= 1; ++i )
        blob( o.m_soft, { i * 0.05f, 0.425f - 0.02f * std::abs( i ), 0.17f }, { 0.036f, 0.026f, 0.018f },
              { 110, 150, 84, 255 }, { 80, 116, 66, 255 }, 8, 5 );
    // the pendulum and the two fir cones
    TerraceMoverS p;
    p.m_mesh.tube( {}, { 0, -0.19f, 0 }, 0.004f, 4, WoodDark );
    blob( p.m_mesh, { 0, -0.21f, 0 }, { 0.032f, 0.038f, 0.01f }, { 206, 160, 90, 255 }, 10, 6 );
    p.m_pivot = { 0, -0.05f, 0.07f }, p.m_mode = TerraceMoveE::SWING_Z, p.m_amount = 0.26f, p.m_speed = 4.2f;
    o.m_movers.push_back( std::move( p ) );
    for ( float s : { -1.0f, 1.0f } )
    {
        const float len = s > 0 ? 0.19f : 0.27f;
        mb.tube( { s * 0.075f, -0.05f, 0.06f }, { s * 0.075f, -0.05f - len, 0.06f }, 0.003f, 4, Iron );
        blob( o.m_soft, { s * 0.075f, -0.09f - len, 0.06f }, { 0.021f, 0.045f, 0.021f }, { 136, 92, 60, 255 },
              { 100, 66, 46, 255 }, 9, 7 );
    }
}

void picture( TerraceShapeS &o )
{
    MeshBuilder  mb, knobs;   // painted large, hung small: the team's pennant shares the wall
    const float  w = 0.33f, h = 0.27f;
    for ( float s : { -1.0f, 1.0f } )
    {
        mb.cube( { 0, s * h, 0.025f }, { 2 * w + 0.07f, 0.06f, 0.05f }, Brass );
        mb.cube( { s * w, 0, 0.025f }, { 0.06f, 2 * h + 0.06f, 0.05f }, Brass );
        for ( float t : { -1.0f, 1.0f } )
            blob( knobs, { s * w, t * h, 0.045f }, { 0.045f, 0.045f, 0.02f }, scaleColor( Brass, 1.08f ), 9, 6 );
    }
    // the painting: sky, sun, hills, a fairway to the green, a pond, trees, the flag
    auto area = [&]( std::initializer_list<Vector2> pts, float z, Color c )
    {
        const Vector2 *p = pts.begin();
        for ( size_t i = 1; i + 1 < pts.size(); ++i )
            tri2( mb, { p[0].x * w, p[0].y * h, z }, { p[i].x * w, p[i].y * h, z },
                  { p[i + 1].x * w, p[i + 1].y * h, z }, c );
    };
    auto oval = [&]( float cx, float cy, float rx, float ry, float z, Color c )
    {
        for ( int i = 0; i < 16; ++i )
        {
            const float a = 0.3927f * i, b = 0.3927f * ( i + 1 );
            tri2( mb, { cx * w, cy * h, z }, { cx * w + std::cos( a ) * rx, cy * h + std::sin( a ) * ry, z },
                  { cx * w + std::cos( b ) * rx, cy * h + std::sin( b ) * ry, z }, c );
        }
    };
    area( { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } }, 0.02f, { 160, 206, 236, 255 } );
    area( { { -1, 0.05f }, { 1, 0.05f }, { 1, 0.45f }, { -1, 0.45f } }, 0.021f, { 206, 228, 236, 255 } );
    oval( -0.55f, 0.6f, 0.04f, 0.04f, 0.022f, { 255, 236, 150, 255 } );
    for ( int i = 0; i < 3; ++i )
        oval( 0.4f + 0.13f * i, 0.62f + 0.05f * ( i % 2 ), 0.05f, 0.024f, 0.0222f, { 252, 252, 250, 255 } );
    oval( -0.45f, -0.05f, 0.19f, 0.09f, 0.0224f, { 134, 178, 130, 255 } );
    oval( 0.5f, -0.05f, 0.17f, 0.08f, 0.0225f, { 118, 168, 118, 255 } );
    area( { { -1, -1 }, { 1, -1 }, { 1, 0.0f }, { 0.2f, 0.1f }, { -1, -0.05f } }, 0.0228f, { 104, 164, 84, 255 } );
    area( { { -0.5f, -1 }, { 0.35f, -1 }, { 0.3f, 0.02f }, { 0.08f, 0.02f } }, 0.0232f, { 146, 200, 104, 255 } );
    oval( 0.19f, 0.03f, 0.075f, 0.022f, 0.0236f, { 172, 220, 124, 255 } );
    oval( 0.7f, -0.55f, 0.075f, 0.028f, 0.0236f, { 96, 166, 206, 255 } );
    oval( -0.12f, -0.18f, 0.034f, 0.013f, 0.0238f, { 244, 226, 176, 255 } );
    for ( float x : { -0.85f, -0.68f, 0.86f } )
    {
        mb.cube( { x * w, -0.03f * h, 0.024f }, { 0.01f, 0.05f, 0.002f }, { 120, 84, 60, 255 } );
        oval( x, 0.2f, 0.036f, 0.045f, 0.0246f, { 74, 134, 70, 255 } );
    }
    mb.cube( { 0.19f * w, 0.03f * h + 0.05f, 0.0245f }, { 0.005f, 0.1f, 0.002f }, White );
    tri2( mb, { 0.19f * w, 0.03f * h + 0.1f, 0.026f }, { 0.19f * w, 0.03f * h + 0.065f, 0.026f },
          { 0.19f * w + 0.052f, 0.03f * h + 0.083f, 0.026f }, Red );
    mb.cube( { 0, -h - 0.0f, 0.052f }, { 0.12f, 0.026f, 0.006f }, scaleColor( Brass, 0.8f ) );
    o.m_plain.append( mb, MatrixScale( 0.7f, 0.7f, 1.0f ) );
    o.m_soft.append( knobs, MatrixScale( 0.7f, 0.7f, 1.0f ) );
}

void flamingo( TerraceShapeS &o, int season )
{
    const Color pink = { 250, 146, 170, 255 }, deep = { 236, 108, 142, 255 }, pale = { 255, 190, 204, 255 };
    Sculpt      s;
    s.ellipsoid( { 0, 0.52f, -0.03f }, { 0.095f, 0.09f, 0.15f }, pink, 0.0f, { 0.18f, 0, 0 } );
    s.ellipsoid( { 0, 0.56f, -0.19f }, { 0.045f, 0.035f, 0.07f }, deep, 0.04f, { 0.5f, 0, 0 } );
    s.tube( { 0, 0.56f, 0.09f }, { 0, 0.62f, 0.26f }, { 0, 0.79f, 0.13f }, 0.042f, 0.029f, 0.0f, pink, pink, 10,
            0.03f );
    s.tube( { 0, 0.79f, 0.13f }, { 0, 0.9f, 0.055f }, { 0, 0.93f, 0.13f }, 0.029f, 0.032f, 0.0f, pink, pink, 8, 0.02f );
    s.ellipsoid( { 0, 0.93f, 0.145f }, { 0.04f, 0.04f, 0.048f }, pink, 0.02f );
    s.cone( { 0, 0.92f, 0.185f }, { 0, 0.895f, 0.225f }, 0.021f, 0.018f, White, 0.012f );
    s.cone( { 0, 0.895f, 0.225f }, { 0, 0.855f, 0.232f }, 0.017f, 0.008f, { 50, 44, 48, 255 }, 0.006f );
    for ( float sd : { -1.0f, 1.0f } )
    {
        s.ellipsoid( { sd * 0.085f, 0.535f, -0.045f }, { 0.024f, 0.062f, 0.125f }, pale, 0.012f, { 0.22f, 0, 0 } );
        s.paint( { sd * 0.1f, 0.5f, -0.12f }, { 0.05f, 0.03f, 0.08f }, deep, 0.4f );
    }
    s.build( o.m_soft, 70 );
    for ( float sd : { -1.0f, 1.0f } )
        blob( o.m_soft, { sd * 0.035f, 0.94f, 0.155f }, { 0.007f, 0.01f, 0.009f }, { 30, 24, 26, 255 }, 7, 5 );
    // one leg down, the other tucked up
    MeshBuilder &m = o.m_soft;
    const Color  leg = { 240, 124, 146, 255 };
    m.tube( { 0.025f, 0.0f, 0.0f }, { 0.025f, 0.24f, -0.012f }, 0.011f, 7, leg );
    m.tube( { 0.025f, 0.24f, -0.012f }, { 0.025f, 0.46f, 0.0f }, 0.011f, 7, leg );
    blob( m, { 0.025f, 0.24f, -0.012f }, { 0.018f, 0.02f, 0.018f }, deep, 8, 5 );
    m.tube( { -0.03f, 0.46f, 0.0f }, { -0.03f, 0.33f, 0.1f }, 0.011f, 7, leg );
    m.tube( { -0.03f, 0.33f, 0.1f }, { -0.012f, 0.33f, -0.03f }, 0.01f, 7, leg );
    blob( m, { -0.03f, 0.33f, 0.1f }, { 0.017f, 0.018f, 0.018f }, deep, 8, 5 );
    for ( float a : { -0.5f, 0.0f, 0.5f } )
        m.tube( { 0.025f, 0.008f, 0.0f }, { 0.025f + std::sin( a ) * 0.055f, 0.008f, std::cos( a ) * 0.055f }, 0.008f,
                5, leg );
    if ( season == WINTER )
    {
        // a knitted scarf round the neck
        MeshBuilder k;
        ring( k, {}, 0.043f, 0.043f, 0.019f, { 90, 150, 120, 255 }, Cream, 18, 7 );
        m.append( k, MatrixMultiply( MatrixRotateX( 0.35f ), MatrixTranslate( 0, 0.7f, 0.182f ) ) );
        m.box( { 0.03f, 0.62f, 0.215f }, { 0.018f, 0, 0 }, { 0.004f, 0.07f, 0 }, { 0, 0, 0.007f },
               { 90, 150, 120, 255 } );
        m.box( { 0.026f, 0.55f, 0.215f }, { 0.018f, 0, 0 }, { 0, 0.014f, 0 }, { 0, 0, 0.0075f }, Cream );
        snowOn( m, { 0, 0.605f, -0.05f }, 0.06f, 0.09f, 0.022f );
    }
}

void feeder( TerraceShapeS &o, int season )
{
    TerraceMoverS m, s;
    MeshBuilder  &mb = m.m_mesh;
    mb.tube( {}, { 0, -0.24f, 0 }, 0.005f, 4, WoodDark );
    for ( float sd : { -1.0f, 1.0f } )
        bar( mb, { sd * 0.19f, -0.37f, 0 }, { 0, -0.245f, 0 }, { 0, 0, 1 }, 0.15f, 0.011f, { 176, 84, 66, 255 } );
    for ( float x : { -1.0f, 1.0f } )
        for ( float z : { -1.0f, 1.0f } )
            mb.cube( { x * 0.12f, -0.43f, z * 0.1f }, { 0.016f, 0.19f, 0.016f }, WoodDark );
    mb.cube( { 0, -0.53f, 0 }, { 0.32f, 0.018f, 0.26f }, WoodLight );
    for ( float sd : { -1.0f, 1.0f } )
    {
        mb.cube( { 0, -0.513f, sd * 0.125f }, { 0.32f, 0.026f, 0.012f }, WoodMid );
        mb.cube( { sd * 0.155f, -0.513f, 0 }, { 0.012f, 0.026f, 0.26f }, WoodMid );
    }
    for ( int i = 0; i < 26; ++i )
        blob( mb, { ( hash( i ) - 0.5f ) * 0.24f, -0.516f, ( hash( i + 50 ) - 0.5f ) * 0.18f },
              { 0.012f, 0.008f, 0.008f }, i % 3 ? Color{ 214, 170, 96, 255 } : Color{ 90, 74, 60, 255 }, 5, 3 );
    mb.tube( { 0, -0.539f, 0 }, { 0, -0.58f, 0 }, 0.004f, 4, WoodDark );   // a dumpling of fat below
    blob( s.m_mesh, { 0, -0.62f, 0 }, { 0.04f, 0.044f, 0.04f }, { 226, 204, 160, 255 }, { 186, 160, 116, 255 }, 10, 7 );
    // a blue tit on the edge
    const Vector3 p = { 0.075f, -0.5f, 0.1f };
    Sculpt        t;
    const Color   blue = { 92, 146, 206, 255 }, yellow = { 250, 218, 90, 255 };
    t.ellipsoid( p + Vector3{ 0, 0.036f, 0 }, { 0.03f, 0.034f, 0.038f }, yellow, 0.0f );
    t.ellipsoid( p + Vector3{ 0, 0.077f, 0.012f }, { 0.026f, 0.025f, 0.026f }, White, 0.01f );
    t.paint( p + Vector3{ 0, 0.1f, 0.008f }, { 0.03f, 0.013f, 0.03f }, blue, 0.2f );
    t.paint( p + Vector3{ 0, 0.077f, 0.012f }, { 0.04f, 0.005f, 0.04f }, { 44, 56, 80, 255 }, 0.2f );
    t.paint( p + Vector3{ 0, 0.05f, -0.03f }, { 0.04f, 0.034f, 0.026f }, blue, 0.3f );
    t.ellipsoid( p + Vector3{ 0, 0.03f, -0.05f }, { 0.01f, 0.006f, 0.028f }, blue, 0.01f );
    t.build( s.m_mesh, 28 );
    s.m_mesh.tube( p + Vector3{ 0, 0.074f, 0.036f }, p + Vector3{ 0, 0.071f, 0.048f }, 0.0045f, 5,
                   { 50, 46, 50, 255 } );
    if ( season == WINTER )
        for ( float sd : { -1.0f, 1.0f } )
            blob( s.m_mesh, { sd * 0.09f, -0.288f, 0 }, { 0.105f, 0.035f, 0.145f }, Snow, { 222, 232, 246, 255 }, 12,
                  5 );
    m.m_mode = s.m_mode = TerraceMoveE::SWING_Z, m.m_amount = s.m_amount = 0.04f, m.m_speed = s.m_speed = 1.35f;
    s.m_look = 1;
    o.m_movers.push_back( std::move( m ) );
    o.m_movers.push_back( std::move( s ) );
}

void pinwheels( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    mb.cube( { 0, 0.05f, 0 }, { 0.9f, 0.1f, 0.14f }, WoodMid );
    mb.cube( { 0, 0.1f, 0 }, { 0.94f, 0.018f, 0.17f }, WoodLight );
    const Color pal[3][2] = { { { 236, 96, 96, 255 }, { 255, 224, 130, 255 } },
                              { { 96, 160, 220, 255 }, { 250, 250, 246, 255 } },
                              { { 120, 184, 110, 255 }, { 250, 170, 196, 255 } } };
    for ( int i = 0; i < 3; ++i )
    {
        const float x = -0.3f + 0.3f * i, h = i == 1 ? 0.4f : 0.33f;
        mb.tube( { x, 0.1f, 0 }, { x, h + 0.02f, 0 }, 0.009f, 6, White );
        TerraceMoverS w;
        const float   R = 0.115f;
        for ( int k = 0; k < 6; ++k )
        {
            const float   a = k * 1.0472f;
            const Vector3 d = { std::cos( a ) * R, std::sin( a ) * R, 0 },
                          e = { std::cos( a + 0.95f ) * R * 0.66f, std::sin( a + 0.95f ) * R * 0.66f, 0.026f };
            tri2( w.m_mesh, {}, d, e, pal[i][k % 2] );
            tri2( w.m_mesh, { 0, 0, 0.018f }, e, Vector3{ d.x * 0.45f, d.y * 0.45f, 0.022f },
                  scaleColor( pal[i][k % 2], 0.86f ) );
        }
        blob( w.m_mesh, { 0, 0, 0.026f }, { 0.014f, 0.014f, 0.01f }, Brass, 8, 5 );
        w.m_pivot = { x, h, 0.02f }, w.m_mode = TerraceMoveE::SPIN_Z, w.m_speed = 1.7f + 0.55f * i,
        w.m_phase = i * 0.7f;
        o.m_movers.push_back( std::move( w ) );
    }
    if ( season == WINTER )
        for ( int i = 0; i < 4; ++i )
            blob( o.m_soft, { -0.36f + 0.24f * i, 0.112f, 0 }, { 0.12f, 0.022f, 0.07f }, Snow, 9, 5 );
}

void cake( TerraceShapeS &o, int season )
{
    MeshBuilder &mb = o.m_plain;
    // a glass foot, the cake with a slice gone, cherries on cream; a plate with the slice
    mb.frustum( {}, 0.012f, 0.075f, 0.06f, 16, White, White, true );
    mb.frustum( { 0, 0.012f, 0 }, 0.06f, 0.018f, 0.022f, 10, White, White, false );
    mb.frustum( { 0, 0.072f, 0 }, 0.012f, 0.17f, 0.18f, 22, scaleColor( White, 0.94f ), White, true );
    const Color crumb = { 232, 184, 112, 255 }, cream = { 255, 246, 232, 255 }, jam = { 196, 44, 60, 255 };
    const float r = 0.145f, y = 0.084f;
    auto        wedge = [&]( Vector3 c, float a0, float a1, int n )
    {
        const Color layers[3] = { crumb, jam, crumb };
        const float hs[4] = { 0.0f, 0.032f, 0.044f, 0.076f };
        auto        at = [&]( float a, float h, float rr )
        { return c + Vector3{ std::sin( a ) * rr, h, std::cos( a ) * rr }; };
        for ( int i = 0; i < n; ++i )
        {
            const float p = a0 + ( a1 - a0 ) * i / n, q = a0 + ( a1 - a0 ) * ( i + 1 ) / n;
            for ( int l = 0; l < 3; ++l )
                mb.quad( at( p, hs[l], r ), at( q, hs[l], r ), at( q, hs[l + 1], r ), at( p, hs[l + 1], r ),
                         layers[l] );
            mb.quad( at( p, 0.076f, r + 0.004f ), at( q, 0.076f, r + 0.004f ), at( q, 0.094f, r + 0.004f ),
                     at( p, 0.094f, r + 0.004f ), cream );
            mb.triangle( at( p, 0.094f, 0 ), at( p, 0.094f, r + 0.004f ), at( q, 0.094f, r + 0.004f ), cream );
        }
        for ( float a : { a0, a1 } )
        {
            for ( int l = 0; l < 3; ++l )
                quad2( mb, at( a, hs[l], 0 ), at( a, hs[l], r ), at( a, hs[l + 1], r ), at( a, hs[l + 1], 0 ),
                       scaleColor( layers[l], 1.04f ) );
            quad2( mb, at( a, 0.076f, 0 ), at( a, 0.076f, r ), at( a, 0.094f, r ), at( a, 0.094f, 0 ), cream );
        }
    };
    const float gap = 0.42f;
    wedge( { 0, y, 0 }, 0.35f + gap, 0.35f + 2.0f * Pi - gap, 22 );
    for ( int i = 0; i < 8; ++i )
    {
        const float a = 0.35f + 0.785f * i + 0.393f;
        if ( std::fabs( a - 0.35f - 2.0f * Pi ) < gap || a - 0.35f < gap ) continue;
        const Vector3 p = { std::sin( a ) * 0.105f, y + 0.103f, std::cos( a ) * 0.105f };
        blob( o.m_soft, p, { 0.024f, 0.017f, 0.024f }, White, 9, 5 );
        blob( o.m_soft, p + Vector3{ 0, 0.022f, 0 }, { 0.016f, 0.016f, 0.016f },
              season == WINTER ? Color{ 250, 160, 60, 255 } : Color{ 206, 30, 50, 255 }, 9, 6 );
    }
    blob( o.m_soft, { 0, y + 0.1f, 0 }, { 0.04f, 0.012f, 0.04f }, { 110, 68, 50, 255 }, 10, 5 );
    const Vector3 pl = { 0.29f, 0, 0.16f };
    mb.frustum( pl, 0.01f, 0.075f, 0.1f, 18, White, White, true );
    ring( mb, pl + Vector3{ 0, 0.01f, 0 }, 0.09f, 0.09f, 0.0035f, Blue, Blue, 20, 4 );
    wedge( pl + Vector3{ -0.03f, 0.011f, -0.07f }, -0.36f, 0.36f, 5 );
    blob( o.m_soft, pl + Vector3{ -0.03f, 0.125f, 0.02f }, { 0.016f, 0.016f, 0.016f }, { 206, 30, 50, 255 }, 9, 6 );
    mb.box( pl + Vector3{ 0.072f, 0.014f, 0.0f }, { 0.004f, 0, 0.0005f }, { 0, 0.002f, 0 }, { 0, 0, 0.06f }, Zinc );
}

/** @brief The tea set as it was (the table's top is y = 0). */
void tea( MeshBuilder &mb )
{
    blob( mb, { 0.1f, 0.1f, 0.05f }, { 0.1f, 0.09f, 0.1f }, { 250, 250, 246, 255 }, { 220, 220, 214, 255 }, 10, 6 );
    mb.tube( { 0.19f, 0.12f, 0.05f }, { 0.27f, 0.18f, 0.05f }, 0.015f, 5, { 240, 240, 236, 255 } );
    for ( float s : { -1.0f, 1.0f } )
        mb.frustum( { -0.16f, 0.0f, s * 0.18f }, 0.07f, 0.04f, 0.045f, 8, { 250, 250, 246, 255 },
                    { 250, 250, 246, 255 }, true );
}

}   // namespace

void terraceShape( TerraceShapeS &out, int item, int season )
{
    out = TerraceShapeS{};
    season = std::clamp( season, 0, 3 );
    switch ( static_cast<TerraceItemE>( item ) )
    {
    case TerraceItemE::BENCH: bench( out.m_plain, 1.7f, WoodLight, WoodDark ); break;
    case TerraceItemE::BUSH: bush( out, season ); break;
    case TerraceItemE::TEA: tea( out.m_plain ); break;
    case TerraceItemE::FLOWERBOX: flowerBox( out.m_plain, season ); break;
    case TerraceItemE::LANTERN: lantern( out, season ); break;
    case TerraceItemE::BED_DACHSHUND: bedDachshund( out ); break;
    case TerraceItemE::GOLFBAG: golfBag( out, season ); break;
    case TerraceItemE::WALLLAMP: wallLamp( out, season ); break;
    case TerraceItemE::HANGBASKET: hangBasket( out, season ); break;
    case TerraceItemE::DECKCHAIR: deckchair( out, season ); break;
    case TerraceItemE::BIRDBATH: birdBath( out, season ); break;
    case TerraceItemE::ROCKER: rocker( out, season ); break;
    case TerraceItemE::SWINGSEAT: swingSeat( out, season ); break;
    case TerraceItemE::STRANDKORB: strandkorb( out, season ); break;
    case TerraceItemE::PARASOL: parasol( out, season ); break;
    case TerraceItemE::HAMMOCK: hammock( out, season ); break;
    case TerraceItemE::BARREL: barrel( out, season ); break;
    case TerraceItemE::ROSEBENCH: roseBench( out, season ); break;
    case TerraceItemE::SUNFLOWERS: sunflowers( out, season ); break;
    case TerraceItemE::LEMON: lemon( out, season ); break;
    case TerraceItemE::LAVENDER: lavender( out, season ); break;
    case TerraceItemE::HERBS: herbs( out, season ); break;
    case TerraceItemE::BOUQUET: bouquet( out, season ); break;
    case TerraceItemE::PAPERLAMP: paperLamps( out ); break;
    case TerraceItemE::FIREFLIES: fireflies( out, season ); break;
    case TerraceItemE::FIREBOWL: fireBowl( out, season ); break;
    case TerraceItemE::MOONLAMP: moonLamp( out, season ); break;
    case TerraceItemE::BED_BADGER: bedBadger( out, season ); break;
    case TerraceItemE::BED_FOX: bedFox( out, season ); break;
    case TerraceItemE::BED_HEDGEHOG: bedHedgehog( out, season ); break;
    case TerraceItemE::BED_DUCK: bedDuck( out, season ); break;
    case TerraceItemE::BED_LAMB: bedLamb( out, season ); break;
    case TerraceItemE::GNOME: gnome( out, season ); break;
    case TerraceItemE::WINDCHIME: windChime( out ); break;
    case TerraceItemE::RADIO: radio( out ); break;
    case TerraceItemE::WINDMILL: windmill( out, season ); break;
    case TerraceItemE::TELESCOPE: telescope( out, season ); break;
    case TerraceItemE::CUCKOO: cuckoo( out ); break;
    case TerraceItemE::PICTURE: picture( out ); break;
    case TerraceItemE::FLAMINGO: flamingo( out, season ); break;
    case TerraceItemE::BARROW: barrow( out, season ); break;
    case TerraceItemE::FEEDER: feeder( out, season ); break;
    case TerraceItemE::PINWHEELS: pinwheels( out, season ); break;
    case TerraceItemE::CAKE: cake( out, season ); break;
    default: break;
    }
    // Some pieces show their best side at an angle; the tea stands as it always did, whichever way the table's place looks.
    switch ( static_cast<TerraceItemE>( item ) )
    {
    case TerraceItemE::TEA: out.m_front = -terraceYaw( static_cast<int>( TerracePlaceE::TABLE ), 0 ); break;
    case TerraceItemE::FLAMINGO: out.m_front = 1.15f; break;
    case TerraceItemE::BARROW: out.m_front = 0.85f; break;
    case TerraceItemE::TELESCOPE: out.m_front = -0.8f; break;
    case TerraceItemE::CAKE: out.m_front = -0.5f; break;
    default: break;
    }
}

void terraceHump( MeshBuilder &mb, int season )
{
    const Color grass[4] = {
        { 120, 176, 84, 255 }, { 104, 160, 72, 255 }, { 150, 150, 80, 255 }, { 236, 240, 246, 255 }
    };
    const Color g = grass[std::clamp( season, 0, 3 )];
    // Flat on top (0.6 m round the piece), rolling down into the lawn all round.
    constexpr int   Seg = 28, Rings = 6;
    constexpr float R[Rings + 1] = { 0.0f, 0.35f, 0.62f, 0.8f, 1.0f, 1.25f, 1.5f },
                              Y[Rings + 1] = { 0.0f, -0.002f, -0.015f, -0.07f, -0.2f, -0.45f, -0.9f };
    auto            p = [&]( int r, int i )
    {
        const float a = 2.0f * Pi * i / Seg;
        return Vector3{ std::cos( a ) * R[r], Y[r], std::sin( a ) * R[r] };
    };
    auto n = [&]( int r, int i )
    {
        const float a = 2.0f * Pi * i / Seg;
        const int   l = std::max( 0, r - 1 ), h = std::min( Rings, r + 1 );
        const float dy = Y[l] - Y[h], dr = R[h] - R[l];
        return Vector3Normalize( { std::cos( a ) * dy, dr, std::sin( a ) * dy } );
    };
    for ( int r = 0; r < Rings; ++r )
        for ( int i = 0; i < Seg; ++i )
        {
            const Color c = scaleColor( g, 1.0f - 0.05f * r + 0.04f * hash( i + r * 31 ) );
            mb.vertex( p( r, i ), n( r, i ), c ), mb.vertex( p( r + 1, i + 1 ), n( r + 1, i + 1 ), c ),
                mb.vertex( p( r + 1, i ), n( r + 1, i ), c );
            if ( r > 0 )
                mb.vertex( p( r, i ), n( r, i ), c ), mb.vertex( p( r, i + 1 ), n( r, i + 1 ), c ),
                    mb.vertex( p( r + 1, i + 1 ), n( r + 1, i + 1 ), c );
        }
    if ( season < 3 )
        for ( int i = 0; i < 26; ++i )   // tufts and daisies round the edge
        {
            const float   a = 2.4f * i, r = 0.66f + 0.3f * hash( i + 3 );
            const Vector3 b = { std::cos( a ) * r, -0.05f - 0.35f * std::max( 0.0f, r - 0.72f ), std::sin( a ) * r };
            for ( int k = 0; k < 3; ++k )
                blade( mb, b,
                       b + Vector3{ ( hash( i + k ) - 0.5f ) * 0.06f, 0.08f + 0.04f * hash( i * 3 + k ),
                                    ( hash( i + k + 9 ) - 0.5f ) * 0.06f },
                       0.008f, scaleColor( g, 1.12f ) );
            if ( i % 3 == 0 && season < 2 )
                blossom( mb, b + Vector3{ 0.02f, 0.09f, 0 }, { 0, 1, -0.4f }, 0.022f, 7, White, { 252, 214, 90, 255 } );
        }
}

Matrix terraceMoverPose( const TerraceMoverS &m, float time )
{
    const float t = time * m.m_speed + m.m_phase;
    Matrix      l = MatrixIdentity();
    switch ( m.m_mode )
    {
    case TerraceMoveE::SPIN_Z: l = MatrixRotateZ( t + 0.5f * std::sin( t * 0.31f ) ); break;
    case TerraceMoveE::SWING_X:
        l = MatrixRotateX( m.m_amount * ( 0.7f * std::sin( t ) + 0.3f * std::sin( t * 0.37f + 1.0f ) ) );
        break;
    case TerraceMoveE::SWING_Z:
        l = MatrixRotateZ( m.m_amount * ( 0.7f * std::sin( t ) + 0.3f * std::sin( t * 0.43f + 2.0f ) ) );
        break;
    case TerraceMoveE::ROCK:
    {
        // now and then it is set rocking and comes to rest again
        const float u = std::fmod( time + 3.0f, 13.0f );
        l = MatrixRotateX( m.m_amount * std::exp( -0.32f * u ) * std::sin( u * m.m_speed ) );
        break;
    }
    case TerraceMoveE::FLAME:
    {
        const float k = 1.0f + m.m_amount * ( 0.6f * std::sin( t ) + 0.4f * std::sin( t * 1.73f + 0.7f ) );
        l = MatrixMultiply( MatrixScale( 1.0f - 0.35f * ( k - 1.0f ), k, 1.0f - 0.35f * ( k - 1.0f ) ),
                            MatrixRotateZ( 0.08f * std::sin( t * 0.6f ) ) );
        break;
    }
    case TerraceMoveE::NOTE:
    {
        const float u = std::fmod( time * m.m_speed + m.m_phase, 1.0f );
        const float s = std::clamp( std::min( u / 0.15f, ( 1.0f - u ) / 0.3f ), 0.001f, 1.0f );
        l = MatrixMultiply( MatrixMultiply( MatrixScale( s, s, s ), MatrixRotateZ( 0.25f * std::sin( u * 9.0f ) ) ),
                            MatrixTranslate( 0.035f * std::sin( u * 7.0f + m.m_phase * 6.0f ), m.m_amount * u, 0.0f ) );
        break;
    }
    }
    return MatrixMultiply( l, MatrixTranslate( m.m_pivot.x, m.m_pivot.y, m.m_pivot.z ) );
}

}   // namespace evergreen
