/**
 * @file Sim_Roll.cpp
 * @brief The roll suite: what the ball does on the ground -- it never runs back by itself, a putt at the mark's power
 *        gets to the hole, in rain and uphill too.
 * @author Rene Weller
 */
#include "Ball.h"
#include "Characters.h"
#include "Clubs.h"
#include "Shot.h"
#include "Sim.h"
#include "Surface.h"
#include "Course.h"
#include "Rng.h"
#include "Round.h"
#include "Terrain.h"
#include "Weather.h"
#include "Wind.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace evergreen
{

namespace
{

/**
 * @brief A shot on flat ground of one kind (no terrain: fairway).
 * @return x: where it landed, y: where it came to rest, z: the furthest point (m down the line)
 */
Vector3 fly( int c, ShotTypeE type, float power, float impactY, SurfaceE ground )
{
    ShotSetupS s;
    s.m_club = c;
    s.m_type = type;
    s.m_impact = { 0.0f, impactY };
    SwingResultS r;
    r.m_power = power;
    const BallLaunchS l = computeLaunch( s, r, averageCharacter(), SurfaceE::FAIRWAY );
    BallS             b;
    launchBall( b, { 0, BallRadius, 0 }, l.m_vel, l.m_spin );
    BallWorldS w;
    w.m_flat = ground;
    float      far = 0.0f;
    while ( ( b.m_phase == BallPhaseE::FLIGHT || b.m_phase == BallPhaseE::ROLL ) && b.m_time < 60.0f )
    {
        stepBall( b, w, PhysicsStep, nullptr );
        far = std::max( far, b.m_pos.z );
    }
    return { b.m_landing.z, b.m_pos.z, far };
}

/**
 * @brief Putts and approaches at the mark's power on every hole: where they end.
 * @param[in] log      the log
 * @param[in] weather  the round's weather
 * @param[in] help     the help at the cup
 */
/** @brief The terrains, built once. */
std::vector<std::unique_ptr<Terrain>> &terrains()
{
    static std::vector<std::unique_ptr<Terrain>> t;
    if ( t.empty() )
        for ( int c = 0; c < courseCount(); ++c )
            for ( std::size_t h = 0; h < course( c ).m_holes.size(); h += 2 )
            {
                t.push_back( std::make_unique<Terrain>() );
                t.back()->build( course( c ).m_holes[h] );
            }
    return t;
}

void greens( SimLog &log, WeatherE weather, float help )
{
    ConditionsS wet;
    if ( weather == WeatherE::SUMMER_RAIN ) wet.m_roll = 1.25f, wet.m_bounce = 0.86f;
    setActiveConditions( wet );
    Rng   rng( 11u );
    int   putts = 0, holed = 0, missed = 0, shy = 0, shots = 0, back = 0, close = 0;
    int   aimed = 0, aimedIn = 0, breaking = 0, breakingIn = 0;
    float off = 0.0f, worst = 0.0f;
        for ( const auto &tp : terrains() )
        {
            Terrain &t = *tp;
            HolePlay play;
            play.start( t, 5 );
            BallWorldS w = play.world();
            const Vector3 pin = t.pin();
            for ( int k = 0; k < 8; ++k )
            {
                // A putt from somewhere on the green, struck a little off in power and line, as a player does.
                const float   a = rng.range( -Pi, Pi ), d = rng.range( 1.0f, 8.0f );
                const Vector3 at = { pin.x + std::sin( a ) * d, 0.0f, pin.z + std::cos( a ) * d };
                if ( t.surfaceAt( at.x, at.z ) != SurfaceE::PUTTING_GREEN ) continue;
                ShotSetupS s;
                s.m_club = putterIndex();
                s.m_type = ShotTypeE::PUTT;
                s.m_aim = std::atan2( pin.x - at.x, pin.z - at.z );
                const Vector3 ball = { at.x, t.heightAt( at.x, at.z ) + BallRadius, at.z };
                PinPowerS     p;
                for ( s.m_puttRange = puttRangeFor( d );; s.m_puttRange = puttRangeFor( s.m_puttRange + 0.1f ) )
                {
                    p = powerToPin( w, ball, s, averageCharacter(), SurfaceE::PUTTING_GREEN );
                    if ( p.m_power < 0.86f || s.m_puttRange > 44.0f ) break;
                }
                // It is aimed as a player reads it (the aim point assist's reading): at the point from which the slope
                // brings it to the hole.
                const PuttAimS aim = puttAimPoint( w, ball, s, averageCharacter(), p.m_power );
                s.m_aim = aim.m_aim;
                {
                    // Aimed at the point and struck at the mark's power without a fault, it drops (no help at the cup).
                    SwingResultS clean;
                    clean.m_power = p.m_power;
                    const BallLaunchS l = computeLaunch( s, clean, averageCharacter(), SurfaceE::PUTTING_GREEN );
                    BallS             b;
                    launchBall( b, ball, l.m_vel, l.m_spin );
                    BallWorldS live = w;
                    live.m_cupHelp = 0.0f;
                    live.m_flagstick = false;
                    simulateBall( b, live, PhysicsStep, nullptr );
                    ++aimed;
                    if ( b.m_phase == BallPhaseE::HOLED ) ++aimedIn;
                    if ( aim.m_break > 0.15f ) ++breaking, breakingIn += b.m_phase == BallPhaseE::HOLED ? 1 : 0;
                }
                SwingResultS r;
                r.m_power = clampf( p.m_power * ( 1.0f + rng.range( -0.06f, 0.06f ) ), 0.02f, 1.0f );
                r.m_error = rng.range( -0.4f, 0.4f );
                const BallLaunchS l = computeLaunch( s, r, averageCharacter(), SurfaceE::PUTTING_GREEN );
                BallS             b;
                launchBall( b, ball, l.m_vel, l.m_spin );
                BallWorldS live = w;
                live.m_cupHelp = help;
                live.m_flagstick = false;
                simulateBall( b, live, PhysicsStep, nullptr );
                ++putts;
                if ( b.m_phase == BallPhaseE::HOLED )
                {
                    ++holed;
                    continue;
                }
                ++missed;
                const PinOffsetS o = pinOffset( ball, pin, b.m_pos );
                if ( o.m_along < 0.0f && o.m_along > -0.6f ) ++shy;
            }
            for ( int c2 : { 6, 9, 11 } )
            {
                // An approach from where this club reaches with 80 %, along the hole's last line.
                const Vector3 from = t.tee();
                const float   yaw = std::atan2( pin.x - from.x, pin.z - from.z ), d = club( c2 ).m_carry * 0.8f;
                const Vector3 at = { pin.x - std::sin( yaw ) * d, 0.0f, pin.z - std::cos( yaw ) * d };
                if ( isPenalty( t.surfaceAt( at.x, at.z ) ) ) continue;
                ShotSetupS s;
                s.m_club = c2;
                s.m_aim = yaw;
                const Vector3   ball = { at.x, t.heightAt( at.x, at.z ) + BallRadius, at.z };
                w.m_windScale = 0.0f;
                const PinPowerS p = powerToPin( w, ball, s, averageCharacter(), SurfaceE::FAIRWAY );
                if ( !p.m_reach ) continue;
                SwingResultS r;
                r.m_power = p.m_power;
                const BallLaunchS l = computeLaunch( s, r, averageCharacter(), SurfaceE::FAIRWAY );
                BallS             b;
                launchBall( b, ball, l.m_vel, l.m_spin );
                BallWorldS live = w;
                live.m_trees = false;
                live.m_flagstick = false;
                simulateBall( b, live, PhysicsStep, nullptr );
                if ( b.m_phase != BallPhaseE::REST && b.m_phase != BallPhaseE::HOLED ) continue;
                ++shots;
                const float ran = pinOffset( ball, b.m_landing, b.m_pos ).m_along;
                if ( ran < -1.0f ) ++back, worst = std::min( worst, ran );
                const float e = Vector2Distance( { b.m_pos.x, b.m_pos.z }, { pin.x, pin.z } );
                off += e;
                if ( e < 4.0f ) ++close;
            }
        }
    setActiveConditions( ConditionsS{} );
    std::printf( "  %s, help %.2f: %d putts 1-8 m, %d holed, %d missed, of them %d died less than 0.6 m short\n", weatherName( static_cast<int>( weather ) ), help,
                 putts, holed, missed, shy );
    std::printf( "  %d approaches at the mark: %.1f m off on average, %d within 4 m; %d ran back over 1 m (worst %.1f m)\n", shots, off / std::max( shots, 1 ),
                 close, back, worst );
    log.check( shy * 10 < putts, "putts at the mark seldom die just short (%d of %d)", shy, putts );
    std::printf( "  aimed at the aim point, struck at the mark: %d of %d holed (of them breaking over 15 cm: %d of %d)\n", aimedIn, aimed, breakingIn, breaking );
    log.check( aimedIn * 10 >= aimed * 9, "putts aimed at the aim point at the mark's power drop (%d of %d)", aimedIn, aimed );
    log.check( breakingIn * 10 >= breaking * 8, "breaking putts aimed at the aim point drop too (%d of %d)", breakingIn, breaking );
    log.check( back * 20 <= shots, "approaches do not run back, but for steep banks (%d of %d)", back, shots );
    log.check( close * 10 >= shots * 8, "the power mark brings approaches to the pin (%d of %d within 4 m)", close, shots );
}

/**
 * @brief The power mark knows the wind: shots at the mark into, with and across a steady wind on flat ground end near
 *        the pin; the same shots at a calm mark would not.
 * @param[in] log  the log
 */
void windMark( SimLog &log )
{
    int   near = 0, shots = 0, calmNear = 0;
    float worst = 0.0f;
    for ( int c : { 3, 6, 9 } )
        for ( float dir : { 0.0f, 90.0f, 180.0f } )
        {
            Wind wind;
            wind.steady( Vector3{ std::sin( dir * DegToRad ), 0.0f, std::cos( dir * DegToRad ) } * 6.0f );
            BallWorldS w;
            w.m_wind = &wind;
            w.m_trees = false;
            w.m_flagstick = false;
            const float d = club( c ).m_carry * 0.85f;
            w.m_pin = { 0.0f, 0.0f, d };
            ShotSetupS s;
            s.m_club = c;
            const Vector3 ball = { 0.0f, BallRadius, 0.0f };
            BallWorldS    calm = w;
            calm.m_windScale = 0.0f;
            auto end = [&]( float power )
            {
                SwingResultS r;
                r.m_power = power;
                const BallLaunchS l = computeLaunch( s, r, averageCharacter(), SurfaceE::FAIRWAY );
                BallS             b;
                launchBall( b, ball, l.m_vel, l.m_spin );
                BallWorldS live = w;
                live.m_pin = { 1e5f, 0.0f, 1e5f };
                simulateBall( b, live, PhysicsStep, nullptr );
                return pinOffset( ball, w.m_pin, b.m_pos ).m_along;
            };
            const PinPowerS p = powerToPin( w, ball, s, averageCharacter(), SurfaceE::FAIRWAY );
            const PinPowerS q = powerToPin( calm, ball, s, averageCharacter(), SurfaceE::FAIRWAY );
            if ( !p.m_reach || !q.m_reach ) continue;
            ++shots;
            const float e = end( p.m_power ), ec = end( q.m_power );
            worst = std::max( worst, std::fabs( e ) );
            if ( std::fabs( e ) < 4.0f ) ++near;
            if ( std::fabs( ec ) < 4.0f ) ++calmNear;
        }
    std::printf( "  wind 6 m/s: %d of %d shots at the mark within 4 m along the line (worst %.1f m); at a calm mark %d\n", near, shots, worst, calmNear );
    log.check( shots > 0 && near == shots, "the power mark carries the wind: %d of %d within 4 m", near, shots );
}

/** @brief The suite. */
void rollSuite( SimLog &log, unsigned int )
{
    std::printf( "  club            type   power   carry  run on the fairway, on the green, back\n" );
    for ( int c : { 0, 3, 6, 9, 11, 12 } )
        for ( ShotTypeE t : { ShotTypeE::NORMAL, ShotTypeE::LOB, ShotTypeE::CHIP } )
            for ( float p : { 0.5f, 1.0f } )
                for ( float i : { 0.0f, -1.0f } )
                {
                    if ( t != ShotTypeE::NORMAL && c < 9 ) continue;
                    const Vector3 f = fly( c, t, p, i, SurfaceE::FAIRWAY ), g = fly( c, t, p, i, SurfaceE::PUTTING_GREEN );
                    const float   back = std::max( f.z - f.y, g.z - g.y );
                    std::printf( "  %-14s  %-6s  %.1f %s %6.1f %6.1f %6.1f  %5.1f\n", club( c ).m_nameEn, shotTypeName( t ), p, i < 0 ? "B" : " ", f.x, f.y - f.x,
                                 g.y - g.x, back );
                    log.check( i < 0.0f ? back < 3.5f : back < 0.05f, "%s %s at %.0f %%%s does not run back (%.1f m)", club( c ).m_short, shotTypeName( t ),
                               p * 100.0f, i < 0.0f ? " with backspin" : "", back );
                }
    greens( log, WeatherE::CLEAR, 0.0f );
    greens( log, WeatherE::CLEAR, 0.75f );
    greens( log, WeatherE::SUMMER_RAIN, 0.75f );
    windMark( log );
}

const SimSuiteRegistrarS g_roll( "roll", &rollSuite );

}   // namespace

}   // namespace evergreen
