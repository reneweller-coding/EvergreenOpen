/**
 * @file StickerArtMaster.cpp
 * @brief The stickers of the page "Master holes": each course's landmark in its own light (Master.h).
 * @author Rene Weller
 */
#include "MathUtil.h"
#include "StickerPen.h"

#include <cmath>

namespace evergreen
{

namespace
{

const Color Ink = { 52, 40, 34, 255 };        ///< dark openings
const Color White = { 252, 248, 238, 255 };   ///< plaster, marble
const Color Water = { 104, 176, 216, 255 };   ///< ponds, the sea
const Color Grass = { 122, 184, 92, 255 };    ///< lawns

/** @brief The ground: a disc's lower part below a height. */
void ground( const PenS &p, float y, Color c )
{
    const float r = 0.9f, a0 = std::asin( y / r );
    const int   n = 18;
    for ( int i = 0; i < n; ++i )
    {
        const float b0 = lerpf( a0, Pi - a0, static_cast<float>( i ) / n ),
                    b1 = lerpf( a0, Pi - a0, static_cast<float>( i + 1 ) / n );
        p.tri( 0.0f, y, std::cos( b0 ) * r, std::sin( b0 ) * r, std::cos( b1 ) * r, std::sin( b1 ) * r, c );
    }
}

/** @brief A small golf flag. */
void flag( const PenS &p, float x, float y, float h )
{
    p.line( x, y, x, y - h, 0.035f, White );
    p.tri( x, y - h, x + 0.2f, y - h + 0.09f, x, y - h + 0.18f, { 226, 60, 52, 255 } );
}

/** @brief A few glints on water. */
void glints( const PenS &p, float y )
{
    const Color c = { 220, 242, 252, 210 };
    p.line( -0.55f, y, -0.3f, y, 0.03f, c ), p.line( 0.05f, y + 0.1f, 0.36f, y + 0.1f, 0.03f, c ),
        p.line( -0.3f, y + 0.2f, -0.05f, y + 0.2f, 0.03f, c );
}

void temple( const PenS &p )
{
    ground( p, 0.42f, Water ), glints( p, 0.58f );
    p.ell( 0.0f, 0.42f, 0.66f, 0.1f, Grass );
    const Color shade = { 216, 208, 192, 255 }, dome = { 122, 178, 160, 255 };
    p.box( -0.46f, 0.32f, 0.92f, 0.08f, shade ), p.box( -0.4f, 0.26f, 0.8f, 0.07f, White );
    for ( int i = 0; i < 4; ++i )
        p.box( -0.36f + 0.205f * static_cast<float>( i ), -0.16f, 0.09f, 0.42f, i % 2 ? shade : White );
    for ( int i = 0; i < 12; ++i )
    {
        const float a = Pi + Pi * static_cast<float>( i ) / 12.0f, b = a + Pi / 12.0f;
        p.tri( 0.0f, -0.26f, std::cos( a ) * 0.4f, -0.26f + std::sin( a ) * 0.36f, std::cos( b ) * 0.4f,
               -0.26f + std::sin( b ) * 0.36f, i < 6 ? Color{ 150, 200, 182, 255 } : dome );
    }
    p.box( -0.46f, -0.27f, 0.92f, 0.11f, White );
    p.circ( 0.0f, -0.65f, 0.05f, { 232, 190, 90, 255 } );
}

void boathouse( const PenS &p )
{
    ground( p, 0.3f, Water ), glints( p, 0.56f );
    const Color red = { 188, 58, 46, 255 }, roof = { 78, 76, 82, 255 };
    for ( float x : { -0.38f, 0.0f, 0.38f } ) p.box( x - 0.03f, 0.28f, 0.06f, 0.16f, { 110, 78, 54, 255 } );
    p.box( -0.44f, -0.14f, 0.88f, 0.44f, red );
    p.tri( -0.44f, -0.14f, 0.44f, -0.14f, 0.0f, -0.56f, red );
    p.line( -0.56f, -0.05f, 0.0f, -0.6f, 0.09f, roof ), p.line( 0.56f, -0.05f, 0.0f, -0.6f, 0.09f, roof );
    p.box( -0.24f, -0.04f, 0.48f, 0.34f, White ), p.box( -0.19f, 0.01f, 0.38f, 0.29f, Ink );
    p.box( -0.09f, -0.34f, 0.18f, 0.18f, White ), p.box( -0.055f, -0.305f, 0.11f, 0.11f, { 120, 176, 214, 255 } );
    p.quad( 0.26f, 0.46f, 0.78f, 0.46f, 0.68f, 0.58f, 0.36f, 0.58f, { 240, 214, 160, 255 } );
}

void cutter( const PenS &p )
{
    ground( p, 0.36f, { 238, 216, 164, 255 } );
    p.box( -0.8f, 0.2f, 1.6f, 0.17f, Water );
    const Color mast = { 176, 124, 78, 255 };
    p.line( 0.02f, 0.2f, 0.02f, -0.68f, 0.045f, mast ), p.line( 0.02f, -0.02f, 0.4f, -0.36f, 0.035f, mast );
    p.line( 0.02f, -0.62f, 0.6f, 0.08f, 0.018f, Ink ), p.line( 0.02f, -0.62f, -0.56f, 0.12f, 0.018f, Ink );
    p.tri( 0.02f, -0.7f, 0.02f, -0.54f, -0.24f, -0.62f, { 226, 60, 52, 255 } );
    p.box( -0.4f, -0.14f, 0.3f, 0.3f, White ), p.box( -0.44f, -0.2f, 0.38f, 0.07f, { 196, 66, 52, 255 } ),
        p.box( -0.33f, -0.07f, 0.16f, 0.11f, { 120, 176, 214, 255 } );
    p.quad( -0.62f, 0.14f, 0.68f, 0.06f, 0.44f, 0.44f, -0.46f, 0.44f, { 50, 104, 158, 255 } );
    p.quad( -0.5f, 0.36f, 0.5f, 0.35f, 0.42f, 0.46f, -0.45f, 0.46f, { 186, 66, 52, 255 } );
    p.line( -0.62f, 0.13f, 0.68f, 0.05f, 0.055f, White );
}

void castle( const PenS &p )
{
    ground( p, 0.4f, { 206, 122, 52, 255 } );
    p.ell( 0.0f, 0.48f, 0.66f, 0.2f, { 226, 146, 62, 255 } );
    const Color stone = { 226, 212, 182, 255 }, shade = { 200, 186, 158, 255 }, roof = { 78, 98, 134, 255 };
    p.box( -0.2f, -0.44f, 0.28f, 0.82f, shade );
    for ( int i = 0; i < 3; ++i ) p.box( -0.2f + 0.105f * static_cast<float>( i ), -0.52f, 0.07f, 0.09f, shade );
    p.box( 0.06f, -0.08f, 0.3f, 0.46f, stone ), p.tri( 0.02f, -0.08f, 0.4f, -0.08f, 0.21f, -0.34f, roof );
    for ( float s : { -1.0f, 1.0f } )
    {
        p.box( s * 0.47f - 0.1f, -0.18f, 0.2f, 0.56f, stone );
        p.tri( s * 0.47f - 0.15f, -0.17f, s * 0.47f + 0.15f, -0.17f, s * 0.47f, -0.54f, roof );
        p.box( s * 0.47f - 0.03f, -0.06f, 0.06f, 0.12f, Ink );
    }
    p.box( -0.42f, 0.1f, 0.84f, 0.3f, stone );
    for ( int i = 0; i < 5; ++i ) p.box( -0.36f + 0.165f * static_cast<float>( i ), 0.03f, 0.08f, 0.08f, stone );
    p.box( -0.08f, 0.2f, 0.16f, 0.2f, Ink ), p.circ( 0.0f, 0.2f, 0.08f, Ink );
    p.box( -0.1f, -0.28f, 0.07f, 0.14f, Ink );
}

void chapel( const PenS &p )
{
    p.tri( -0.86f, 0.2f, -0.02f, 0.2f, -0.44f, -0.42f, { 168, 186, 206, 255 } ),
        p.tri( -0.56f, -0.24f, -0.32f, -0.24f, -0.44f, -0.42f, White );
    p.tri( 0.02f, 0.2f, 0.86f, 0.2f, 0.52f, -0.3f, { 150, 170, 194, 255 } );
    ground( p, 0.18f, Grass );
    const Color roof = { 140, 92, 66, 255 }, copper = { 104, 164, 142, 255 };
    p.box( -0.02f, 0.02f, 0.5f, 0.34f, White ),
        p.quad( -0.06f, 0.04f, 0.54f, 0.04f, 0.44f, -0.22f, 0.02f, -0.22f, roof );
    p.box( -0.26f, -0.26f, 0.28f, 0.62f, White );
    p.tri( -0.3f, -0.25f, 0.06f, -0.25f, -0.12f, -0.42f, copper ), p.circ( -0.12f, -0.42f, 0.13f, copper ),
        p.tri( -0.18f, -0.5f, -0.06f, -0.5f, -0.12f, -0.72f, copper );
    p.box( -0.17f, -0.16f, 0.1f, 0.14f, Ink ), p.box( -0.18f, 0.16f, 0.12f, 0.2f, { 134, 86, 54, 255 } );
    for ( float x : { 0.12f, 0.3f } ) p.box( x, 0.1f, 0.08f, 0.15f, { 120, 176, 214, 255 } );
    p.quad( -0.8f, 0.48f, 0.78f, 0.36f, 0.82f, 0.48f, -0.74f, 0.62f, Water ),
        p.line( -0.5f, 0.54f, -0.2f, 0.51f, 0.03f, White );
}

void bridge( const PenS &p )
{
    p.circ( -0.42f, -0.34f, 0.24f, { 250, 190, 208, 255 } ), p.circ( -0.2f, -0.42f, 0.2f, { 252, 208, 222, 255 } ),
        p.circ( -0.56f, -0.14f, 0.18f, { 246, 174, 198, 255 } );
    p.line( -0.44f, -0.1f, -0.42f, 0.22f, 0.06f, { 126, 88, 66, 255 } );
    ground( p, 0.2f, Water ), glints( p, 0.62f );
    const Color rail = { 226, 92, 78, 255 };
    p.arc( 0.0f, 0.92f, 0.86f, -Pi * 0.8f, -Pi * 0.2f, 0.09f, White );
    p.arc( 0.0f, 0.74f, 0.9f, -Pi * 0.79f, -Pi * 0.21f, 0.05f, rail );
    for ( int i = -3; i <= 3; ++i )
    {
        const float x = 0.21f * static_cast<float>( i );
        p.line( x, 0.92f - std::sqrt( 0.74f - x * x ), x, 0.74f - std::sqrt( 0.81f - x * x ), 0.035f, White );
    }
    // the swan under it
    p.ell( 0.06f, 0.5f, 0.2f, 0.1f, White ), p.arc( -0.17f, 0.38f, 0.09f, -Pi * 0.1f, -Pi * 1.05f, 0.05f, White ),
        p.line( -0.08f, 0.38f, -0.08f, 0.48f, 0.05f, White );
    p.tri( -0.29f, 0.36f, -0.24f, 0.34f, -0.35f, 0.42f, { 242, 132, 60, 255 } );
}

void windmill( const PenS &p, float time )
{
    ground( p, 0.38f, { 176, 122, 184, 255 } );
    for ( int i = 0; i < 7; ++i )
        p.circ( -0.6f + 0.2f * static_cast<float>( i ), 0.52f + 0.07f * static_cast<float>( i % 2 ), 0.06f,
                { 202, 146, 206, 255 } );
    p.quad( -0.2f, 0.16f, 0.2f, 0.16f, 0.24f, 0.44f, -0.24f, 0.44f, { 178, 88, 66, 255 } );
    p.quad( -0.13f, -0.24f, 0.13f, -0.24f, 0.2f, 0.16f, -0.2f, 0.16f, { 156, 130, 94, 255 } );
    p.ell( 0.0f, -0.25f, 0.16f, 0.11f, { 128, 104, 74, 255 } );
    p.box( -0.29f, 0.13f, 0.58f, 0.05f, White ), p.box( -0.055f, 0.26f, 0.11f, 0.18f, { 58, 98, 74, 255 } ),
        p.box( -0.04f, -0.06f, 0.08f, 0.1f, White );
    for ( int i = 0; i < 4; ++i )
    {
        const float a = 0.5f + 0.25f * time + static_cast<float>( i ) * Pi * 0.5f, c = std::cos( a ), s = std::sin( a );
        auto        q = [&]( float u, float v ) { return p.p( c * u - s * v, -0.25f + s * u + c * v ); };
        p.tri( q( 0.12f, 0.02f ), q( 0.56f, 0.02f ), q( 0.56f, 0.15f ), White ),
            p.tri( q( 0.12f, 0.02f ), q( 0.56f, 0.15f ), q( 0.12f, 0.15f ), White );
        p.line( 0.0f, -0.25f, c * 0.6f, -0.25f + s * 0.6f, 0.04f, { 110, 76, 52, 255 } );
    }
    p.circ( 0.0f, -0.25f, 0.05f, { 110, 76, 52, 255 } );
}

void tower( const PenS &p )
{
    ground( p, 0.02f, { 214, 178, 92, 255 } );
    const Color stone = { 226, 204, 162, 255 }, wall = { 168, 158, 142, 255 }, vine = { 116, 146, 58, 255 };
    for ( int i = 0; i < 3; ++i )
    {
        const float y = 0.18f + 0.2f * static_cast<float>( i ), w = std::sqrt( std::max( 0.0f, 0.79f - y * y ) );
        p.box( -w, y, 2.0f * w, 0.05f, wall );
        for ( float x = -w + 0.08f; x < w - 0.04f; x += 0.15f ) p.circ( x, y - 0.035f, 0.05f, vine );
    }
    p.box( -0.03f, -0.3f, 0.3f, 0.46f, stone ), p.box( -0.07f, -0.38f, 0.38f, 0.14f, White );
    for ( float x : { -0.02f, 0.09f, 0.2f } ) p.box( x, -0.34f, 0.07f, 0.08f, Ink );
    p.tri( -0.14f, -0.37f, 0.38f, -0.37f, 0.12f, -0.74f, { 196, 94, 64, 255 } );
    p.box( 0.07f, 0.02f, 0.1f, 0.14f, { 126, 80, 50, 255 } ), p.box( 0.09f, -0.16f, 0.06f, 0.09f, Ink );
    flag( p, -0.42f, 0.16f, 0.4f );
}

}   // namespace

Color masterStickerColor( int c )
{
    static const Color sky[8] = { { 206, 232, 250, 255 }, { 198, 222, 240, 255 }, { 190, 224, 246, 255 },
                                  { 252, 214, 168, 255 }, { 214, 234, 252, 255 }, { 236, 226, 246, 255 },
                                  { 232, 220, 246, 255 }, { 252, 232, 188, 255 } };
    return sky[static_cast<unsigned>( c ) % 8u];
}

void masterSticker( const PenS &p, int c, float time )
{
    switch ( c )
    {
    case 0: temple( p ); break;
    case 1: boathouse( p ); break;
    case 2: cutter( p ); break;
    case 3: castle( p ); break;
    case 4: chapel( p ); break;
    case 5: bridge( p ); break;
    case 6: windmill( p, time ); break;
    default: tower( p ); break;
    }
}

}   // namespace evergreen
