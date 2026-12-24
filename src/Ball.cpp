/**
 * @file Ball.cpp
 * @brief Ball physics.
 * @author Rene Weller
 */
#include "Ball.h"

#include "Rng.h"
#include "Terrain.h"
#include "Weather.h"
#include "Wind.h"

#include <cmath>

namespace evergreen
{

namespace
{

constexpr float Gravity = 9.81f;
constexpr float AirDensity = 1.2f;
constexpr float BallMass = 0.0459f;
constexpr float BallArea = Pi * BallRadius * BallRadius;
constexpr float SpinDecay = 0.045f;   ///< per second in the air
constexpr float TurfFriction = 0.42f;   ///< turf against a landing ball (Coulomb)
constexpr float Skid = 0.85f;           ///< a landed ball faster than it can roll skids: extra braking per m/s above SkidSpeed
constexpr float SkidSpeed = 1.8f;      ///< m/s
constexpr float TurfBite = 0.85f;       ///< how much of the spin the soft turf takes up (times the surface's spin grip)

/** @return the ground height under a point */
float groundAt( const BallWorldS &w, float x, float z )
{
    return w.m_terrain ? w.m_terrain->heightAt( x, z ) : 0.0f;
}

/** @return the ground normal */
Vector3 normalAt( const BallWorldS &w, float x, float z )
{
    return w.m_terrain ? w.m_terrain->normalAt( x, z ) : Vector3{ 0, 1, 0 };
}

/** @return the surface */
SurfaceE surfaceAt( const BallWorldS &w, float x, float z )
{
    return w.m_terrain ? w.m_terrain->surfaceAt( x, z ) : w.m_flat;
}

// ---- WEATHER HOOK (Weather.h, activeConditions()) ---------------------------------------------------------------
// Wet grass (rain, drizzle) rolls out less and bounces softer. Every factor is 1 unless a round's weather sets it, so
// the sim suites play exactly as before.
/**
 * @param[in] s  the ground
 * @return x: the factor on the bounce kept, y: on the rolling resistance (grass only; 1, 1 elsewhere)
 */
Vector2 weatherOnGround( SurfaceE s )
{
    const bool grass = s == SurfaceE::TEE || s == SurfaceE::FAIRWAY || s == SurfaceE::SEMIROUGH || s == SurfaceE::ROUGH ||
                       s == SurfaceE::FRINGE || s == SurfaceE::PUTTING_GREEN;
    const ConditionsS &c = activeConditions();
    const float        firm = s == SurfaceE::FAIRWAY || s == SurfaceE::TEE ? c.m_fairwayRoll : 1.0f;   // winter's frozen fairways (Season.h)
    return grass ? Vector2{ c.m_bounce, c.m_roll * firm } : Vector2{ 1.0f, 1.0f };
}
// ---- end of the weather hook -----------------------------------------------------------------------------------

/**
 * @brief Records an event.
 */
void emit( std::vector<BallEventS> *events, BallEventE kind, Vector3 pos, float strength, SurfaceE s )
{
    if ( events ) events->push_back( { kind, pos, clampf( strength, 0.0f, 1.0f ), s } );
}

/**
 * @brief The trees: trunks bounce the ball off, crowns slow it and turn it a little.
 * @param[in,out] b       the ball
 * @param[in]     w       the world
 * @param[in]     dt      the step
 * @param[in]     crowns  the crowns count (in the air only)
 * @param[out]    events  what happened
 */
void treeContacts( BallS &b, const BallWorldS &w, float dt, bool crowns, std::vector<BallEventS> *events )
{
    if ( !w.m_terrain || !w.m_trees ) return;
    static thread_local std::vector<int> near;
    w.m_terrain->treesNear( b.m_pos.x, b.m_pos.z, 9.0f, near );
    bool inside = false;
    for ( int i : near )
    {
        const TreeS &t = w.m_terrain->trees()[i];
        const float  dx = b.m_pos.x - t.m_pos.x, dz = b.m_pos.z - t.m_pos.z;
        const float  dxz = std::sqrt( dx * dx + dz * dz );
        const float  y = b.m_pos.y - t.m_pos.y;
        if ( y < t.m_trunkTop && dxz < t.m_trunk + BallRadius && dxz > 1e-4f )
        {
            const Vector3 n = { dx / dxz, 0.0f, dz / dxz };
            const float   vn = Vector3DotProduct( b.m_vel, n );
            if ( vn < 0.0f )
            {
                b.m_vel = ( b.m_vel - n * ( 1.45f * vn ) ) * 0.7f;
                b.m_pos.x = t.m_pos.x + n.x * ( t.m_trunk + BallRadius + 0.002f );
                b.m_pos.z = t.m_pos.z + n.z * ( t.m_trunk + BallRadius + 0.002f );
                emit( events, BallEventE::TRUNK, b.m_pos, -vn / 30.0f, SurfaceE::ROUGH );
            }
        }
        if ( !crowns ) continue;
        // The crown as the tree is drawn (its form: a ball, a cone, a column; offset where it leans).
        const float cx = dx - t.m_crownOff.x, cz = dz - t.m_crownOff.y;
        if ( std::sqrt( cx * cx + cz * cz ) < crownReach( t, y ) ) inside = true;
    }
    if ( inside )
    {
        // Through the leaves: slowed hard, a twig turns it a little when it goes in.
        if ( !b.m_inCrown )
        {
            emit( events, BallEventE::LEAVES, b.m_pos, Vector3Length( b.m_vel ) / 40.0f, SurfaceE::ROUGH );
            if ( w.m_rng )
            {
                const float   s = Vector3Length( b.m_vel );
                const Vector3 jitter = { w.m_rng->range( -1, 1 ), w.m_rng->range( -0.6f, 0.3f ), w.m_rng->range( -1, 1 ) };
                b.m_vel = Vector3Normalize( b.m_vel + jitter * ( s * 0.35f ) ) * s;
            }
        }
        b.m_vel = b.m_vel * std::exp( -3.2f * dt );
        b.m_spin = b.m_spin * std::exp( -3.0f * dt );
    }
    b.m_inCrown = inside;
}

/**
 * @brief The things standing on the hole (Obstacles.h; only called where there are some): the ball bounces off softly. One
 *        that leans on a thing and hardly moves comes to rest there even on a slope; one caught between two of them above
 *        the ground hops out.
 * @param[in,out] b        the ball
 * @param[in]     w        the world
 * @param[in]     before   where the step began
 * @param[in]     dt       the step
 * @param[in]     rolling  it rolls
 * @param[out]    events   what happened
 * @return it rests now (rolling only)
 */
bool obstacleStep( BallS &b, const BallWorldS &w, Vector3 before, float dt, bool rolling, std::vector<BallEventS> *events )
{
    const std::vector<ObstacleS> &list = w.m_terrain->obstacles();
    const ObstacleHitS            hit = obstacleContact( list, before, b.m_pos, b.m_vel, rolling );
    if ( hit.m_body >= 0 )
    {
        b.m_touch = 0.15f;
        if ( hit.m_speed > 0.35f )
        {
            b.m_spin = b.m_spin * 0.4f;
            emit( events, BallEventE::OBSTACLE, b.m_pos, hit.m_speed / 20.0f, SurfaceE::ROUGH );
        }
    }
    else
        b.m_touch = std::max( 0.0f, b.m_touch - dt );
    const bool still = b.m_touch > 0.0f && Vector3Length( b.m_vel ) < ( rolling ? 0.07f : 0.35f );
    b.m_lean = still ? b.m_lean + dt : 0.0f;
    if ( rolling ) return b.m_lean > 0.25f;
    if ( b.m_lean > 0.4f )
    {
        int body = 0;
        obstacleDistance( list, b.m_pos.x, b.m_pos.z, &body );
        const Vector2 g = list[static_cast<size_t>( body )].m_group;
        Vector2       away = { b.m_pos.x - g.x, b.m_pos.z - g.y };
        const float   a = std::sqrt( away.x * away.x + away.y * away.y );
        away = a > 0.02f ? Vector2{ away.x / a, away.y / a } : Vector2{ 1.0f, 0.0f };
        b.m_lean = 0.0f;
        if ( ++b.m_hops > 4 ) b.m_phase = BallPhaseE::ROLL;   // enough: down to the ground
        else b.m_vel = { away.x * 0.9f, 1.4f, away.y * 0.9f };
    }
    return false;
}

/**
 * @brief The help at the cup: a slow ball on the green that heads for the hole and would stop just short is braked a
 *        little less, so it tumbles in (or over the edge) instead of dying on the lip.
 * @param[in] b   the ball
 * @param[in] w   the world (m_cupHelp: how much may be missing)
 * @param[in] v   its speed along the ground
 * @param[in] s   the ground
 * @param[in] rr  the rolling resistance (m/s^2)
 * @return the factor on the rolling resistance
 */
float dyingPutt( const BallS &b, const BallWorldS &w, Vector3 v, SurfaceE s, float rr )
{
    if ( w.m_cupHelp <= 0.0f || !w.m_terrain || s != SurfaceE::PUTTING_GREEN ) return 1.0f;
    const float dx = w.m_pin.x - b.m_pos.x, dz = w.m_pin.z - b.m_pos.z;
    const float d = std::sqrt( dx * dx + dz * dz ), speed = std::sqrt( v.x * v.x + v.z * v.z );
    if ( d > 1.2f || d < 0.5f * CupRadius || speed < 0.02f || speed > 1.1f ) return 1.0f;
    const float ahead = ( v.x * dx + v.z * dz ) / speed;
    const float miss = std::fabs( v.x * dz - v.z * dx ) / speed;
    if ( ahead <= 0.0f || miss > CupRadius * ( 0.9f + 0.5f * w.m_cupHelp ) ) return 1.0f;
    // What slope and grass leave it.
    const float stop = speed * speed / ( 2.0f * rr ), need = d + 0.04f;
    if ( stop >= need || need - stop > 0.4f * w.m_cupHelp ) return 1.0f;
    return clampf( stop / need, 0.15f, 1.0f );
}

/**
 * @brief The cup while the ball rolls: it drops when slow enough for where it crosses, else it lips out.
 * @return it dropped
 */
bool cupContact( BallS &b, const BallWorldS &w, std::vector<BallEventS> *events )
{
    if ( !w.m_terrain ) return false;
    const float dx = b.m_pos.x - w.m_pin.x, dz = b.m_pos.z - w.m_pin.z;
    const float d = std::sqrt( dx * dx + dz * dz );
    const float speed = Vector3Length( b.m_vel );
    // With the help the cup takes a slow ball at its very edge too.
    const float rim = CupRadius * ( 1.0f + 0.45f * w.m_cupHelp * clampf( 1.5f - speed, 0.0f, 1.0f ) );
    if ( d > rim + 0.01f )
    {
        b.m_lip = false;
        return false;
    }
    if ( d > rim ) return false;
    const float off = d / rim;
    // The faster, the nearer the middle it must cross to drop; the flagstick catches a little more.
    float capture = 1.45f * std::sqrt( std::max( 0.0f, 1.0f - off * off ) ) + 0.12f;
    if ( w.m_flagstick ) capture *= 1.3f;
    if ( speed < capture )
    {
        b.m_phase = BallPhaseE::HOLED;
        b.m_vel = { 0, 0, 0 };
        b.m_pos = { w.m_pin.x, w.m_pin.y - 0.06f, w.m_pin.z };
        emit( events, BallEventE::HOLED, b.m_pos, speed / 2.0f, SurfaceE::PUTTING_GREEN );
        return true;
    }
    if ( !b.m_lip )
    {
        b.m_lip = true;
        if ( off > 0.3f )
        {
            // Round the lip: turned away from the cup, slowed.
            const float cross = b.m_vel.x * dz - b.m_vel.z * dx;
            const float turn = ( cross > 0.0f ? 1.0f : -1.0f ) * ( 1.0f - off ) * 1.5f * clampf( 2.0f / speed, 0.35f, 1.0f );
            const float c = std::cos( turn ), s = std::sin( turn );
            b.m_vel = Vector3{ b.m_vel.x * c + b.m_vel.z * s, b.m_vel.y, -b.m_vel.x * s + b.m_vel.z * c } * 0.72f;
            emit( events, BallEventE::LIP_OUT, b.m_pos, speed / 3.0f, SurfaceE::PUTTING_GREEN );
        }
        else
            b.m_vel = b.m_vel * 0.85f;   // straight over the middle, too fast: it hops across
    }
    return false;
}

}   // namespace

Vector3 spinVector( Vector3 dir, float back, float side )
{
    Vector3 f = { dir.x, 0.0f, dir.z };
    f = Vector3Length( f ) > 1e-5f ? Vector3Normalize( f ) : Vector3{ 0, 0, 1 };
    const Vector3 axis = Vector3CrossProduct( f, { 0, 1, 0 } );   // backspin about it lifts the ball
    return axis * back + Vector3{ 0, 1, 0 } * side;
}

void launchBall( BallS &b, Vector3 pos, Vector3 vel, Vector3 spin )
{
    b = BallS{};
    b.m_pos = pos;
    b.m_start = pos;
    b.m_vel = vel;
    b.m_spin = spin;
    b.m_phase = vel.y > 0.3f ? BallPhaseE::FLIGHT : BallPhaseE::ROLL;
}

void stepBall( BallS &b, const BallWorldS &w, float dt, std::vector<BallEventS> *events )
{
    if ( b.m_phase != BallPhaseE::FLIGHT && b.m_phase != BallPhaseE::ROLL ) return;
    b.m_time += dt;
    const bool    things = w.m_terrain && !w.m_terrain->obstacles().empty();   // a feast's things (none: nothing below changes)
    const Vector3 before = b.m_pos;
    if ( w.m_terrain )
    {
        const Vector2 lo = w.m_terrain->gridMin(), hi = w.m_terrain->gridMax();
        if ( b.m_pos.x < lo.x || b.m_pos.z < lo.y || b.m_pos.x > hi.x || b.m_pos.z > hi.y )
        {
            b.m_phase = BallPhaseE::OUT;
            emit( events, BallEventE::OUT, b.m_pos, 0.0f, SurfaceE::OB );
            return;
        }
    }

    if ( b.m_phase == BallPhaseE::FLIGHT )
    {
        // The air: drag and the Magnus lift against the air's own motion.
        const float   ground = groundAt( w, b.m_pos.x, b.m_pos.z );
        const Vector3 air = w.m_wind ? w.m_wind->at( w.m_windTime + b.m_time, b.m_pos.y - ground ) * w.m_windScale
                                     : Vector3{ 0, 0, 0 };
        const Vector3 rel = b.m_vel - air;
        const float   speed = Vector3Length( rel );
        Vector3       acc = { 0.0f, -Gravity, 0.0f };
        if ( speed > 0.1f )
        {
            const float omega = Vector3Length( b.m_spin );
            const float sp = BallRadius * omega / speed;
            const float cd = 0.22f + 0.12f * std::min( sp, 0.4f );
            const float cl = 0.33f * sp / ( 0.1f + sp );
            const float q = 0.5f * AirDensity * BallArea * speed * speed / BallMass;
            acc = acc - rel * ( q * cd / speed );
            if ( omega > 1e-3f )
            {
                const Vector3 lift = Vector3CrossProduct( b.m_spin, rel );
                const float   l = Vector3Length( lift );
                if ( l > 1e-6f ) acc = acc + lift * ( q * cl / l );
            }
        }
        b.m_vel = b.m_vel + acc * dt;
        b.m_pos = b.m_pos + b.m_vel * dt;
        b.m_spin = b.m_spin * std::exp( -SpinDecay * dt );
        b.m_apex = std::max( b.m_apex, b.m_pos.y - b.m_start.y );
        treeContacts( b, w, dt, true, events );
        if ( things ) obstacleStep( b, w, before, dt, false, events );

        // The flagstick.
        if ( w.m_flagstick && w.m_terrain )
        {
            const float dx = b.m_pos.x - w.m_pin.x, dz = b.m_pos.z - w.m_pin.z, d = std::sqrt( dx * dx + dz * dz );
            if ( d < 0.0125f + BallRadius && b.m_pos.y < w.m_pin.y + FlagHeight && b.m_pos.y > w.m_pin.y && d > 1e-4f )
            {
                const Vector3 n = { dx / d, 0.0f, dz / d };
                const float   vn = Vector3DotProduct( b.m_vel, n );
                if ( vn < 0.0f )
                {
                    b.m_vel = ( b.m_vel - n * ( 1.3f * vn ) ) * 0.55f;
                    emit( events, BallEventE::FLAGSTICK, b.m_pos, -vn / 20.0f, SurfaceE::PUTTING_GREEN );
                }
            }
        }

        // Water.
        if ( w.m_terrain )
        {
            const float level = w.m_terrain->waterLevelAt( b.m_pos.x, b.m_pos.z );
            if ( level > Terrain::NoWater && b.m_pos.y - BallRadius <= level )
            {
                b.m_phase = BallPhaseE::WATER;
                b.m_splash = b.m_pos;
                emit( events, BallEventE::SPLASH, b.m_pos, Vector3Length( b.m_vel ) / 30.0f, SurfaceE::WATER );
                return;
            }
        }

        // The ground.
        const float h = groundAt( w, b.m_pos.x, b.m_pos.z );
        if ( b.m_pos.y - BallRadius <= h )
        {
            const SurfaceE       s = surfaceAt( w, b.m_pos.x, b.m_pos.z );
            const SurfacePropsS &p = surfaceProps( s );
            const Vector3        n = normalAt( w, b.m_pos.x, b.m_pos.z );
            b.m_pos.y = h + BallRadius;
            // Straight into the cup.
            if ( w.m_terrain )
            {
                const float dx = b.m_pos.x - w.m_pin.x, dz = b.m_pos.z - w.m_pin.z;
                if ( dx * dx + dz * dz < CupRadius * CupRadius && Vector3Length( b.m_vel ) < 14.0f )
                {
                    b.m_phase = BallPhaseE::HOLED;
                    b.m_pos = { w.m_pin.x, w.m_pin.y - 0.06f, w.m_pin.z };
                    b.m_vel = { 0, 0, 0 };
                    if ( !b.m_landed ) b.m_landing = b.m_pos;
                    b.m_landed = true;
                    emit( events, BallEventE::HOLED, b.m_pos, 1.0f, SurfaceE::PUTTING_GREEN );
                    return;
                }
            }
            const float vn = Vector3DotProduct( b.m_vel, n );
            if ( vn < 0.0f )
            {
                Vector3       vt = b.m_vel - n * vn;
                const float   vts = Vector3Length( vt );
                const Vector3 f = vts > 1e-4f ? vt * ( 1.0f / vts ) : Vector3{ 0, 0, 0 };
                // Backspin about the axis across the direction of travel.
                const Vector3 across = vts > 1e-4f ? Vector3Normalize( Vector3CrossProduct( f, n ) ) : Vector3{ 1, 0, 0 };
                const float   back = Vector3DotProduct( b.m_spin, across );
                const float   e = p.m_restitution * weatherOnGround( s ).x / ( 1.0f + std::fabs( vn ) * 0.025f );   // weather hook
                // The turf gives and takes some of the speed; then friction works against the slip of the ball's lowest
                // point until it grips and rolls. Backspin makes it slip forward, so it checks; what friction takes
                // from the speed it also takes from the spin, so the next bounces do not pull again.
                const float  bite = TurfBite * p.m_spinGrip;
                float        along = vts * ( 1.0f - 0.7f * p.m_impactGrip );
                const float  rim = back * BallRadius * bite;
                const float  slip = along + rim;
                const float  push = std::min( TurfFriction * ( 1.0f + e ) * -vn, 2.0f / 7.0f * std::fabs( slip ) );
                along -= slip > 0.0f ? push : -push;
                // It never runs back by itself: only a wedge with backspin asked for (far more than any club gives
                // alone) draws back a step or two.
                const float  asked = back * BallRadius - 27.0f;
                const float  least = asked > 0.0f ? -std::min( 0.09f * asked, 1.2f ) : 0.0f;
                along = std::max( along, least );
                vt = f * along;
                b.m_vel = vt - n * ( vn * e );
                const float  left = bite > 0.01f ? ( rim - ( slip > 0.0f ? 2.5f : -2.5f ) * push ) / ( BallRadius * bite ) : back;
                b.m_spin = ( b.m_spin + across * ( ( back > 0.0f ? clampf( left, 0.0f, back ) : left ) - back ) ) * 0.6f;
                const float strength = -vn / 25.0f;
                if ( !b.m_landed )
                {
                    b.m_landed = true;
                    b.m_landing = b.m_pos;
                    emit( events, BallEventE::LAND, b.m_pos, strength, s );
                }
                else if ( -vn > 1.0f )
                    emit( events, BallEventE::BOUNCE, b.m_pos, strength, s );
                ++b.m_bounces;
                if ( -vn * e < 0.55f ) b.m_phase = BallPhaseE::ROLL;
            }
            else
                b.m_phase = BallPhaseE::ROLL;
            if ( b.m_phase == BallPhaseE::ROLL ) b.m_vel = b.m_vel - n * Vector3DotProduct( b.m_vel, n );
        }
        if ( b.m_time > 40.0f ) b.m_phase = BallPhaseE::REST;
        return;
    }

    // Rolling: on the surface, pulled down the slope, held back by the grass.
    const SurfaceE       s = surfaceAt( w, b.m_pos.x, b.m_pos.z );
    const SurfacePropsS &p = surfaceProps( s );
    if ( s == SurfaceE::WATER && w.m_terrain )
    {
        const float level = w.m_terrain->waterLevelAt( b.m_pos.x, b.m_pos.z );
        if ( level > Terrain::NoWater )
        {
            b.m_phase = BallPhaseE::WATER;
            b.m_splash = b.m_pos;
            emit( events, BallEventE::SPLASH, b.m_pos, 0.2f, SurfaceE::WATER );
            return;
        }
    }
    const Vector3 n = normalAt( w, b.m_pos.x, b.m_pos.z );
    Vector3       v = b.m_vel - n * Vector3DotProduct( b.m_vel, n );
    const Vector3 g = { 0.0f, -Gravity, 0.0f };
    const Vector3 slope = ( g - n * Vector3DotProduct( g, n ) ) * ( 5.0f / 7.0f );
    const float   speed = Vector3Length( v );
    const float   rr = p.m_rolling * weatherOnGround( s ).y;   // weather hook
    if ( speed < 0.04f && Vector3Length( slope ) < rr )
    {
        b.m_vel = { 0, 0, 0 };
        b.m_spin = { 0, 0, 0 };
        b.m_phase = BallPhaseE::REST;
        emit( events, BallEventE::REST, b.m_pos, 0.0f, s );
        return;
    }
    Vector3 nv = v + slope * dt;
    if ( speed > 1e-4f )
    {
        // A ball out of the air does not roll yet but skids over the short grass, which takes the speed quickly.
        const bool  turf = s == SurfaceE::PUTTING_GREEN || s == SurfaceE::FRINGE;
        const float skid = b.m_landed && turf ? Skid * std::max( speed - SkidSpeed, 0.0f ) : 0.0f;
        const float brake = ( rr * dyingPutt( b, w, v, s, rr ) + skid ) * dt;
        const float ns = Vector3Length( nv );
        nv = ns > brake ? nv * ( ( ns - brake ) / ns ) : Vector3{ 0, 0, 0 };
    }
    b.m_vel = nv;
    b.m_spin = b.m_spin * std::exp( -4.0f * dt );
    b.m_pos = b.m_pos + b.m_vel * dt;
    b.m_pos.y = groundAt( w, b.m_pos.x, b.m_pos.z ) + BallRadius;
    treeContacts( b, w, dt, false, events );
    if ( things )
    {
        const bool rests = obstacleStep( b, w, before, dt, true, events );
        b.m_pos.y = groundAt( w, b.m_pos.x, b.m_pos.z ) + BallRadius;
        if ( rests )
        {
            b.m_vel = { 0, 0, 0 };
            b.m_spin = { 0, 0, 0 };
            b.m_phase = BallPhaseE::REST;
            emit( events, BallEventE::REST, b.m_pos, 0.0f, s );
            return;
        }
    }
    cupContact( b, w, events );
    if ( b.m_time > 60.0f ) b.m_phase = BallPhaseE::REST;
}

void simulateBall( BallS &b, const BallWorldS &w, float dt, std::vector<Vector3> *path, float maxTime )
{
    int k = 0;
    if ( path ) path->push_back( b.m_pos );
    while ( ( b.m_phase == BallPhaseE::FLIGHT || b.m_phase == BallPhaseE::ROLL ) && b.m_time < maxTime )
    {
        stepBall( b, w, dt, nullptr );
        if ( path && ( ++k % 6 ) == 0 ) path->push_back( b.m_pos );
    }
    if ( path ) path->push_back( b.m_pos );
}

float flatCarry( float speed, float launch, float spinRpm )
{
    const float a = launch * DegToRad;
    BallS       b;
    launchBall( b, { 0, BallRadius, 0 }, { 0.0f, speed * std::sin( a ), speed * std::cos( a ) },
                spinVector( { 0, 0, 1 }, spinRpm * 2.0f * Pi / 60.0f, 0.0f ) );
    b.m_phase = BallPhaseE::FLIGHT;
    BallWorldS w;
    while ( b.m_phase == BallPhaseE::FLIGHT && !b.m_landed && b.m_time < 20.0f ) stepBall( b, w, PhysicsStep, nullptr );
    return b.m_landing.z;
}

}   // namespace evergreen
