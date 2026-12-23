/**
 * @file XmasProps.cpp
 * @brief The Christmas things' shapes (XmasProps.h).
 * @author Rene Weller
 */
#include "XmasProps.h"

#include "CritterSculpt.h"
#include "Critters.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

const Color Snow = { 248, 250, 255, 255 }, SnowShade = { 206, 220, 242, 255 };
const Color Red = { 206, 44, 52, 255 }, Fir = { 38, 112, 74, 255 }, Cream = { 252, 244, 230, 255 }, Twig = { 104, 74, 52, 255 };
const Color Wire = { 52, 60, 54, 255 }, Gold = { 246, 200, 84, 255 };

/** @return a point turned about y and moved */
Vector3 placed( Vector3 p, Vector3 at, float yaw )
{
    const float c = std::cos( yaw ), s = std::sin( yaw );
    return { at.x + p.x * c + p.z * s, at.y + p.y, at.z - p.x * s + p.z * c };
}

/** @return a point on a string hanging from a to b */
Vector3 hang( Vector3 a, Vector3 b, float sag, float t )
{
    Vector3     p = Vector3Lerp( a, b, t );
    const float k = 2.0f * t - 1.0f;
    p.y -= sag * ( 1.0f - k * k );
    return p;
}

/** @brief A triangle seen from both sides; its normals lean up, so thin cloth never goes black on its shaded side. */
void cloth( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Color col )
{
    const Vector3 n = Vector3Normalize( Vector3CrossProduct( b - a, c - a ) );
    for ( float sd : { 1.0f, -1.0f } )
    {
        const Vector3 m = Vector3Normalize( n * ( 0.7f * sd ) + Vector3{ 0.0f, 1.0f, 0.0f } );
        mb.vertex( a, m, col ), mb.vertex( sd > 0.0f ? b : c, m, col ), mb.vertex( sd > 0.0f ? c : b, m, col );
    }
}

/** @brief A bulb of light. */
void bulbAt( MeshBuilder &bulbs, std::vector<Vector3> *glow, Vector3 p, float r, int i )
{
    const Color c = xmasBulb( i );
    blob( bulbs, p, { r, r * 1.35f, r }, c, c, 6, 4 );
    if ( glow ) glow->push_back( p );
}

}   // namespace

Color xmasBulb( int i )
{
    switch ( ( ( i % 7 ) + 7 ) % 7 )
    {
    case 1:
    case 4: return { 255, 206, 120, 255 };
    case 3: return { 255, 150, 110, 255 };
    default: return { 255, 236, 182, 255 };
    }
}

void xmasSnowman( MeshBuilder &soft, MeshBuilder &thin, Vector3 at, float yaw, float scale, int kind )
{
    const float k = scale;
    const Color felt = kind == 1 ? Fir : Red, scarf = kind == 1 ? Red : Fir;
    Sculpt      s;
    s.ellipsoid( { 0.0f, 0.36f * k, 0.0f }, { 0.45f * k, 0.41f * k, 0.45f * k }, Snow, 0.0f );
    s.ellipsoid( { 0.0f, 0.94f * k, 0.0f }, { 0.32f * k, 0.3f * k, 0.32f * k }, Snow, 0.05f * k );
    s.paintBelow( 0.1f * k, 0.3f * k, SnowShade );
    blob( thin, at, { 0.66f * k, 0.12f * k, 0.63f * k }, Snow, SnowShade, 16, 6 );   // the snow he was rolled from
    // fir cones for buttons
    for ( int i = 0; i < 3; ++i )
        s.ellipsoid( { 0.0f, ( 1.08f - 0.13f * i ) * k, ( 0.29f + 0.022f * i ) * k }, { 0.032f * k, 0.036f * k, 0.025f * k }, { 132, 92, 60, 255 }, 0.0f );
    // the scarf: wool rolls round the neck, one end hanging down his front
    for ( int i = 0; i < 16; ++i )
    {
        const float a = 2.0f * Pi * i / 16.0f;
        s.ellipsoid( { std::sin( a ) * 0.215f * k, 1.185f * k, std::cos( a ) * 0.215f * k + 0.01f * k }, { 0.062f * k, 0.055f * k, 0.062f * k }, i % 4 < 2 ? scarf : Cream, 0.015f * k );
    }
    s.box( { 0.13f * k, 0.99f * k, 0.3f * k }, { 0.055f * k, 0.17f * k, 0.022f * k }, 0.02f * k, scarf, 0.01f * k, { -0.14f, 0.2f, 0.12f } );
    s.paint( { 0.14f * k, 0.86f * k, 0.31f * k }, { 0.09f * k, 0.03f * k, 0.06f * k }, Cream, 0.2f );
    s.build( soft, 48, at, yaw );
    // the head is a piece of its own (a sculpt has 96 cells a side at most)
    s = Sculpt{};
    s.ellipsoid( { 0.0f, 1.38f * k, 0.02f * k }, { 0.235f * k, 0.225f * k, 0.235f * k }, Snow, 0.0f );
    // the face: coal eyes, a carrot, a smile of little stones, rosy cheeks
    for ( float sd : { -1.0f, 1.0f } )
    {
        const Color coal = { 44, 42, 50, 255 };
        blob( thin, placed( Vector3{ sd * 0.085f, 1.425f, 0.243f } * k, at, yaw ), { 0.03f * k, 0.037f * k, 0.03f * k }, coal, coal, 12, 8 );
        blob( thin, placed( Vector3{ sd * 0.085f - 0.01f, 1.44f, 0.269f } * k, at, yaw ), { 0.009f * k, 0.009f * k, 0.009f * k }, WHITE, WHITE, 6, 4 );
        s.paint( { sd * 0.15f * k, 1.35f * k, 0.2f * k }, { 0.05f * k, 0.035f * k, 0.06f * k }, { 250, 196, 196, 255 }, 0.6f );
    }
    for ( int i = -2; i <= 2; ++i )
        blob( thin, placed( Vector3{ 0.042f * i, 1.283f + 0.011f * i * i, 0.236f - 0.006f * i * i } * k, at, yaw ), { 0.014f * k, 0.014f * k, 0.014f * k }, { 58, 52, 58, 255 }, { 58, 52, 58, 255 }, 8, 6 );
    // the carrot is a small sculpt of its own, so it stays crisp
    Sculpt carrot;
    carrot.cone( { 0.0f, 1.375f * k, 0.22f * k }, { 0.02f * k, 1.35f * k, 0.43f * k }, 0.04f * k, 0.014f * k, { 240, 132, 52, 255 }, 0.0f );
    carrot.build( soft, 16, at, yaw );
    if ( kind == 2 )
    {
        // a knitted hat with a bobble
        s.ellipsoid( { 0.0f, 1.53f * k, 0.0f }, { 0.215f * k, 0.17f * k, 0.215f * k }, felt, 0.0f );
        s.ellipsoid( { 0.0f, 1.735f * k, -0.01f * k }, { 0.075f * k, 0.075f * k, 0.075f * k }, Cream, 0.01f * k );
    }
    else
    {
        // the pointed cap, its tip flopped to his left
        s.ellipsoid( { 0.0f, 1.54f * k, 0.0f }, { 0.215f * k, 0.15f * k, 0.215f * k }, felt, 0.0f );
        s.cone( { 0.0f, 1.56f * k, 0.0f }, { 0.01f * k, 1.78f * k, -0.03f * k }, 0.19f * k, 0.105f * k, felt, 0.04f * k );
        s.tube( { 0.01f * k, 1.77f * k, -0.03f * k }, { 0.09f * k, 2.0f * k, -0.06f * k }, { 0.3f * k, 1.8f * k, -0.05f * k }, 0.105f * k, 0.035f * k, 0.0f, felt, felt, 10, 0.03f * k );
        s.ellipsoid( { 0.315f * k, 1.765f * k, -0.05f * k }, { 0.07f * k, 0.07f * k, 0.07f * k }, Cream, 0.008f * k );
    }
    for ( int i = 0; i < 18; ++i )   // the cuff
    {
        const float a = 2.0f * Pi * i / 18.0f;
        s.ellipsoid( { std::sin( a ) * 0.222f * k, ( 1.5f + 0.02f * -std::cos( a ) + 0.02f ) * k, std::cos( a ) * 0.222f * k }, { 0.055f * k, 0.048f * k, 0.055f * k }, Cream, 0.02f * k );
    }
    s.build( soft, 44, at, yaw );
    auto twig = [&]( Vector3 a, Vector3 b, float r ) { thin.tube( placed( a * k, at, yaw ), placed( b * k, at, yaw ), r * k, 5, Twig ); };
    // his arms: the right one (seen from the front: left) holds the putter, the other waves
    const Vector3 handL = { 0.64f, 1.02f, 0.3f }, handR = { -0.66f, 1.3f, 0.12f };
    twig( { 0.26f, 1.02f, 0.06f }, handL, 0.021f );
    twig( { -0.26f, 1.02f, 0.04f }, handR, 0.021f );
    twig( handR, handR + Vector3{ -0.1f, 0.05f, 0.02f }, 0.013f );
    twig( handR, handR + Vector3{ -0.02f, 0.12f, 0.0f }, 0.013f );
    twig( handL, handL + Vector3{ 0.08f, 0.05f, 0.04f }, 0.013f );
    if ( kind == 0 )
    {
        thin.tube( placed( Vector3{ 0.65f, 1.14f, 0.31f } * k, at, yaw ), placed( Vector3{ 0.655f, 0.9f, 0.32f } * k, at, yaw ), 0.022f * k, 6, { 60, 62, 72, 255 } );
        thin.tube( placed( Vector3{ 0.655f, 0.92f, 0.32f } * k, at, yaw ), placed( Vector3{ 0.66f, 0.05f, 0.34f } * k, at, yaw ), 0.012f * k, 5, { 196, 200, 210, 255 } );
        const Vector3 along = placed( { 0.0f, 0.0f, 1.0f }, {}, yaw ), side = placed( { 1.0f, 0.0f, 0.0f }, {}, yaw );
        thin.box( placed( Vector3{ 0.66f, 0.05f, 0.4f } * k, at, yaw ), side * ( 0.03f * k ), { 0.0f, 0.035f * k, 0.0f }, along * ( 0.1f * k ), { 96, 100, 112, 255 } );
    }
}

void xmasGift( MeshBuilder &soft, Vector3 at, float yaw, float size, int colour )
{
    static const Color paper[5] = { { 206, 48, 56, 255 }, { 44, 120, 80, 255 }, { 250, 242, 226, 255 }, { 92, 140, 200, 255 }, { 232, 176, 70, 255 } };
    static const Color band[5] = { { 252, 244, 230, 255 }, { 246, 200, 84, 255 }, { 206, 48, 56, 255 }, { 252, 244, 230, 255 }, { 190, 44, 56, 255 } };
    const int          c = ( ( colour % 5 ) + 5 ) % 5;
    const float        w = size * 0.5f, h = w * ( 0.72f + 0.16f * ( ( colour / 2 ) % 3 ) ), d = w * 0.86f;
    Sculpt             s;
    s.box( { 0.0f, h, 0.0f }, { w, h, d }, w * 0.12f, paper[c] );
    s.box( { 0.0f, h * 1.72f, 0.0f }, { w * 1.05f, h * 0.27f, d * 1.05f }, w * 0.1f, paper[c] );   // the lid
    s.paint( { 0.0f, h, 0.0f }, { w * 0.17f, h * 3.0f, w * 3.0f }, band[c], 0.02f );
    s.paint( { 0.0f, h, 0.0f }, { w * 3.0f, h * 3.0f, w * 0.17f }, band[c], 0.02f );
    for ( float sd : { -1.0f, 1.0f } )
        s.ellipsoid( { sd * w * 0.27f, h * 2.0f + w * 0.14f, 0.0f }, { w * 0.28f, w * 0.15f, w * 0.17f }, band[c], w * 0.02f, { 0.0f, 0.0f, sd * 0.45f } );
    s.ellipsoid( { 0.0f, h * 2.0f + w * 0.08f, 0.0f }, { w * 0.12f, w * 0.12f, w * 0.12f }, band[c], w * 0.02f );
    s.build( soft, 40, at, yaw );
}

void xmasSled( MeshBuilder &soft, Vector3 at, float yaw )
{
    const Color wood = { 190, 134, 82, 255 }, dark = { 140, 92, 58, 255 };
    Sculpt      s;
    for ( int i = -1; i <= 1; ++i ) s.box( { 0.15f * i, 0.27f, 0.0f }, { 0.06f, 0.022f, 0.55f }, 0.015f, wood );
    for ( float z : { -0.32f, 0.3f } ) s.box( { 0.0f, 0.23f, z }, { 0.24f, 0.022f, 0.035f }, 0.012f, dark );
    for ( float sd : { -1.0f, 1.0f } )
    {
        for ( float z : { -0.32f, 0.3f } ) s.box( { sd * 0.2f, 0.13f, z }, { 0.022f, 0.11f, 0.03f }, 0.012f, dark );
        s.box( { sd * 0.2f, 0.035f, -0.05f }, { 0.024f, 0.028f, 0.58f }, 0.014f, { 170, 60, 52, 255 } );
        s.tube( { sd * 0.2f, 0.035f, 0.5f }, { sd * 0.2f, 0.05f, 0.8f }, { sd * 0.2f, 0.32f, 0.74f }, 0.028f, 0.024f, 0.0f, { 170, 60, 52, 255 }, { 170, 60, 52, 255 }, 8, 0.01f );
    }
    s.build( soft, 72, at, yaw );
    xmasGift( soft, placed( { 0.0f, 0.29f, -0.22f }, at, yaw ), yaw + 0.15f, 0.38f, 1 );
    xmasGift( soft, placed( { 0.03f, 0.29f, 0.2f }, at, yaw ), yaw - 0.3f, 0.27f, 2 );
}

void xmasLights( MeshBuilder &thin, MeshBuilder &bulbs, std::vector<Vector3> *glow, Vector3 a, Vector3 b, float sag, float spacing, float bulb )
{
    const float len = Vector3Distance( a, b );
    const int   n = std::max( 2, static_cast<int>( std::round( len / std::max( spacing, 0.05f ) ) ) );
    for ( int i = 0; i < n; ++i )
    {
        const Vector3 p = hang( a, b, sag, static_cast<float>( i ) / n ), q = hang( a, b, sag, static_cast<float>( i + 1 ) / n );
        thin.tube( p, q, 0.008f, 4, Wire );
        if ( i > 0 ) bulbAt( bulbs, glow, p - Vector3{ 0.0f, bulb * 1.3f, 0.0f }, bulb, i );
    }
}

void xmasPennants( MeshBuilder &thin, Vector3 a, Vector3 b, float sag, float size )
{
    const Color cols[4] = { Red, Cream, Fir, Cream };
    const float len = Vector3Distance( a, b );
    const int   n = std::max( 2, static_cast<int>( len / ( size * 0.95f ) ) );
    for ( int i = 0; i < n; ++i )
    {
        const Vector3 p = hang( a, b, sag, static_cast<float>( i ) / n ), q = hang( a, b, sag, static_cast<float>( i + 1 ) / n );
        thin.tube( p, q, 0.008f, 4, Wire );
        const Vector3 l = Vector3Lerp( p, q, 0.1f ), r = Vector3Lerp( p, q, 0.9f );
        const Vector3 tip = ( l + r ) * 0.5f - Vector3{ 0.0f, size, 0.0f };
        cloth( thin, l, tip, r, cols[i % 4] );
    }
}

void xmasGarland( MeshBuilder &thin, Vector3 a, Vector3 b, float sag, float radius )
{
    // twigs in a row, each a little tuft leaning another way
    const float len = Vector3Distance( a, b );
    const int   n = std::max( 3, static_cast<int>( std::ceil( len / ( radius * 1.15f ) ) ) );
    for ( int i = 0; i <= n; ++i )
    {
        const Vector3 p = hang( a, b, sag, static_cast<float>( i ) / n );
        const float   u = 0.5f + 0.5f * std::sin( i * 2.4f );
        const Color   c = mixColor( { 34, 92, 60, 255 }, { 62, 132, 84, 255 }, u );
        blob( thin, p + Vector3{ 0.0f, radius * 0.25f * std::sin( i * 1.7f ), 0.0f }, { radius * ( 0.85f + 0.3f * u ), radius * ( 0.9f + 0.2f * u ), radius * ( 0.85f + 0.3f * u ) }, c,
              scaleColor( c, 0.7f ), 6, 4 );
    }
    // the bow at the first end
    for ( float sd : { -1.0f, 1.0f } )
        for ( const Vector3 dir : { Vector3{ sd * 1.7f, 0.5f, 0.0f }, Vector3{ sd * 0.8f, -1.9f, 0.0f } } )
        {
            const Vector3 along = Vector3Normalize( Vector3Subtract( b, a ) );
            const Vector3 at = a + along * ( dir.x * radius ) + Vector3{ 0.0f, dir.y * radius, 0.0f };
            blob( thin, at, { radius * 0.95f, radius * ( dir.y < 0.0f ? 1.1f : 0.65f ), radius * 0.95f }, Red, scaleColor( Red, 0.8f ), 7, 4 );
        }
    blob( thin, a, { radius * 0.8f, radius * 0.7f, radius * 1.3f }, scaleColor( Red, 0.9f ), scaleColor( Red, 0.75f ), 7, 4 );
}

void xmasWreath( MeshBuilder &soft, Vector3 at, float yaw, float radius )
{
    const float R = radius;
    Sculpt      s;
    for ( int i = 0; i < 20; ++i )
    {
        const float a = 2.0f * Pi * i / 20.0f, u = 0.5f + 0.5f * std::sin( i * 2.4f );
        s.ellipsoid( { std::sin( a ) * R * 0.76f, std::cos( a ) * R * 0.76f, 0.0f }, { R * 0.23f, R * 0.15f, R * 0.17f }, mixColor( { 34, 92, 60, 255 }, { 66, 138, 88, 255 }, u ), R * 0.03f,
                     { 0.0f, 0.0f, -a + ( i % 2 ? 0.5f : -0.3f ) } );
    }
    for ( int i = 0; i < 9; ++i )
    {
        const float a = 2.0f * Pi * ( i + 0.5f ) / 9.0f, r = R * ( 0.7f + 0.13f * ( i % 2 ) );
        s.ellipsoid( { std::sin( a ) * r, std::cos( a ) * r, R * 0.16f }, { R * 0.062f, R * 0.062f, R * 0.062f }, i % 3 == 2 ? Gold : Red, 0.0f );
    }
    for ( float sd : { -1.0f, 1.0f } )
    {
        s.ellipsoid( { sd * R * 0.2f, -R * 0.72f, R * 0.2f }, { R * 0.21f, R * 0.12f, R * 0.09f }, Red, R * 0.02f, { 0.0f, 0.0f, sd * 0.35f } );
        s.box( { sd * R * 0.13f, -R * 1.0f, R * 0.17f }, { R * 0.07f, R * 0.22f, R * 0.03f }, R * 0.02f, Red, R * 0.02f, { 0.0f, 0.0f, sd * 0.3f } );
    }
    s.ellipsoid( { 0.0f, -R * 0.74f, R * 0.24f }, { R * 0.08f, R * 0.08f, R * 0.08f }, scaleColor( Red, 0.85f ), R * 0.01f );
    s.build( soft, 48, at, yaw );
}

void xmasTreeOrnaments( MeshBuilder &balls, MeshBuilder &bulbs, std::vector<Vector3> &glow, int tiers )
{
    const Color ballC[4] = { Red, Gold, { 240, 236, 228, 255 }, { 72, 130, 190, 255 } };
    int         n = 0, b = 0;
    for ( int k = 0; k < tiers; ++k )
    {
        // Scenery's tier: a drooping rim of 16 points, long and short in turn; the lights follow it like a garland
        const float f = static_cast<float>( k ) / tiers, y0 = 0.13f + 0.7f * f, r = 0.25f * ( 1.0f - 0.8f * f );
        const int   points = k < tiers - 2 ? 16 : 8;
        for ( int i = 0; i < points; ++i )
        {
            const float a = 2.0f * Pi * i / points + 0.35f * k;
            const float out = r * ( i % 2 ? 0.83f : 0.93f ), y = y0 + ( i % 2 ? 0.02f : -0.008f );
            const float size = lerpf( 0.0075f, 0.0058f, f );
            const Vector3 p = { std::cos( a ) * out, y, std::sin( a ) * out };
            const Color   c = xmasBulb( n );
            blob( bulbs, p, { size, size * 1.3f, size }, c, c, 6, 4 );
            if ( i % 4 == k % 4 ) glow.push_back( p );
            ++n;
        }
        if ( k == tiers - 1 ) continue;
        const int hung = std::max( 3, 6 - k );
        for ( int i = 0; i < hung; ++i, ++b )
        {
            const float a = 2.0f * Pi * ( i + 0.5f * ( k % 2 ) ) / hung + 0.3f, out = r * 0.86f, size = lerpf( 0.0165f, 0.011f, f );
            blob( balls, { std::cos( a ) * out, y0 - 0.022f, std::sin( a ) * out }, { size, size, size }, ballC[b % 4], scaleColor( ballC[b % 4], 0.62f ), 8, 6 );
        }
    }
    // the star: five golden points, seen from every side as a little burst; it sits on the topmost tier's tip
    const Vector3 top = { 0.0f, coniferTip( tiers ) + 0.014f, 0.0f };
    for ( int side = 0; side < 2; ++side )
        for ( int i = 0; i < 5; ++i )
        {
            const float   a = 2.0f * Pi * i / 5.0f, w = 0.6283f;
            const Vector3 u = side ? Vector3{ 0, 0, 1 } : Vector3{ 1, 0, 0 }, n0 = side ? Vector3{ 1, 0, 0 } : Vector3{ 0, 0, 1 };
            auto          pt = [&]( float ang, float rad ) { return top + u * ( std::sin( ang ) * rad ) + Vector3{ 0.0f, std::cos( ang ) * rad, 0.0f }; };
            const Vector3 tip = pt( a, 0.04f ), l = pt( a - w, 0.017f ), rr = pt( a + w, 0.017f );
            for ( float sd : { -1.0f, 1.0f } )
            {
                const Vector3 mid = top + n0 * ( 0.008f * sd );
                cloth( balls, mid, l, tip, Gold );
                cloth( balls, mid, tip, rr, scaleColor( Gold, 0.86f ) );
            }
        }
    glow.push_back( top );
}

void xmasTrunkLights( MeshBuilder &thin, MeshBuilder &bulbs, std::vector<Vector3> *glow, Vector3 foot, float r0, float r1, float y0, float y1 )
{
    const float turns = std::max( 2.0f, ( y1 - y0 ) / 0.3f );
    const int   steps = static_cast<int>( turns * 10.0f );
    Vector3     last{};
    for ( int i = 0; i <= steps; ++i )
    {
        const float   t = static_cast<float>( i ) / steps, a = t * turns * 2.0f * Pi, rad = lerpf( r0, r1, t ) + 0.012f;
        const Vector3 p = foot + Vector3{ std::cos( a ) * rad, lerpf( y0, y1, t ), std::sin( a ) * rad };
        if ( i > 0 ) thin.tube( last, p, 0.01f, 4, Wire );
        if ( i % 3 == 1 ) bulbAt( bulbs, i % 6 == 1 ? glow : nullptr, p + Vector3{ std::cos( a ), 0.0f, std::sin( a ) } * 0.025f, 0.034f, i );
        last = p;
    }
}

}   // namespace evergreen
