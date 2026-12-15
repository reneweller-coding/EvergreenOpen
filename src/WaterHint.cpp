/**
 * @file WaterHint.cpp
 * @brief Finds water within reach of the shot's preview and judges whether the camera sees it.
 * @author Rene Weller
 */
#include "WaterHint.h"

#include "Terrain.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

WaterHintS g_hint;            ///< this frame's hint
float      g_seen = 1.0f;     ///< the visibility, smoothed (no flicker while the aim moves)
Vector3    g_lastEye{}, g_lastLand{}, g_lastBall{};   ///< what the last judgement was made for (a still view keeps it)
const Terrain *g_lastHole = nullptr;
float      g_lastVis = 1.0f;  ///< the last judgement's visibility (before smoothing)

/** @brief Smooths the visibility towards a judgement and shows the hint under 0.35, hides it again over 0.5. */
void settle( float vis )
{
    g_seen = lerpf( g_seen, vis, 0.35f );
    g_hint.m_visible = g_seen;
    g_hint.m_show = g_hint.m_show ? g_seen < 0.5f : g_seen < 0.35f;
}

/** @return there is open water at a point (its level above the ground) */
bool wet( const Terrain &t, float x, float z, float &level )
{
    level = t.waterLevelAt( x, z );
    return level > Terrain::NoWater * 0.5f && level > t.heightAt( x, z ) + 0.02f;
}

/** @return the distance of p from the segment a-b (x, z) */
float segmentDistance( Vector2 p, Vector2 a, Vector2 b )
{
    const Vector2 ab = b - a;
    const float   l2 = Vector2DotProduct( ab, ab );
    const float   u = l2 > 1e-6f ? clampf( Vector2DotProduct( p - a, ab ) / l2, 0.0f, 1.0f ) : 0.0f;
    return Vector2Distance( p, a + ab * u );
}

/**
 * @return the camera sees a point: no rise of the ground and no tree crown or trunk in between
 */
bool sees( const Terrain &t, Vector3 eye, Vector3 p )
{
    const Vector3 d = p - eye;
    const float   len = Vector3Length( d );
    if ( len < 0.5f ) return true;
    const int steps = std::clamp( static_cast<int>( len / 2.5f ), 8, 120 );
    for ( int i = 1; i < steps; ++i )
    {
        const float   u = static_cast<float>( i ) / steps;
        const Vector3 q = eye + d * u;
        if ( len * ( 1.0f - u ) < 1.2f ) break;   // the bank right at the water does not count
        if ( q.y < t.heightAt( q.x, q.z ) + 0.04f ) return false;
    }
    const Vector3 dir = d / len;
    for ( const TreeS &tr : t.trees() )
    {
        // A crown as a ball (a conifer's lower and wider), the trunk as a post.
        const float   cy = tr.m_height * ( tr.m_conifer ? 0.45f : 0.62f ), cr = tr.m_crown * ( tr.m_conifer ? 0.9f : 0.85f );
        const Vector3 c = tr.m_pos + Vector3{ 0.0f, cy, 0.0f };
        const float   along = Vector3DotProduct( c - eye, dir );
        if ( along < 0.0f || along > len + cr ) continue;
        if ( Vector3Distance( eye + dir * along, c ) < cr ) return false;
        // The trunk: where the ray passes the tree's foot in plan, is it lower than the crown's base?
        const float a2 = Vector2DotProduct( Vector2{ tr.m_pos.x - eye.x, tr.m_pos.z - eye.z }, Vector2Normalize( { dir.x, dir.z } ) );
        const float horiz = std::sqrt( dir.x * dir.x + dir.z * dir.z );
        if ( a2 <= 0.0f || horiz < 1e-3f ) continue;
        const float   s = a2 / horiz;
        if ( s > len ) continue;
        const Vector3 q = eye + dir * s;
        if ( Vector2Distance( { q.x, q.z }, { tr.m_pos.x, tr.m_pos.z } ) < tr.m_trunk + 0.15f && q.y < tr.m_pos.y + cy ) return false;
    }
    return true;
}

}   // namespace

void waterHintUpdate( const Terrain &t, const Camera3D &camera, bool aiming, Vector3 ball, Vector3 landing, Vector3 rest )
{
    WaterHintS &h = g_hint;
    h.m_camera = camera;
    if ( !aiming )
    {
        h.m_show = false;
        h.m_near = 0.0f;
        g_seen = 1.0f;
        g_lastHole = nullptr;
        return;
    }
    // Nothing moved (the view while aiming mostly stands): keep the judgement.
    if ( g_lastHole == &t && Vector3Distance( camera.position, g_lastEye ) < 0.25f && Vector3Distance( landing, g_lastLand ) < 0.5f &&
         Vector3Distance( ball, g_lastBall ) < 0.05f )
    {
        if ( g_lastVis >= 0.0f ) settle( g_lastVis );
        return;
    }
    g_lastHole = &t, g_lastEye = camera.position, g_lastLand = landing, g_lastBall = ball;
    // Water near the line of play: within 40 m of the shot's line from the ball to where it rests (fading out by 70 m).
    const Vector2 b2 = { ball.x, ball.z }, l2 = { landing.x, landing.z }, r2 = { rest.x, rest.z };
    const float   shot = Vector2Distance( b2, l2 );
    float         level = 0.0f;
    float         nearLine = 1e9f;
    {
        const Vector2 lo = t.gridMin(), hi = t.gridMax();
        const Vector2 bmin = Vector2Min( b2, Vector2Min( l2, r2 ) ) - Vector2{ 70.0f, 70.0f };
        const Vector2 bmax = Vector2Max( b2, Vector2Max( l2, r2 ) ) + Vector2{ 70.0f, 70.0f };
        for ( float z = std::max( bmin.y, lo.y ); z < std::min( bmax.y, hi.y ); z += 3.0f )
            for ( float x = std::max( bmin.x, lo.x ); x < std::min( bmax.x, hi.x ); x += 3.0f )
                if ( wet( t, x, z, level ) )
                    nearLine = std::min( nearLine, std::min( segmentDistance( { x, z }, b2, l2 ), segmentDistance( { x, z }, l2, r2 ) ) );
    }
    h.m_near = 1.0f - smooth01( ( nearLine - 40.0f ) / 30.0f );

    // Water within reach of the landing zone, its roll and the flight's last part (a shot that comes up short): the
    // nearest wet point. The reach grows with the shot (its scatter).
    const float   reach = std::clamp( 8.0f + shot * 0.18f, 12.0f, 50.0f );
    const Vector2 flight0 = Vector2Lerp( b2, l2, 0.6f );
    float         best = 1e9f;
    Vector3       water{};
    {
        const Vector2 lo = t.gridMin(), hi = t.gridMax();
        const Vector2 bmin = Vector2Min( flight0, Vector2Min( l2, r2 ) ) - Vector2{ reach, reach };
        const Vector2 bmax = Vector2Max( flight0, Vector2Max( l2, r2 ) ) + Vector2{ reach, reach };
        for ( float z = std::max( bmin.y, lo.y ); z < std::min( bmax.y, hi.y ); z += 1.5f )
            for ( float x = std::max( bmin.x, lo.x ); x < std::min( bmax.x, hi.x ); x += 1.5f )
            {
                const Vector2 q = { x, z };
                const float   d = std::min( { Vector2Distance( q, l2 ), segmentDistance( q, l2, r2 ) + 2.0f, segmentDistance( q, flight0, l2 ) + 6.0f } );
                if ( d > reach || d >= best ) continue;
                if ( !wet( t, x, z, level ) ) continue;
                best = d;
                water = { x, level, z };
            }
    }
    if ( best > 1e8f )
    {
        g_lastVis = -1.0f;
        h.m_show = false;
        g_seen = 1.0f;
        return;
    }
    // How much of that water the camera sees: points of the pond round the nearest one, each tested for a clear line
    // of sight; a sheet seen at a very low angle counts only partly (a thin sliver is hard to read).
    int   tried = 0, seen = 0;
    float sumX = 0.0f, sumZ = 0.0f;
    for ( int ring = 0; ring < 3; ++ring )
        for ( int k = 0; k < ( ring == 0 ? 1 : 8 ); ++k )
        {
            const float   a = 6.2832f * k / 8.0f + ring * 0.4f, r = ring * 4.0f;
            const Vector2 p = { water.x + std::cos( a ) * r, water.z + std::sin( a ) * r };
            float         lv = 0.0f;
            if ( !wet( t, p.x, p.y, lv ) ) continue;
            ++tried;
            sumX += p.x, sumZ += p.y;
            if ( sees( t, camera.position, { p.x, lv + 0.05f, p.y } ) ) ++seen;
        }
    // How tall the sheet stands in the picture: from its near to its far edge along the view (a sheet under a degree
    // or so high is a thin sliver that does not read).
    float angular = 0.0f;
    {
        const Vector2 eye = { camera.position.x, camera.position.z };
        const Vector2 dir = Vector2Normalize( Vector2{ water.x, water.z } - eye );
        Vector2       nearP = { water.x, water.z }, farP = nearP;
        float         lv = 0.0f;
        for ( int k = 0; k < 80 && wet( t, nearP.x - dir.x * 0.75f, nearP.y - dir.y * 0.75f, lv ); ++k ) nearP = nearP - dir * 0.75f;
        for ( int k = 0; k < 80 && wet( t, farP.x + dir.x * 0.75f, farP.y + dir.y * 0.75f, lv ); ++k ) farP = farP + dir * 0.75f;
        const float hgt = camera.position.y - water.y;
        auto        elev = [&]( Vector2 p ) { return std::atan2( hgt, std::max( Vector2Distance( p, eye ), 0.1f ) ) * RadToDeg; };
        angular = elev( nearP ) - elev( farP );
    }
    const float sliver = smooth01( ( angular - 0.5f ) / 1.5f );
    const float vis = tried > 0 ? static_cast<float>( seen ) / tried * sliver : 0.0f;
    g_lastVis = vis;
    settle( vis );
    if ( tried > 0 ) water.x = lerpf( water.x, sumX / tried, 0.4f ), water.z = lerpf( water.z, sumZ / tried, 0.4f );
    h.m_water = water;
}

const WaterHintS &waterHint()
{
    return g_hint;
}

}   // namespace evergreen
