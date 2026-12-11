/**
 * @file GameHud.cpp
 * @brief The HUD's registry and its built-in elements: the hole panel, the flyover's name plate, the wind sock, the
 *        shot panel with its club and lie pictograms and the height to the pin, the swing meter, the minimap, the shot
 *        tags, the distance read-out, the markers' labels, the banners with their confetti and vignette, the replay
 *        and slow-motion badges, the hints, the photo mode's help.
 * @author Rene Weller
 */
#include "GameHud.h"

#include "Clubs.h"
#include "Lang.h"
#include "Showcase.h"
#include "Weather.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace evergreen
{

namespace
{

/** @brief A registered element. */
struct ElementS
{
    const char *m_id;
    int         m_order;
    HudDrawFn   m_fn;
};

/** @return the elements */
std::vector<ElementS> &elements()
{
    static std::vector<ElementS> e;
    return e;
}

const Color Ink = { 52, 46, 40, 255 };          ///< dark warm text on light panels
const Color Paper = { 252, 247, 236, 225 };     ///< the panels: warm cream
const Color Soft = { 120, 108, 96, 255 };       ///< secondary text
const Color Leaf = { 96, 168, 84, 255 };        ///< friendly green
const Color Sun = { 246, 186, 72, 255 };        ///< warm gold
const Color Berry = { 222, 98, 86, 255 };       ///< soft red
const Color Sky = { 80, 140, 210, 255 };        ///< calm blue

/** @return pixels for design pixels */
float S( float v )
{
    return v * Ui::scale();
}

/** @return a colour with its alpha scaled */
Color fade( Color c, float a )
{
    c.a = static_cast<unsigned char>( clampf( c.a * a, 0.0f, 255.0f ) );
    return c;
}

/** @return the HUD is quiet now (the flyover, a replay): only the essentials */
bool quiet( const HudContextS &h )
{
    return h.m_intro >= 0.0f || ( h.m_show && h.m_show->replaying() );
}

/** @return an elastic pop 0 -> 1 with a small overshoot */
float pop( float t )
{
    if ( t <= 0.0f ) return 0.0f;
    if ( t >= 1.0f ) return 1.0f;
    return 1.0f + std::pow( 2.0f, -9.0f * t ) * std::sin( ( t * 9.0f - 0.75f ) * 2.0944f ) * 0.9f - std::pow( 1.0f - t, 6.0f ) * 0.0f;
}

/** @brief A soft rounded rectangle with a slightly darker rim. */
void pill( Rectangle r, Color fill, Color rim )
{
    DrawRectangleRounded( r, 0.5f, 10, fill );
    DrawRectangleRoundedLinesEx( r, 0.5f, 10, S( 2 ), rim );
}

/** @brief An arrow up or down (the font has no arrow glyphs). */
void arrow( Vector2 c, float size, bool up, Color col )
{
    const float d = up ? -1.0f : 1.0f;
    const Vector2 tip = { c.x, c.y + d * size * 0.55f }, l = { c.x - size * 0.45f, c.y }, r = { c.x + size * 0.45f, c.y };
    if ( up ) DrawTriangle( tip, l, r, col );
    else DrawTriangle( tip, r, l, col );
    DrawRectangleRec( { c.x - size * 0.14f, up ? c.y : c.y - size * 0.45f, size * 0.28f, size * 0.45f }, col );
}

// ------------------------------------------------------------------------------------------------ the hole

/** @brief The hole: number, name, par, length, strokes, the round so far. */
void holePanel( const HudContextS &h )
{
    if ( !h.m_hole || quiet( h ) ) return;
    const Ui &ui = *h.m_ui;
    const bool many = h.m_playerCount > 1 && h.m_golfer;
    ui.panel( { S( 20 ), S( 18 ), S( 300 ), S( many ? 144 : 112 ) }, Paper );
    ui.text( TextFormat( L( "Loch %d", "Hole %d" ), h.m_holeNumber ), S( 36 ), S( 26 ), S( 30 ), Ink, AlignE::LEFT, false );
    ui.text( holeName( *h.m_hole ), S( 140 ), S( 31 ), S( 22 ), Soft, AlignE::LEFT, false );
    ui.text( TextFormat( "Par %d  ·  %.0f m", h.m_hole->m_par, holeLength( *h.m_hole ) ), S( 36 ), S( 62 ), S( 22 ), Ink, AlignE::LEFT, false );
    int total = 0, par = 0;
    if ( h.m_round )
    {
        total = h.m_round->total( h.m_player );
        par = h.m_round->parSoFar( h.m_player );
    }
    const int   diff = total - par;
    const char *round = diff == 0 ? "E" : TextFormat( "%+d", diff );
    ui.text( TextFormat( L( "Schlag %d", "Stroke %d" ), h.m_strokes + ( h.m_flying ? 0 : 1 ) ), S( 36 ), S( 92 ), S( 22 ), Ink, AlignE::LEFT, false );
    ui.text( TextFormat( L( "Runde %s", "Round %s" ), round ), S( 304 ), S( 92 ), S( 22 ), diff <= 0 ? Leaf : Soft, AlignE::RIGHT, false );
    if ( many )
    {
        // Whose turn it is: a dot in the golfer's colour and the name.
        DrawCircleV( { S( 46 ), S( 136 ) }, S( 9 ), h.m_golfer->m_shirt );
        DrawCircleLinesV( { S( 46 ), S( 136 ) }, S( 9 ), Ink );
        ui.text( TextFormat( L( "%s ist dran", "%s to play" ), h.m_golfer->m_name.c_str() ), S( 64 ), S( 123 ), S( 22 ), Ink, AlignE::LEFT, false );
    }
}

/** @brief The flyover's name plate: "Loch 7 · Kleine Lichtung · Par 3 · 127 m", sliding in and out. */
void introPlate( const HudContextS &h )
{
    if ( h.m_intro < 0.0f || !h.m_hole ) return;
    const Ui   &ui = *h.m_ui;
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float t = h.m_intro;
    const float in = smooth01( ( t - 0.04f ) / 0.12f ), out = 1.0f - smooth01( ( t - 0.78f ) / 0.12f );
    const float a = in * out;
    if ( a <= 0.0f ) return;
    const std::string name = holeName( *h.m_hole );
    const std::string facts = TextFormat( "Par %d  ·  %.0f m", h.m_hole->m_par, holeLength( *h.m_hole ) );
    const float wName = ui.width( name, S( 40 ) ), wFacts = ui.width( facts, S( 24 ) );
    const float w = std::max( wName, wFacts ) + S( 150 ), hh = S( 104 );
    const float x = S( 56 ) - ( 1.0f - in ) * S( 120 ), y = H - S( 170 );
    // The plate: cream with a green band, the hole's number in a round badge.
    DrawRectangleRounded( { x + S( 4 ), y + S( 6 ), w, hh }, 0.3f, 10, fade( { 0, 0, 0, 70 }, a ) );
    DrawRectangleRounded( { x, y, w, hh }, 0.3f, 10, fade( { 252, 247, 236, 240 }, a ) );
    DrawRectangleRounded( { x, y + hh - S( 12 ), w, S( 12 ) }, 0.9f, 6, fade( { 110, 176, 92, 255 }, a ) );
    const Vector2 c = { x + S( 58 ), y + hh * 0.5f - S( 4 ) };
    DrawCircleV( c, S( 38 ), fade( { 96, 160, 80, 255 }, a ) );
    DrawCircleV( c, S( 33 ), fade( { 252, 247, 236, 255 }, a ) );
    ui.text( TextFormat( "%d", h.m_holeNumber ), c.x, c.y - S( 24 ), S( 46 ), fade( Ink, a ), AlignE::CENTER, false );
    ui.text( TextFormat( L( "Loch %d", "Hole %d" ), h.m_holeNumber ), x + S( 112 ), y + S( 6 ), S( 22 ), fade( Soft, a ), AlignE::LEFT, false );
    ui.text( name, x + S( 112 ), y + S( 26 ), S( 40 ), fade( Ink, a ), AlignE::LEFT, false );
    ui.text( facts, x + S( 112 ), y + S( 66 ), S( 24 ), fade( { 80, 130, 70, 255 }, a ), AlignE::LEFT, false );
    if ( !h.m_demo )
        ui.text( h.m_gamepad ? L( "A: überspringen", "A: skip" ) : L( "Leertaste: überspringen", "Space: skip" ), W - S( 30 ), H - S( 44 ), S( 20 ),
                 fade( { 255, 255, 255, 220 }, a ), AlignE::RIGHT );
}

/** @brief A standing note: why the ball lies where it lies (penalties), and what a take-back would cost. */
void noteBar( const HudContextS &h )
{
    if ( h.m_note.empty() || ( !h.m_aiming && !h.m_swinging ) ) return;
    const Ui   &ui = *h.m_ui;
    const float W = static_cast<float>( GetScreenWidth() );
    const float w = std::min( W - S( 60 ), ui.width( h.m_note, S( 24 ) ) + S( 60 ) );
    ui.panel( { W * 0.5f - w * 0.5f, S( 126 ), w, S( 46 ) }, { 255, 244, 214, 235 } );
    ui.text( h.m_note, W * 0.5f, S( 135 ), S( 24 ), Ink, AlignE::CENTER, false );
}

// ------------------------------------------------------------------------------------------------ the wind

/** @brief The wind: a striped wind sock turned as the camera looks, filling with the speed, fluttering in gusts. */
void windGauge( const HudContextS &h )
{
    if ( quiet( h ) ) return;
    const Ui     &ui = *h.m_ui;
    const float   w = static_cast<float>( GetScreenWidth() );
    const Vector2 c = { w * 0.5f, S( 62 ) };
    ui.panel( { c.x - S( 70 ), S( 18 ), S( 140 ), S( 100 ) }, Paper );
    const float speed = std::sqrt( h.m_wind.x * h.m_wind.x + h.m_wind.z * h.m_wind.z );
    // The wind's direction relative to where the camera looks: up the screen is away from the camera.
    const float   a = std::atan2( h.m_wind.x, h.m_wind.z ) - h.m_cameraYaw;
    Vector2       d = { -std::sin( a ), -std::cos( a ) };
    const float   t = static_cast<float>( GetTime() );
    // A ground disc with a compass tick away from the camera, the pole in its middle.
    const Vector2 o = { c.x, c.y - S( 6 ) };
    DrawEllipse( static_cast<int>( o.x ), static_cast<int>( o.y ), S( 34 ), S( 30 ), { 226, 234, 236, 255 } );
    DrawEllipseLines( static_cast<int>( o.x ), static_cast<int>( o.y ), S( 34 ), S( 30 ), { 200, 210, 214, 255 } );
    DrawTriangle( { o.x, o.y - S( 30 ) }, { o.x - S( 5 ), o.y - S( 22 ) }, { o.x + S( 5 ), o.y - S( 22 ) }, { 170, 184, 190, 255 } );
    // The sock: five rings, red and white; how far it stands out follows the speed, the tip flutters.
    const float fill = clampf( speed / 8.0f, 0.12f, 1.0f );
    const float flutter = std::sin( t * ( 5.0f + speed ) ) * ( 0.12f + 0.08f * fill ) * ( 1.0f - 0.4f * fill );
    const int   rings = 5;
    const float len = S( 54 ) * ( 0.55f + 0.45f * fill );
    Vector2     prev = o;
    float       r0 = S( 9 );
    for ( int k = 0; k < rings; ++k )
    {
        const float   f = static_cast<float>( k + 1 ) / rings;
        // The weaker the wind, the more the sock hangs (towards the bottom of the screen) and swings.
        const float   sway = flutter * f * f;
        const Vector2 dir = Vector2Normalize( Vector2{ d.x + sway * d.y, d.y - sway * d.x } * fill + Vector2{ 0.0f, 1.0f } * ( 1.0f - fill ) * 0.9f );
        const Vector2 next = prev + dir * ( len / rings );
        const float   r1 = S( 9 ) * ( 1.0f - 0.45f * f );
        const Vector2 n = { -dir.y, dir.x };
        const Color   col = k % 2 == 0 ? Color{ 230, 96, 74, 255 } : Color{ 250, 248, 242, 255 };
        DrawTriangle( prev + n * r0, prev - n * r0, next - n * r1, col );
        DrawTriangle( prev + n * r0, next - n * r1, next + n * r1, col );
        DrawTriangle( prev - n * r0, prev + n * r0, next - n * r1, col );
        DrawTriangle( prev + n * r0, next + n * r1, next - n * r1, col );
        prev = next;
        r0 = r1;
    }
    DrawCircleV( o, S( 4 ), Ink );
    ui.text( TextFormat( "%s m/s", number( speed, 1 ).c_str() ), c.x, S( 92 ), S( 20 ), Ink, AlignE::CENTER, false );
}

// ------------------------------------------------------------------------------------------------ the shot

/** @brief The club's silhouette (wood, iron, wedge, putter). */
void clubIcon( Vector2 c, float s, ClubKindE kind, Color col )
{
    // The shaft from the top right down to the head.
    const Vector2 top = { c.x + s * 0.35f, c.y - s * 0.5f }, heel = { c.x - s * 0.05f, c.y + s * 0.32f };
    DrawLineEx( top, heel, s * 0.07f, col );
    DrawRectangleRounded( { top.x - s * 0.06f, top.y - s * 0.04f, s * 0.12f, s * 0.26f }, 0.5f, 4, col );   // the grip
    switch ( kind )
    {
    case ClubKindE::WOOD: DrawEllipse( static_cast<int>( heel.x - s * 0.16f ), static_cast<int>( heel.y + s * 0.06f ), s * 0.24f, s * 0.15f, col ); break;
    case ClubKindE::PUTTER: DrawRectangleRounded( { heel.x - s * 0.42f, heel.y - s * 0.02f, s * 0.46f, s * 0.13f }, 0.4f, 4, col ); break;
    case ClubKindE::WEDGE:
        DrawTriangle( { heel.x + s * 0.02f, heel.y - s * 0.06f }, { heel.x - s * 0.40f, heel.y + s * 0.18f }, { heel.x + s * 0.02f, heel.y + s * 0.16f }, col );
        break;
    default:
        DrawTriangle( { heel.x + s * 0.02f, heel.y - s * 0.04f }, { heel.x - s * 0.38f, heel.y + s * 0.10f }, { heel.x + s * 0.02f, heel.y + s * 0.15f }, col );
        DrawRectangleRec( { heel.x - s * 0.38f, heel.y + s * 0.10f, s * 0.40f, s * 0.05f }, col );
        break;
    }
}

/** @brief The lie as a little picture: the ball on a tee, short grass, long grass, sand, the green, gravel, woods. */
void lieIcon( Vector2 c, float s, SurfaceE lie )
{
    const Color   grass = { 110, 176, 84, 255 }, dark = { 70, 130, 60, 255 }, sand = { 232, 208, 150, 255 }, ball = { 252, 252, 250, 255 };
    const Vector2 b = { c.x, c.y + s * 0.08f };
    const float   br = s * 0.14f;
    DrawCircleV( c, s * 0.5f, { 236, 240, 228, 255 } );
    auto blades = [&]( int n, float hgt, Color col )
    {
        for ( int k = 0; k < n; ++k )
        {
            const float x = c.x - s * 0.36f + s * 0.72f * ( k + 0.5f ) / n;
            DrawTriangle( { x - s * 0.035f, c.y + s * 0.3f }, { x + s * 0.035f, c.y + s * 0.3f }, { x + ( k % 2 ? 1.0f : -1.0f ) * s * 0.03f, c.y + s * 0.3f - hgt },
                          col );
        }
    };
    switch ( lie )
    {
    case SurfaceE::TEE:
        DrawRectangleRec( { c.x - s * 0.36f, c.y + s * 0.28f, s * 0.72f, s * 0.08f }, grass );
        DrawTriangle( { c.x - s * 0.06f, c.y + s * 0.02f }, { c.x, c.y + s * 0.3f }, { c.x + s * 0.06f, c.y + s * 0.02f }, { 236, 200, 120, 255 } );
        DrawCircleV( { c.x, c.y - s * 0.1f }, br, ball );
        DrawCircleLinesV( { c.x, c.y - s * 0.1f }, br, { 150, 150, 150, 255 } );
        return;
    case SurfaceE::BUNKER:
        DrawEllipse( static_cast<int>( c.x ), static_cast<int>( c.y + s * 0.26f ), s * 0.4f, s * 0.12f, sand );
        DrawCircleV( { b.x, b.y + s * 0.08f }, br, ball );
        DrawEllipse( static_cast<int>( c.x ), static_cast<int>( c.y + s * 0.3f ), s * 0.34f, s * 0.06f, sand );
        return;
    case SurfaceE::WATER:
        for ( int k = 0; k < 3; ++k )
            DrawRectangleRounded( { c.x - s * 0.34f + k * s * 0.08f, c.y - s * 0.1f + k * s * 0.16f, s * 0.6f, s * 0.07f }, 0.9f, 4, { 110, 170, 220, 255 } );
        return;
    case SurfaceE::PATH:
        for ( int k = 0; k < 7; ++k ) DrawCircleV( { c.x - s * 0.3f + k * s * 0.1f, c.y + s * 0.3f - ( k % 2 ) * s * 0.04f }, s * 0.04f, { 190, 170, 140, 255 } );
        DrawCircleV( { b.x, b.y + s * 0.04f }, br, ball );
        return;
    case SurfaceE::PUTTING_GREEN:
    case SurfaceE::FRINGE:
        DrawRectangleRounded( { c.x - s * 0.38f, c.y + s * 0.24f, s * 0.76f, s * 0.1f }, 0.9f, 4, lie == SurfaceE::FRINGE ? dark : grass );
        DrawLineEx( { c.x + s * 0.22f, c.y + s * 0.26f }, { c.x + s * 0.22f, c.y - s * 0.34f }, s * 0.04f, { 90, 90, 90, 255 } );
        DrawTriangle( { c.x + s * 0.22f, c.y - s * 0.34f }, { c.x + s * 0.22f, c.y - s * 0.16f }, { c.x + s * 0.42f, c.y - s * 0.25f }, Berry );
        DrawCircleV( { c.x - s * 0.12f, c.y + s * 0.12f }, br, ball );
        DrawCircleLinesV( { c.x - s * 0.12f, c.y + s * 0.12f }, br, { 150, 150, 150, 255 } );
        return;
    case SurfaceE::FOREST:
        DrawTriangle( { c.x + s * 0.2f, c.y - s * 0.42f }, { c.x - s * 0.02f, c.y + s * 0.12f }, { c.x + s * 0.42f, c.y + s * 0.12f }, dark );
        DrawRectangleRec( { c.x + s * 0.17f, c.y + s * 0.1f, s * 0.06f, s * 0.2f }, { 120, 84, 52, 255 } );
        DrawCircleV( { c.x - s * 0.18f, c.y + s * 0.2f }, br, ball );
        blades( 4, s * 0.12f, grass );
        return;
    default:
    {
        const bool rough = lie == SurfaceE::ROUGH || lie == SurfaceE::OB;
        const bool semi = lie == SurfaceE::SEMIROUGH;
        DrawRectangleRec( { c.x - s * 0.36f, c.y + s * 0.26f, s * 0.72f, s * 0.08f }, grass );
        DrawCircleV( { b.x, b.y + s * 0.04f }, br, ball );
        DrawCircleLinesV( { b.x, b.y + s * 0.04f }, br, { 150, 150, 150, 255 } );
        if ( rough ) blades( 9, s * 0.36f, dark );
        else if ( semi ) blades( 7, s * 0.2f, grass );
        else blades( 9, s * 0.07f, grass );
        return;
    }
    }
}

/** @brief The shot: club, type, carry, lie, distance to the pin, the height to it, power shots. */
void shotPanel( const HudContextS &h )
{
    if ( !h.m_setup || ( !h.m_aiming && !h.m_swinging ) ) return;
    const Ui   &ui = *h.m_ui;
    const float H = static_cast<float>( GetScreenHeight() );
    const float x = S( 20 ), y = H - S( 186 );
    ui.panel( { x, y, S( 300 ), S( 166 ) }, Paper );
    const ClubKindE kind = club( h.m_setup->m_club ).m_kind;
    clubIcon( { x + S( 36 ), y + S( 30 ) }, S( 44 ), kind, { 90, 82, 74, 255 } );
    const float typeW = ui.width( shotTypeName( h.m_setup->m_type ), S( 22 ) );
    float       nameSize = S( 32 );
    while ( nameSize > S( 18 ) && ui.width( clubName( h.m_setup->m_club ), nameSize ) > S( 210 ) - typeW ) nameSize -= S( 1 );
    ui.text( clubName( h.m_setup->m_club ), x + S( 64 ), y + S( 10 ) + ( S( 32 ) - nameSize ) * 0.5f, nameSize, Ink, AlignE::LEFT, false );
    ui.text( shotTypeName( h.m_setup->m_type ), x + S( 284 ), y + S( 18 ), S( 22 ), Leaf, AlignE::RIGHT, false );
    const bool putt = h.m_setup->m_type == ShotTypeE::PUTT;
    ui.text( TextFormat( putt ? L( "Reichweite %.0f m", "Range %.0f m" ) : L( "Weite ~%.0f m", "Carry ~%.0f m" ), h.m_carry ),
             x + S( 16 ), y + S( 52 ), S( 22 ), Ink, AlignE::LEFT, false );
    ui.text( TextFormat( L( "Fahne %s m", "Pin %s m" ), number( h.m_distance, h.m_distance < 20.0f ? 1 : 0 ).c_str() ),
             x + S( 284 ), y + S( 52 ), S( 22 ), Ink, AlignE::RIGHT, false );
    // The height to the pin: an arrow and the metres.
    const float dz = h.m_pin.y - h.m_ball.y;
    if ( std::fabs( dz ) >= ( putt ? 0.15f : 1.0f ) )
    {
        const std::string t = putt ? TextFormat( "%s m", number( std::fabs( dz ), 2 ).c_str() ) : TextFormat( "%.0f m", std::fabs( dz ) );
        const float       tw = ui.width( t, S( 20 ) );
        const Color       col = dz > 0.0f ? Color{ 200, 120, 60, 255 } : Color{ 70, 130, 190, 255 };
        arrow( { x + S( 270 ) - tw - S( 10 ), y + S( 92 ) }, S( 16 ), dz > 0.0f, col );
        ui.text( t, x + S( 284 ), y + S( 82 ), S( 20 ), col, AlignE::RIGHT, false );
    }
    lieIcon( { x + S( 30 ), y + S( 92 ) }, S( 28 ), h.m_lie );
    ui.text( surfaceName( h.m_lie ), x + S( 52 ), y + S( 82 ), S( 20 ), Soft, AlignE::LEFT, false );
    if ( !putt )
    {
        const Color pc = h.m_setup->m_powerShot ? Berry : Soft;
        ui.text( TextFormat( L( "Power-Schlag: %s (%d übrig)", "Power shot: %s (%d left)" ),
                             h.m_setup->m_powerShot ? L( "an", "on" ) : L( "aus", "off" ), h.m_powerShots ),
                 x + S( 16 ), y + S( 110 ), S( 20 ), pc, AlignE::LEFT, false );
    }
    if ( h.m_golfer ) ui.text( h.m_golfer->m_name, x + S( 16 ), y + S( 136 ), S( 20 ), Soft, AlignE::LEFT, false );
}

/** @brief The impact point on the ball (spin). */
void impactBall( const HudContextS &h )
{
    if ( !h.m_setup || !h.m_aiming || h.m_setup->m_type == ShotTypeE::PUTT ) return;
    const float   H = static_cast<float>( GetScreenHeight() );
    const Vector2 c = { S( 370 ), H - S( 104 ) };
    DrawCircleV( c, S( 40 ), { 60, 50, 40, 60 } );
    DrawCircleV( c, S( 36 ), { 250, 250, 246, 255 } );
    DrawCircleLinesV( c, S( 36 ), { 180, 170, 160, 255 } );
    DrawLineV( { c.x - S( 36 ), c.y }, { c.x + S( 36 ), c.y }, { 220, 214, 204, 255 } );
    DrawLineV( { c.x, c.y - S( 36 ) }, { c.x, c.y + S( 36 ) }, { 220, 214, 204, 255 } );
    const Vector2 p = { c.x + h.m_setup->m_impact.x * S( 30 ), c.y - h.m_setup->m_impact.y * S( 30 ) };
    DrawCircleV( p, S( 7 ), Berry );
    const Vector2 i = h.m_setup->m_impact;
    const char   *label = i.y > 0.35f ? L( "Topspin", "Topspin" ) : i.y < -0.35f ? L( "Rückspin", "Backspin" ) : "";
    const char   *side = i.x < -0.35f ? "Draw" : i.x > 0.35f ? "Fade" : "";
    h.m_ui->text( TextFormat( "%s %s", label, side ), c.x, c.y + S( 42 ), S( 17 ), { 255, 255, 255, 230 }, AlignE::CENTER );
}

/** @brief The three-click meter: clear zones, the recommended power, a flash for a perfect strike. */
void swingMeter( const HudContextS &h )
{
    if ( !h.m_meter || !h.m_setup ) return;
    const SwingMeter &m = *h.m_meter;
    // After the strike it stays a moment (the result shows on it), then slides away.
    const float after = h.m_flying && h.m_show && !h.m_result ? h.m_show->tagAge() : 99.0f;
    if ( !h.m_aiming && !h.m_swinging && after > 0.9f ) return;
    const float       slide = after < 99.0f ? smooth01( ( after - 0.6f ) / 0.3f ) : 0.0f;
    const float       W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float       bw = S( 560 ), bh = S( 34 ), x0 = W * 0.5f - bw * 0.5f, y = H - S( 108 ) + slide * S( 140 );
    const float       lo = -0.3f, hi = 1.0f;
    auto              X = [&]( float v ) { return x0 + ( v - lo ) / ( hi - lo ) * bw; };
    h.m_ui->panel( { x0 - S( 14 ), y - S( 16 ), bw + S( 28 ), bh + S( 48 ) }, Paper );
    // The bar: a soft gradient from the impact line to full power, ticks every quarter.
    DrawRectangleRounded( { x0, y, bw, bh }, 0.4f, 8, { 236, 228, 214, 255 } );
    DrawRectangleGradientH( static_cast<int>( X( 0.0f ) ), static_cast<int>( y + S( 4 ) ), static_cast<int>( X( 1.0f ) - X( 0.0f ) ),
                            static_cast<int>( bh - S( 8 ) ), { 170, 214, 140, 255 }, { 246, 170, 90, 255 } );
    for ( float q : { 0.25f, 0.5f, 0.75f } ) DrawRectangleRec( { X( q ) - S( 1 ), y + S( 4 ), S( 2 ), bh - S( 8 ) }, { 255, 255, 255, 120 } );
    // The accuracy window round the impact line, its perfect middle softly glowing.
    const float w = m.window();
    const float t = static_cast<float>( GetTime() );
    DrawRectangleRounded( { X( -w ), y - S( 3 ), X( w ) - X( -w ), bh + S( 6 ) }, 0.3f, 6, { 96, 168, 84, 210 } );
    const float glow = 0.5f + 0.5f * std::sin( t * 5.0f );
    DrawRectangleRounded( { X( -w * 0.25f ) - S( 3 ), y - S( 6 ), X( w * 0.25f ) - X( -w * 0.25f ) + S( 6 ), bh + S( 12 ) }, 0.4f, 6,
                          fade( { 255, 236, 150, 255 }, 0.25f + 0.25f * glow ) );
    DrawRectangleRec( { X( -w * 0.25f ), y - S( 3 ), X( w * 0.25f ) - X( -w * 0.25f ), bh + S( 6 ) }, Sun );
    DrawRectangleRec( { X( 0.0f ) - S( 1 ), y - S( 6 ), S( 2 ), bh + S( 12 ) }, { 255, 255, 255, 230 } );
    // The recommended power (assist): a blue mark with a line through the bar.
    if ( m.recommend() >= 0.0f && h.m_settings && h.m_settings->m_assists.m_powerMark )
    {
        const float rx = X( m.recommend() );
        DrawRectangleRec( { rx - S( 1 ), y, S( 2 ), bh }, fade( Sky, 0.7f ) );
        DrawTriangle( { rx, y - S( 1 ) }, { rx - S( 9 ), y - S( 15 ) }, { rx + S( 9 ), y - S( 15 ) }, Sky );
    }
    // The power set.
    if ( m.state() == SwingMeter::StateE::FALLING || m.state() == SwingMeter::StateE::DONE )
        DrawRectangleRec( { X( m.power() ) - S( 2 ), y - S( 6 ), S( 4 ), bh + S( 12 ) }, Berry );
    // The marker.
    if ( m.state() != SwingMeter::StateE::IDLE )
    {
        const float mx = X( m.marker() );
        DrawRectangleRounded( { mx - S( 4 ), y - S( 9 ), S( 8 ), bh + S( 18 ) }, 0.5f, 4, Ink );
    }
    h.m_ui->text( TextFormat( "%d%%", static_cast<int>( std::round( m.power() * 100.0f ) ) ), X( 1.0f ), y + bh + S( 4 ), S( 18 ), Soft,
                  AlignE::RIGHT, false );
    // The perfect flash: a burst of light from the window and rays.
    if ( after < 0.9f && h.m_show && h.m_show->tagPerfect() )
    {
        const float   k = 1.0f - after / 0.9f;
        const Vector2 c = { X( 0.0f ), y + bh * 0.5f };
        DrawRectangleRounded( { x0 - S( 14 ), y - S( 16 ), bw + S( 28 ), bh + S( 48 ) }, 0.3f, 8, fade( { 255, 244, 200, 255 }, 0.55f * k * k ) );
        for ( int r = 0; r < 10; ++r )
        {
            const float   a = r * 0.628f + after * 1.5f;
            const Vector2 d = { std::cos( a ), std::sin( a ) };
            const float   r0 = S( 18 ) + after * S( 60 ), r1 = r0 + S( 26 ) * k;
            DrawLineEx( c + d * r0, c + d * r1, S( 4 ) * k, fade( { 255, 226, 120, 255 }, k ) );
        }
        DrawCircleV( c, S( 16 ) * k, fade( { 255, 255, 240, 255 }, k ) );
    }
}

/** @brief The hole from above, the ball and the pin on it. */
void minimap( const HudContextS &h )
{
    if ( !h.m_minimap || h.m_minimap->id == 0 || !h.m_terrain || quiet( h ) ) return;
    const float   W = static_cast<float>( GetScreenWidth() );
    const float   mh = S( 300 ), mw = mh * h.m_minimap->width / std::max( 1, h.m_minimap->height );
    const Vector2 o = { W - S( 20 ) - mw, S( 18 ) };
    h.m_ui->panel( { o.x - S( 6 ), o.y - S( 6 ), mw + S( 12 ), mh + S( 12 ) }, Paper );
    DrawTexturePro( *h.m_minimap, { 0, 0, static_cast<float>( h.m_minimap->width ), static_cast<float>( h.m_minimap->height ) },
                    { o.x, o.y, mw, mh }, { 0, 0 }, 0.0f, WHITE );
    const Vector2 lo = h.m_terrain->gridMin(), hi = h.m_terrain->gridMax();
    auto          at = [&]( Vector3 p )
    { return Vector2{ o.x + ( hi.x - p.x ) / ( hi.x - lo.x ) * mw, o.y + ( hi.y - p.z ) / ( hi.y - lo.y ) * mh }; };
    const Vector2 pin = at( h.m_pin ), ball = at( h.m_ball );
    DrawLineEx( pin, { pin.x, pin.y - S( 10 ) }, S( 2 ), Ink );
    DrawTriangle( { pin.x, pin.y - S( 10 ) }, { pin.x, pin.y - S( 5 ) }, { pin.x + S( 7 ), pin.y - S( 7.5f ) }, Berry );
    if ( h.m_aiming )
    {
        const Vector2 d = { -std::sin( h.m_aim ), -std::cos( h.m_aim ) };
        const float   len = h.m_carry / ( hi.y - lo.y ) * mh;
        DrawLineEx( ball, { ball.x + d.x * len, ball.y + d.y * len }, S( 2 ), { 255, 255, 255, 200 } );
    }
    for ( int i = 0; i < h.m_playerCount - 1 && i < 3; ++i )
    {
        const HudContextS::OtherS &ot = h.m_others[i];
        if ( ot.m_finished ) continue;
        const Vector2 p = at( ot.m_pos );
        DrawCircleV( p, S( 4 ), ot.m_color );
        DrawCircleLinesV( p, S( 4 ), Ink );
    }
    DrawCircleV( ball, S( 5 ), WHITE );
    DrawCircleLinesV( ball, S( 5 ), Ink );
}

// ------------------------------------------------------------------------------------------------ feedback

/** @brief The shot's tag ("Perfekt!", "Gut!", "Dünn getroffen"): a pill that pops up over the meter. */
void shotTag( const HudContextS &h )
{
    if ( !h.m_show || h.m_show->tagText().empty() || quiet( h ) ) return;
    const Showcase &s = *h.m_show;
    const float     age = s.tagAge();
    if ( age > 2.4f ) return;
    const Ui   &ui = *h.m_ui;
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float in = pop( age / 0.45f ), a = 1.0f - smooth01( ( age - 1.9f ) / 0.5f );
    const float size = S( s.tagPerfect() ? 40 : 32 ) * ( 0.6f + 0.4f * in );
    const float tw = ui.width( s.tagText(), size );
    const float cy = H - S( 190 ) - S( 20 ) * smooth01( age / 0.4f );
    const Rectangle r = { W * 0.5f - tw * 0.5f - S( 26 ), cy - size * 0.62f, tw + S( 52 ), size * 1.3f };
    const Color base = s.tagColor();
    pill( r, fade( { 255, 250, 240, 236 }, a ), fade( base, a ) );
    if ( s.tagPerfect() )
    {
        // A shine sweeping across, little stars at the ends.
        const float sw = std::fmod( age * 1.6f, 1.6f );
        if ( sw < 1.0f )
        {
            const float sx = r.x + r.width * sw;
            DrawRectangleGradientH( static_cast<int>( sx - S( 20 ) ), static_cast<int>( r.y + S( 3 ) ), static_cast<int>( S( 40 ) ), static_cast<int>( r.height - S( 6 ) ),
                                    fade( { 255, 255, 255, 0 }, a ), fade( { 255, 244, 190, 200 }, a ) );
        }
        for ( int k = 0; k < 2; ++k )
        {
            const Vector2 c = { k ? r.x + r.width + S( 12 ) : r.x - S( 12 ), cy - S( 10 ) + std::sin( age * 6.0f + k ) * S( 4 ) };
            const float   sz = S( 12 ) * ( 0.7f + 0.3f * std::sin( age * 9.0f + k * 2.0f ) );
            DrawTriangle( { c.x, c.y - sz }, { c.x - sz * 0.25f, c.y }, { c.x + sz * 0.25f, c.y }, fade( Sun, a ) );
            DrawTriangle( { c.x, c.y + sz }, { c.x + sz * 0.25f, c.y }, { c.x - sz * 0.25f, c.y }, fade( Sun, a ) );
            DrawTriangle( { c.x - sz, c.y }, { c.x, c.y + sz * 0.25f }, { c.x, c.y - sz * 0.25f }, fade( Sun, a ) );
            DrawTriangle( { c.x + sz, c.y }, { c.x, c.y - sz * 0.25f }, { c.x, c.y + sz * 0.25f }, fade( Sun, a ) );
        }
    }
    const Color ink = s.tagPerfect() ? Color{ 196, 132, 30, 255 } : base.r > 200 && base.g > 200 ? Ink : Color{ 70, 140, 60, 255 };
    ui.text( s.tagText(), W * 0.5f, cy - size * 0.5f, size, fade( ink, a ), AlignE::CENTER, false );
    if ( !s.tagSub().empty() ) ui.text( s.tagSub(), W * 0.5f, r.y + r.height + S( 4 ), S( 20 ), fade( { 255, 255, 255, 230 }, a ), AlignE::CENTER );
}

/** @brief The distance read-out: carry counting up in the air, then carry, total and what is left. */
void readout( const HudContextS &h )
{
    if ( !h.m_show || quiet( h ) ) return;
    const Showcase::ReadoutS &r = h.m_show->readout();
    if ( !r.m_show || ( !h.m_flying && !h.m_result ) || r.m_holed || r.m_age < 0.6f ) return;
    const Ui   &ui = *h.m_ui;
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float a = smooth01( ( r.m_age - 0.6f ) / 0.3f );
    struct ItemS
    {
        std::string m_label, m_value;
        bool        m_main;
    };
    std::vector<ItemS> items;
    if ( r.m_putt )
    {
        if ( !r.m_rest ) return;
        items.push_back( { L( "noch", "to go" ), TextFormat( "%s m", number( r.m_toGo, 1 ).c_str() ), true } );
    }
    else
    {
        items.push_back( { "Carry", TextFormat( "%.0f m", r.m_carry ), !r.m_landed } );
        if ( r.m_landed ) items.push_back( { L( "Gesamt", "Total" ), TextFormat( "%.0f m", r.m_total ), !r.m_rest } );
        if ( r.m_rest ) items.push_back( { L( "noch", "to go" ), TextFormat( "%s m", number( r.m_toGo, r.m_toGo < 20.0f ? 1 : 0 ).c_str() ), true } );
    }
    // A lower third at the bottom right: label over value, side by side.
    const float cw = S( 120 ), ch = S( 70 );
    const float w = cw * items.size() + S( 16 );
    const float x = W - S( 24 ) - w, y = H - S( 30 ) - ch - S( 16 );
    ui.panel( { x, y, w, ch + S( 16 ) }, fade( { 34, 52, 40, 200 }, a ) );
    DrawRectangleRec( { x + S( 10 ), y, w - S( 20 ), S( 4 ) }, fade( { 140, 214, 120, 255 }, a ) );
    for ( size_t i = 0; i < items.size(); ++i )
    {
        const float cx = x + S( 8 ) + cw * ( i + 0.5f );
        ui.text( items[i].m_label, cx, y + S( 12 ), S( 18 ), fade( { 200, 220, 196, 255 }, a ), AlignE::CENTER, false );
        ui.text( items[i].m_value, cx, y + S( 34 ), S( items[i].m_main ? 34 : 28 ), fade( items[i].m_main ? Color{ 255, 244, 214, 255 } : Color{ 236, 236, 228, 255 }, a ),
                 AlignE::CENTER, false );
        if ( i > 0 ) DrawRectangleRec( { x + S( 8 ) + cw * i - S( 1 ), y + S( 16 ), S( 2 ), ch - S( 14 ) }, fade( { 255, 255, 255, 60 }, a ) );
    }
}

/** @brief The labels of the longest-drive and course-record markers. */
void markerLabels( const HudContextS &h )
{
    if ( !h.m_show || quiet( h ) ) return;
    for ( const Showcase::MarkerS *m : { &h.m_show->recordMarker(), &h.m_show->driveMarker() } )
    {
        if ( !m->m_on || !m->m_visible ) continue;
        const float tw = h.m_ui->width( m->m_label, S( 18 ) );
        const Vector2 p = m->m_screen;
        if ( p.x < -tw || p.x > GetScreenWidth() + tw || p.y < 0 || p.y > GetScreenHeight() ) continue;
        h.m_ui->panel( { p.x - tw * 0.5f - S( 10 ), p.y - S( 30 ), tw + S( 20 ), S( 26 ) }, fade( m->m_color, 0.9f ) );
        DrawTriangle( { p.x - S( 6 ), p.y - S( 4 ) }, { p.x, p.y + S( 4 ) }, { p.x + S( 6 ), p.y - S( 4 ) }, fade( m->m_color, 0.9f ) );
        h.m_ui->text( m->m_label, p.x, p.y - S( 27 ), S( 18 ), Ink, AlignE::CENTER, false );
    }
}

/** @brief A soft warm vignette while the result shows. */
void vignette( const HudContextS &h )
{
    if ( !h.m_show || h.m_show->vignette() < 0.01f ) return;
    static Texture2D tex = {};
    if ( tex.id == 0 )
    {
        Image img = GenImageGradientRadial( 256, 256, 0.35f, { 40, 24, 12, 0 }, { 40, 24, 12, 255 } );
        tex = LoadTextureFromImage( img );
        UnloadImage( img );
        SetTextureFilter( tex, TEXTURE_FILTER_BILINEAR );
    }
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    DrawTexturePro( tex, { 0, 0, 256, 256 }, { -W * 0.1f, -H * 0.1f, W * 1.2f, H * 1.2f }, { 0, 0 }, 0.0f, fade( WHITE, 0.5f * h.m_show->vignette() ) );
}

/** @brief Splits UTF-8 text into its characters. */
std::vector<std::string> glyphs( const std::string &s )
{
    std::vector<std::string> out;
    for ( size_t i = 0; i < s.size(); )
    {
        const unsigned char c = static_cast<unsigned char>( s[i] );
        const size_t        n = c < 0x80 ? 1 : ( c >> 5 ) == 6 ? 2 : ( c >> 4 ) == 14 ? 3 : 4;
        out.push_back( s.substr( i, n ) );
        i += n;
    }
    return out;
}

/** @brief The big friendly banner: a score with a ribbon and dancing letters, or a calm message. */
void banner( const HudContextS &h )
{
    if ( h.m_photo ) return;
    const bool  own = h.m_show != nullptr;
    const std::string &text = own ? h.m_show->bannerText() : h.m_banner;
    const std::string &sub = own ? h.m_show->bannerSub() : h.m_subBanner;
    const float age = own ? h.m_show->bannerAge() : h.m_bannerAge;
    const Color col = own ? h.m_show->bannerColor() : h.m_bannerColor;
    const bool  score = own && h.m_show->bannerKind() == BannerE::SCORE;
    if ( text.empty() || age > ( score ? 3.4f : 2.6f ) || h.m_intro >= 0.0f ) return;
    if ( own && h.m_show->replaying() ) return;
    const Ui   &ui = *h.m_ui;
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    if ( !score )
    {
        // A message: soft text on a gentle band of shade.
        const float in = smooth01( age / 0.25f ), out = 1.0f - smooth01( ( age - 2.1f ) / 0.5f );
        const float a = in * out;
        const float size = S( 52 ) * ( 1.0f + 0.12f * ( 1.0f - in ) );
        const float tw = std::max( ui.width( text, size ), sub.empty() ? 0.0f : ui.width( sub, S( 26 ) ) );
        const float y = H * 0.24f;
        DrawRectangleGradientH( static_cast<int>( W * 0.5f - tw * 0.5f - S( 140 ) ), static_cast<int>( y - S( 8 ) ), static_cast<int>( tw * 0.5f + S( 140 ) ),
                                static_cast<int>( S( sub.empty() ? 76 : 108 ) ), { 0, 0, 0, 0 }, fade( { 20, 30, 24, 110 }, a ) );
        DrawRectangleGradientH( static_cast<int>( W * 0.5f ), static_cast<int>( y - S( 8 ) ), static_cast<int>( tw * 0.5f + S( 140 ) ),
                                static_cast<int>( S( sub.empty() ? 76 : 108 ) ), fade( { 20, 30, 24, 110 }, a ), { 0, 0, 0, 0 } );
        ui.text( text, W * 0.5f, y, size, fade( col, a ), AlignE::CENTER );
        if ( !sub.empty() ) ui.text( sub, W * 0.5f, y + S( 64 ), S( 26 ), fade( { 255, 255, 255, 240 }, a ), AlignE::CENTER );
        return;
    }
    // A score: a ribbon unrolls, the letters hop in one by one, a soft glow behind.
    const float out = 1.0f - smooth01( ( age - 2.9f ) / 0.5f );
    const float unroll = smooth01( age / 0.35f );
    const float size = S( h.m_show->bannerScore() <= -2 || h.m_show->bannerScore() == -9 ? 96 : 84 );
    const float tw = ui.width( text, size );
    const float cy = H * 0.27f;
    const float rw = ( tw + S( 120 ) ) * unroll, rh = size * 1.15f;
    const Color ribbon = col.r > 230 && col.g > 220 && col.b > 200 ? Color{ 120, 150, 120, 255 } : col;
    const Color deep = scaleColor( ribbon, 0.72f );
    // Glow.
    DrawCircleGradient( static_cast<int>( W * 0.5f ), static_cast<int>( cy ), tw * 0.75f, fade( { 255, 240, 200, 120 }, out * unroll ), { 255, 240, 200, 0 } );
    // The ribbon's folded tails, then its face.
    for ( float side : { -1.0f, 1.0f } )
    {
        const float ex = W * 0.5f + side * rw * 0.5f;
        const float tx = ex + side * S( 46 );
        const float ty = cy + rh * 0.18f;
        DrawTriangle( { ex, ty - rh * 0.4f }, { side > 0 ? tx : ex, side > 0 ? ty - rh * 0.4f : ty + rh * 0.4f },
                      { side > 0 ? ex : tx, side > 0 ? ty + rh * 0.4f : ty - rh * 0.4f }, fade( deep, out ) );
        const Vector2 a = { ex, ty - rh * 0.4f }, b = { ex, ty + rh * 0.4f }, c = { tx, ty + rh * 0.4f }, d = { tx - side * S( 16 ), ty }, e = { tx, ty - rh * 0.4f };
        if ( side > 0 )
        {
            DrawTriangle( a, b, c, fade( deep, out ) );
            DrawTriangle( a, c, d, fade( deep, out ) );
            DrawTriangle( a, d, e, fade( deep, out ) );
        }
        else
        {
            DrawTriangle( a, c, b, fade( deep, out ) );
            DrawTriangle( a, d, c, fade( deep, out ) );
            DrawTriangle( a, e, d, fade( deep, out ) );
        }
    }
    DrawRectangleRounded( { W * 0.5f - rw * 0.5f, cy - rh * 0.5f, rw, rh }, 0.25f, 10, fade( ribbon, out ) );
    DrawRectangleRounded( { W * 0.5f - rw * 0.5f + S( 6 ), cy - rh * 0.5f + S( 6 ), rw - S( 12 ), rh - S( 12 ) }, 0.25f, 10, fade( { 255, 255, 255, 40 }, out ) );
    // The letters: each hops in after the one before, then they sway gently together.
    const std::vector<std::string> g = glyphs( text );
    float x = W * 0.5f - tw * 0.5f;
    std::string done;
    for ( size_t i = 0; i < g.size(); ++i )
    {
        const float t0 = 0.18f + 0.05f * i;
        const float k = pop( ( age - t0 ) / 0.4f );
        const float bob = std::sin( age * 4.0f - i * 0.6f ) * S( 4 ) * smooth01( ( age - 1.0f ) / 0.5f );
        const float x1 = W * 0.5f - tw * 0.5f + ui.width( done + g[i], size );
        if ( k > 0.0f )
        {
            const float sz = size * ( 0.4f + 0.6f * k );
            const float cx = ( x + x1 ) * 0.5f;
            ui.text( g[i], cx, cy - sz * 0.52f - ( 1.0f - k ) * S( 30 ) + bob, sz, fade( { 255, 252, 240, 255 }, out * std::min( 1.0f, k * 2.0f ) ), AlignE::CENTER );
        }
        done += g[i];
        x = x1;
    }
    if ( !sub.empty() )
    {
        const float a = smooth01( ( age - 0.6f ) / 0.3f ) * out;
        ui.text( sub, W * 0.5f, cy + rh * 0.5f + S( 18 ), S( 28 ), fade( { 255, 255, 255, 245 }, a ), AlignE::CENTER );
    }
}

/** @brief The confetti and sparkles thrown for good scores. */
void confetti( const HudContextS &h )
{
    if ( !h.m_show || h.m_photo ) return;
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    for ( const ConfettiS &c : h.m_show->confetti() )
    {
        if ( c.m_age < 0.0f ) continue;
        const float   a = 1.0f - smooth01( ( c.m_age - ( c.m_life - 0.6f ) ) / 0.6f );
        const Vector2 p = { c.m_pos.x * W, c.m_pos.y * H };
        const float   s = S( 10 ) * c.m_size;
        if ( c.m_star )
        {
            const float k = s * ( 0.8f + 0.4f * std::sin( c.m_age * 11.0f + c.m_spin ) );
            const Color col = fade( c.m_color, a );
            DrawTriangle( { p.x, p.y - k }, { p.x - k * 0.22f, p.y }, { p.x + k * 0.22f, p.y }, col );
            DrawTriangle( { p.x, p.y + k }, { p.x + k * 0.22f, p.y }, { p.x - k * 0.22f, p.y }, col );
            DrawTriangle( { p.x - k, p.y }, { p.x, p.y + k * 0.22f }, { p.x, p.y - k * 0.22f }, col );
            DrawTriangle( { p.x + k, p.y }, { p.x, p.y - k * 0.22f }, { p.x, p.y + k * 0.22f }, col );
            continue;
        }
        // A paper strip turning: its width shrinks and grows as it flips.
        const float flip = 0.25f + 0.75f * std::fabs( std::cos( c.m_age * 7.0f + c.m_spin ) );
        DrawRectanglePro( { p.x, p.y, s * 1.4f * flip, s * 0.7f }, { s * 0.7f * flip, s * 0.35f }, c.m_angle * RadToDeg,
                          fade( flip < 0.5f ? scaleColor( c.m_color, 0.8f ) : c.m_color, a ) );
    }
}

/** @brief The TV badges: "Wiederholung" in a replay, "Zeitlupe" in slow motion. */
void badges( const HudContextS &h )
{
    if ( !h.m_show || h.m_photo ) return;
    const Ui &ui = *h.m_ui;
    auto      badge = [&]( const char *text, float age, Color dot )
    {
        const float a = smooth01( age / 0.3f );
        const float tw = ui.width( text, S( 24 ) );
        const float x = S( 24 ) - ( 1.0f - a ) * S( 60 ), y = h.m_show->replaying() ? S( 56 ) : S( 140 );
        ui.panel( { x, y, tw + S( 58 ), S( 40 ) }, fade( { 30, 36, 34, 210 }, a ) );
        const float blink = 0.6f + 0.4f * std::sin( static_cast<float>( GetTime() ) * 5.0f );
        DrawCircleV( { x + S( 22 ), y + S( 20 ) }, S( 7 ), fade( dot, a * blink ) );
        ui.text( text, x + S( 38 ), y + S( 7 ), S( 24 ), fade( { 255, 250, 240, 255 }, a ), AlignE::LEFT, false );
    };
    if ( h.m_show->replaying() )
    {
        badge( L( "Wiederholung", "Replay" ), h.m_show->replayAge(), { 236, 84, 70, 255 } );
        // Letterbox bars: the replay reads as a film.
        const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
        const float k = smooth01( h.m_show->replayAge() / 0.4f ) * S( 44 );
        DrawRectangleRec( { 0, 0, W, k }, { 0, 0, 0, 200 } );
        DrawRectangleRec( { 0, H - k, W, k }, { 0, 0, 0, 200 } );
        ui.text( h.m_gamepad ? L( "A: weiter", "A: continue" ) : L( "Leertaste: weiter", "Space: continue" ), W - S( 24 ), H - k + S( 10 ), S( 20 ),
                 { 255, 255, 255, 200 }, AlignE::RIGHT, false );
    }
    else if ( h.m_show->slowMotion() && h.m_flying )
        badge( L( "Zeitlupe", "Slow motion" ), h.m_show->slowAge(), { 150, 200, 246, 255 } );
}

/** @brief What the keys do now. */
void hints( const HudContextS &h )
{
    if ( h.m_demo || h.m_touch || quiet( h ) ) return;
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    std::string t;
    if ( h.m_canReplay )
        t = h.m_gamepad ? L( "Y: Wiederholung · A: weiter", "Y: replay · A: continue" ) : L( "C: Wiederholung · Leertaste: weiter", "C: replay · Space: continue" );
    else if ( !h.m_aiming && !h.m_swinging )
        return;
    else if ( h.m_swinging )
        t = h.m_gamepad ? L( "A: Kraft, dann Treffpunkt", "A: power, then accuracy" ) : L( "Leertaste: Kraft, dann Treffpunkt", "Space: power, then accuracy" );
    else
        t = h.m_gamepad ? L( "Stick zielen · Steuerkreuz Schläger · X Schlagart · rechter Stick Spin · RB Power · A Schwung",
                             "Stick aim · D-pad club · X shot type · right stick spin · RB power · A swing" )
                        : L( "Pfeile zielen/Schläger · Tab Schlagart · WASD Spin · Q Power · C Blick · F12 Foto · Leertaste Schwung",
                             "Arrows aim/club · Tab shot type · WASD spin · Q power · C look · F12 photo · Space swing" );
    if ( h.m_aiming && h.m_canTakeBack )
        t += std::string( "  ·  " ) + ( h.m_gamepad ? TextFormat( L( "L3 Schlag zurück (%d)", "L3 take back (%d)" ), h.m_mulligansLeft )
                                                     : TextFormat( L( "M Schlag zurück (%d)", "M take back (%d)" ), h.m_mulligansLeft ) );
    h.m_ui->text( t, W * 0.5f, H - S( 26 ), S( 17 ), { 255, 255, 255, 220 }, AlignE::CENTER );
}

/** @brief The photo mode: only a small help line (none on the picture itself), a flash when one is taken. */
void photoHelp( const HudContextS &h )
{
    if ( !h.m_show || h.m_show->capturing() ) return;
    const Ui   &ui = *h.m_ui;
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const std::string t = h.m_gamepad ? L( "Fotomodus · Sticks bewegen/schauen · Trigger Zoom · Y Unschärfe · A Foto · B zurück",
                                           "Photo mode · sticks move/look · triggers zoom · Y depth of field · A photo · B back" )
                                      : L( "Fotomodus · WASD/R/F bewegen · Pfeile/rechte Maustaste schauen · Rad Zoom · T Unschärfe · Leertaste Foto · F12 zurück",
                                           "Photo mode · WASD/R/F move · arrows/right mouse look · wheel zoom · T depth of field · Space photo · F12 back" );
    const float tw = ui.width( t, S( 18 ) );
    ui.panel( { W * 0.5f - tw * 0.5f - S( 16 ), H - S( 50 ), tw + S( 32 ), S( 34 ) }, { 30, 36, 34, 170 } );
    ui.text( t, W * 0.5f, H - S( 45 ), S( 18 ), { 255, 250, 240, 255 }, AlignE::CENTER, false );
    if ( !h.m_show->lastPhoto().empty() )
    {
        const std::string &p = h.m_show->lastPhoto();
        const size_t       cut = p.find_last_of( "/\\" );
        ui.text( TextFormat( L( "Gespeichert: %s", "Saved: %s" ), cut == std::string::npos ? p.c_str() : p.c_str() + cut + 1 ), W * 0.5f, S( 24 ), S( 20 ),
                 { 255, 255, 255, 230 }, AlignE::CENTER );
    }
}

/** @brief The weather under the minimap: its name, and how it plays when it matters (wet greens, gusts). */
void weatherLine( const HudContextS &h )
{
    if ( !h.m_hole || !h.m_minimap || h.m_minimap->id == 0 || quiet( h ) || h.m_intro >= 0.0f ) return;
    const WeatherHudS wh = weatherHud();
    if ( wh.m_name.empty() ) return;
    std::vector<std::string> how;   // short lines: the pill stays as narrow as the minimap above it
    if ( wh.m_wet )
    {
        how.push_back( L( "Grüns langsamer", "Greens slower" ) );
        if ( wh.m_rollPercent != 0 ) how.push_back( TextFormat( L( "Rollen %+d %%", "Roll %+d %%" ), wh.m_rollPercent ) );
    }
    else if ( wh.m_gustPercent != 0 ) how.push_back( TextFormat( L( "Böen %+d %%", "Gusts %+d %%" ), wh.m_gustPercent ) );
    const Ui   &ui = *h.m_ui;
    const float W = static_cast<float>( GetScreenWidth() );
    float       w = ui.width( wh.m_name, S( 20 ) );
    for ( const std::string &s : how ) w = std::max( w, ui.width( s, S( 17 ) ) );
    w += S( 28 );
    const Rectangle r = { W - S( 14 ) - w, S( 332 ), w, S( 32 ) + S( 21 ) * static_cast<float>( how.size() ) };
    ui.panel( r, Paper );
    ui.text( wh.m_name, r.x + r.width - S( 14 ), r.y + S( 4 ), S( 20 ), Ink, AlignE::RIGHT, false );
    for ( size_t i = 0; i < how.size(); ++i )
        ui.text( how[i], r.x + r.width - S( 14 ), r.y + S( 28 ) + S( 21 ) * static_cast<float>( i ), S( 17 ), Soft, AlignE::RIGHT, false );
}

const HudRegistrarS g_hole( "hole", 10, &holePanel );        ///< built-in
const HudRegistrarS g_weather( "weather", 22, &weatherLine ); ///< built-in
const HudRegistrarS g_intro( "intro", 12, &introPlate );     ///< built-in
const HudRegistrarS g_wind( "wind", 20, &windGauge );        ///< built-in
const HudRegistrarS g_note( "note", 25, &noteBar );          ///< built-in
const HudRegistrarS g_shot( "shot", 30, &shotPanel );        ///< built-in
const HudRegistrarS g_impact( "impact", 40, &impactBall );   ///< built-in
const HudRegistrarS g_meter( "meter", 50, &swingMeter );     ///< built-in
const HudRegistrarS g_map( "minimap", 60, &minimap );        ///< built-in
const HudRegistrarS g_marks( "markers", 65, &markerLabels ); ///< built-in
const HudRegistrarS g_tag( "tag", 70, &shotTag );            ///< built-in
const HudRegistrarS g_read( "readout", 75, &readout );       ///< built-in
const HudRegistrarS g_vig( "vignette", 78, &vignette );      ///< built-in
const HudRegistrarS g_banner( "banner", 80, &banner );       ///< built-in
const HudRegistrarS g_confetti( "confetti", 82, &confetti ); ///< built-in
const HudRegistrarS g_badges( "badges", 84, &badges );       ///< built-in
const HudRegistrarS g_hints( "hints", 90, &hints );          ///< built-in

}   // namespace

HudRegistrarS::HudRegistrarS( const char *id, int order, HudDrawFn fn )
{
    std::vector<ElementS> &e = elements();
    e.push_back( { id, order, fn } );
    std::stable_sort( e.begin(), e.end(), []( const ElementS &a, const ElementS &b ) { return a.m_order < b.m_order; } );
}

void drawHud( const HudContextS &h0 )
{
    HudContextS h = h0;
    // The photo mode: no HUD, only its help.
    if ( h.m_photo )
    {
        photoHelp( h );
        return;
    }
    // Toasts in the round go under the wind panel (and under a standing note), never over the gauges.
    if ( h.m_toastY <= 0.0f ) h.m_toastY = S( !h.m_note.empty() && ( h.m_aiming || h.m_swinging ) ? 182 : 128 );
    for ( const ElementS &e : elements() ) e.m_fn( h );
}

Texture2D makeMinimap( const Terrain &t )
{
    const int step = 4;   // every 2 m
    const int w = t.nx() / step, h = t.nz() / step;
    Image     img = GenImageColor( w, h, BLANK );
    for ( int j = 0; j < h; ++j )
        for ( int i = 0; i < w; ++i )
        {
            const SurfaceE s = t.surfaceSample( i * step, j * step );
            Color          c = surfaceProps( s ).m_color;
            if ( s == SurfaceE::WATER ) c = { 96, 160, 200, 255 };
            if ( s == SurfaceE::OB ) c = { 60, 96, 46, 255 };
            // The hole runs upwards; +x (the left) is on the left.
            ImageDrawPixel( &img, w - 1 - i, h - 1 - j, c );
        }
    const Vector2 lo = t.gridMin();
    for ( const TreeS &tr : t.trees() )
    {
        const int i = static_cast<int>( ( tr.m_pos.x - lo.x ) / ( t.cell() * step ) );
        const int j = static_cast<int>( ( tr.m_pos.z - lo.y ) / ( t.cell() * step ) );
        ImageDrawCircle( &img, w - 1 - i, h - 1 - j, std::max( 1, static_cast<int>( tr.m_crown / ( t.cell() * step ) * 0.7f ) ),
                         { 44, 78, 40, 255 } );
    }
    Texture2D tex = LoadTextureFromImage( img );
    SetTextureFilter( tex, TEXTURE_FILTER_BILINEAR );
    UnloadImage( img );
    return tex;
}

}   // namespace evergreen
