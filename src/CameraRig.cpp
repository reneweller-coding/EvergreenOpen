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

/** @return the highest crown top within a radius (0: none) */
float treeTops( const Terrain &terrain, Vector2 p, float radius )
{
    static thread_local std::vector<int> near;
    terrain.treesNear( p.x, p.y, radius + 8.0f, near );
    float top = 0.0f;
    for ( int i : near )
    {
        const TreeS &t = terrain.trees()[i];
        if ( Vector2Distance( p, { t.m_pos.x, t.m_pos.z } ) < radius + t.m_crown * 1.7f ) top = std::max( top, t.m_pos.y + t.m_height );
    }
    return top;
}

/** @return a horizontal unit vector (fallback if too short) */
Vector3 flat( Vector3 v, Vector3 fallback )
{
    v.y = 0.0f;
    const float l = Vector3Length( v );
    return l > 1e-3f ? v / l : fallback;
}

/** @return v turned about y by a (rad) */
Vector3 turnY( Vector3 v, float a )
{
    const float c = std::cos( a ), s = std::sin( a );
    return { v.x * c + v.z * s, v.y, -v.x * s + v.z * c };
}

/** @return a Catmull-Rom point between p1 and p2 */
Vector2 catmull( Vector2 p0, Vector2 p1, Vector2 p2, Vector2 p3, float t )
{
    const float t2 = t * t, t3 = t2 * t;
    return ( p1 * 2.0f + ( p2 - p0 ) * t + ( p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3 ) * t2 + ( p1 * 3.0f - p0 - p2 * 3.0f + p3 ) * t3 ) * 0.5f;
}

/** @return the field of view (deg) that shows about `half` metres either side of a point `dist` away */
float framing( float half, float dist, float lo, float hi )
{
    return clampf( 2.0f * std::atan2( half, std::max( dist, 0.1f ) ) * RadToDeg, lo, hi );
}

}   // namespace

float CameraRig::flyoverTime( const Terrain &terrain )
{
    const float len = terrain.centreLine().empty() ? 0.0f : terrain.centreLine().back().m_along;
    return clampf( 4.4f + len / 300.0f, 4.5f, 6.0f );
}

bool CameraRig::clearView( const Terrain &terrain, Vector3 a, Vector3 b, float margin )
{
    const float len = Vector3Distance( a, b );
    const int   n = std::max( 2, static_cast<int>( len / 2.5f ) );
    static thread_local std::vector<int> near;
    for ( int k = 1; k < n; ++k )
    {
        const Vector3 p = Vector3Lerp( a, b, static_cast<float>( k ) / n );
        if ( p.y < terrain.heightAt( p.x, p.z ) + margin ) return false;
        terrain.treesNear( p.x, p.z, 14.0f, near );
        for ( int i : near )
        {
            // The crown as a squashed ball round two thirds of the tree's height, a little larger than drawn.
            const TreeS  &t = terrain.trees()[i];
            const Vector3 c = { t.m_pos.x, t.m_pos.y + t.m_height * ( t.m_conifer ? 0.5f : 0.64f ), t.m_pos.z };
            const float   r = t.m_crown * 1.5f + margin;
            const float   ry = t.m_height * ( t.m_conifer ? 0.55f : 0.42f ) + margin;
            const float   dx = ( p.x - c.x ) / r, dy = ( p.y - c.y ) / ry, dz = ( p.z - c.z ) / r;
            if ( dx * dx + dy * dy + dz * dz < 1.0f ) return false;
        }
    }
    return true;
}

void CameraRig::buildFlyover( const Terrain &terrain )
{
    m_path.clear();
    m_pathAlong.clear();
    m_pathFor = &terrain;
    m_pathPin = terrain.pin();
    const std::vector<CentreS> &line = terrain.centreLine();
    const float   len = line.empty() ? 0.0f : line.back().m_along;
    const Vector3 pin = terrain.pin(), tee = terrain.tee();
    const Vector2 pin2 = { pin.x, pin.z }, tee2 = { tee.x, tee.z };
    Vector2       dEnd = Vector2Normalize( terrain.centreAt( len ) - terrain.centreAt( std::max( 0.0f, len - 25.0f ) ) );
    if ( Vector2Length( dEnd ) < 0.5f ) dEnd = Vector2Normalize( pin2 - tee2 );
    Vector2 dStart = Vector2Normalize( terrain.centreAt( std::min( len, 25.0f ) ) - terrain.centreAt( 0.0f ) );
    if ( Vector2Length( dStart ) < 0.5f ) dStart = dEnd;
    // A little to one side of the centre line, so the camera never looks straight down at what it looks at.
    const Vector2 sideEnd = { dEnd.y, -dEnd.x }, sideStart = { dStart.y, -dStart.x };
    const float   lat = ( terrain.hole().m_seed % 2 ) ? 9.0f : -9.0f;

    // The coarse path: behind the green, over the pin, back along the fairway, over the tee and on behind it.
    std::vector<Vector2> key;
    std::vector<float>   lift;   // the height wanted over the ground there
    {
        // The start: behind the green, where nothing stands between the camera and the flag.
        Vector2 best = pin2 + dEnd * 42.0f + sideEnd * ( lat * 1.6f );
        float   bestScore = -1e9f;
        for ( float ang : { 0.0f, 20.0f, -20.0f, 40.0f, -40.0f, 60.0f, -60.0f } )
            for ( float r : { 40.0f, 30.0f, 52.0f } )
            {
                const float   a = ( ang + ( lat > 0 ? 8.0f : -8.0f ) ) * DegToRad;
                const Vector2 d = { dEnd.x * std::cos( a ) - dEnd.y * std::sin( a ), dEnd.x * std::sin( a ) + dEnd.y * std::cos( a ) };
                const Vector2 q = pin2 + d * r;
                const float   g = std::max( terrain.heightAt( q.x, q.y ), terrain.waterLevelAt( q.x, q.y ) );
                const Vector3 cam = { q.x, g + 11.0f, q.y };
                const float   tops = treeTops( terrain, q, 10.0f );
                float         score = -std::fabs( ang ) * 0.05f - std::fabs( r - 40.0f ) * 0.05f;
                if ( tops > cam.y - 3.0f ) score -= 20.0f;
                if ( !clearView( terrain, cam, pin + Vector3{ 0, 1.0f, 0 }, 0.5f ) ) score -= 10.0f;
                if ( score > bestScore ) bestScore = score, best = q;
            }
        key.push_back( best ), lift.push_back( 11.0f );
    }
    key.push_back( pin2 + dEnd * 12.0f + sideEnd * lat ), lift.push_back( 14.0f );
    const float step = std::max( 18.0f, len / 10.0f );
    for ( float s = len - step * 0.8f; s > step * 0.5f; s -= step )
    {
        const Vector2 c = terrain.centreAt( s );
        const Vector2 a = Vector2Normalize( terrain.centreAt( std::min( len, s + 5.0f ) ) - terrain.centreAt( std::max( 0.0f, s - 5.0f ) ) );
        key.push_back( c + Vector2{ a.y, -a.x } * lat ), lift.push_back( 20.0f );
    }
    key.push_back( tee2 + dStart * 8.0f + sideStart * ( lat * 0.6f ) ), lift.push_back( 15.0f );
    key.push_back( tee2 - dStart * 26.0f + sideStart * ( lat * 0.4f ) ), lift.push_back( 9.0f );

    // Heights: over the ground and the crowns near the path, then evened out (no hopping over each tree).
    const size_t n = key.size();
    std::vector<float> h( n );
    for ( size_t i = 0; i < n; ++i )
    {
        const float g = std::max( terrain.heightAt( key[i].x, key[i].y ), terrain.waterLevelAt( key[i].x, key[i].y ) );
        h[i] = std::max( g + lift[i], treeTops( terrain, key[i], 12.0f ) + 5.0f );
    }
    std::vector<float> hs = h;
    for ( size_t i = 0; i < n; ++i )
        for ( size_t j = ( i > 0 ? i - 1 : 0 ); j < std::min( n, i + 2 ); ++j ) hs[i] = std::max( hs[i], h[j] - 3.0f );
    // Dense points along a Catmull-Rom spline, each high enough over what lies under it.
    Vector3 prev{};
    for ( size_t i = 0; i + 1 < n; ++i )
    {
        const Vector2 p0 = key[i > 0 ? i - 1 : 0], p1 = key[i], p2 = key[i + 1], p3 = key[std::min( n - 1, i + 2 )];
        const int     sub = std::max( 2, static_cast<int>( Vector2Distance( p1, p2 ) / 3.0f ) );
        for ( int k = 0; k < sub; ++k )
        {
            const float   t = static_cast<float>( k ) / sub;
            const Vector2 q = catmull( p0, p1, p2, p3, t );
            float         y = lerpf( hs[i], hs[i + 1], smooth01( t ) );
            y = std::max( y, terrain.heightAt( q.x, q.y ) + 6.0f );
            y = std::max( y, inTrees( terrain, { q.x, y, q.y } ) + 2.0f );
            const Vector3 p = { q.x, y, q.y };
            m_pathAlong.push_back( m_path.empty() ? 0.0f : m_pathAlong.back() + Vector3Distance( prev, p ) );
            m_path.push_back( p );
            prev = p;
        }
    }
    const Vector2 last = key.back();
    const Vector3 lp = { last.x, std::max( hs.back(), terrain.heightAt( last.x, last.y ) + 6.0f ), last.y };
    m_pathAlong.push_back( m_path.empty() ? 0.0f : m_pathAlong.back() + Vector3Distance( prev, lp ) );
    m_path.push_back( lp );
    // Where the path passes the tee: the camera looks at the tee from there on (it turns round over it).
    m_teeAlong = m_pathAlong.back();
    float best = 1e9f;
    for ( size_t i = 0; i < m_path.size(); ++i )
    {
        const float d = Vector2Distance( { m_path[i].x, m_path[i].z }, tee2 );
        if ( d < best ) best = d, m_teeAlong = m_pathAlong[i];
    }
}

Vector3 CameraRig::pathAt( float along ) const
{
    if ( m_path.empty() ) return {};
    if ( along <= 0.0f ) return m_path.front();
    if ( along >= m_pathAlong.back() ) return m_path.back();
    const size_t i = static_cast<size_t>( std::upper_bound( m_pathAlong.begin(), m_pathAlong.end(), along ) - m_pathAlong.begin() );
    const float  a0 = m_pathAlong[i - 1], a1 = m_pathAlong[i];
    return Vector3Lerp( m_path[i - 1], m_path[i], ( along - a0 ) / std::max( a1 - a0, 1e-4f ) );
}

void CameraRig::chooseFixed( CamModeE mode, const CamInputS &in, const Terrain &terrain )
{
    const Vector3 up = { 0, 1, 0 };
    const Vector2 lo = terrain.gridMin(), hi = terrain.gridMax();
    auto inside = [&]( Vector3 p ) { return p.x > lo.x + 4.0f && p.x < hi.x - 4.0f && p.z > lo.y + 4.0f && p.z < hi.y - 4.0f; };
    auto ground = [&]( Vector3 p ) { return std::max( terrain.heightAt( p.x, p.z ), terrain.waterLevelAt( p.x, p.z ) ); };
    const float first = in.m_side ? -1.0f : 1.0f;
    m_fixedValid = true;
    if ( mode == CamModeE::LANDING )
    {
        // Beyond the landing, turned off the line, looking back at the ball coming in.
        const Vector3 back = flat( in.m_origin - in.m_landing, { 0, 0, -1 } );
        const Vector3 incoming = in.m_landing + back * 35.0f + up * 14.0f;
        const Vector3 land = in.m_landing + up * 0.6f;
        for ( float dist : { 32.0f, 44.0f, 24.0f } )
            for ( float ang : { 35.0f, 55.0f, 20.0f, 75.0f } )
                for ( float sg : { first, -first } )
                {
                    Vector3 p = in.m_landing + turnY( back * -1.0f, sg * ang * DegToRad ) * dist;
                    p.y = ground( p ) + 3.2f + dist * 0.05f;
                    if ( !inside( p ) || inTrees( terrain, p ) > 0.0f ) continue;
                    if ( clearView( terrain, p, land ) && clearView( terrain, p, incoming ) )
                    {
                        m_fixed = p;
                        return;
                    }
                }
        m_fixed = in.m_landing - back * 26.0f + up * 20.0f;   // over it all
        m_fixed.y = std::max( m_fixed.y, inTrees( terrain, m_fixed ) + 2.0f );
        return;
    }
    // GREENSIDE: low by the green, off to the side of the line the ball comes in on.
    const Vector3 back = flat( in.m_origin - in.m_pin, { 0, 0, -1 } );
    const Vector3 pin = in.m_pin + up * 0.4f, land = in.m_landing + up * 0.4f;
    for ( float r : { 17.0f, 22.0f, 13.0f } )
        for ( float ang : { 65.0f, 45.0f, 90.0f, 115.0f } )
            for ( float sg : { first, -first } )
            {
                Vector3 p = in.m_pin + turnY( back, sg * ang * DegToRad ) * r;
                p.y = ground( p ) + 1.5f;
                if ( !inside( p ) || inTrees( terrain, p ) > 0.0f || terrain.waterLevelAt( p.x, p.z ) > terrain.heightAt( p.x, p.z ) ||
                     terrain.surfaceAt( p.x, p.z ) == SurfaceE::BUNKER || terrain.heightAt( p.x, p.z ) < in.m_pin.y - 1.5f )
                    continue;
                if ( clearView( terrain, p, pin, 0.15f ) && clearView( terrain, p, land, 0.15f ) )
                {
                    m_fixed = p;
                    return;
                }
            }
    m_fixed = in.m_pin + turnY( back, first * 50.0f * DegToRad ) * 18.0f;
    m_fixed.y = ground( m_fixed ) + 7.0f;
    m_fixed.y = std::max( m_fixed.y, inTrees( terrain, m_fixed ) + 1.0f );
}

void CameraRig::update( CamModeE mode, const CamInputS &in, const Terrain &terrain, float dt )
{
    if ( mode != m_mode && ( mode == CamModeE::FLYOVER || mode == CamModeE::CLOSEUP || mode == CamModeE::TITLE ||
                             m_mode == CamModeE::FLYOVER || m_mode == CamModeE::TITLE ) )
        m_snap = true;
    const bool cut = in.m_cut != m_cut;
    if ( cut ) m_snap = true;
    m_cut = in.m_cut;
    if ( ( mode == CamModeE::LANDING || mode == CamModeE::GREENSIDE ) && ( mode != m_mode || cut || !m_fixedValid ) )
        chooseFixed( mode, in, terrain );
    if ( mode != CamModeE::LANDING && mode != CamModeE::GREENSIDE ) m_fixedValid = false;
    m_mode = mode;
    const Vector3 up = { 0, 1, 0 };
    Vector3       pos{}, target{};
    float         fov = 50.0f, rate = 4.0f;
    bool          exact = false;   // no smoothing (the path is smooth already)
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
        if ( !in.m_rolling )
        {
            // Low behind the ball, the line to the cup ahead.
            pos = in.m_ball - in.m_aimDir * ( 2.2f + d * 0.22f ) + up * ( 0.7f + d * 0.09f );
            target = Vector3Lerp( in.m_ball, in.m_focus, 0.55f );
            fov = 46.0f;
            rate = 5.0f;
            break;
        }
        // The putt rolls: the camera follows low behind it, rises as it nears the cup and stops a step short of it.
        const Vector3 line = flat( in.m_pin - in.m_origin, in.m_aimDir );
        const float   toCup = Vector2Distance( { in.m_ball.x, in.m_ball.z }, { in.m_pin.x, in.m_pin.z } );
        const float   near = 1.0f - clampf( ( toCup - 0.8f ) / 2.6f, 0.0f, 1.0f );
        // It starts where the aiming camera stood and only moves once the ball is well ahead (away from the putter).
        const float   d0 = Vector3Distance( in.m_pin, in.m_origin );
        const float   back = 2.2f + d0 * 0.22f;
        const float   pinAlong = Vector3DotProduct( in.m_pin - in.m_origin, line );
        const float   along = std::min( std::max( -back, Vector3DotProduct( in.m_ball - in.m_origin, line ) - back - 1.2f ), pinAlong - 3.2f );
        pos = in.m_origin + line * std::max( along, -back ) + up * lerpf( 0.7f + d0 * 0.09f, 1.35f, near );
        // Off to the side away from the golfer, and over the golfer's head when passing close.
        const Vector3 side = Vector3CrossProduct( line, up );
        const float   away = Vector3DotProduct( in.m_golfer - in.m_origin, side ) > 0.0f ? -1.0f : 1.0f;
        pos = pos + side * ( away * 1.6f * clampf( ( along + back ) / 1.5f, 0.0f, 1.0f ) );
        const float nearGolfer = Vector2Distance( { pos.x, pos.z }, { in.m_golfer.x, in.m_golfer.z } );
        pos.y += terrain.heightAt( pos.x, pos.z ) - in.m_origin.y;
        if ( nearGolfer < 3.0f ) pos.y = std::max( pos.y, in.m_golfer.y + 2.3f );
        target = Vector3Lerp( in.m_ball, in.m_pin, 0.35f + 0.4f * near );
        fov = 44.0f;
        rate = 3.5f;
        break;
    }
    case CamModeE::FLIGHT:
    {
        Vector3 h = flat( in.m_ballVel, in.m_aimDir );
        if ( Vector3Length( Vector3{ in.m_ballVel.x, 0.0f, in.m_ballVel.z } ) < 0.5f ) h = in.m_aimDir;
        pos = in.m_ball - h * 12.0f + up * 3.2f;
        // The ball and, beyond it, the ground it will come down on: never only sky.
        target = in.m_ball + h * 6.0f;
        if ( Vector3Length( in.m_landing - in.m_origin ) > 1.0f )
        {
            const float high = clampf( ( in.m_ball.y - terrain.heightAt( in.m_ball.x, in.m_ball.z ) ) / 25.0f, 0.0f, 1.0f );
            target = Vector3Lerp( target, in.m_landing, 0.12f + 0.25f * high );
        }
        fov = 54.0f;
        rate = 3.5f;
        break;
    }
    case CamModeE::LANDING:
    case CamModeE::GREENSIDE:
    {
        // A fixed camera: turns to keep the ball in the middle and zooms so it never gets lost far away.
        pos = m_fixed;
        const bool    green = mode == CamModeE::GREENSIDE;
        const Vector3 aim = green ? Vector3Lerp( in.m_ball, in.m_pin, clampf( 1.0f - Vector3Distance( in.m_ball, in.m_pin ) / 30.0f, 0.0f, 0.35f ) ) : in.m_ball;
        const float   dist = Vector3Distance( pos, aim );
        fov = green ? framing( 9.0f, dist, 14.0f, 48.0f ) : framing( 16.0f, dist, 16.0f, 50.0f );
        target = aim;
        // A ball high in the air far away: the view stays on the ground it comes down to, wide enough to hold the
        // ball too (never only sky).
        const Vector3 ground = ( green ? in.m_pin : in.m_landing ) + up * 1.0f;
        const Vector3 toBall = Vector3Normalize( in.m_ball - pos ), toGround = Vector3Normalize( ground - pos );
        const float   apart = std::acos( clampf( Vector3DotProduct( toBall, toGround ), -1.0f, 1.0f ) ) * RadToDeg;
        const float   hgt = in.m_ball.y - terrain.heightAt( in.m_ball.x, in.m_ball.z );
        if ( hgt > 4.0f && toBall.y > 0.08f )
        {
            const float k = clampf( ( hgt - 4.0f ) / 10.0f, 0.0f, 1.0f ) * 0.6f;
            target = Vector3Lerp( aim, pos + toGround * dist, k );
            fov = std::max( fov, std::min( 62.0f, apart * std::max( k, 1.0f - k ) * 2.3f + 8.0f ) );
        }
        rate = 5.0f;
        break;
    }
    case CamModeE::SIDE:
    {
        // Beside the flight and a little behind the ball, moving along with it: the arc reads from the side.
        const Vector3 dir = flat( in.m_landing - in.m_origin, in.m_aimDir );
        const Vector3 side = Vector3CrossProduct( dir, up ) * ( in.m_side ? -1.0f : 1.0f );
        const float   along = Vector3DotProduct( in.m_ball - in.m_origin, dir );
        const float   total = std::max( 30.0f, Vector3DotProduct( in.m_landing - in.m_origin, dir ) );
        const float   off = clampf( total * 0.13f, 18.0f, 32.0f );
        pos = in.m_origin + dir * ( along - off * 0.35f ) + side * off;
        pos.y = std::max( terrain.heightAt( pos.x, pos.z ) + 4.0f, in.m_origin.y + ( in.m_ball.y - in.m_origin.y ) * 0.6f + 3.0f );
        target = in.m_ball + dir * 3.0f;
        target.y = lerpf( target.y, terrain.heightAt( target.x, target.z ), 0.25f );
        fov = framing( clampf( total * 0.09f, 10.0f, 22.0f ), Vector3Distance( pos, in.m_ball ), 26.0f, 50.0f );
        rate = 5.0f;
        break;
    }
    case CamModeE::FLYOVER:
    {
        if ( m_pathFor != &terrain || m_path.empty() || Vector3Distance( m_pathPin, terrain.pin() ) > 0.01f || m_snap ) buildFlyover( terrain );
        const float t = clampf( in.m_flyover, 0.0f, 1.0f );
        const float travel = clampf( t / 0.8f, 0.0f, 1.0f );
        const float ease = travel * travel * travel * ( travel * ( travel * 6.0f - 15.0f ) + 10.0f );
        const float along = m_pathAlong.empty() ? 0.0f : m_pathAlong.back() * ease;
        pos = pathAt( along );
        const float total = m_pathAlong.empty() ? 0.0f : m_pathAlong.back();
        // Looking ahead along the path (at the ground), first at the flag.
        const Vector3 a = pathAt( std::min( along + 55.0f, total ) );
        Vector3       look = { a.x, terrain.heightAt( a.x, a.z ) + 1.0f, a.z };
        look = Vector3Lerp( terrain.pin() + up * 1.2f, look, smooth01( travel / 0.22f ) );
        Vector3 view = Vector3Normalize( look - pos );
        // Near the tee the view turns round, by its heading, towards the hole (no look straight down).
        const Vector3 dir = flat( terrain.pin() - in.m_ball, { 0, 0, 1 } );
        const float   turnFrom = std::max( 0.0f, m_teeAlong - 90.0f );
        const float   k = smooth01( ( along - turnFrom ) / std::max( 1.0f, total - turnFrom ) );
        if ( k > 0.0f )
        {
            const float yaw0 = std::atan2( view.x, view.z ), yaw1 = std::atan2( dir.x, dir.z );
            float       dy = yaw1 - yaw0;
            while ( dy > Pi ) dy -= 2.0f * Pi;
            while ( dy < -Pi ) dy += 2.0f * Pi;
            if ( std::fabs( dy ) > 2.8f ) dy = ( terrain.hole().m_seed % 2 ? 1.0f : -1.0f ) * std::fabs( dy );
            const float yaw = yaw0 + dy * k;
            const float pitch = lerpf( std::asin( clampf( view.y, -0.95f, 0.95f ) ), -0.12f, k );
            view = { std::sin( yaw ) * std::cos( pitch ), std::sin( pitch ), std::cos( yaw ) * std::cos( pitch ) };
        }
        target = pos + view * 60.0f;
        // The end: down behind the golfer into the aim camera's place.
        if ( t > 0.8f )
        {
            const float   e = smooth01( ( t - 0.8f ) / 0.2f );
            const Vector3 aimPos = in.m_ball - dir * 6.5f + up * 2.4f;
            const Vector3 aimTarget = in.m_ball + dir * ( 120.0f * 0.55f ) + up * ( 0.5f - 120.0f * 0.02f );
            pos = Vector3Lerp( pos, aimPos, e );
            target = Vector3Lerp( target, aimTarget, e );
        }
        fov = 50.0f - 2.0f * smooth01( ( t - 0.8f ) / 0.2f );
        exact = true;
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
        fov = in.m_freeFov;
        rate = in.m_freeRate;
        exact = in.m_freeRate <= 0.0f;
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
    const bool lifts = mode == CamModeE::FLIGHT || mode == CamModeE::AIM || mode == CamModeE::SIDE;
    if ( lifts ) pos.y = std::max( pos.y, inTrees( terrain, pos ) );
    const float ground = terrain.heightAt( pos.x, pos.z );
    const float water = terrain.waterLevelAt( pos.x, pos.z );
    const float clearance = mode == CamModeE::FREE ? 0.08f
                            : mode == CamModeE::PUTT || mode == CamModeE::CLOSEUP ? 0.35f
                            : mode == CamModeE::GREENSIDE ? 0.8f
                                                           : 1.2f;
    pos.y = std::max( pos.y, std::max( ground, water ) + clearance );
    if ( m_snap || exact )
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
        if ( lifts ) m_pos.y = std::max( m_pos.y, inTrees( terrain, m_pos ) );
        m_pos.y = std::max( m_pos.y, std::max( terrain.heightAt( m_pos.x, m_pos.z ), terrain.waterLevelAt( m_pos.x, m_pos.z ) ) + clearance );
        m_fov = approach( m_fov, fov, 3.0f, dt );
    }
    m_cam.position = m_pos;
    m_cam.target = m_target;
    m_cam.up = up;
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

}   // namespace evergreen
