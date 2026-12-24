/**
 * @file HudSlim.cpp
 * @brief The slim display (SettingsS::m_hudStyle 0): the same information as the detailed panels of GameHud.cpp on a
 *        fraction of the area, laid out so that nothing lies over the golfer, the ball or the line of play.
 *
 * Along the upper edge: the hole, par and stroke in one line; the wind and the aim; the map. Along the lower edge: the
 * club with the shot, the lie and the spin; the flat power bar with its scale in metres. Over the bar one row of
 * bubbles: the pin's place with its distance and, while the meter runs, the distance of this moment. The weather, the
 * hole's name and the keys show only when they are of use. The handwriting is in HudStyle.h.
 *
 * With touch buttons (Touch.h) the same display stands between the thumbs: the buttons show the power shots, the spin and
 * the kind of shot themselves, the club's piece is shorter, and the lower edge ends where a thumb would lie on it.
 *
 * @author Rene Weller
 */
#include "HudStyle.h"
#include "Lang.h"
#include "Palette.h"
#include "Showcase.h"
#include "SwingStage.h"
#include "Terrain.h"
#include "Touch.h"
#include "Weather.h"

#include <rlgl.h>

#include <cmath>
#include <utility>
#include <vector>

namespace evergreen
{

using namespace hud;

namespace hud
{

static Rectangle g_keys{};             ///< see keysPlace()
static Rectangle g_map{};              ///< see mapDrawn()
static double    g_mapAt = -1.0;       ///< ... drawn when
static float     g_holeRight = 0.0f;   ///< where the hole's line ends (pixels): the wind keeps clear of it

Rectangle keysPlace()
{
    return g_keys;
}

void bolt( Vector2 c, float s, Color col )
{
    const Vector2 a = { c.x + s * 0.12f, c.y - s * 0.5f }, b = { c.x - s * 0.3f, c.y + s * 0.08f },
                  m = { c.x + s * 0.06f, c.y + s * 0.08f };
    const Vector2 d = { c.x - s * 0.12f, c.y + s * 0.5f }, e = { c.x + s * 0.3f, c.y - s * 0.08f },
                  f = { c.x - s * 0.06f, c.y - s * 0.08f };
    DrawTriangle( a, b, m, col ), DrawTriangle( a, m, b, col );
    DrawTriangle( d, e, f, col ), DrawTriangle( d, f, e, col );
}

Rectangle mapDrawn()
{
    return GetTime() - g_mapAt < 0.25 ? g_map : Rectangle{};
}

Rectangle mapPlace( const HudContextS &h )
{
    // Looking ahead it grows; a moment's glide in between (once a picture, however often it is asked for).
    static float  s_large = 0.0f;
    static double s_at = -1.0;
    if ( const double now = GetTime(); now != s_at )
        s_large = approach( s_large, h.m_lookAhead && h.m_aiming ? 1.0f : 0.0f, 9.0f, std::min( GetFrameTime(), 0.05f ) ), s_at = now;
    // As far as the bar's bubbles; with touch as far as the swing button below it.
    float most = std::min( px( 430 ), Ui::viewH() - px( 2.0f * Edge + BarHeight + BubbleRow + Gap ) );
    if ( h.m_touchControls )
        for ( const TouchControlS &c : *h.m_touchControls )
            if ( c.m_id == ControlE::SWING && c.m_centre.x > Ui::viewW() * 0.5f )
                most = std::min( most, c.m_centre.y - c.m_radius - Ui::inset().m_top - px( Edge + 4.0f + Gap ) );
    const float high = lerpf( px( MapHeight ), std::max( most, px( MapHeight ) ), smooth01( s_large ) );
    const float wide =
        high * static_cast<float>( h.m_minimap->width ) / static_cast<float>( std::max( 1, h.m_minimap->height ) );
    return { Ui::viewW() - px( Edge ) - wide, px( Edge ), wide, high };
}

}   // namespace hud

namespace
{

/** @return the display is quiet now (the flyover, a replay): only the essentials */
bool quiet( const HudContextS &h )
{
    return h.m_intro >= 0.0f || ( h.m_show && h.m_show->replaying() );
}

/** @return a distance: metres with a decimal where it matters */
std::string metres( float v, float fine = 10.0f )
{
    return TextFormat( "%s m", number( v, v < fine ? 1 : 0 ).c_str() );
}

/** @brief A picture with round corners. */
void roundedPicture( const Texture2D &tex, Rectangle r, float radius, Color tint )
{
    std::vector<Vector2> rim;
    const int            seg = 8;
    const Vector2        mid[4] = { { r.x + r.width - radius, r.y + radius },
                                    { r.x + r.width - radius, r.y + r.height - radius },
                                    { r.x + radius, r.y + r.height - radius },
                                    { r.x + radius, r.y + radius } };
    for ( int c = 0; c < 4; ++c )
        for ( int k = 0; k <= seg; ++k )
        {
            const float a = ( -0.5f + 0.5f * static_cast<float>( c ) + 0.5f * static_cast<float>( k ) / seg ) * Pi;
            rim.push_back( { mid[c].x + std::cos( a ) * radius, mid[c].y + std::sin( a ) * radius } );
        }
    auto put = [&]( Vector2 p )
    {
        rlTexCoord2f( ( p.x - r.x ) / r.width, ( p.y - r.y ) / r.height );
        rlVertex2f( p.x, p.y );
    };
    rlSetTexture( tex.id );
    rlBegin( RL_QUADS );
    rlColor4ub( tint.r, tint.g, tint.b, tint.a );
    rlNormal3f( 0.0f, 0.0f, 1.0f );
    for ( size_t i = 0; i < rim.size(); ++i )
    {
        const Vector2 a = rim[i], b = rim[( i + 1 ) % rim.size()];
        put( { r.x + r.width * 0.5f, r.y + r.height * 0.5f } );
        put( b );
        put( a );
        put( a );
    }
    rlEnd();
    rlSetTexture( 0 );
}

// ------------------------------------------------------------------------------------------------ the upper edge

/** @brief One part of a line: a text, its size and its colour. */
struct PartS
{
    std::string m_text;
    float       m_size = 18.0f;
    Color       m_color = Cream;
    bool        m_joined = false;   ///< belongs to the part before it: no hairline between them
};

/** @return the width of a line of parts (pixels) */
float lineWidth( const Ui &ui, const std::vector<PartS> &parts )
{
    float w = 0.0f;
    for ( size_t i = 0; i < parts.size(); ++i )
        w += ui.width( parts[i].m_text, pt( parts[i].m_size ) ) + ( i == 0 ? 0.0f : px( parts[i].m_joined ? 7 : 23 ) );
    return w;
}

/** @brief Draws a line of parts from x on. */
void drawLine( const Ui &ui, const std::vector<PartS> &parts, float x, float cy, float a )
{
    for ( size_t i = 0; i < parts.size(); ++i )
    {
        const PartS &p = parts[i];
        if ( i > 0 && !p.m_joined ) divider( x + px( 11.5f ), cy, px( 16 ), a );
        if ( i > 0 ) x += px( p.m_joined ? 7 : 23 );
        textAt( ui, p.m_text, x, cy, pt( p.m_size ), faded( p.m_color, a ) );
        x += ui.width( p.m_text, pt( p.m_size ) );
    }
}

/** @brief The hole in one line: whose turn, number, par, stroke, the round so far; on the tee first its name and length. */
void slimHole( const HudContextS &h )
{
    if ( !h.m_hole || quiet( h ) ) return;
    const Ui   &ui = *h.m_ui;
    const float cy = px( Edge + TopHeight * 0.5f );
    const int   diff = h.m_round ? h.m_round->total( h.m_player ) - h.m_round->parSoFar( h.m_player ) : 0;
    const PartS number = { TextFormat( L( "Loch %d", "Hole %d" ), h.m_holeNumber ), 21.0f, Cream, false },
                par = { TextFormat( "Par %d", h.m_hole->m_par ), 19.0f, Mist, false };
    const std::vector<PartS> play = {
        number,
        par,
        { TextFormat( L( "Schlag %d", "Stroke %d" ), h.m_strokes + ( h.m_flying ? 0 : 1 ) ), 19.0f, Cream, false },
        { L( "Runde", "Round" ), 19.0f, Mist, false },
        { diff == 0 ? std::string( "E" ) : std::string( TextFormat( "%+d", diff ) ), 19.0f, diff <= 0 ? Meadow : Amber,
          true }
    };
    const std::vector<PartS> name = { number,
                                      { holeName( *h.m_hole ), 19.0f, Cream, true },
                                      par,
                                      { TextFormat( "%.0f m", holeLength( *h.m_hole ) ), 19.0f, Mist, false } };
    // Whose turn it is among several: a dot in the shirt's colour and the name before it.
    const bool        many = h.m_playerCount > 1 && h.m_golfer;
    const std::string who = !many ? std::string() : !h.m_turnText.empty() ? h.m_turnText : h.m_golfer->m_name;
    const float       lead = many ? px( 22 ) + ui.width( who, px( 19 ) ) + px( 23 ) : 0.0f;
    // The tee: the name for a few seconds, then what counts from stroke to stroke.
    const float n =
        h.m_aiming && h.m_strokes == 0 && h.m_aimTime < 4.6f ? 1.0f - smooth01( ( h.m_aimTime - 4.1f ) / 0.5f ) : 0.0f;
    const float w = lead + lerpf( lineWidth( ui, play ), lineWidth( ui, name ), n ) + px( 32 );
    const float x = px( std::max( Edge, h.m_left ) );
    glass( { x, px( Edge ), w, px( TopHeight ) } );
    g_holeRight = x + w;
    if ( many )
    {
        drawPlayerMark( { x + px( 23 ), cy }, h.m_player, h.m_golfer->m_shirt, 1.7f );
        textAt( ui, who, x + px( 38 ), cy, px( 19 ), Cream );
        divider( x + px( 16 ) + lead - px( 11.5f ), cy, px( 16 ) );
    }
    if ( n < 1.0f ) drawLine( ui, play, x + px( 16 ) + lead, cy, clampf( 1.0f - 2.0f * n, 0.0f, 1.0f ) );
    if ( n > 0.0f ) drawLine( ui, name, x + px( 16 ) + lead, cy, clampf( 2.0f * n - 1.0f, 0.0f, 1.0f ) );
}

/** @brief The wind sock, small: its direction as the camera looks, its reach the speed. */
void windSock( const HudContextS &h, Vector2 o, float r, float speed )
{
    DrawCircleV( o, r, { 255, 255, 255, 34 } );
    // The tick away from the camera.
    DrawTriangle( { o.x, o.y - r * 0.98f }, { o.x - r * 0.2f, o.y - r * 0.66f }, { o.x + r * 0.2f, o.y - r * 0.66f },
                  { 255, 255, 255, 120 } );
    const float   a = std::atan2( h.m_wind.x, h.m_wind.z ) - h.m_cameraYaw;
    const Vector2 d = { -std::sin( a ), -std::cos( a ) };
    const float   t = static_cast<float>( GetTime() ), fill = clampf( speed / 8.0f, 0.12f, 1.0f );
    const float   flutter = std::sin( t * ( 5.0f + speed ) ) * ( 0.10f + 0.06f * fill ) * ( 1.0f - 0.4f * fill );
    const float   len = r * ( 1.15f + 0.75f * fill );
    Vector2       prev = o - d * ( len * 0.42f );   // the sock's middle over the disc's
    float         r0 = r * 0.34f;
    for ( int k = 0; k < 4; ++k )
    {
        const float   f = static_cast<float>( k + 1 ) / 4.0f, sway = flutter * f * f;
        const Vector2 dir = Vector2Normalize( Vector2{ d.x + sway * d.y, d.y - sway * d.x } );
        const Vector2 next = prev + dir * ( len / 4.0f ), n = { -dir.y, dir.x };
        const float   r1 = r * 0.34f * ( 1.0f - 0.5f * f );
        const Color   col = k % 2 == 0 ? Color{ 242, 104, 82, 255 } : Color{ 255, 252, 244, 255 };
        for ( const bool flip : { false, true } )
        {
            const Vector2 p0 = prev + n * r0, p1 = prev - n * r0, p2 = next - n * r1, p3 = next + n * r1;
            if ( flip )
                DrawTriangle( p0, p2, p1, col ), DrawTriangle( p0, p3, p2, col );
            else
                DrawTriangle( p0, p1, p2, col ), DrawTriangle( p0, p2, p3, col );
        }
        prev = next;
        r0 = r1;
    }
}

/** @return the aim read-out shows */
bool aimShown( const HudContextS &h )
{
    return h.m_settings && h.m_settings->m_assists.m_aimOffset && h.m_hole && ( h.m_aiming || h.m_swinging ) &&
           !h.m_demo && ( h.m_distance > 2.0f || ( h.m_puttAimOn && h.m_distance > 0.8f ) );
}

/** @brief The wind and, beside it, how far the aim line passes left or right of the pin. */
void slimWind( const HudContextS &h )
{
    if ( quiet( h ) ) return;
    const Ui   &ui = *h.m_ui;
    const float cy = px( Edge + TopHeight * 0.5f ), W = Ui::viewW();
    const float speed = std::sqrt( h.m_wind.x * h.m_wind.x + h.m_wind.z * h.m_wind.z ), windW = px( 117 );
    bool        aim = aimShown( h );
    std::string text, brief;   // the same without the word for what the little flag shows: where room is short
    float       side = 0.0f, dist = 1.0f;
    bool        on = false;
    const bool  point = h.m_puttAimOn;
    if ( aim )
    {
        // Where the aim line is at the pin's distance (a putt with the aim point: against the aim point).
        const Vector3 target = point ? h.m_puttAimPoint : h.m_pin,
                      dir = { std::sin( h.m_aim ), 0.0f, std::cos( h.m_aim ) };
        dist = Vector2Distance( { h.m_ball.x, h.m_ball.z }, { target.x, target.z } );
        side = pinOffset( h.m_ball, target, h.m_ball + dir * dist ).m_right;
        on = std::fabs( side ) < ( point ? std::max( 0.04f, 0.008f * dist ) : 1.0f );
        const float       off = std::fabs( side );
        const bool        right = side > 0.0f;
        const std::string n = number( off, off >= 10.0f ? 0 : point && off < 1.0f ? 2 : 1 );
        if ( point && on ) text = L( "auf den Zielpunkt", "on the aim point" );
        else if ( point )
        {
            text = TextFormat( right ? L( "%s m rechts vom Zielpunkt", "%s m right of the aim point" )
                                     : L( "%s m links vom Zielpunkt", "%s m left of the aim point" ),
                               n.c_str() );
            brief = TextFormat( right ? L( "%s m rechts", "%s m right" ) : L( "%s m links", "%s m left" ), n.c_str() );
        }
        else if ( on ) text = L( "genau auf die Fahne", "right on the pin" );
        else if ( off > std::max( 25.0f, 0.15f * dist ) )
        {
            // Far off the pin (a dogleg's line, or turned away) metres at its distance say little: the angle then.
            const std::string deg = number( std::asin( std::min( 1.0f, off / std::max( dist, 1.0f ) ) ) * 57.29578f, 0 );
            text = TextFormat( right ? L( "%s Grad rechts der Fahne", "%s degrees right of the pin" )
                                     : L( "%s Grad links der Fahne", "%s degrees left of the pin" ),
                               deg.c_str() );
            brief = TextFormat( right ? L( "%s Grad rechts", "%s degrees right" ) : L( "%s Grad links", "%s degrees left" ),
                                deg.c_str() );
        }
        else
        {
            text = TextFormat( right ? L( "%s m rechts der Fahne", "%s m right of the pin" )
                                     : L( "%s m links der Fahne", "%s m left of the pin" ),
                               n.c_str() );
            brief = TextFormat( right ? L( "%s m rechts", "%s m right" ) : L( "%s m links", "%s m left" ), n.c_str() );
        }
    }
    // The wind keeps its place however long the aim's text is; between the hole's line and what stands at the right (the
    // map, touch buttons) it moves over or, where that is not enough, says it in fewer words.
    float most = h.m_minimap && h.m_minimap->id != 0 ? mapPlace( h ).x - px( 4 + Gap ) : W - px( Edge );
    if ( h.m_touchControls )
        for ( const TouchControlS &c : *h.m_touchControls )
            if ( c.m_half.x <= 0.0f && c.m_centre.y - c.m_radius - Ui::inset().m_top < px( Edge + TopHeight ) && c.m_centre.x > W * 0.5f )
                most = std::min( most, c.m_centre.x - c.m_radius - Ui::inset().m_left - px( Gap ) );
    const float least = g_holeRight + px( Gap );
    auto        wide = [&]( const std::string &t ) { return windW + ( aim ? px( 74 ) + ui.width( t, px( 19 ) ) : 0.0f ); };
    if ( !brief.empty() && wide( text ) > most - least ) text = brief;
    if ( aim && wide( text ) > most - least ) aim = false;   // only the wind: the map, large, takes the room
    // Right of the middle: there the previewed flight has its top while aiming, and the ball its way up.
    const float want = W * 0.5f + px( 52 );
    const float x = std::max( least, std::min( want, most - std::max( wide( text ), aim ? windW + px( 250 ) : 0.0f ) ) );
    glass( { x, px( Edge ), wide( text ), px( TopHeight ) } );
    windSock( h, { x + px( 25 ), cy }, px( 14 ), speed );
    textAt( ui, TextFormat( "%s m/s", number( speed, 1 ).c_str() ), x + px( 46 ), cy, px( 19 ), Cream );
    if ( !aim ) return;
    divider( x + windW, cy, px( 16 ) );
    // A ruler with the flag (or the aim point) in its middle and a mark where the aim passes.
    const float cx = x + windW + px( 33 ), by = cy + px( 7 );
    DrawRectangleRounded( { cx - px( 20 ), by - px( 1 ), px( 40 ), px( 2 ) }, 1.0f, 4, { 255, 255, 255, 130 } );
    if ( point )
    {
        const Color teal = paletteOr( PaletteE::AIM_POINT, { 96, 220, 210, 255 } );
        DrawLineEx( { cx, by }, { cx, by - px( 17 ) }, px( 1.6f ), Cream );
        DrawTriangle( { cx, by - px( 17 ) }, { cx, by - px( 9 ) }, { cx + px( 10 ), by - px( 13 ) }, teal );
        DrawTriangle( { cx, by - px( 17 ) }, { cx + px( 10 ), by - px( 13 ) }, { cx, by - px( 9 ) }, teal );
    }
    else
        flag( { cx, by }, px( 18 ) );
    const float k =
        clampf( side / ( point ? std::max( 0.5f, dist * 0.1f ) : std::max( 8.0f, dist * 0.12f ) ), -1.0f, 1.0f );
    const Color   mark = onGlass( paletteColor( on ? PaletteE::ON_PIN : PaletteE::OFF_PIN ) );
    const Vector2 tp = { cx + k * px( 18 ), by + px( 1 ) };
    DrawTriangle( tp, { tp.x - px( 5 ), tp.y + px( 8 ) }, { tp.x + px( 5 ), tp.y + px( 8 ) }, mark );
    textAt( ui, text, x + windW + px( 60 ), cy, px( 19 ), on ? mark : Cream );
}

/** @brief A standing note under the hole's line: why the ball lies where it lies (penalties), a master hole's choice. */
void slimNote( const HudContextS &h )
{
    if ( h.m_note.empty() || !( h.m_aiming || h.m_swinging ) ) return;
    slip( h, slipRows( *h.m_ui, h.m_note, 19.0f, px( 340 ), Amber ) );
}

/** @brief The hole from above: small in the corner, large while looking ahead. */
void slimMap( const HudContextS &h )
{
    if ( !h.m_minimap || h.m_minimap->id == 0 || !h.m_terrain || quiet( h ) ) return;
    const Rectangle r = mapPlace( h );
    const float     k = r.height / px( MapHeight ), radius = px( 12 );
    g_map = r, g_mapAt = GetTime();
    glass( { r.x - px( 4 ), r.y - px( 4 ), r.width + px( 8 ), r.height + px( 8 ) }, 1.0f, radius + px( 4 ) );
    roundedPicture( *h.m_minimap, r, std::min( radius, r.width * 0.5f ), { 255, 255, 255, 238 } );
    const Vector2 lo = h.m_terrain->gridMin(), hi = h.m_terrain->gridMax();
    auto          at = [&]( Vector3 p )
    {
        return Vector2{ r.x + ( hi.x - p.x ) / ( hi.x - lo.x ) * r.width,
                        r.y + ( hi.y - p.z ) / ( hi.y - lo.y ) * r.height };
    };
    const Vector2 pin = at( h.m_pin ), ball = at( h.m_ball );
    const float   grow = 1.0f + 0.35f * ( k - 1.0f );
    if ( h.m_aiming || h.m_swinging )
    {
        const Vector2 d = { -std::sin( h.m_aim ), -std::cos( h.m_aim ) };
        float         len = h.m_carry / ( hi.y - lo.y ) * r.height;   // as far as the map goes
        if ( std::fabs( d.x ) > 1e-4f )
            len = std::min( len, std::max( 0.0f, ( ( d.x > 0.0f ? r.x + r.width : r.x ) - ball.x ) / d.x - px( 3 ) ) );
        if ( std::fabs( d.y ) > 1e-4f )
            len = std::min( len, std::max( 0.0f, ( ( d.y > 0.0f ? r.y + r.height : r.y ) - ball.y ) / d.y - px( 3 ) ) );
        const Vector2 end = ball + d * len;
        DrawLineEx( ball, end, px( 1.6f ) * grow, { 255, 255, 255, 190 } );
        DrawCircleV( end, px( 2.2f ) * grow, { 255, 255, 255, 230 } );
    }
    flag( pin, px( 14 ) * grow );
    for ( int i = 0; i < h.m_playerCount - 1 && i < 3; ++i )
        if ( const HudContextS::OtherS &o = h.m_others[i]; !o.m_finished )
            drawPlayerMark( at( o.m_pos ), i < h.m_player ? i : i + 1, o.m_color, 0.85f * grow );
    DrawCircleV( ball, px( 4.4f ) * grow, { 30, 40, 34, 255 } );
    DrawCircleV( ball, px( 3.4f ) * grow, WHITE );
}

/** @brief The weather under the map: for a few seconds on the tee, when it changes, and before each shot it matters for. */
void slimWeather( const HudContextS &h )
{
    if ( !h.m_hole || !h.m_minimap || h.m_minimap->id == 0 || quiet( h ) ) return;
    const WeatherHudS wh = weatherHud();
    if ( wh.m_name.empty() ) return;
    static std::string s_name;
    static double      s_since = -100.0;
    if ( wh.m_name != s_name ) s_name = wh.m_name, s_since = GetTime();
    const bool  matters = wh.m_wet || wh.m_gustPercent != 0;
    const float shot = h.m_aiming && ( h.m_strokes == 0 || matters ) ? h.m_aimTime : 99.0f;
    const float age = std::min( shot, static_cast<float>( GetTime() - s_since ) );
    const float a = smooth01( age / 0.25f ) * ( 1.0f - smooth01( ( age - 4.1f ) / 0.5f ) );
    if ( a <= 0.0f ) return;
    std::vector<std::string> how;
    if ( wh.m_wet )
    {
        how.push_back( L( "Grüns langsamer", "Greens slower" ) );
        if ( wh.m_rollPercent != 0 )
            how.push_back( TextFormat( L( "Rollen %+d %%", "Roll %+d %%" ), wh.m_rollPercent ) );
    }
    else if ( wh.m_gustPercent != 0 )
        how.push_back( TextFormat( L( "Böen %+d %%", "Gusts %+d %%" ), wh.m_gustPercent ) );
    const Ui &ui = *h.m_ui;
    float     w = ui.width( wh.m_name, pt( 18 ) );
    for ( const std::string &s : how ) w = std::max( w, ui.width( s, pt( 18 ) ) );
    const Rectangle map = mapPlace( h );
    Rectangle r = { Ui::viewW() - px( Edge - 4.0f ) - w - px( 26 ), map.y + map.height + px( 4 + Gap ), w + px( 26 ),
                    px( 30 ) + px( 22 ) * static_cast<float>( how.size() ) };
    if ( h.m_touch && h.m_lookAhead ) return;   // the map is large and the swing button below it
    // A touch button is there: left of the buttons, else it waits for a moment without them.
    for ( int k = 0; k < 30 && !clearOfTouch( h, r, px( 5 ) ); ++k ) r.x -= px( 10 );
    if ( !clearOfTouch( h, r, px( 5 ) ) ) return;
    glass( r, a );
    textAt( ui, wh.m_name, r.x + r.width - px( 13 ), r.y + px( 15.5f ), pt( 18 ), faded( Cream, a ), AlignE::RIGHT );
    for ( size_t i = 0; i < how.size(); ++i )
        textAt( ui, how[i], r.x + r.width - px( 13 ), r.y + px( 37 ) + px( 22 ) * static_cast<float>( i ), pt( 18 ),
                faded( Mist, a ), AlignE::RIGHT );
}

// ------------------------------------------------------------------------------------------------ the lower edge

/** @brief The spin's name over the club's piece once it is off the middle; a left-hander's same curve has the other name. */
void slimSpin( const HudContextS &h, Rectangle r )
{
    const Ui     &ui = *h.m_ui;
    const Vector2 i = h.m_setup->m_impact;
    const bool leftCurve = h.m_leftHanded ? i.x > 0.35f : i.x < -0.35f,
               rightCurve = h.m_leftHanded ? i.x < -0.35f : i.x > 0.35f;
    std::string spin = i.y > 0.35f ? L( "Topspin", "Topspin" ) : i.y < -0.35f ? L( "Rückspin", "Backspin" ) : "";
    if ( leftCurve || rightCurve ) spin += std::string( spin.empty() ? "" : " · " ) + ( leftCurve ? "Draw" : "Fade" );
    if ( spin.empty() ) return;
    const float w = ui.width( spin, pt( 18 ) ) + px( 24 );
    glass( { r.x + r.width - w, r.y - px( 6 + 30 ), w, px( 30 ) } );
    textAt( ui, spin, r.x + r.width - w * 0.5f, r.y - px( 21 ), pt( 18 ), Amber, AlignE::CENTER );
}

/** @brief The club: what it is and which shot, under it the lie and the height to the pin; the power shots; the spin. */
void slimClub( const HudContextS &h )
{
    if ( !h.m_setup || ( !h.m_aiming && !h.m_swinging ) ) return;
    const Ui       &ui = *h.m_ui;
    const Rectangle r = strip( h ).m_club;
    const bool      putt = h.m_setup->m_type == ShotTypeE::PUTT;
    glass( r );
    clubPicture( { r.x + px( 28 ), r.y + r.height * 0.5f }, px( 38 ), club( h.m_setup->m_club ).m_kind, Cream );
    const float x = r.x + px( 52 ), y1 = r.y + px( 18 ), y2 = r.y + px( 38 );
    // The right part: the green's colours for a putt, else the power shots, the favourite's star and the spin.
    const float       right = putt || h.m_touch ? r.x + r.width - px( 6 ) : r.x + r.width - px( 136 );
    const std::string name = clubName( h.m_setup->m_club ), type = shotTypeName( h.m_setup->m_type );
    const float       typeW = ui.width( type, pt( 18 ) );
    float             size = px( 21 );
    while ( size > pt( 18 ) && x + ui.width( name, size ) + px( 8 ) + typeW > right - px( 4 ) ) size -= px( 0.5f );
    textAt( ui, name, x, y1, size, Cream );
    if ( !putt ) textAt( ui, type, x + ui.width( name, size ) + px( 8 ), y1 + px( 0.8f ), pt( 18 ), Meadow );
    std::string under = surfaceName( h.m_lie );
    // The pin's distance stands at the beacon and on the bar; without both of them here.
    if ( h.m_settings && !h.m_settings->m_assists.m_powerMark && ( !h.m_settings->m_assists.m_pinBeacon || putt ) )
        under = TextFormat( L( "Fahne %s", "Pin %s" ), metres( h.m_distance, 20.0f ).c_str() );
    textAt( ui, under, x, y2, pt( 18 ), Mist );
    float       used = x + ui.width( under, pt( 18 ) );   // where the second line ends
    const float dz = h.m_pin.y - h.m_ball.y;
    if ( std::fabs( dz ) >= ( putt ? 0.15f : 1.0f ) )
    {
        // The height to the pin: an arrow and the metres.
        const std::string t =
            putt ? TextFormat( "%s m", number( std::fabs( dz ), 2 ).c_str() ) : TextFormat( "%.0f m", std::fabs( dz ) );
        const Color   col = onGlass( paletteColor( dz > 0.0f ? PaletteE::HEIGHT_UP : PaletteE::HEIGHT_DOWN ) );
        const float   ax = used + px( 17 ), s = px( 6.5f ), dirn = dz > 0.0f ? -1.0f : 1.0f;
        const Vector2 tip = { ax, y2 + dirn * s };
        DrawTriangle( tip, { ax - s * 0.9f, y2 - dirn * s * 0.3f }, { ax + s * 0.9f, y2 - dirn * s * 0.3f }, col );
        DrawTriangle( tip, { ax + s * 0.9f, y2 - dirn * s * 0.3f }, { ax - s * 0.9f, y2 - dirn * s * 0.3f }, col );
        DrawRectangleRec( { ax - s * 0.25f, std::min( y2 - dirn * s, y2 ), s * 0.5f, s }, col );
        textAt( ui, t, ax + px( 10 ), y2, pt( 18 ), col );
        used = ax + px( 10 ) + ui.width( t, pt( 18 ) );
    }
    if ( putt )
    {
        if ( !h.m_settings || !h.m_settings->m_assists.m_slopeGrid ) return;
        // What the colours on the green say (against the hole).
        std::string words[2] = { L( "höher", "higher" ), L( "tiefer als das Loch", "lower than the hole" ) };
        auto        legendX = [&]()
        { return r.x + r.width - px( 14 ) - std::max( ui.width( words[0], pt( 18 ) ), ui.width( words[1], pt( 18 ) ) ); };
        if ( legendX() - px( 26 ) < used ) words[1] = L( "tiefer", "lower" );   // a short piece
        const float lx = legendX();
        for ( const int i : { 1, 0 } )
        {
            const float wy = i ? y2 : y1;
            textAt( ui, words[i], lx, wy, pt( 18 ), Mist );
            const Rectangle q = { lx - px( 18 ), wy - px( 6 ), px( 12 ), px( 12 ) };
            DrawRectangleRounded( q, 0.4f, 4, paletteColor( i ? PaletteE::LEGEND_LOW : PaletteE::LEGEND_HIGH ) );
            if ( colourAid() )   // the map's marks: + higher, - lower
            {
                DrawRectangleRec( { q.x + px( 2 ), wy - px( 1 ), px( 8 ), px( 2 ) }, WHITE );
                if ( !i ) DrawRectangleRec( { q.x + px( 5 ), wy - px( 4 ), px( 2 ), px( 8 ) }, WHITE );
            }
        }
        return;
    }
    slimSpin( h, r );
    if ( h.m_touch ) return;   // the buttons show the rest themselves
    // The power shots left; switched on, it glows.
    const float cy = r.y + r.height * 0.5f, bx = right + px( 22 );
    const bool  on = h.m_setup->m_powerShot;
    divider( right, cy, px( 30 ) );
    if ( on )
        DrawRectangleRounded( { bx - px( 15 ), cy - px( 14 ), px( 36 ), px( 28 ) }, 0.6f, 8, { 236, 120, 58, 255 } );
    const Color pc = on ? Cream : h.m_powerShots > 0 ? Amber : faded( Mist, 0.5f );
    bolt( { bx - px( 3 ), cy }, px( 19 ), pc );
    textAt( ui, TextFormat( "%d", h.m_powerShots ), bx + px( 6 ), cy, pt( 18 ), pc );
    // The impact point on the ball.
    const Vector2 c = { r.x + r.width - px( 32 ), cy }, i = h.m_setup->m_impact;
    const float   ball = px( 19 );
    DrawCircleV( c, ball, { 250, 250, 246, 255 } );
    DrawLineEx( { c.x - ball, c.y }, { c.x + ball, c.y }, 1.0f, { 206, 202, 194, 255 } );
    DrawLineEx( { c.x, c.y - ball }, { c.x, c.y + ball }, 1.0f, { 206, 202, 194, 255 } );
    DrawCircleV( { c.x + i.x * ball * 0.76f, c.y - i.y * ball * 0.76f }, px( 4.6f ), { 222, 78, 66, 255 } );
}

/** @brief The meter's zones told apart by shape too: the window framed, its perfect middle marked by two points. */
void barShapes( float x0, float x1, float mid, float p0, float p1, float y, float bh )
{
    DrawRectangleLinesEx( { x0, y - px( 4 ), x1 - x0, bh + px( 8 ) }, px( 1.6f ), WHITE );
    DrawRectangleLinesEx( { p0, y - px( 4 ), p1 - p0, bh + px( 8 ) }, px( 1.4f ), { 20, 20, 20, 255 } );
    for ( const float dirn : { -1.0f, 1.0f } )
    {
        const float   e = dirn < 0.0f ? y - px( 5 ) : y + bh + px( 5 );
        const Vector2 tip = { mid, e }, l = { mid - px( 5 ), e + dirn * px( 7 ) },
                      r = { mid + px( 5 ), e + dirn * px( 7 ) };
        DrawTriangle( tip, l, r, WHITE );
        DrawTriangle( tip, r, l, WHITE );
    }
}

/**
 * @brief The power bar: the accuracy window at its left end, the power as a stretch in metres, the pin's flag where the
 *        ball reaches it, the marker; over it the pin's bubble and the live distance, which never lie on each other.
 */
void slimMeter( const HudContextS &h )
{
    if ( !h.m_meter || !h.m_setup ) return;
    const SwingMeter &m = *h.m_meter;
    const Ui         &ui = *h.m_ui;
    // After the strike it stays a moment (the result shows on it), then slides away.
    const float after = h.m_flying && h.m_show && !h.m_result ? h.m_show->tagAge() : 99.0f;
    if ( !h.m_aiming && !h.m_swinging && after > 0.9f ) return;
    const float slide = after < 99.0f ? smooth01( ( after - 0.6f ) / 0.3f ) * px( 130 ) : 0.0f;
    StripS      s = strip( h );
    s.m_bar.y += slide, s.m_y += slide;
    const float x0 = s.m_x0, bw = s.m_w, y = s.m_y, bh = s.m_h, lo = -0.3f, hi = 1.0f;
    auto        X = [&]( float v ) { return x0 + ( v - lo ) / ( hi - lo ) * bw; };
    // The same numbers as the preview and the power mark: metres for a power, the pin's place on the scale. Once the
    // ball is on its way they stay as they were for this shot.
    static float     s_full = 0.0f, s_distance = 0.0f;
    static PinPowerS s_pin;
    if ( !h.m_flying ) s_full = h.m_carry, s_distance = h.m_distance, s_pin = h.m_pinPower;
    const float     full = s_full, distance = s_distance;
    const PinPowerS pin = s_pin;
    const bool      mark = h.m_settings && h.m_settings->m_assists.m_powerMark && full > 0.1f;
    const bool      out = mark && !pin.m_reach;   // the club cannot reach the pin
    const float     rec = out ? 1.0f : clampf( pin.m_power, 0.0f, 1.0f ), like = full * rec, differs = like - distance;
    const bool      putting = h.m_setup->m_type == ShotTypeE::PUTT;
    const bool      other = mark && !out &&
                       std::fabs( differs ) >
                           std::max( putting ? 0.6f : 2.0f, 0.06f * distance );   // plays longer or shorter than it is
    const bool runs = m.state() == SwingMeter::StateE::RISING || m.state() == SwingMeter::StateE::FALLING ||
                      m.state() == SwingMeter::StateE::DONE;
    const bool  rising = m.state() == SwingMeter::StateE::RISING;
    const float at = rising ? m.marker() : m.power();   // the power now, or the one set

    powerBar( s, m );
    // The scale: metres at the quarters (on a short bar only the half) and, brighter, at full power.
    const float sy = y + bh + px( 14 ), one = ui.width( metres( full ), pt( 18 ) );
    const bool  tight = X( 0.75f ) + one * 0.5f + px( 8 ) > X( 1.0f ) - ui.width( metres( full ), px( 20 ) ) || X( 0.25f ) - X( 0.0f ) < one + px( 8 );
    for ( const float q : { 0.25f, 0.5f, 0.75f } )
        if ( !tight || q == 0.5f ) textAt( ui, metres( full * q ), X( q ), sy, pt( 18 ), Mist, AlignE::CENTER );
    textAt( ui, metres( full ), X( 1.0f ), sy, px( 20 ), Cream, AlignE::RIGHT );

    const float rowH = px( 32 ), rowY = s.m_bar.y - px( 4 ) - rowH;   // the bubbles
    const float pole = X( rec );
    if ( mark )
    {
        // The power for the pin: a bright band on the bar.
        const float x1 = X( std::max( rec - 0.04f, 0.0f ) ), x2 = X( std::min( rec + 0.04f, 1.0f ) );
        DrawRectangleRounded( { x1, y - px( 2 ), x2 - x1, bh + px( 4 ) }, 0.35f, 4, { 255, 255, 255, 120 } );
    }
    if ( m.state() == SwingMeter::StateE::FALLING || m.state() == SwingMeter::StateE::DONE )
    {
        powerSet( s, m );
    }
    // The live read-out: where the ball would go at this power; frozen at the power set, with the distance to the pin.
    std::string big, small;
    Color       tint = Cream;
    bool        fits = false;
    float       liveW = 0.0f, liveX = 0.0f;
    bool        leftOfPin = false, crosses = false;
    if ( runs )
    {
        const float dist = full * clampf( at, 0.0f, 1.0f );
        const float over = out ? dist - full - pin.m_short : dist - like;   // positive: too far
        if ( mark )
        {
            const bool inside = std::fabs( over ) <= 0.04f * full || ( out && at >= 0.96f );
            tint = mixColor( paletteColor( inside        ? PaletteE::READ_ON
                                           : over > 0.0f ? PaletteE::READ_OVER
                                                         : PaletteE::READ_UNDER ),
                             WHITE, 0.58f );
            fits = inside;
            if ( rising )
                small = inside        ? L( "passt", "right" )
                        : over > 0.0f ? L( "zu weit", "too far" )
                                      : L( "zu kurz", "too short" );
            else
                small = TextFormat( "%s%s m", over < 0.0f ? "-" : "+",
                                    number( std::fabs( over ), std::fabs( over ) < 10.0f ? 1 : 0 ).c_str() );
        }
        big = metres( dist );
        liveW = ui.width( big, px( 28 ) ) + ( small.empty() ? 0.0f : px( 8 ) + ui.width( small, pt( 18 ) ) ) + px( 24 );
        liveX = clampf( X( clampf( at, 0.0f, 1.0f ) ) - liveW * 0.5f, x0 - px( 8 ), s.m_bar.x + s.m_bar.width - liveW );
        // It keeps to its side of the pin's pole: left of it until the power is reached, then right of it (at the bar's
        // very end over the pole; the pin's own bubble is a row higher then).
        const float most = s.m_bar.x + s.m_bar.width, air = px( 22 );   // enough that the two read as two, also on a short putt
        leftOfPin = mark && ( at <= rec || out );
        if ( leftOfPin )
            liveX = std::min( liveX, pole - air - liveW );
        else if ( mark )
            liveX = std::min( std::max( liveX, pole + air ), most - liveW ), crosses = liveX < pole + air - px( 2 );
    }
    if ( mark )
    {
        // The pin: its flag on a pole through the bar, beside it the distance and, where the slope or the run makes a
        // difference, how far it plays; out of reach, what is left after a full shot.
        const std::string first =
            out ? std::string( TextFormat( L( "noch %s m", "%s m" ), number( pin.m_short, 0 ).c_str() ) )
                : metres( distance );
        const std::string then =
            out     ? std::string( L( "bis zur Fahne", "left to the pin" ) )
            : other ? std::string( TextFormat( L( "spielt wie %s", "plays like %s" ), metres( like ).c_str() ) )
                    : std::string();
        const float fw = ui.width( first, px( 20 ) ), tw = then.empty() ? 0.0f : px( 8 ) + ui.width( then, pt( 18 ) ),
                    wide = px( 24 ) + fw + tw + px( 11 );
        const bool  room = pole + wide <= s.m_bar.x + s.m_bar.width;
        const float dirn = runs   ? ( leftOfPin && room          ? 1.0f
                                      : leftOfPin                ? -1.0f
                                      : pole - wide >= s.m_bar.x ? -1.0f
                                                                 : 1.0f )
                           : room ? 1.0f
                                  : -1.0f;
        const bool  stacked =
            crosses ||
            ( runs && ( leftOfPin ? dirn < 0.0f : dirn > 0.0f ) );   // both on one side: the pin's goes a row up
        const float     lift = rowY - ( stacked ? rowH + px( 4 ) : 0.0f );
        const Rectangle b = { dirn > 0.0f ? pole : pole - wide, lift, wide, rowH };
        glass( b );
        DrawLineEx( { pole, y + bh + px( 3 ) }, { pole, lift + px( 3 ) }, px( 4.6f ), { 22, 34, 29, 200 } );
        DrawLineEx( { pole, y + bh + px( 2 ) }, { pole, lift + px( 4 ) }, px( 2.4f ), Cream );
        const Vector2 p0 = { pole, lift + px( 4 ) }, p1 = { pole, lift + px( 20 ) },
                      p2 = { pole + dirn * px( 19 ), lift + px( 12 ) };
        DrawTriangle( p0, p1, p2, FlagRed );
        DrawTriangle( p0, p2, p1, FlagRed );
        const float tx = dirn > 0.0f ? b.x + px( 24 ) : b.x + px( 11 ), cy = lift + rowH * 0.5f;
        textAt( ui, first, tx, cy, px( 20 ), Cream );
        if ( !then.empty() ) textAt( ui, then, tx + fw + px( 8 ), cy + px( 0.8f ), pt( 18 ), other ? Amber : Mist );
    }
    if ( runs )
    {
        powerMarker( s, m );
        const Rectangle b = { liveX, rowY - px( 3 ), liveW, rowH + px( 3 ) };
        glass( b, 1.0f, 0.0f, { 18, 28, 24, 214 } );
        textAt( ui, big, b.x + px( 12 ), b.y + b.height * 0.5f, px( 28 ), fits ? tint : Cream );
        if ( !small.empty() )
            textAt( ui, small, b.x + b.width - px( 12 ), b.y + b.height * 0.5f + px( 2 ), pt( 18 ), tint,
                    AlignE::RIGHT );
    }
    // The perfect flash: a burst of light from the window and rays.
    if ( after < 0.9f && h.m_show && h.m_show->tagPerfect() )
    {
        const float   k = 1.0f - after / 0.9f;
        const Vector2 c = { X( 0.0f ), y + bh * 0.5f };
        glass( s.m_bar, k * k, 0.0f, { 255, 244, 200, 120 } );
        for ( int r = 0; r < 10; ++r )
        {
            const float   a = static_cast<float>( r ) * 0.628f + after * 1.5f;
            const Vector2 d = { std::cos( a ), std::sin( a ) };
            const float   r0 = px( 14 ) + after * px( 50 ), r1 = r0 + px( 22 ) * k;
            DrawLineEx( c + d * r0, c + d * r1, px( 3.4f ) * k, faded( { 255, 226, 120, 255 }, k ) );
        }
        DrawCircleV( c, px( 13 ) * k, faded( { 255, 255, 240, 255 }, k ) );
    }
}

// ------------------------------------------------------------------------------------------------ the keys

/** @return the width of a key's cap (pixels) */
float capWidth( const Ui &ui, const std::string &key )
{
    return std::max( px( 26 ), ui.width( key, pt( 18 ) ) + px( 14 ) );
}

/** @brief A key's cap with its letter, its right edge at `right`. */
void keyCap( const Ui &ui, const std::string &key, float right, float cy, float a )
{
    const float w = capWidth( ui, key );
    DrawRectangleRounded( { right - w, cy - px( 11.5f ), w, px( 23 ) }, 0.4f, 6, faded( { 255, 250, 238, 226 }, a ) );
    textAt( ui, key, right - w * 0.5f, cy, pt( 18 ), faded( { 36, 48, 40, 255 }, a ), AlignE::CENTER );
}

}   // namespace

void hud::powerBar( const StripS &s, const SwingMeter &m )
{
    const float     x0 = s.m_x0, bw = s.m_w, y = s.m_y, bh = s.m_h;
    const BarScaleS X = { x0, bw };
    const bool      rising = m.state() == SwingMeter::StateE::RISING, runs = m.state() != SwingMeter::StateE::IDLE;
    const float     at = rising ? m.marker() : m.power();   // the power now, or the one set
    glass( s.m_bar );
    // The bar: from the impact line to full power; while the meter runs, what is reached shines and the rest waits.
    DrawRectangleRounded( { x0, y, bw, bh }, 1.0f, 10, { 255, 255, 255, 30 } );
    const Color low = paletteColor( PaletteE::METER_LOW ), top = paletteColor( PaletteE::METER_FULL );
    auto        stretch = [&]( float a, float b, float alpha )
    {
        if ( b <= a ) return;
        DrawRectangleGradientEx( { X( a ), y, X( b ) - X( a ), bh }, faded( mixColor( low, top, a ), alpha ),
                                 faded( mixColor( low, top, a ), alpha ), faded( mixColor( low, top, b ), alpha ),
                                 faded( mixColor( low, top, b ), alpha ) );
    };
    const float reached = clampf( at, 0.0f, 0.985f );   // the round end is drawn by itself
    if ( runs )
        stretch( 0.0f, reached, 1.0f ), stretch( reached, 0.985f, 0.42f );
    else
        stretch( 0.0f, 0.985f, 0.94f );
    {
        const Color end = faded( top, runs && at < 0.985f ? 0.42f : runs ? 1.0f : 0.94f );
        DrawCircleSector( { X( 1.0f ) - bh * 0.5f, y + bh * 0.5f }, bh * 0.5f, -90.0f, 90.0f, 12, end );
        if ( X( 1.0f ) - bh * 0.5f > X( 0.985f ) )
            DrawRectangleRec( { X( 0.985f ), y, X( 1.0f ) - bh * 0.5f - X( 0.985f ), bh }, end );
    }
    for ( const float q : { 0.25f, 0.5f, 0.75f } )
        DrawRectangleRec( { X( q ) - px( 1 ), y, px( 2 ), bh }, { 255, 255, 255, 150 } );
    // The accuracy window round the impact line, its perfect middle softly glowing.
    const float w = m.window(), glow = 0.5f + 0.5f * std::sin( static_cast<float>( GetTime() ) * 5.0f );
    DrawRectangleRounded( { X( -w ), y - px( 3 ), X( w ) - X( -w ), bh + px( 6 ) }, 0.45f, 6,
                          paletteColor( PaletteE::METER_WINDOW ) );
    DrawRectangleRounded(
        { X( -w * 0.25f ) - px( 3 ), y - px( 5 ), X( w * 0.25f ) - X( -w * 0.25f ) + px( 6 ), bh + px( 10 ) }, 0.5f, 6,
        faded( { 255, 236, 150, 255 }, 0.25f + 0.25f * glow ) );
    DrawRectangleRec( { X( -w * 0.25f ), y - px( 3 ), X( w * 0.25f ) - X( -w * 0.25f ), bh + px( 6 ) },
                      paletteColor( PaletteE::METER_PERFECT ) );
    DrawRectangleRec( { X( 0.0f ) - px( 1 ), y - px( 5 ), px( 2 ), bh + px( 10 ) }, WHITE );
    if ( colourAid() ) barShapes( X( -w ), X( w ), X( 0.0f ), X( -w * 0.25f ), X( w * 0.25f ), y, bh );
}

void hud::powerSet( const StripS &s, const SwingMeter &m )
{
    const float     y = s.m_y, bh = s.m_h;
    const BarScaleS X = { s.m_x0, s.m_w };
    // The power set.
    const float mx = X( m.power() );
    DrawRectangleRounded( { mx - px( 3 ), y - px( 6 ), px( 6 ), bh + px( 12 ) }, 1.0f, 4, { 24, 30, 26, 255 } );
    DrawRectangleRounded( { mx - px( 2 ), y - px( 5 ), px( 4 ), bh + px( 10 ) }, 1.0f, 4,
                          onGlass( paletteColor( PaletteE::METER_SET ) ) );
    if ( colourAid() )   // the set power wears a point, so it is not taken for the running marker
    {
        DrawTriangle( { mx - px( 7 ), y - px( 11 ) }, { mx, y - px( 3 ) }, { mx + px( 7 ), y - px( 11 ) }, WHITE );
        DrawTriangle( { mx - px( 7 ), y - px( 11 ) }, { mx + px( 7 ), y - px( 11 ) }, { mx, y - px( 3 ) }, WHITE );
    }
}

void hud::powerMarker( const StripS &s, const SwingMeter &m )
{
    const float     y = s.m_y, bh = s.m_h;
    const BarScaleS X = { s.m_x0, s.m_w };
    // The marker: white with a dark rim, readable on every part of the bar.
    const float mx = X( m.marker() );
    DrawRectangleRounded( { mx - px( 4.5f ), y - px( 7.5f ), px( 9 ), bh + px( 15 ) }, 1.0f, 6,
                          { 22, 30, 26, 255 } );
    DrawRectangleRounded( { mx - px( 2.8f ), y - px( 5.8f ), px( 5.6f ), bh + px( 11.6f ) }, 1.0f, 6, WHITE );
}

Rectangle hud::keyCard( const Ui &ui, const std::vector<KeyRowS> &rows, float side, float bottom, bool left, float a )
{
    float caps = 0.0f, words = 0.0f;
    for ( const KeyRowS &r : rows )
        caps = std::max( caps, r.first.empty() ? 0.0f : capWidth( ui, r.first ) ),
        words = std::max( words, ui.width( r.second, pt( 18 ) ) );
    const float rowH = px( 28 ), w = px( 14 ) + caps + px( 10 ) + words + px( 16 ),
                hh = rowH * static_cast<float>( rows.size() ) + px( 12 );
    const Rectangle r = { left ? side : side - w, bottom - hh, w, hh };
    glass( r, a );
    for ( size_t i = 0; i < rows.size(); ++i )
    {
        const float cy = r.y + px( 6 ) + rowH * ( static_cast<float>( i ) + 0.5f );
        if ( !rows[i].first.empty() ) keyCap( ui, rows[i].first, r.x + px( 14 ) + caps, cy, a );
        textAt( ui, rows[i].second, r.x + px( 24 ) + caps, cy, pt( 18 ), faded( Cream, a ) );
    }
    return r;
}

namespace
{

/**
 * @brief What the keys do: a small card at the right over the bar on the first holes and when the player hesitates for a
 *        while; taking a shot back whenever it is possible; a replay's key after a shot.
 */
void slimKeys( const HudContextS &h )
{
    hud::g_keys = {};
    if ( h.m_demo || h.m_touch || quiet( h ) || !h.m_settings ) return;
    std::vector<KeyRowS> rows;
    const Ui            &ui = *h.m_ui;
    const BindingsS  &b = h.m_settings->m_bind;
    const float       W = Ui::viewW(), H = Ui::viewH();
    auto              key = [&]( ActionE a )
    {
        const int button = b.m_pad[static_cast<int>( a )];
        if ( h.m_gamepad && button == GAMEPAD_BUTTON_LEFT_THUMB ) return std::string( L( "L-Stick drücken", "Press L stick" ) );
        if ( h.m_gamepad && button == GAMEPAD_BUTTON_RIGHT_THUMB ) return std::string( L( "R-Stick drücken", "Press R stick" ) );
        return h.m_gamepad ? padName( button ) : keyName( b.m_key[static_cast<int>( a )] );
    };
    if ( h.m_canReplay )
    {
        const std::string parts[4] = { key( ActionE::LOOK ), L( "Wiederholung", "Replay" ), key( ActionE::SWING ),
                                       L( "weiter", "go on" ) };
        float             w = px( 30 );
        for ( int i = 0; i < 4; ++i )
            w += i % 2 ? ui.width( parts[i], pt( 18 ) ) + px( i == 1 ? 32 : 8 ) : capWidth( ui, parts[i] );
        const float y = H - px( Edge ) - px( 36 ), cy = y + px( 18 );
        float       x = W * 0.5f - w * 0.5f;
        glass( { x, y, w, px( 36 ) } );
        x += px( 15 );
        for ( int i = 0; i < 4; i += 2 )
        {
            const float cap = capWidth( ui, parts[i] );
            keyCap( ui, parts[i], x + cap, cy, 1.0f );
            textAt( ui, parts[i + 1], x + cap + px( 8 ), cy, pt( 18 ), Cream );
            x += cap + px( 8 ) + ui.width( parts[i + 1], pt( 18 ) ) + px( 24 );
        }
        return;
    }
    if ( h.m_watching || ( !h.m_aiming && !h.m_swinging ) ) return;
    const auto  it = h.m_settings->m_stats.find( "holes" );
    const bool  first = it == h.m_settings->m_stats.end() || it->second < 3.0f;
    const float a = std::max( first ? smooth01( ( h.m_aimTime - 0.5f ) / 0.4f ) : 0.0f,
                              h.m_aiming ? smooth01( ( h.m_idle - 14.0f ) / 0.5f ) : 0.0f );
    const bool putt = h.m_setup && h.m_setup->m_type == ShotTypeE::PUTT;
    // The drawn swing (SwingStick.h): a stick draws the club and the other one aims.
    const bool drawn = h.m_swing && h.m_swing->m_draws, lefty = h.m_settings->m_swingMode == static_cast<int>( SwingModeE::DRAW_LEFT );
    float      alpha = 1.0f;
    if ( h.m_swinging )
    {
        if ( first && !drawn )
            rows.push_back(
                { key( ActionE::SWING ), L( "erst Kraft, dann Treffpunkt", "power first, then accuracy" ) } );
    }
    else if ( a > 0.0f )
    {
        alpha = a;
        rows.push_back( { !h.m_gamepad     ? L( "Pfeile", "Arrows" )
                          : drawn && lefty ? L( "R-Stick", "R stick" )
                                           : L( "L-Stick", "L stick" ),
                          h.m_gamepad ? L( "Zielen", "Aim" ) : L( "Zielen, Schläger", "Aim, club" ) } );
        if ( h.m_gamepad ) rows.push_back( { L( "Steuerkreuz", "D-pad" ), L( "Schläger", "Club" ) } );
        rows.push_back( { key( ActionE::AIM_PIN ), L( "Auf die Fahne", "At the pin" ) } );
        if ( !putt )
        {
            rows.push_back( { key( ActionE::SHOT_TYPE ), L( "Schlagart", "Shot type" ) } );
            rows.push_back( { !h.m_gamepad ? "WASD"
                              : drawn      ? L( "LB + R-Stick", "LB + R stick" )
                                           : L( "R-Stick", "R stick" ),
                              "Spin" } );
            rows.push_back( { key( ActionE::POWER_SHOT ), L( "Power-Schlag", "Power shot" ) } );
        }
        rows.push_back( { key( ActionE::LOOK ), L( "Karte groß", "Large map" ) } );
        if ( !h.m_gamepad ) rows.push_back( { "F12", L( "Foto", "Photo" ) } );
        if ( !drawn )
            rows.push_back( { key( ActionE::SWING ), L( "Schwung", "Swing" ) } );
        else
        {
            rows.push_back( { !h.m_gamepad ? L( "Maus", "Mouse" )
                              : lefty      ? L( "L-Stick", "L stick" )
                                           : L( "R-Stick", "R stick" ),
                              L( "zurück bis zur Fahne", "back to the flag" ) } );
            rows.push_back( { "", L( "dann ruhig durch", "then calmly through" ) } );
        }
    }
    if ( h.m_aiming && h.m_canTakeBack )
        rows.push_back( { key( ActionE::TAKE_BACK ),
                          TextFormat( L( "Schlag zurück (%d)", "Take back (%d)" ), h.m_mulligansLeft ) } );
    if ( rows.empty() ) return;
    if ( h.m_aiming && h.m_canTakeBack ) alpha = 1.0f;
    // Over the row of bubbles (two of them while the meter runs), on the side the golfer does not stand on.
    hud::g_keys = keyCard( ui, rows, h.m_leftHanded ? px( Edge ) : W - px( Edge ),
                           strip( h ).m_bar.y - px( ( h.m_aiming ? 1.0f : 2.0f ) * BubbleRow + 4.0f ), h.m_leftHanded, alpha );
}

const HudRegistrarS g_hole( "slim:hole", 10, &slimHole );            ///< the hole's line
const HudRegistrarS g_wind( "slim:wind", 20, &slimWind );            ///< the wind and the aim
const HudRegistrarS g_weather( "slim:weather", 22, &slimWeather );   ///< under the map
const HudRegistrarS g_note( "slim:note", 25, &slimNote );            ///< a penalty's note
const HudRegistrarS g_club( "slim:club", 30, &slimClub );            ///< the club, the lie, the spin
const HudRegistrarS g_meter( "slim:meter", 50, &slimMeter );         ///< the power bar
const HudRegistrarS g_map( "slim:minimap", 60, &slimMap );           ///< the hole from above
const HudRegistrarS g_hints( "slim:hints", 90, &slimKeys );          ///< the keys

}   // namespace

}   // namespace evergreen
