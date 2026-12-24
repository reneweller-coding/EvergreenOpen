/**
 * @file MasterPlay.cpp
 * @brief The master holes in the game (Master.h): both ways as coloured lines, on the map and through the air in the
 *        flyover, a small legend beside the hole's name plate, the hint of the first time, and watching the ball: who
 *        takes the bold way and stays in play finds the hole's sticker.
 * @author Rene Weller
 */
#include "GameHud.h"
#include "HudStyle.h"
#include "Lang.h"
#include "Master.h"
#include "MathUtil.h"
#include "MenuUtil.h"
#include "Renderer.h"
#include "Stickers.h"
#include "Terrain.h"
#include "Ui.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

using namespace menu;

/** @brief The stroke being watched. */
struct WatchS
{
    bool    m_on = false;     ///< a ball is in the air
    bool    m_bold = false;   ///< it has crossed the trouble
    bool    m_far = false;    ///< it was struck from far enough off (masterFromAfar())
    Vector2 m_last{};         ///< where it was a frame ago
};

WatchS g_watch;   ///< the player's stroke

/** @return the colour with its alpha times k */
Color faded( Color c, float k )
{
    c.a = static_cast<unsigned char>( static_cast<float>( c.a ) * clampf( k, 0.0f, 1.0f ) );
    return c;
}

/** @brief The legend over the name plate in the flyover: a golden badge, the two ways in their colours. */
void drawLegend( const HudContextS &h )
{
    if ( h.m_intro < 0.0f || !h.m_hole || !h.m_hole->m_master.m_on || h.m_photo ) return;
    const float in = smooth01( ( h.m_intro - 0.08f ) / 0.12f ),
                a = in * ( 1.0f - smooth01( ( h.m_intro - 0.78f ) / 0.12f ) );
    if ( a <= 0.01f ) return;
    const Ui         &ui = *h.m_ui;
    const std::string title = L( "Meisterloch", "Master hole" ), safe = L( "sicher", "safe" ),
                      bold = L( "mutig", "bold" );
    const float       size = S( h.m_slim ? 21 : 24 ), line = S( 44 ), gap = S( 20 );
    const float       wTitle = ui.width( title, size ), wSafe = ui.width( safe, size ), wBold = ui.width( bold, size );
    const float w = S( 62 ) + wTitle + 2.0f * ( gap * 1.6f + line + S( 10 ) ) + wSafe + wBold + S( h.m_slim ? 12 : 26 ), hh = S( h.m_slim ? 44 : 48 );
    const float x = S( h.m_slim ? hud::Edge : 56.0f ) - ( 1.0f - in ) * S( 120 ),
                y = Ui::viewH() - S( h.m_slim ? hud::Edge + hud::PlateHeight + hud::Gap : 182.0f ) - hh,
                ty = y + hh * 0.5f - size * 0.53f;
    if ( h.m_slim )
        hud::glass( { x, y, w, hh }, a, S( 16 ), { 22, 34, 29, 200 } );
    else
    {
        DrawRectangleRounded( { x + S( 3 ), y + S( 5 ), w, hh }, 0.5f, 10, faded( { 0, 0, 0, 70 }, a ) );
        DrawRectangleRounded( { x, y, w, hh }, 0.5f, 10, faded( { 252, 247, 236, 240 }, a ) );
    }
    // The badge: a golden star.
    const Vector2 c = { x + S( 32 ), y + hh * 0.5f };
    DrawCircleV( c, S( 17 ), faded( { 226, 168, 48, 255 }, a ) );
    for ( int i = 0; i < 5; ++i )
    {
        const float   t = static_cast<float>( i ) * 2.0f * Pi / 5.0f - Pi * 0.5f, d = Pi / 5.0f, r = S( 12.5f ),
                      q = S( 5.4f );
        const Vector2 tip = { c.x + std::cos( t ) * r, c.y + std::sin( t ) * r },
                      l = { c.x + std::cos( t - d ) * q, c.y + std::sin( t - d ) * q },
                      m = { c.x + std::cos( t + d ) * q, c.y + std::sin( t + d ) * q };
        DrawTriangle( tip, l, m, faded( { 255, 250, 232, 255 }, a ) );
        DrawTriangle( c, m, l, faded( { 255, 250, 232, 255 }, a ) );
    }
    float at = x + S( 58 );
    ui.text( title, at, ty, size, faded( h.m_slim ? hud::Amber : Color{ 150, 100, 20, 255 }, a ), AlignE::LEFT, false );
    at += wTitle + gap * 1.6f;
    for ( const bool brave : { false, true } )
    {
        const Color col = faded( brave ? MasterBold : MasterSafe, a );
        const float cy = y + hh * 0.5f;
        if ( brave )
            DrawLineEx( { at, cy }, { at + line, cy }, S( 6 ), col );
        else
            for ( int i = 0; i < 3; ++i )
                DrawLineEx( { at + S( 16 ) * static_cast<float>( i ), cy },
                            { at + S( 16 ) * static_cast<float>( i ) + S( 10 ), cy }, S( 6 ), col );
        DrawCircleV( { at + line, cy }, S( 7 ), col );
        at += line + S( 14 );
        ui.text( brave ? bold : safe, at, ty, size, faded( h.m_slim ? hud::Cream : Ink, a ), AlignE::LEFT, false );
        at += ( brave ? wBold : wSafe ) + gap * 1.6f;
    }
}

const HudRegistrarS g_legend( "master", 13, &drawLegend );   ///< registers the legend, over the name plate

}   // namespace

void masterMapLines( Image &img, const Terrain &t )
{
    if ( !t.hole().m_master.m_on ) return;
    const Vector2 lo = t.gridMin(), hi = t.gridMax();
    auto          dot = [&]( Vector2 p, float r, Color c )
    {
        const float x = static_cast<float>( img.width ) * ( 1.0f - ( p.x - lo.x ) / ( hi.x - lo.x ) ),
                    y = static_cast<float>( img.height ) * ( 1.0f - ( p.y - lo.y ) / ( hi.y - lo.y ) );
        for ( int j = static_cast<int>( y - r ); j <= static_cast<int>( y + r ); ++j )
            for ( int i = static_cast<int>( x - r ); i <= static_cast<int>( x + r ); ++i )
                if ( i >= 0 && j >= 0 && i < img.width && j < img.height &&
                     std::hypot( static_cast<float>( i ) + 0.5f - x, static_cast<float>( j ) + 0.5f - y ) <= r )
                    ImageDrawPixel( &img, i, j, c );
    };
    for ( const bool bold : { false, true } )
    {
        const std::vector<Vector2> way = masterLine( t.hole(), bold );
        const Color                col = bold ? MasterBold : MasterSafe;
        for ( size_t k = 0; k + 1 < way.size(); ++k )
        {
            const float len = Vector2Distance( way[k], way[k + 1] );
            for ( float s = 0.0f; s < len; s += 1.0f )
                if ( bold || std::fmod( s, 14.0f ) < 8.0f )
                    dot( Vector2Lerp( way[k], way[k + 1], s / len ), 0.95f, col );
            dot( way[k + 1], 2.6f, WHITE );
            dot( way[k + 1], 1.9f, col );
        }
    }
}

float masterFlyover( const Terrain &t, float time )
{
    return t.hole().m_master.m_on ? time * 1.4f : time;
}

void masterCamera( const Terrain &t, float s, Vector3 &pos, Vector3 &target )
{
    if ( !t.hole().m_master.m_on ) return;
    s = clampf( s, 0.0f, 1.0f );
    const float   k = s * s * s * ( s * ( s * 6.0f - 15.0f ) + 10.0f );
    const Vector3 tee = t.tee(), pin = t.pin();
    const Vector2 a = { tee.x, tee.z }, b = { pin.x, pin.z }, d = Vector2Normalize( b - a );
    const float   len = Vector2Distance( a, b ), from = len - std::min( 38.0f, len * 0.22f ), to = -34.0f;
    // The middle between the two ways, halfway: the flight bends over it and looks there.
    Vector2 mid{};
    int     n = 0;
    for ( const bool bold : { false, true } )
        for ( const Vector2 &p : masterLine( t.hole(), bold ) ) mid = mid + p, ++n;
    mid = mid * ( 1.0f / static_cast<float>( std::max( n, 1 ) ) );
    const Vector2 off = mid - ( a + d * Vector2DotProduct( mid - a, d ) );
    auto          place = [&]( float q )
    { return a + d * lerpf( from, to, q ) + off * ( 0.8f * std::sin( Pi * clampf( q, 0.0f, 1.0f ) ) ); };
    // Over the ground, the water and the crowns under the path; what lies ahead lifts it early.
    std::vector<int> near;
    float            low = -1e9f;
    for ( int i = -6; i <= 6; ++i )
    {
        const float   q = clampf( k + 0.02f * static_cast<float>( i ), 0.0f, 1.0f );
        const Vector2 p = place( q );
        float         top = std::max( t.heightAt( p.x, p.y ), t.waterLevelAt( p.x, p.y ) ) + 7.0f;
        near.clear();
        t.treesNear( p.x, p.y, 9.0f, near );
        for ( int j : near )
            top = std::max( top, t.trees()[static_cast<size_t>( j )].m_pos.y +
                                     t.trees()[static_cast<size_t>( j )].m_height + 3.0f );
        low = std::max( low, top - 1.6f * std::fabs( static_cast<float>( i ) ) );
    }
    const Vector2 p = place( k );
    const float   y =
        lerpf( pin.y + 9.0f, tee.y + 13.0f, k ) +
        clampf( len * 0.17f, 20.0f, 58.0f ) * std::pow( std::max( 0.0f, std::sin( Pi * std::pow( k, 0.8f ) ) ), 1.3f );
    pos = { p.x, std::max( y, low ), p.y };
    const Vector2 m = Vector2Lerp( b, mid + d * ( len * 0.12f ), smooth01( k / 0.55f ) );
    target = { m.x, lerpf( pin.y + 1.5f, t.heightAt( m.x, m.y ), smooth01( k / 0.4f ) ), m.y };
}

void masterWaysDraw( Renderer &r, const Terrain &t, float flyover, float time )
{
    if ( !t.hole().m_master.m_on || r.inShadowPass() ) return;
    const float seen = smooth01( flyover / 0.06f ) * ( 1.0f - smooth01( ( flyover - 0.80f ) / 0.12f ) );
    if ( seen <= 0.01f ) return;
    const Vector3 cam = r.cameraPosition();
    auto          ground = [&]( float x, float z ) { return std::max( t.heightAt( x, z ), t.waterLevelAt( x, z ) ); };
    for ( const bool bold : { false, true } )
    {
        const std::vector<Vector2> way = masterLine( t.hole(), bold );
        const Color                col = bold ? MasterBold : MasterSafe;
        for ( size_t k = 0; k + 1 < way.size(); ++k )
        {
            // Each stroke an arc through the air like a ball's, a ball travelling along it.
            const Vector3 a = { way[k].x, ground( way[k].x, way[k].y ) + 0.4f, way[k].y },
                          b = { way[k + 1].x, ground( way[k + 1].x, way[k + 1].y ) + 0.4f, way[k + 1].y };
            const float   len = Vector3Distance( a, b ), top = clampf( len * 0.075f, 4.0f, 15.0f );
            auto          at = [&]( float u )
            { return Vector3Lerp( a, b, u ) + Vector3{ 0.0f, top * 4.0f * u * ( 1.0f - u ), 0.0f }; };
            const int n = std::max( 8, static_cast<int>( len / 7.0f ) );
            for ( int i = 0; i < n; ++i )
            {
                if ( !bold && i % 2 ) continue;   // the safe way in dashes
                const float   u0 = static_cast<float>( i ) / static_cast<float>( n ),
                              u1 = static_cast<float>( i + 1 ) / static_cast<float>( n );
                const Vector3 p[3] = { at( u0 ), at( ( u0 + u1 ) * 0.5f ), at( u1 ) };
                const float near = smooth01( ( Vector3Distance( p[1], cam ) - 12.0f ) / 16.0f );   // never in the lens
                if ( near > 0.01f ) r.drawRibbon( p, 3, 0.35f, faded( col, 0.92f * seen * near ), 0.0045f, 1.0f );
            }
            r.drawGroundRing( b, 5.0f, 1.3f, faded( col, 0.9f * seen ), ground );
            const Vector3 ball = at( std::fmod( time * 0.42f + ( bold ? 0.35f : 0.0f ), 1.0f ) );
            const float   d = Vector3Distance( ball, cam );
            r.drawSoftDot( ball, 0.5f + d * 0.006f, faded( WHITE, seen * smooth01( ( d - 12.0f ) / 16.0f ) ) );
        }
    }
}

std::string masterHint( const Terrain &t, const std::string &courseId, SettingsS &s )
{
    const MasterS &m = t.hole().m_master;
    if ( !m.m_on ) return "";
    float &seen = s.m_stats["master_hint:" + courseId];
    if ( seen > 0.0f ) return "";
    seen = 1.0f;
    return L( m.m_hintDe.c_str(), m.m_hintEn.c_str() );
}

bool masterBoldDone( const HoleSpecS &h, Vector2 rest, OutcomeE outcome )
{
    if ( outcome == OutcomeE::HOLED ) return true;
    if ( outcome == OutcomeE::WATER || outcome == OutcomeE::OB || outcome == OutcomeE::PICKUP ||
         outcome == OutcomeE::NONE )
        return false;
    for ( const Vector2 &b : h.m_master.m_bold )
        if ( Vector2Distance( b, rest ) < MasterReach ) return true;
    return Vector2Distance( h.m_green.m_centre, rest ) < MasterReach;
}

void masterFlight( const Terrain &t, const std::string &courseId, Vector3 ball, OutcomeE outcome, bool counts )
{
    if ( !t.hole().m_master.m_on ) return;
    const Vector2 p = { ball.x, ball.z };
    if ( !g_watch.m_on || Vector2Distance( g_watch.m_last, p ) > 60.0f )
        g_watch = { true, false, masterFromAfar( t.hole(), p ), p };
    if ( outcome == OutcomeE::NONE || outcome == OutcomeE::REST || outcome == OutcomeE::HOLED )
        g_watch.m_bold = g_watch.m_bold || ( g_watch.m_far && masterGateCrossed( t.hole(), g_watch.m_last, p ) );
    g_watch.m_last = p;
    if ( outcome == OutcomeE::NONE ) return;
    g_watch.m_on = false;
    if ( counts && g_watch.m_bold && masterBoldDone( t.hole(), p, outcome ) ) stickerMoment( "master_" + courseId );
}

}   // namespace evergreen
