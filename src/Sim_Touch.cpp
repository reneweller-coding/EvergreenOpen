/**
 * @file Sim_Touch.cpp
 * @brief The touch suite: the controls' size and place on several screens, and what fingers do to the input (see Touch.h).
 * @author Rene Weller
 */
#include "GameHud.h"
#include "HudStyle.h"
#include "Menu.h"
#include "MenuUtil.h"
#include "PhotoPad.h"
#include "Shot.h"
#include "Sim.h"
#include "Touch.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return a finger at the centre of a control */
PointerS on( const TouchControlS &c, int id = 1 )
{
    return { id, c.m_centre };
}

/** @return the round controls of a list that lie on a panel (their rims, a pixel forgiven) */
int onPanel( const std::vector<TouchControlS> &list, Rectangle r )
{
    int n = 0;
    for ( const TouchControlS &c : list ) n += CheckCollisionCircleRec( c.m_centre, c.m_radius - 1.0f, r );
    return n;
}

/** @brief The buttons and the HUD's panels: the line under the hole's panel (a drill, the ghost, the match), the shot panel, the map. */
void panels( SimLog &log )
{
    struct ScreenS { float w, h, dpi; Vector4 safe; const char *name; };
    const ScreenS screens[] = { { 1280, 800, 299, { 0, 0, 0, 0 }, "1280x800" },
                                { 1280, 720, 269, { 0, 0, 0, 0 }, "1280x720" },
                                { 1920, 1200, 448, { 0, 0, 0, 0 }, "1920x1200 small" },
                                { 1920, 1200, 240, { 0, 0, 0, 0 }, "1920x1200 tablet" },
                                { 1920, 1080, 420, { 60, 0, 0, 0 }, "1920x1080 with a notch" },
                                { 2400, 1080, 420, { 90, 0, 0, 20 }, "2400x1080 with a notch" } };
    for ( const ScreenS &s : screens )
    {
        int   lineHit = 0, shotHit = 0, mapHit = 0, own = 0, small = 0, outside = 0, meterHit = 0, figure = 0;
        for ( const float text : { 1.0f, 1.12f } )
        {
            const float W = s.w - s.safe.x - s.safe.z, H = s.h - s.safe.y - s.safe.w;   // the HUD's area
            const float shortMm = std::min( s.w, s.h ) / s.dpi * 25.4f;
            const float k = H / 800.0f * std::clamp( 1.0f + ( 110.0f - shortMm ) / 42.0f * 0.15f, 1.0f, 1.15f ) * text;
            auto        hud = [&]( float x, float y, float w, float h ) { return Rectangle{ s.safe.x + x, s.safe.y + y, w * k, h * k }; };
            // The rival's turn: the match's line has a second row then; two players make the hole's panel longer.
            auto watch = Touch::layout( TouchModeE::WATCH, true, s.w, s.h, s.dpi, s.safe, true, k, true, 216.0f * k );
            for ( int side = 0; side < 2; ++side )
            {
                lineHit += onPanel( watch, hud( 20.0f * k, 196.0f * k, 300.0f, 68.0f ) );
                shotHit += onPanel( watch, hud( side ? W - 320.0f * k : 20.0f * k, H - 186.0f * k, 300.0f, 166.0f ) );
                mapHit += onPanel( watch, hud( W - 216.0f * k, 12.0f * k, 202.0f, 312.0f ) );
                Touch::mirror( watch, s.w, s.safe, 216.0f * k );
            }
            for ( int kind = 0; kind < 8; ++kind )   // a full shot or a putt; clicks or the drawn swing; the favourite's button or not
            {
                const bool putt = ( kind & 1 ) != 0, drawn = ( kind & 2 ) != 0, fav = ( kind & 4 ) != 0;
                for ( float map = 80.0f; map <= 190.0f; map += 5.0f )   // the maps' widths of the 144 holes: 79 to 190
                {
                    const auto list = Touch::layout( TouchModeE::AIM, putt, s.w, s.h, s.dpi, s.safe, true, k, false, ( map + 26.0f ) * k, drawn, fav );
                    float      pinLeft = 0.0f;
                    for ( const TouchControlS &c : list )
                        if ( c.m_id == ControlE::PIN ) pinLeft = c.m_centre.x - c.m_radius - s.safe.x;
                    // Beside the hole's panel where there is room (holeLineRect()), else under it.
                    const bool beside = 328.0f * k + 270.0f * k <= pinLeft - 4.0f * k;
                    lineHit += onPanel( list, beside ? hud( 328.0f * k, 18.0f * k, 270.0f, 112.0f ) : hud( 20.0f * k, 142.0f * k, 300.0f, 112.0f ) );
                    shotHit += onPanel( list, hud( 20.0f * k, H - 186.0f * k, 300.0f, 166.0f ) );
                    mapHit += onPanel( list, hud( W - ( map + 26.0f ) * k, 12.0f * k, map + 12.0f, 312.0f ) );
                    for ( const TouchControlS &c : list ) small += c.m_radius * 2.0f < 9.0f * s.dpi / 25.4f - 0.01f;
                    auto swapped = list;
                    Touch::mirror( swapped, s.w, s.safe, ( map + 26.0f ) * k, s.h - s.safe.w - 200.0f * k );
                    mapHit += onPanel( swapped, hud( W - ( map + 26.0f ) * k, 12.0f * k, map + 12.0f, 312.0f ) );
                    shotHit += onPanel( swapped, hud( W - 320.0f * k, H - 186.0f * k, 300.0f, 166.0f ) );
                    // The meter (swingMeter() in GameHud.cpp) beside the shot panel; the golfer over it (hudFootLine()), a
                    // fifth of the screen high, the bag beside them (CameraRig's AIM; on the green there is none).
                    const float right = std::max( W * 0.5f - 206.0f * k, 430.0f * k ), bar = std::min( 520.0f * k, W - 338.0f * k - right );
                    meterHit += onPanel( swapped, hud( W - right - bar - 14.0f * k, H - 200.0f * k, bar / k + 28.0f, 180.0f ) );
                    const float     mid = 0.5f * s.w * ( 1.0f - Touch::golferCornerDetailed( s.dpi, s.w, true, putt, true ) ), mm = s.dpi / 25.4f;
                    const Rectangle body = { mid - ( putt ? 5.0f : 12.0f ) * mm, s.h - s.safe.w - 222.0f * k - s.h * 0.2f, ( putt ? 9.0f : 16.0f ) * mm, s.h * 0.2f };
                    if ( s.safe.x <= 0.0f ) figure += onPanel( swapped, body );
                    for ( size_t i = 0; i < list.size(); ++i )
                        for ( size_t j = i + 1; j < list.size(); ++j )
                            if ( std::hypot( list[i].m_centre.x - list[j].m_centre.x, list[i].m_centre.y - list[j].m_centre.y ) < list[i].m_radius + list[j].m_radius - 1.0f && own++ == 0 )
                                log.info( "%s: map %.0f, text %.2f, kind %d: controls %d and %d overlap", s.name, map, text, kind, static_cast<int>( list[i].m_id ), static_cast<int>( list[j].m_id ) );
                    for ( size_t i = 0; i < swapped.size(); ++i )
                    {
                        const TouchControlS &a = swapped[i];
                        outside += a.m_centre.x - a.m_radius < s.safe.x || a.m_centre.x + a.m_radius > s.w - s.safe.z;
                        for ( size_t j = i + 1; j < swapped.size(); ++j )
                            if ( std::hypot( a.m_centre.x - swapped[j].m_centre.x, a.m_centre.y - swapped[j].m_centre.y ) < a.m_radius + swapped[j].m_radius - 1.0f )
                            {
                                if ( own++ == 0 )
                                    log.info( "%s: mirrored, map %.0f, text %.2f: controls %d and %d overlap", s.name, map, text, static_cast<int>( a.m_id ), static_cast<int>( swapped[j].m_id ) );
                            }
                    }
                }
            }
        }
        log.check( meterHit == 0, "%s: no button on the meter, mirrored (%d)", s.name, meterHit );
        log.check( figure == 0, "%s: mirrored, no button on the golfer and their bag (%d)", s.name, figure );
        log.check( lineHit == 0, "%s: no button on the drill's, the ghost's or the match's line (%d)", s.name, lineHit );
        log.check( shotHit == 0, "%s: no button on the shot panel (%d)", s.name, shotHit );
        log.check( mapHit == 0, "%s: no button on the hole's map, however wide, mirrored or not (%d)", s.name, mapHit );
        log.check( own == 0 && small == 0 && outside == 0, "%s: the buttons lie apart, on the screen, 9 mm at least, mirrored or not (%d, %d, %d)", s.name, own, outside, small );
    }
}

/** @brief The slim display's buttons (TouchSlim.cpp): clear of its panels and of each other, on every kind of screen. */
void slimPanels( SimLog &log )
{
    struct ScreenS { float w, h, dpi; Vector4 safe; const char *name; };
    const ScreenS screens[] = { { 1280, 800, 299, { 0, 0, 0, 0 }, "1280x800" },
                                { 1280, 720, 269, { 0, 0, 0, 0 }, "1280x720" },
                                { 1920, 1200, 240, { 0, 0, 0, 0 }, "1920x1200 tablet" },
                                { 1920, 1080, 420, { 60, 0, 0, 0 }, "1920x1080 with a notch" },
                                { 1600, 720, 300, { 0, 0, 0, 0 }, "1600x720" },
                                { 2400, 1080, 420, { 90, 0, 0, 20 }, "2400x1080 with a notch" } };
    for ( const ScreenS &s : screens )
    {
        int         hit[5] = {}, own = 0, small = 0, outside = 0, pull = 0, letters = 0, narrow = 0;
        const float W = s.w - s.safe.x - s.safe.z, H = s.h - s.safe.y - s.safe.w, mm = s.dpi / 25.4f;
        const float shortMm = std::min( s.w, s.h ) / mm, user = std::clamp( 1.0f + ( 110.0f - shortMm ) / 42.0f * 0.15f, 1.0f, 1.15f );
        for ( int size = 0; size < 3; ++size )
        {
            // The display's scale as hudTextScale() makes it.
            const float one = H / 800.0f * user, text = size == 0 ? 1.0f : size == 1 ? 1.12f : 1.25f;
            const float k = one * slimTouchScale( W, H, one, s.dpi, text );
            letters += hud::LeastText * k < 2.0f * mm;
            for ( int kind = 0; kind < 64; ++kind )
                for ( float aspect = 0.26f; aspect <= 0.64f; aspect += 0.04f )   // the maps' widths of the 144 holes
                {
                    TouchViewS v;
                    v.m_mode = TouchModeE::AIM, v.m_slim = true, v.m_hud = k;
                    v.m_putt = ( kind & 1 ) != 0, v.m_stroke = ( kind & 2 ) != 0, v.m_mirror = ( kind & 4 ) != 0, v.m_golferRight = ( kind & 8 ) != 0, v.m_fav = ( kind & 16 ) != 0,
                    v.m_look = ( kind & 32 ) != 0;
                    // Looking ahead it grows as far as the swing button below it (hud::mapPlace()).
                    const float swingTop = H - ( 29.0f + ( v.m_stroke ? 4.0f : 0.0f ) ) * mm - ( hud::Edge + 12.0f ) * k;
                    const float high = !v.m_look ? hud::MapHeight * k : std::max( hud::MapHeight * k, std::min( 430.0f * k, v.m_mirror ? 430.0f * k : swingTop ) );
                    v.m_mapBox = { s.w - s.safe.z - hud::Edge * k - high * aspect, s.safe.y + hud::Edge * k, high * aspect, high };
                    const auto      list = Touch::slimLayout( v, s.w, s.h, s.dpi, s.safe );
                    const Vector2   th = Touch::thumbs( s.dpi, v.m_mirror );
                    const float     low = s.h - s.safe.w - ( hud::Edge + hud::BarHeight ) * k, x0 = s.safe.x + th.x, x1 = s.w - s.safe.z - th.y;
                    const Rectangle taken[] = { { s.safe.x + hud::Edge * k, s.safe.y + hud::Edge * k, 330.0f * k, hud::TopHeight * k },   // the hole's line
                                                { x0, low, x1 - x0, hud::BarHeight * k },                                                  // the club and the bar
                                                { x0, low - hud::BubbleRow * k, x1 - x0, 30.0f * k },                                      // the bubbles over it
                                                { v.m_mapBox.x - 4.0f * k, v.m_mapBox.y - 4.0f * k, v.m_mapBox.width + 8.0f * k, v.m_mapBox.height + 8.0f * k },
                                                { s.safe.x + 0.5f * W - 60.0f * k, s.safe.y, 120.0f * k, 100.0f * k } };                   // the pin's flag over the middle
                    narrow += x1 - x0 < ( 292.0f + hud::Gap + 180.0f ) * k;   // the bar keeps a length to read
                    std::vector<TouchControlS> round;
                    for ( const TouchControlS &c : list )
                    {
                        small += c.m_half.x > 0.0f ? std::min( c.m_half.x, c.m_half.y ) * 2.0f < 9.0f * mm - 0.01f : c.m_radius * 2.0f < 9.0f * mm - 0.01f;
                        const float hx = c.m_half.x > 0.0f ? c.m_half.x : c.m_radius, hy = c.m_half.x > 0.0f ? c.m_half.y : c.m_radius;
                        outside += c.m_centre.x - hx < s.safe.x - 0.01f || c.m_centre.x + hx > s.w - s.safe.z + 0.01f || c.m_centre.y - hy < s.safe.y - 0.01f || c.m_centre.y + hy > s.h - s.safe.w + 0.01f;
                        if ( c.m_id == ControlE::SWING && v.m_stroke ) pull += s.h - s.safe.w - 1.5f * mm - c.m_centre.y < 18.0f * mm;
                        if ( c.m_half.x <= 0.0f ) round.push_back( c );
                    }
                    for ( int i = 0; i < 5; ++i )
                        if ( const int n = onPanel( round, taken[i] ); n > 0 && hit[i]++ == 0 )
                            log.info( "%s: kind %d, map %.2f, text %d: a button on panel %d", s.name, kind, aspect, size, i );
                    for ( size_t i = 0; i < round.size(); ++i )
                        for ( size_t j = i + 1; j < round.size(); ++j )
                            if ( std::hypot( round[i].m_centre.x - round[j].m_centre.x, round[i].m_centre.y - round[j].m_centre.y ) < round[i].m_radius + round[j].m_radius && own++ == 0 )
                                log.info( "%s: kind %d, map %.2f, text %d: controls %d and %d overlap", s.name, kind, aspect, size, static_cast<int>( round[i].m_id ), static_cast<int>( round[j].m_id ) );
                }
        }
        log.check( hit[0] + hit[1] + hit[2] + hit[3] + hit[4] == 0, "%s, slim: no button on the hole's line, the club, the bar, its bubbles, the map or the pin's flag (%d, %d, %d, %d, %d)", s.name, hit[0], hit[1],
                   hit[2], hit[3], hit[4] );
        log.check( own == 0 && small == 0 && outside == 0, "%s, slim: the buttons lie apart, on the screen, 9 mm at least, mirrored or not (%d, %d, %d)", s.name, own, outside, small );
        log.check( pull == 0, "%s, slim: 18 mm to pull below the swing button (%d)", s.name, pull );
        log.check( letters == 0 && narrow == 0, "%s, slim: the smallest letters are two millimetres high and the bar keeps its length (%d, %d)", s.name, letters, narrow );
    }
}

/** @brief The slim display's fingers: the spin's ball, the map as a button. */
void slimFingers( SimLog &log )
{
    const float W = 1280, H = 720, dpi = 269, dt = 1.0f / 60.0f, mm = dpi / 25.4f;
    Touch       t;
    t.init( true );
    TouchViewS v;
    v.m_mode = TouchModeE::AIM, v.m_slim = true, v.m_mapBox = { 1140, 24, 116, 207 };
    auto frame = [&]( const std::vector<PointerS> &f )
    {
        InputS i;
        t.process( i, dt, v, f, W, H, dpi, { 0, 0, 0, 0 } );
        v.m_impact = { v.m_impact.x + i.m_impact.x * 1.6f * dt, v.m_impact.y + i.m_impact.y * 1.6f * dt };   // Game::updateAim()
        return i;
    };
    auto find = [&]( ControlE id )
    {
        for ( const TouchControlS &c : t.controls() )
            if ( c.m_id == id ) return c;
        return TouchControlS{};
    };
    frame( {} );
    const TouchControlS spin = find( ControlE::SPIN ), map = find( ControlE::LOOK ), pause = find( ControlE::PAUSE );
    log.check( spin.m_radius > 0.0f && map.m_half.x > 0.0f && pause.m_radius > 0.0f, "slim: the ball for the spin, the map, pause" );
    const Vector2 c = spin.m_centre;
    frame( { { 1, c } } );
    log.check( v.m_impact.x == 0.0f && v.m_impact.y == 0.0f, "a finger on the small ball moves nothing yet" );
    for ( int i = 1; i <= 8; ++i ) frame( { { 1, { c.x + 0.5f * mm * static_cast<float>( i ), c.y + 0.25f * mm * static_cast<float>( i ) } } } );
    log.check( std::fabs( v.m_impact.x - 0.5f ) < 0.01f && std::fabs( v.m_impact.y + 0.25f ) < 0.01f, "4 mm right and 2 mm down: the point goes half way right and a quarter down (%.2f, %.2f)", v.m_impact.x, v.m_impact.y );
    frame( {} );
    log.check( std::fabs( v.m_impact.x - 0.5f ) < 0.01f, "lifted, it stays" );
    frame( { { 1, c } } );
    for ( int i = 1; i <= 40; ++i ) frame( { { 1, { c.x + 1.0f * mm * static_cast<float>( i ), c.y } } } );
    log.check( std::hypot( v.m_impact.x, v.m_impact.y ) <= 1.001f && v.m_impact.x > 0.9f, "far off the ball it stops at the rim" );
    const InputS aim = frame( { { 1, { c.x + 300.0f, c.y } } } );
    log.check( aim.m_aim == 0.0f, "the finger that sets the spin does not aim" );
    frame( {} );
    frame( { { 1, c } } ), frame( { { 1, c } } ), frame( {} );
    log.check( std::fabs( v.m_impact.x ) < 0.01f && std::fabs( v.m_impact.y ) < 0.01f, "a short tap puts it back in the middle" );
    const InputS look = frame( { on( map ) } );
    log.check( look.pressed( ActionE::LOOK ) && !frame( { on( map ) } ).pressed( ActionE::LOOK ), "a tap on the map looks ahead, once" );
    frame( {} );
    log.check( frame( { on( pause ) } ).pressed( ActionE::PAUSE ), "pause beside it is no tap on the map" );
    frame( {} );
    // Mirrored: the swing button at the left, the column at the right, under the map; the map stays.
    v.m_mirror = true;
    frame( {} );
    log.check( find( ControlE::SWING ).m_centre.x < W * 0.3f && find( ControlE::CLUB_LONGER ).m_centre.x > W * 0.7f && std::fabs( find( ControlE::LOOK ).m_centre.x - map.m_centre.x ) < 0.5f,
               "mirrored the thumbs' sides change, the map stays" );
    // The golfer keeps clear of the buttons on their side.
    for ( const float w : { 1280.0f, 1600.0f } )
        log.check( Touch::golferCorner( dpi, w, true, false ) < Touch::golferCorner( dpi, w, false, false ) && Touch::golferCorner( dpi, w, true, false ) >= 0.02f &&
                       0.5f * w * ( 1.0f - Touch::golferCorner( dpi, w, true, false ) ) > 48.0f * mm - 0.5f,
                   "%.0f px wide: the golfer stands %.2f beside the middle, beside the swing button %.2f", w, Touch::golferCorner( dpi, w, false, false ), Touch::golferCorner( dpi, w, true, false ) );
}

/** @brief The rival's turn in match play: conceding its putt. */
void conceding( SimLog &log )
{
    const float   W = 1280, H = 800, dpi = 299, dt = 1.0f / 60.0f;
    Touch         t;
    t.init( true );
    auto frame = [&]( const std::vector<PointerS> &f, const TouchViewS &v )
    {
        InputS i;
        t.process( i, dt, v, f, W, H, dpi, { 0, 0, 0, 0 } );
        return i;
    };
    auto find = [&]( ControlE id )
    {
        for ( const TouchControlS &c : t.controls() )
            if ( c.m_id == id ) return c;
        return TouchControlS{};
    };
    TouchViewS aim, watch;
    aim.m_mode = TouchModeE::AIM;
    aim.m_putt = true;
    watch.m_mode = TouchModeE::WATCH;
    watch.m_putt = true;
    frame( {}, aim );
    const TouchControlS swing = find( ControlE::SWING );
    log.check( find( ControlE::CONCEDE ).m_radius == 0.0f, "the own putt cannot be given" );
    frame( {}, watch );
    log.check( find( ControlE::CONCEDE ).m_radius == 0.0f && find( ControlE::PAUSE ).m_radius > 0.0f && find( ControlE::SWING ).m_radius == 0.0f,
               "the rival's turn: pause, no swing button, nothing to concede off the green" );
    watch.m_concede = true;
    frame( {}, watch );
    const TouchControlS give = find( ControlE::CONCEDE );
    log.check( give.m_radius * 2.0f >= 9.0f * dpi / 25.4f, "on the green: the button for conceding the putt" );
    log.check( std::hypot( give.m_centre.x - swing.m_centre.x, give.m_centre.y - swing.m_centre.y ) > give.m_radius + swing.m_radius, "it is not where the swing button was" );
    const InputS hit = frame( { on( give ) }, watch );
    log.check( hit.pressed( ActionE::SHOT_TYPE ) && !hit.pressed( ActionE::SWING ) && !hit.down( ActionE::SKIP ), "a tap on it concedes, once" );
    log.check( !frame( { on( give ) }, watch ).pressed( ActionE::SHOT_TYPE ), "held, it concedes no second one" );
    frame( {}, watch );
    const InputS hold = frame( { { 4, { 300, 300 } } }, watch );
    log.check( hold.down( ActionE::SKIP ) && !hold.pressed( ActionE::SHOT_TYPE ), "a finger held elsewhere plays the turn faster" );
    TouchViewS flight;
    flight.m_mode = TouchModeE::TAP;
    log.check( frame( { { 4, { 300, 300 } } }, flight ).down( ActionE::SKIP ), "... and goes on doing so while the ball rolls" );
    frame( {}, flight );
    // A finger that is down when the button comes concedes nothing.
    watch.m_concede = false;
    frame( {}, watch );
    frame( { on( give ) }, watch );
    watch.m_concede = true;
    log.check( !frame( { on( give ) }, watch ).pressed( ActionE::SHOT_TYPE ), "a finger resting there when it comes concedes nothing" );
}

/** @brief The photo mode's fingers (PhotoPad.h). */
void photo( SimLog &log )
{
    struct ScreenS { float w, h, dpi, k; const char *name; };
    for ( const ScreenS &s : { ScreenS{ 1280, 800, 299, 1.15f, "1280x800" }, ScreenS{ 1280, 720, 269, 1.035f, "1280x720" }, ScreenS{ 2400, 1080, 420, 1.55f, "2400x1080" },
                               ScreenS{ 1280, 800, 299, 1.288f, "1280x800, large text" }, ScreenS{ 1920, 1200, 240, 1.5f, "tablet" } } )
    {
        // The column as photoButton() places it.
        std::vector<Rectangle> column;
        for ( int i = 0; i < 5; ++i ) column.push_back( { s.w - 246.0f * s.k, s.h * 0.52f - 145.0f * s.k + i * 60.0f * s.k, 176.0f * s.k, 50.0f * s.k } );
        const PhotoPadLayoutS p = PhotoPad::layout( s.w, s.h, s.dpi, s.k, column );
        const Rectangle       help = { 0, s.h - 50.0f * s.k, s.w, 34.0f * s.k }, card = { s.w * 0.5f - 260.0f * s.k, 46.0f * s.k, 520.0f * s.k, 74.0f * s.k };
        const float           mm = s.dpi / 25.4f;
        bool                  clear = p.m_zoomR >= 4.5f * mm && p.m_stickR >= 9.0f * mm && p.m_stick.x - p.m_stickR >= 0.0f && p.m_closer.x + p.m_zoomR <= s.w;
        for ( const Rectangle &r : { help, card, column[4] } )
            clear = clear && !CheckCollisionCircleRec( p.m_stick, p.m_stickR, r ) && !CheckCollisionCircleRec( p.m_wider, p.m_zoomR, r ) && !CheckCollisionCircleRec( p.m_closer, p.m_zoomR, r );
        log.check( clear && p.m_closer.x - p.m_wider.x >= 2.0f * p.m_zoomR, "%s: the photo mode's stick and zoom buttons are clear of its buttons, card and help", s.name );
        if ( s.w != 1280 || s.h != 720 ) continue;

        PhotoPad pad;
        auto     frame = [&]( const std::vector<PointerS> &f ) { return pad.process( f, p, s.dpi, column, 1.0f / 60.0f ); };
        auto     still = []( const PhotoPadOutS &o ) { return o.m_walk.x == 0.0f && o.m_walk.y == 0.0f && o.m_look.x == 0.0f && o.m_look.y == 0.0f && o.m_zoom == 1.0f && o.m_button < 0; };
        // The finger that opened the mode is still down: nothing until it lifts.
        const Vector2 shoot = { column[3].x + 20.0f, column[3].y + 20.0f };
        bool          none = still( frame( { { 1, shoot } } ) );
        none = none && still( frame( { { 1, { 500, 300 } } } ) );
        log.check( none, "a finger down as the photo mode opens does nothing" );
        frame( {} );
        log.check( frame( { { 1, shoot } } ).m_button == 3 && frame( { { 1, shoot } } ).m_button < 0, "a button of the column, once a tap" );
        frame( {} );
        // Walking.
        const Vector2 forward = { p.m_stick.x, p.m_stick.y - p.m_stickR };
        PhotoPadOutS  o = frame( { { 2, forward } } );
        log.check( o.m_walk.y > 0.99f && std::fabs( o.m_walk.x ) < 0.01f && o.m_look.x == 0.0f, "the stick up walks forward" );
        o = frame( { { 2, { p.m_stick.x + 5.0f * p.m_stickR, p.m_stick.y } } } );
        log.check( o.m_walk.x > 0.99f && o.m_walk.x <= 1.0001f && o.m_look.x == 0.0f, "a finger that slides off the stick keeps it, no faster than full" );
        o = frame( { { 2, { p.m_stick.x + 0.1f * p.m_stickR, p.m_stick.y } } } );
        log.check( still( o ), "the stick's middle stands still" );
        // Walking and looking at once.
        frame( { { 2, forward }, { 3, { 600, 300 } } } );
        o = frame( { { 2, forward }, { 3, { 640, 290 } } } );
        log.check( o.m_walk.y > 0.99f && o.m_look.x > 0.0f && o.m_look.y > 0.0f && o.m_zoom == 1.0f, "one thumb walks while the other finger looks around" );
        log.check( frame( { { 2, forward }, { 3, { 640, 290 } }, { 4, shoot } } ).m_button == 3, "... and a third one takes the photo" );
        frame( {} );
        // The zoom.
        o = frame( { { 5, p.m_closer } } );
        const PhotoPadOutS wide = ( frame( {} ), frame( { { 5, p.m_wider } } ) );
        log.check( o.m_zoom < 1.0f && wide.m_zoom > 1.0f && std::fabs( o.m_zoom * wide.m_zoom - 1.0f ) < 1e-4f, "the zoom buttons: closer, and wider by as much" );
        frame( {} );
        float zoom = 1.0f, look = 0.0f;
        for ( int i = 0; i <= 30; ++i )
        {
            o = frame( { { 6, { 500.0f - 3.0f * i, 300 } }, { 7, { 600.0f + 3.0f * i, 300 } } } );
            zoom *= o.m_zoom, look += std::fabs( o.m_look.x ) + std::fabs( o.m_look.y );
        }
        log.check( std::fabs( zoom - 100.0f / 280.0f ) < 1e-3f && look == 0.0f, "two fingers apart from 100 to 280 px: the picture %.2f times as wide, the view holds still", zoom );
        o = frame( { { 7, { 690, 300 } } } );
        log.check( still( o ), "one finger lifts: no jump" );
        o = frame( { { 7, { 700, 300 } } } );
        log.check( o.m_look.x > 0.0f && o.m_look.x < 0.1f, "... and the other looks around again" );
        frame( {} );
        float worst = 1.0f;
        for ( int i = 0; i < 20; ++i ) worst = std::min( worst, frame( { { 6, { 500, 300 } }, { 7, { i % 2 ? 500.5f : 560.0f, 300 } } } ).m_zoom );
        log.check( worst > 0.5f && std::isfinite( worst ), "fingers on top of each other do not throw the lens about" );
    }
}

/** @brief The suite. */
void touchSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    panels( log );
    slimPanels( log );
    slimFingers( log );
    conceding( log );
    photo( log );
    struct ScreenS { float w, h, dpi; const char *name; };
    const ScreenS screens[] = { { 1280, 720, 269, "1280x720 (desktop test)" }, { 2400, 1080, 420, "phone 2400x1080" },
                                { 1920, 1200, 240, "tablet 1920x1200" }, { 1600, 720, 300, "tall phone 1600x720" } };
    const Vector4 notch = { 90.0f, 0.0f, 0.0f, 20.0f };
    for ( const ScreenS &s : screens )
    {
        const float mm = s.dpi / 25.4f;
        bool        big = true, inside = true, apart = true;
        for ( TouchModeE mode : { TouchModeE::AIM, TouchModeE::SWING, TouchModeE::MENU, TouchModeE::MENU_ROWS, TouchModeE::TAP, TouchModeE::WATCH } )
            for ( bool putt : { false, true } )
            {
                const auto list = Touch::layout( mode, putt, s.w, s.h, s.dpi, notch, true, 0.0f, true );
                for ( size_t i = 0; i < list.size(); ++i )
                {
                    const TouchControlS &c = list[i];
                    big = big && c.m_radius * 2.0f >= 9.0f * mm - 0.01f;
                    inside = inside && c.m_centre.x - c.m_radius >= notch.x && c.m_centre.x + c.m_radius <= s.w &&
                             c.m_centre.y - c.m_radius >= 0.0f && c.m_centre.y + c.m_radius <= s.h - notch.w;
                    for ( size_t j = i + 1; j < list.size(); ++j )
                    {
                        const bool ok = std::hypot( c.m_centre.x - list[j].m_centre.x, c.m_centre.y - list[j].m_centre.y ) >= c.m_radius + list[j].m_radius;
                        if ( !ok ) log.info( "overlap: control %d and %d (mode %d, putt %d)", static_cast<int>( c.m_id ), static_cast<int>( list[j].m_id ), static_cast<int>( mode ), putt ? 1 : 0 );
                        apart = apart && ok;
                    }
                }
            }
        log.check( big, "%s: every control is at least 9 mm across", s.name );
        log.check( inside, "%s: every control is inside the safe area", s.name );
        log.check( apart, "%s: no two controls overlap", s.name );

        // The menu pages keep their content right of the Back circle (menuGutter), whatever the screen's width.
        const auto rows = Touch::layout( TouchModeE::MENU_ROWS, false, s.w, s.h, s.dpi, notch );
        const float gutter = Touch::menuGutter( s.dpi );
        bool        clear = rows.size() == 1 && rows[0].m_id == ControlE::BACK;
        if ( clear ) clear = rows[0].m_centre.x + rows[0].m_radius * 1.12f - notch.x <= gutter + 0.01f;
        log.check( clear, "%s: the Back circle of the list pages ends %.1f mm from the safe area; the menus start right of that", s.name, gutter / mm );
        float x0 = 0.0f, cw = 0.0f;
        const float scale = s.h / 800.0f * 1.15f;   // the layout's scale on this screen (Ui::scale() with the phones' 1.15)
        menu::spanOf( s.w - notch.x, 80.0f * scale, 1180.0f * scale, 24.0f * scale, gutter, x0, cw );
        log.check( x0 >= gutter - 0.01f && x0 + cw <= s.w - notch.x + 0.01f && cw > 0.0f, "%s: wide pages start at %.0f px (gutter %.0f) and stay on the screen", s.name, x0, gutter );
        const float row = menu::touchRowHeight( 52.0f * scale, s.h, s.dpi );
        log.check( row >= 52.0f * scale - 0.01f && row <= std::max( 52.0f * scale, 0.115f * s.h ) + 0.01f, "%s: a touch row is %.1f mm (%.1f %% of the height): never below the design's, at most 11.5 %%", s.name,
                   row / mm, 100.0f * row / s.h );
    }
    {
        // A phone: 6.4 inch, 2400x1080: the rows grow from about 5 mm to over 7 mm.
        const float dpi = 411.0f, mm = dpi / 25.4f, scale = 1080.0f / 800.0f * 1.15f;
        const float before = 52.0f * scale, after = menu::touchRowHeight( before, 1080.0f, dpi );
        log.check( before < 5.5f * mm && after >= 7.0f * mm, "phone rows: %.1f mm before, %.1f mm after", before / mm, after / mm );
        // The finger scrolls a list a row for each row's height; up is further down the list; the ends hold.
        log.check( FingerListS::scrolled( 3, -2.0f * after, after, 11, 5 ) == 5 && FingerListS::scrolled( 3, 1.0f * after, after, 11, 5 ) == 2 &&
                       FingerListS::scrolled( 3, -9.0f * after, after, 11, 5 ) == 6 && FingerListS::scrolled( 3, 9.0f * after, after, 11, 5 ) == 0 &&
                       FingerListS::scrolled( 0, -3.0f * after, after, 4, 5 ) == 0 && FingerListS::scrolled( 3, 0.3f * after, after, 11, 5 ) == 3,
                   "a finger drag scrolls the list row by row and stops at both ends" );
        // A finger on a list, frame by frame: a touch that stays put is a tap when it lifts (not when it lands); one that moves past 2.5 mm
        // scrolls and is no tap; one that went down outside the list does nothing.
        const float slop = 2.5f * mm;
        {
            FingerListS f;
            int         first = 2;
            const bool  down = f.step( true, true, false, 500.0f, true, slop, after, 11, 5, first );
            const bool  held = f.step( false, true, false, 500.0f + slop * 0.5f, true, slop, after, 11, 5, first );
            const bool  up = f.step( false, false, true, 500.0f + slop * 0.5f, true, slop, after, 11, 5, first );
            log.check( !down && !held && up && first == 2, "a touch that stays put is a tap when the finger lifts" );
        }
        {
            FingerListS f;
            int         first = 2;
            f.step( true, true, false, 800.0f, true, slop, after, 11, 5, first );
            f.step( false, true, false, 800.0f - slop * 1.2f, true, slop, after, 11, 5, first );   // past the slop but under half a row: still the same row
            const bool d1 = f.m_drag && first == 2;
            f.step( false, true, false, 800.0f - 1.2f * after, true, slop, after, 11, 5, first );
            const bool d2 = first == 3;
            f.step( false, true, false, 800.0f - 2.6f * after, true, slop, after, 11, 5, first );
            const bool d3 = first == 5;
            f.step( false, true, false, 800.0f - 0.2f * after, true, slop, after, 11, 5, first );   // back: the list follows back
            const bool d4 = first == 2;
            const bool up = f.step( false, false, true, 800.0f - 0.2f * after, true, slop, after, 11, 5, first );
            log.check( d1 && d2 && d3 && d4 && !up && !f.m_drag, "a drag scrolls the list under the finger and is no tap when it lifts" );
        }
        {
            FingerListS f;
            int         first = 0;
            f.step( true, true, false, 100.0f, false, slop, after, 11, 5, first );
            f.step( false, true, false, 100.0f - 3.0f * after, false, slop, after, 11, 5, first );
            const bool up = f.step( false, false, true, 100.0f - 3.0f * after, false, slop, after, 11, 5, first );
            log.check( first == 0 && !up, "a finger that went down beside the list neither scrolls nor taps it" );
        }
    }

    // What fingers do.
    const float W = 1280, H = 720, dpi = 269;
    const Vector4 safe = { 0, 0, 0, 0 };
    Touch         t;
    t.init( true );
    TouchViewS aim;
    aim.m_mode = TouchModeE::AIM;
    InputS      in;
    t.process( in, 1.0f / 60.0f, aim, {}, W, H, dpi, safe );
    const auto list = t.controls();
    const TouchControlS *swing = nullptr, *longer = nullptr, *shorter = nullptr, *type = nullptr, *power = nullptr, *spin = nullptr, *pause = nullptr;
    for ( const TouchControlS &c : list )
    {
        if ( c.m_id == ControlE::SWING ) swing = &c;
        if ( c.m_id == ControlE::CLUB_LONGER ) longer = &c;
        if ( c.m_id == ControlE::CLUB_SHORTER ) shorter = &c;
        if ( c.m_id == ControlE::SHOT_TYPE ) type = &c;
        if ( c.m_id == ControlE::POWER ) power = &c;
        if ( c.m_id == ControlE::SPIN ) spin = &c;
        if ( c.m_id == ControlE::PAUSE ) pause = &c;
    }
    log.check( swing && longer && shorter && type && power && spin && pause, "aiming shows swing, club +/-, shot type, power, spin and pause" );
    if ( !( swing && longer && shorter && type && power && spin && pause ) ) return;

    auto frame = [&]( const std::vector<PointerS> &f, const TouchViewS &v, float dt = 1.0f / 60.0f )
    {
        InputS i;
        t.process( i, dt, v, f, W, H, dpi, safe );
        return i;
    };
    InputS a = frame( { on( *swing ) }, aim );
    InputS b = frame( { on( *swing ) }, aim );
    InputS c = frame( {}, aim );
    log.check( a.pressed( ActionE::SWING ) && !b.pressed( ActionE::SWING ) && b.down( ActionE::SWING ) && !c.down( ActionE::SWING ),
               "a finger on the swing button: pressed once, held, released" );
    log.check( frame( { on( *longer ) }, aim ).pressed( ActionE::CLUB_UP ) && ( frame( {}, aim ), true ), "club + is CLUB_UP" );
    log.check( frame( { on( *shorter ) }, aim ).pressed( ActionE::CLUB_DOWN ) && ( frame( {}, aim ), true ), "club - is CLUB_DOWN" );
    log.check( frame( { on( *type ) }, aim ).pressed( ActionE::SHOT_TYPE ) && ( frame( {}, aim ), true ), "the shot type button" );
    log.check( frame( { on( *power ) }, aim ).pressed( ActionE::POWER_SHOT ) && ( frame( {}, aim ), true ), "the power shot button" );
    log.check( frame( { on( *pause ) }, aim ).pressed( ActionE::PAUSE ) && ( frame( {}, aim ), true ), "the pause button" );

    // A club held down steps again after a pause.
    {
        int steps = 0;
        for ( int i = 0; i < 90; ++i ) steps += frame( { on( *longer ) }, aim ).pressed( ActionE::CLUB_UP ) ? 1 : 0;
        frame( {}, aim );
        log.check( steps >= 6 && steps <= 12, "a held club button repeats (%d steps in 1.5 s)", steps );
    }

    // Aiming: a drag on the scene to the right asks the game for a turn to the right; the same distance turns it the same angle.
    {
        float turned = 0.0f;   // what Game::updateAim() would do: aim -= m_aim * rate * dt
        Vector2 p = { 640, 150 };
        frame( { { 7, p } }, aim );
        for ( int i = 0; i < 30; ++i )
        {
            p.x += 6.0f;
            turned -= frame( { { 7, p } }, aim ).m_aim * 0.45f / 60.0f;
        }
        frame( {}, aim );
        const float expected = -( 30 * 6.0f / W ) * 0.7f;
        log.check( std::fabs( turned - expected ) < 0.01f && turned < 0.0f, "dragging right %.0f px turns the aim %.3f rad to the right", 180.0f, -turned );
        TouchViewS putt = aim;
        putt.m_putt = true;
        float turnedP = 0.0f;
        p = { 640, 150 };
        frame( { { 7, p } }, putt );
        for ( int i = 0; i < 30; ++i )
        {
            p.x += 6.0f;
            turnedP -= frame( { { 7, p } }, putt ).m_aim * 0.22f / 60.0f;
        }
        frame( {}, putt );
        log.check( std::fabs( turnedP ) < std::fabs( turned ) * 0.6f, "putting aims finer (%.3f rad against %.3f)", -turnedP, -turned );
    }
    // A finger that began on a button does not aim.
    {
        Vector2 p = swing->m_centre;
        frame( { { 3, p } }, aim );
        p.x -= 40.0f;
        const InputS i = frame( { { 3, p } }, aim );
        frame( {}, aim );
        log.check( i.m_aim == 0.0f, "a finger on a button does not aim" );
    }
    // The spin pad: the game moves the impact by input * 1.6 * dt; one frame lands on the finger.
    {
        TouchViewS v = aim;
        v.m_impact = { 0.0f, 0.0f };
        const Vector2 target = { spin->m_centre.x + spin->m_radius * 0.5f, spin->m_centre.y - spin->m_radius * 0.25f };
        const InputS  i = frame( { { 4, target } }, v );
        const float   dt = 1.0f / 60.0f;
        const Vector2 landed = { i.m_impact.x * 1.6f * dt, i.m_impact.y * 1.6f * dt };
        log.check( std::fabs( landed.x - 0.5f ) < 0.01f && std::fabs( landed.y - 0.25f ) < 0.01f, "the spin pad takes the impact point to the finger (%.2f, %.2f)", landed.x, landed.y );
        frame( {}, aim );
    }
    // Minigolf has only the putter: no club buttons; everything else stays.
    {
        TouchViewS mini = aim;
        mini.m_putt = true;
        mini.m_clubs = false;
        frame( {}, mini );
        bool clubs = false, others = false;
        for ( const TouchControlS &k : t.controls() )
        {
            clubs = clubs || k.m_id == ControlE::CLUB_LONGER || k.m_id == ControlE::CLUB_SHORTER;
            others = others || k.m_id == ControlE::SWING || k.m_id == ControlE::PAUSE || k.m_id == ControlE::LOOK;
        }
        TouchViewS putt = aim;
        putt.m_putt = true;
        frame( {}, putt );
        bool clubsOn = false;
        for ( const TouchControlS &k : t.controls() ) clubsOn = clubsOn || k.m_id == ControlE::CLUB_LONGER;
        log.check( !clubs && others && clubsOn, "minigolf hides the club buttons (swing, look and pause stay); a round's putting keeps them" );
    }
    // Putting has no type, power or spin.
    {
        TouchViewS putt = aim;
        putt.m_putt = true;
        frame( {}, putt );
        bool none = true;
        for ( const TouchControlS &k : t.controls() ) none = none && k.m_id != ControlE::SHOT_TYPE && k.m_id != ControlE::POWER && k.m_id != ControlE::SPIN;
        log.check( none && !t.controls().empty(), "putting hides shot type, power and spin" );
    }
    // The meter: a tap anywhere is the click, at once.
    {
        TouchViewS v;
        v.m_mode = TouchModeE::SWING;
        const InputS i = frame( { { 5, { 300, 200 } } }, v );
        frame( {}, v );
        log.check( i.pressed( ActionE::SWING ), "a tap anywhere clicks the meter" );
    }
    // Waiting screens: a tap is "go on", a held finger is "skip".
    {
        TouchViewS v;
        v.m_mode = TouchModeE::TAP;
        const InputS i = frame( { { 6, { 300, 200 } } }, v );
        const InputS h = frame( { { 6, { 300, 200 } } }, v );
        frame( {}, v );
        log.check( i.pressed( ActionE::SWING ) && h.down( ActionE::SKIP ) && !h.pressed( ActionE::SWING ), "a tap goes on, a held finger skips" );
    }
    // Menus: d-pad, OK, back, with repeat.
    {
        TouchViewS v;
        v.m_mode = TouchModeE::MENU;
        frame( {}, v );
        const TouchControlS *up = nullptr, *ok = nullptr, *back = nullptr, *right = nullptr;
        for ( const TouchControlS &k : t.controls() )
        {
            if ( k.m_id == ControlE::UP ) up = &k;
            if ( k.m_id == ControlE::OK ) ok = &k;
            if ( k.m_id == ControlE::BACK ) back = &k;
            if ( k.m_id == ControlE::RIGHT ) right = &k;
        }
        log.check( up && ok && back && right, "menus show d-pad, OK and back" );
        if ( up && ok && back && right )
        {
            log.check( frame( { on( *up ) }, v ).pressed( ActionE::CLUB_UP ), "menu up" );
            frame( {}, v );
            log.check( frame( { on( *right ) }, v ).pressed( ActionE::AIM_RIGHT ), "menu right" );
            frame( {}, v );
            log.check( frame( { on( *ok ) }, v ).pressed( ActionE::SWING ), "menu OK" );
            frame( {}, v );
            log.check( frame( { on( *back ) }, v ).pressed( ActionE::BACK ), "menu back" );
            frame( {}, v );
        }
    }
    // The list pages have only the Back circle, and a finger on it is BACK; the pages that go on at a tap have no circle at all.
    {
        TouchViewS v;
        v.m_mode = TouchModeE::MENU_ROWS;
        frame( {}, v );
        const TouchControlS *back = t.controls().size() == 1 ? &t.controls()[0] : nullptr;
        log.check( back && back->m_id == ControlE::BACK, "list pages show only Back" );
        if ( back ) log.check( frame( { on( *back ) }, v ).pressed( ActionE::BACK ), "list pages' Back" );
        frame( {}, v );
        TouchViewS tap;
        tap.m_mode = TouchModeE::TAP;
        const InputS i = frame( { { 9, { 300, 200 } } }, tap );
        frame( {}, tap );
        log.check( t.controls().empty() && i.pressed( ActionE::SWING ), "title, scorecard and how-to cards: no circles, a tap anywhere goes on" );
    }
    // Off: nothing.
    {
        TouchViewS v;
        v.m_mode = TouchModeE::OFF;
        const InputS i = frame( { { 8, { 300, 200 } } }, v );
        log.check( !i.pressed( ActionE::SWING ) && t.controls().empty(), "the computer's play has no touch controls" );
        // The photo mode's "Back" lies where the swing button is: the tap that closes it must not swing.
        frame( {}, v );
        frame( { on( *swing ) }, v );
        const InputS after = frame( { on( *swing ) }, aim );
        frame( {}, aim );
        const InputS fresh = frame( { on( *swing ) }, aim );
        frame( {}, aim );
        log.check( !after.pressed( ActionE::SWING ) && !after.down( ActionE::SWING ) && fresh.pressed( ActionE::SWING ), "a finger that closed the photo mode does not swing; the next tap does" );
    }
}

const SimSuiteRegistrarS g_touch( "touch", &touchSuite );

}   // namespace

}   // namespace evergreen
