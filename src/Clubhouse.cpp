/**
 * @file Clubhouse.cpp
 * @brief The clubhouse terrace: its meshes (made on a worker), its site on the hole, its life, its drawing.
 *
 * The terrace's own frame: the floor under the camera is the origin, +z looks out over the course (at the pin), +x is
 * the LEFT as in the world (y up, right-handed). The house stands on the left, the railing in front and on the right.
 *
 * @author Rene Weller
 */
#include "Clubhouse.h"

#include "Audio.h"
#include "Characters.h"
#include "ClubhouseFeasts.h"
#include "ClubhouseXmas.h"
#include "Companion.h"
#include "FeastProps.h"
#include "Critters.h"
#include "CritterAlbum.h"
#include "Golfer.h"
#include "MeshBuilder.h"
#include "Renderer.h"
#include "TerraceDecor.h"
#include "Terrain.h"
#include "Ui.h"
#include "WeekCup.h"
#include "Xmas.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace evergreen
{

namespace
{

// The palette: honey timber, a red tile roof, cream trim, green shutters.
const Color WoodLight = { 214, 168, 116, 255 };
const Color WoodMid = { 190, 138, 90, 255 };
const Color WoodDark = { 138, 92, 60, 255 };
const Color Log1 = { 200, 146, 94, 255 };
const Color Log2 = { 182, 128, 82, 255 };
const Color Roof1 = { 184, 86, 66, 255 };
const Color Roof2 = { 160, 72, 58, 255 };
const Color Trim = { 246, 240, 226, 255 };
const Color Shutter = { 104, 152, 116, 255 };
const Color Stone = { 170, 160, 150, 255 };
const Color Glass = { 255, 178, 88, 255 };    ///< the windows lit (LitModeE::LAMP shades them as dark glass by day)
const Color Glow = { 255, 194, 110, 255 };    ///< the lanterns' glass and the string of lights
const Color Cork = { 206, 166, 114, 255 };
const Color Leaf = { 96, 150, 72, 255 };
const Color Gold = { 248, 200, 70, 255 };
const Color Silver = { 214, 220, 228, 255 };

constexpr float EyeY = 2.05f;   ///< the camera's height over the floor (m; a step up at the terrace's back)
constexpr int   CatParts = 5;   ///< body, head asleep, head awake, tail, tail tip
const Vector3   StageAt = { -0.4f, 0.0f, 1.7f };      ///< where the page "Begleiter" shows a companion (before the golfers)
const Vector3   StageEye = { -0.92f, 0.72f, -0.02f };  ///< ... and from where it looks at it
constexpr float StageYaw = Pi + 0.22f;                ///< ... its face to the camera

/** @brief The trophies' meshes. */
enum TrophyE : int
{
    T_GOLD = 0,    ///< a tournament's cup
    T_SILVER,      ///< a match's cup
    T_CHAMPION,    ///< the season's big cup
    T_PLAQUE,      ///< an event of the tour
    T_ROSETTE,     ///< the daily round
    T_MEDAL_BRONZE,   ///< a course's medal on its ribbon, bronze
    T_MEDAL_SILVER,   ///< ... silver
    T_MEDAL_GOLD,     ///< ... gold
    T_COUNT
};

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

/** @brief A box tilted about z (a roof's slope along x, the ridge along z). */
void slope( MeshBuilder &mb, Vector3 c, float ang, Vector3 half, Color col )
{
    const Vector3 x = { std::cos( ang ), std::sin( ang ), 0 }, y = { -std::sin( ang ), std::cos( ang ), 0 };
    mb.box( c, x * half.x, y * half.y, { 0, 0, half.z }, col );
}

/** @brief A triangle seen from both sides. */
void tri2( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Color col )
{
    mb.triangle( a, b, c, col );
    mb.triangle( a, c, b, col );
}

/** @brief A cup on a little plinth, standing on y = 0 (height about 0.3 m, scaled). */
void cup( MeshBuilder &mb, Color metal, float s )
{
    const Color dark = scaleColor( metal, 0.8f );
    mb.cube( { 0, 0.03f * s, 0 }, { 0.13f * s, 0.06f * s, 0.13f * s }, WoodDark );
    mb.frustum( { 0, 0.06f * s, 0 }, 0.03f * s, 0.05f * s, 0.035f * s, 10, dark, metal, true );
    mb.frustum( { 0, 0.09f * s, 0 }, 0.07f * s, 0.018f * s, 0.018f * s, 8, metal, metal, false );
    mb.frustum( { 0, 0.16f * s, 0 }, 0.13f * s, 0.035f * s, 0.085f * s, 14, dark, metal, true );
    mb.tube( { 0.08f * s, 0.27f * s, 0 }, { 0.13f * s, 0.22f * s, 0 }, 0.012f * s, 6, metal );
    mb.tube( { 0.13f * s, 0.22f * s, 0 }, { 0.07f * s, 0.18f * s, 0 }, 0.012f * s, 6, metal );
    mb.tube( { -0.08f * s, 0.27f * s, 0 }, { -0.13f * s, 0.22f * s, 0 }, 0.012f * s, 6, metal );
    mb.tube( { -0.13f * s, 0.22f * s, 0 }, { -0.07f * s, 0.18f * s, 0 }, 0.012f * s, 6, metal );
}

/** @brief A hat's crown and brim (the album's rewards), on y = 0. */
void hat( MeshBuilder &mb, Color crown, Color brim, float brimR, float h )
{
    mb.frustum( { 0, 0, 0 }, 0.015f, brimR, brimR, 14, brim, brim, true );
    blob( mb, { 0, 0.015f, 0 }, { 0.085f, h, 0.085f }, crown, scaleColor( crown, 0.85f ), 12, 6 );
}

/**
 * @brief The team's pennant: a rod on a cord, a cloth in two colours that comes to a point, two balls and a heart sewn on.
 *        It hangs from its nail (the origin) and faces -x.
 */
void teamPennant( MeshBuilder &mb )
{
    const Color cord = { 236, 214, 150, 255 }, cream = { 252, 244, 224, 255 }, red = { 224, 92, 84, 255 }, blue = { 84, 146, 212, 255 };
    // A flat shape, seen from -x: the left side is +z.
    const auto cloth = [&]( float x, float half, float top, float side, float tip, float middle, Color c )
    {
        const Vector3 m0 = { x, top, middle }, m1 = { x, tip, 0.0f }, a0 = { x, top, half }, a1 = { x, side, half };
        tri2( mb, m0, a0, a1, c );
        tri2( mb, m0, a1, m1, c );
    };
    blob( mb, { 0, 0, 0 }, { 0.014f, 0.014f, 0.014f }, Gold );
    for ( float s : { -1.0f, 1.0f } ) mb.tube( { 0, 0, 0 }, { 0, -0.1f, s * 0.17f }, 0.005f, 5, cord );
    mb.tube( { 0, -0.11f, -0.215f }, { 0, -0.11f, 0.215f }, 0.013f, 8, WoodDark );
    for ( float s : { -1.0f, 1.0f } )
    {
        blob( mb, { 0, -0.11f, s * 0.22f }, { 0.02f, 0.02f, 0.02f }, Gold );
        cloth( -0.012f, s * 0.19f, -0.1f, -0.42f, -0.68f, 0.0f, cream );
        cloth( -0.017f, s * 0.165f, -0.125f, -0.405f, -0.64f, 0.0f, s < 0.0f ? blue : red );
        blob( mb, { -0.02f, -0.36f, s * 0.066f }, { 0.012f, 0.05f, 0.05f }, WHITE, { 224, 228, 232, 255 }, 12, 8 );
        blob( mb, { -0.024f, -0.215f, s * 0.026f }, { 0.01f, 0.032f, 0.032f }, Gold, scaleColor( Gold, 0.9f ), 10, 6 );
    }
    tri2( mb, { -0.03f, -0.226f, 0.054f }, { -0.03f, -0.226f, -0.054f }, { -0.03f, -0.29f, 0.0f }, Gold );
    blob( mb, { -0.012f, -0.69f, 0 }, { 0.018f, 0.026f, 0.018f }, Gold );   // the tassel's knot
}

/** @brief The shelf's item for an album reward (small, about 0.2 m). */
void rewardItem( MeshBuilder &mb, int r )
{
    switch ( r )
    {
    case REWARD_EARHAT:
        hat( mb, { 206, 110, 60, 255 }, { 206, 110, 60, 255 }, 0.09f, 0.1f );
        for ( float s : { -1.0f, 1.0f } ) mb.frustum( { s * 0.05f, 0.08f, 0 }, 0.07f, 0.025f, 0.005f, 6, { 206, 110, 60, 255 }, { 120, 60, 30, 255 } );
        blob( mb, { 0, 0.13f, 0 }, { 0.03f, 0.03f, 0.03f }, { 250, 230, 200, 255 } );
        break;
    case REWARD_SOUWESTER: hat( mb, { 250, 210, 60, 255 }, { 236, 196, 50, 255 }, 0.13f, 0.08f ); break;
    case REWARD_SKIPPER:
        hat( mb, { 250, 250, 246, 255 }, { 40, 50, 70, 255 }, 0.0f, 0.07f );
        mb.cube( { 0, 0.02f, 0.08f }, { 0.12f, 0.012f, 0.06f }, { 40, 50, 70, 255 } );
        break;
    case REWARD_ACORNS:
        mb.cube( { 0, 0.04f, 0 }, { 0.2f, 0.08f, 0.15f }, { 150, 104, 60, 255 } );
        for ( int i = 0; i < 3; ++i ) blob( mb, { -0.06f + 0.06f * i, 0.085f, 0.0f }, { 0.018f, 0.022f, 0.018f }, { 120, 80, 40, 255 } );
        break;
    case REWARD_EDELWEISS:
        mb.frustum( { 0, 0, 0 }, 0.02f, 0.07f, 0.07f, 12, { 60, 110, 70, 255 }, { 60, 110, 70, 255 }, true );
        for ( int i = 0; i < 6; ++i )
            blob( mb, { std::cos( i * 1.047f ) * 0.035f, 0.03f, std::sin( i * 1.047f ) * 0.035f }, { 0.022f, 0.008f, 0.012f }, { 250, 250, 246, 255 } );
        blob( mb, { 0, 0.035f, 0 }, { 0.015f, 0.01f, 0.015f }, { 246, 210, 80, 255 } );
        break;
    case REWARD_BLOSSOM:
        mb.cube( { 0, 0.01f, 0 }, { 0.1f, 0.02f, 0.03f }, { 120, 90, 70, 255 } );
        for ( int i = 0; i < 5; ++i )
            blob( mb, { std::cos( i * 1.256f ) * 0.03f, 0.04f, std::sin( i * 1.256f ) * 0.03f }, { 0.022f, 0.01f, 0.022f }, { 252, 196, 214, 255 } );
        break;
    case REWARD_WOOLHAT:
        hat( mb, { 236, 232, 222, 255 }, { 236, 232, 222, 255 }, 0.09f, 0.1f );
        mb.tube( { 0.04f, 0.09f, 0.05f }, { 0.08f, 0.16f, 0.06f }, 0.008f, 5, { 160, 90, 160, 255 } );
        break;
    case REWARD_STRAWHAT:
        hat( mb, { 236, 206, 130, 255 }, { 226, 196, 120, 255 }, 0.14f, 0.07f );
        mb.frustum( { 0, 0.03f, 0 }, 0.025f, 0.087f, 0.085f, 12, { 96, 150, 72, 255 }, { 96, 150, 72, 255 } );
        break;
    case REWARD_GOLDEN_TRAIL:
        mb.frustum( { 0, 0, 0 }, 0.03f, 0.05f, 0.05f, 10, WoodDark, WoodDark, true );
        blob( mb, { 0, 0.085f, 0 }, { 0.055f, 0.055f, 0.055f }, Gold, scaleColor( Gold, 0.8f ), 12, 8 );
        break;
    case REWARD_GOLD_FRAME:
        mb.cube( { 0, 0.12f, 0 }, { 0.2f, 0.24f, 0.025f }, Gold );
        mb.cube( { 0, 0.12f, -0.006f }, { 0.15f, 0.19f, 0.025f }, { 120, 170, 210, 255 } );
        mb.cube( { 0, 0.08f, -0.008f }, { 0.15f, 0.08f, 0.025f }, { 110, 170, 90, 255 } );
        break;
    case REWARD_STICKER_FRAME:
        mb.cube( { 0, 0.11f, 0 }, { 0.2f, 0.22f, 0.02f }, { 236, 120, 150, 255 } );
        for ( int i = 0; i < 4; ++i )
            mb.frustum( { -0.06f + 0.04f * i, 0.06f + 0.035f * ( i % 2 ) + 0.05f * ( i / 2 ), -0.012f }, 0.004f, 0.025f, 0.025f, 10,
                        i % 2 ? Color{ 120, 190, 240, 255 } : Color{ 250, 220, 90, 255 }, WHITE, true );
        break;
    case REWARD_BUNTING:
        for ( int i = 0; i < 3; ++i )
            mb.cube( { -0.06f + 0.06f * i, 0.06f, 0 }, { 0.05f, 0.12f, 0.01f }, i == 0 ? Color{ 220, 80, 80, 255 } : i == 1 ? Color{ 90, 150, 220, 255 } : Color{ 246, 200, 80, 255 } );
        break;
    case REWARD_WEATHERVANE:
        mb.tube( { 0, 0, 0 }, { 0, 0.2f, 0 }, 0.008f, 5, { 90, 90, 96, 255 } );
        mb.cube( { 0, 0.2f, 0 }, { 0.16f, 0.06f, 0.012f }, { 190, 110, 70, 255 } );
        break;
    case REWARD_SNOW_GLOBE:
        // a wooden foot, the snowy ground, a little fir and house, a few flakes, and the glass hinted by a ring of glints
        mb.frustum( { 0, 0, 0 }, 0.05f, 0.1f, 0.085f, 14, WoodDark, scaleColor( WoodDark, 1.2f ), true );
        blob( mb, { 0, 0.055f, 0 }, { 0.085f, 0.03f, 0.085f }, { 250, 252, 255, 255 }, { 220, 230, 244, 255 }, 12, 5 );
        mb.cube( { 0.025f, 0.1f, 0 }, { 0.05f, 0.05f, 0.05f }, { 190, 90, 70, 255 } );
        mb.frustum( { 0.025f, 0.122f, 0 }, 0.035f, 0.045f, 0.004f, 4, { 250, 252, 255, 255 }, WHITE );
        for ( int i = 0; i < 2; ++i ) mb.frustum( { -0.035f, 0.075f + 0.035f * i, 0.0f }, 0.055f, 0.032f - 0.01f * i, 0.002f, 8, { 70, 130, 84, 255 }, { 110, 164, 116, 255 } );
        for ( int i = 0; i < 9; ++i )
            blob( mb, { std::cos( i * 2.4f ) * 0.055f, 0.1f + 0.011f * i, std::sin( i * 2.4f ) * 0.055f }, { 0.006f, 0.006f, 0.006f }, WHITE );
        for ( int i = 0; i < 6; ++i )
        {
            const float a0 = 0.5f + 0.33f * i, a1 = a0 + 0.33f;   // the glass's edge, seen from the front
            mb.tube( { std::cos( a0 ) * 0.095f, 0.13f + std::sin( a0 ) * 0.095f, 0 }, { std::cos( a1 ) * 0.095f, 0.13f + std::sin( a1 ) * 0.095f, 0 }, 0.004f, 5, { 226, 240, 250, 255 } );
        }
        break;
    case REWARD_TEAM_PENNANT: teamPennant( mb ); break;
    case REWARD_FEAST_BASKET:
    {
        // a small wicker basket: a painted egg, a four-leaf clover, a glowing lantern on a stick
        mb.frustum( { 0, 0, 0 }, 0.075f, 0.062f, 0.085f, 16, { 164, 112, 62, 255 }, { 206, 154, 92, 255 }, false );
        mb.frustum( { 0, 0.07f, 0 }, 0.014f, 0.09f, 0.09f, 16, { 176, 124, 70, 255 }, { 214, 164, 100, 255 }, true );
        blob( mb, { 0, 0.082f, 0 }, { 0.078f, 0.012f, 0.078f }, { 122, 178, 78, 255 }, { 96, 150, 62, 255 }, 12, 5 );
        feastEgg( mb, { -0.034f, 0.078f, -0.02f }, 0.5f, 0.085f, 0 );
        feastEgg( mb, { -0.008f, 0.078f, 0.034f }, 1.7f, 0.075f, 1 );
        for ( int i = 0; i < 4; ++i )
            blob( mb, { 0.012f + std::sin( 0.785f + 1.571f * i ) * 0.02f, 0.158f + std::cos( 0.785f + 1.571f * i ) * 0.02f, -0.034f }, { 0.017f, 0.017f, 0.005f }, { 66, 164, 74, 255 } );
        mb.tube( { 0.012f, 0.08f, -0.034f }, { 0.012f, 0.15f, -0.034f }, 0.0035f, 5, { 52, 136, 62, 255 } );
        mb.tube( { 0.046f, 0.07f, 0.0f }, { 0.066f, 0.225f, 0.0f }, 0.004f, 5, WoodDark );
        blob( mb, { 0.07f, 0.185f, 0.0f }, { 0.03f, 0.029f, 0.03f }, { 255, 186, 80, 255 }, { 242, 126, 50, 255 }, 12, 8 );
        mb.frustum( { 0.07f, 0.21f, 0.0f }, 0.008f, 0.014f, 0.012f, 8, WoodDark, WoodDark, true );
        break;
    }
    case REWARD_ANGLER_HAT:
        hat( mb, { 150, 146, 96, 255 }, { 134, 130, 84, 255 }, 0.135f, 0.095f );
        mb.frustum( { 0, 0.018f, 0 }, 0.022f, 0.089f, 0.087f, 14, { 96, 66, 44, 255 }, { 96, 66, 44, 255 } );
        blob( mb, { 0.03f, 0.03f, -0.088f }, { 0.012f, 0.012f, 0.010f }, { 226, 66, 52, 255 } );
        blob( mb, { -0.02f, 0.03f, -0.090f }, { 0.012f, 0.012f, 0.010f }, { 70, 150, 200, 255 } );
        mb.tube( { 0.075f, 0.03f, -0.05f }, { 0.11f, 0.15f, -0.02f }, 0.012f, 5, { 232, 226, 210, 255 } );
        break;
    case REWARD_MASTER_PLATE:
    {
        // a round golden plate leaning on a dark wooden shield: a flag on a green, a laurel branch on either side
        const float lean = 0.16f;
        auto        at = [&]( float x, float y, float out ) { return Vector3{ x, 0.012f + y * std::cos( lean ) + out * std::sin( lean ), y * std::sin( lean ) - out * std::cos( lean ) }; };
        auto        disc = [&]( float r, float out, Color c, Color rim )
        {
            const int     n = 24;
            const Vector3 back = at( 0, 0, -0.012f ) - at( 0, 0, 0 ), m = at( 0, 0.12f, out );
            for ( int i = 0; i < n; ++i )
            {
                const float   a0 = 2.0f * Pi * static_cast<float>( i ) / static_cast<float>( n ), a1 = 2.0f * Pi * static_cast<float>( i + 1 ) / static_cast<float>( n );
                const Vector3 p = at( std::cos( a0 ) * r, 0.12f + std::sin( a0 ) * r, out ), q = at( std::cos( a1 ) * r, 0.12f + std::sin( a1 ) * r, out );
                tri2( mb, m, p, q, c );
                tri2( mb, p, q, q + back, rim );
                tri2( mb, p, q + back, p + back, rim );
            }
        };
        disc( 0.118f, 0.012f, WoodDark, scaleColor( WoodDark, 0.8f ) );
        disc( 0.094f, 0.020f, scaleColor( Gold, 0.82f ), scaleColor( Gold, 0.7f ) );
        disc( 0.082f, 0.024f, Gold, Gold );
        mb.tube( at( -0.008f, 0.075f, 0.028f ), at( -0.008f, 0.17f, 0.028f ), 0.004f, 5, { 255, 246, 214, 255 } );
        tri2( mb, at( -0.006f, 0.17f, 0.029f ), at( -0.006f, 0.132f, 0.029f ), at( 0.036f, 0.151f, 0.029f ), { 206, 58, 48, 255 } );
        blob( mb, at( 0.0f, 0.074f, 0.026f ), { 0.040f, 0.010f, 0.006f }, { 116, 166, 78, 255 } );
        for ( float sd : { -1.0f, 1.0f } )
        {
            for ( int i = 0; i < 6; ++i )
            {
                const float a = -1.1f + 0.36f * static_cast<float>( i );
                blob( mb, at( sd * std::cos( a ) * 0.064f, 0.12f + std::sin( a ) * 0.064f, 0.026f ), { 0.008f, 0.012f, 0.004f }, { 255, 236, 164, 255 } );
            }
            mb.cube( { sd * 0.05f, 0.012f, -0.012f }, { 0.024f, 0.024f, 0.07f }, WoodDark );
        }
        break;
    }
    case REWARD_TOUR_SCARF:
    {
        // the tour's scarf, folded: three striped layers, the end hanging over the board with its fringe
        const Color green = { 40, 118, 84, 255 }, gold = { 250, 206, 92, 255 };
        for ( int row = 0; row < 3; ++row )
            for ( int i = 0; i < 6; ++i )
                blob( mb, { -0.075f + 0.030f * static_cast<float>( i ), 0.020f + 0.032f * static_cast<float>( row ), 0.0f }, { 0.018f, 0.018f, 0.066f }, ( i + row ) % 3 == 2 ? gold : green, 10, 6 );
        for ( int i = 0; i < 4; ++i )
            mb.cube( { 0.0f, 0.075f - 0.030f * static_cast<float>( i ), -0.070f }, { 0.060f, 0.030f, 0.014f }, i % 2 ? gold : green );
        for ( int i = 0; i < 5; ++i )
            mb.tube( { -0.024f + 0.012f * static_cast<float>( i ), -0.028f, -0.070f }, { -0.024f + 0.012f * static_cast<float>( i ), -0.052f, -0.070f }, 0.004f, 4, gold );
        break;
    }
    default: blob( mb, { 0, 0.05f, 0 }, { 0.05f, 0.05f, 0.05f }, Gold ); break;
    }
}

}   // namespace

/** @brief The meshes and the places on the terrace. */
struct Clubhouse::PartsS
{
    Mesh    m_static{};             ///< the house, the terrace, the furniture
    Mesh    m_lamp{};               ///< the windows (dark glass by day, glowing at dusk)
    Mesh    m_bulbs{};              ///< the lanterns and the string of lights (pale by day, lit in the evening)
    Mesh    m_mound[4]{};           ///< the grassy knoll the terrace stands on, by season
    Mesh    m_flowers[4]{};         ///< the flower boxes' flowers, by season
    Mesh    m_snow{};               ///< winter: snow on the roof, the rails, the boxes
    Mesh    m_autumn{};             ///< autumn: pumpkins, fallen leaves
    Mesh    m_trophy[T_COUNT]{};    ///< the cups, the plaque, the rosette
    Mesh    m_reward[REWARD_COUNT]{};   ///< the album rewards' little things
    Mesh    m_bunting{};            ///< REWARD_BUNTING: the flags along the veranda
    mutable ClubhouseXmas m_xmas;   ///< Christmas time's things (made when first drawn)
    mutable TerraceDecor m_terrace; ///< the player's furniture, plants, lamps and beds
    mutable ClubhouseFeasts m_feasts;   ///< the other feasts' things (made when first drawn)
    Mesh    m_vanePole{};           ///< REWARD_WEATHERVANE: its post
    Mesh    m_vane{};               ///< ... the cockerel (turning)
    Mesh    m_cat[CatParts]{};      ///< the cat
    Mesh    m_sparrowBody{}, m_sparrowHead{};
    Vector3 m_golferAt[3];          ///< the figures' places
    Vector3 m_perch[5];             ///< the sparrows' places
    Vector3 m_chimney{};            ///< the chimney's top
    Vector3 m_board[4];             ///< the notice board's cork: top left, top right, bottom right, bottom left (as seen)
    Vector3 m_shelf[2];             ///< the trophy shelf's boards: the first slot of each (the others along +z)
    Vector3 m_cat0{};               ///< where the cat lies
    Vector3 m_vaneAt{};             ///< the weathervane's top

    /** @brief Makes everything (on a worker: the meshes wait for their upload). */
    void build();
    /** @brief Uploads what the worker made (main thread). */
    void upload();
    /** @brief Frees the meshes. */
    void release();
};

void Clubhouse::PartsS::build()
{
    MeshBuilder st, lamp, bulbs;
    auto        hash = []( int i ) { return static_cast<float>( ( static_cast<unsigned>( i ) * 2654435761u ) >> 8 & 1023u ) / 1023.0f; };

    // The floor: planks across, a fascia in front.
    int k = 0;
    for ( float z = -7.0f; z < 7.7f; z += 0.26f, ++k )
        st.cube( { -2.5f, -0.06f, z + 0.12f }, { 13.4f, 0.12f, 0.24f }, mixColor( WoodLight, WoodMid, 0.25f + 0.5f * hash( k ) ) );
    st.cube( { -2.5f, -0.3f, 7.74f }, { 13.6f, 0.5f, 0.08f }, WoodDark );
    st.cube( { -9.24f, -0.3f, 0.35f }, { 0.08f, 0.5f, 14.8f }, WoodDark );
    // The railing: in front and on the right, posts, rails and balusters.
    auto railing = [&]( Vector3 a, Vector3 b )
    {
        const Vector3 d = b - a;
        const float   len = Vector3Length( d );
        const float   yaw = std::atan2( d.x, d.z );
        const Vector3 dir = d / len;
        for ( float t = 0.0f; t <= len + 0.01f; t += len / std::max( 1.0f, std::round( len / 1.6f ) ) )
            st.cube( a + dir * t + Vector3{ 0, 0.53f, 0 }, { 0.13f, 1.06f, 0.13f }, WoodDark );
        for ( float y : { 1.0f, 0.14f } ) obox( st, ( a + b ) * 0.5f + Vector3{ 0, y, 0 }, yaw, { 0.08f, 0.035f, len * 0.5f }, y > 0.5f ? WoodMid : WoodDark );
        for ( float t = 0.11f; t < len; t += 0.22f ) obox( st, a + dir * t + Vector3{ 0, 0.57f, 0 }, yaw, { 0.022f, 0.42f, 0.022f }, WoodLight );
    };
    railing( { 3.9f, 0, 7.55f }, { -9.05f, 0, 7.55f } );
    railing( { -9.05f, 0, 7.55f }, { -9.05f, 0, -7.0f } );

    // The house: a log wall to the terrace, a body behind it, a tiled gable roof, a chimney.
    const float wallX = 4.2f, wallH = 2.7f, z0 = -8.0f, z1 = 9.2f, back = 10.4f;
    st.cube( { ( wallX + back ) * 0.5f, wallH * 0.5f, ( z0 + z1 ) * 0.5f }, { back - wallX, wallH, z1 - z0 }, Log2 );
    k = 0;
    for ( float y = 0.0f; y < wallH - 0.01f; y += 0.27f, ++k ) st.cube( { wallX - 0.02f, y + 0.135f, ( z0 + z1 ) * 0.5f }, { 0.16f, 0.25f, z1 - z0 + 0.2f }, k % 2 ? Log1 : Log2 );
    for ( float z : { z0 - 0.05f, z1 + 0.05f } ) st.cube( { wallX - 0.05f, wallH * 0.5f, z }, { 0.26f, wallH, 0.26f }, WoodDark );
    {
        const float ridgeX = ( wallX + back ) * 0.5f, ridgeY = wallH + 1.9f, eave = 0.55f;
        const float run = ridgeX - wallX + eave, rise = ridgeY - ( wallH - 0.25f );
        const float ang = std::atan2( rise, run ), len = std::hypot( run, rise );
        for ( int side = 0; side < 2; ++side )
        {
            const float sgn = side == 0 ? 1.0f : -1.0f;
            const float cx = side == 0 ? wallX - eave + run * 0.5f : back + eave - run * 0.5f;
            slope( st, { cx, wallH - 0.25f + rise * 0.5f, ( z0 + z1 ) * 0.5f }, sgn * ang, { len * 0.5f, 0.06f, ( z1 - z0 ) * 0.5f + 0.5f }, Roof2 );
            // The tiles: rows a little proud of the roof.
            for ( int row = 0; row < 7; ++row )
            {
                const float f = ( row + 0.5f ) / 7.0f;
                const float x = side == 0 ? wallX - eave + run * f : back + eave - run * f;
                const float y = wallH - 0.25f + rise * f + 0.07f;
                slope( st, { x, y, ( z0 + z1 ) * 0.5f }, sgn * ang, { len / 14.0f, 0.035f, ( z1 - z0 ) * 0.5f + 0.5f }, row % 2 ? Roof1 : mixColor( Roof1, Roof2, 0.5f ) );
            }
        }
        st.cube( { ridgeX, ridgeY + 0.04f, ( z0 + z1 ) * 0.5f }, { 0.3f, 0.16f, z1 - z0 + 1.1f }, Roof2 );
        for ( float z : { z0, z1 } )   // the gables
        {
            tri2( st, { wallX, wallH, z }, { back, wallH, z }, { ridgeX, ridgeY, z }, Log1 );
            st.cube( { ridgeX, ridgeY - 0.5f, z + ( z > 0 ? 0.03f : -0.03f ) }, { 0.5f, 0.5f, 0.06f }, Trim );   // a round window's frame
        }
        m_chimney = { 5.6f, ridgeY + 0.75f, 8.3f };
        st.cube( { 5.6f, wallH + 1.45f, 8.3f }, { 0.62f, 2.9f, 0.62f }, Stone );
        st.cube( { 5.6f, ridgeY + 0.72f, 8.3f }, { 0.76f, 0.12f, 0.76f }, scaleColor( Stone, 0.85f ) );
        for ( int i = 0; i < 6; ++i ) st.cube( { 5.28f, wallH + 0.5f + 0.42f * i, 8.3f + ( i % 2 ? 0.12f : -0.12f ) }, { 0.04f, 0.16f, 0.3f }, scaleColor( Stone, 0.9f ) );
        m_vaneAt = { ridgeX, ridgeY + 0.12f, 2.0f };
    }
    // The windows (glass glows at dusk), a shutter each side, a flower box under; the door with its lantern.
    auto window = [&]( float z )
    {
        st.cube( { wallX - 0.12f, 1.55f, z }, { 0.1f, 1.16f, 1.1f }, Trim );
        lamp.cube( { wallX - 0.18f, 1.55f, z }, { 0.04f, 0.96f, 0.9f }, Glass );
        st.cube( { wallX - 0.21f, 1.55f, z }, { 0.04f, 0.96f, 0.06f }, Trim );
        st.cube( { wallX - 0.21f, 1.55f, z }, { 0.04f, 0.06f, 0.9f }, Trim );
        for ( float s : { -1.0f, 1.0f } ) st.cube( { wallX - 0.13f, 1.55f, z + s * 0.8f }, { 0.06f, 1.1f, 0.44f }, Shutter );
        st.cube( { wallX - 0.24f, 0.88f, z }, { 0.26f, 0.2f, 1.0f }, WoodMid );
    };
    for ( float z : { -4.6f, 0.9f, 3.9f } ) window( z );
    st.cube( { wallX - 0.1f, 1.08f, -1.9f }, { 0.12f, 2.2f, 1.2f }, Trim );
    st.cube( { wallX - 0.16f, 1.02f, -1.9f }, { 0.06f, 2.04f, 1.0f }, WoodDark );
    lamp.cube( { wallX - 0.2f, 1.6f, -1.9f }, { 0.03f, 0.4f, 0.5f }, Glass );
    st.cube( { wallX - 0.2f, 1.0f, -2.25f }, { 0.08f, 0.08f, 0.08f }, Gold );
    st.cube( { wallX - 0.3f, 2.0f, -0.95f }, { 0.12f, 0.06f, 0.06f }, WoodDark );
    bulbs.cube( { wallX - 0.38f, 1.85f, -0.95f }, { 0.16f, 0.24f, 0.16f }, Glow );
    st.cube( { wallX - 0.38f, 2.0f, -0.95f }, { 0.2f, 0.04f, 0.2f }, { 60, 60, 66, 255 } );
    st.cube( { wallX - 0.75f, 0.02f, -1.9f }, { 0.7f, 0.04f, 1.1f }, { 170, 90, 70, 255 } );   // the doormat

    // The veranda: a lean-to roof on posts along the house, a beam, a string of lights.
    {
        const float vx = 2.3f, vz0 = z0, vz1 = 4.7f, hi = wallH, lo = 2.42f;
        const float run = wallX - vx + 0.25f, ang = std::atan2( hi - lo, run ), len = std::hypot( run, hi - lo );
        slope( st, { ( wallX + vx - 0.25f ) * 0.5f, ( hi + lo ) * 0.5f + 0.06f, ( vz0 + vz1 ) * 0.5f }, ang, { len * 0.5f, 0.05f, ( vz1 - vz0 ) * 0.5f + 0.2f }, Roof1 );
        st.cube( { vx, lo - 0.06f, ( vz0 + vz1 ) * 0.5f }, { 0.16f, 0.16f, vz1 - vz0 + 0.3f }, WoodDark );
        for ( float z : { -5.0f, -1.0f, 2.2f, 4.6f } ) st.cube( { vx, lo * 0.5f, z }, { 0.12f, lo, 0.12f }, WoodMid );
        for ( int i = 0; i <= 24; ++i )
        {
            const float   t = i / 24.0f, z = vz0 + 0.4f + ( vz1 - vz0 - 0.5f ) * t;
            const float   sag = 0.18f * std::sin( std::fmod( t * 6.0f, 1.0f ) * Pi );
            const Vector3 p = { vx - 0.02f, lo - 0.2f - sag, z };
            blob( bulbs, p, { 0.035f, 0.045f, 0.035f }, i % 3 == 0 ? Color{ 255, 236, 170, 255 } : i % 3 == 1 ? Color{ 255, 200, 150, 255 } : Color{ 250, 240, 210, 255 }, 6, 4 );
            if ( i < 24 )
            {
                const float t2 = ( i + 1 ) / 24.0f, sag2 = 0.18f * std::sin( std::fmod( t2 * 6.0f, 1.0f ) * Pi );
                st.tube( { vx - 0.02f, lo - 0.15f - sag, z }, { vx - 0.02f, lo - 0.15f - sag2, vz0 + 0.4f + ( vz1 - vz0 - 0.5f ) * t2 }, 0.008f, 4, { 60, 60, 60, 255 } );
            }
        }
    }

    // The notice board: two posts, a framed cork with notes and photos pinned on, a little roof.
    {
        const Vector3 at = { 2.25f, 0.0f, 6.7f };
        const Vector3 n = Vector3Normalize( { -1.3f - at.x, 0.0f, -2.6f - at.z } );   // towards the camera
        const Vector3 u = Vector3CrossProduct( { 0, 1, 0 }, n );                         // the camera's right
        const float   yaw = std::atan2( n.x, n.z );
        const float by = 1.66f;   // the board's middle (over the figures' heads, as the camera sees it)
        for ( float s : { -0.78f, 0.78f } ) obox( st, at + u * s + Vector3{ 0, 1.2f, 0 }, yaw, { 0.06f, 1.2f, 0.06f }, WoodDark );
        obox( st, at + Vector3{ 0, by, 0 }, yaw, { 0.8f, 0.56f, 0.05f }, WoodMid );
        obox( st, at + n * 0.03f + Vector3{ 0, by, 0 }, yaw, { 0.7f, 0.47f, 0.03f }, Cork );
        const Color notes[5] = { { 255, 244, 170, 255 }, { 200, 228, 250, 255 }, { 214, 240, 200, 255 }, { 252, 252, 246, 255 }, { 252, 252, 246, 255 } };
        const Vector2 spots[5] = { { -0.45f, 0.2f }, { -0.08f, 0.22f }, { 0.3f, 0.18f }, { -0.3f, -0.2f }, { 0.22f, -0.2f } };
        for ( int i = 0; i < 5; ++i )
            obox( st, at + n * 0.065f + u * spots[i].x + Vector3{ 0, by + spots[i].y, 0 }, yaw, { 0.15f, i < 3 ? 0.12f : 0.15f, 0.005f }, notes[i] );
        obox( st, at + Vector3{ 0, by + 0.61f, 0 }, yaw, { 0.9f, 0.04f, 0.2f }, Roof1 );
        obox( st, at + Vector3{ 0, by + 0.67f, -0.02f }, yaw, { 0.86f, 0.03f, 0.12f }, Roof2 );
        const float hw = 0.7f, hh = 0.47f;
        const Vector3 face = at + n * 0.07f + Vector3{ 0, by, 0 };
        m_board[0] = face - u * hw + Vector3{ 0, hh, 0 };
        m_board[1] = face + u * hw + Vector3{ 0, hh, 0 };
        m_board[2] = face + u * hw - Vector3{ 0, hh, 0 };
        m_board[3] = face - u * hw - Vector3{ 0, hh, 0 };
    }
    // The trophy shelf on the house's wall: two boards on brackets.
    {
        const float sz0 = 6.0f, sz1 = 8.6f;
        for ( int b = 0; b < 2; ++b )
        {
            const float y = 1.12f + 0.52f * b;
            st.cube( { wallX - 0.2f, y, ( sz0 + sz1 ) * 0.5f }, { 0.34f, 0.05f, sz1 - sz0 }, WoodDark );
            for ( float z : { sz0 + 0.2f, sz1 - 0.2f } ) st.cube( { wallX - 0.12f, y - 0.1f, z }, { 0.18f, 0.16f, 0.04f }, WoodDark );
            m_shelf[b] = { wallX - 0.2f, y + 0.025f, sz0 + 0.22f };
        }
    }
    // A bench along the wall under the shelf (the cat's), a table with a cloth. (The bench at the railing, the teapot, the
    // pots with bushes and one of the flower boxes are the player's to place: Terrace.h, TerraceItems.cpp.)
    auto bench = [&]( Vector3 at, float yaw, float len )
    {
        obox( st, at + Vector3{ 0, 0.44f, 0 }, yaw, { len * 0.5f, 0.04f, 0.22f }, WoodLight );
        obox( st, at + turnY( { 0, 0.82f, -0.2f }, yaw ), yaw, { len * 0.5f, 0.12f, 0.03f }, WoodLight );
        for ( float s : { -1.0f, 1.0f } )
        {
            obox( st, at + turnY( { s * ( len * 0.5f - 0.12f ), 0.21f, 0 }, yaw ), yaw, { 0.04f, 0.21f, 0.2f }, WoodDark );
            obox( st, at + turnY( { s * ( len * 0.5f - 0.12f ), 0.62f, -0.2f }, yaw ), yaw, { 0.035f, 0.2f, 0.03f }, WoodDark );
        }
    };
    bench( { 3.72f, 0.0f, 5.0f }, -Pi * 0.5f, 1.8f );
    m_cat0 = { 3.66f, 0.48f, 5.3f };
    {
        const Vector3 t = { -3.9f, 0.0f, 5.9f };
        st.frustum( t, 0.7f, 0.06f, 0.06f, 8, WoodDark, WoodDark );
        st.frustum( t, 0.04f, 0.3f, 0.3f, 10, WoodDark, WoodDark, true );
        st.frustum( t + Vector3{ 0, 0.68f, 0 }, 0.06f, 0.56f, 0.56f, 16, { 236, 236, 232, 255 }, { 236, 236, 232, 255 }, true );
        for ( int i = 0; i < 8; ++i )
            st.frustum( t + Vector3{ std::cos( i * 0.785f ) * 0.3f, 0.741f, std::sin( i * 0.785f ) * 0.3f }, 0.002f, 0.1f, 0.1f, 8, { 220, 90, 90, 255 }, { 220, 90, 90, 255 }, true );
        for ( float a : { 0.7f, 3.6f } )   // two chairs
        {
            const Vector3 c = t + Vector3{ std::cos( a ) * 0.9f, 0, std::sin( a ) * 0.9f };
            const float   yaw = std::atan2( t.x - c.x, t.z - c.z );
            obox( st, c + Vector3{ 0, 0.44f, 0 }, yaw, { 0.22f, 0.035f, 0.22f }, WoodLight );
            obox( st, c + turnY( { 0, 0.75f, -0.2f }, yaw ), yaw, { 0.22f, 0.28f, 0.03f }, WoodLight );
            for ( float sx : { -0.18f, 0.18f } )
                for ( float sz : { -0.18f, 0.18f } ) obox( st, c + turnY( { sx, 0.22f, sz }, yaw ), yaw, { 0.025f, 0.22f, 0.025f }, WoodDark );
        }
    }
    // A lamp post at the railing's corner (the bunting's other end), the bird house.
    {
        const Vector3 lp = { -6.0f, 0.0f, 7.55f };
        st.frustum( lp, 2.5f, 0.06f, 0.045f, 8, { 70, 74, 80, 255 }, { 70, 74, 80, 255 } );
        st.cube( lp + Vector3{ 0, 2.55f, 0 }, { 0.26f, 0.05f, 0.26f }, { 70, 74, 80, 255 } );
        bulbs.cube( lp + Vector3{ 0, 2.38f, 0 }, { 0.2f, 0.3f, 0.2f }, Glow );
        st.frustum( lp + Vector3{ 0, 2.58f, 0 }, 0.14f, 0.16f, 0.02f, 4, { 70, 74, 80, 255 }, { 70, 74, 80, 255 } );
    }
    {
        const Vector3 bp = { 0.35f, 0.0f, 7.82f };
        st.cube( bp + Vector3{ 0, 1.0f, 0 }, { 0.07f, 2.0f, 0.07f }, WoodDark );
        st.cube( bp + Vector3{ 0, 2.17f, 0 }, { 0.3f, 0.34f, 0.28f }, { 120, 170, 200, 255 } );
        for ( float s : { -1.0f, 1.0f } ) slope( st, bp + Vector3{ s * 0.1f, 2.42f, 0 }, -s * 0.6f, { 0.2f, 0.025f, 0.19f }, Roof1 );
        st.frustum( bp + Vector3{ 0, 2.2f, -0.143f }, 0.0f, 0.05f, 0.05f, 10, { 40, 34, 30, 255 }, { 40, 34, 30, 255 }, false );
        st.cube( bp + Vector3{ 0, 2.2f, -0.145f }, { 0.08f, 0.08f, 0.004f }, { 40, 34, 30, 255 } );
        st.tube( bp + Vector3{ 0, 2.06f, -0.14f }, bp + Vector3{ 0, 2.06f, -0.26f }, 0.01f, 5, WoodDark );
        m_perch[0] = bp + Vector3{ 0, 2.07f, -0.25f };
        m_perch[1] = bp + Vector3{ 0.0f, 2.55f, 0.0f };
        m_perch[2] = { 1.2f, 1.035f, 7.55f };
        m_perch[3] = { -0.6f, 1.035f, 7.55f };
        m_perch[4] = { -1.6f, 1.035f, 7.55f };
    }
    m_golferAt[0] = { 0.0f, 0.0f, 4.2f };
    m_golferAt[1] = { -1.2f, 0.0f, 5.4f };
    m_golferAt[2] = { -2.3f, 0.0f, 4.0f };

    // Flower boxes on the front rail and under the windows, the flowers by season.
    std::vector<Vector3> boxes = { { 2.7f, 1.03f, 7.55f }, { -2.2f, 1.03f, 7.55f }, { -4.6f, 1.03f, 7.55f } };
    constexpr size_t     Placed = 1;   // this one is the player's to place (TerracePlaceE::RAILTOP)
    for ( size_t bi = 0; bi < boxes.size(); ++bi )
        if ( bi != Placed ) st.cube( boxes[bi] + Vector3{ 0, 0.1f, 0 }, { 1.1f, 0.2f, 0.24f }, WoodMid );
    std::vector<Vector3> beds = boxes;
    for ( Vector3 &b : beds ) b.y += 0.2f;
    for ( float z : { -4.6f, 0.9f, 3.9f } ) beds.push_back( { wallX - 0.24f, 0.98f, z } );
    const Color spring[3] = { { 250, 170, 196, 255 }, { 252, 222, 90, 255 }, { 250, 250, 240, 255 } };
    const Color summer[3] = { { 222, 60, 60, 255 }, { 240, 90, 120, 255 }, { 250, 250, 240, 255 } };
    const Color autumn[3] = { { 236, 132, 40, 255 }, { 200, 80, 50, 255 }, { 246, 196, 70, 255 } };
    for ( int season = 0; season < 4; ++season )
    {
        MeshBuilder fl;
        for ( size_t bi = 0; bi < beds.size(); ++bi )
        {
            if ( bi == Placed ) continue;
            const Vector3 b = beds[bi];
            const bool    along = bi >= boxes.size();   // under a window: the box runs along z
            for ( int i = 0; i < 7; ++i )
            {
                const float   o = -0.42f + 0.14f * i;
                const Vector3 p = b + ( along ? Vector3{ 0, 0, o } : Vector3{ o, 0, 0 } ) + Vector3{ 0, 0.04f + 0.03f * hash( i + static_cast<int>( bi ) * 7 ), 0 };
                if ( season == 3 )
                {
                    // Winter: fir sprigs with red berries.
                    fl.frustum( p - Vector3{ 0, 0.02f, 0 }, 0.2f, 0.07f, 0.0f, 6, { 50, 96, 66, 255 }, { 70, 120, 80, 255 } );
                    if ( i % 2 == 0 ) blob( fl, p + Vector3{ 0.03f, 0.08f, 0.03f }, { 0.025f, 0.025f, 0.025f }, { 210, 40, 40, 255 }, 5, 3 );
                    continue;
                }
                blob( fl, p, { 0.07f, 0.06f, 0.07f }, Leaf, scaleColor( Leaf, 0.8f ), 6, 4 );
                const Color *pal = season == 0 ? spring : season == 1 ? summer : autumn;
                blob( fl, p + Vector3{ 0, 0.08f, 0 }, { 0.055f, 0.045f, 0.055f }, pal[( i + bi ) % 3], scaleColor( pal[( i + bi ) % 3], 0.85f ), 7, 4 );
            }
        }
        m_flowers[season] = fl.build();
    }
    // Winter's snow: on the roof's rows, the rails, the boxes.
    {
        MeshBuilder sn;
        const Color snow = { 246, 248, 252, 255 };
        const float ridgeX = ( wallX + back ) * 0.5f, ridgeY = wallH + 1.9f, eave = 0.55f;
        const float run = ridgeX - wallX + eave, rise = ridgeY - ( wallH - 0.25f ), ang = std::atan2( rise, run ), len = std::hypot( run, rise );
        slope( sn, { wallX - eave + run * 0.5f, wallH - 0.25f + rise * 0.5f + 0.13f, ( z0 + z1 ) * 0.5f }, ang, { len * 0.5f, 0.06f, ( z1 - z0 ) * 0.5f + 0.5f }, snow );
        const float vx = 2.3f, lo = 2.42f, vrun = wallX - vx + 0.25f, vang = std::atan2( wallH - lo, vrun ), vlen = std::hypot( vrun, wallH - lo );
        slope( sn, { ( wallX + vx - 0.25f ) * 0.5f, ( wallH + lo ) * 0.5f + 0.14f, ( z0 + 4.7f ) * 0.5f }, vang, { vlen * 0.5f, 0.05f, ( 4.7f - z0 ) * 0.5f + 0.2f }, snow );
        sn.cube( { -2.6f, 1.05f, 7.55f }, { 12.9f, 0.05f, 0.17f }, snow );
        sn.cube( { -9.05f, 1.05f, 0.27f }, { 0.17f, 0.05f, 14.5f }, snow );
        sn.cube( { 5.6f, ridgeY + 0.82f, 8.3f }, { 0.78f, 0.08f, 0.78f }, snow );
        for ( int i = 0; i < 4; ++i ) blob( sn, { -6.0f + 2.1f * i, 0.0f, 6.9f - 0.3f * ( i % 2 ) }, { 0.5f, 0.12f, 0.3f }, snow, snow, 8, 4 );
        blob( sn, { 0.35f, 2.47f, 7.82f }, { 0.2f, 0.05f, 0.18f }, snow, snow, 8, 4 );
        m_snow = sn.build();
    }
    // Autumn: pumpkins by the door and the table, a few fallen leaves.
    {
        MeshBuilder au;
        for ( Vector3 p : { Vector3{ 3.5f, 0, -0.6f }, Vector3{ 3.3f, 0, -0.1f }, Vector3{ -1.5f, 0, 6.9f } } )
        {
            blob( au, p + Vector3{ 0, 0.15f, 0 }, { 0.22f, 0.16f, 0.22f }, { 240, 140, 50, 255 }, { 210, 110, 40, 255 }, 12, 6 );
            au.frustum( p + Vector3{ 0, 0.29f, 0 }, 0.08f, 0.025f, 0.018f, 5, { 90, 110, 60, 255 }, { 90, 110, 60, 255 } );
        }
        for ( int i = 0; i < 26; ++i )
        {
            const Vector3 p = { -8.0f + 11.0f * hash( i * 3 ), 0.005f, -2.0f + 9.0f * hash( i * 3 + 1 ) };
            obox( au, p, hash( i * 3 + 2 ) * 6.0f, { 0.07f, 0.004f, 0.05f }, i % 3 == 0 ? Color{ 214, 90, 40, 255 } : i % 3 == 1 ? Color{ 236, 170, 60, 255 } : Color{ 180, 70, 50, 255 } );
        }
        m_autumn = au.build();
    }
    // The knoll: rings out and down from the floor's edge (the course's grass by season).
    {
        const Color grass[4] = { { 120, 176, 84, 255 }, { 104, 160, 72, 255 }, { 150, 150, 80, 255 }, { 236, 240, 246, 255 } };
        for ( int season = 0; season < 4; ++season )
        {
            MeshBuilder mo;
            const float x0 = -9.5f, x1 = 10.8f, zz0 = -9.0f, zz1 = 9.8f;
            const struct
            {
                float m_out, m_y;
            } rings[4] = { { 0.0f, -0.05f }, { 3.0f, -1.2f }, { 9.0f, -4.6f }, { 20.0f, -12.0f } };
            auto ringPoint = [&]( int r, int i, int n )
            {
                // Round the rectangle: a superellipse through the expanded corners.
                const float a = 2.0f * Pi * i / n, c = std::cos( a ), s = std::sin( a );
                const float hx = ( x1 - x0 ) * 0.5f + rings[r].m_out, hz = ( zz1 - zz0 ) * 0.5f + rings[r].m_out;
                const float px = std::copysign( std::pow( std::fabs( c ), 0.35f ), c ), pz = std::copysign( std::pow( std::fabs( s ), 0.35f ), s );
                return Vector3{ ( x0 + x1 ) * 0.5f + px * hx, rings[r].m_y, ( zz0 + zz1 ) * 0.5f + pz * hz };
            };
            const int n = 48;
            for ( int r = 0; r < 3; ++r )
                for ( int i = 0; i < n; ++i )
                {
                    const Vector3 a = ringPoint( r, i, n ), b = ringPoint( r, i + 1, n ), c = ringPoint( r + 1, i, n ), d = ringPoint( r + 1, i + 1, n );
                    const Color   col = scaleColor( grass[season], 1.0f - 0.06f * r + 0.05f * hash( i + r * 50 ) );
                    tri2( mo, a, c, b, col );
                    tri2( mo, b, c, d, col );
                }
            m_mound[season] = mo.build();
        }
    }
    m_static = st.build();
    m_lamp = lamp.build();
    m_bulbs = bulbs.build();

    // The trophies and the rewards' things.
    {
        MeshBuilder g, s, c, p, r;
        cup( g, Gold, 1.0f );
        cup( s, Silver, 0.85f );
        cup( c, Gold, 1.55f );
        p.cube( { 0, 0.12f, 0 }, { 0.22f, 0.24f, 0.03f }, WoodDark );
        p.cube( { 0, 0.12f, -0.018f }, { 0.16f, 0.17f, 0.01f }, Gold );
        r.frustum( { 0, 0.12f, -0.01f }, 0.01f, 0.08f, 0.08f, 12, { 90, 140, 220, 255 }, { 90, 140, 220, 255 }, true );
        r.frustum( { 0, 0.12f, -0.02f }, 0.012f, 0.045f, 0.045f, 10, Gold, Gold, true );
        r.cube( { -0.03f, 0.03f, 0 }, { 0.03f, 0.1f, 0.01f }, { 90, 140, 220, 255 } );
        r.cube( { 0.03f, 0.03f, 0 }, { 0.03f, 0.1f, 0.01f }, { 90, 140, 220, 255 } );
        m_trophy[T_GOLD] = g.build();
        m_trophy[T_SILVER] = s.build();
        m_trophy[T_CHAMPION] = c.build();
        m_trophy[T_PLAQUE] = p.build();
        m_trophy[T_ROSETTE] = r.build();
        // The medals: a disc on a ribbon that hangs down from the upper board's front edge (the origin), facing -x.
        const Color metals[3] = { { 206, 134, 80, 255 }, { 206, 212, 222, 255 }, Gold };
        for ( int i = 0; i < 3; ++i )
        {
            MeshBuilder m;
            const Color ribbon[2] = { { 84, 140, 212, 255 }, { 236, 240, 248, 255 } };
            m.cube( { 0, -0.055f, 0 }, { 0.006f, 0.11f, 0.05f }, ribbon[0] );
            m.cube( { -0.004f, -0.055f, 0 }, { 0.004f, 0.11f, 0.018f }, ribbon[1] );
            auto disc = [&]( float x, float radius, Color c )
            {
                const Vector3 at = { x, -0.15f, 0 };
                for ( int k = 0; k < 20; ++k )
                {
                    const float a = 2.0f * Pi * k / 20, b = 2.0f * Pi * ( k + 1 ) / 20;
                    const Vector3 p0 = at + Vector3{ 0, std::cos( a ) * radius, std::sin( a ) * radius }, p1 = at + Vector3{ 0, std::cos( b ) * radius, std::sin( b ) * radius };
                    tri2( m, at, p0, p1, c );
                    tri2( m, p0, p0 + Vector3{ 0.012f, 0, 0 }, p1, scaleColor( c, 0.8f ) );
                    tri2( m, p1, p0 + Vector3{ 0.012f, 0, 0 }, p1 + Vector3{ 0.012f, 0, 0 }, scaleColor( c, 0.8f ) );
                }
            };
            disc( -0.008f, 0.058f, scaleColor( metals[i], 0.84f ) );
            disc( -0.012f, 0.047f, metals[i] );
            m_trophy[T_MEDAL_BRONZE + i] = m.build();
        }
        for ( int i = 0; i < REWARD_COUNT; ++i )
        {
            MeshBuilder mb;
            rewardItem( mb, i );
            m_reward[i] = mb.build();
        }
    }
    // The bunting from the veranda's corner to the lamp post; the weathervane.
    {
        MeshBuilder b;
        const Vector3 a = { 2.3f, 2.3f, 4.65f }, e = { -6.0f, 2.42f, 7.55f };
        const Color   cols[5] = { { 222, 80, 80, 255 }, { 250, 200, 70, 255 }, { 90, 150, 220, 255 }, { 120, 190, 100, 255 }, { 240, 140, 190, 255 } };
        const int     n = 22;
        auto          at = [&]( float t ) { return Vector3Lerp( a, e, t ) - Vector3{ 0, 0.45f * std::sin( t * Pi ), 0 }; };
        for ( int i = 0; i < n; ++i )
        {
            const float   t0 = ( i + 0.15f ) / n, t1 = ( i + 0.85f ) / n;
            const Vector3 p0 = at( t0 ), p1 = at( t1 ), m = ( p0 + p1 ) * 0.5f - Vector3{ 0, 0.26f, 0 };
            tri2( b, p0, p1, m, cols[i % 5] );
            b.tube( at( static_cast<float>( i ) / n ), at( static_cast<float>( i + 1 ) / n ), 0.008f, 4, { 80, 70, 60, 255 } );
        }
        m_bunting = b.build();
        MeshBuilder vp, v;
        vp.tube( m_vaneAt, m_vaneAt + Vector3{ 0, 0.9f, 0 }, 0.025f, 6, { 90, 90, 96, 255 } );
        for ( int i = 0; i < 4; ++i )
        {
            const float a2 = i * Pi * 0.5f;
            vp.tube( m_vaneAt + Vector3{ 0, 0.55f, 0 }, m_vaneAt + Vector3{ std::sin( a2 ) * 0.3f, 0.55f, std::cos( a2 ) * 0.3f }, 0.012f, 4, { 90, 90, 96, 255 } );
        }
        const Color copper = { 196, 116, 70, 255 };
        v.cube( { 0, 0.0f, 0 }, { 0.03f, 0.03f, 0.9f }, copper );
        v.tube( { 0, 0, 0.45f }, { 0, 0.08f, 0.55f }, 0.02f, 4, copper );
        blob( v, { 0, 0.22f, -0.05f }, { 0.04f, 0.13f, 0.18f }, copper, scaleColor( copper, 0.8f ), 8, 5 );
        blob( v, { 0, 0.38f, 0.1f }, { 0.035f, 0.07f, 0.07f }, copper, scaleColor( copper, 0.8f ), 8, 5 );
        v.cube( { 0, 0.47f, 0.1f }, { 0.02f, 0.06f, 0.08f }, { 220, 70, 60, 255 } );
        v.cube( { 0, 0.3f, -0.26f }, { 0.02f, 0.22f, 0.1f }, copper );
        m_vanePole = vp.build();
        m_vane = v.build();
    }
    // The cat: a ginger loaf with a tail round it; a sleeping and an awake head.
    {
        const Color fur = { 236, 150, 74, 255 }, furD = { 196, 112, 52, 255 }, cream = { 252, 232, 206, 255 }, pink = { 240, 150, 160, 255 };
        MeshBuilder body, head0, head1, tail, tip;
        blob( body, { 0, 0.13f, 0 }, { 0.17f, 0.13f, 0.25f }, fur, furD, 14, 8 );
        for ( float s : { -1.0f, 1.0f } ) blob( body, { s * 0.06f, 0.03f, 0.22f }, { 0.045f, 0.03f, 0.06f }, cream, cream, 8, 4 );
        for ( int i = 0; i < 3; ++i ) blob( body, { 0, 0.24f, -0.12f + 0.1f * i }, { 0.11f, 0.02f, 0.025f }, furD, furD, 8, 3 );
        auto headOf = [&]( MeshBuilder &h, bool awake )
        {
            blob( h, { 0, 0, 0 }, { 0.12f, 0.105f, 0.11f }, fur, furD, 14, 8 );
            blob( h, { 0, -0.03f, 0.08f }, { 0.06f, 0.04f, 0.04f }, cream, cream, 8, 5 );
            blob( h, { 0, -0.005f, 0.115f }, { 0.016f, 0.012f, 0.01f }, pink, pink, 6, 3 );
            for ( float s : { -1.0f, 1.0f } )
            {
                h.frustum( { s * 0.065f, 0.06f, 0.0f }, 0.08f, 0.04f, 0.004f, 5, fur, furD );
                if ( awake )
                {
                    blob( h, { s * 0.045f, 0.02f, 0.1f }, { 0.022f, 0.026f, 0.012f }, { 70, 120, 60, 255 }, { 50, 90, 40, 255 }, 8, 4 );
                    blob( h, { s * 0.045f, 0.02f, 0.108f }, { 0.008f, 0.02f, 0.006f }, { 20, 20, 20, 255 }, { 20, 20, 20, 255 }, 6, 3 );
                }
                else
                    blob( h, { s * 0.045f, 0.015f, 0.104f }, { 0.024f, 0.005f, 0.006f }, { 70, 40, 30, 255 }, { 70, 40, 30, 255 }, 6, 3 );
            }
        };
        headOf( head0, false );
        headOf( head1, true );
        for ( int i = 0; i < 5; ++i )
        {
            const float a = -0.6f + 0.42f * i;
            blob( tail, { std::sin( a ) * 0.2f, 0.04f, -0.05f - std::cos( a ) * 0.2f }, { 0.04f, 0.035f, 0.05f }, fur, furD, 8, 4 );
        }
        blob( tip, { 0, 0, 0.06f }, { 0.035f, 0.032f, 0.08f }, furD, furD, 8, 4 );
        m_cat[0] = body.build();
        m_cat[1] = head0.build();
        m_cat[2] = head1.build();
        m_cat[3] = tail.build();
        m_cat[4] = tip.build();
    }
    // A sparrow: a round brown body, a head with a chestnut cap, a little beak.
    {
        MeshBuilder b, h;
        blob( b, { 0, 0.05f, 0 }, { 0.045f, 0.045f, 0.065f }, { 150, 108, 72, 255 }, { 226, 210, 186, 255 }, 10, 6 );
        b.cube( { 0, 0.06f, -0.08f }, { 0.04f, 0.012f, 0.06f }, { 110, 80, 56, 255 } );
        for ( float s : { -1.0f, 1.0f } ) blob( b, { s * 0.04f, 0.06f, -0.005f }, { 0.012f, 0.03f, 0.045f }, { 130, 92, 60, 255 }, { 110, 80, 50, 255 }, 6, 4 );
        blob( h, { 0, 0, 0 }, { 0.034f, 0.033f, 0.034f }, { 140, 96, 64, 255 }, { 220, 214, 204, 255 }, 10, 6 );
        blob( h, { 0, 0.016f, -0.004f }, { 0.03f, 0.016f, 0.03f }, { 150, 86, 52, 255 }, { 150, 86, 52, 255 }, 8, 4 );
        h.cube( { 0, -0.006f, 0.04f }, { 0.012f, 0.012f, 0.022f }, { 90, 80, 70, 255 } );
        for ( float s : { -1.0f, 1.0f } ) blob( h, { s * 0.022f, 0.004f, 0.022f }, { 0.007f, 0.008f, 0.006f }, { 20, 18, 16, 255 }, { 20, 18, 16, 255 }, 6, 3 );
        m_sparrowBody = b.build();
        m_sparrowHead = h.build();
    }
}

void Clubhouse::PartsS::upload()
{
    auto up = [&]( Mesh &m ) { uploadPending( m ); };
    up( m_static ), up( m_lamp ), up( m_bulbs ), up( m_snow ), up( m_autumn ), up( m_bunting ), up( m_vanePole ), up( m_vane ), up( m_sparrowBody ), up( m_sparrowHead );
    for ( Mesh &m : m_mound ) up( m );
    for ( Mesh &m : m_flowers ) up( m );
    for ( Mesh &m : m_trophy ) up( m );
    for ( Mesh &m : m_reward ) up( m );
    for ( Mesh &m : m_cat ) up( m );
}

void Clubhouse::PartsS::release()
{
    auto un = [&]( Mesh &m )
    {
        if ( m.vertexCount > 0 ) UnloadMesh( m );
        m = Mesh{};
    };
    m_xmas.unload();
    m_terrace.unload();
    m_feasts.unload();
    un( m_static ), un( m_lamp ), un( m_bulbs ), un( m_snow ), un( m_autumn ), un( m_bunting ), un( m_vanePole ), un( m_vane ), un( m_sparrowBody ), un( m_sparrowHead );
    for ( Mesh &m : m_mound ) un( m );
    for ( Mesh &m : m_flowers ) un( m );
    for ( Mesh &m : m_trophy ) un( m );
    for ( Mesh &m : m_reward ) un( m );
    for ( Mesh &m : m_cat ) un( m );
}

Clubhouse::Clubhouse() = default;

Clubhouse::~Clubhouse()
{
    if ( m_build.valid() ) m_build.wait();
    if ( m_photoJob.valid() ) m_photoJob.wait();
}

void Clubhouse::startBuild()
{
    if ( m_build.valid() || m_parts ) return;
    m_parts = std::make_unique<PartsS>();
    PartsS *p = m_parts.get();
    if ( xmasActive() ) p->m_xmas.startBuild();
    p->m_feasts.startBuild();
    m_build = std::async( std::launch::async,
                          [p]()
                          {
                              MeshBuilder::deferUploads( true );
                              p->build();
                              MeshBuilder::deferUploads( false );
                          } );
}

float Clubhouse::rnd()
{
    m_rng = m_rng * 1664525u + 1013904223u;
    return static_cast<float>( m_rng >> 8 ) / 16777216.0f;
}

Vector3 Clubhouse::at( Vector3 local ) const
{
    return Vector3Transform( local, m_world );
}

void Clubhouse::place( const Terrain &terrain, int season, bool evening )
{
    startBuild();
    if ( m_build.valid() ) m_build.get();
    if ( !m_uploaded && m_parts )
    {
        m_parts->upload();
        m_uploaded = true;
    }
    m_season = std::clamp( season, 0, 3 );
    m_evening = evening;
    // The site: along the hole from the tee, a little to either side; clear of trees and water over the house and
    // the terrace, the pin in view and not too far. The camera looks at the pin.
    const Vector3 pin = terrain.pin();
    const auto   &line = terrain.centreLine();
    const float   len = line.empty() ? 0.0f : line.back().m_along;
    const Vector2 gmin = terrain.gridMin(), gmax = terrain.gridMax();
    std::vector<int> near;
    float         best = -1e9f;
    Vector3       site = terrain.tee();
    float         siteYaw = 0.0f;
    for ( float along = -12.0f; along <= std::max( 0.0f, len - 70.0f ); along += 8.0f )
    {
        const Vector2 c = terrain.centreAt( std::max( 0.0f, along ) );
        Vector2       dir = Vector2Normalize( { terrain.centreAt( std::min( len, std::max( 0.0f, along ) + 4.0f ) ).x - c.x,
                                                terrain.centreAt( std::min( len, std::max( 0.0f, along ) + 4.0f ) ).y - c.y } );
        if ( along < 0.0f ) dir = Vector2Normalize( { terrain.centreAt( 4.0f ).x - terrain.centreAt( 0.0f ).x, terrain.centreAt( 4.0f ).y - terrain.centreAt( 0.0f ).y } );
        const Vector2 base = along < 0.0f ? Vector2{ c.x + dir.x * along, c.y + dir.y * along } : c;
        const Vector2 side = { dir.y, -dir.x };
        for ( float off : { 0.0f, 7.0f, -7.0f, 14.0f, -14.0f } )
        {
            const Vector2 p = { base.x + side.x * off, base.y + side.y * off };
            const float   toPin = std::hypot( pin.x - p.x, pin.z - p.y );
            if ( toPin < 45.0f ) continue;
            const float yaw = std::atan2( pin.x - p.x, pin.z - p.y );
            float       clear = 9.0f, wet = 0.0f, outside = 0.0f;
            // The house and the terrace (the frame's x -9.5 .. 10.8, z -9 .. 10).
            for ( float lx = -9.5f; lx <= 10.8f; lx += 2.5f )
                for ( float lz = -9.0f; lz <= 10.0f; lz += 2.5f )
                {
                    const Vector3 w = turnY( { lx, 0, lz }, yaw ) + Vector3{ p.x, 0, p.y };
                    if ( w.x < gmin.x + 4.0f || w.z < gmin.y + 4.0f || w.x > gmax.x - 4.0f || w.z > gmax.y - 4.0f ) outside += 1.0f;
                    if ( terrain.waterLevelAt( w.x, w.z ) != Terrain::NoWater ) wet += 1.0f;
                    near.clear();
                    terrain.treesNear( w.x, w.z, 14.0f, near );
                    for ( int ti : near )
                    {
                        const TreeS &t = terrain.trees()[static_cast<size_t>( ti )];
                        const float  d = std::hypot( t.m_pos.x + t.m_crownOff.x - w.x, t.m_pos.z + t.m_crownOff.y - w.z ) - t.m_crown;
                        clear = std::min( clear, d );
                    }
                }
            // The view to the pin.
            float blocked = 0.0f;
            for ( float d = 14.0f; d < toPin - 10.0f; d += 10.0f )
            {
                const Vector2 q = { p.x + std::sin( yaw ) * d, p.y + std::cos( yaw ) * d };
                near.clear();
                terrain.treesNear( q.x, q.y, 6.0f, near );
                blocked += static_cast<float>( near.size() );
            }
            const float score = clear * 2.0f - wet * 6.0f - outside * 3.0f - blocked * 1.5f - std::fabs( toPin - 140.0f ) * 0.02f - std::fabs( off ) * 0.05f;
            if ( score > best )
            {
                best = score;
                site = { p.x, 0.0f, p.y };
                siteYaw = yaw;
            }
        }
    }
    placeAt( terrain, site, siteYaw, season, evening );
}

void Clubhouse::placeAt( const Terrain &terrain, Vector3 site, float siteYaw, int season, bool evening )
{
    startBuild();
    if ( m_build.valid() ) m_build.get();
    if ( !m_uploaded && m_parts )
    {
        m_parts->upload();
        m_uploaded = true;
    }
    m_season = std::clamp( season, 0, 3 );
    m_evening = evening;
    // The floor a little over the highest ground under the house and the terrace.
    float top = -1e9f;
    for ( float lx = -9.5f; lx <= 10.8f; lx += 1.5f )
        for ( float lz = -8.0f; lz <= 9.5f; lz += 1.5f )
        {
            const Vector3 w = turnY( { lx, 0, lz }, siteYaw ) + site;
            top = std::max( top, std::max( terrain.heightAt( w.x, w.z ), terrain.waterLevelAt( w.x, w.z ) ) );
        }
    m_origin = { site.x, top + 1.1f, site.z };
    m_yaw = siteYaw;
    m_world = MatrixMultiply( MatrixRotateY( m_yaw ), MatrixTranslate( m_origin.x, m_origin.y, m_origin.z ) );
    m_placed = m_parts != nullptr;
    if ( m_sparrows.empty() )
        for ( int i = 0; i < 3; ++i )
        {
            SparrowS s;
            s.m_perch = s.m_from = i * 2 % 5;
            s.m_wait = 0.5f + 1.5f * i;
            s.m_yaw = Pi + 0.4f * i;
            m_sparrows.push_back( s );
        }
    m_notesAge = 99.0f;
}

void Clubhouse::furnish( float dt, const SettingsS &s )
{
    if ( !m_parts ) return;
    if ( m_furnishNow )
    {
        m_furnishNow = false;
        TerraceViewS v;
        v.m_layout = terraceLayout( s );
        if ( m_show.m_item >= 0 && m_show.m_place >= 0 ) v.m_layout.m_item[m_show.m_place] = m_show.m_item, v.m_layout.m_turn[m_show.m_place] = m_show.m_turn;   // looked at before it is the player's
        v.m_season = m_season;
        v.m_guests = terraceGuests( m_season == 3 );
        m_parts->m_feasts.hosts( v.m_layout.m_item[static_cast<int>( TerracePlaceE::BOARD )] == static_cast<int>( TerraceItemE::BUSH ),
                                 v.m_layout.m_item[static_cast<int>( TerracePlaceE::RAILTOP )] == static_cast<int>( TerraceItemE::FLOWERBOX ) );
        for ( int i = 0; i < companionCount(); ++i )
            if ( companionUnlocked( s, i ) ) v.m_there |= 1u << i;
        m_parts->m_terrace.want( v );
    }
    m_parts->m_terrace.mates().setStage( m_show.m_companion, m_show.m_trick, StageAt, StageYaw );
    // The camera goes over to the place that is furnished (or the stage) and back, softly.
    Vector3 eye, target;
    lookAt( &eye, &target );
    if ( m_lookK < 0.0f ) m_lookEye = eye, m_lookTarget = target, m_lookK = 1.0f;
    const float k = 1.0f - std::exp( -4.5f * dt );
    m_lookEye = Vector3Lerp( m_lookEye, eye, k );
    m_lookTarget = Vector3Lerp( m_lookTarget, target, k );
    m_parts->m_terrace.update( dt, m_lookEye );
}

void Clubhouse::lookAt( Vector3 *eye, Vector3 *target ) const
{
    *eye = { -1.3f, EyeY, -2.6f };
    *target = { 0.0f, 1.2f, 10.0f };
    Vector3 at;
    if ( m_show.m_companion >= 0 ) *eye = StageEye, at = StageAt + Vector3{ 0.0f, 0.26f, 0.0f };
    else if ( m_show.m_place >= 0 )
    {
        const TerracePlaceS &p = terracePlace( m_show.m_place );
        *eye = p.m_eye;
        at = terraceFoot( m_show.m_place, terraceGuests( m_season == 3 ) ) + Vector3{ 0.0f, p.m_lookY, 0.0f };
    }
    else return;
    // The place in the middle of the picture's free side: the menu's panel covers the right.
    const float   aspect = static_cast<float>( std::max( 1, GetScreenWidth() ) ) / static_cast<float>( std::max( 1, GetScreenHeight() ) );
    const float   aside = std::atan( 0.34f * aspect * std::tan( 22.0f * DegToRad ) );
    const Vector3 d = at - *eye;
    *target = *eye + turnY( d, -aside );
}

void Clubhouse::update( float dt, const SettingsS &s, Audio *audio )
{
    if ( !m_placed ) return;
    m_time += dt;
    if ( m_parts ) m_parts->m_feasts.update( dt, m_world, audio );
    // What the settings show: refreshed now and then (cheap enough, but not every frame).
    m_notesAge += dt;
    m_furnishNow = m_furnishNow || m_notesAge > 1.0f;
    furnish( dt, s );
    if ( m_notesAge > 1.0f )
    {
        m_notesAge = 0.0f;
        m_trophies = clubhouseTrophies( s );
        m_golfers.clear();
        for ( int p = 0; p < std::clamp( s.m_players, 1, 2 ); ++p ) m_golfers.push_back( std::clamp( s.m_playerChar[p], 0, std::max( 0, characterCount() - 1 ) ) );
        for ( int c = 0; c < builtinCharacterCount() && m_golfers.size() < 3; ++c )   // a rival or two
        {
            const int pick = ( c * 5 + 3 ) % std::max( 1, builtinCharacterCount() );
            if ( std::find( m_golfers.begin(), m_golfers.end(), pick ) == m_golfers.end() ) m_golfers.push_back( pick );
        }
        m_waveAt.resize( m_golfers.size(), -1.0f );
    }
    // The golfers wave now and then (one at a time).
    bool waving = false;
    for ( float w : m_waveAt ) waving = waving || w >= 0.0f;
    for ( size_t i = 0; i < m_waveAt.size(); ++i )
    {
        if ( m_waveAt[i] >= 0.0f )
        {
            m_waveAt[i] += dt;
            if ( m_waveAt[i] > 2.6f ) m_waveAt[i] = -1.0f;
        }
        else if ( !waving && rnd() < dt * 0.12f )
        {
            m_waveAt[i] = 0.0f;
            waving = true;
        }
    }
    if ( m_time < 0.1f && !m_waveAt.empty() ) m_waveAt[0] = 0.4f;   // a wave hello
    // The chimney's smoke.
    m_puffClock -= dt;
    if ( m_puffClock <= 0.0f && m_parts )
    {
        m_puffClock = 0.32f + 0.2f * rnd();
        m_smoke.push_back( { m_parts->m_chimney + Vector3{ ( rnd() - 0.5f ) * 0.15f, 0.0f, ( rnd() - 0.5f ) * 0.15f }, 0.0f } );
    }
    for ( PuffS &p : m_smoke )
    {
        p.m_age += dt;
        p.m_pos = p.m_pos + Vector3{ -0.32f * dt, ( 0.42f - 0.04f * p.m_age ) * dt, -0.08f * dt };   // up and away to the right
    }
    m_smoke.erase( std::remove_if( m_smoke.begin(), m_smoke.end(), []( const PuffS &p ) { return p.m_age > 6.0f; } ), m_smoke.end() );
    // The cat: asleep, now and then it lifts its head and looks about.
    m_catClock -= dt;
    if ( m_catClock <= 0.0f )
    {
        m_catLookTo = std::fabs( m_catLookTo ) > 0.01f ? 0.0f : ( rnd() - 0.5f ) * 1.6f + 0.001f;
        m_catClock = std::fabs( m_catLookTo ) > 0.01f ? 2.5f + 2.0f * rnd() : 5.0f + 6.0f * rnd();
    }
    m_catLook = approach( m_catLook, m_catLookTo, 2.5f, dt );
    // The sparrows: they hop between the bird house and the rail, peck, now and then chirp.
    for ( SparrowS &sp : m_sparrows )
    {
        if ( sp.m_hop < 1.0f )
        {
            sp.m_hop = std::min( 1.0f, sp.m_hop + dt / 0.45f );
            continue;
        }
        sp.m_peck = std::max( 0.0f, sp.m_peck - dt );
        sp.m_wait -= dt;
        if ( sp.m_wait > 0.0f )
        {
            if ( sp.m_peck <= 0.0f && rnd() < dt * 0.6f ) sp.m_peck = 0.35f;
            continue;
        }
        int to = static_cast<int>( rnd() * 5.0f ) % 5;
        for ( const SparrowS &o : m_sparrows )
            if ( &o != &sp && o.m_perch == to ) to = ( to + 1 ) % 5;
        if ( to == sp.m_perch ) to = ( to + 2 ) % 5;
        sp.m_from = sp.m_perch;
        sp.m_perch = to;
        sp.m_hop = 0.0f;
        sp.m_wait = 1.5f + 3.5f * rnd();
        if ( m_parts )
        {
            const Vector3 d = m_parts->m_perch[to] - m_parts->m_perch[sp.m_from];
            sp.m_yaw = std::atan2( d.x, d.z );
        }
        if ( audio && rnd() < 0.35f ) audio->play( SoundE::CHIRP, 0.25f );
    }
    // A new photo pinned: its little drop, then the pin's sound.
    if ( m_pinAge < 0.6f )
    {
        m_pinAge += dt;
        if ( m_pinAge >= 0.45f && m_pinAge - dt < 0.45f && audio ) audio->play( SoundE::PHOTO_PIN );
    }
    // The photos decoded on the worker become textures here.
    if ( m_photoJob.valid() && m_photoJob.wait_for( std::chrono::seconds( 0 ) ) == std::future_status::ready )
    {
        std::vector<DecodedS> got = m_photoJob.get();
        const std::string     before = m_newest;
        for ( PhotoS &p : m_photos )
            if ( p.m_tex.id > 0 ) UnloadTexture( p.m_tex );
        m_photos.clear();
        for ( DecodedS &d : got )
        {
            PhotoS p;
            p.m_file = d.m_file;
            if ( d.m_image.data )
            {
                p.m_tex = LoadTextureFromImage( d.m_image );
                SetTextureFilter( p.m_tex, TEXTURE_FILTER_BILINEAR );
                UnloadImage( d.m_image );
            }
            m_photos.push_back( p );
        }
        m_newest = m_photos.empty() ? "" : m_photos.front().m_file;
        if ( !before.empty() && m_newest != before ) m_pinAge = 0.0f;   // a new one since the last look
        else if ( before.empty() && !m_newest.empty() && m_time > 1.0f ) m_pinAge = 0.0f;
    }
}

void Clubhouse::camera( Vector3 *pos, Vector3 *target, float *fov ) const
{
    // Standing on the terrace, a slow breath of a sway.
    const float sway = std::sin( m_time * 0.21f ) * 0.08f;
    const Vector3 eye = m_lookK < 0.0f ? Vector3{ -1.3f, EyeY, -2.6f } : m_lookEye, look = m_lookK < 0.0f ? Vector3{ 0.0f, 1.2f, 10.0f } : m_lookTarget;
    const Vector3 off = m_lookK >= 0.0f && m_show.m_companion >= 0 && m_parts ? m_parts->m_terrace.mates().stageOff() * Vector3{ 0.7f, 0.0f, 0.3f } : Vector3{};   // after the one that rolls
    if ( pos ) *pos = at( eye + Vector3{ sway, std::sin( m_time * 0.33f ) * 0.02f, 0.0f } );
    if ( target ) *target = at( look + off + Vector3{ sway * 0.5f, 0.0f, 0.0f } );
    if ( fov ) *fov = 44.0f;
}

void Clubhouse::draw( Renderer &r, Golfer &golfer ) const
{
    if ( !m_placed || !m_parts ) return;
    const PartsS &p = *m_parts;
    const bool    shadow = r.inShadowPass();
    r.draw( p.m_static, LitModeE::PLAIN, m_world );
    if ( !shadow ) r.draw( p.m_mound[m_season], LitModeE::PLAIN, m_world );
    r.draw( p.m_lamp, LitModeE::LAMP, m_world );
    r.draw( p.m_bulbs, m_evening ? LitModeE::LAMP : LitModeE::PLAIN, m_world );
    r.draw( p.m_flowers[m_season], LitModeE::PLAIN, m_world );
    if ( m_season == 3 ) r.draw( p.m_snow, LitModeE::PLAIN, m_world );
    if ( m_season == 2 ) r.draw( p.m_autumn, LitModeE::PLAIN, m_world );
    // The trophy shelf: the cups on the upper board, the rewards' things on the lower; along +z.
    auto place = [&]( const Mesh &m, int board, int slot, float yaw )
    {
        const Vector3 at0 = p.m_shelf[board] + Vector3{ 0, 0, 0.32f * slot };
        r.draw( m, LitModeE::PLAIN, MatrixMultiply( MatrixMultiply( MatrixRotateY( yaw ), MatrixTranslate( at0.x, at0.y, at0.z ) ), m_world ) );
    };
    int slot = 0;
    if ( m_trophies.m_champion ) place( p.m_trophy[T_CHAMPION], 1, slot++, 0.0f );
    for ( int i = 0; i < std::min( 3, m_trophies.m_tournaments ); ++i ) place( p.m_trophy[T_GOLD], 1, slot++, 0.3f * i );
    for ( int i = 0; i < std::min( 2, m_trophies.m_matches ); ++i ) place( p.m_trophy[T_SILVER], 1, slot++, 0.2f );
    if ( m_trophies.m_tourEvent && slot < 8 ) place( p.m_trophy[T_PLAQUE], 1, slot++, -Pi * 0.5f );
    if ( m_trophies.m_daily && slot < 8 ) place( p.m_trophy[T_ROSETTE], 1, slot++, -Pi * 0.5f );
    cupShelfDraw( r, m_world, WallCups, m_trophies.m_weekCups );   // on a bracket of its own beside the shelf (WeekCup.h)
    // The courses' medals hang in a row from the upper board's front edge.
    for ( size_t i = 0; i < m_trophies.m_medals.size(); ++i )
    {
        const Vector3 at0 = p.m_shelf[1] + Vector3{ -0.176f, -0.025f, 0.02f + 0.25f * static_cast<float>( i ) };
        const int     metal = T_MEDAL_BRONZE + std::clamp( m_trophies.m_medals[i], 1, 3 ) - 1;
        const float   sway = 0.05f * std::sin( m_time * 1.1f + 1.7f * static_cast<float>( i ) );
        r.draw( p.m_trophy[metal], LitModeE::PLAIN, MatrixMultiply( MatrixMultiply( MatrixRotateX( sway ), MatrixTranslate( at0.x, at0.y, at0.z ) ), m_world ) );
    }
    slot = 0;
    bool bunting = false, vane = false;
    // The lower board holds eight things. With more: what hangs elsewhere anyway goes first, then the oldest.
    int over = -8;
    for ( int rw : m_trophies.m_rewards ) over += rw != REWARD_TEAM_PENNANT ? 1 : 0;
    const bool full = over > 0;
    for ( int rw : { REWARD_BUNTING, REWARD_WEATHERVANE } )
        if ( std::count( m_trophies.m_rewards.begin(), m_trophies.m_rewards.end(), rw ) > 0 ) --over;
    if ( std::count( m_trophies.m_rewards.begin(), m_trophies.m_rewards.end(), REWARD_MASTER_PLATE ) > 0 ) place( p.m_reward[REWARD_MASTER_PLATE], 0, slot++, -Pi * 0.5f + 1.3f );   // in front, not behind the post
    for ( int rw : m_trophies.m_rewards )
    {
        if ( rw == REWARD_MASTER_PLATE ) continue;
        if ( rw == REWARD_BUNTING ) bunting = true;
        if ( rw == REWARD_WEATHERVANE ) vane = true;
        if ( rw == REWARD_TEAM_PENNANT )
        {
            // On the wall beside the shelf, where it has room to hang.
            const Matrix hang = MatrixMultiply( MatrixRotateX( 0.025f * std::sin( m_time * 0.8f ) ), MatrixTranslate( WallPennant.x, WallPennant.y, WallPennant.z ) );
            r.draw( p.m_reward[rw], LitModeE::PLAIN, MatrixMultiply( hang, m_world ) );
            continue;
        }
        if ( full && ( rw == REWARD_BUNTING || rw == REWARD_WEATHERVANE || over-- > 0 ) ) continue;
        if ( slot < 8 ) place( p.m_reward[rw], 0, slot++, -Pi * 0.5f + 0.4f );
    }
    if ( bunting && !xmasActive() && !ClubhouseFeasts::hangsOver() ) r.draw( p.m_bunting, LitModeE::PLAIN, m_world );
    if ( vane )
    {
        r.draw( p.m_vanePole, LitModeE::PLAIN, m_world );
        const float   turn = 0.6f * std::sin( m_time * 0.15f ) + 0.2f * std::sin( m_time * 0.9f );
        const Vector3 v = p.m_vaneAt + Vector3{ 0, 0.95f, 0 };
        r.draw( p.m_vane, LitModeE::PLAIN, MatrixMultiply( MatrixMultiply( MatrixRotateY( turn ), MatrixTranslate( v.x, v.y, v.z ) ), m_world ) );
    }
    p.m_terrace.draw( r, m_world, m_evening );   // the player's furniture, plants and lamps, the companions in their beds (TerraceDecor.h)
    p.m_xmas.draw( r, m_world, m_season == 3, m_evening, m_time, !ClubhouseFeasts::hangsOver() );   // Christmas time (its pennants hang where the bunting does)
    p.m_feasts.draw( r, m_world, m_evening, m_time );                // New Year's Eve, Easter, the lantern festival, the birthday
    // The cat and the sparrows: the critters' toy shading.
    {
        static thread_local ToonList toon;
        const float   breath = 1.0f + 0.025f * std::sin( m_time * 2.1f );
        const Matrix  catAt = MatrixMultiply( MatrixMultiply( MatrixRotateY( 0.35f ), MatrixTranslate( p.m_cat0.x, p.m_cat0.y, p.m_cat0.z ) ), m_world );
        toon.add( p.m_cat[0], MatrixMultiply( MatrixScale( 1.0f, breath, 1.0f ), catAt ), 0, 0.006f );
        const bool    awake = std::fabs( m_catLook ) > 0.08f || std::fabs( m_catLookTo ) > 0.01f;
        const Matrix  head = MatrixMultiply( MatrixMultiply( MatrixMultiply( MatrixRotateX( awake ? -0.15f : 0.12f ), MatrixRotateY( m_catLook ) ),
                                                             MatrixTranslate( 0.0f, awake ? 0.26f : 0.2f, 0.2f ) ),
                                            catAt );
        toon.add( awake ? p.m_cat[2] : p.m_cat[1], head, 0, 0.006f );
        if ( const Mesh *hat = p.m_feasts.catHat() ) toon.add( *hat, head, 0, 0.004f );
        toon.add( p.m_cat[3], catAt, 0, 0.006f );
        const float flick = 0.5f * std::sin( m_time * 1.3f ) + 0.3f * std::sin( m_time * 3.1f );
        toon.add( p.m_cat[4], MatrixMultiply( MatrixMultiply( MatrixRotateY( 1.2f + flick ), MatrixTranslate( 0.17f, 0.04f, 0.07f ) ), catAt ), 0, 0.006f );
        for ( const SparrowS &sp : m_sparrows )
        {
            const Vector3 a = p.m_perch[sp.m_from], b = p.m_perch[sp.m_perch];
            const float   h = smooth01( sp.m_hop );
            Vector3       pos = Vector3Lerp( a, b, h );
            pos.y += std::sin( sp.m_hop * Pi ) * ( 0.25f + 0.3f * Vector3Distance( a, b ) / 3.0f );
            const float   bob = sp.m_hop < 1.0f ? 0.0f : 0.004f * std::sin( m_time * 9.0f + sp.m_yaw );
            const Matrix  body = MatrixMultiply( MatrixMultiply( MatrixRotateY( sp.m_yaw ), MatrixTranslate( pos.x, pos.y + bob, pos.z ) ), m_world );
            toon.add( p.m_sparrowBody, body, 0, 0.003f );
            const float peck = sp.m_peck > 0.0f ? std::sin( sp.m_peck / 0.35f * Pi ) * 0.9f : 0.0f;
            toon.add( p.m_sparrowHead,
                      MatrixMultiply( MatrixMultiply( MatrixRotateX( peck ), MatrixTranslate( 0.0f, 0.1f - peck * 0.02f, 0.05f + peck * 0.01f ) ), body ), 0, 0.003f );
        }
        toon.flush( r );
    }
    // The smoke (not in the shadows).
    if ( !shadow && !m_smoke.empty() )
    {
        static thread_local std::vector<Vector3> pts;
        static thread_local std::vector<Color>   cols;
        static thread_local std::vector<float>   rad;
        pts.clear(), cols.clear(), rad.clear();
        for ( const PuffS &s : m_smoke )
        {
            pts.push_back( at( s.m_pos ) );
            const float a = clampf( std::min( s.m_age / 0.6f, ( 6.0f - s.m_age ) / 3.0f ), 0.0f, 1.0f );
            cols.push_back( m_evening ? Color{ 200, 196, 210, static_cast<unsigned char>( 150 * a ) } : Color{ 246, 246, 242, static_cast<unsigned char>( 190 * a ) } );
            rad.push_back( 0.2f + 0.16f * s.m_age );
        }
        r.drawSoftDots( pts.data(), cols.data(), rad.data(), static_cast<int>( pts.size() ) );
    }
    // The golfers: standing on the terrace facing the camera, waving now and then, dressed for the terrace's season
    // (knitted in the snow).
    const int dress = golfer.seasonDress();
    golfer.setSeasonDress( m_season );
    golfer.setParty( feastActive( FeastE::BIRTHDAY ) );
    for ( size_t i = 0; i < m_golfers.size() && i < 3; ++i )
    {
        const CharacterS &c = character( m_golfers[i] );
        SwingPoseS        pose;
        pose.m_putt = true;
        pose.m_clubKind = 3;
        pose.m_react = 1.0f;
        const float wave = i < m_waveAt.size() ? m_waveAt[i] : -1.0f;
        pose.m_reaction = wave >= 0.0f ? ReactionE::WAVE : ReactionE::NOD;
        pose.m_reactClock = wave >= 0.0f ? wave : 3.0f;
        golfer.poseOther( pose, c );
        const Vector3 g = p.m_golferAt[i];
        Vector3       f = Vector3Normalize( Vector3{ -1.3f - g.x, 0.0f, -2.6f - g.z } );
        f = turnY( f, 0.25f * ( static_cast<float>( i ) - 1.0f ) );
        const Vector3 fx = { f.z, 0.0f, -f.x };
        Matrix        m = MatrixIdentity();
        m.m0 = fx.x, m.m1 = fx.y, m.m2 = fx.z, m.m4 = 0, m.m5 = 1, m.m6 = 0, m.m8 = f.x, m.m9 = f.y, m.m10 = f.z;
        m.m12 = g.x, m.m13 = g.y, m.m14 = g.z;
        golfer.draw( r, MatrixMultiply( m, m_world ), c );
    }
    golfer.setSeasonDress( dress );
    golfer.setParty( false );
}

void Clubhouse::drawBoard( const Ui &ui, const Camera3D &cam ) const
{
    if ( !m_placed || !m_parts ) return;
    const int     w = GetScreenWidth(), h = GetScreenHeight();
    Vector2       c[4];
    for ( int i = 0; i < 4; ++i ) c[i] = GetWorldToScreenEx( at( m_parts->m_board[i] ), cam, w, h );
    // The board faces the camera: its picture is near a rectangle; draw in the box of its corners.
    const float   x0 = std::min( c[0].x, c[3].x ), x1 = std::max( c[1].x, c[2].x ), y0 = std::min( c[0].y, c[1].y ), y1 = std::max( c[2].y, c[3].y );
    const float   bw = x1 - x0, bh = y1 - y0;
    if ( bw < 20.0f || bh < 14.0f || x1 < 0.0f || x0 > w ) return;
    const float   dim = m_evening ? 0.55f : 1.0f;
    auto          shade = [&]( Color k ) { return Color{ static_cast<unsigned char>( k.r * dim ), static_cast<unsigned char>( k.g * dim ), static_cast<unsigned char>( k.b * dim ), k.a }; };
    auto          pin = [&]( float x, float y, Color k )
    {
        DrawCircleV( { x, y }, bw * 0.018f, shade( k ) );
        DrawCircleV( { x - bw * 0.005f, y - bw * 0.005f }, bw * 0.007f, shade( { 255, 255, 255, 200 } ) );
    };
    // The notes: a line of scribble each, an icon.
    const Color   paper[3] = { { 255, 244, 170, 255 }, { 200, 228, 250, 255 }, { 214, 240, 200, 255 } };
    const float   spots[3] = { 0.18f, 0.45f, 0.73f };
    for ( int i = 0; i < 3; ++i )
    {
        const float nx = x0 + bw * ( spots[i] - 0.11f ), ny = y0 + bh * 0.06f, nw = bw * 0.22f, nh = bh * 0.4f;
        DrawRectangleRec( { nx, ny, nw, nh }, shade( paper[i] ) );
        for ( int l = 0; l < 3; ++l )
            DrawLineEx( { nx + nw * 0.15f, ny + nh * ( 0.5f + 0.15f * l ) }, { nx + nw * ( 0.85f - 0.15f * ( l % 2 ) ), ny + nh * ( 0.5f + 0.15f * l ) }, std::max( 1.0f, bh * 0.012f ),
                        shade( { 110, 100, 96, 200 } ) );
        const Vector2 ic = { nx + nw * 0.5f, ny + nh * 0.28f };
        const float   s = nh * 0.13f;
        if ( i == 0 ) DrawCircleV( ic, s, shade( { 240, 190, 60, 255 } ) );
        if ( i == 1 ) DrawRectangleRec( { ic.x - s, ic.y - s, s * 2.0f, s * 1.8f }, shade( { 220, 80, 90, 255 } ) );
        if ( i == 2 ) DrawTriangle( { ic.x - s * 0.3f, ic.y - s }, { ic.x - s * 0.3f, ic.y + s * 0.2f }, { ic.x + s, ic.y - s * 0.4f }, shade( { 220, 80, 90, 255 } ) );
        pin( nx + nw * 0.5f, ny + nh * 0.05f, i == 0 ? Color{ 220, 80, 80, 255 } : i == 1 ? Color{ 80, 140, 220, 255 } : Color{ 90, 180, 100, 255 } );
    }
    // The polaroids: the last photos (or two blank cards), the newest dropping in when it is new.
    for ( int i = 0; i < 2; ++i )
    {
        const float cw = bw * 0.27f, ch = cw * 1.12f;
        float       cx = x0 + bw * ( i == 0 ? 0.28f : 0.7f ), cy = y0 + bh * 0.72f;
        float       k = 1.0f;
        if ( i == 0 && m_pinAge < 0.45f )
        {
            const float t = m_pinAge / 0.45f;
            k = 1.0f + 0.5f * ( 1.0f - t );
            cy -= bh * 0.5f * ( 1.0f - t * t );
        }
        const float rot = i == 0 ? -4.0f : 3.0f;
        DrawRectanglePro( { cx + bw * 0.01f, cy + bh * 0.015f, cw * k, ch * k }, { cw * k * 0.5f, ch * k * 0.5f }, rot, { 40, 30, 20, 70 } );
        DrawRectanglePro( { cx, cy, cw * k, ch * k }, { cw * k * 0.5f, ch * k * 0.5f }, rot, shade( { 252, 252, 246, 255 } ) );
        const float iw = cw * k * 0.84f, ih = iw * 0.78f;
        if ( i < static_cast<int>( m_photos.size() ) && m_photos[static_cast<size_t>( i )].m_tex.id > 0 )
        {
            const Texture2D &t = m_photos[static_cast<size_t>( i )].m_tex;
            const float      srcW = std::min( static_cast<float>( t.width ), t.height / 0.78f ), srcH = srcW * 0.78f;
            DrawTexturePro( t, { ( t.width - srcW ) * 0.5f, ( t.height - srcH ) * 0.5f, srcW, srcH }, { cx, cy - ch * k * 0.08f, iw, ih }, { iw * 0.5f, ih * 0.5f }, rot, shade( WHITE ) );
        }
        else
            DrawRectanglePro( { cx, cy - ch * k * 0.08f, iw, ih }, { iw * 0.5f, ih * 0.5f }, rot, shade( { 150, 196, 220, 255 } ) );
        pin( cx, cy - ch * k * 0.46f, { 240, 200, 70, 255 } );
    }
    (void)ui;
}

void Clubhouse::refreshPhotos()
{
    if ( m_photoJob.valid() ) return;
    const std::string base = dataDir();
    m_photoJob = std::async( std::launch::async,
                             [base]()
                             {
                                 namespace fs = std::filesystem;
                                 std::vector<DecodedS> out;
                                 std::error_code       ec;
                                 const fs::path        dir = fs::path( std::u8string( base.begin(), base.end() ) ) / "photos";
                                 std::vector<std::string> files;
                                 for ( fs::directory_iterator it( dir, ec ), end; !ec && it != end; it.increment( ec ) )
                                     if ( it->is_regular_file( ec ) && it->path().extension() == ".png" )
                                     {
                                         const std::u8string u = it->path().u8string();
                                         files.emplace_back( u.begin(), u.end() );
                                     }
                                 std::sort( files.begin(), files.end() );   // the names carry the date and time
                                 for ( size_t i = 0; i < files.size() && i < 4; ++i )
                                 {
                                     DecodedS d;
                                     d.m_file = files[files.size() - 1 - i];
                                     d.m_image = LoadImage( d.m_file.c_str() );
                                     if ( d.m_image.data && d.m_image.width > 320 )
                                         ImageResize( &d.m_image, 320, std::max( 1, d.m_image.height * 320 / d.m_image.width ) );
                                     out.push_back( d );
                                 }
                                 return out;
                             } );
}

void Clubhouse::unload()
{
    if ( m_build.valid() ) m_build.get();
    if ( m_photoJob.valid() )
    {
        for ( DecodedS &d : m_photoJob.get() )
            if ( d.m_image.data ) UnloadImage( d.m_image );
    }
    for ( PhotoS &p : m_photos )
        if ( p.m_tex.id > 0 ) UnloadTexture( p.m_tex );
    m_photos.clear();
    if ( m_parts && m_uploaded ) m_parts->release();
    m_parts.reset();
    m_uploaded = false;
    m_placed = false;
}

}   // namespace evergreen
