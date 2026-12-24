/**
 * @file Sim_Camera.cpp
 * @brief The cameras' suite (CameraRig.h): from balls in the rough and between the trees on every course the aiming
 *        camera has the golfer from the shoes to the hat and the ball in the picture, near and not from over a tree; the
 *        fixed cameras see the landing and the roll, and go up or elsewhere when something comes before the ball; the
 *        green's never looks down on ball and hole steeply and has both in the picture.
 * @author Rene Weller
 */
#include "CameraRig.h"
#include "Course.h"
#include "MathUtil.h"
#include "Sim.h"
#include "Terrain.h"

#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace evergreen
{

namespace
{

/** @return where a point lies in a camera's picture (-1 .. 1 both ways on 16:9; 9: behind it) */
Vector2 inPicture( const Camera3D &cam, Vector3 p )
{
    const Vector3 f = Vector3Normalize( cam.target - cam.position ), r = Vector3Normalize( Vector3CrossProduct( f, cam.up ) );
    const Vector3 u = Vector3CrossProduct( r, f ), d = p - cam.position;
    const float   z = Vector3DotProduct( d, f ), t = std::tan( cam.fovy * 0.5f * DegToRad );
    if ( z < 0.1f ) return { 9.0f, 9.0f };
    return { Vector3DotProduct( d, r ) / ( z * t * 16.0f / 9.0f ), Vector3DotProduct( d, u ) / ( z * t ) };
}

/** @brief What the suite counted. */
struct CountS
{
    int m_aims = 0, m_outside = 0, m_high = 0, m_hidden = 0;   ///< the aiming camera
    int m_fixed = 0, m_blind = 0;                              ///< the fixed cameras: rolls looked at, the ball hidden at the end
    int m_greens = 0, m_greenBlind = 0, m_lost = 0;            ///< the green's camera: rolls, the ball hidden at the end, ball or hole out of the picture
    float m_steepest = 0.0f;                                   ///< ... and the most it looked down (deg)
};

/** @brief The aiming camera at one ball. */
void aimAt( const Terrain &t, Vector3 ball, CountS &sum )
{
    CamInputS in;
    in.m_ball = in.m_origin = ball;
    in.m_pin = in.m_focus = t.pin();
    in.m_aimDir = Vector3Normalize( Vector3{ t.pin().x - ball.x, 0.0f, t.pin().z - ball.z } );
    CameraRig rig;
    rig.update( CamModeE::AIM, in, t, 1.0f / 60.0f );
    const Camera3D &cam = rig.camera();
    const Vector3   right = Vector3CrossProduct( in.m_aimDir, { 0.0f, 1.0f, 0.0f } );
    Vector3         feet = ball - right * 0.8f;
    feet.y = t.heightAt( feet.x, feet.z );
    ++sum.m_aims;
    bool in3 = true;
    for ( const Vector3 &p : { ball, feet, Vector3{ feet.x, feet.y + 1.6f, feet.z } } )
    {
        const Vector2 at = inPicture( cam, p );
        in3 = in3 && std::fabs( at.x ) < 0.97f && std::fabs( at.y ) < 0.97f;
    }
    sum.m_outside += !in3;
    sum.m_high += cam.position.y - ball.y > 8.5f;
    sum.m_hidden += !CameraRig::sees( t, cam.position, ball + Vector3{ 0.0f, 0.1f, 0.0f } );
}

/** @brief A fixed camera while a ball rolls from its landing to its rest. */
void rollAt( const Terrain &t, CamModeE mode, Vector3 land, Vector3 rest, CountS &sum )
{
    CamInputS in;
    in.m_origin = t.tee();
    in.m_pin = t.pin();
    in.m_landing = land;
    in.m_rest = rest;
    in.m_cut = 1;
    CameraRig       rig;
    constexpr float dt = 1.0f / 30.0f;
    for ( float s = 0.0f; s < 4.0f; s += dt )
    {
        const float k = std::min( s / 2.5f, 1.0f );
        in.m_ball = Vector3Lerp( land, rest, k );
        in.m_ball.y = t.heightAt( in.m_ball.x, in.m_ball.z ) + 0.03f;
        in.m_ballVel = k < 1.0f ? ( rest - land ) * 0.4f : Vector3{};
        rig.update( mode, in, t, dt );
    }
    ++sum.m_fixed;
    sum.m_blind += !CameraRig::sees( t, rig.camera().position, in.m_ball + Vector3{ 0.0f, 0.12f, 0.0f } );
}

/** @brief The green's camera while a ball comes down by the green and rolls on: how steeply it looks down, what it has in the picture. */
void greenAt( const Terrain &t, Vector3 from, Vector3 land, Vector3 rest, CountS &sum )
{
    CamInputS in;
    in.m_origin = from;
    in.m_pin = t.pin();
    in.m_landing = land;
    in.m_rest = rest;
    in.m_cut = 1;
    CameraRig       rig;
    constexpr float dt = 1.0f / 30.0f;
    bool            lost = false;
    for ( float s = 0.0f; s < 3.0f; s += dt )
    {
        const float k = std::min( s / 2.0f, 1.0f );
        in.m_ball = Vector3Lerp( land, rest, k );
        in.m_ball.y = t.heightAt( in.m_ball.x, in.m_ball.z ) + 0.03f;
        in.m_ballVel = k < 1.0f ? ( rest - land ) * 0.5f : Vector3{};
        rig.update( CamModeE::GREENSIDE, in, t, dt );
        const Camera3D &cam = rig.camera();
        const Vector3   f = Vector3Normalize( cam.target - cam.position );
        sum.m_steepest = std::max( sum.m_steepest, -std::asin( std::clamp( f.y, -1.0f, 1.0f ) ) * RadToDeg );
        for ( const Vector3 &p : { in.m_ball, in.m_pin } )
        {
            const Vector2 at = inPicture( cam, p );
            lost = lost || std::fabs( at.x ) > 1.0f || std::fabs( at.y ) > 1.0f;
        }
    }
    ++sum.m_greens;
    sum.m_lost += lost;
    sum.m_greenBlind += !CameraRig::sees( t, rig.camera().position, in.m_ball + Vector3{ 0.0f, 0.12f, 0.0f } );
}

/** @brief The suite. */
void cameraSuite( SimLog &log, unsigned )
{
    static thread_local std::vector<int> near;
    for ( int c = 0; c < courseCount(); ++c )
    {
        const CourseSpecS &course_ = course( c );
        CountS         sum;
        for ( size_t h = static_cast<size_t>( c % 3 ); h < course_.m_holes.size(); h += 3 )
        {
            Terrain t;
            t.build( course_.m_holes[h] );
            const float len = t.centreLine().back().m_along;
            for ( float f : { 0.3f, 0.5f, 0.7f, 0.85f } )
                for ( float side : { -1.0f, 1.0f } )
                    for ( float off : { 3.0f, 8.0f, 14.0f } )
                    {
                        const Vector2 a = t.centreAt( f * len ), b = t.centreAt( std::min( f * len + 2.0f, len ) );
                        const Vector2 dir = Vector2Normalize( b - a );
                        Vector2       p = a;
                        for ( int k = 0; k < 60 && t.fairwayEdgeAt( p.x, p.y ) < off; ++k ) p = p + Vector2{ dir.y, -dir.x } * side;
                        const SurfaceE lie = t.surfaceAt( p.x, p.y );
                        if ( lie == SurfaceE::WATER || lie == SurfaceE::OB || lie == SurfaceE::BUNKER || t.waterLevelAt( p.x, p.y ) > t.heightAt( p.x, p.y ) ) continue;
                        t.treesNear( p.x, p.y, 3.0f, near );
                        if ( std::any_of( near.begin(), near.end(), [&]( int i ) { return Vector2Distance( p, { t.trees()[i].m_pos.x, t.trees()[i].m_pos.z } ) < t.trees()[i].m_trunk + 1.0f; } ) ) continue;
                        const Vector3 ball = { p.x, t.heightAt( p.x, p.y ) + 0.03f, p.y };
                        aimAt( t, ball, sum );
                        const Vector3 land = { a.x, t.heightAt( a.x, a.y ), a.y };
                        if ( len > 230.0f ) rollAt( t, f < 0.8f ? CamModeE::LANDING : CamModeE::GREENSIDE, land, ball, sum );
                    }
            // Balls that come down round the green and roll towards the hole, past it or off into what stands there.
            const Vector2 pin = { t.pin().x, t.pin().z }, start = t.centreAt( std::max( 0.0f, len - 110.0f ) );
            const Vector3 from = { start.x, t.heightAt( start.x, start.y ), start.y };
            for ( int a = 0; a < 10; ++a )
                for ( const Vector2 way : { Vector2{ 9.0f, 3.0f }, Vector2{ 17.0f, 11.0f }, Vector2{ 15.0f, 24.0f } } )
                {
                    const float   w = ( static_cast<float>( a ) + 0.31f * static_cast<float>( h % 3 ) ) * 36.0f * DegToRad;
                    const Vector2 d = { std::cos( w ), std::sin( w ) }, l = pin + d * way.x, r = pin + d * way.y;
                    if ( t.waterLevelAt( l.x, l.y ) > t.heightAt( l.x, l.y ) || t.waterLevelAt( r.x, r.y ) > t.heightAt( r.x, r.y ) ) continue;
                    greenAt( t, from, { l.x, t.heightAt( l.x, l.y ), l.y }, { r.x, t.heightAt( r.x, r.y ) + 0.03f, r.y }, sum );
                }
        }
        const char *name = course_.m_nameDe.c_str();
        log.check( sum.m_aims > 40 && sum.m_outside == 0, "%s: ball and golfer in the aiming picture from %d places in the rough (%d not)", name, sum.m_aims, sum.m_outside );
        log.check( sum.m_high * 50 <= sum.m_aims, "%s: the aiming camera stays by the golfer, not over the trees (%d)", name, sum.m_high );
        log.check( sum.m_hidden * 20 <= sum.m_aims, "%s: the ball shows at address (%d of %d hidden)", name, sum.m_hidden, sum.m_aims );
        log.check( sum.m_blind * 25 <= sum.m_fixed, "%s: the fixed cameras end with the ball in sight (%d of %d hidden)", name, sum.m_blind, sum.m_fixed );
        log.check( sum.m_greens > 60 && sum.m_steepest <= 26.0f, "%s: the green's camera never looks down steeply (%.0f degrees at most in %d rolls)", name, sum.m_steepest, sum.m_greens );
        log.check( sum.m_greenBlind * 25 <= sum.m_greens, "%s: by the green the ball ends in sight (%d of %d hidden)", name, sum.m_greenBlind, sum.m_greens );
        log.check( sum.m_lost * 50 <= sum.m_greens, "%s: ball and hole are in the green's picture (%d of %d not)", name, sum.m_lost, sum.m_greens );
    }
}

const SimSuiteRegistrarS g_suite( "camera", &cameraSuite );   ///< --suite camera

}   // namespace

}   // namespace evergreen
