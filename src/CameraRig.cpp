/**
 * @file CameraRig.cpp
 * @brief The cameras.
 * @author Rene Weller
 */
#include "CameraRig.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/**
 * @brief How deep a point lies in the trees.
 * @param[in] terrain  the hole
 * @param[in] p        the point
 * @return the height it must rise to be over the crowns that hold it (0: in the clear)
 */
float inTrees( const Terrain &terrain, Vector3 p )
{
    static thread_local std::vector<int> near;
    terrain.treesNear( p.x, p.z, 22.0f, near );
    float top = 0.0f;
    for ( int i : near )
    {
        // The drawn crown reaches further than the physical one (Scenery's blobs): about 1.7 times its radius.
        const TreeS &t = terrain.trees()[i];
        const float  d = Vector2Distance( { p.x, p.z }, { t.m_pos.x, t.m_pos.z } );
        if ( d < t.m_crown * 1.7f + 1.5f && p.y < t.m_pos.y + t.m_height + 1.5f ) top = std::max( top, t.m_pos.y + t.m_height + 2.0f );
    }
    return top;
}

}   // namespace

void CameraRig::update( CamModeE mode, const CamInputS &in, const Terrain &terrain, float dt )
{
    if ( mode != m_mode && ( mode == CamModeE::FLYOVER || mode == CamModeE::CLOSEUP || mode == CamModeE::TITLE ||
                             m_mode == CamModeE::FLYOVER || m_mode == CamModeE::TITLE ) )
        m_snap = true;
    m_mode = mode;
    const Vector3 up = { 0, 1, 0 };
    Vector3       pos{}, target{};
    float         fov = 50.0f, rate = 4.0f;
    switch ( mode )
    {
    case CamModeE::AIM:
    {
        const float ahead = clampf( Vector3Distance( in.m_focus, in.m_ball ), 30.0f, 140.0f );
        pos = in.m_ball - in.m_aimDir * 6.5f + up * 2.4f;
        target = in.m_ball + in.m_aimDir * ( ahead * 0.55f ) + up * ( 0.5f - ahead * 0.02f );
        fov = 48.0f;
        rate = 6.0f;
        break;
    }
    case CamModeE::PUTT:
    {
        const float d = Vector3Distance( in.m_focus, in.m_ball );
        pos = in.m_ball - in.m_aimDir * ( 2.6f + d * 0.25f ) + up * ( 1.1f + d * 0.12f );
        target = Vector3Lerp( in.m_ball, in.m_focus, 0.6f );
        fov = 46.0f;
        rate = 5.0f;
        break;
    }
    case CamModeE::FLIGHT:
    {
        Vector3 h = { in.m_ballVel.x, 0.0f, in.m_ballVel.z };
        h = Vector3Length( h ) > 0.5f ? Vector3Normalize( h ) : in.m_aimDir;
        pos = in.m_ball - h * 13.0f + up * 3.5f;
        target = in.m_ball + h * 6.0f;
        fov = 52.0f;
        rate = 3.5f;
        break;
    }
    case CamModeE::LANDING:
    {
        // Off to the side of the landing and a little beyond it, looking at the ball.
        // The side with fewer trees in the way.
        const Vector3 side = Vector3CrossProduct( in.m_aimDir, up );
        pos = in.m_landing + in.m_aimDir * 18.0f + side * 16.0f + up * 5.0f;
        const Vector3 other = in.m_landing + in.m_aimDir * 18.0f - side * 16.0f + up * 5.0f;
        if ( inTrees( terrain, pos ) > 0.0f && inTrees( terrain, other ) <= 0.0f ) pos = other;
        target = in.m_ball;
        fov = 44.0f;
        rate = 2.5f;
        break;
    }
    case CamModeE::FLYOVER:
    {
        const std::vector<CentreS> &line = terrain.centreLine();
        const float len = line.empty() ? 0.0f : line.back().m_along;
        const float t = smooth01( in.m_flyover );
        const float s = len * ( 0.05f + 0.95f * t );
        const Vector2 p = terrain.centreAt( s - 40.0f ), q = terrain.centreAt( s + 30.0f );
        pos = { p.x, terrain.heightAt( p.x, p.y ) + 34.0f - 16.0f * t, p.y };
        target = { q.x, terrain.heightAt( q.x, q.y ), q.y };
        if ( t > 0.85f ) target = Vector3Lerp( target, terrain.pin(), ( t - 0.85f ) / 0.15f );
        fov = 52.0f;
        rate = 3.0f;
        break;
    }
    case CamModeE::CLOSEUP:
    {
        const float   a = in.m_golferYaw + in.m_closeAngle * DegToRad;
        // From behind (0) the camera stands at the golfer's back (-z of the model), face-on (90) at the ball's side.
        const Vector3 dir = { -std::sin( a ), 0.0f, -std::cos( a ) };
        pos = in.m_golfer + dir * in.m_closeDist + up * ( in.m_closeHeight + 0.3f );
        target = in.m_golfer + up * in.m_closeHeight;
        fov = 45.0f;
        rate = 8.0f;
        break;
    }
    case CamModeE::FREE:
        pos = in.m_freePos;
        target = in.m_freeTarget;
        fov = 42.0f;
        rate = 6.0f;
        break;
    case CamModeE::TITLE:
    {
        // In front of the green, high over the approach, drifting gently from side to side.
        const Vector3 pin = terrain.pin(), tee = terrain.tee();
        Vector3       back = { tee.x - pin.x, 0.0f, tee.z - pin.z };
        back = Vector3Normalize( back );
        const Vector3 side = Vector3CrossProduct( back, up );
        pos = pin + back * 55.0f + side * ( std::sin( in.m_time * 0.08f ) * 14.0f ) + up * 16.0f;
        target = pin + back * 8.0f + up * 1.0f;
        fov = 48.0f;
        rate = 2.0f;
        break;
    }
    }
    // Never inside a tree's crown (over it instead), never under the ground.
    if ( mode == CamModeE::FLIGHT || mode == CamModeE::LANDING || mode == CamModeE::AIM || mode == CamModeE::FLYOVER )
        pos.y = std::max( pos.y, inTrees( terrain, pos ) );
    const float ground = terrain.heightAt( pos.x, pos.z );
    const float water = terrain.waterLevelAt( pos.x, pos.z );
    pos.y = std::max( pos.y, std::max( ground, water ) + ( mode == CamModeE::FREE ? 0.08f : mode == CamModeE::PUTT || mode == CamModeE::CLOSEUP ? 0.5f : 1.2f ) );
    if ( m_snap )
    {
        m_pos = pos;
        m_target = target;
        m_fov = fov;
        m_snap = false;
    }
    else
    {
        m_pos = approach3( m_pos, pos, rate, dt );
        m_target = approach3( m_target, target, rate * 1.5f, dt );
        // The smoothed path may cut through a crown on its way: lift it over.
        if ( mode == CamModeE::FLIGHT || mode == CamModeE::LANDING || mode == CamModeE::AIM || mode == CamModeE::FLYOVER )
            m_pos.y = std::max( m_pos.y, inTrees( terrain, m_pos ) );
        m_fov = approach( m_fov, fov, 3.0f, dt );
    }
    m_cam.position = m_pos;
    m_cam.target = m_target;
    m_cam.up = up;
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

}   // namespace evergreen
