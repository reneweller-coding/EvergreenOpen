/**
 * @file CameraRig.cpp
 * @brief The cameras.
 * @author Rene Weller
 */
#include "CameraRig.h"

#include "Obstacles.h"
#include "Master.h"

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

/**
 * @brief How much water lies near a line of play: samples along it and up to 70 m to either side.
 * @param[in] terrain  the hole
 * @param[in] from     the start
 * @param[in] dir      the direction (horizontal unit)
 * @param[in] reach    how far (m)
 * @return 0 none .. 1 a lot (a sixth of the samples wet counts as a lot)
 */
float waterAhead( const Terrain &terrain, Vector3 from, Vector3 dir, float reach )
{
    const Vector3 side = { dir.z, 0.0f, -dir.x };
    int           wet = 0, all = 0;
    for ( float d = 20.0f; d <= reach; d += std::max( 12.0f, reach / 10.0f ) )
        for ( float lat = -70.0f; lat <= 70.0f; lat += 17.5f )
        {
            const Vector3 p = from + dir * d + side * lat;
            ++all;
            if ( terrain.waterLevelAt( p.x, p.z ) > terrain.heightAt( p.x, p.z ) ) ++wet;
        }
    return all > 0 ? clampf( 6.0f * static_cast<float>( wet ) / static_cast<float>( all ), 0.0f, 1.0f ) : 0.0f;
}

/**
 * @brief How much of the water near a line of play the usual low aiming camera would not see: behind a rise or trees,
 *        or only a thin sliver at a grazing angle (under about a degree and a half). Kept for the same ball and aim.
 * @param[in] terrain  the hole
 * @param[in] from     the ball
 * @param[in] dir      the aim (horizontal unit)
 * @param[in] reach    how far (m)
 * @return 0 all seen (or no water) .. 1 all hidden (a small pond counts less than a lake)
 */
float hiddenWaterAhead( const Terrain &terrain, Vector3 from, Vector3 dir, float reach )
{
    static const Terrain *s_terrain = nullptr;
    static Vector3        s_from{}, s_dir{};
    static float          s_reach = 0.0f, s_hidden = 0.0f;
    if ( s_terrain == &terrain && Vector3Distance( s_from, from ) < 0.05f && Vector3DotProduct( s_dir, dir ) > 0.9995f && std::fabs( s_reach - reach ) < 2.0f )
        return s_hidden;
    s_terrain = &terrain, s_from = from, s_dir = dir, s_reach = reach;
    const Vector3 side = { dir.z, 0.0f, -dir.x };
    const Vector3 eye = from - dir * 6.5f + Vector3{ 0.0f, 2.4f, 0.0f };
    int           wet = 0, hidden = 0;
    for ( float d = 20.0f; d <= reach; d += std::max( 6.0f, reach / 40.0f ) )
        for ( float lat = -60.0f; lat <= 60.0f; lat += 7.5f )
        {
            const Vector3 p = from + dir * d + side * lat;
            const float   level = terrain.waterLevelAt( p.x, p.z );
            if ( level <= terrain.heightAt( p.x, p.z ) ) continue;
            ++wet;
            const Vector3 w = { p.x, level + 0.1f, p.z };
            const float   elev = std::atan2( eye.y - w.y, std::max( Vector2Distance( { eye.x, eye.z }, { w.x, w.z } ), 0.1f ) ) * RadToDeg;
            if ( elev < 1.5f || !CameraRig::clearView( terrain, eye, w, 0.0f ) ) ++hidden;
        }
    s_hidden = wet > 0 ? static_cast<float>( hidden ) / static_cast<float>( wet ) * std::min( 1.0f, wet / 6.0f ) : 0.0f;
    return s_hidden;
}

/** @return the window's width over its height */
float screenAspect()
{
    const int w = GetScreenWidth(), h = GetScreenHeight();
    return w > 0 && h > 0 ? static_cast<float>( w ) / static_cast<float>( h ) : 16.0f / 9.0f;
}

/**
 * @brief Whether a tree or a solid thing on the hole stands close round a point or hides what lies behind it.
 * @param[in] terrain  the hole
 * @param[in] eye      the camera
 * @param[in] p        what it should see close by (some metres away)
 * @return the way is free
 */
bool freeNear( const Terrain &terrain, Vector3 eye, Vector3 p )
{
    static thread_local std::vector<int> near;
    terrain.treesNear( ( eye.x + p.x ) * 0.5f, ( eye.z + p.z ) * 0.5f, 14.0f, near );
    const int n = std::max( 3, static_cast<int>( Vector3Distance( eye, p ) / 0.6f ) );
    for ( int k = 0; k <= n; ++k )
    {
        const Vector3 q = Vector3Lerp( eye, p, static_cast<float>( k ) / n );
        const float   room = k == 0 ? 0.9f : 0.35f;   // more round the camera itself
        for ( int i : near )
        {
            const TreeS  &t = terrain.trees()[i];
            const float   d = Vector2Distance( { q.x, q.z }, { t.m_pos.x, t.m_pos.z } );
            const Vector3 c = crownMiddle( t );
            const float   r = t.m_crown * 1.15f + room, ry = ( t.m_crownHi - t.m_crownLo ) * 0.55f + room;
            const float   dx = ( q.x - c.x ) / r, dy = ( q.y - c.y ) / ry, dz = ( q.z - c.z ) / r;
            if ( dx * dx + dy * dy + dz * dz < 1.0f ) return false;
            if ( d < t.m_trunk + room && q.y < t.m_pos.y + t.m_height ) return false;
        }
        // The ground: with room to spare at the camera, only just over it at the thing itself.
        if ( k < n && q.y < terrain.heightAt( q.x, q.z ) + lerpf( 0.4f, 0.04f, static_cast<float>( k ) / n ) ) return false;
    }
    return obstacleDistance( terrain.obstacles(), eye.x, eye.z ) > 0.8f;
}

/** @return a point is inside a crown as it is drawn (Scenery's blobs reach further than the physical crown) */
bool inCrown( const Terrain &terrain, Vector3 p )
{
    static thread_local std::vector<int> near;
    terrain.treesNear( p.x, p.z, 14.0f, near );
    for ( int i : near )
    {
        const TreeS  &t = terrain.trees()[i];
        const Vector3 c = crownMiddle( t );
        const float   r = t.m_crown * 1.7f + 0.4f, ry = ( t.m_crownHi - t.m_crownLo ) * 0.6f + 0.6f;
        const float   dx = ( p.x - c.x ) / r, dy = ( p.y - c.y ) / ry, dz = ( p.z - c.z ) / r;
        if ( dx * dx + dy * dy + dz * dz < 1.0f ) return true;
    }
    return false;
}

/** @return a ball on the ground shows over the wild grass between it and a camera (the blades close round it lie flat) */
bool overGrass( const Terrain &terrain, Vector3 eye, Vector3 p )
{
    const float len = Vector3Distance( eye, p );
    for ( float d = 2.0f; d < len - 0.5f; d += 0.7f )
    {
        const Vector3  q = Vector3Lerp( p, eye, d / len );
        const SurfaceE s = terrain.surfaceAt( q.x, q.z );
        if ( ( s == SurfaceE::ROUGH || s == SurfaceE::FOREST || s == SurfaceE::OB ) && q.y < terrain.heightAt( q.x, q.z ) + 0.35f ) return false;
    }
    return true;
}

/** @return a point lies on the hole's ground, not out at its edge */
bool onGrid( const Terrain &terrain, Vector3 p )
{
    const Vector2 lo = terrain.gridMin(), hi = terrain.gridMax();
    return p.x > lo.x + 4.0f && p.x < hi.x - 4.0f && p.z > lo.y + 4.0f && p.z < hi.y - 4.0f;
}

constexpr float GreenSteep = 24.0f;   ///< degrees: the green's camera never looks down on the ball or the hole more steeply

constexpr float GreenApart = 56.0f;   ///< degrees: ball and hole lie no further apart for it, both fit its widest picture

/** @return how steeply a camera looks down on a point (deg; below 0 it looks up at it) */
float steepness( Vector3 eye, Vector3 p )
{
    return std::atan2( eye.y - p.y, std::max( Vector2Distance( { eye.x, eye.z }, { p.x, p.z } ), 0.1f ) ) * RadToDeg;
}

/** @return how far a camera may rise from its place until it looks down on a point as steeply as the green's may (m; 0: it does already) */
float riseLeft( Vector3 place, Vector3 p )
{
    return std::max( 0.0f, p.y + std::tan( GreenSteep * DegToRad ) * Vector2Distance( { place.x, place.z }, { p.x, p.z } ) - place.y );
}

/** @brief A camera: where it stands, what it looks at, how wide it sees. */
struct ViewS
{
    Vector3 m_pos{}, m_target{};
    float   m_fov = 46.0f;   ///< the vertical field of view (deg)
};

/**
 * @brief The camera behind a golfer at the ball. The picture is composed from where things shall be in it: the shoes on a
 *        line over the HUD's lower edge, the golfer in the lower corner (the left one, a left-hander the right one), so
 *        hat, shoes, ball and club head are always whole, and the line of play runs free from the ball into the middle.
 *        From that follow the height, the step aside and the pitch, on any slope. Where a tree or a rise is in the way
 *        it stands closer or on another height.
 * @param[in]     terrain  the hole
 * @param[in]     ball     the ball
 * @param[in]     dir      the aim (horizontal unit)
 * @param[in]     hand     1 the golfer stands left of the line, -1 right of it
 * @param[in]     stance   how far the golfer's middle stands beside the line (m)
 * @param[in]     corner   how far beside the picture's middle (0 .. 1 its edge)
 * @param[in]     foot     the shoes' line (0 the picture's middle .. 1 its lower edge)
 * @param[in]     back     how far behind the ball (m)
 * @param[in]     sky      how far over the picture's middle the horizon lies (0 .. 1): more looks down from higher up
 * @param[in]     far      where the view's middle meets the line of play (m)
 * @param[in]     fov      the vertical field of view (deg)
 * @param[in,out] stand    the place taken last (kept while it is free)
 * @return the camera
 */
ViewS standPlace( const Terrain &terrain, Vector3 ball, Vector3 dir, float hand, float stance, float corner, float foot, float back,
                  float sky, float far, float fov, int &stand )
{
    const Vector3 right = Vector3CrossProduct( dir, { 0, 1, 0 } );
    const float   T = std::tan( fov * 0.5f * DegToRad ), wide = std::min( screenAspect(), 2.0f );
    const Vector3 feet = ball - right * ( hand * stance );
    const float   feetY = std::min( terrain.heightAt( feet.x, feet.z ), ball.y );
    const float   down = std::atan( foot * T );   // from the view's middle down to the shoes
    struct TryS
    {
        float m_back, m_sky;
        float m_turn = 0.0f;   // round the ball (deg): only where straight behind a tree fills the picture
    };
    static const TryS tries[] = { { 1.0f, 0.0f },  { 0.82f, 0.0f }, { 1.0f, 0.18f },  { 1.2f, 0.1f },
                                  { 0.68f, 0.0f }, { 0.68f, 0.2f }, { 0.55f, 0.1f },  { 1.0f, -0.14f },
                                  { 0.8f, 0.4f },  { 0.55f, 0.45f }, { 1.1f, 0.45f }, { 0.42f, 0.3f },
                                  // Under the crowns, low and close.
                                  { 0.8f, -0.17f }, { 0.62f, -0.17f }, { 0.48f, -0.1f }, { 0.4f, 0.05f },
                                  { 1.0f, 0.0f, 20.0f }, { 1.0f, 0.0f, -20.0f }, { 0.75f, 0.1f, 20.0f }, { 0.75f, 0.1f, -20.0f },
                                  { 0.75f, 0.1f, 36.0f }, { 0.75f, 0.1f, -36.0f }, { 0.5f, 0.1f, 36.0f }, { 0.5f, 0.1f, -36.0f } };
    const int         count = static_cast<int>( sizeof( tries ) / sizeof( tries[0] ) );
    auto              place = [&]( int k )
    {
        ViewS       v;
        const float b = back * tries[k].m_back, over = std::clamp( sky + tries[k].m_sky, 0.05f, 0.72f );
        const float angle = down + std::atan( over * T );   // from the horizon down to the shoes
        const float h = b * std::tan( angle );
        // The step aside: the golfer's middle at that part of the half picture from its middle (two fifths).
        const float depth = std::sqrt( b * b + h * h ) * std::cos( down );
        // Beside large touch buttons the golfer stands nearer to the middle: the camera right behind them.
        const float aside = std::clamp( ( corner * T * wide * depth - stance * 0.8f ) * ( far + b ) / far, corner < 0.3f ? -0.9f : 0.35f, 2.4f );
        v.m_pos = ball - turnY( dir, tries[k].m_turn * DegToRad ) * b + turnY( right, tries[k].m_turn * DegToRad ) * ( hand * aside );
        v.m_pos.y = feetY + h;
        v.m_pos.y = std::max( v.m_pos.y, std::max( terrain.heightAt( v.m_pos.x, v.m_pos.z ), terrain.waterLevelAt( v.m_pos.x, v.m_pos.z ) ) + 1.3f );
        // The pitch that puts the shoes on their line from there (the ground behind may have pushed it up); the horizon
        // stays in the picture: before it leaves at the top, the view widens.
        const float below = std::atan2( v.m_pos.y - feetY, b );
        float       pitch = below - down;
        v.m_fov = fov;
        while ( v.m_fov < 60.0f && std::tan( std::max( pitch, 0.0f ) ) > 0.74f * std::tan( v.m_fov * 0.5f * DegToRad ) )
        {
            v.m_fov += 1.0f;
            pitch = below - std::atan( foot * std::tan( v.m_fov * 0.5f * DegToRad ) );
        }
        const Vector3 to = ball + dir * far - v.m_pos;
        Vector3       flatTo = Vector3Normalize( { to.x, 0.0f, to.z } );
        if ( tries[k].m_turn != 0.0f )
        {
            // Turned round the ball, the far point would push the golfer out of the picture: it looks as far aside as they allow.
            const Vector3 mid = Vector3Lerp( ball, feet, 0.5f ) - v.m_pos;
            const float   yawM = std::atan2( mid.x, mid.z ), limit = std::atan( 0.5f * std::tan( v.m_fov * 0.5f * DegToRad ) * wide );
            const float   off = std::remainder( std::atan2( flatTo.x, flatTo.z ) - yawM, 2.0f * Pi );
            const float   yaw = yawM + std::clamp( off, -limit, limit );
            flatTo = { std::sin( yaw ), 0.0f, std::cos( yaw ) };
        }
        v.m_target = v.m_pos + ( flatTo * std::cos( pitch ) - Vector3{ 0.0f, std::sin( pitch ), 0.0f } ) * 30.0f;
        return v;
    };
    // How much of what counts it sees from there: the ball, the golfer from the shoes to the hat.
    static constexpr float up[] = { 0.12f, 0.4f, 0.8f, 1.45f };
    static constexpr int   All = 5;
    auto                   framed = [&]( const ViewS &v, Vector3 p )
    {
        const Vector3 f = Vector3Normalize( v.m_target - v.m_pos ), r = Vector3Normalize( Vector3CrossProduct( f, { 0, 1, 0 } ) ), d = p - v.m_pos;
        const float   z = Vector3DotProduct( d, f ), t = std::tan( v.m_fov * 0.5f * DegToRad );
        return z > 0.2f && std::fabs( Vector3DotProduct( d, r ) ) < 0.95f * z * t * screenAspect() && std::fabs( Vector3DotProduct( d, Vector3CrossProduct( r, f ) ) ) < 0.95f * z * t;
    };
    auto                   seen = [&]( const ViewS &v )
    {
        int n = inCrown( terrain, v.m_pos ) ? -All : 0;
        if ( !framed( v, Vector3{ feet.x, feetY + 1.7f, feet.z } ) || !framed( v, feet ) || !framed( v, ball ) ) n -= 2;
        n += freeNear( terrain, v.m_pos, ball + Vector3{ 0.0f, 0.1f, 0.0f } ) ? 1 : 0;
        for ( const float y : up ) n += freeNear( terrain, v.m_pos, Vector3{ feet.x, feetY + y, feet.z } ) ? 1 : 0;
        return n;
    };
    ViewS best = place( 0 );
    int   most = seen( best );
    if ( most < All && stand > 0 && stand < count )
        if ( const ViewS v = place( stand ); seen( v ) == All ) return v;   // no hopping between two others
    stand = 0;
    for ( int k = 1; k < count && most < All; ++k )
    {
        const ViewS v = place( k );
        const int   n = seen( v );
        if ( n > most ) best = v, most = n, stand = k;
    }
    return best;
}

/**
 * @brief The aiming camera's place (standPlace()): further back and higher where water lies near the line of play (flat
 *        water seen from low is a thin sliver), more so where that water would be hidden from the usual place.
 * @param[in]     terrain  the hole
 * @param[in]     in       the ball, the golfer's side, the shoes' line
 * @param[in]     dir      the aim (horizontal unit)
 * @param[in]     ahead    how far ahead it looks (m)
 * @param[in]     shot     how far the shot goes (m)
 * @param[in,out] stand    see standPlace()
 * @return the camera
 */
ViewS aimPlace( const Terrain &terrain, const CamInputS &in, Vector3 dir, float ahead, float shot, int &stand )
{
    const float wet = waterAhead( terrain, in.m_ball, dir, ahead * 1.2f );
    // Hidden water counts as far as the shot goes and a little beyond (a long shot's landing zone lies past `ahead`).
    const float scan = clampf( shot * 1.15f + 20.0f, ahead * 1.2f, 300.0f );
    const float hidden = hiddenWaterAhead( terrain, in.m_ball, dir, scan );
    const float over = clampf( 0.85f * wet + 0.5f * hidden, 0.0f, 1.0f );
    return standPlace( terrain, in.m_ball, dir, in.m_hand, 0.8f, in.m_corner, in.m_footLine, 5.5f + 2.0f * over, 0.22f + 0.3f * over, std::max( ahead, 45.0f ), 47.0f, stand );
}

/**
 * @brief The camera behind a putt (standPlace()): the golfer whole in the lower corner, the line to the cup free, high
 *        enough to read the slope's colours; a long putt from further back and higher.
 * @param[in]     terrain  the hole
 * @param[in]     in       the golfer's side, the shoes' line
 * @param[in]     ball     where the ball is struck
 * @param[in]     dir      the aim (horizontal unit)
 * @param[in]     toPin    ball to hole (m)
 * @param[in,out] stand    see standPlace()
 * @return the camera
 */
ViewS puttPlace( const Terrain &terrain, const CamInputS &in, Vector3 ball, Vector3 dir, float toPin, int &stand )
{
    const float d = std::min( toPin, 30.0f );
    return standPlace( terrain, ball, dir, in.m_hand, 0.5f, in.m_corner, in.m_footLine, 4.6f + 0.07f * d, 0.28f + 0.006f * d, std::max( toPin, 14.0f ), 43.0f, stand );
}

/** @return an angle wrapped into -pi .. pi */
float wrapAngle( float a )
{
    while ( a > Pi ) a -= 2.0f * Pi;
    while ( a < -Pi ) a += 2.0f * Pi;
    return a;
}

/**
 * @brief Frames two points from a camera: both in the picture with a margin; when they lie too far apart for the widest
 *        view, the first (the ball) stays in the picture and the view leans as far towards the second as it can.
 * @param[in]  pos     the camera
 * @param[in]  a       what must be seen (the ball)
 * @param[in]  b       what should be seen with it (the ground it comes to: the pin, the landing)
 * @param[in]  margin  the room round them (rad)
 * @param[in]  lo      the narrowest view (deg)
 * @param[in]  hi      the widest view (deg)
 * @param[out] target  what to look at
 * @param[out] fov     the vertical field of view (deg)
 */
void frameTwo( Vector3 pos, Vector3 a, Vector3 b, float margin, float lo, float hi, Vector3 &target, float &fov )
{
    auto yawPitch = [&]( Vector3 p )
    {
        const Vector3 d = p - pos;
        return Vector2{ std::atan2( d.x, d.z ), std::atan2( d.y, std::max( std::sqrt( d.x * d.x + d.z * d.z ), 1e-3f ) ) };
    };
    const float   aspect = screenAspect();
    const Vector2 ya = yawPitch( a ), yb = yawPitch( b );
    const float   dyaw = wrapAngle( yb.x - ya.x );
    float         cyaw = ya.x + dyaw * 0.5f, cpitch = ( ya.y + yb.y ) * 0.5f;
    const float   halfH = std::min( std::fabs( dyaw ) * 0.5f + margin, 1.45f ), halfV = std::fabs( yb.y - ya.y ) * 0.5f + margin;
    const float   need = std::max( halfV, std::atan( std::tan( halfH ) / aspect ) );
    fov = clampf( 2.0f * need * RadToDeg, lo, hi );
    // The first point never leaves the picture: the centre stays within 70 % of the half view from it.
    const float half = fov * 0.5f * DegToRad, halfW = std::atan( std::tan( half ) * aspect );
    const float oy = clampf( wrapAngle( cyaw - ya.x ), -halfW * 0.7f, halfW * 0.7f ), op = clampf( cpitch - ya.y, -half * 0.7f, half * 0.7f );
    cyaw = ya.x + oy;
    cpitch = ya.y + op;
    const float dist = std::max( Vector3Distance( pos, a ), 1.0f );
    target = pos + Vector3{ std::sin( cyaw ) * std::cos( cpitch ), std::sin( cpitch ), std::cos( cyaw ) * std::cos( cpitch ) } * dist;
}

}   // namespace

float CameraRig::flyoverTime( const Terrain &terrain )
{
    const float len = terrain.centreLine().empty() ? 0.0f : terrain.centreLine().back().m_along;
    return masterFlyover( terrain, clampf( 4.4f + len / 300.0f, 4.5f, 6.0f ) );
}

bool CameraRig::sees( const Terrain &terrain, Vector3 eye, Vector3 p )
{
    static thread_local std::vector<int> near;
    const float len = Vector3Distance( eye, p );
    const int   n = std::max( 3, static_cast<int>( len / 1.2f ) );
    for ( int k = 1; k < n; ++k )
    {
        const Vector3 q = Vector3Lerp( eye, p, static_cast<float>( k ) / n );
        if ( q.y < terrain.heightAt( q.x, q.z ) ) return false;
        terrain.treesNear( q.x, q.z, 9.0f, near );
        for ( int i : near )
        {
            const TreeS  &t = terrain.trees()[i];
            const Vector3 c = crownMiddle( t );
            const float   r = t.m_crown * 1.2f, ry = ( t.m_crownHi - t.m_crownLo ) * 0.55f;
            const float   dx = ( q.x - c.x ) / r, dy = ( q.y - c.y ) / ry, dz = ( q.z - c.z ) / r;
            if ( dx * dx + dy * dy + dz * dz < 1.0f ) return false;
            if ( Vector2Distance( { q.x, q.z }, { t.m_pos.x, t.m_pos.z } ) < t.m_trunk + 0.05f && q.y < t.m_pos.y + t.m_height ) return false;
        }
    }
    return true;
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
            // The crown as a squashed ball round its middle, a little larger than drawn.
            const TreeS  &t = terrain.trees()[i];
            const Vector3 c = crownMiddle( t );
            const float   r = t.m_crown * 1.5f + margin;
            const float   ry = ( t.m_crownHi - t.m_crownLo ) * 0.55f + margin;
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
    float         lat = ( terrain.hole().m_seed % 2 ) ? 9.0f : -9.0f;
    {
        // The side with the water: the flyover passes over ponds and lakes beside the line (they read from above).
        float wetSide[2] = {};
        for ( float s = 0.0f; s <= len; s += 15.0f )
        {
            const Vector2 c = terrain.centreAt( s );
            const Vector2 a = Vector2Normalize( terrain.centreAt( std::min( len, s + 5.0f ) ) - terrain.centreAt( std::max( 0.0f, s - 5.0f ) ) );
            for ( int k = 0; k < 2; ++k )
                for ( float off : { 20.0f, 35.0f, 50.0f } )
                {
                    const Vector2 q = c + Vector2{ a.y, -a.x } * ( k ? -off : off );
                    if ( terrain.waterLevelAt( q.x, q.y ) > terrain.heightAt( q.x, q.y ) ) wetSide[k] += 1.0f;
                }
        }
        if ( wetSide[0] > wetSide[1] + 1.0f ) lat = 9.0f;
        if ( wetSide[1] > wetSide[0] + 1.0f ) lat = -9.0f;
    }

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
        Vector2       k = c + Vector2{ a.y, -a.x } * lat;
        // A pond close beside the line draws the path over towards it (up to 25 m).
        for ( const PondS &p : terrain.hole().m_ponds )
        {
            const float d = Vector2Distance( p.m_centre, k );
            if ( d < 90.0f && d > 1.0f ) k = k + ( p.m_centre - k ) * ( std::min( 25.0f, d * 0.4f ) / d );
        }
        // ... and so does a river or the sea beside it (towards the nearest point of its middle line).
        for ( const WaterBandS &band : terrain.hole().m_bands )
        {
            Vector2 near = k;
            float   best = 1e9f;
            for ( const BandPointS &q : band.m_path )
                if ( Vector2Distance( q.m_pos, k ) < best ) best = Vector2Distance( q.m_pos, k ), near = q.m_pos;
            if ( best < 90.0f && best > 1.0f ) k = k + ( near - k ) * ( std::min( 25.0f, best * 0.4f ) / best );
        }
        key.push_back( k ), lift.push_back( 20.0f );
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
    // What each point looks at: the fairway (the centre line) ahead towards the tee, never past the tee and never into
    // a wall of trees: the first of a few distances ahead with a free view, else the tee, else the green behind.
    m_pathLook.assign( m_path.size(), {} );
    auto groundAt = [&]( Vector2 q ) { return Vector3{ q.x, std::max( terrain.heightAt( q.x, q.y ), terrain.waterLevelAt( q.x, q.y ) ) + 1.0f, q.y }; };
    for ( size_t i = 0; i < m_path.size(); ++i )
    {
        const Vector3 p = m_path[i];
        const float   s = terrain.alongOf( { p.x, p.z } );
        Vector3       look = groundAt( tee2 + dStart * 25.0f );
        bool          found = false;
        for ( float ahead : { 55.0f, 40.0f, 75.0f, 28.0f, 95.0f, 18.0f } )
        {
            const float   sa = std::max( 0.0f, s - ahead );
            const Vector3 c = groundAt( terrain.centreAt( sa ) );
            if ( Vector2Distance( { c.x, c.z }, { p.x, p.z } ) < 12.0f ) continue;   // under the camera: no look straight down
            if ( clearView( terrain, p, c, 0.3f ) )
            {
                look = c;
                found = true;
                break;
            }
        }
        if ( !found && clearView( terrain, p, groundAt( tee2 ), 0.3f ) ) look = groundAt( tee2 ), found = true;
        if ( !found && clearView( terrain, p, pin + Vector3{ 0, 1.0f, 0 }, 0.3f ) && i < m_path.size() / 2 ) look = pin + Vector3{ 0, 1.0f, 0 };
        m_pathLook[i] = look;
    }
    // Evened out along the path, so the view glides from one choice to the next.
    for ( int pass = 0; pass < 3; ++pass )
    {
        std::vector<Vector3> sm = m_pathLook;
        for ( size_t i = 0; i < m_pathLook.size(); ++i )
        {
            Vector3 sum{};
            int     count = 0;
            for ( size_t j = ( i >= 4 ? i - 4 : 0 ); j < std::min( m_pathLook.size(), i + 5 ); ++j ) sum = sum + m_pathLook[j], ++count;
            sm[i] = sum / static_cast<float>( count );
        }
        m_pathLook = sm;
    }
    // The turn over the tee: round by the side where the view halfway meets open ground rather than the woods.
    {
        const float   total = m_pathAlong.back(), from = std::max( 0.0f, m_teeAlong - 90.0f ), mid = ( from + total ) * 0.5f;
        const Vector3 p0 = pathAt( from ), l0 = lookAt( from ), pm = pathAt( mid );
        const float   yaw0 = std::atan2( l0.x - p0.x, l0.z - p0.z ), yaw1 = std::atan2( pin.x - tee.x, pin.z - tee.z );
        const float   dy = std::fabs( wrapAngle( yaw1 - yaw0 ) );
        float         score[2] = {};
        for ( int s = 0; s < 2; ++s )
        {
            const float yaw = yaw0 + ( s ? -1.0f : 1.0f ) * dy * 0.5f;
            for ( float d : { 20.0f, 35.0f, 50.0f } )
            {
                const Vector2 q = { pm.x + std::sin( yaw ) * d, pm.z + std::cos( yaw ) * d };
                const Vector3 g = groundAt( q );
                score[s] += ( clearView( terrain, pm, g, 0.3f ) ? 1.0f : 0.0f ) - treeTops( terrain, q, 6.0f ) / 40.0f;
            }
        }
        m_turnSign = std::fabs( score[0] - score[1] ) < 0.2f ? ( terrain.hole().m_seed % 2 ? 1.0f : -1.0f ) : score[0] > score[1] ? 1.0f : -1.0f;
    }
}

Vector3 CameraRig::lookAt( float along ) const
{
    if ( m_pathLook.empty() ) return {};
    if ( along <= 0.0f ) return m_pathLook.front();
    if ( along >= m_pathAlong.back() ) return m_pathLook.back();
    const size_t i = static_cast<size_t>( std::upper_bound( m_pathAlong.begin(), m_pathAlong.end(), along ) - m_pathAlong.begin() );
    const float  a0 = m_pathAlong[i - 1], a1 = m_pathAlong[i];
    return Vector3Lerp( m_pathLook[i - 1], m_pathLook[i], ( along - a0 ) / std::max( a1 - a0, 1e-4f ) );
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

/** @brief Whether something put up on the course (a nesting box on its post, a hut) stands large before a fixed camera.
 *  @param[in] terrain the hole @param[in] from the camera @param[in] to what it looks at @return it does */
static bool thingBefore( const Terrain &terrain, Vector3 from, Vector3 to )
{
    const Vector2 a = { from.x, from.z }, v = { to.x - from.x, to.z - from.z };
    const float   len = std::max( Vector2Length( v ), 0.1f );
    for ( const DecorSpotS &s : terrain.hole().m_decor )
    {
        const float half = s.m_kind == "birdhouse" ? 0.4f : s.m_kind == "hut" ? 3.0f : s.m_kind == "vines" || s.m_kind == "wall" ? 2.0f : 0.0f;
        if ( half <= 0.0f ) continue;
        const Vector2 d = s.m_pos - a;
        const float   along = ( d.x * v.x + d.y * v.y ) / len, side = std::fabs( d.x * v.y - d.y * v.x ) / len;
        if ( along > -half && along < std::min( len, 18.0f ) && side < half + 0.22f * std::max( along, 0.0f ) ) return true;
    }
    return false;
}

/** @brief Whether spectators stand close before a fixed camera: they would be cut off by the picture's edge.
 *  @param[in] terrain the hole @param[in] eye the camera @param[in] to what it looks at @return they do */
static bool crowdClose( const Terrain &terrain, Vector3 eye, Vector3 to )
{
    const Vector3 look = flat( to - eye, { 0, 0, 1 } );
    for ( const ObstacleS &o : terrain.obstacles() )
    {
        if ( o.m_kind != ObstacleKindE::CROWD ) continue;
        const Vector3 wide = Vector3{ std::cos( o.m_yaw ), 0.0f, -std::sin( o.m_yaw ) } * o.m_halfX;
        for ( const float k : { -1.0f, 0.0f, 1.0f } )
        {
            Vector3 d = o.m_at + wide * k - eye;
            d.y = 0.0f;
            const float away = Vector3Length( d );
            if ( away < 8.0f && Vector3DotProduct( d, look ) > 0.45f * away ) return true;
        }
    }
    return false;
}

void CameraRig::chooseFixed( CamModeE mode, const CamInputS &in, const Terrain &terrain )
{
    const Vector3 up = { 0, 1, 0 };
    auto ground = [&]( Vector3 p ) { return std::max( terrain.heightAt( p.x, p.z ), terrain.waterLevelAt( p.x, p.z ) ); };
    const float first = in.m_side ? -1.0f : 1.0f;
    m_fixedValid = true;
    // Where it rolls to counts as well: the first place that sees the landing, the ball coming in and the whole roll is
    // taken, else the one that sees most of it.
    const Vector3 rest = ( Vector3Length( in.m_rest ) > 0.01f ? in.m_rest : in.m_landing ) + up * 0.15f;
    Vector3       roll = Vector3Lerp( in.m_landing, rest, 0.5f );
    roll.y = terrain.heightAt( roll.x, roll.z ) + 0.15f;
    float best = 0.0f;
    auto  take = [&]( Vector3 p, bool land, bool incoming )
    {
        const bool  r = CameraRig::sees( terrain, p, rest ) && overGrass( terrain, p, rest ), m = CameraRig::sees( terrain, p, roll );
        float       score = ( land ? 4.0f : 0.0f ) + ( incoming ? 1.5f : 0.0f ) + ( r ? 2.0f : 0.0f ) + ( m ? 1.0f : 0.0f );
        if ( score <= best + 0.01f ) return false;
        const bool crowd = crowdClose( terrain, p, in.m_landing );   // counts less than anything of the ball
        score -= crowd ? 0.4f : 0.0f;
        if ( score > best + 0.01f ) best = score, m_fixed = p;
        return land && incoming && r && m && !crowd;
    };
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
                    if ( !onGrid( terrain, p ) || inTrees( terrain, p ) > 0.0f || thingBefore( terrain, p, land ) ) continue;
                    if ( take( p, clearView( terrain, p, land ), clearView( terrain, p, incoming ) ) ) return;
                }
        if ( best > 3.5f ) return;
        m_fixed = in.m_landing - back * 26.0f + up * 20.0f;   // over it all
        m_fixed.y = std::max( m_fixed.y, inTrees( terrain, m_fixed ) + 2.0f );
        return;
    }
    // GREENSIDE: low by the green, beside and a little behind it: the pin in front, the ball coming in from the same
    // side of the picture (from in front of the green the two would lie far apart while the ball is still out).
    const Vector3 back = flat( in.m_origin - in.m_pin, { 0, 0, -1 } );
    const Vector3 pin = in.m_pin + up * 0.4f, land = in.m_landing + up * 0.4f;
    // Where the ball comes from: a point over its line some way out (the first try wants a free view of it too).
    const float   out = clampf( Vector3Distance( in.m_origin, in.m_pin ) * 0.35f, 12.0f, 45.0f );
    const Vector3 incoming = in.m_pin + back * out + up * ( 3.0f + out * 0.25f );
    // Never steeply from above, neither on the hole nor on the ball, wherever it rolls, and both of them in one picture.
    auto unfit = [&]( Vector3 p )
    {
        const Vector3 hole = flat( pin - p, back );
        if ( steepness( p, pin ) > GreenSteep ) return true;
        for ( const Vector3 &b : { land, roll, rest } )
            if ( steepness( p, b ) > GreenSteep || Vector3DotProduct( hole, flat( b - p, hole ) ) < std::cos( GreenApart * DegToRad ) ) return true;
        return false;
    };
    auto good = [&]( float r, float ang, float lift )   // a place there; true: it sees everything
    {
        Vector3 p = in.m_pin + turnY( back, ang * DegToRad ) * r;
        // Higher over water nearby (flat water seen from 1.5 m is only a sliver).
        p.y = ground( p ) + 1.5f + 2.5f * waterAhead( terrain, p, flat( in.m_origin - p, back ), 70.0f ) + lift;
        if ( !onGrid( terrain, p ) || inTrees( terrain, p ) > 0.0f || terrain.waterLevelAt( p.x, p.z ) > terrain.heightAt( p.x, p.z ) || unfit( p ) ||
             terrain.surfaceAt( p.x, p.z ) == SurfaceE::BUNKER || terrain.heightAt( p.x, p.z ) < in.m_pin.y - 1.5f || thingBefore( terrain, p, pin ) )
            return false;
        const bool here = clearView( terrain, p, pin, 0.15f ) && clearView( terrain, p, land, 0.15f );
        return ( here || best < 3.5f ) && take( p, here, here && clearView( terrain, p, incoming, 0.3f ) );
    };
    for ( float r : { 17.0f, 22.0f, 13.0f } )
        for ( float ang : { 135.0f, 120.0f, 150.0f, 105.0f, 160.0f, 90.0f } )
            for ( float sg : { first, -first } )
                if ( good( r, sg * ang, 0.0f ) ) return;
    // Trees or a rise before the landing or the roll from all of them: a little higher, closer, further round.
    for ( float lift : { 2.0f, 4.0f } )
        for ( float r : { 17.0f, 12.0f, 26.0f } )
            for ( float ang : { 135.0f, 105.0f, 165.0f, 75.0f, 50.0f, 25.0f } )
                for ( float sg : { first, -first } )
                    if ( best < 6.5f && good( r, sg * ang, lift ) ) return;
    if ( best >= 3.0f ) return;   // the landing, or all of the roll
    // Woods close round the green: from the fairway's side, where it is always open.
    m_fixed = in.m_pin + back * 16.0f;
    m_fixed.y = std::max( ground( m_fixed ), in.m_pin.y ) + 4.5f;
}

void CameraRig::keepInSight( CamModeE mode, const CamInputS &in, const Terrain &terrain, Vector3 place, float dt )
{
    const Vector3 up = { 0, 1, 0 };
    const Vector3 ball = in.m_ball + up * 0.12f;
    Vector3       soon = ball + in.m_ballVel * 0.45f;
    soon.y = std::max( soon.y, terrain.heightAt( soon.x, soon.z ) + 0.12f );
    const bool low = mode != CamModeE::SIDE && ball.y - terrain.heightAt( ball.x, ball.z ) < 0.3f;   // it rolls or lies: the grass counts
    auto       free = [&]( Vector3 p ) { return CameraRig::sees( terrain, p, ball ) && CameraRig::sees( terrain, p, soon ) && ( !low || overGrass( terrain, p, ball ) ); };
    m_chosen += dt;
    m_hidden = CameraRig::sees( terrain, m_pos, ball ) ? 0.0f : m_hidden + dt;
    const float highest = std::min( riseLeft( place, ball ), riseLeft( place, in.m_pin ) );   // the green's camera: not steeply from above
    if ( mode == CamModeE::GREENSIDE ) m_riseTo = std::min( m_riseTo, highest );
    if ( !free( place + up * m_riseTo ) )
    {
        // Still up in the air behind a crown it soon comes out; once it is down the camera goes as high as it takes.
        float most = mode == CamModeE::SIDE ? 15.0f : in.m_ball.y - terrain.heightAt( in.m_ball.x, in.m_ball.z ) < 3.0f ? 12.0f : 4.0f;
        if ( mode == CamModeE::GREENSIDE ) most = std::min( most, highest );
        bool found = false;
        for ( float r = m_riseTo + 1.5f; r <= most && !found; r += 1.5f )
            if ( free( place + up * r ) ) m_riseTo = r, found = true;
        if ( !found && mode != CamModeE::SIDE && m_hidden > 0.3f && m_chosen > 1.0f )
        {
            // Nothing helps there: a cut to another place round the ball, the nearest to where it looks from now.
            const Vector3 from = flat( place - soon, { 0, 0, -1 } );
            for ( const bool both : { true, false } )   // by the green the hole as well, if a place shows both
                for ( float dist : { 15.0f, 22.0f, 10.0f } )
                    for ( float ang : { 0.0f, 40.0f, -40.0f, 75.0f, -75.0f, 110.0f, -110.0f, 150.0f, -150.0f, 180.0f } )
                    {
                        if ( found || ( both && mode != CamModeE::GREENSIDE ) ) continue;
                        Vector3 p = soon + turnY( from, ang * DegToRad ) * dist;
                        p.y = std::max( terrain.heightAt( p.x, p.z ), terrain.waterLevelAt( p.x, p.z ) ) + 2.2f + 0.08f * dist;
                        if ( !onGrid( terrain, p ) || inTrees( terrain, p ) > 0.0f || thingBefore( terrain, p, soon ) ) continue;
                        if ( mode == CamModeE::GREENSIDE && ( steepness( p, ball ) > GreenSteep || steepness( p, in.m_pin ) > GreenSteep ) ) continue;
                        if ( both && ( Vector3DotProduct( flat( in.m_pin - p, from ), flat( soon - p, from ) ) < std::cos( GreenApart * DegToRad ) || !CameraRig::sees( terrain, p, in.m_pin + up * 0.3f ) ) ) continue;
                        if ( !free( p ) ) continue;
                        m_fixed = p, m_rise = m_riseTo = m_hidden = m_chosen = 0.0f;
                        m_snap = found = true;
                    }
        }
    }
    m_rise = approach( m_rise, m_riseTo, 3.0f, dt );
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
    if ( mode != m_mode || cut ) m_rise = m_riseTo = m_hidden = m_chosen = 0.0f;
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
        // Water near the line of play: a low camera would see it as a thin sliver at a grazing angle, so the camera
        // stands higher and a little further back and looks down more (by how much of the way ahead is water, and
        // more where the usual place would not see it).
        const ViewS v = aimPlace( terrain, in, in.m_aimDir, ahead, Vector3Distance( in.m_focus, in.m_ball ), m_stand );
        pos = v.m_pos, target = v.m_target, fov = v.m_fov;
        rate = 6.0f;
        break;
    }
    case CamModeE::PUTT:
    {
        const float d = Vector3Distance( in.m_focus, in.m_ball );
        if ( !in.m_rolling )
        {
            if ( m_puttFollow ) m_snap = true;   // back behind the golfer with a cut, as it went: never through them
            m_puttFollow = false;
            const ViewS v = puttPlace( terrain, in, in.m_ball, in.m_aimDir, d, m_stand );
            pos = v.m_pos, target = v.m_target, fov = v.m_fov;
            rate = 5.0f;
            break;
        }
        // The putt rolls: the camera follows low behind it, rises as it nears the cup and stops a step short of it.
        const Vector3 line = flat( in.m_pin - in.m_origin, in.m_aimDir );
        const float   toCup = Vector2Distance( { in.m_ball.x, in.m_ball.z }, { in.m_pin.x, in.m_pin.z } );
        const float   near = 1.0f - clampf( ( toCup - 0.8f ) / 2.6f, 0.0f, 1.0f );
        // It stays where the aiming camera stood (the golfer whole in the picture) until its place behind the ball
        // lies past the golfer; then it cuts there and follows (the golfer behind it). It never slides past the
        // golfer, so no cap is ever cut by a corner of the picture.
        const float   d0 = Vector3Distance( in.m_pin, in.m_origin );
        const float   back = 2.2f + d0 * 0.22f;
        const float   pinAlong = Vector3DotProduct( in.m_pin - in.m_origin, line );
        const float   golferAlong = Vector3DotProduct( in.m_golfer - in.m_origin, line );
        const float   want = std::min( Vector3DotProduct( in.m_ball - in.m_origin, line ) - back - 1.2f, pinAlong - 3.2f );
        const bool    follow = want > golferAlong + 1.2f;
        if ( follow && !m_puttFollow ) m_snap = true;
        m_puttFollow = m_puttFollow || follow;
        if ( !m_puttFollow )
        {
            const ViewS v = puttPlace( terrain, in, in.m_origin, in.m_aimDir, d0, m_stand );
            pos = v.m_pos, target = v.m_target, fov = v.m_fov;
            rate = 5.0f;
            break;
        }
        const float along = std::max( want, golferAlong + 1.2f );
        pos = in.m_origin + line * along + up * lerpf( 0.7f + d0 * 0.09f, 1.35f, near );
        // Following: off to the side away from the golfer.
        const Vector3 side = Vector3CrossProduct( line, up );
        const float   away = Vector3DotProduct( in.m_golfer - in.m_origin, side ) > 0.0f ? -1.0f : 1.0f;
        pos = pos + side * ( away * 1.6f );
        pos.y += terrain.heightAt( pos.x, pos.z ) - in.m_origin.y;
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
        // A fixed camera: turns and zooms so the ball and the ground it comes to (the pin, the landing) are both in
        // the picture, never only sky; the ball has the say when they lie too far apart.
        keepInSight( mode, in, terrain, m_fixed, dt );
        pos = m_fixed + up * m_rise;
        const bool    green = mode == CamModeE::GREENSIDE;
        const Vector3 ground = green ? in.m_pin + up * 0.3f : in.m_landing + up * 0.5f;
        // The ground point with some room round it: the pin with a few metres of green, the landing with its turf.
        const float   room = std::atan2( green ? 4.0f : 7.0f, std::max( Vector3Distance( pos, ground ), 1.0f ) );
        frameTwo( pos, in.m_ball, ground, std::max( 5.0f * DegToRad, room ), green ? 14.0f : 16.0f, 60.0f, target, fov );
        rate = 6.0f;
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
        pos.y = std::max( pos.y, inTrees( terrain, pos ) );
        keepInSight( mode, in, terrain, pos, dt );
        pos.y += m_rise;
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
        // Looking ahead at the fairway towards the tee (in view, see buildFlyover()), first at the flag.
        Vector3 look = lookAt( along );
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
            if ( std::fabs( dy ) > 2.8f ) dy = m_turnSign * std::fabs( dy );
            const float yaw = yaw0 + dy * k;
            // Halfway round the view dips onto the tee's ground like a crane turning over it (a sideways look would
            // meet the woods lining the hole).
            const float pitch = lerpf( std::asin( clampf( view.y, -0.95f, 0.95f ) ), -0.12f, k ) - 0.75f * std::sin( Pi * k ) * clampf( std::fabs( dy ) / 2.0f, 0.0f, 1.0f );
            view = { std::sin( yaw ) * std::cos( pitch ), std::sin( pitch ), std::cos( yaw ) * std::cos( pitch ) };
        }
        target = pos + view * 60.0f;
        fov = 50.0f;
        masterCamera( terrain, t / 0.8f, pos, target );   // a master hole has a flight of its own (Master.h)
        // The end: down behind the golfer into the aim camera's place.
        if ( t > 0.8f )
        {
            const float   e = smooth01( ( t - 0.8f ) / 0.2f );
            const float   ahead = Vector3Length( in.m_focus ) > 0.01f ? clampf( Vector3Distance( in.m_focus, in.m_ball ), 30.0f, 140.0f ) : 120.0f;
            const ViewS   v = aimPlace( terrain, in, dir, ahead, Vector3Length( in.m_focus ) > 0.01f ? Vector3Distance( in.m_focus, in.m_ball ) : 120.0f, m_stand );
            pos = Vector3Lerp( pos, v.m_pos, e );
            target = Vector3Lerp( target, v.m_pos + Vector3Normalize( v.m_target - v.m_pos ) * 60.0f, e );   // as far off as the flyover's own
            fov = lerpf( 50.0f, v.m_fov, e );
        }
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
    // (The aiming camera stays under them: standPlace() finds it a place; from over a tree the golfer was out of the picture.)
    const bool lifts = mode == CamModeE::FLIGHT || mode == CamModeE::SIDE;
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
        // Widening quickly (the ball must not slip out of the picture), narrowing gently.
        m_fov = approach( m_fov, fov, fov > m_fov ? 7.0f : 3.0f, dt );
    }
    m_cam.position = m_pos;
    m_cam.target = m_target;
    m_cam.up = up;
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

}   // namespace evergreen
