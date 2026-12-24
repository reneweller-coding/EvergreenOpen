/**
 * @file GameHud.cpp
 * @brief The HUD's registry and its built-in elements: the hole panel, the flyover's name plate, the wind sock, the
 *        shot panel with its club and lie pictograms and the height to the pin, the swing meter, the minimap, the shot
 *        tags, the distance read-out, the markers' labels, the banners with their confetti and vignette, the replay
 *        and slow-motion badges, the hints, the photo mode's help.
 * @author Rene Weller
 */
#include "PhotoTasks.h"
#include "GameHud.h"
#include "PhotoFrames.h"

#include "Ball.h"
#include "Clubs.h"
#include "Feasts.h"
#include "HudStyle.h"
#include "Lang.h"
#include "Master.h"
#include "MenuUtil.h"
#include "Palette.h"
#include "Platform.h"
#include "Showcase.h"
#include "SwingHud.h"
#include "Touch.h"
#include "Weather.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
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

/** @return the aim read-out shows under the wind panel (the note and the toasts move down for it) */
bool aimOffsetShown( const HudContextS &h )
{
    return h.m_settings && h.m_settings->m_assists.m_aimOffset && h.m_hole && ( h.m_aiming || h.m_swinging ) && !h.m_demo && !quiet( h ) &&
           ( h.m_distance > 2.0f || ( h.m_puttAimOn && h.m_distance > 0.8f ) );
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
    const float x = S( h.m_left );
    ui.panel( { x, S( 18 ), S( 300 ), S( many ? 144 : 112 ) }, Paper );
    ui.text( TextFormat( L( "Loch %d", "Hole %d" ), h.m_holeNumber ), x + S( 16 ), S( 26 ), S( 30 ), Ink, AlignE::LEFT, false );
    ui.text( holeName( *h.m_hole ), x + S( 120 ), S( 31 ), S( 22 ), Soft, AlignE::LEFT, false );
    ui.text( TextFormat( "Par %d  ·  %.0f m", h.m_hole->m_par, holeLength( *h.m_hole ) ), x + S( 16 ), S( 62 ), S( 22 ), Ink, AlignE::LEFT, false );
    int total = 0, par = 0;
    if ( h.m_round )
    {
        total = h.m_round->total( h.m_player );
        par = h.m_round->parSoFar( h.m_player );
    }
    const int   diff = total - par;
    const char *round = diff == 0 ? "E" : TextFormat( "%+d", diff );
    ui.text( TextFormat( L( "Schlag %d", "Stroke %d" ), h.m_strokes + ( h.m_flying ? 0 : 1 ) ), x + S( 16 ), S( 92 ), S( 22 ), Ink, AlignE::LEFT, false );
    ui.text( TextFormat( L( "Runde %s", "Round %s" ), round ), x + S( 284 ), S( 92 ), S( 22 ), diff <= 0 ? Leaf : Soft, AlignE::RIGHT, false );
    if ( many )
    {
        // Whose turn it is: a dot in the golfer's colour and the name.
        DrawCircleV( { x + S( 26 ), S( 136 ) }, S( 9 ), playerMarkColor( h.m_player, h.m_golfer->m_shirt ) );
        DrawCircleLinesV( { x + S( 26 ), S( 136 ) }, S( 9 ), Ink );
        const std::string turn = !h.m_turnText.empty() ? h.m_turnText : TextFormat( L( "%s ist dran", "%s to play" ), h.m_golfer->m_name.c_str() );
        const float       tw = ui.width( turn, S( 22 ) );
        ui.text( turn, x + S( 44 ), S( 123 ), h.m_turnText.empty() || tw < S( 244 ) ? S( 22 ) : S( 22 ) * S( 244 ) / tw, Ink, AlignE::LEFT, false );
    }
}

/**
 * @brief The slim display's name plate in the flyover: the number in a green disc, the name, par and length beside it.
 * @param[in] h     the snapshot
 * @param[in] in    how far it has slid in (0 .. 1)
 * @param[in] a     how much of it shows
 * @param[in] skip  how to skip the flight
 */
void slimPlate( const HudContextS &h, float in, float a, const std::string &skip )
{
    using namespace hud;
    const Ui         &ui = *h.m_ui;
    const float       W = Ui::viewW(), H = Ui::viewH(), hh = px( PlateHeight );
    const std::string name = holeName( *h.m_hole ), facts = TextFormat( "Par %d  ·  %.0f m", h.m_hole->m_par, holeLength( *h.m_hole ) );
    const float       w = px( 92 ) + std::max( ui.width( name, px( 32 ) ), ui.width( facts, px( 21 ) ) ) + px( 26 );
    const float       x = px( Edge ) - ( 1.0f - in ) * px( 120 ), y = H - px( Edge ) - hh;
    glass( { x, y, w, hh }, a, px( 20 ), { 22, 34, 29, 200 } );
    const Vector2 c = { x + px( 46 ), y + hh * 0.5f };
    DrawCircleV( c, px( 28 ), faded( { 96, 168, 84, 255 }, a ) );
    textAt( ui, TextFormat( "%d", h.m_holeNumber ), c.x, c.y, px( 36 ), faded( Cream, a ), AlignE::CENTER );
    textAt( ui, name, x + px( 92 ), y + px( 28 ), px( 32 ), faded( Cream, a ) );
    textAt( ui, facts, x + px( 92 ), y + px( 56 ), px( 21 ), faded( Mist, a ) );
    if ( h.m_demo ) return;
    const float sw = ui.width( skip, pt( 18 ) ) + px( 28 );
    glass( { W - px( Edge ) - sw, H - px( Edge ) - px( 34 ), sw, px( 34 ) }, a );
    textAt( ui, skip, W - px( Edge ) - sw * 0.5f, H - px( Edge + 17 ), pt( 18 ), faded( Cream, a ), AlignE::CENTER );
}

/** @brief The flyover's name plate: "Loch 7 · Kleine Lichtung · Par 3 · 127 m", sliding in and out. */
void introPlate( const HudContextS &h )
{
    if ( h.m_intro < 0.0f || !h.m_hole ) return;
    const Ui   &ui = *h.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    const float t = h.m_intro;
    const float in = smooth01( ( t - 0.04f ) / 0.12f ), out = 1.0f - smooth01( ( t - 0.78f ) / 0.12f );
    const float a = in * out;
    if ( a <= 0.0f ) return;
    const std::string skip = h.m_touch     ? L( "Tippen: überspringen", "Tap: skip" )
                             : h.m_gamepad ? L( "A: überspringen", "A: skip" )
                                           : L( "Leertaste: überspringen", "Space: skip" );
    if ( h.m_slim )
    {
        slimPlate( h, in, a, skip );
        return;
    }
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
        ui.text( skip, W - S( 30 ), H - S( 44 ), S( 20 ), fade( { 255, 255, 255, 220 }, a ), AlignE::RIGHT );
}

/** @return a standing note shows now */
bool noteShown( const HudContextS &h )
{
    return !h.m_note.empty() && ( h.m_aiming || h.m_swinging );
}

/** @return the standing note's top edge (design pixels): under the wind, and under the aim read-out while that shows */
float noteTop( const HudContextS &h )
{
    return aimOffsetShown( h ) ? 164.0f : 126.0f;
}

/** @brief A standing note: why the ball lies where it lies (penalties), and what a take-back would cost. */
void noteBar( const HudContextS &h )
{
    if ( !noteShown( h ) ) return;
    const Ui   &ui = *h.m_ui;
    const float W = Ui::viewW();
    const float w = std::min( W - S( 60 ), ui.width( h.m_note, S( 24 ) ) + S( 60 ) );
    const float y = S( noteTop( h ) );
    ui.panel( { W * 0.5f - w * 0.5f, y, w, S( 46 ) }, { 255, 244, 214, 235 } );
    ui.text( h.m_note, W * 0.5f, y + S( 9 ), S( 24 ), Ink, AlignE::CENTER, false );
}

// ------------------------------------------------------------------------------------------------ the wind

/** @return the middle of the wind gauge (pixels): the screen's, or the nearest place free of touch buttons */
float windGaugeX( const HudContextS &h )
{
    const float w = Ui::viewW();
    float       x = w * 0.5f;
    // The touch buttons at the top (pin, look, pause) may stand in the middle: it slides to the nearest free place.
    for ( int k = 1; k <= 40 && !clearOfTouch( h, { x - S( 70 ), S( 18 ), S( 140 ), S( 100 ) }, S( 4 ) ); ++k )
    {
        const float dx = S( 6 ) * static_cast<float>( ( k + 1 ) / 2 ) * ( k % 2 ? -1.0f : 1.0f );
        if ( clearOfTouch( h, { w * 0.5f + dx - S( 70 ), S( 18 ), S( 140 ), S( 100 ) }, S( 4 ) ) ) x = w * 0.5f + dx;
    }
    return h.m_paused ? std::max( x, S( h.m_left + 300.0f + 8.0f + 70.0f ) ) : x;   // the hole panel may have come over (HudContextS::m_left)
}

/** @brief The wind: a striped wind sock turned as the camera looks, filling with the speed, fluttering in gusts. */
void windGauge( const HudContextS &h )
{
    if ( quiet( h ) ) return;
    const Ui     &ui = *h.m_ui;
    const Vector2 c = { windGaugeX( h ), S( 62 ) };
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
    const float H = Ui::viewH();
    const float x = h.m_mirror ? Ui::viewW() - S( 320 ) : S( 20 ), y = H - S( 186 );
    ui.panel( { x, y, S( 300 ), S( 166 ) }, Paper );
    const ClubKindE kind = club( h.m_setup->m_club ).m_kind;
    clubIcon( { x + S( 36 ), y + S( 30 ) }, S( 44 ), kind, { 90, 82, 74, 255 } );
    const float typeW = ui.width( shotTypeName( h.m_setup->m_type ), S( 22 ) );
    float       nameSize = S( 32 );
    while ( nameSize > S( 18 ) && ui.width( clubName( h.m_setup->m_club ), nameSize ) > S( 210 ) - typeW ) nameSize -= S( 1 );
    ui.text( clubName( h.m_setup->m_club ), x + S( 64 ), y + S( 10 ) + ( S( 32 ) - nameSize ) * 0.5f, nameSize, Ink, AlignE::LEFT, false );
    ui.text( shotTypeName( h.m_setup->m_type ), x + S( 284 ), y + S( 18 ), S( 22 ), Leaf, AlignE::RIGHT, false );
    const bool putt = h.m_setup->m_type == ShotTypeE::PUTT;
    {
        // What the club can do and where the pin is, each named so that neither can be taken for the other.
        const std::string reach = TextFormat( putt ? L( "Putt bis %s m", "Putt up to %s m" ) : L( "Schläger bis %s m", "Club up to %s m" ),
                                              number( h.m_carry, h.m_carry < 10.0f ? 1 : 0 ).c_str() );
        const std::string pin = TextFormat( L( "Fahne %s m", "Pin %s m" ), number( h.m_distance, h.m_distance < 20.0f ? 1 : 0 ).c_str() );
        float             size = S( 22 );
        while ( size > S( 18 ) && ui.width( reach, size ) + ui.width( pin, size ) > S( 262 ) ) size -= S( 1 );
        ui.text( reach, x + S( 16 ), y + S( 52 ) + ( S( 22 ) - size ) * 0.5f, size, Ink, AlignE::LEFT, false );
        ui.text( pin, x + S( 284 ), y + S( 52 ) + ( S( 22 ) - size ) * 0.5f, size, Ink, AlignE::RIGHT, false );
    }
    // The height to the pin: an arrow and the metres.
    const float dz = h.m_pin.y - h.m_ball.y;
    if ( std::fabs( dz ) >= ( putt ? 0.15f : 1.0f ) )
    {
        const std::string t = putt ? TextFormat( "%s m", number( std::fabs( dz ), 2 ).c_str() ) : TextFormat( "%.0f m", std::fabs( dz ) );
        const float       tw = ui.width( t, S( 20 ) );
        const Color       col = paletteColor( dz > 0.0f ? PaletteE::HEIGHT_UP : PaletteE::HEIGHT_DOWN );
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
    else if ( h.m_settings && h.m_settings->m_assists.m_slopeGrid )
    {
        // What the colours on the green say.
        float lx = x + S( 16 );
        auto  entry = [&]( Color c, const char *txt, bool plus )
        {
            DrawRectangleRounded( { lx, y + S( 114 ), S( 14 ), S( 14 ) }, 0.3f, 4, c );
            if ( colourAid() )   // the map's marks: + higher, - lower
            {
                DrawRectangleRec( { lx + S( 2.5f ), y + S( 119.8f ), S( 9 ), S( 2.4f ) }, WHITE );
                if ( plus ) DrawRectangleRec( { lx + S( 5.8f ), y + S( 116.5f ), S( 2.4f ), S( 9 ) }, WHITE );
            }
            ui.text( txt, lx + S( 20 ), y + S( 111 ), S( 18 ), Soft, AlignE::LEFT, false );
            lx += S( 34 ) + ui.width( txt, S( 18 ) );
        };
        entry( paletteColor( PaletteE::LEGEND_HIGH ), L( "höher", "higher" ), true );
        entry( paletteColor( PaletteE::LEGEND_LOW ), L( "tiefer als das Loch", "lower than the hole" ), false );
    }
    if ( h.m_golfer ) ui.text( h.m_golfer->m_name, x + S( 16 ), y + S( 136 ), S( 20 ), Soft, AlignE::LEFT, false );
}

/** @brief The impact point on the ball (spin). */
void impactBall( const HudContextS &h )
{
    if ( !h.m_setup || !h.m_aiming || h.m_setup->m_type == ShotTypeE::PUTT ) return;
    const float   H = Ui::viewH();
    const Vector2 c = { h.m_mirror ? Ui::viewW() - S( 370 ) : S( 370 ), H - S( 104 ) };
    DrawCircleV( c, S( 40 ), { 60, 50, 40, 60 } );
    DrawCircleV( c, S( 36 ), { 250, 250, 246, 255 } );
    DrawCircleLinesV( c, S( 36 ), { 180, 170, 160, 255 } );
    DrawLineV( { c.x - S( 36 ), c.y }, { c.x + S( 36 ), c.y }, { 220, 214, 204, 255 } );
    DrawLineV( { c.x, c.y - S( 36 ) }, { c.x, c.y + S( 36 ) }, { 220, 214, 204, 255 } );
    const Vector2 p = { c.x + h.m_setup->m_impact.x * S( 30 ), c.y - h.m_setup->m_impact.y * S( 30 ) };
    DrawCircleV( p, S( 7 ), Berry );
    const Vector2 i = h.m_setup->m_impact;
    const char   *label = i.y > 0.35f ? L( "Topspin", "Topspin" ) : i.y < -0.35f ? L( "Rückspin", "Backspin" ) : "";
    // For a left-hander the same curve has the other name.
    const bool    leftCurve = h.m_leftHanded ? i.x > 0.35f : i.x < -0.35f, rightCurve = h.m_leftHanded ? i.x < -0.35f : i.x > 0.35f;
    const char   *side = leftCurve ? "Draw" : rightCurve ? "Fade" : "";
    h.m_ui->text( TextFormat( "%s %s", label, side ), c.x, c.y + S( 42 ), S( 18 ), { 255, 255, 255, 230 }, AlignE::CENTER );
}

/** @brief The meter's zones told apart by shape too: the window framed, its perfect middle marked by two points. */
void meterShapes( float x0, float x1, float mid, float p0, float p1, float y, float bh )
{
    const Color dark = { 30, 26, 22, 255 };
    DrawRectangleLinesEx( { x0, y - S( 3 ), x1 - x0, bh + S( 6 ) }, S( 2 ), dark );
    DrawRectangleLinesEx( { p0, y - S( 3 ), p1 - p0, bh + S( 6 ) }, S( 1.5f ), dark );
    DrawTriangle( { mid - S( 6 ), y - S( 14 ) }, { mid, y - S( 5 ) }, { mid + S( 6 ), y - S( 14 ) }, dark );
    DrawTriangle( { mid, y + bh + S( 4 ) }, { mid - S( 6 ), y + bh + S( 13 ) }, { mid + S( 6 ), y + bh + S( 13 ) }, dark );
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
    const float       W = Ui::viewW(), H = Ui::viewH();
    // Right of the spin ball (it sits at the shot panel's side), as wide as the screen allows.
    const float       right = std::max( W * 0.5f - S( 260 ) + S( 54 ), S( 430 ) );
    const float       bw = std::min( S( 520 ), W - S( 24 ) - S( 14 ) - ( h.m_touch ? S( 300 ) : 0.0f ) - right ), bh = S( 34 ), y = H - S( 108 ) + slide * S( 140 );
    const float       x0 = h.m_mirror ? W - right - bw : right;   // mirrored touch controls: the bar on the other side
    const float       lo = -0.3f, hi = 1.0f;
    auto              X = [&]( float v ) { return x0 + ( v - lo ) / ( hi - lo ) * bw; };
    // What the scale says: metres for a power, from the club, the shot, the lie and the golfer (the same numbers as the
    // preview and the power mark); the pin's place on it. Once the ball is on its way it stays as it was for this shot:
    // the ball no longer lies where it lay, and its distance to the pin shrinks.
    static float     s_full = 0.0f, s_distance = 0.0f;
    static PinPowerS s_pin;
    if ( !h.m_flying ) s_full = h.m_carry, s_distance = h.m_distance, s_pin = h.m_pinPower;
    const float       full = s_full, distance = s_distance;
    const PinPowerS   pin = s_pin;
    auto              metres = [&]( float v ) { return std::string( TextFormat( "%s m", number( v, v < 10.0f ? 1 : 0 ).c_str() ) ); };
    const bool        mark = h.m_settings && h.m_settings->m_assists.m_powerMark && full > 0.1f;
    const bool        out = mark && !pin.m_reach;   // the club cannot reach the pin
    const float       rec = out ? 1.0f : clampf( pin.m_power, 0.0f, 1.0f );
    // On a slope, or where the ball runs on, the pin's place on the scale is not its distance: then a line says so.
    const bool        putting = h.m_setup->m_type == ShotTypeE::PUTT;
    const float       like = full * rec, differs = like - distance;
    const bool        note = mark && !out && std::fabs( differs ) > std::max( putting ? 0.6f : 2.0f, 0.06f * distance );
    const float       top = S( out || note ? 92 : 70 );
    h.m_ui->panel( { x0 - S( 14 ), y - top, bw + S( 28 ), bh + top + S( 34 ) }, Paper );
    if ( out )
        h.m_ui->text( TextFormat( L( "Volle Kraft · noch %s m bis zur Fahne", "Full power · %s m left to the pin" ), number( pin.m_short, 0 ).c_str() ),
                      x0, y - S( 84 ), S( 18 ), Soft, AlignE::LEFT, false );
    if ( note )
    {
        const char *why = putting ? ( differs > 0.0f ? L( "Bergauf", "Uphill" ) : L( "Bergab", "Downhill" ) )
                                  : ( differs > 0.0f ? L( "Spielt länger", "Plays longer" ) : L( "Spielt kürzer", "Plays shorter" ) );
        h.m_ui->text( TextFormat( L( "%s · schlag wie %s", "%s · hit it like %s" ), why, metres( like ).c_str() ), x0, y - S( 84 ), S( 18 ), Soft,
                      AlignE::LEFT, false );
    }
    // The bar: a soft gradient from the impact line to full power, ticks every quarter.
    DrawRectangleRounded( { x0, y, bw, bh }, 0.4f, 8, { 236, 228, 214, 255 } );
    DrawRectangleGradientH( static_cast<int>( X( 0.0f ) ), static_cast<int>( y + S( 4 ) ), static_cast<int>( X( 1.0f ) - X( 0.0f ) ),
                            static_cast<int>( bh - S( 8 ) ), paletteColor( PaletteE::METER_LOW ), paletteColor( PaletteE::METER_FULL ) );
    for ( float q : { 0.25f, 0.5f, 0.75f } ) DrawRectangleRec( { X( q ) - S( 1 ), y + S( 4 ), S( 2 ), bh - S( 8 ) }, { 255, 255, 255, 120 } );
    // The accuracy window round the impact line, its perfect middle softly glowing.
    const float w = m.window();
    const float t = static_cast<float>( GetTime() );
    DrawRectangleRounded( { X( -w ), y - S( 3 ), X( w ) - X( -w ), bh + S( 6 ) }, 0.3f, 6, withAlpha( paletteColor( PaletteE::METER_WINDOW ), 210 ) );
    const float glow = 0.5f + 0.5f * std::sin( t * 5.0f );
    DrawRectangleRounded( { X( -w * 0.25f ) - S( 3 ), y - S( 6 ), X( w * 0.25f ) - X( -w * 0.25f ) + S( 6 ), bh + S( 12 ) }, 0.4f, 6,
                          fade( { 255, 236, 150, 255 }, 0.25f + 0.25f * glow ) );
    DrawRectangleRec( { X( -w * 0.25f ), y - S( 3 ), X( w * 0.25f ) - X( -w * 0.25f ), bh + S( 6 ) }, paletteColor( PaletteE::METER_PERFECT ) );
    DrawRectangleRec( { X( 0.0f ) - S( 1 ), y - S( 6 ), S( 2 ), bh + S( 12 ) }, { 255, 255, 255, 230 } );
    if ( colourAid() ) meterShapes( X( -w ), X( w ), X( 0.0f ), X( -w * 0.25f ), X( w * 0.25f ), y, bh );
    // The recommended power (assist): the target zone as a soft band, the pin as a flag on a pole with its distance.
    if ( mark )
    {
        const float x1 = X( std::max( rec - 0.04f, 0.0f ) ), x2 = X( std::min( rec + 0.04f, 1.0f ) );
        DrawRectangleRec( { x1, y - S( 2 ), x2 - x1, bh + S( 4 ) }, { 255, 255, 255, 105 } );
        DrawRectangleRec( { x1, y - S( 2 ), S( 1.5f ), bh + S( 4 ) }, { 255, 255, 255, 190 } );
        DrawRectangleRec( { x2 - S( 1.5f ), y - S( 2 ), S( 1.5f ), bh + S( 4 ) }, { 255, 255, 255, 190 } );
    }
    // The power set.
    if ( m.state() == SwingMeter::StateE::FALLING || m.state() == SwingMeter::StateE::DONE )
    {
        DrawRectangleRec( { X( m.power() ) - S( 2 ), y - S( 6 ), S( 4 ), bh + S( 12 ) }, paletteColor( PaletteE::METER_SET ) );
        if ( colourAid() )   // the set power wears a point, so it is not taken for the running marker
            DrawTriangle( { X( m.power() ) - S( 9 ), y - S( 17 ) }, { X( m.power() ), y - S( 5 ) }, { X( m.power() ) + S( 9 ), y - S( 17 ) },
                          paletteColor( PaletteE::METER_SET ) );
    }
    if ( mark )
    {
        const float   rx = X( rec );
        const float   dirn = rx > X( 1.0f ) - S( 90 ) ? -1.0f : 1.0f;   // the cloth flies towards the free side
        const float   ph = bh + S( 34 );
        const Vector2 foot = { rx, y + bh + S( 2 ) }, tip = { rx, y + bh + S( 2 ) - ph };
        DrawLineEx( foot, tip, S( 5 ), { 255, 255, 255, 235 } );
        DrawLineEx( foot, tip, S( 2.5f ), { 84, 72, 62, 255 } );
        const float   cw = S( 24 ), chh = S( 15 );
        const Vector2 a = { tip.x, tip.y - S( 1 ) }, b = { tip.x, tip.y + chh }, c = { tip.x + dirn * cw, tip.y + chh * 0.5f };
        DrawTriangle( a, b, c, Berry );
        DrawTriangle( a, c, b, Berry );
        DrawLineEx( a, c, S( 1.5f ), { 150, 50, 44, 255 } );
        DrawLineEx( b, c, S( 1.5f ), { 150, 50, 44, 255 } );
        const std::string lbl = out ? std::string( "+" ) : metres( distance );
        const float       lsz = S( out ? 26 : 18 ), lw = h.m_ui->width( lbl, lsz );
        h.m_ui->text( lbl, dirn > 0.0f ? tip.x + cw + S( 6 ) : tip.x - cw - S( 6 ) - lw, tip.y - S( out ? 5 : 1 ), lsz, out ? Berry : Ink, AlignE::LEFT, false );
    }
    // The marker.
    if ( m.state() != SwingMeter::StateE::IDLE )
    {
        const float mx = X( m.marker() );
        DrawRectangleRounded( { mx - S( 4 ), y - S( 9 ), S( 8 ), bh + S( 18 ) }, 0.5f, 4, Ink );
    }
    // The scale: metres at the quarters and, large, at full power.
    for ( float q : { 0.25f, 0.5f, 0.75f } ) h.m_ui->text( metres( full * q ), X( q ), y + bh + S( 6 ), S( 18 ), Soft, AlignE::CENTER, false );
    h.m_ui->text( metres( full ), X( 1.0f ) + S( 4 ), y + bh + S( 3 ), S( 22 ), Ink, AlignE::RIGHT, false );
    // The live read-out: where the ball would go at this power, following the marker; frozen at the power set, with the
    // distance to the pin.
    if ( m.state() == SwingMeter::StateE::RISING || m.state() == SwingMeter::StateE::FALLING || m.state() == SwingMeter::StateE::DONE )
    {
        const bool  rising = m.state() == SwingMeter::StateE::RISING;
        const float p = rising ? m.marker() : m.power();
        const float dist = full * clampf( p, 0.0f, 1.0f );
        const float over = out ? dist - full - pin.m_short : dist - like;   // positive: too far
        Color       tint = Ink;
        std::string small;
        if ( mark )
        {
            const bool inside = std::fabs( over ) <= 0.04f * full || ( out && p >= 0.96f );
            tint = paletteColor( inside ? PaletteE::READ_ON : over > 0.0f ? PaletteE::READ_OVER : PaletteE::READ_UNDER );
            if ( rising ) small = inside ? ( colourAid() ? L( "passt", "right" ) : "" ) : over > 0.0f ? L( "zu weit", "too far" ) : L( "zu kurz", "too short" );
            else small = TextFormat( "%s%s m", over < 0.0f ? "-" : "+", number( std::fabs( over ), std::fabs( over ) < 10.0f ? 1 : 0 ).c_str() );
        }
        const std::string big = metres( dist );
        const float       bigW = h.m_ui->width( big, S( 32 ) ), smallW = small.empty() ? 0.0f : h.m_ui->width( small, S( 18 ) ) + S( 8 );
        const float       gx = clampf( X( p ) - ( bigW + smallW ) * 0.5f, x0, x0 + bw - bigW - smallW );
        h.m_ui->text( big, gx, y - S( 66 ), S( 32 ), tint, AlignE::LEFT, false );
        if ( !small.empty() ) h.m_ui->text( small, gx + bigW + S( 8 ), y - S( 56 ), S( 18 ), tint, AlignE::LEFT, false );
    }
    // The perfect flash: a burst of light from the window and rays.
    if ( after < 0.9f && h.m_show && h.m_show->tagPerfect() )
    {
        const float   k = 1.0f - after / 0.9f;
        const Vector2 c = { X( 0.0f ), y + bh * 0.5f };
        DrawRectangleRounded( { x0 - S( 14 ), y - top, bw + S( 28 ), bh + top + S( 34 ) }, 0.3f, 8, fade( { 255, 244, 200, 255 }, 0.55f * k * k ) );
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

/**
 * @brief A waiting player's ball on the map: a dot in the shirt's colour; in a colour-blind mode each player has a shape
 *        of their own too (circle, square, triangle, diamond).
 */
void playerMark( Vector2 p, int player, Color shirt, float scale = 1.0f )
{
    if ( !colourAid() )
    {
        DrawCircleV( p, S( 4 ) * scale, shirt );
        DrawCircleLinesV( p, S( 4 ) * scale, Ink );
        return;
    }
    const Color c = playerMarkColor( player, shirt );
    const float r = S( 5.5f ) * scale;
    switch ( player )
    {
    case 1:
        DrawRectangleRec( { p.x - r, p.y - r, r * 2, r * 2 }, c );
        DrawRectangleLinesEx( { p.x - r, p.y - r, r * 2, r * 2 }, S( 1.2f ), Ink );
        break;
    case 2:
        DrawTriangle( { p.x, p.y - r * 1.3f }, { p.x - r * 1.2f, p.y + r * 0.8f }, { p.x + r * 1.2f, p.y + r * 0.8f }, c );
        DrawTriangleLines( { p.x, p.y - r * 1.3f }, { p.x - r * 1.2f, p.y + r * 0.8f }, { p.x + r * 1.2f, p.y + r * 0.8f }, Ink );
        break;
    case 3:
        DrawPoly( p, 4, r * 1.4f, 0.0f, c );
        DrawPolyLines( p, 4, r * 1.4f, 0.0f, Ink );
        break;
    default:
        DrawCircleV( p, r, c );
        DrawCircleLinesV( p, r, Ink );
        break;
    }
}

/** @brief The hole from above, the ball and the pin on it. */
void minimap( const HudContextS &h )
{
    if ( !h.m_minimap || h.m_minimap->id == 0 || !h.m_terrain || quiet( h ) ) return;
    const float   W = Ui::viewW();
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
        playerMark( p, i < h.m_player ? i : i + 1, ot.m_color );
    }
    DrawCircleV( ball, S( 5 ), WHITE );
    DrawCircleLinesV( ball, S( 5 ), Ink );
}

// ------------------------------------------------------------------------------------------------ feedback

/** @brief A four-pointed sparkle. */
void sparkle( Vector2 c, float sz, Color col )
{
    DrawTriangle( { c.x, c.y - sz }, { c.x - sz * 0.25f, c.y }, { c.x + sz * 0.25f, c.y }, col );
    DrawTriangle( { c.x, c.y + sz }, { c.x + sz * 0.25f, c.y }, { c.x - sz * 0.25f, c.y }, col );
    DrawTriangle( { c.x - sz, c.y }, { c.x, c.y + sz * 0.25f }, { c.x, c.y - sz * 0.25f }, col );
    DrawTriangle( { c.x + sz, c.y }, { c.x, c.y - sz * 0.25f }, { c.x, c.y + sz * 0.25f }, col );
}

/**
 * @brief The slim display's tag: in the lower left corner over the club's place, clear of the golfer and of the flight;
 *        with touch buttons in the column under the hole's line.
 * @param[in] h   the snapshot
 * @param[in] in  how far it has popped up (0 .. 1 and a little over)
 * @param[in] a   how much of it shows
 */
void slimTag( const HudContextS &h, float in, float a )
{
    using namespace hud;
    const Showcase &s = *h.m_show;
    const Ui       &ui = *h.m_ui;
    const bool      two = !s.tagSub().empty();
    const float     full = px( s.tagPerfect() ? 36 : 28 ), size = full * ( 0.7f + 0.3f * in );
    const float     w = std::max( ui.width( s.tagText(), full ), two ? ui.width( s.tagSub(), pt( 18 ) ) : 0.0f ) + px( 40 ),
                hh = full * 1.2f + px( two ? 34 : 12 );
    const StripS    st = strip( h );
    const Rectangle r = h.m_touch ? underHole( h, w, hh ) : Rectangle{ st.m_club.x, st.m_club.y - px( Gap ) - hh, w, hh };
    glass( r, a, px( 18 ), { 22, 34, 29, 200 } );
    const Color ink = s.tagPerfect() ? Color{ 255, 214, 110, 255 } : onGlass( s.tagColor() );
    textAt( ui, s.tagText(), r.x + w * 0.5f, r.y + px( 6 ) + full * 0.6f, size, faded( ink, a ), AlignE::CENTER );
    if ( two ) textAt( ui, s.tagSub(), r.x + w * 0.5f, r.y + hh - px( 19 ), pt( 18 ), faded( Mist, a ), AlignE::CENTER );
    if ( !s.tagPerfect() ) return;
    for ( int k = 0; k < 2; ++k )
        sparkle( { k ? r.x + w - px( 3 ) : r.x + px( 5 ), r.y + px( k ? 8.0f : 10.0f ) + std::sin( s.tagAge() * 6.0f + static_cast<float>( k ) ) * px( 3 ) },
                 px( 11 ) * ( 0.75f + 0.25f * std::sin( s.tagAge() * 9.0f + static_cast<float>( k ) * 2.0f ) ), faded( Sun, a ) );
}

/** @brief The shot's tag ("Perfekt!", "Gut!", "Dünn getroffen"): a pill that pops up over the meter. */
void shotTag( const HudContextS &h )
{
    if ( !h.m_show || h.m_show->tagText().empty() || quiet( h ) ) return;
    const Showcase &s = *h.m_show;
    const float     age = s.tagAge();
    if ( age > 2.4f ) return;
    const Ui   &ui = *h.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    const float in = pop( age / 0.45f ), a = 1.0f - smooth01( ( age - 1.9f ) / 0.5f );
    if ( h.m_slim )
    {
        slimTag( h, in, a );
        return;
    }
    const float size = S( s.tagPerfect() ? 40 : 32 ) * ( 0.6f + 0.4f * in );
    const float tw = ui.width( s.tagText(), size );
    // With a second word ("Slice") a line higher: that stands between the pill and the meter, not on the paper.
    const float cy = H - S( s.tagSub().empty() ? 214 : 240 ) - S( 20 ) * smooth01( age / 0.4f );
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
            sparkle( c, S( 12 ) * ( 0.7f + 0.3f * std::sin( age * 9.0f + k * 2.0f ) ), fade( Sun, a ) );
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
    const float W = Ui::viewW(), H = Ui::viewH();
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
    // Where it lies against the pin along the line of play, once it has come to rest.
    std::string caption;
    if ( r.m_rest && !r.m_holed )
    {
        const bool  fine = r.m_toGo < 20.0f;   // on the green: metres with decimals
        const float lim = fine ? 0.25f : 1.5f;
        auto        m = [&]( float v ) { return number( std::fabs( v ), fine ? 1 : 0 ); };
        if ( std::fabs( r.m_along ) >= lim )
            caption = TextFormat( r.m_along < 0.0f ? L( "%s m zu kurz", "%s m short" ) : L( "%s m zu lang", "%s m long" ), m( r.m_along ).c_str() );
        if ( std::fabs( r.m_right ) >= lim )
        {
            const std::string side = TextFormat( r.m_right > 0.0f ? L( "%s m rechts", "%s m right" ) : L( "%s m links", "%s m left" ), m( r.m_right ).c_str() );
            caption = caption.empty() ? side : caption + ", " + side;
        }
    }
    if ( h.m_slim )
    {
        // One line in the lower right corner, where the bar was: a label and its value, then the next; under it the caption.
        using namespace hud;
        const float seen = smooth01( ( r.m_age - 0.9f ) / 0.3f ), gap = px( 25 );   // once the bar has slid away
        float       line = px( 32 ) - gap;
        for ( const ItemS &i : items )
            line += ui.width( i.m_label, pt( 18 ) ) + px( 7 ) + ui.width( i.m_value, px( i.m_main ? 30 : 24 ) ) + gap;
        const float     wide = std::max( line, caption.empty() ? 0.0f : ui.width( caption, px( 20 ) ) + px( 32 ) ), hh = px( caption.empty() ? 50 : 78 );
        const StripS    st = strip( h );
        const Rectangle box = { st.m_bar.x + st.m_bar.width - wide, H - px( Edge ) - hh, wide, hh };
        glass( box, seen );
        float at = box.x + wide * 0.5f - line * 0.5f + px( 16 );
        for ( size_t i = 0; i < items.size(); ++i )
        {
            const float cy = box.y + px( 25 ), value = px( items[i].m_main ? 30 : 24 );
            if ( i > 0 ) divider( at - gap * 0.5f, cy, px( 22 ), seen );
            textAt( ui, items[i].m_label, at, cy + px( 1.5f ), pt( 18 ), faded( Mist, seen ) );
            at += ui.width( items[i].m_label, pt( 18 ) ) + px( 7 );
            textAt( ui, items[i].m_value, at, cy, value, faded( Cream, seen ) );
            at += ui.width( items[i].m_value, value ) + gap;
        }
        if ( !caption.empty() ) textAt( ui, caption, box.x + wide * 0.5f, box.y + px( 59 ), px( 20 ), faded( Amber, seen ), AlignE::CENTER );
        return;
    }
    // A lower third at the bottom right: label over value, side by side.
    const float cw = S( 120 ), extra = caption.empty() ? 0.0f : S( 30 ), ch = S( 70 ) + extra;
    const float w = std::max( cw * items.size() + S( 16 ), caption.empty() ? 0.0f : ui.width( caption, S( 20 ) ) + S( 36 ) );
    const float x = W - S( 24 ) - w, y = H - S( 30 ) - ch - S( 16 );
    ui.panel( { x, y, w, ch + S( 16 ) }, fade( { 34, 52, 40, 200 }, a ) );
    DrawRectangleRec( { x + S( 10 ), y, w - S( 20 ), S( 4 ) }, fade( { 140, 214, 120, 255 }, a ) );
    if ( !caption.empty() ) ui.text( caption, x + w * 0.5f, y + S( 78 ), S( 20 ), fade( { 255, 232, 170, 255 }, a ), AlignE::CENTER, false );
    for ( size_t i = 0; i < items.size(); ++i )
    {
        const float cx = x + ( w - cw * items.size() ) * 0.5f + cw * ( i + 0.5f );
        ui.text( items[i].m_label, cx, y + S( 12 ), S( 18 ), fade( { 200, 220, 196, 255 }, a ), AlignE::CENTER, false );
        ui.text( items[i].m_value, cx, y + S( 34 ), S( items[i].m_main ? 34 : 28 ), fade( items[i].m_main ? Color{ 255, 244, 214, 255 } : Color{ 236, 236, 228, 255 }, a ),
                 AlignE::CENTER, false );
        if ( i > 0 ) DrawRectangleRec( { x + ( w - cw * items.size() ) * 0.5f + cw * i - S( 1 ), y + S( 16 ), S( 2 ), S( 56 ) }, fade( { 255, 255, 255, 60 }, a ) );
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
        const Vector2 p = { m->m_screen.x - Ui::inset().m_left, m->m_screen.y - Ui::inset().m_top };
        if ( p.x < -tw || p.x > Ui::viewW() + tw || p.y < 0 || p.y > Ui::viewH() ) continue;
        if ( h.m_slim )
        {
            const Rectangle r = { p.x - tw * 0.5f - S( 21 ), p.y - S( 32 ), tw + S( 34 ), S( 28 ) };
            hud::glass( r );
            DrawCircleV( { r.x + S( 14 ), r.y + r.height * 0.5f }, S( 4 ), m->m_color );
            hud::textAt( *h.m_ui, m->m_label, r.x + S( 23 ), r.y + r.height * 0.5f, S( 18 ), hud::Cream );
            continue;
        }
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
    const float W = Ui::viewW(), H = Ui::viewH();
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

/** @brief Where the pin beacon stands on the screen. */
struct BeaconS
{
    float       m_alpha = 0.0f;   ///< 0: not shown
    float       m_topY = 0.0f;    ///< the column's top (the flag's foot)
    std::string m_text;           ///< the distance
    float       m_size = 0.0f;    ///< its text size
    Rectangle   m_label{};        ///< the distance's pill
    bool        m_left = false;   ///< the pill is left of the column
    Rectangle   m_area{};         ///< the flag and the pill together (what nothing else may cover)
};

BeaconS beaconPlace( const HudContextS &h );

/** @return the flag as it shows near the camera: its cloth, whichever way the wind holds it, and the stick with the cup (HUD pixels; empty: not there) */
std::array<Rectangle, 2> flagShown( const HudContextS &h )
{
    std::array<Rectangle, 2> out{};
    if ( h.m_pinCamDist > 60.0f || Vector3DotProduct( h.m_pin - h.m_camera.position, h.m_camera.target - h.m_camera.position ) <= 0.0f ) return out;
    const InsetS  in = Ui::inset();
    const Vector2 top = GetWorldToScreen( h.m_pin + Vector3{ 0.0f, FlagHeight, 0.0f }, h.m_camera ), foot = GetWorldToScreen( h.m_pin, h.m_camera );
    const float   metre = std::hypot( top.x - foot.x, top.y - foot.y ) / FlagHeight, air = S( 12 );
    out[0] = { top.x - in.m_left - 0.62f * metre - air, top.y - in.m_top - air, 1.24f * metre + 2.0f * air, 0.5f * metre + 2.0f * air };
    const float x0 = std::min( top.x, foot.x ), x1 = std::max( top.x, foot.x );
    out[1] = { x0 - in.m_left - S( 14 ), top.y - in.m_top, x1 - x0 + S( 28 ), foot.y - top.y + S( 12 ) };
    return out;
}

/**
 * @brief Where a banner goes: its usual place unless it would lie on the flag, the stick or the pin's distance; then the
 *        nearest place clear of them and of the panels. It stays there, and glides on only when the picture moves under it.
 * @param[in] h      the snapshot
 * @param[in] usual  its middle, as a rule
 * @param[in] wide   its size with everything (pixels)
 * @param[in] high   ...
 * @param[in] age    how long it has been showing (s)
 * @return its middle
 */
Vector2 bannerPlace( const HudContextS &h, Vector2 usual, float wide, float high, float age )
{
    static Vector2 s_at{}, s_goal{};
    static float   s_age = 1e9f;
    const float    W = Ui::viewW(), H = Ui::viewH(), dt = age - s_age;
    const bool     fresh = dt < 0.0f || dt > 0.5f;
    s_age = age;
    const BeaconS                  bc = beaconPlace( h );
    const std::array<Rectangle, 2> flag = flagShown( h );
    const Rectangle                map = hud::mapDrawn(), column = { h.m_pinScreen.x - S( 14 ), bc.m_topY, S( 28 ), h.m_pinScreen.y - bc.m_topY };
    const Rectangle                panels[] = { { 0.0f, 0.0f, S( h.m_slim ? 330 : 332 ), S( h.m_slim ? 60 : 140 ) },
                                                { W * 0.5f - S( 80 ), 0.0f, S( 160 ), S( h.m_slim ? 60 : 126 ) },
                                                { W * 0.5f - S( 180 ), 0.0f, S( 360 ), S( h.m_slim ? 0.0f : noteShown( h ) ? noteTop( h ) + 48.0f : aimOffsetShown( h ) ? 162.0f : 0.0f ) },
                                                hud::waterDrawn(),
                                                h.m_slim ? Rectangle{ map.x - S( 8 ), 0.0f, W, map.width > 0.0f ? map.y + map.height + S( 8 ) : 0.0f }
                                                         : Rectangle{ W - S( 224 ), 0.0f, S( 224 ), S( 330 ) } };
    // How much it covers there: the cloth and the distance count most, the stick below them less than a panel.
    auto covers = [&]( Vector2 c )
    {
        const Rectangle r = { c.x - wide * 0.5f, c.y - high * 0.5f, wide, high };
        float           bad = CheckCollisionRecs( r, flag[0] ) ? 8.0f : 0.0f;
        if ( bc.m_alpha > 0.0f && CheckCollisionRecs( r, bc.m_area ) ) bad += 8.0f;
        if ( CheckCollisionRecs( r, flag[1] ) || ( bc.m_alpha > 0.0f && CheckCollisionRecs( r, column ) ) ) bad += 2.0f;
        for ( const Rectangle &p : panels ) bad += CheckCollisionRecs( r, p ) ? 4.0f : 0.0f;
        return bad + ( clearOfTouch( h, r, S( 4 ) ) ? 0.0f : 4.0f );
    };
    if ( fresh || covers( s_goal ) > 0.0f )
    {
        float best = 1e9f;
        for ( int j = 0; j <= 48; ++j )
            for ( int i = -30; i <= 30; ++i )
            {
                const Vector2 c = { usual.x + S( 20.0f ) * static_cast<float>( i ), j == 0 ? usual.y : H * ( 0.1f + 0.0125f * static_cast<float>( j ) ) };
                if ( i != 0 && ( c.x - wide * 0.5f < S( 14 ) || c.x + wide * 0.5f > W - S( 14 ) ) ) continue;
                const float far = std::fabs( c.x - usual.x ) / W + 1.5f * std::fabs( c.y - usual.y ) / H, bad = covers( c ) + far;
                if ( bad < best ) best = bad, s_goal = c;
            }
    }
    const float k = fresh ? 1.0f : 1.0f - std::exp( -9.0f * dt );
    s_at = Vector2Lerp( s_at, s_goal, k );
    return s_at;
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
    const float W = Ui::viewW(), H = Ui::viewH();
    if ( !score && h.m_slim && h.m_aiming )
    {
        // While aiming ("Ole has the honour") the middle belongs to the line of play and its marks: a slip in the column.
        std::vector<hud::SlipRowS> rows = { { text, hud::Cream, 23.0f } };
        if ( !sub.empty() ) rows.push_back( { sub, hud::Cream, 19.0f } );
        hud::slip( h, rows, 0.0f, smooth01( age / 0.25f ) * ( 1.0f - smooth01( ( age - 2.1f ) / 0.5f ) ) );
        return;
    }
    if ( !score )
    {
        // A message: soft text on a gentle band of shade; smaller while aiming ("Ole has the honour").
        const float in = smooth01( age / 0.25f ), out = 1.0f - smooth01( ( age - 2.1f ) / 0.5f );
        const float a = in * out;
        const float k = h.m_aiming ? 0.7f : 1.0f, size = S( 52 ) * k * ( 1.0f + 0.12f * ( 1.0f - in ) );
        const float tw = std::max( ui.width( text, size ), sub.empty() ? 0.0f : ui.width( sub, S( 26 ) * k ) );
        // Under the aim read-out also with large text, and under a standing note ("Water: 1 penalty stroke").
        const float usual = std::max( { H * 0.24f, S( 190 ), noteShown( h ) ? S( noteTop( h ) + 46.0f + 16.0f ) : 0.0f } ), high = S( sub.empty() ? 54 : 94 ) * k;
        // Never on the flag or its distance.
        const Vector2 at = bannerPlace( h, { W * 0.5f, usual + high * 0.5f }, tw + S( 40 ), high, age );
        const float   cx = at.x, y = at.y - high * 0.5f;
        // Two halves that meet in one column: each rounded by itself, they left a bright line in the middle.
        const int mid = static_cast<int>( cx ), half = static_cast<int>( tw * 0.5f + S( 140 ) * k );
        const int top = static_cast<int>( y - S( 8 ) * k ), shade = static_cast<int>( S( sub.empty() ? 76 : 108 ) * k );
        DrawRectangleGradientH( mid - half, top, half, shade, { 0, 0, 0, 0 }, fade( { 20, 30, 24, 110 }, a ) );
        DrawRectangleGradientH( mid, top, half, shade, fade( { 20, 30, 24, 110 }, a ), { 0, 0, 0, 0 } );
        ui.text( text, cx, y, size, fade( col, a ), AlignE::CENTER );
        if ( !sub.empty() ) ui.text( sub, cx, y + S( 64 ) * k, S( 26 ) * k, fade( { 255, 255, 255, 240 }, a ), AlignE::CENTER );
        return;
    }
    // A score: a ribbon unrolls, the letters hop in one by one, a soft glow behind.
    const float out = 1.0f - smooth01( ( age - 2.9f ) / 0.5f );
    const float unroll = smooth01( age / 0.35f );
    const float size = S( h.m_show->bannerScore() <= -2 || h.m_show->bannerScore() == -9 ? 96 : 84 );
    const float tw = ui.width( text, size );
    const float rw = ( tw + S( 120 ) ) * unroll, rh = size * 1.15f;
    // Never on the flag: the ribbon with its tails and the line under it move beside it.
    const float   below = S( sub.empty() ? 8 : 48 ), high = rh + S( 12 ) + below;
    const Vector2 at = bannerPlace( h, { W * 0.5f, H * 0.27f + ( below - S( 12 ) ) * 0.5f }, tw + S( 212 ), high, age );
    const float   mid = at.x, cy = at.y - ( below - S( 12 ) ) * 0.5f;
    const Color ribbon = col.r > 230 && col.g > 220 && col.b > 200 ? Color{ 120, 150, 120, 255 } : col;
    const Color deep = scaleColor( ribbon, 0.72f );
    // Glow.
    DrawCircleGradient( static_cast<int>( mid ), static_cast<int>( cy ), tw * 0.75f, fade( { 255, 240, 200, 120 }, out * unroll ), { 255, 240, 200, 0 } );
    // The ribbon's folded tails, then its face.
    for ( float side : { -1.0f, 1.0f } )
    {
        const float ex = mid + side * rw * 0.5f;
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
    DrawRectangleRounded( { mid - rw * 0.5f, cy - rh * 0.5f, rw, rh }, 0.25f, 10, fade( ribbon, out ) );
    DrawRectangleRounded( { mid - rw * 0.5f + S( 6 ), cy - rh * 0.5f + S( 6 ), rw - S( 12 ), rh - S( 12 ) }, 0.25f, 10, fade( { 255, 255, 255, 40 }, out ) );
    // The letters: each hops in after the one before, then they sway gently together.
    const std::vector<std::string> g = glyphs( text );
    float x = mid - tw * 0.5f;
    std::string done;
    for ( size_t i = 0; i < g.size(); ++i )
    {
        const float t0 = 0.18f + 0.05f * i;
        const float k = pop( ( age - t0 ) / 0.4f );
        const float bob = std::sin( age * 4.0f - i * 0.6f ) * S( 4 ) * smooth01( ( age - 1.0f ) / 0.5f );
        const float x1 = mid - tw * 0.5f + ui.width( done + g[i], size );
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
        ui.text( sub, mid, cy + rh * 0.5f + S( 18 ), S( 28 ), fade( { 255, 255, 255, 245 }, a ), AlignE::CENTER );
    }
}

/** @brief The confetti and sparkles thrown for good scores. */
void confetti( const HudContextS &h )
{
    if ( !h.m_show || h.m_photo ) return;
    const float W = Ui::viewW(), H = Ui::viewH();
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
        const float blink = 0.6f + 0.4f * std::sin( static_cast<float>( GetTime() ) * 5.0f );
        if ( h.m_slim )
        {
            const Rectangle r = hud::slip( h, { { text, hud::Cream, 21.0f } }, 18.0f, a );
            DrawCircleV( { r.x + S( 20 ), r.y + r.height * 0.5f }, S( 6 ), fade( dot, a * blink ) );
            return;
        }
        const float tw = ui.width( text, S( 24 ) );
        const float x = S( 24 ) - ( 1.0f - a ) * S( 60 ), y = h.m_show->replaying() ? S( 56 ) : S( ( h.m_playerCount > 1 && h.m_golfer ? 172 : 140 ) + h.m_underHole );
        ui.panel( { x, y, tw + S( 58 ), S( 40 ) }, fade( { 30, 36, 34, 210 }, a ) );
        DrawCircleV( { x + S( 22 ), y + S( 20 ) }, S( 7 ), fade( dot, a * blink ) );
        ui.text( text, x + S( 38 ), y + S( 7 ), S( 24 ), fade( { 255, 250, 240, 255 }, a ), AlignE::LEFT, false );
    };
    if ( h.m_show->replaying() )
    {
        badge( L( "Wiederholung", "Replay" ), h.m_show->replayAge(), { 236, 84, 70, 255 } );
        // Letterbox bars: the replay reads as a film.
        const float W = Ui::viewW(), H = Ui::viewH();
        const float k = smooth01( h.m_show->replayAge() / 0.4f ) * S( 44 );
        DrawRectangleRec( { -Ui::inset().m_left, 0, W + Ui::inset().m_left + Ui::inset().m_right, k }, { 0, 0, 0, 200 } );
        DrawRectangleRec( { -Ui::inset().m_left, H - k, W + Ui::inset().m_left + Ui::inset().m_right, k }, { 0, 0, 0, 200 } );
        ui.text( h.m_touch ? L( "Tippen: weiter", "Tap: continue" ) : h.m_gamepad ? L( "A: weiter", "A: continue" ) : L( "Leertaste: weiter", "Space: continue" ), W - S( 24 ), H - k + S( 10 ), S( 20 ),
                 { 255, 255, 255, 200 }, AlignE::RIGHT, false );
    }
    else if ( h.m_show->slowMotion() && h.m_flying )
        badge( L( "Zeitlupe", "Slow motion" ), h.m_show->slowAge(), { 150, 200, 246, 255 } );
}

/** @brief What the keys do now. */
void hints( const HudContextS &h )
{
    if ( h.m_demo || h.m_touch || quiet( h ) ) return;
    const float W = Ui::viewW(), H = Ui::viewH();
    std::string t;
    if ( h.m_canReplay )
        t = h.m_gamepad ? L( "Y: Wiederholung · A: weiter", "Y: replay · A: continue" ) : L( "C: Wiederholung · Leertaste: weiter", "C: replay · Space: continue" );
    else if ( !h.m_aiming && !h.m_swinging )
        return;
    else if ( h.m_watching )
        t = "";   // how to speed it up stands under the hole panel (TeamHud.cpp)
    else if ( h.m_swinging )
        t = h.m_gamepad ? L( "A: Kraft, dann Treffpunkt", "A: power, then accuracy" ) : L( "Leertaste: Kraft, dann Treffpunkt", "Space: power, then accuracy" );
    else
        t = h.m_gamepad ? L( "Stick zielen · Steuerkreuz Schläger · R3 Fahne · X Schlagart · rechter Stick Spin · RB Power · A Schwung",
                             "Stick aim · D-pad club · R3 pin · X shot type · right stick spin · RB power · A swing" )
                        : L( "Pfeile zielen/Schläger · F Fahne · Tab Schlagart · WASD Spin · Q Power · C Blick · F12 Foto · Leertaste Schwung",
                             "Arrows aim/club · F pin · Tab shot type · WASD spin · Q power · C look · F12 photo · Space swing" );
    if ( const std::string own = strokeHint( h ); !own.empty() ) t = own;   // the drawn swing's (SwingHud.cpp)
    if ( h.m_aiming && h.m_canTakeBack )
        t += std::string( t.empty() ? "" : "  ·  " ) + ( h.m_gamepad ? TextFormat( L( "L3 Schlag zurück (%d)", "L3 take back (%d)" ), h.m_mulligansLeft )
                                                     : TextFormat( L( "M Schlag zurück (%d)", "M take back (%d)" ), h.m_mulligansLeft ) );
    // While a shot is set up the line belongs right of the shot panel (which reaches down to the edge) and under the meter:
    // smaller when it is too long, at last in two lines.
    const Color col = { 255, 255, 255, 220 };
    if ( h.m_canReplay )
    {
        h.m_ui->text( t, W * 0.5f, H - S( 27 ), hud::pt( 18 ), col, AlignE::CENTER );
        return;
    }
    const float x0 = S( 332 ), room = W - S( 14 ) - x0, full = h.m_ui->width( t, hud::pt( 18 ) );
    if ( full <= room )
    {
        const float cx = std::max( x0 + full * 0.5f, std::min( W * 0.5f, W - S( 14 ) - full * 0.5f ) );   // the middle where there is room
        h.m_ui->text( t, cx, H - S( 27 ), hud::pt( 18 ), col, AlignE::CENTER );
        return;
    }
    // Two lines: cut at the separator nearest to the middle.
    const std::string sep = " · ";
    size_t            cut = std::string::npos;
    for ( size_t i = t.find( sep ); i != std::string::npos; i = t.find( sep, i + 1 ) )
        if ( cut == std::string::npos || std::abs( static_cast<int>( i ) - static_cast<int>( t.size() / 2 ) ) < std::abs( static_cast<int>( cut ) - static_cast<int>( t.size() / 2 ) ) )
            cut = i;
    const std::string a = t.substr( 0, cut ), b = cut == std::string::npos ? "" : t.substr( cut + sep.size() );
    const float       wide = std::max( h.m_ui->width( a, hud::pt( 18 ) ), h.m_ui->width( b, hud::pt( 18 ) ) );
    const float       size = std::min( hud::pt( 18 ), hud::pt( 18 ) * room / std::max( wide, 1.0f ) );
    h.m_ui->text( a, x0 + room * 0.5f, H - S( 39 ), size, col, AlignE::CENTER );
    h.m_ui->text( b, x0 + room * 0.5f, H - S( 20 ), size, col, AlignE::CENTER );
}

/** @brief The photo mode: only a small help line (none on the picture itself), a flash when one is taken. */
void photoHelp( const HudContextS &h )
{
    if ( !h.m_show || h.m_show->capturing() ) return;
    const Ui   &ui = *h.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    const std::string t = h.m_touch   ? L( "Fotomodus · Ziehen: umschauen · zwei Finger: Zoom · Karte antippen: nächste Aufgabe", "Photo mode · drag to look around · two fingers zoom · tap the card for the next task" )
                          : h.m_gamepad ? L( "Fotomodus · Sticks bewegen/schauen · Trigger Zoom · Y Unschärfe · Kreuz Filter/Rahmen · X Pose · R3 nächste Aufgabe · A Foto · B zurück",
                                           "Photo mode · sticks move/look · triggers zoom · Y depth of field · d-pad filter/frame · X pose · R3 next task · A photo · B back" )
                                      : L( "Fotomodus · WASD/R/F bewegen · Pfeile/rechte Maustaste schauen · Rad Zoom · T Unschärfe · 1 Filter · 2 Rahmen · 3 Pose · 4 nächste Aufgabe · Leertaste Foto · F12 zurück",
                                           "Photo mode · WASD/R/F move · arrows/right mouse look · wheel zoom · T depth of field · 1 filter · 2 frame · 3 pose · 4 next task · Space photo · F12 back" );
    drawPhotoButtons( ui, h.m_show->photoFilter(), h.m_show->photoFrame(), h.m_show->photoPose() >= 0.0f );   // PhotoFrames.h (mouse, touch)
    h.m_show->drawPhotoPad( ui );   // PhotoPad.h (touch)
    photoCardDraw( ui );   // the photo task (PhotoTasks.h)
    const std::vector<std::string> rows = menu::wrap( ui, t, hud::pt( 18 ), W - S( 72 ) );
    float                          tw = 0.0f;
    for ( const std::string &row : rows ) tw = std::max( tw, ui.width( row, hud::pt( 18 ) ) );
    const float ph = S( 11 ) + S( 23 ) * static_cast<float>( rows.size() );
    ui.panel( { W * 0.5f - tw * 0.5f - S( 16 ), H - S( 16 ) - ph, tw + S( 32 ), ph }, { 30, 36, 34, 170 } );
    for ( size_t i = 0; i < rows.size(); ++i )
        ui.text( rows[i], W * 0.5f, H - S( 10 ) - ph + S( 23 ) * static_cast<float>( i ), hud::pt( 18 ), { 255, 250, 240, 255 }, AlignE::CENTER, false );
    if ( !h.m_show->lastPhoto().empty() )
    {
        const std::string &p = h.m_show->lastPhoto();
        const size_t       cut = p.find_last_of( "/\\" );
        ui.text( TextFormat( L( "Gespeichert: %s", "Saved: %s" ), cut == std::string::npos ? p.c_str() : p.c_str() + cut + 1 ), W * 0.5f, S( 24 ), S( 20 ),
                 { 255, 255, 255, 230 }, AlignE::CENTER );
    }
}

// ------------------------------------------------------------------------------------------------ the pin

/** @brief A flag on a pole, drawn (the font has no such glyph); the pole stands on foot, size is its height. */
void flagIcon( Vector2 foot, float size, float a, float dirn = 1.0f )
{
    const Vector2 tip = { foot.x, foot.y - size };
    DrawLineEx( foot, tip, std::max( 2.0f, size * 0.1f ), fade( { 84, 72, 62, 255 }, a ) );
    const Vector2 p0 = { tip.x, tip.y }, p1 = { tip.x, tip.y + size * 0.5f }, p2 = { tip.x + dirn * size * 0.62f, tip.y + size * 0.25f };
    DrawTriangle( p0, p1, p2, fade( Berry, a ) );
    DrawTriangle( p0, p2, p1, fade( Berry, a ) );
}

/** @brief The putt's aim point as a small picture: a ring on the ground and a tick with a teal pennant (foot: the ring's middle). */
void aimPointIcon( Vector2 foot, float size )
{
    DrawEllipseLines( static_cast<int>( foot.x ), static_cast<int>( foot.y - size * 0.06f ), size * 0.42f, size * 0.14f, { 70, 160, 152, 255 } );
    const Vector2 tip = { foot.x, foot.y - size * 0.9f };
    DrawLineEx( foot, tip, std::max( 2.0f, size * 0.08f ), { 84, 72, 62, 255 } );
    const Vector2 p0 = tip, p1 = { tip.x, tip.y + size * 0.36f }, p2 = { tip.x + size * 0.5f, tip.y + size * 0.18f };
    DrawTriangle( p0, p1, p2, { 70, 196, 188, 255 } );
    DrawTriangle( p0, p2, p1, { 70, 196, 188, 255 } );
}

/** @return a pill's width for a flag and a distance */
float pinPillWidth( const HudContextS &h, const std::string &t, float size )
{
    return S( 34 ) + h.m_ui->width( t, size );
}

/** @brief A pill with a flag icon and a distance: the pin's label. */
void pinPill( const HudContextS &h, Rectangle r, const std::string &t, float size, float a )
{
    if ( h.m_slim )
    {
        hud::glass( r, a );
        hud::flag( { r.x + S( 15 ), r.y + r.height - S( 8 ) }, r.height - S( 15 ), a );
        hud::textAt( *h.m_ui, t, r.x + S( 32 ), r.y + r.height * 0.5f, size, fade( hud::Cream, a ) );
        return;
    }
    h.m_ui->panel( r, fade( Paper, a ) );
    flagIcon( { r.x + S( 16 ), r.y + r.height - S( 7 ) }, r.height - S( 14 ), a );
    h.m_ui->text( t, r.x + S( 28 ), r.y + ( r.height - size ) * 0.5f - S( 1 ), size, fade( Ink, a ), AlignE::LEFT, false );
}

/** @return the pin helpers show: aiming, not a replay or the flyover, not the computer's turn */
bool pinHelpersOn( const HudContextS &h )
{
    return h.m_settings && h.m_hole && ( h.m_aiming || h.m_swinging ) && !h.m_demo && !quiet( h );
}

/** @return the pin beacon's place this frame (m_alpha 0: not shown) */
BeaconS beaconPlace( const HudContextS &h )
{
    BeaconS out;
    if ( !pinHelpersOn( h ) || !h.m_settings->m_assists.m_pinBeacon || !h.m_pinInView || h.m_lie == SurfaceE::PUTTING_GREEN ) return out;
    out.m_alpha = smooth01( ( h.m_pinCamDist - 40.0f ) / 20.0f );   // gone when the pin is near anyway
    if ( out.m_alpha <= 0.0f ) return out;
    const float   W = Ui::viewW();
    const Vector2 p = h.m_pinScreen;
    // The column stands on the pin's foot and rises as far as the panels at the top leave room.
    out.m_topY = std::min( std::max( p.y - S( 150 ), S( h.m_slim ? 112 : 244 ) ), p.y - S( 44 ) );
    out.m_text = TextFormat( "%s m", number( h.m_distance, h.m_distance < 20.0f ? 1 : 0 ).c_str() );
    out.m_size = S( 19 );
    const float pw = h.m_slim ? h.m_ui->width( out.m_text, out.m_size ) + S( 22 ) : pinPillWidth( h, out.m_text, out.m_size ) + S( 20 ), ph = S( h.m_slim ? 29 : 34 );
    // At the right of the column, unless the picture's edge, the hole's map or a touch button is there.
    const Rectangle at = { p.x + S( 6 ), out.m_topY - ph * 0.5f, pw, ph }, map = hud::mapDrawn();
    out.m_left = p.x + pw + S( 20 ) > W ||
                 ( h.m_slim && ( ( map.width > 0.0f && CheckCollisionRecs( at, { map.x - S( 6 ), map.y, W, map.height + S( 60 ) } ) ) || ( h.m_touch && !clearOfTouch( h, at, S( 4 ) ) ) ) );
    out.m_label = { out.m_left ? p.x - pw - S( 6 ) : p.x + S( 6 ), out.m_topY - ph * 0.5f, pw, ph };
    const float x0 = std::min( out.m_label.x, p.x - S( 22 ) ), x1 = std::max( out.m_label.x + pw, p.x + S( 22 ) );
    out.m_area = { x0, out.m_topY - S( 34 ), x1 - x0, ph * 0.5f + S( 34 ) + S( 24 ) };
    return out;
}

/** @brief The pin beacon: a slim soft column of light over the hole with a flag and the distance, seen through trees and hills. */
void pinBeacon( const HudContextS &h )
{
    const BeaconS bc = beaconPlace( h );
    const float   a = bc.m_alpha;
    if ( a <= 0.0f ) return;
    const Vector2 p = h.m_pinScreen;
    const float   topY = bc.m_topY;
    const float   len = p.y - topY;
    for ( int k = 0; k < 3; ++k )
    {
        const float w = S( k == 0 ? 16 : k == 1 ? 8 : 3 );
        const unsigned char base = k == 0 ? 36 : k == 1 ? 70 : 210;
        DrawRectangleGradientV( static_cast<int>( p.x - w * 0.5f ), static_cast<int>( topY ), std::max( 1, static_cast<int>( w ) ), static_cast<int>( len ),
                                fade( { 255, 244, 190, static_cast<unsigned char>( base * 0.35f ) }, a ), fade( { 255, 244, 190, base }, a ) );
    }
    DrawCircleGradient( static_cast<int>( p.x ), static_cast<int>( p.y ), S( 16 ), fade( { 255, 244, 190, 140 }, a ), fade( { 255, 244, 190, 0 }, a ) );
    // The flag at its top and the distance beside it.
    if ( h.m_slim )
    {
        Rectangle r = bc.m_label;
        r.x += bc.m_left ? -S( 18 ) : S( 18 ), r.y = topY - S( 29 );   // right behind the cloth
        hud::glass( r, a );
        hud::textAt( *h.m_ui, bc.m_text, r.x + r.width * 0.5f, r.y + r.height * 0.5f, bc.m_size, fade( hud::Cream, a ), AlignE::CENTER );
        hud::flag( { p.x, topY + S( 2 ) }, S( 32 ), a, bc.m_left ? -1.0f : 1.0f );
        return;
    }
    pinPill( h, bc.m_label, bc.m_text, bc.m_size, a );
    flagIcon( { p.x, topY + S( 2 ) }, S( 30 ), a, bc.m_left ? -1.0f : 1.0f );
}

/** @brief The edge arrow: the pin is out of the picture (or behind the camera), an arrow at the edge points the way. */
void edgeArrow( const HudContextS &h )
{
    if ( !pinHelpersOn( h ) || !h.m_settings->m_assists.m_edgeArrow || h.m_pinInView ) return;
    const float W = Ui::viewW(), H = Ui::viewH();
    // Where it may sit: clear of the hole panel, the wind, the minimap and the weather, the shot panel and the meter.
    const float left = std::max( S( 40 ), h.m_slim ? h.m_thumbs.x : 0.0f ), right = W - std::max( S( 40 ), h.m_slim ? h.m_thumbs.y : 0.0f ),
                top = S( h.m_slim ? 130 : 232 ), bottom = H - S( h.m_slim ? 176 : 236 );
    const Vector2 c = { ( left + right ) * 0.5f, ( top + bottom ) * 0.5f };
    const Vector2 d = h.m_pinDir;
    const float   tx = std::fabs( d.x ) > 1e-3f ? ( ( right - left ) * 0.5f ) / std::fabs( d.x ) : 1e9f;
    const float   ty = std::fabs( d.y ) > 1e-3f ? ( ( bottom - top ) * 0.5f ) / std::fabs( d.y ) : 1e9f;
    Vector2       p = c + d * std::min( tx, ty );
    if ( p.x > W - S( 80 ) ) p.y = std::max( p.y, S( h.m_slim ? 320 : 444 ) );   // not under the minimap and the weather
    p.x = clampf( p.x, left, right );
    p.y = clampf( p.y, top, bottom );
    // The label inside of it (a flag and the distance), or above or below it.
    const std::string txt = TextFormat( "%s m", number( h.m_distance, h.m_distance < 20.0f ? 1 : 0 ).c_str() );
    const float       size = S( 20 ), pw = pinPillWidth( h, txt, size ) + S( 20 ), ph = S( 36 );
    auto              labelAt = [&]( Vector2 at, int where )
    {
        Vector2 q;
        if ( where == 0 ) q = at - d * ( S( 22 ) + std::fabs( d.x ) * pw * 0.5f + std::fabs( d.y ) * ph * 0.5f );
        else q = { at.x, at.y + ( where == 1 ? -1.0f : 1.0f ) * ( S( 26 ) + ph * 0.5f ) };
        q.x = clampf( q.x, pw * 0.5f + S( 6 ), W - pw * 0.5f - S( 6 ) );
        return Rectangle{ q.x - pw * 0.5f, q.y - ph * 0.5f, pw, ph };
    };
    Rectangle label = labelAt( p, 0 );
    if ( h.m_slim )   // never over the golfer or the keys' card: up along the edge until both are clear
    {
        auto over = [&]( const Rectangle &r )
        { return r.width > 0.0f && ( CheckCollisionRecs( label, r ) || CheckCollisionCircleRec( p, S( 20 ), r ) ); };
        for ( int k = 0; k < 60 && p.y > top && ( over( h.m_figure ) || over( hud::keysPlace() ) ); ++k )
        {
            p.y = std::max( top, p.y - S( 10 ) );
            label = labelAt( p, 0 );
        }
    }
    if ( h.m_touchControls )
    {
        // The touch buttons fill the edges: the nearest place along the edge, or further in, where the arrow and its
        // label keep clear of every button.
        const Vector2 along = std::fabs( d.x ) * ( right - left ) > std::fabs( d.y ) * ( bottom - top ) ? Vector2{ 0.0f, 1.0f } : Vector2{ 1.0f, 0.0f };
        const Rectangle corner = h.m_slim ? Rectangle{ hud::mapDrawn().x - S( 12 ), 0.0f, W, hud::mapDrawn().height + S( 72 ) } : Rectangle{ W - S( 260 ), 0.0f, S( 260 ), S( 444 ) };   // the minimap and the weather
        auto            clear = [&]( Rectangle r ) { return clearOfTouch( h, r, S( 6 ) ) && !CheckCollisionRecs( r, corner ); };
        float           best = 1e9f;
        Vector2         bestP = p;
        Rectangle       bestL = label;
        for ( int in = 0; in <= 24; ++in )
            for ( int k = 0; k <= 60; ++k )
                for ( int sgn : { 1, -1 } )
                {
                    if ( k == 0 && sgn < 0 ) continue;
                    Vector2 q = p - d * ( S( 20 ) * static_cast<float>( in ) ) + along * ( S( 12 ) * static_cast<float>( k * sgn ) );
                    if ( q.x < left || q.x > right || q.y < top || q.y > bottom ) continue;
                    const float cost = S( 20 ) * static_cast<float>( in ) * 1.5f + S( 12 ) * static_cast<float>( k );
                    if ( cost >= best ) continue;
                    if ( !clear( { q.x - S( 24 ), q.y - S( 24 ), S( 48 ), S( 48 ) } ) ) continue;
                    for ( int where = 0; where < 3; ++where )
                    {
                        const Rectangle l = labelAt( q, where );
                        if ( l.y < top - S( 30 ) || l.y + l.height > bottom + S( 30 ) || !clear( l ) ) continue;
                        best = cost, bestP = q, bestL = l;
                        break;
                    }
                }
        p = bestP;
        label = bestL;
    }
    const float t = static_cast<float>( GetTime() );
    p = p + d * ( std::sin( t * 4.0f ) * S( 3 ) );   // a gentle nudge in its direction
    // The arrow: a rounded triangle pointing at the pin.
    const Vector2 n = { -d.y, d.x };
    const Vector2 tip = p + d * S( 18 ), b = p - d * S( 8 );
    const Vector2 l = b + n * S( 15 ), r = b - n * S( 15 );
    DrawTriangle( tip + d * S( 3 ), l - n * S( 1 ) - d * S( 2 ), r + n * S( 1 ) - d * S( 2 ), { 255, 255, 255, 230 } );
    DrawTriangle( tip + d * S( 3 ), r + n * S( 1 ) - d * S( 2 ), l - n * S( 1 ) - d * S( 2 ), { 255, 255, 255, 230 } );
    DrawTriangle( tip, l, r, Berry );
    DrawTriangle( tip, r, l, Berry );
    pinPill( h, label, txt, size, 1.0f );
}

/** @brief The aim read-out: how far the aim line passes left or right of the pin, with a little picture of it. */
void aimOffsetLine( const HudContextS &h )
{
    if ( !aimOffsetShown( h ) ) return;
    const Ui   &ui = *h.m_ui;
    const float W = Ui::viewW();
    // Where the aim line is at the pin's distance (a putt with the aim point: against the aim point).
    const bool    point = h.m_puttAimOn;
    const Vector3 target = point ? h.m_puttAimPoint : h.m_pin;
    const Vector3 aim = { std::sin( h.m_aim ), 0.0f, std::cos( h.m_aim ) };
    const float   dist = Vector2Distance( { h.m_ball.x, h.m_ball.z }, { target.x, target.z } );
    const PinOffsetS off = pinOffset( h.m_ball, target, h.m_ball + aim * dist );
    const float   side = off.m_right;
    const bool    onPin = std::fabs( side ) < ( point ? std::max( 0.04f, 0.008f * dist ) : 1.0f );
    const std::string n = number( std::fabs( side ), std::fabs( side ) < 10.0f ? ( point && std::fabs( side ) < 1.0f ? 2 : 1 ) : 0 );
    // Far off the pin (a dogleg's line, or turned away) metres at the pin's distance say little: the angle then.
    const bool        wide = std::fabs( side ) > std::max( 25.0f, 0.15f * dist );
    const std::string a = number( std::asin( std::min( 1.0f, std::fabs( side ) / std::max( dist, 1.0f ) ) ) * 57.29578f, 0 );
    const std::string text =
        point ? ( onPin ? std::string( L( "Ziel: auf den Zielpunkt", "Aim: on the aim point" ) )
                        : std::string( TextFormat( side > 0.0f ? L( "Ziel: %s m rechts vom Zielpunkt", "Aim: %s m right of the aim point" )
                                                               : L( "Ziel: %s m links vom Zielpunkt", "Aim: %s m left of the aim point" ),
                                                   n.c_str() ) ) )
        : onPin ? std::string( L( "Ziel: genau auf die Fahne", "Aim: right on the pin" ) )
        : wide ? std::string( TextFormat( side > 0.0f ? L( "Ziel: %s Grad rechts der Fahne", "Aim: %s degrees right of the pin" )
                                                     : L( "Ziel: %s Grad links der Fahne", "Aim: %s degrees left of the pin" ),
                                          a.c_str() ) )
               : std::string( TextFormat( side > 0.0f ? L( "Ziel: %s m rechts der Fahne", "Aim: %s m right of the pin" )
                                                      : L( "Ziel: %s m links der Fahne", "Aim: %s m left of the pin" ),
                                          n.c_str() ) );
    const float size = S( 20 ), tw = ui.width( text, size ), pw = tw + S( 84 ), ph = S( 36 );
    const Rectangle r = { W * 0.5f - pw * 0.5f, S( 124 ), pw, ph };
    ui.panel( r, Paper );
    // The picture: a ruler with the flag in its middle and a tick where the aim passes.
    const float   cx = r.x + S( 36 ), by = r.y + ph - S( 9 );
    DrawLineEx( { cx - S( 22 ), by }, { cx + S( 22 ), by }, S( 2 ), { 150, 140, 128, 255 } );
    if ( point )
        aimPointIcon( { cx, by }, S( 20 ) );
    else
        flagIcon( { cx, by }, S( 20 ), 1.0f );
    const float   k = clampf( side / ( point ? std::max( 0.5f, dist * 0.1f ) : std::max( 8.0f, dist * 0.12f ) ), -1.0f, 1.0f );
    const Color   tick = paletteColor( onPin ? PaletteE::ON_PIN : PaletteE::OFF_PIN );
    const Vector2 tp = { cx + k * S( 20 ), by };
    DrawTriangle( { tp.x, tp.y + S( 1 ) }, { tp.x + S( 5 ), tp.y + S( 8 ) }, { tp.x - S( 5 ), tp.y + S( 8 ) }, tick );
    DrawTriangle( { tp.x, tp.y + S( 1 ) }, { tp.x - S( 5 ), tp.y + S( 8 ) }, { tp.x + S( 5 ), tp.y + S( 8 ) }, tick );
    ui.text( text, r.x + S( 68 ), r.y + ( ph - size ) * 0.5f - S( 1 ), size, onPin ? paletteOr( PaletteE::ON_PIN, { 52, 124, 56, 255 } ) : Ink, AlignE::LEFT, false );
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
    const float W = Ui::viewW();
    Rectangle   r;
    while ( true )
    {
        float w = ui.width( wh.m_name, S( 20 ) );
        for ( const std::string &s : how ) w = std::max( w, ui.width( s, S( 18 ) ) );
        w += S( 28 );
        r = { W - S( 14 ) - w, S( 332 ), w, S( 32 ) + S( 21 ) * static_cast<float>( how.size() ) };
        // Over the touch buttons (the swing button below it): the first line goes, the numbers stay.
        if ( how.empty() || clearOfTouch( h, r, S( 8 ) ) ) break;
        how.erase( how.begin() );
    }
    ui.panel( r, Paper );
    ui.text( wh.m_name, r.x + r.width - S( 14 ), r.y + S( 4 ), S( 20 ), Ink, AlignE::RIGHT, false );
    for ( size_t i = 0; i < how.size(); ++i )
        ui.text( how[i], r.x + r.width - S( 14 ), r.y + S( 28 ) + S( 21 ) * static_cast<float>( i ), S( 18 ), Soft, AlignE::RIGHT, false );
}

const HudRegistrarS g_beacon( "beacon", 8, &pinBeacon );     ///< built-in
const HudRegistrarS g_offset( "aimoffset", 26, &aimOffsetLine ); ///< built-in
const HudRegistrarS g_edge( "edgearrow", 28, &edgeArrow );   ///< built-in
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

bool clearOfTouch( const HudContextS &h, Rectangle r, float margin )
{
    if ( !h.m_touchControls ) return true;
    const InsetS in = Ui::inset();   // the buttons are in screen pixels, the HUD inside the safe area
    for ( const TouchControlS &c : *h.m_touchControls )
        if ( c.m_half.x <= 0.0f && CheckCollisionCircleRec( { c.m_centre.x - in.m_left, c.m_centre.y - in.m_top }, c.m_radius + margin, r ) ) return false;
    return true;
}

float mapColumnWidth( const Ui &ui, const Texture2D &map, bool slim )
{
    if ( map.id == 0 || map.height <= 0 ) return 0.0f;
    if ( slim ) return S( hud::MapHeight ) * static_cast<float>( map.width ) / static_cast<float>( map.height ) + S( hud::Edge + 4.0f );
    const std::string weather = weatherHud().m_name;
    return std::max( S( 300 ) * static_cast<float>( map.width ) / static_cast<float>( map.height ) + S( 26 ),
                     weather.empty() ? 0.0f : ui.width( weather, S( 20 ) ) + S( 42 ) );
}

void drawPlayerMark( Vector2 p, int player, Color shirt, float scale )
{
    playerMark( p, player, shirt, scale );
}

void hud::clubPicture( Vector2 c, float s, ClubKindE kind, Color col )
{
    clubIcon( c, s, kind, col );
}

static Rectangle g_under{};       ///< the slim display: what the column under the hole's line took so far in this picture (pixels)
static Rectangle g_underLast{};   ///< ... and in the last one

void hud::beginColumn()
{
    g_underLast = g_under;
    g_under = {};
}

Rectangle hud::underHoleTaken()
{
    return g_underLast;
}

Rectangle hud::underHole( const HudContextS &h, float width, float height )
{
    const float   gap = px( Gap ), thumb = strip( h ).m_club.x;
    const BeaconS bc = beaconPlace( h );
    Rectangle     r = { px( std::max( Edge, h.m_left ) ), g_under.height > 0.0f ? g_under.y + g_under.height + gap : px( Edge + TopHeight + Gap ), width, height };
    for ( int k = 0; k < 40; ++k )
    {
        // Under the pin's flag when that is here; beside a touch button, or below it.
        if ( bc.m_alpha > 0.0f && CheckCollisionRecs( r, bc.m_area ) )
            r.y = bc.m_area.y + bc.m_area.height + gap;
        else if ( clearOfTouch( h, r, px( 5 ) ) )
            break;
        else if ( r.x < thumb )
            r.x = thumb;
        else
            r.y += px( 8 );
    }
    if ( g_under.height <= 0.0f ) g_under = r;
    const float right = std::max( g_under.x + g_under.width, r.x + r.width );
    g_under.height = r.y + r.height - g_under.y;
    g_under.width = right - g_under.x;
    return r;
}

Rectangle hud::slip( const HudContextS &h, const std::vector<SlipRowS> &rows, float icon, float a )
{
    float w = 0.0f, high = px( 13 );
    for ( const SlipRowS &row : rows ) w = std::max( w, h.m_ui->width( row.m_text, pt( row.m_size ) ) ), high += pt( row.m_size ) * 1.28f;
    const Rectangle r = underHole( h, w + px( 28.0f + icon ), high );
    glass( r, a );
    float y = r.y + px( 6.5f );
    for ( const SlipRowS &row : rows )
    {
        const float line = pt( row.m_size ) * 1.28f;
        textAt( *h.m_ui, row.m_text, r.x + px( 14.0f + icon ), y + line * 0.5f, pt( row.m_size ), faded( row.m_color, a ) );
        y += line;
    }
    return r;
}

std::vector<hud::SlipRowS> hud::slipRows( const Ui &ui, const std::string &text, float size, float width, Color c )
{
    std::vector<SlipRowS> rows;
    for ( const std::string &line : menu::wrap( ui, text, pt( size ), width ) ) rows.push_back( { line, c, size } );
    return rows;
}

bool slimHud( const SettingsS &settings )
{
    return settings.m_hudStyle == 0;
}

float hudTextScale( const SettingsS &settings, bool touch, float cap )
{
    const float text = Ui::textSizeFactor( settings.m_textSize );
    if ( !touch ) return text;
    if ( !slimHud( settings ) ) return std::min( text, cap );
    return slimTouchScale( Ui::viewW(), Ui::viewH(), Ui::viewH() / 800.0f * Ui::userScale(), screenDpi(), text );
}

float slimTouchScale( float width, float height, float one, float dpi, float text )
{
    const float need = 2.05f * dpi / 25.4f / ( hud::LeastText * one ), room = std::min( width / ( 900.0f * one ), height / ( 480.0f * one ) );
    return std::max( 1.0f, std::min( std::max( need, 1.0f ) * text, std::max( room, 1.0f ) ) );
}

float hudFootLine( const SettingsS &settings )
{
    // The slim display's bubbles over the bar; the detailed one's meter with its note.
    const float free = slimHud( settings ) ? hud::Edge + hud::BarHeight + hud::BubbleRow + 18.0f : 222.0f;
    const float line = Ui::inset().m_top + Ui::viewH() - S( free );
    return std::clamp( 2.0f * line / static_cast<float>( std::max( 1, GetScreenHeight() ) ) - 1.0f, 0.2f, 0.85f );
}

Rectangle holeLineRect( const HudContextS &h, float top, float width, float height, float least )
{
    if ( h.m_slim ) return hud::underHole( h, width, height );
    // Beside the panel only if it ends before the wind gauge and no button is there.
    const float     x = S( 20 + 300 + 8 );
    const Rectangle beside = { x, S( 18 ), std::min( width, windGaugeX( h ) - S( 70 + 8 ) - x ), height };
    if ( h.m_touch && beside.width >= least && clearOfTouch( h, beside, S( 4 ) ) ) return beside;
    return { S( 20 ), top, width, height };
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
    hud::beginColumn();
    // Toasts in the round go under the wind panel (and under a standing note), never over the gauges.
    if ( h.m_toastY <= 0.0f )
        h.m_toastY = S( !h.m_note.empty() && ( h.m_aiming || h.m_swinging ) ? ( aimOffsetShown( h ) ? 220 : 182 ) : aimOffsetShown( h ) ? 166 : 128 );
    if ( !h.m_slim && ( h.m_aiming || h.m_swinging ) && h.m_hole && !quiet( h ) )   // the slim display: hud::underHole()
    {
        // While aiming the middle belongs to the wind, the aim read-out and the pin beacon: toasts go left under the
        // hole panel; where a touch button or the beacon is, in the middle, or under the beacon's flag.
        const BeaconS bc = beaconPlace( h );
        const float   tw = S( 440 ), th = S( 50 );   // as wide as a long discovery ("Discovered: Common frog")
        auto          free = [&]( Rectangle r ) { return clearOfTouch( h, r, S( 8 ) ) && ( bc.m_alpha <= 0.0f || !CheckCollisionRecs( r, bc.m_area ) ); };
        const float   below = S( 18 + ( h.m_playerCount > 1 && h.m_golfer ? 144 : 112 ) + 12 + h.m_underHole );
        const float   W = Ui::viewW();
        if ( free( { S( 20 ), below, tw, th } ) ) h.m_toastX = S( 20 ), h.m_toastY = below;
        else if ( !free( { W * 0.5f - tw * 0.5f, h.m_toastY, tw, th } ) && bc.m_alpha > 0.0f )
            h.m_toastY = bc.m_area.y + bc.m_area.height + S( 8 );
        // On a phone a button may be there as well: then the nearest gap beside or below.
        const float narrow = S( 320 );
        if ( h.m_touch && h.m_toastX < 0.0f && !free( { W * 0.5f - narrow * 0.5f, h.m_toastY, narrow, th } ) )
            for ( int k = 0; k < 156 && h.m_toastX < 0.0f; ++k )
            {
                const float x = W * 0.5f - narrow * 0.5f + ( k % 2 ? 1.0f : -1.0f ) * S( 24.0f * ( ( k % 12 + 1 ) / 2 ) ),
                            y = h.m_toastY + S( 14.0f * ( k / 12 ) );
                if ( free( { x, y, narrow, th } ) ) h.m_toastX = x, h.m_toastY = y;
            }
    }
    // Paused on a phone the list fills the space under the hole panel: the lines that hang there wait.
    auto waits = [&]( const std::string &id ) { return h.m_paused && h.m_touch && ( id == "event" || id == "ghost" || id == "drill" || id == "team" ); };
    // The slim display stands in for these panels (HudSlim.cpp), or they for it.
    auto other = [&]( const std::string &id )
    {
        static const char *const detailed[] = { "hole", "wind", "weather", "note", "aimoffset", "shot", "impact", "meter", "minimap", "hints" };
        return h.m_slim ? std::any_of( std::begin( detailed ), std::end( detailed ), [&]( const char *d ) { return id == d; } ) : id.rfind( "slim:", 0 ) == 0;
    };
    const int from = feastFinaleTime() >= 0.0f ? 80 : -1000;   // New Year's fireworks: only the banner, the toasts and how to go on
    for ( const ElementS &e : elements() )
        if ( !waits( e.m_id ) && !other( e.m_id ) && e.m_order >= from ) e.m_fn( h );
}

Image minimapImage( const Terrain &t )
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
    masterMapLines( img, t );   // a master hole's two ways (Master.h)
    return img;
}

Texture2D makeMinimap( const Terrain &t )
{
    const Image img = minimapImage( t );
    Texture2D   tex = LoadTextureFromImage( img );
    SetTextureFilter( tex, TEXTURE_FILTER_BILINEAR );
    UnloadImage( img );
    return tex;
}

}   // namespace evergreen
