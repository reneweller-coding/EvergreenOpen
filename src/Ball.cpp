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
    return w.m_terrain ? w.m_terrain->surfaceAt( x, z ) : SurfaceE::FAIRWAY;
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
    return grass ? Vector2{ c.m_bounce, c.m_roll } : Vector2{ 1.0f, 1.0f };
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
        const float  trunkTop = t.m_height * ( t.m_conifer ? 0.3f : 0.42f );
        if ( y < trunkTop && dxz < t.m_trunk + BallRadius && dxz > 1e-4f )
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
        bool inCrown = false;
        if ( t.m_conifer )
        {
            const float y0 = t.m_height * 0.18f, y1 = t.m_height;
            if ( y > y0 && y < y1 ) inCrown = dxz < t.m_crown * ( y1 - y ) / ( y1 - y0 );
        }
        else
        {
            const float cy = t.m_height * 0.62f, ry = t.m_height * 0.40f;
            const float q = ( dxz * dxz ) / ( t.m_crown * t.m_crown ) + ( ( y - cy ) * ( y - cy ) ) / ( ry * ry );
            inCrown = q < 1.0f;
        }
        if ( inCrown ) inside = true;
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
 * @brief The cup while the ball rolls: it drops when slow enough for where it crosses, else it lips out.
 * @return it dropped
 */
bool cupContact( BallS &b, const BallWorldS &w, std::vector<BallEventS> *events )
{
    if ( !w.m_terrain ) return false;
    const float dx = b.m_pos.x - w.m_pin.x, dz = b.m_pos.z - w.m_pin.z;
    const float d = std::sqrt( dx * dx + dz * dz );
    if ( d > CupRadius + 0.01f )
    {
        b.m_lip = false;
        return false;
    }
    if ( d > CupRadius ) return false;
    const float speed = Vector3Length( b.m_vel );
    const float off = d / CupRadius;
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
                vt = vt * ( 1.0f - p.m_impactGrip );
                // Backspin bites (the ball checks, a high wedge even pulls back a little); topspin pushes it on.
                float along = Vector3DotProduct( vt, f ) - back * BallRadius * p.m_spinGrip * 0.45f;
                along = std::max( along, -1.6f );
                vt = f * along;
                b.m_vel = vt - n * ( vn * e );
                b.m_spin = b.m_spin * 0.45f;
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
        const float brake = rr * dt;
        const float ns = Vector3Length( nv );
        nv = ns > brake ? nv * ( ( ns - brake ) / ns ) : Vector3{ 0, 0, 0 };
    }
    b.m_vel = nv;
    b.m_spin = b.m_spin * std::exp( -4.0f * dt );
    b.m_pos = b.m_pos + b.m_vel * dt;
    b.m_pos.y = groundAt( w, b.m_pos.x, b.m_pos.z ) + BallRadius;
    treeContacts( b, w, dt, false, events );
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
