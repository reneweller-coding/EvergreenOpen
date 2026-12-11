/**
 * @file Sim_Balance.cpp
 * @brief The balance suite: the computer golfer at each skill level plays 18-hole rounds on every course; a table of
 *        course x level (average, best, worst against par, putts, chip-ins, greens in regulation) and the checks that
 *        the levels are in order and roughly where they belong (beginner +14..+20, club player +6..+10, good -1..+3,
 *        pro -6..-3; harder courses a little higher).
 *
 * Environment for calibrating: EVERGREEN_BALANCE_ROUNDS (rounds per course and level, default 8),
 * EVERGREEN_BALANCE_SKILLS ("0.1,0.4,..." instead of the four levels: only the table, no range checks),
 * EVERGREEN_BALANCE_COURSES ("0,3": only these), EVERGREEN_BALANCE_THREADS (default 4).
 *
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Characters.h"
#include "Clubs.h"
#include "Course.h"
#include "Sim.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace evergreen
{

namespace
{

/** @brief One round's sums. */
struct RoundSumS
{
    int m_strokes = 0;   ///< strokes
    int m_putts = 0;     ///< putts
    int m_chipIns = 0;   ///< holed from off the green (not the tee)
    int m_gir = 0;       ///< greens in regulation
    int m_onePutts = 0;  ///< holes with exactly one putt
    int m_picked = 0;    ///< picked up at the limit
    int m_stuck = 0;     ///< a ball never came to rest
};

/** @return a list of numbers from the environment, or the fallback */
template <typename T>
std::vector<T> envList( const char *name, const std::vector<T> &fallback )
{
    const char *e = std::getenv( name );
    if ( !e || !*e ) return fallback;
    std::vector<T>     v;
    std::stringstream  ss( e );
    std::string        item;
    while ( std::getline( ss, item, ',' ) )
        if ( !item.empty() ) v.push_back( static_cast<T>( std::atof( item.c_str() ) ) );
    return v.empty() ? fallback : v;
}

void balanceSuite( SimLog &log, unsigned seed )
{
    const bool               custom = std::getenv( "EVERGREEN_BALANCE_SKILLS" ) != nullptr;
    std::vector<float>       skills;
    for ( int l = 0; l < static_cast<int>( SkillLevelE::COUNT ); ++l ) skills.push_back( skillOf( static_cast<SkillLevelE>( l ) ) );
    skills = envList<float>( "EVERGREEN_BALANCE_SKILLS", skills );
    std::vector<int> all;
    for ( int c = 0; c < courseCount(); ++c ) all.push_back( c );
    const std::vector<int> courses = envList<int>( "EVERGREEN_BALANCE_COURSES", all );
    const int              rounds = std::max( 1, envList<int>( "EVERGREEN_BALANCE_ROUNDS", { 8 } )[0] );
    const int              threads = std::clamp( envList<int>( "EVERGREEN_BALANCE_THREADS", { 4 } )[0], 1, 16 );
    const int              ns = static_cast<int>( skills.size() );
    const CharacterS       golfer = averageCharacter();
    (void)club( 0 );   // the club table is calibrated once, before the threads

    // Jobs: one per course and hole (the terrain is built once), playing every level and round on it.
    struct JobS
    {
        int m_course, m_hole;
    };
    std::vector<JobS> jobs;
    for ( int c : courses )
        for ( int h = 0; h < static_cast<int>( course( c ).m_holes.size() ); ++h ) jobs.push_back( { c, h } );
    // results[course][skill][round]
    std::vector<std::vector<std::vector<RoundSumS>>> res( courseCount(), std::vector<std::vector<RoundSumS>>( ns, std::vector<RoundSumS>( rounds ) ) );
    std::vector<std::vector<std::vector<std::vector<RoundSumS>>>> perHole( jobs.size() );
    std::atomic<int> next{ 0 };
    auto             work = [&]()
    {
        for ( int j = next++; j < static_cast<int>( jobs.size() ); j = next++ )
        {
            const JobS      &job = jobs[j];
            const HoleSpecS &h = course( job.m_course ).m_holes[job.m_hole];
            Terrain          t;
            t.build( h );
            auto &out = perHole[j];
            out.assign( ns, std::vector<std::vector<RoundSumS>>( rounds, std::vector<RoundSumS>( 1 ) ) );
            for ( int si = 0; si < ns; ++si )
                for ( int r = 0; r < rounds; ++r )
                {
                    const unsigned s = seed * 7919u + static_cast<unsigned>( r ) * 104729u + static_cast<unsigned>( job.m_hole ) * 31u +
                                       static_cast<unsigned>( job.m_course ) * 1009u;
                    Autopilot        pilot( skills[si], s * 3u + static_cast<unsigned>( si ) * 17u + 5u );
                    const PilotHoleS p = pilotPlayHole( t, pilot, golfer, s );
                    RoundSumS       &o = out[si][r][0];
                    o.m_strokes = p.m_score.m_strokes;
                    o.m_putts = p.m_score.m_putts;
                    o.m_chipIns = p.m_score.m_chipIn ? 1 : 0;
                    o.m_gir = p.m_score.m_gir ? 1 : 0;
                    o.m_onePutts = p.m_score.m_putts == 1 ? 1 : 0;
                    o.m_picked = p.m_score.m_pickedUp ? 1 : 0;
                    o.m_stuck = p.m_stuck ? 1 : 0;
                }
        }
    };
    std::vector<std::thread> pool;
    for ( int i = 0; i < threads; ++i ) pool.emplace_back( work );
    for ( std::thread &th : pool ) th.join();
    for ( size_t j = 0; j < jobs.size(); ++j )
        for ( int si = 0; si < ns; ++si )
            for ( int r = 0; r < rounds; ++r )
            {
                RoundSumS       &a = res[jobs[j].m_course][si][r];
                const RoundSumS &b = perHole[j][si][r][0];
                a.m_strokes += b.m_strokes, a.m_putts += b.m_putts, a.m_chipIns += b.m_chipIns, a.m_gir += b.m_gir;
                a.m_onePutts += b.m_onePutts, a.m_picked += b.m_picked, a.m_stuck += b.m_stuck;
            }

    // The table.
    std::printf( "\n  balance: %d rounds of 18 holes per course and level (average character)\n", rounds );
    std::printf( "  %-14s", "course" );
    for ( int si = 0; si < ns; ++si )
        std::printf( " | %-26s", custom ? TextFormat( "skill %.2f", skills[si] ) : TextFormat( "%s (%.2f)", skillLevelName( static_cast<SkillLevelE>( si ) ), skills[si] ) );
    std::printf( "\n  %-14s", "" );
    for ( int si = 0; si < ns; ++si ) std::printf( " | %-26s", "avg  best worst putt ci gir" );
    std::printf( "\n" );
    std::vector<double> levelMean( ns, 0.0 );
    int                 stuck = 0, picked = 0;
    for ( int c : courses )
    {
        const CourseSpecS &cs = course( c );
        int                par = 0;
        for ( const HoleSpecS &h : cs.m_holes ) par += h.m_par;
        std::printf( "  %-14s", cs.m_nameEn.c_str() );
        std::vector<float> avgs( ns );
        for ( int si = 0; si < ns; ++si )
        {
            int   best = 999, worst = -999;
            float sum = 0, putts = 0, ci = 0, gir = 0;
            for ( const RoundSumS &r : res[c][si] )
            {
                const int d = r.m_strokes - par;
                best = std::min( best, d ), worst = std::max( worst, d );
                sum += d, putts += r.m_putts, ci += r.m_chipIns, gir += r.m_gir;
                stuck += r.m_stuck, picked += r.m_picked;
            }
            avgs[si] = sum / rounds;
            levelMean[si] += avgs[si] / courses.size();
            std::printf( " | %+5.1f %+4d %+4d %4.1f %2.1f %3.0f%%", avgs[si], best, worst, putts / rounds, ci / rounds,
                         100.0f * gir / ( rounds * cs.m_holes.size() ) );
        }
        std::printf( "\n" );
        if ( !custom && ns == 4 )
        {
            log.check( avgs[0] > avgs[1] && avgs[1] > avgs[2] && avgs[2] > avgs[3], "%s: the levels are in order (%+.1f, %+.1f, %+.1f, %+.1f)",
                       cs.m_nameEn.c_str(), avgs[0], avgs[1], avgs[2], avgs[3] );
            log.check( avgs[0] >= 10.0f && avgs[0] <= 25.0f, "%s: a beginner plays about +14..+20 (%+.1f)", cs.m_nameEn.c_str(), avgs[0] );
            log.check( avgs[1] >= 3.5f && avgs[1] <= 13.0f, "%s: a club player about +6..+10 (%+.1f)", cs.m_nameEn.c_str(), avgs[1] );
            log.check( avgs[2] >= -3.5f && avgs[2] <= 5.5f, "%s: a good player about -1..+3 (%+.1f)", cs.m_nameEn.c_str(), avgs[2] );
            log.check( avgs[3] >= -8.5f && avgs[3] <= -0.5f, "%s: a pro about -6..-3 (%+.1f)", cs.m_nameEn.c_str(), avgs[3] );
        }
    }
    std::printf( "  %-14s", "mean" );
    for ( int si = 0; si < ns; ++si ) std::printf( " | %+5.1f %21s", levelMean[si], "" );
    std::printf( "\n\n" );
    if ( !custom && ns == 4 )
    {
        log.check( levelMean[0] >= 13.0f && levelMean[0] <= 21.0f, "over all courses a beginner averages +14..+20 (%+.1f)", levelMean[0] );
        log.check( levelMean[1] >= 5.0f && levelMean[1] <= 11.0f, "a club player +6..+10 (%+.1f)", levelMean[1] );
        log.check( levelMean[2] >= -2.0f && levelMean[2] <= 4.0f, "a good player -1..+3 (%+.1f)", levelMean[2] );
        log.check( levelMean[3] >= -7.0f && levelMean[3] <= -2.0f, "a pro -6..-3 (%+.1f)", levelMean[3] );
    }
    log.check( stuck == 0, "no ball ever stuck (%d)", stuck );
    log.info( "holes picked up at the limit: %d", picked );
}

const SimSuiteRegistrarS g_balance( "balance", &balanceSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
