/**
 * @file Sim_Holes.cpp
 * @brief The holes suite: every hole of every course is sound (tee and green dry, the fairway reachable, sane
 *        heights) and the computer plays it in at most par + 2 on average, never stuck.
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Clubs.h"
#include "Course.h"
#include "Sim.h"

#include <cmath>

namespace evergreen
{

namespace
{

/**
 * @brief Plays a hole with the computer.
 * @param[in] t      the hole
 * @param[in] skill  its skill
 * @param[in] seed   the wind's and the errors' seed
 * @param[out] log   for a line per shot when asked
 * @param[in] trace  print each shot
 * @return strokes (pickupAt() when it never holed out)
 */
int playHole( const Terrain &t, float skill, unsigned seed, SimLog &log, bool trace )
{
    HolePlay play;
    play.start( t, seed );
    Autopilot        pilot( skill, seed * 13u + 1u );
    const CharacterS golfer = averageCharacter();
    const DifficultyS diff = difficultyFor( 1 );
    while ( !play.finished() )
    {
        const ShotPlanS    plan = pilot.plan( play, golfer );
        const float        window = meterWindow( plan.m_setup, golfer, play.lie(), diff );
        const SwingResultS sw = pilot.swing( plan, window );
        const SurfaceE     from = play.lie();
        const Vector3      before = play.ballPos();
        play.hit( computeLaunch( plan.m_setup, sw, golfer, from ) );
        OutcomeE o = OutcomeE::NONE;
        for ( int i = 0; i < 60 * 70 && o == OutcomeE::NONE; ++i ) o = play.update( 1.0f / 60.0f, nullptr );
        if ( trace )
            log.info( "  %-3s %-6s from %-9s %5.1f m -> %-9s %5.1f m to the pin (error %+.2f, outcome %d)",
                      club( plan.m_setup.m_club ).m_short, shotTypeName( plan.m_setup.m_type ), surfaceName( from ),
                      Vector3Distance( before, play.ballPos() ), surfaceName( play.lie() ), play.distanceToPin(), sw.m_error,
                      static_cast<int>( o ) );
        if ( o == OutcomeE::NONE ) break;   // never came to rest: stuck
    }
    return play.finished() && play.holed() ? play.strokes() : play.pickupAt();
}

void holesSuite( SimLog &log, unsigned seed )
{
    for ( int ci = 0; ci < courseCount(); ++ci )
    {
        const CourseSpecS &c = course( ci );
        log.info( "course %s: %d holes", c.m_nameEn.c_str(), static_cast<int>( c.m_holes.size() ) );
        for ( size_t hi = 0; hi < c.m_holes.size(); ++hi )
        {
            const HoleSpecS &h = c.m_holes[hi];
            Terrain          t;
            t.build( h );
            log.info( "hole %d %s, par %d, %.0f m, %d trees", static_cast<int>( hi + 1 ), h.m_nameEn.c_str(), h.m_par,
                      holeLength( h ), static_cast<int>( t.trees().size() ) );
            const Vector3 tee = t.tee(), pin = t.pin();
            log.check( t.surfaceAt( tee.x, tee.z ) == SurfaceE::TEE, "tee box under the tee" );
            bool dry = true;
            for ( float a = 0.0f; a < 6.3f; a += 0.5f )
                dry = dry && t.surfaceAt( tee.x + 4.0f * std::cos( a ), tee.z + 4.0f * std::sin( a ) ) != SurfaceE::WATER;
            log.check( dry, "no water within 4 m of the tee" );
            const Vector2 gc = h.m_green.m_centre;
            log.check( t.surfaceAt( pin.x, pin.z ) == SurfaceE::PUTTING_GREEN && t.surfaceAt( gc.x, gc.y ) == SurfaceE::PUTTING_GREEN,
                       "pin and green's middle on the green" );
            dry = true;
            for ( float a = 0.0f; a < 6.3f; a += 0.3f )
                for ( float r : { 1.0f, 3.0f, 5.0f } )
                    dry = dry && t.surfaceAt( pin.x + r * std::cos( a ), pin.z + r * std::sin( a ) ) != SurfaceE::WATER;
            log.check( dry, "no water within 5 m of the pin" );
            const Vector2 range = t.heightRange();
            log.check( std::isfinite( range.x ) && std::isfinite( range.y ) && range.y - range.x < 60.0f,
                       "heights sane (%.1f .. %.1f m)", range.x, range.y );
            // The green is puttable: no slope above 5 % within 3 m of the pin.
            float steep = 0.0f;
            for ( float dx = -3.0f; dx <= 3.0f; dx += 1.0f )
                for ( float dz = -3.0f; dz <= 3.0f; dz += 1.0f )
                {
                    const Vector3 n = t.normalAt( pin.x + dx, pin.z + dz );
                    steep = std::max( steep, std::sqrt( n.x * n.x + n.z * n.z ) / n.y );
                }
            log.check( steep < 0.05f, "the pin area is puttable (steepest %.1f %%)", steep * 100.0f );
            // The fairway (or on a par 3 the green) is reachable from the tee by the best computer golfer.
            {
                HolePlay play;
                play.start( t, seed );
                Autopilot       best( 1.0f, seed );
                const ShotPlanS p = best.plan( play, averageCharacter() );
                const SurfaceE  s = p.m_restLie;
                const bool      ok = h.m_par == 3 ? ( s == SurfaceE::PUTTING_GREEN || s == SurfaceE::FRINGE )
                                                  : ( s == SurfaceE::FAIRWAY || s == SurfaceE::SEMIROUGH || s == SurfaceE::PUTTING_GREEN );
                log.check( ok, "the tee shot can reach the %s (%s with %s ends on %s)", h.m_par == 3 ? "green" : "fairway",
                           club( p.m_setup.m_club ).m_short, shotTypeName( p.m_setup.m_type ), surfaceName( s ) );
            }
            // The computer plays it: par + 2 at most on average, never stuck.
            const int   rounds = 6;
            int         sum = 0, worst = 0, picked = 0;
            for ( int r = 0; r < rounds; ++r )
            {
                const int s = playHole( t, 0.65f, seed * 101u + r * 7u + 1u, log, r == 0 );
                sum += s;
                worst = std::max( worst, s );
                picked += s >= h.m_par + 5;
            }
            const float avg = static_cast<float>( sum ) / rounds;
            log.check( avg <= h.m_par + 2.0f, "the computer averages %.2f on this par %d (worst %d)", avg, h.m_par, worst );
            log.check( picked == 0, "the computer always holes out (%d picked up)", picked );
        }
    }
}

const SimSuiteRegistrarS g_holes( "holes", &holesSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
