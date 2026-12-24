/**
 * @file SwingHud.cpp
 * @brief The favourite shot's slip and the drawn swing's (SwingHud.h).
 * @author Rene Weller
 */
#include "SwingHud.h"

#include "Characters.h"
#include "Favourite.h"
#include "HudStyle.h"
#include "Lang.h"
#include "Palette.h"
#include "Showcase.h"
#include "SwingStage.h"
#include "Touch.h"
#include "Ui.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace evergreen
{

namespace
{

const Color Ink = { 52, 46, 40, 255 };
const Color Paper = { 252, 247, 236, 225 };
const Color Soft = { 120, 108, 96, 255 };
const Color Sun = { 246, 186, 72, 255 };
const Color Berry = { 222, 98, 86, 255 };

/** @return pixels for design pixels */
float S( float v )
{
    return v * Ui::scale();
}

/** @brief A five-pointed star. */
void star( Vector2 c, float r, Color col )
{
    Vector2 p[12];
    p[0] = c;
    for ( int k = 0; k <= 10; ++k )
    {
        const float a = Pi * 0.5f + static_cast<float>( k ) * Pi / 5.0f, q = r * ( k % 2 ? 0.45f : 1.0f );
        p[k + 1] = { c.x + std::cos( a ) * q, c.y - std::sin( a ) * q };
    }
    DrawTriangleFan( p, 12, col );
}

/** @return a computer golfer's turn */
bool computerPlays( const HudContextS &h )
{
    return h.m_demo || ( h.m_round && h.m_round->m_computer[std::clamp( h.m_player, 0, 3 )] );
}

/** @return where a slip of this size goes: over the shot panel, else over the meter, else nowhere (a touch button is there, or beside them the golfer's feet) */
bool slipPlace( const HudContextS &h, float w, float ht, Rectangle &r )
{
    const float     W = Ui::viewW(), H = Ui::viewH();
    const float     left = h.m_mirror ? W - S( 20 ) - w : S( 20 );
    const Rectangle tries[] = { { left, H - S( 186 + 8 ) - ht, w, ht },
                                { h.m_mirror ? W - S( 416 ) - w : S( 416 ), H - S( 200 + 8 ) - ht, w, ht },
                                { W * 0.5f - w * 0.5f, H - S( 200 + 8 ) - ht, w, ht } };
    const bool      feet = h.m_touch && h.m_aiming;
    for ( const Rectangle &t : tries )
    {
        if ( feet && &t != tries ) break;
        if ( !clearOfTouch( h, t, S( 4 ) ) ) continue;
        r = t;
        return true;
    }
    return false;
}

/**
 * @brief The slim display's favourite shot: a star in the club's piece whose ring fills in three parts, one for each clean
 *        strike. Ready, it glows and a slip under the hole's line names the shot and its key for a few seconds of every
 *        aim; chosen, that slip says what it does for as long as it is chosen.
 * @param[in] h      the snapshot
 * @param[in] name   the shot's name
 * @param[in] under  chosen: what it does; ready: its key (touch: where its button is)
 * @param[in] have   clean strikes so far
 * @param[in] on     it is chosen
 * @param[in] ready  it can be chosen from here
 */
void slimFavourite( const HudContextS &h, const std::string &name, const std::string &under, int have, bool on,
                    bool ready )
{
    using namespace hud;
    const Ui   &ui = *h.m_ui;
    const float t = static_cast<float>( GetTime() );
    const Color gold = { 255, 206, 92, 255 };
    if ( !h.m_touch )   // there the star is on the power button (Touch.cpp)
    {
        const Vector2 c = starPlace( h );
        const bool    full = have >= FavouriteFull;
        if ( on ) DrawCircleV( c, px( 17 ), { 236, 120, 58, 255 } );
        if ( ready ) DrawCircleV( c, px( 17 ), faded( gold, 0.20f + 0.12f * std::sin( t * 3.2f ) ) );
        for ( int i = 0; i < FavouriteFull; ++i )
        {
            // The newest part swells a moment.
            const float grow = i == have - 1 ? px( 3.0f * std::exp( -h.m_swing->m_since * 5.0f ) ) : 0.0f;
            const float a0 = -90.0f + 120.0f * static_cast<float>( i ) + 9.0f;
            DrawRing( c, px( 13.5f ) - grow, px( 16.5f ) + grow, a0, a0 + 102.0f, 16,
                      i < have || on ? gold : Color{ 255, 255, 255, 70 } );
        }
        star( c, px( 9 ), on ? Cream : full ? gold : Color{ 255, 255, 255, 130 } );
    }
    if ( !on && !( ready && h.m_aiming && h.m_aimTime < 6.0f ) ) return;
    if ( on || h.m_touch )
    {
        std::vector<SlipRowS> rows = { { name, on ? Color{ 255, 172, 112, 255 } : gold, 20.0f } };
        for ( const SlipRowS &row : slipRows( ui, under, 18.0f, px( 300 ), Cream ) ) rows.push_back( row );
        const Rectangle r = slip( h, rows, 22.0f );
        star( { r.x + px( 22 ), r.y + px( 20 ) }, px( 9 ), gold );
        return;
    }
    // Ready: the name and the key's cap.
    const float     a = 1.0f - smooth01( ( h.m_aimTime - 5.5f ) / 0.5f ), tw = ui.width( name, px( 20 ) ),
                    cap = std::max( px( 26 ), ui.width( under, pt( 18 ) ) + px( 14 ) );
    const Rectangle r = underHole( h, px( 36 ) + tw + px( 12 ) + cap + px( 14 ), px( 38 ) );
    const float     cy = r.y + r.height * 0.5f;
    glass( r, a );
    star( { r.x + px( 22 ), cy }, px( 9 ), faded( gold, a ) );
    textAt( ui, name, r.x + px( 36 ), cy, px( 20 ), faded( gold, a ) );
    const float x = r.x + px( 48 ) + tw;
    DrawRectangleRounded( { x, cy - px( 11.5f ), cap, px( 23 ) }, 0.4f, 6, faded( { 255, 250, 238, 226 }, a ) );
    textAt( ui, under, x + cap * 0.5f, cy, pt( 18 ), faded( { 36, 48, 40, 255 }, a ), AlignE::CENTER );
}

/** @brief The favourite shot. */
void favouriteSlip( const HudContextS &h )
{
    if ( !h.m_swing || !h.m_setup || !h.m_golfer || !( h.m_aiming || h.m_swinging ) || h.m_intro >= 0.0f ) return;
    const FavouriteE f = h.m_golfer->m_favourite;
    const bool       on = h.m_setup->m_favourite != FavouriteE::NONE, computer = computerPlays( h );
    if ( f == FavouriteE::NONE || ( computer && !on ) || ( h.m_swinging && !on ) ) return;
    const SwingStageS &s = *h.m_swing;
    const int          have =
        computer ? FavouriteFull : std::clamp( s.m_charge[std::clamp( h.m_player, 0, 3 )].m_now, 0, FavouriteFull );
    const bool  full = have >= FavouriteFull, ready = full && s.m_can && !on;
    std::string name = favouriteName( f ), under;
    if ( on )
    {
        if ( f == FavouriteE::BEND )
            name += h.m_setup->m_side > 0 ? L( " nach links", " to the left" ) : L( " nach rechts", " to the right" );
        under = favouriteLine( f );
    }
    else if ( ready )
    {
        const BindingsS  &b = h.m_settings->m_bind;
        const int         pad = b.m_pad[static_cast<int>( ActionE::FAVOURITE )] != 0
                                    ? b.m_pad[static_cast<int>( ActionE::FAVOURITE )]
                                    : b.m_pad[static_cast<int>( ActionE::POWER_SHOT )];
        const std::string key =
            h.m_gamepad ? padName( pad ) : keyName( b.m_key[static_cast<int>( ActionE::FAVOURITE )] );
        under = h.m_slim && !h.m_touch ? key   // its cap says the rest
                : h.m_touch && !h.m_gamepad
                    ? std::string( L( "bereit: der Knopf mit dem Stern", "ready: the button with the star" ) )
                    : std::string( TextFormat( L( "bereit: %s", "ready: %s" ), key.c_str() ) );
        if ( h.m_gamepad && pad == b.m_pad[static_cast<int>( ActionE::POWER_SHOT )] && h.m_powerShots > 0 &&
             !h.m_setup->m_powerShot && h.m_setup->m_type != ShotTypeE::PUTT )
            under += L( " (nach dem Power-Schlag)", " (after the power shot)" );
    }
    else if ( full )
        under = favouriteWhere( f );   // ready, but not from here
    if ( h.m_slim )
    {
        slimFavourite( h, name, under, have, on, ready );
        return;
    }
    const Ui   &ui = *h.m_ui;
    const float size = S( 19 ), small = S( 18 );
    const float dots = S( 3 * 15 ), head = S( 34 ) + ui.width( name, size ) + S( 10 ) + ( on ? 0.0f : dots );
    const float w = std::max( head, under.empty() ? 0.0f : S( 16 ) + ui.width( under, small ) ) + S( 14 ),
                ht = S( under.empty() ? 32 : 54 );
    Rectangle   r;
    if ( !slipPlace( h, w, ht, r ) ) return;
    ui.panel( r, on ? Color{ 255, 240, 206, 240 } : Paper );
    const float t = static_cast<float>( GetTime() );
    star( { r.x + S( 19 ), r.y + S( 16 ) }, S( ready ? 9.5f + 0.9f * std::sin( t * 3.2f ) : 9.0f ),
          full || on ? Color{ 236, 160, 40, 255 } : Color{ 190, 176, 156, 255 } );
    ui.text( name, r.x + S( 34 ), r.y + S( 5 ), size, on ? Berry : full ? Ink : Soft, AlignE::LEFT, false );
    if ( !on )
        for ( int i = 0; i < FavouriteFull; ++i )
        {
            // Three dots: full ones are discs, empty ones rings (told apart without colour); the newest swells a moment.
            const Vector2 c = { r.x + S( 34 ) + ui.width( name, size ) + S( 16 + 15.0f * static_cast<float>( i ) ),
                                r.y + S( 16 ) };
            const float   pop = i == have - 1 ? 1.0f + 0.7f * std::exp( -s.m_since * 5.0f ) : 1.0f;
            if ( i < have ) DrawCircleV( c, S( 5.2f ) * pop, Sun );
            DrawRing( c, S( 4.2f ) * pop, S( 5.6f ) * pop, 0.0f, 360.0f, 24,
                      i < have ? Color{ 176, 116, 24, 255 } : Color{ 170, 156, 138, 255 } );
        }
    if ( !under.empty() ) ui.text( under, r.x + S( 16 ), r.y + S( 28 ), small, on ? Ink : Soft, AlignE::LEFT, false );
}

/** @brief The club's way as a lane: the start line above, full power below. */
void lane( const HudContextS &h, Rectangle r, bool live )
{
    const Color bed = h.m_slim ? Color{ 255, 255, 255, 34 } : Color{ 236, 228, 214, 255 },
                line = h.m_slim ? Color{ 255, 255, 255, 110 } : Color{ 190, 176, 156, 255 };
    const SwingStroke &st = h.m_swing->m_stroke;
    const float        cx = r.x + r.width * 0.5f, y0 = r.y + S( 8 ), y1 = r.y + r.height - S( 6 );
    DrawRectangleRounded( r, 0.5f, 8, bed );
    // The start line's band: as wide as a stroke may stray.
    DrawRectangleRounded( { r.x + S( 6 ), y0 - S( 3 ), r.width - S( 12 ), S( 6 ) }, 0.5f, 4,
                          paletteColor( PaletteE::METER_PERFECT ) );
    DrawLineEx( { cx, y0 + S( 6 ) }, { cx, y1 }, S( 2 ), line );
    const float mark = h.m_meter ? h.m_meter->recommend() : -1.0f;
    if ( mark > 0.0f )
    {
        const float my = lerpf( y0, y1, std::min( mark, 1.0f ) );
        DrawLineEx( { r.x + S( 5 ), my }, { r.x + r.width - S( 5 ), my }, S( 3 ), Berry );
    }
    const Vector2 p = live && st.active() ? st.at() : Vector2{ 0.0f, 0.0f };
    const float   k = ( y1 - y0 );
    const Vector2 c = { clampf( cx + p.x * k, r.x + S( 7 ), r.x + r.width - S( 7 ) ),
                        clampf( y0 + p.y * k, r.y + S( 5 ), y1 ) };
    if ( live && st.active() && p.y > 0.0f ) DrawLineEx( { cx, y0 }, c, S( 5 ), { 246, 186, 72, 160 } );
    DrawCircleV( c, S( 7.5f ), Ink );
    DrawCircleV( c, S( 5 ), live && st.active() ? Sun : Color{ 250, 250, 246, 255 } );
}

/**
 * @brief The slim display's drawn swing: while the club is drawn its lane at the edge, over the bar; after the strike a
 *        piece where the club's was, tempo and line side by side: the word and a bar that leaves the middle by as much as it was off.
 * @param[in] h      the snapshot
 * @param[in] words  after the strike
 * @param[in] a      how much of it shows
 */
void slimStroke( const HudContextS &h, bool words, float a )
{
    using namespace hud;
    const Ui          &ui = *h.m_ui;
    const SwingStroke &st = h.m_swing->m_stroke;
    const StripS       s = strip( h );
    if ( !words )
    {
        if ( !st.active() ) return;
        const float     w = px( 58 ), ht = px( 168 );
        const bool      right = h.m_touch ? !h.m_mirror : !h.m_leftHanded;   // away from the golfer; with touch beside the finger
        const Rectangle r = { right ? s.m_bar.x + s.m_bar.width - w : s.m_club.x, s.m_bar.y - px( 2.0f * BubbleRow ) - ht, w, ht };
        glass( r );
        lane( h, { r.x + px( 8 ), r.y + px( 8 ), w - px( 16 ), ht - px( 16 ) }, true );
        return;
    }
    const float     half = px( 190 );
    // With touch buttons the lower edge is short and the golfer stands over it: in the column at the top.
    const Rectangle r = h.m_touch ? underHole( h, 2.0f * half, px( BarHeight ) ) : Rectangle{ s.m_club.x, s.m_club.y, 2.0f * half, px( BarHeight ) };
    glass( r, a );
    const float parts[2] = { st.tempoError(), -st.lineError() };
    const char *names[2] = { L( "Tempo", "Tempo" ), L( "Linie", "Line" ) },
               *said[2] = { tempoWord( st.tempoError() ), lineWord( st.lineError() ) };
    for ( int i = 0; i < 2; ++i )
    {
        const float x = r.x + half * static_cast<float>( i ) + px( 14 ), w = half - px( 28 ), mid = x + w * 0.5f, k = w * 0.25f;
        const bool  good = std::fabs( parts[i] ) <= 0.5f;
        if ( i ) divider( r.x + half, r.y + r.height * 0.5f, px( 32 ), a );
        textAt( ui, names[i], x, r.y + px( 18 ), pt( 18 ), faded( Mist, a ) );
        textAt( ui, said[i], x + w, r.y + px( 18 ), pt( 18 ), faded( good ? Meadow : Amber, a ), AlignE::RIGHT );
        const Rectangle bar = { x, r.y + px( 35 ), w, px( 8 ) };
        DrawRectangleRounded( bar, 1.0f, 6, faded( { 255, 255, 255, 44 }, a ) );
        DrawRectangleRounded( { mid - k, bar.y, 2.0f * k, bar.height }, 0.6f, 6, faded( paletteColor( PaletteE::METER_WINDOW ), a ) );
        DrawRectangleRec( { mid - k * 0.25f, bar.y, k * 0.5f, bar.height }, faded( paletteColor( PaletteE::METER_PERFECT ), a ) );
        const float at = mid + clampf( parts[i], -1.95f, 1.95f ) * k;
        DrawRectangleRounded( { at - px( 4 ), bar.y - px( 5 ), px( 8 ), bar.height + px( 10 ) }, 1.0f, 4, faded( { 22, 30, 26, 255 }, a ) );
        DrawRectangleRounded( { at - px( 2.5f ), bar.y - px( 3.5f ), px( 5 ), bar.height + px( 7 ) }, 1.0f, 4, faded( WHITE, a ) );
    }
}

/** @brief The drawn swing. */
void strokeSlip( const HudContextS &h )
{
    if ( !h.m_swing || !h.m_meter || h.m_intro >= 0.0f ) return;
    const SwingStageS &s = *h.m_swing;
    const float        after =
        h.m_flying && s.m_verdict && h.m_show && !h.m_result && !computerPlays( h ) ? h.m_show->tagAge() : 99.0f;
    const bool live = s.m_draws && ( h.m_aiming || h.m_swinging );
    if ( !live && after > 2.2f ) return;
    if ( h.m_slim )
    {
        slimStroke( h, !live, live ? 1.0f : 1.0f - smooth01( ( after - 1.7f ) / 0.5f ) );
        return;
    }
    const Ui   &ui = *h.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    if ( h.m_touch && live )
    {
        // Under the finger's button there is nothing to add but the way: a line down from it with the pin's mark.
        if ( s.m_stroke.active() ) return;
    }
    // Right of the meter (GameHud.cpp's swingMeter() has the same numbers).
    const float right = std::max( W * 0.5f - S( 260 ) + S( 54 ), S( 430 ) );
    const float bw = std::min( S( 520 ), W - S( 24 ) - S( 14 ) - ( h.m_touch ? S( 300 ) : 0.0f ) - right );
    const float x = right + bw + S( 14 + 10 ), w = std::min( S( 262 ), W - S( 12 ) - x ), ht = S( 146 );
    Rectangle   r = { h.m_mirror ? W - x - w : x, H - S( 40 ) - ht, w, ht };
    const bool  words = after < 90.0f;
    if ( w < S( 150 ) || !clearOfTouch( h, r, S( 2 ) ) )
    {
        // No room beside it (a phone): only the words, over the meter.
        if ( !words ) return;
        r = { h.m_mirror ? W - right - S( 236 ) : right, H - S( 200 + 8 + 62 ), S( 236 ), S( 62 ) };
        if ( !clearOfTouch( h, r, S( 2 ) ) ) return;
    }
    else if ( words )
        r.height = S( 112 ),
        r.y = H - S( 30 + 70 + 16 + 8 ) - r.height;   // over the metres of the flight (GameHud.cpp's readout())
    const float a = words ? 1.0f - smooth01( ( after - 1.7f ) / 0.5f ) : 1.0f;
    auto        fade = [a]( Color c )
    {
        c.a = static_cast<unsigned char>( static_cast<float>( c.a ) * a );
        return c;
    };
    ui.panel( r, fade( Paper ) );
    float tx = r.x + S( 14 ), ty = r.y + S( 8 );
    if ( r.height > S( 100 ) && !words )
    {
        lane( h, { r.x + S( 12 ), r.y + S( 10 ), S( 46 ), r.height - S( 20 ) }, live );
        tx = r.x + S( 70 );
    }
    const float room = r.x + r.width - S( 10 ) - tx;
    if ( !words )
    {
        const bool  lefty = h.m_settings->m_swingMode == static_cast<int>( SwingModeE::DRAW_LEFT );
        const char *what = !h.m_gamepad ? L( "Maus halten, ziehen", "Hold the mouse, drag" )
                           : lefty      ? L( "Linken Stick ziehen", "Drag the left stick" )
                                        : L( "Rechten Stick ziehen", "Drag the right stick" );
        const char *lines[4] = { h.m_touch && !h.m_gamepad ? L( "Den Knopf ziehen", "Drag the button" ) : what,
                                 L( "bis zur Marke, dann", "to the mark, then" ),
                                 L( "ruhig durch.", "calmly through." ),
                                 L( "Langsam vor: Abbruch", "Slowly forward: cancel" ) };
        for ( int i = 0; i < 4; ++i )
        {
            const float size =
                std::min( S( i < 3 ? 19 : 18 ),
                          S( i < 3 ? 19 : 18 ) * room / std::max( ui.width( lines[i], S( i < 3 ? 19 : 18 ) ), 1.0f ) );
            ui.text( lines[i], tx, ty + S( 6 ) + S( 25 ) * static_cast<float>( i ) + S( i == 3 ? 10 : 0 ), size,
                     i < 3 ? Ink : Soft, AlignE::LEFT, false );
        }
        return;
    }
    // The verdict: two rows, a word each, a bar that leaves the middle by as much as it was off.
    const float parts[2] = { s.m_stroke.tempoError(), -s.m_stroke.lineError() };
    const char *names[2] = { L( "Tempo", "Tempo" ), L( "Linie", "Line" ) },
               *said[2] = { tempoWord( s.m_stroke.tempoError() ), lineWord( s.m_stroke.lineError() ) };
    for ( int i = 0; i < 2; ++i )
    {
        const float y = ty + S( r.height > S( 100 ) ? 50.0f : 25.0f ) * static_cast<float>( i );
        ui.text( names[i], tx, y, S( 18 ), fade( Soft ), AlignE::LEFT, false );
        ui.text( said[i], r.x + r.width - S( 14 ), y, S( 18 ),
                 fade( std::fabs( parts[i] ) <= 0.5f ? paletteColor( PaletteE::READ_ON ) : Ink ), AlignE::RIGHT,
                 false );
        if ( r.height <= S( 100 ) ) continue;
        const Rectangle bar = { tx, y + S( 28 ), r.width - S( 28 ), S( 12 ) };
        const float     mid = bar.x + bar.width * 0.5f, k = bar.width * 0.5f / 2.0f;   // two windows to each side
        DrawRectangleRounded( bar, 0.5f, 6, fade( { 226, 216, 200, 255 } ) );
        DrawRectangleRounded( { mid - k, bar.y, 2.0f * k, bar.height }, 0.5f, 6,
                              fade( paletteColor( PaletteE::METER_WINDOW ) ) );
        DrawRectangleRec( { mid - k * 0.25f, bar.y, k * 0.5f, bar.height },
                          fade( paletteColor( PaletteE::METER_PERFECT ) ) );
        const float px = mid + clampf( parts[i], -1.95f, 1.95f ) * k;
        DrawRectangleRounded( { px - S( 3 ), bar.y - S( 4 ), S( 6 ), bar.height + S( 8 ) }, 0.5f, 4, fade( Ink ) );
    }
}

const HudRegistrarS g_favourite( "favourite", 31, &favouriteSlip );   ///< registers the slip
const HudRegistrarS g_stroke( "stroke", 51, &strokeSlip );            ///< registers the slip

}   // namespace

Vector2 hud::starPlace( const HudContextS &h )
{
    const Rectangle r = strip( h ).m_club;
    const bool      putt = h.m_setup && h.m_setup->m_type == ShotTypeE::PUTT;
    return putt ? Vector2{ r.x + px( 158 ), r.y + px( 18 ) } : Vector2{ r.x + r.width - px( 75 ), r.y + r.height * 0.5f };
}

const char *tempoWord( float tempo )
{
    if ( std::fabs( tempo ) <= 0.25f ) return L( "ruhig", "even" );
    if ( std::fabs( tempo ) <= 0.75f )
        return tempo > 0.0f ? L( "etwas schnell", "a bit quick" ) : L( "etwas langsam", "a bit slow" );
    return tempo > 0.0f ? L( "zu hastig", "too hasty" ) : L( "zu zaghaft", "too timid" );
}

const char *lineWord( float line )
{
    if ( std::fabs( line ) <= 0.25f ) return L( "gerade", "straight" );
    if ( std::fabs( line ) <= 0.75f )
        return line > 0.0f ? L( "leicht links", "slightly left" ) : L( "leicht rechts", "slightly right" );
    return line > 0.0f ? L( "nach links", "to the left" ) : L( "nach rechts", "to the right" );
}

std::string strokeHint( const HudContextS &h )
{
    if ( !h.m_swing || !h.m_swing->m_draws ) return "";
    if ( h.m_aiming )
    {
        // The line of GameHud.cpp with what draws the club.
        if ( !h.m_gamepad )
            return h.m_touch
                       ? ""
                       : L( "Pfeile zielen/Schläger · F Fahne · Tab Schlagart · WASD Spin · Q Power · C Blick · F12 Foto · Maus ziehen: Schwung",
                            "Arrows aim/club · F pin · Tab shot type · WASD spin · Q power · C look · F12 photo · drag the mouse: swing" );
        return h.m_settings->m_swingMode == static_cast<int>( SwingModeE::DRAW_LEFT )
                   ? L( "Rechter Stick zielen · Steuerkreuz Schläger · R3 Fahne · X Schlagart · LB + rechter Stick Spin · RB Power · linker Stick Schwung",
                        "Right stick aim · D-pad club · R3 pin · X shot type · LB + right stick spin · RB power · left stick swing" )
                   : L( "Linker Stick zielen · Steuerkreuz Schläger · R3 Fahne · X Schlagart · LB + rechter Stick Spin · RB Power · rechter Stick Schwung",
                        "Left stick aim · D-pad club · R3 pin · X shot type · LB + right stick spin · RB power · right stick swing" );
    }
    if ( !h.m_swinging ) return "";
    return L( "Bis zur Marke ziehen, dann ruhig durchschwingen · langsam vor: Abbruch",
              "Drag back to the mark, then swing through calmly · slowly forward cancels" );
}

}   // namespace evergreen
