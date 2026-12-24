/**
 * @file Obstacles.cpp
 * @brief The ball against the solid things on a hole, and the free drop beside them (Obstacles.h).
 * @author Rene Weller
 */
#include "Obstacles.h"

#include "Ball.h"
#include "MathUtil.h"
#include "Terrain.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr float Gap = 0.002f;        ///< a ball pushed out stays this far off the skin
constexpr float CrowdReach = 4.5f;   ///< spectators this near before the ball are in its way (m)
constexpr float SweepStep = 0.06f;   ///< a fast ball's step is looked at in pieces of this (a post is 9 cm thick)

/** @brief How a kind sends the ball back: the share of the speed towards it, and what is left of all of it. */
Vector2 bounceOf( ObstacleKindE k )
{
    switch ( k )
    {
    case ObstacleKindE::SNOW: return { 0.22f, 0.5f };
    case ObstacleKindE::WOOD: return { 0.45f, 0.7f };
    case ObstacleKindE::CROWD: return { 0.10f, 0.42f };
    default: return { 0.34f, 0.62f };
    }
}

/**
 * @brief The ball against one body.
 * @param[in]  o        the body
 * @param[in]  p        the ball's centre
 * @param[in]  rolling  only sideways
 * @param[out] n        the direction out
 * @param[out] depth    how deep the ball is in it
 * @return they touch
 */
bool touches( const ObstacleS &o, Vector3 p, bool rolling, Vector3 &n, float &depth )
{
    const float c = std::cos( o.m_yaw ), s = std::sin( o.m_yaw );
    const float wx = p.x - o.m_at.x, wz = p.z - o.m_at.z;
    const float reach = o.m_round + BallRadius;
    // into the body's frame (its z along the yaw)
    const Vector3 l = { wx * c - wz * s, p.y - o.m_at.y, wx * s + wz * c };
    if ( l.y > o.m_top + reach ) return false;
    // the nearest point of the core; it reaches down into the ground, so a ball at its foot is met from the side
    const float qx = std::clamp( l.x, -o.m_halfX, o.m_halfX ), qz = std::clamp( l.z, -o.m_halfZ, o.m_halfZ );
    const float qy = std::min( l.y, o.m_top );
    Vector3     d = { l.x - qx, rolling ? 0.0f : l.y - qy, l.z - qz };
    const float len = Vector3Length( d );
    if ( len >= reach ) return false;
    if ( len > 1e-4f )
    {
        d = d * ( 1.0f / len );
        depth = reach - len;
    }
    else
    {
        // inside the core: out through the nearest side
        const float ox = o.m_halfX - std::fabs( l.x ), oz = o.m_halfZ - std::fabs( l.z );
        if ( ox < oz )
            d = { l.x < 0.0f ? -1.0f : 1.0f, 0.0f, 0.0f };
        else
            d = { 0.0f, 0.0f, l.z < 0.0f ? -1.0f : 1.0f };
        depth = reach + std::min( ox, oz );
    }
    n = { d.x * c + d.z * s, d.y, -d.x * s + d.z * c };
    return true;
}

}   // namespace

float ObstacleS::reach() const
{
    return std::hypot( m_halfX, m_halfZ ) + m_round;
}

ObstacleHitS obstacleContact( const std::vector<ObstacleS> &list, Vector3 from, Vector3 &pos, Vector3 &vel,
                              bool rolling )
{
    ObstacleHitS hit;
    const float  dx = pos.x - from.x, dz = pos.z - from.z, len = Vector3Distance( from, pos );
    const float  flat = std::hypot( dx, dz );
    bool         near = false;
    for ( const ObstacleS &o : list )
        near = near || ( std::hypot( pos.x - o.m_at.x, pos.z - o.m_at.z ) < o.reach() + BallRadius + flat &&
                         std::min( from.y, pos.y ) < o.m_at.y + o.m_top + o.m_round + BallRadius );
    if ( !near ) return hit;
    const int steps = std::clamp( static_cast<int>( std::ceil( len / SweepStep ) ), 1, 16 );
    for ( int k = 1; k <= steps && hit.m_body < 0; ++k )
    {
        Vector3 p = k == steps ? pos : Vector3Lerp( from, pos, static_cast<float>( k ) / static_cast<float>( steps ) );
        bool    met = false;
        for ( int pass = 0; pass < 4; ++pass )   // out of one may be into its neighbour
        {
            bool any = false;
            for ( size_t i = 0; i < list.size(); ++i )
            {
                Vector3 n;
                float   depth = 0.0f;
                if ( !touches( list[i], p, rolling, n, depth ) ) continue;
                any = met = true;
                p = p + n * ( depth + Gap );
                Vector3 off = n;
                if ( n.y > 0.5f )
                {
                    // On top: tilted off, away from the middle of the group (straight above it: the way it came).
                    Vector2     away = { p.x - list[i].m_group.x, p.z - list[i].m_group.y };
                    const float a = std::hypot( away.x, away.y ), v = std::hypot( vel.x, vel.z );
                    away = a > 0.03f   ? Vector2{ away.x / a, away.y / a }
                           : v > 0.05f ? Vector2{ vel.x / v, vel.z / v }
                                       : Vector2{ 1.0f, 0.0f };
                    off = Vector3Normalize( n + Vector3{ away.x, 0.0f, away.y } * 0.45f );
                }
                const float vn = Vector3DotProduct( vel, off );
                if ( vn >= 0.0f ) continue;
                if ( -vn > hit.m_speed || hit.m_body < 0 )
                    hit.m_body = static_cast<int>( i ), hit.m_speed = -vn, hit.m_normal = off;
                const Vector2 b = bounceOf( list[i].m_kind );
                if ( -vn > 0.35f )
                    vel = ( vel - off * ( ( 1.0f + b.x ) * vn ) ) * b.y;   // a knock
                else
                    vel = vel - off * vn;   // it leans on it, slides along
            }
            if ( !any ) break;
        }
        if ( !met ) continue;
        pos = p;
        if ( hit.m_body < 0 ) break;   // pushed out only, it was leaving already
    }
    return hit;
}

float obstacleDistance( const std::vector<ObstacleS> &list, float x, float z, int *body )
{
    float best = 1e9f;
    for ( size_t i = 0; i < list.size(); ++i )
    {
        const ObstacleS &o = list[i];
        const float      c = std::cos( o.m_yaw ), s = std::sin( o.m_yaw ), wx = x - o.m_at.x, wz = z - o.m_at.z;
        const float      lx = std::fabs( wx * c - wz * s ) - o.m_halfX, lz = std::fabs( wx * s + wz * c ) - o.m_halfZ;
        const float      d =
            std::hypot( std::max( lx, 0.0f ), std::max( lz, 0.0f ) ) + std::min( std::max( lx, lz ), 0.0f ) - o.m_round;
        if ( d >= best ) continue;
        best = d;
        if ( body ) *body = static_cast<int>( i );
    }
    return best;
}

bool obstacleCrowdInWay( const std::vector<ObstacleS> &list, Vector3 from, Vector3 pin )
{
    const float len = std::hypot( pin.x - from.x, pin.z - from.z );
    if ( len < 0.5f ) return false;
    const Vector2 d = { ( pin.x - from.x ) / len, ( pin.z - from.z ) / len };
    for ( const ObstacleS &o : list )
    {
        if ( o.m_kind != ObstacleKindE::CROWD || std::hypot( o.m_at.x - from.x, o.m_at.z - from.z ) > o.reach() + CrowdReach ) continue;
        const std::vector<ObstacleS> one = { o };
        for ( float k = 0.0f; k <= std::min( len, CrowdReach ); k += 0.25f )
            if ( obstacleDistance( one, from.x + d.x * k, from.z + d.y * k ) < 0.3f ) return true;
    }
    return false;
}

bool obstacleRelief( const Terrain &t, Vector3 from, Vector3 &out )
{
    const std::vector<ObstacleS> &list = t.obstacles();
    if ( list.empty() ) return false;
    const Vector3    pin = t.pin();
    const bool       people = obstacleCrowdInWay( list, from, pin );   // they stand right before the ball
    if ( !people && obstacleDistance( list, from.x, from.z ) >= ReliefAt ) return false;
    const float      had = std::hypot( from.x - pin.x, from.z - pin.z );
    std::vector<int> near;
    auto             good = [&]( float x, float z, bool strict )
    {
        const SurfaceE s = t.surfaceAt( x, z );
        if ( s == SurfaceE::WATER || s == SurfaceE::OB || s == SurfaceE::BUNKER || s == SurfaceE::PUTTING_GREEN )
            return false;
        if ( t.waterLevelAt( x, z ) != Terrain::NoWater ) return false;
        if ( obstacleDistance( list, x, z ) < ReliefTo ) return false;
        if ( std::hypot( x - pin.x, z - pin.z ) < had - 0.02f ) return false;
        if ( !strict ) return true;
        if ( obstacleCrowdInWay( list, { x, 0.0f, z }, pin ) ) return false;
        near.clear();
        t.treesNear( x, z, 1.4f, near );   // room to swing
        return near.empty() && t.normalAt( x, z ).y > 0.94f;
    };
    for ( const bool strict : { true, false } )
        for ( float r = 0.2f; r < ( people ? 10.0f : 7.0f ); r += 0.2f )
        {
            float   best = 1e9f;   // of the places round here the one that gives away least
            Vector2 at{};
            for ( int k = 0; k < 24; ++k )
            {
                const float a = 2.0f * Pi * static_cast<float>( k ) / 24.0f, x = from.x + std::sin( a ) * r,
                            z = from.z + std::cos( a ) * r;
                if ( !good( x, z, strict ) ) continue;
                const float d = std::hypot( x - pin.x, z - pin.z );
                if ( d < best ) best = d, at = { x, z };
            }
            if ( best > 1e8f ) continue;
            out = { at.x, t.heightAt( at.x, at.y ) + BallRadius, at.y };
            return true;
        }
    return false;
}

}   // namespace evergreen
