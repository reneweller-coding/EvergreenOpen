/**
 * @file Sim_Holes.cpp
 * @brief The holes suite: every hole of every course is sound (tee and green dry, the fairway reachable, sane
 *        heights) and a strong computer golfer (the pro level) plays it in at most par + 2 on average, never stuck.
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Clubs.h"
#include "Course.h"
#include "Sim.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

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

/** @brief One row of the report table. */
struct RowS
{
    std::string m_name;   ///< the hole's name
    int         m_par;    ///< its par
    float       m_len;    ///< its length (m)
    float       m_avg;    ///< the computer's average
    int         m_worst;  ///< its worst
};

/**
 * @brief The checks on how the hole sits in its terrain and on what stands where.
 * @param[in,out] log  the log
 * @param[in]     t    the built hole
 */
void layoutChecks( SimLog &log, const Terrain &t )
{
    const HoleSpecS &h = t.hole();
    // Everything that is played lies well inside the grid and inside the out-of-bounds line.
    const Vector2 lo = t.gridMin(), hi = t.gridMax();
    bool          inside = true;
    auto          within = [&]( Vector2 p, Vector2 r ) { return p.x - r.x > lo.x + 20.0f && p.x + r.x < hi.x - 20.0f && p.y - r.y > lo.y + 20.0f && p.y + r.y < hi.y - 20.0f; };
    for ( const FairwayPointS &f : h.m_fairway ) inside = inside && within( f.m_pos, { 0.0f, 0.0f } );
    for ( const std::vector<FairwayPointS> &alt : h.m_altFairways )
        for ( const FairwayPointS &f : alt ) inside = inside && within( f.m_pos, { 0.0f, 0.0f } );
    inside = inside && within( h.m_green.m_centre, h.m_green.m_radii );
    for ( const BunkerS &b : h.m_bunkers ) inside = inside && within( b.m_centre, b.m_radii );
    for ( const PondS &p : h.m_ponds ) inside = inside && within( p.m_centre, p.m_radii );
    log.check( inside, "the hole fits inside its terrain with a margin" );
    // The green, the tee and the bunkers are not out of bounds.
    bool          inBounds = t.surfaceAt( t.tee().x, t.tee().z ) != SurfaceE::OB;
    const Vector2 gc = h.m_green.m_centre;
    const float   gr = std::max( h.m_green.m_radii.x, h.m_green.m_radii.y ) + 3.0f;
    for ( float a = 0.0f; a < 6.3f; a += 0.4f )
        inBounds = inBounds && t.surfaceAt( gc.x + gr * std::cos( a ), gc.y + gr * std::sin( a ) ) != SurfaceE::OB;
    for ( const BunkerS &b : h.m_bunkers ) inBounds = inBounds && t.surfaceAt( b.m_centre.x, b.m_centre.y ) != SurfaceE::OB;
    log.check( inBounds, "tee, green and bunkers are inside the out-of-bounds line" );
    // No tree on the fairway, the green, a tee, in a bunker or in the water, none close to the tee or the pin.
    int onPlay = 0, nearTee = 0;
    for ( const TreeS &tr : t.trees() )
    {
        const SurfaceE s = t.surfaceAt( tr.m_pos.x, tr.m_pos.z );
        if ( s == SurfaceE::FAIRWAY || s == SurfaceE::PUTTING_GREEN || s == SurfaceE::FRINGE || s == SurfaceE::TEE ||
             s == SurfaceE::BUNKER || s == SurfaceE::WATER )
            ++onPlay;
        if ( Vector2Distance( { tr.m_pos.x, tr.m_pos.z }, { t.tee().x, t.tee().z } ) < 8.0f ||
             Vector2Distance( { tr.m_pos.x, tr.m_pos.z }, { t.pin().x, t.pin().z } ) < 12.0f )
            ++nearTee;
    }
    log.check( onPlay == 0 && nearTee == 0, "no trees on the fairway, green, tee, sand or water (%d), none by the tee or pin (%d)", onPlay, nearTee );
    // Decor spots lie on dry ground, except the ones that belong to water.
    int wet = 0;
    for ( const DecorSpotS &d : h.m_decor )
    {
        const bool waterKind = d.m_kind == "ducks" || d.m_kind == "pond_bank" || d.m_kind == "heron" || d.m_kind == "bridge";
        const SurfaceE s = t.surfaceAt( d.m_pos.x, d.m_pos.y );
        if ( !waterKind && ( s == SurfaceE::WATER || s == SurfaceE::OB || s == SurfaceE::BUNKER ) ) ++wet;
    }
    log.check( wet == 0, "decor spots stand on dry ground (%d do not)", wet );
    // A river or the sea is one sheet: the same level all along its middle, no gaps, and banks without cliffs.
    for ( size_t bi = 0; bi < h.m_bands.size(); ++bi )
    {
        const WaterBandS &band = h.m_bands[bi];
        const float       level = t.bandLevel( bi );
        int               steps = 0, gaps = 0, cliffs = 0, shores = 0;
        float             steepest = 0.0f;
        for ( size_t k = 1; k < band.m_path.size(); ++k )
        {
            const Vector2 a = band.m_path[k - 1].m_pos, b = band.m_path[k].m_pos;
            const Vector2 dir = Vector2Normalize( b - a ), left = { dir.y, -dir.x };
            for ( float s = 0.0f; s < Vector2Distance( a, b ); s += 3.0f )
            {
                const Vector2 p = a + dir * s;
                if ( p.x < lo.x + 6.0f || p.y < lo.y + 6.0f || p.x > hi.x - 6.0f || p.y > hi.y - 6.0f ) continue;
                const float lv = t.waterLevelAt( p.x, p.y );
                if ( lv <= Terrain::NoWater * 0.5f ) ++gaps;
                else if ( std::fabs( lv - level ) > 0.01f ) ++steps;
                for ( float side : { 1.0f, -1.0f } )
                {
                    // Out from the middle to the shore, then the bank's slope over the next metres.
                    float r = 0.0f;
                    while ( r < 150.0f && t.surfaceAt( p.x + left.x * side * r, p.y + left.y * side * r ) == SurfaceE::WATER ) r += 0.5f;
                    const Vector2 q0 = p + left * ( side * ( r + 0.5f ) ), q1 = p + left * ( side * ( r + 4.0f ) );
                    if ( r >= 150.0f || q1.x < lo.x + 2.0f || q1.y < lo.y + 2.0f || q1.x > hi.x - 2.0f || q1.y > hi.y - 2.0f ) continue;
                    const float slope = std::fabs( t.heightAt( q1.x, q1.y ) - t.heightAt( q0.x, q0.y ) ) / 3.5f;
                    steepest = std::max( steepest, slope );
                    ++shores;
                    cliffs += slope > 0.7f;
                }
            }
        }
        log.check( steps == 0 && gaps == 0, "water band %d: one level all along (%.2f m; %d steps, %d gaps)", static_cast<int>( bi ) + 1, level, steps, gaps );
        log.check( cliffs * 50 <= shores, "water band %d: banks without cliffs (%d of %d steeper than 70 %%, steepest %.0f %%)", static_cast<int>( bi ) + 1,
                   cliffs, shores, steepest * 100.0f );
    }
}

void holesSuite( SimLog &log, unsigned seed )
{
    for ( int ci = 0; ci < courseCount(); ++ci )
    {
        if ( !simCourse( ci ) ) continue;
        const CourseSpecS &c = course( ci );
        log.info( "course %s: %d holes", c.m_nameEn.c_str(), static_cast<int>( c.m_holes.size() ) );
        std::vector<RowS> rows;
        int               parSum = 0;
        float             lenSum = 0.0f;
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
                                                  : ( s == SurfaceE::FAIRWAY || s == SurfaceE::SEMIROUGH || s == SurfaceE::PUTTING_GREEN || ( h.m_master.m_on && s == SurfaceE::FRINGE ) );   // (a master hole's green in reach)
                log.check( ok, "the tee shot can reach the %s (%s with %s ends on %s)", h.m_par == 3 ? "green" : "fairway",
                           club( p.m_setup.m_club ).m_short, shotTypeName( p.m_setup.m_type ), surfaceName( s ) );
            }
            // The computer plays it: par + 2 at most on average, never stuck.
            const int   rounds = 6;
            int         sum = 0, worst = 0, picked = 0;
            for ( int r = 0; r < rounds; ++r )
            {
                const int s = playHole( t, skillOf( SkillLevelE::PRO ), seed * 101u + r * 7u + 1u, log, r == 0 || std::getenv( "EVERGREEN_TRACE" ) != nullptr );
                sum += s;
                worst = std::max( worst, s );
                picked += s >= h.m_par + 5;
            }
            const float avg = static_cast<float>( sum ) / rounds;
            log.check( avg <= h.m_par + 2.0f, "the computer averages %.2f on this par %d (worst %d)", avg, h.m_par, worst );
            log.check( picked == 0, "the computer always holes out (%d picked up)", picked );
            layoutChecks( log, t );
            rows.push_back( { h.m_nameEn, h.m_par, holeLength( h ), avg, worst } );
            parSum += h.m_par;
            lenSum += holeLength( h );
        }
        std::printf( "\n  %s: hole, name, par, length, computer's average (worst)\n", c.m_nameEn.c_str() );
        for ( size_t i = 0; i < rows.size(); ++i )
            std::printf( "  %2d  %-18s par %d  %4.0f m  %.2f (%d)\n", static_cast<int>( i + 1 ), rows[i].m_name.c_str(), rows[i].m_par,
                         rows[i].m_len, rows[i].m_avg, rows[i].m_worst );
        std::printf( "  total par %d, %.0f m over %d holes\n\n", parSum, lenSum, static_cast<int>( rows.size() ) );
        if ( c.m_holes.size() == 18 ) log.check( parSum >= 70 && parSum <= 72, "an 18-hole course has par 70 to 72 (%d)", parSum );
    }
}

const SimSuiteRegistrarS g_holes( "holes", &holesSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
