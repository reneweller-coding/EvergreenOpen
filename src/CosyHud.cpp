/**
 * @file CosyHud.cpp
 * @brief The slim display outside the round (HudStyle.h): minigolf's lane line, its power bar and the scores, the walk's
 *        line and what the action key does. The detailed panels of the same things are in MinigolfPlay.cpp and Walk.cpp.
 * @author Rene Weller
 */
#include "Achievements.h"
#include "Cosy.h"
#include "FeastHud.h"
#include "Fishing.h"
#include "Game.h"
#include "HudStyle.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Palette.h"
#include "Platform.h"
#include "Touch.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace evergreen
{

using namespace hud;

hud::PanelLookS hud::panelLook( const SettingsS &settings )
{
    PanelLookS look;
    if ( slimHud( settings ) ) return look;
    look.m_glass = false;
    look.m_ink = { 52, 46, 40, 255 };
    look.m_soft = { 120, 108, 96, 255 };
    look.m_good = { 96, 168, 84, 255 };
    look.m_paper = { 252, 247, 236, 238 };
    return look;
}

void hud::PanelLookS::panel( const Ui &ui, Rectangle r, float a ) const
{
    if ( m_glass )
        glass( r, a );
    else
        ui.panel( r, faded( m_paper, a ) );
}

HudContextS Cosy::slimContext( Game &g ) const
{
    HudContextS h;
    h.m_ui = &g.m_ui;
    h.m_settings = &g.m_settings;
    h.m_show = &g.m_show;
    h.m_slim = true;
    h.m_gamepad = g.m_in.m_gamepad;
    h.m_touch = g.m_touch.enabled();
    h.m_mirror = h.m_touch && g.m_settings.m_touchMirror;
    h.m_demo = m_demo;
    if ( h.m_touch ) h.m_thumbs = Touch::thumbs( screenDpi(), h.m_mirror );
    h.m_touchControls = h.m_touch && !g.m_touch.controls().empty() ? &g.m_touch.controls() : nullptr;
    return h;
}

/**
 * @brief The line along the upper edge: parts with a hairline between them.
 * @param[in] ui     text
 * @param[in] parts  the words and their colours, the first a little larger
 * @param[in] lead   room kept at the left for a mark (pixels)
 * @return its place
 */
static Rectangle topLine( const Ui &ui, const std::vector<std::pair<std::string, Color>> &parts, float lead = 0.0f )
{
    float w = px( 32 ) + lead;
    for ( size_t i = 0; i < parts.size(); ++i )
        w += ui.width( parts[i].first, px( i ? 19 : 21 ) ) + ( i ? px( 23 ) : 0.0f );
    const Rectangle r = { px( Edge ), px( Edge ), w, px( TopHeight ) };
    glass( r );
    const float cy = r.y + r.height * 0.5f;
    float       x = r.x + px( 16 ) + lead;
    for ( size_t i = 0; i < parts.size(); ++i )
    {
        if ( i ) divider( x + px( 11.5f ), cy, px( 16 ) ), x += px( 23 );
        textAt( ui, parts[i].first, x, cy, px( i ? 19 : 21 ), parts[i].second );
        x += ui.width( parts[i].first, px( i ? 19 : 21 ) );
    }
    return r;
}

/** @brief A player's ball: a dot with a light rim. */
static void ballDot( Vector2 c, float r, Color col )
{
    DrawCircleV( c, r + px( 1.5f ), { 255, 255, 255, 150 } );
    DrawCircleV( c, r, col );
}

void Cosy::miniSlim( Game &g )
{
    const Ui         &ui = g.m_ui;
    const HudContextS h = slimContext( g );
    const float       W = Ui::viewW(), H = Ui::viewH();
    const MiniHoleS  &lane = m_lanes[m_lane];
    beginColumn();
    // The lane in one line; among several, whose turn it is before it.
    const bool aims = m_mini == MiniStepE::AIM || m_mini == MiniStepE::SWING;
    const int  stroke = std::clamp( m_strokes + ( aims || m_mini == MiniStepE::INTRO ? 1 : 0 ), 1, MiniStrokeLimit );
    std::vector<std::pair<std::string, Color>> parts;
    if ( m_players > 1 ) parts.push_back( { m_looks[m_player].m_name, Cream } );
    parts.push_back( { TextFormat( L( "Bahn %d", "Lane %d" ), m_lane + 1 ), Cream } );
    parts.push_back( { L( lane.m_nameDe.c_str(), lane.m_nameEn.c_str() ), Mist } );
    parts.push_back( { TextFormat( "Par %d", lane.m_par ), Mist } );
    parts.push_back( { TextFormat( L( "Schlag %d von %d", "Stroke %d of %d" ), stroke, MiniStrokeLimit ), Cream } );
    const Rectangle line = topLine( ui, parts, m_players > 1 ? px( 22 ) : 0.0f );
    if ( m_players > 1 )
    {
        ballDot( { line.x + px( 23 ), line.y + line.height * 0.5f }, px( 7 ), miniBallColour( g, m_player ) );
        // Everybody's strokes so far, under it.
        float names = 0.0f;
        for ( int k = 0; k < m_players; ++k ) names = std::max( names, ui.width( m_looks[k].m_name, px( 19 ) ) );
        const Rectangle q = underHole( h, names + px( 34 + 20 + 14 ) + ui.width( "00", px( 19 ) ), px( 12.0f + 26.0f * m_players ) );
        glass( q );
        for ( int k = 0; k < m_players; ++k )
        {
            const float cy = q.y + px( 6.0f + 26.0f * ( k + 0.5f ) );
            ballDot( { q.x + px( 20 ), cy }, px( 5.5f ), miniBallColour( g, k ) );
            textAt( ui, m_looks[k].m_name, q.x + px( 34 ), cy, px( 19 ), k == m_player ? Cream : Mist );
            textAt( ui, TextFormat( "%d", m_card[k].total() ), q.x + q.width - px( 14 ), cy, px( 19 ), Cream, AlignE::RIGHT );
        }
    }
    // The bar: the putter's power, the mark for the cup, the power of this moment.
    StripS s;
    const float most = px( 640 ), x0 = std::max( px( Edge ), h.m_thumbs.x ), x1 = W - std::max( px( Edge ), h.m_thumbs.y ), w = std::min( most, x1 - x0 );
    s.m_bar = { h.m_touch ? ( x0 + x1 - w ) * 0.5f : ( W - w ) * 0.5f, H - px( Edge + BarHeight ), w, px( BarHeight ) };
    s.m_x0 = s.m_bar.x + px( 18 ), s.m_w = w - px( 36 ), s.m_y = s.m_bar.y + px( 10 ), s.m_h = px( 17 );
    const BarScaleS   X = { s.m_x0, s.m_w };
    const SwingMeter &m = g.m_meter;
    const bool        runs = m.state() != SwingMeter::StateE::IDLE, rising = m.state() == SwingMeter::StateE::RISING;
    auto percent = []( float v ) { return std::string( TextFormat( "%d %%", static_cast<int>( std::lround( 100.0f * clampf( v, 0.0f, 1.0f ) ) ) ) ); };
    if ( aims || ( m_mini == MiniStepE::ROLL && m_stepTime < 0.6f ) )
    {
        powerBar( s, m );
        const float sy = s.m_y + s.m_h + px( 14 ), rowH = px( 32 ), rowY = s.m_bar.y - px( 4 ) - rowH;
        for ( const float q : { 0.25f, 0.5f, 0.75f } ) textAt( ui, percent( q ), X( q ), sy, pt( 18 ), Mist, AlignE::CENTER );
        textAt( ui, percent( 1.0f ), X( 1.0f ), sy, px( 20 ), Cream, AlignE::RIGHT );
        const bool  mark = g.m_settings.m_assists.m_powerMark && m_markPower > 0.0f && !m_demo;
        const float at = rising ? m.marker() : m.power(), pole = X( clampf( m_markPower, 0.0f, 1.0f ) ), over = at - m_markPower;
        std::string small;
        Color       tint = Cream;
        if ( mark && runs )
        {
            const bool inside = std::fabs( over ) <= 0.04f;
            small = inside ? L( "passt", "right" ) : over > 0.0f ? L( "zu fest", "too hard" ) : L( "zu sacht", "too soft" );
            tint = mixColor( paletteColor( inside ? PaletteE::READ_ON : over > 0.0f ? PaletteE::READ_OVER : PaletteE::READ_UNDER ), WHITE, 0.58f );
        }
        const bool leftOf = !mark || at <= m_markPower;
        if ( mark )
        {
            const float x2 = X( std::max( m_markPower - 0.04f, 0.0f ) ), x3 = X( std::min( m_markPower + 0.04f, 1.0f ) );
            DrawRectangleRounded( { x2, s.m_y - px( 2 ), x3 - x2, s.m_h + px( 4 ) }, 0.35f, 4, { 255, 255, 255, 120 } );
            const std::string t = percent( m_markPower );
            const float       wide = px( 24 + 11 ) + ui.width( t, px( 20 ) ), dirn = ( runs ? leftOf : true ) && pole + wide <= s.m_bar.x + s.m_bar.width ? 1.0f : -1.0f;
            const float       lift = runs && ( leftOf ? dirn < 0.0f : dirn > 0.0f ) ? rowY - rowH - px( 4 ) : rowY;
            const Rectangle   b = { dirn > 0.0f ? pole : pole - wide, lift, wide, rowH };
            glass( b );
            DrawLineEx( { pole, s.m_y + s.m_h + px( 3 ) }, { pole, lift + px( 3 ) }, px( 4.6f ), { 22, 34, 29, 200 } );
            flag( { pole, s.m_y + s.m_h + px( 2 ) }, s.m_y + s.m_h - lift - px( 2 ), 0.0f );
            DrawLineEx( { pole, s.m_y + s.m_h + px( 2 ) }, { pole, lift + px( 4 ) }, px( 2.4f ), Cream );
            const Vector2 p0 = { pole, lift + px( 4 ) }, p1 = { pole, lift + px( 20 ) }, p2 = { pole + dirn * px( 19 ), lift + px( 12 ) };
            DrawTriangle( p0, p1, p2, FlagRed ), DrawTriangle( p0, p2, p1, FlagRed );
            textAt( ui, t, dirn > 0.0f ? b.x + px( 24 ) : b.x + px( 11 ), lift + rowH * 0.5f, px( 20 ), Cream );
        }
        if ( m.state() == SwingMeter::StateE::FALLING || m.state() == SwingMeter::StateE::DONE ) powerSet( s, m );
        if ( runs )
        {
            powerMarker( s, m );
            const std::string big = percent( at );
            const float       wide = ui.width( big, px( 28 ) ) + ( small.empty() ? 0.0f : px( 8 ) + ui.width( small, pt( 18 ) ) ) + px( 24 );
            float             bx = clampf( X( clampf( at, 0.0f, 1.0f ) ) - wide * 0.5f, s.m_x0 - px( 8 ), s.m_bar.x + s.m_bar.width - wide );
            if ( mark ) bx = leftOf ? std::min( bx, pole - px( 6 ) - wide ) : std::max( bx, pole + px( 6 ) );
            const Rectangle b = { bx, rowY - px( 3 ), wide, rowH + px( 3 ) };
            glass( b, 1.0f, 0.0f, { 18, 28, 24, 214 } );
            textAt( ui, big, b.x + px( 12 ), b.y + b.height * 0.5f, px( 28 ), Cream );
            if ( !small.empty() ) textAt( ui, small, b.x + b.width - px( 12 ), b.y + b.height * 0.5f + px( 2 ), pt( 18 ), tint, AlignE::RIGHT );
        }
    }
    // The keys: on the first lane and for whoever hesitates.
    if ( m_mini == MiniStepE::AIM && !m_demo && !h.m_touch )
    {
        const float a = std::max( m_lane == 0 ? smooth01( ( m_stepTime - 0.4f ) / 0.4f ) : 0.0f, smooth01( ( m_stepTime - 14.0f ) / 0.5f ) );
        const std::vector<KeyRowS> rows =
            h.m_gamepad ? std::vector<KeyRowS>{ { L( "L-Stick", "L stick" ), L( "Zielen", "Aim" ) }, { "A", L( "Schlagen", "Putt" ) }, { "RS", L( "Zum Loch", "At the cup" ) },
                                                { "Y", L( "Überblick", "Overview" ) }, { "LT", L( "Streicheln", "Pet" ) }, { "Start", "Pause" } }
                        : std::vector<KeyRowS>{ { L( "Pfeile", "Arrows" ), L( "Zielen (mit X fein)", "Aim (X: fine)" ) }, { L( "Leertaste", "Space" ), L( "Schlagen", "Putt" ) },
                                                { "F", L( "Zum Loch", "At the cup" ) }, { "C", L( "Überblick", "Overview" ) }, { "H", L( "Streicheln", "Pet" ) },
                                                { "F12", L( "Foto", "Photo" ) }, { "P", "Pause" } };
        keyCard( ui, rows, W - px( Edge ), H - px( Edge ), false, a );
    }
    toastsSlim( h );
    m_toasted = true;
}

void Cosy::walkSlim( Game &g, const std::string &act )
{
    const Ui          &ui = g.m_ui;
    const HudContextS  h = slimContext( g );
    const float        W = Ui::viewW(), H = Ui::viewH();
    const CourseSpecS &c = course( m_course );
    beginColumn();
    topLine( ui, { { TextFormat( L( "Loch %d", "Hole %d" ), m_hole + 1 ), Cream }, { holeName( c.m_holes[m_hole] ), Mist }, { L( "Spaziergang", "A walk" ), Meadow } } );
    feastBasketLine( ui, 0.0f, 0.0f, false, &h );   // Easter's eggs found on foot
    toastsSlim( h );
    m_toasted = true;
    if ( act.empty() ) return;
    // What the action key does here: one quiet line at the foot.
    const float     tw = ui.width( act, px( 21 ) );
    const Rectangle r = { W * 0.5f - tw * 0.5f - px( 18 ), H - px( Edge + 42 ), tw + px( 36 ), px( 42 ) };
    glass( r );
    textAt( ui, act, W * 0.5f, r.y + r.height * 0.5f, px( 21 ), Cream, AlignE::CENTER );
    // The other keys: at the start, and again for whoever stands and wonders.
    static Vector3 stood{};
    static float   since = 0.0f;
    if ( Vector3Distance( stood, m_at ) > 0.2f ) stood = m_at, since = m_clock;
    since = std::min( since, m_clock );
    const float a = std::max( smooth01( ( 12.0f - m_clock ) / 0.6f ), smooth01( ( m_clock - since - 14.0f ) / 0.5f ) );
    if ( a <= 0.0f ) return;
    if ( h.m_touch )
    {
        const std::string t = L( "Ziehen: gehen · Tippen: Aktion", "Drag: walk · tap: action" );
        const float       w = ui.width( t, pt( 18 ) ) + px( 32 );
        const Rectangle   b = { W * 0.5f - w * 0.5f, r.y - px( Gap + 34 ), w, px( 34 ) };
        glass( b, a );
        textAt( ui, t, W * 0.5f, b.y + b.height * 0.5f, pt( 18 ), faded( Mist, a ), AlignE::CENTER );
        return;
    }
    const std::vector<KeyRowS> rows =
        h.m_gamepad ? std::vector<KeyRowS>{ { L( "L-Stick", "L stick" ), L( "Gehen", "Walk" ) }, { L( "R-Stick", "R stick" ), L( "Schauen", "Look" ) }, { "LB", L( "Laufen", "Run" ) },
                                            { "X", L( "Nächstes Loch", "Next hole" ) }, { "LT", L( "Streicheln", "Pet" ) }, { "Select", L( "Foto", "Photo" ) }, { "Start", "Pause" } }
                    : std::vector<KeyRowS>{ { "WASD", L( "Gehen", "Walk" ) }, { "Q/E", L( "Schauen", "Look" ) }, { L( "Umschalt", "Shift" ), L( "Laufen", "Run" ) },
                                            { "Tab", L( "Nächstes Loch", "Next hole" ) }, { "H", L( "Streicheln", "Pet" ) }, { "F12", L( "Foto", "Photo" ) }, { "P", "Pause" } };
    keyCard( ui, rows, W - px( Edge ), H - px( Edge ), false, a );
}

Rectangle Cosy::fishSlim( Game &g, const char *water, const std::vector<std::pair<std::string, bool>> &list )
{
    const Ui         &ui = g.m_ui;
    const HudContextS h = slimContext( g );
    beginColumn();
    topLine( ui, { { water, Cream }, { TextFormat( L( "Am Wasser: %d von %d", "By the water: %d of %d" ), fishFound( g.m_settings ), FishCount ), Meadow } } );
    float w = 0.0f;
    for ( const auto &f : list ) w = std::max( w, ui.width( f.first, px( 19 ) ) );
    const Rectangle r = underHole( h, w + px( 58 ), px( 12.0f + 26.0f * static_cast<float>( list.size() ) ) );
    if ( !list.empty() ) glass( r );
    toastsSlim( h );
    m_toasted = true;
    return r;
}

}   // namespace evergreen
