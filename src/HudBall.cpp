/**
 * @file HudBall.cpp
 * @brief The ball at address: from behind the golfer the club's head stands before it, a white iron hides it whole. So
 *        until the strike a thin bright ring lies on the ground round it, and the ball itself shines through the head.
 *        Both displays draw it, under all their panels; the swing, its pose and the ball's place stay as they are.
 * @author Rene Weller
 */
#include "BallLook.h"
#include "Ball.h"
#include "GameHud.h"
#include "HudStyle.h"
#include "MathUtil.h"
#include "Showcase.h"
#include "Terrain.h"

#include <raylib.h>
#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @brief The ring and the ball. */
void ballAtAddress( const HudContextS &h )
{
    if ( !( h.m_aiming || h.m_swinging ) || h.m_intro >= 0.0f || !h.m_hole || !h.m_terrain || h.m_photo || h.m_paused ) return;
    if ( h.m_show && h.m_show->replaying() ) return;
    const Camera3D &cam = h.m_camera;
    const Vector3   to = h.m_ball - cam.position, ahead = Vector3Normalize( cam.target - cam.position );
    const float     depth = Vector3DotProduct( to, ahead );
    if ( depth < 1.0f || depth > 40.0f || cam.fovy <= 0.0f ) return;
    const InsetS in = Ui::inset();
    const float  perMetre = static_cast<float>( GetScreenHeight() ) / ( 2.0f * std::tan( cam.fovy * 0.5f * DegToRad ) * depth );   // pixels
    auto         at = [&]( Vector3 p )
    {
        const Vector2 s = GetWorldToScreen( p, cam );
        return Vector2{ s.x - in.m_left, s.y - in.m_top };
    };
    // The ball as Game draws it: larger with the distance, on its peg on a tee.
    const float   scale = clampf( Vector3Length( to ) / 9.0f, 1.0f, 7.0f ), r = BallRadius * scale * perMetre;
    const Vector2 ball = at( h.m_ball + Vector3{ 0.0f, ( scale - 1.0f ) * BallRadius + h.m_ballLift, 0.0f } );
    const Color   main = h.m_ballColor;
    DrawCircleV( ball, r + std::max( 1.0f, hud::px( 1.4f ) ), { 20, 30, 26, 190 } );
    DrawCircleV( ball, r, { main.r, main.g, main.b, 235 } );
    DrawCircleV( { ball.x - r * 0.28f, ball.y - r * 0.32f }, r * 0.34f, { 255, 255, 255, 150 } );
    // The ring on the ground round it: a light line in a dark one, as readable on snow as on sand.
    constexpr int N = 44;
    const float   wide = std::max( hud::px( 15.0f ), r * 2.3f ) / perMetre;
    Vector2       p[N + 1];
    for ( int i = 0; i <= N; ++i )
    {
        const float a = static_cast<float>( i ) * 2.0f * Pi / static_cast<float>( N ), x = h.m_ball.x + std::cos( a ) * wide, z = h.m_ball.z + std::sin( a ) * wide;
        p[i] = at( { x, h.m_terrain->heightAt( x, z ) + 0.012f, z } );
    }
    const float seen = h.m_swinging ? 0.75f : 1.0f;
    for ( const bool light : { false, true } )
        for ( int i = 0; i < N; ++i )
        {
            const float thick = hud::px( light ? 2.0f : 4.2f );
            const Color c = hud::faded( light ? Color{ 255, 252, 236, 245 } : Color{ 20, 30, 26, 105 }, seen );
            DrawLineEx( p[i], p[i + 1], thick, c );
        }
}

const HudRegistrarS g_ball( "ball", 6, &ballAtAddress );   ///< registers it, under everything

}   // namespace

}   // namespace evergreen
