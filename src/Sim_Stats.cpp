/**
 * @file Sim_Stats.cpp
 * @brief The stats suite: what a hole and a round count (fairways, greens in regulation, putts, birdies, eagles, holes
 *        in one, the longest shot and putt), per course and overall, an old save, and the medals: their limits against
 *        the computer golfers' rounds, that they only ever get better, and that they survive the file.
 * @author Rene Weller
 */
#include "Achievements.h"
#include "Autopilot.h"
#include "Characters.h"
#include "Clubs.h"
#include "Course.h"
#include "Records.h"
#include "Sim.h"
#include "Stats.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <sstream>
#include <thread>
#include <vector>

namespace evergreen
{

namespace
{

/** @return a hole's result */
HoleScoreS scored( int strokes, int putts, bool fairwayHole, bool fairway, bool gir )
{
    HoleScoreS h;
    h.m_strokes = strokes;
    h.m_putts = putts;
    h.m_fairwayHole = fairwayHole;
    h.m_fairway = fairway;
    h.m_gir = gir;
    return h;
}

/** @brief The counting. */
void counting( SimLog &log )
{
    SettingsS s;
    achievementsBind( &s );
    const CourseSpecS &a = course( 0 ), &b = course( 1 );
    int                three = -1, five = -1, four = -1;
    for ( int i = 0; i < static_cast<int>( a.m_holes.size() ); ++i )
        ( a.m_holes[i].m_par == 3 ? three : a.m_holes[i].m_par == 5 ? five : four ) = i;
    log.check( three >= 0 && four >= 0 && five >= 0, "the first course has par 3, 4 and 5 holes" );
    HoleScoreS h = scored( 4, 2, true, true, true );   // par
    h.m_drive = 231.0f, h.m_longest = 231.0f, h.m_holedPutt = 1.2f;
    recordHole( s, a, four, h );
    h = scored( 3, 1, true, false, true );   // birdie
    h.m_drive = 215.0f, h.m_longest = 215.0f, h.m_holedPutt = 6.4f;
    recordHole( s, a, four, h );
    h = scored( 3, 1, true, true, true );   // eagle on a par 5, the second shot the longest
    h.m_drive = 220.0f, h.m_longest = 238.4f, h.m_holedPutt = 3.0f;
    recordHole( s, a, five, h );
    h = scored( 1, 0, false, false, true );   // hole in one: neither birdie nor eagle
    h.m_longest = 142.0f;
    recordHole( s, a, three, h );
    h = scored( 9, 3, true, false, false );   // picked up
    h.m_pickedUp = true;
    recordHole( s, a, four, h );
    h = scored( 6, 3, true, true, false );   // elsewhere: a double bogey
    h.m_drive = 244.0f, h.m_longest = 244.0f;
    recordHole( s, b, 0, h );
    const CourseStatsS ca = courseStats( s, 0 ), cb = courseStats( s, 1 ), all = courseStats( s, -1 );
    log.check( ca.m_holes == 5 && ca.m_strokes == 20 && ca.m_putts == 7 &&
                   std::fabs( ca.puttsPerHole() - 1.4f ) < 0.001f && std::fabs( ca.strokesPerHole() - 4.0f ) < 0.001f,
               "holes, strokes and putts per course (%d, %d, %d)", ca.m_holes, ca.m_strokes, ca.m_putts );
    log.check( ca.m_fairwayHoles == 4 && ca.m_fairways == 2 && std::fabs( ca.fairwayPct() - 50.0f ) < 0.01f,
               "fairways: only par 4 and 5 count (%d of %d)", ca.m_fairways, ca.m_fairwayHoles );
    log.check( ca.m_greens == 4 && std::fabs( ca.greenPct() - 80.0f ) < 0.01f, "greens in regulation (%d of %d)",
               ca.m_greens, ca.m_holes );
    log.check( ca.m_birdies == 1 && ca.m_eagles == 1 && ca.m_aces == 1,
               "a birdie, an eagle, a hole in one: each once (%d, %d, %d)", ca.m_birdies, ca.m_eagles, ca.m_aces );
    log.check( std::fabs( ca.m_longest - 238.4f ) < 0.06f && std::fabs( ca.m_putt - 6.4f ) < 0.06f,
               "the longest shot %.1f m and putt %.1f m", ca.m_longest, ca.m_putt );
    log.check( cb.m_holes == 1 && cb.m_birdies == 0 && cb.m_fairways == 1 && cb.m_greens == 0 &&
                   std::fabs( cb.m_longest - 244.0f ) < 0.06f,
               "the other course has its own" );
    log.check( all.m_holes == 6 && all.m_strokes == 26 && all.m_putts == 10 && all.m_fairwayHoles == 5 &&
                   all.m_fairways == 3 && all.m_greens == 4 && all.m_birdies == 1 && all.m_eagles == 1 &&
                   all.m_aces == 1 && std::fabs( all.m_longest - 244.0f ) < 0.06f &&
                   std::fabs( all.m_putt - 6.4f ) < 0.06f,
               "all courses together" );
    log.check( courseStats( s, 2 ).m_holes == 0 && courseStats( s, 2 ).fairwayPct() == 0.0f &&
                   courseStats( s, 2 ).puttsPerHole() == 0.0f,
               "a course never played: zeros" );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    const CourseStatsS kept = courseStats( back, 0 );
    log.check( kept.m_strokes == ca.m_strokes && kept.m_eagles == ca.m_eagles && kept.m_longest == ca.m_longest,
               "they survive the settings file" );
    achievementsBind( nullptr );
}

/** @brief The rules' side: a played hole gives the right numbers. */
void fromPlay( SimLog &log )
{
    int hole = -1;
    for ( int i = 0; i < static_cast<int>( course( 0 ).m_holes.size() ) && hole < 0; ++i )
        if ( course( 0 ).m_holes[i].m_par == 4 ) hole = i;
    Terrain t;
    t.build( course( 0 ).m_holes[std::max( 0, hole )] );
    Autopilot        pilot( 1.0f, 3u );
    const CharacterS golfer = averageCharacter();
    HolePlay         play;
    play.start( t, 3u );
    float longest = 0.0f;
    int   putts = 0;
    while ( !play.finished() )
    {
        const ShotPlanS plan = pilot.plan( play, golfer );
        const Vector3   from = play.ballPos();
        const bool      putt = plan.m_setup.m_type == ShotTypeE::PUTT;
        play.hit( computeLaunch( plan.m_setup, pilot.swing( plan, 0.1f ), golfer, play.lie() ) );
        OutcomeE o = OutcomeE::NONE;
        for ( int i = 0; i < 60 * 70 && o == OutcomeE::NONE; ++i ) o = play.update( 1.0f / 60.0f, nullptr );
        if ( o == OutcomeE::NONE ) break;
        const Vector3 to = play.ballPos();
        if ( !putt && ( o == OutcomeE::REST || o == OutcomeE::HOLED ) )
            longest = std::max( longest, Vector2Distance( { from.x, from.z }, { to.x, to.z } ) );
        putts += putt;
    }
    const HoleScoreS h = holeScoreOf( play );
    log.check( play.holed() && h.m_fairwayHole && h.m_strokes == play.strokes(),
               "the computer holed out on a par 4 in %d", h.m_strokes );
    log.check( std::fabs( h.m_longest - longest ) < 0.05f && h.m_longest >= h.m_drive - 0.01f,
               "the longest shot is the card's (%.1f m)", h.m_longest );
    log.check( h.m_gir == ( h.m_strokes - putts <= 2 && putts > 0 ) || h.m_chipIn,
               "on the green in regulation: two putts' room (%d strokes, %d putts)", h.m_strokes, putts );
}

/** @brief An old save: the overall counters, the best rounds, no numbers per course. */
void oldSave( SimLog &log )
{
    const CourseSpecS &c = course( 0 );
    int                par = 0;
    for ( const HoleSpecS &h : c.m_holes ) par += h.m_par;
    std::stringstream io;
    io << "stat:rounds=4\nstat:holes=40\nstat:strokes=180\nstat:putts=70\nstat:fairway_holes=30\nstat:fairways=15\nstat:gir=10\nstat:birdies=3\nstat:aces=0\n"
       << "stat:played:" << c.m_id << "=4\nbest:drive:" << c.m_id << "=2310\nbest:putt:" << c.m_id
       << "=92\nbest:course:" << c.m_id << ":18=" << par + 2 << "\n";
    SettingsS s;
    readSettings( io, s );
    const CourseStatsS all = courseStats( s, -1 ), one = courseStats( s, 0 );
    log.check( all.m_rounds == 4 && all.m_holes == 40 && all.m_birdies == 3 && all.m_eagles == 0 &&
                   std::fabs( all.m_longest - 231.0f ) < 0.06f,
               "an old save shows what it has overall" );
    log.check( one.m_rounds == 4 && one.m_holes == 0 && one.m_best[3] == par + 2 &&
                   std::fabs( one.m_putt - 9.2f ) < 0.06f,
               "and per course its rounds and records" );
    log.check( medalOf( s, 0 ) == MedalE::SILVER && medalOf( s, 1 ) == MedalE::NONE && s.m_ghost,
               "its best round wins a medal by the strictest limits (+2: silver)" );
}

/** @brief The medals' rules. */
void medalRules( SimLog &log )
{
    bool order = true;
    for ( int d = 0; d < 3; ++d )
        for ( int n : { 9, 18 } )
        {
            order = order && medalLimit( MedalE::GOLDEN, n, d ) < medalLimit( MedalE::SILVER, n, d ) &&
                    medalLimit( MedalE::SILVER, n, d ) < medalLimit( MedalE::BRONZE, n, d );
            for ( MedalE m : { MedalE::BRONZE, MedalE::SILVER, MedalE::GOLDEN } )
                order = order && ( d == 0 || medalLimit( m, n, d ) > medalLimit( m, n, d - 1 ) );
        }
    log.check( order,
               "gold asks for more than silver, silver for more than bronze; a harder difficulty allows more strokes" );
    log.check( medalFor( 0, 18, 1 ) == MedalE::GOLDEN && medalFor( 1, 18, 1 ) == MedalE::SILVER &&
                   medalFor( 12, 18, 1 ) == MedalE::BRONZE && medalFor( 13, 18, 1 ) == MedalE::NONE,
               "18 holes on medium: par is gold" );
    log.check( medalFor( -20, 3, 1 ) == MedalE::NONE && medalFor( -5, 1, 1 ) == MedalE::NONE,
               "a short round wins none" );
    SettingsS s;
    achievementsBind( &s );
    s.m_difficulty = 1;
    const CourseSpecS &c = course( 1 );
    auto               round = [&]( int over )
    {
        RoundS r;
        r.m_course = 1;
        r.m_players = 1;
        for ( int i = 0; i < 9; ++i ) r.m_holes.push_back( i );
        r.begin( 0 );
        for ( int i = 0; i < 9; ++i )
        {
            HoleScoreS h;
            h.m_strokes = c.m_holes[i].m_par + ( i == 0 ? over : 0 );
            r.m_card[0].push_back( h );
        }
        return recordRound( s, r, 0 );
    };
    const unsigned f1 = round( 5 );
    const MedalE   m1 = medalOf( s, 1 );
    const unsigned f2 = round( 6 ), f3 = round( 2 );
    const MedalE   m3 = medalOf( s, 1 );
    const unsigned f4 = round( 5 );
    const MedalE   m4 = medalOf( s, 1 );
    const unsigned f5 = round( -1 );
    log.check( ( f1 & REC_MEDAL ) && m1 == MedalE::BRONZE && !( f2 & REC_MEDAL ),
               "+5 over nine: bronze, and once only" );
    log.check( ( f3 & REC_MEDAL ) && m3 == MedalE::SILVER && !( f4 & REC_MEDAL ) && m4 == MedalE::SILVER,
               "+2: silver, and a weaker round takes nothing away" );
    log.check( ( f5 & REC_MEDAL ) && medalOf( s, 1 ) == MedalE::GOLDEN && medalOf( s, 0 ) == MedalE::NONE,
               "-1: gold, on this course alone" );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    log.check( medalOf( back, 1 ) == MedalE::GOLDEN, "the medal survives the settings file" );
    achievementsBind( nullptr );
}

/** @brief What the computer golfers would win on medium: gold is a good player's good round, silver a club player's. */
void medalLevels( SimLog &log, unsigned seed )
{
    const int         rounds = 6, courses = std::min( 4, courseCount() );
    const CharacterS  golfer = averageCharacter();
    const SkillLevelE levels[2] = { SkillLevelE::CLUB, SkillLevelE::GOOD };
    (void)club( 0 );
    // toPar[level][course][half][round]
    std::vector<std::atomic<int>> sums( static_cast<size_t>( 2 * courses * 2 * rounds ) );
    std::atomic<int>              next{ 0 };
    auto                          work = [&]()
    {
        for ( int j = next++; j < courses * 18; j = next++ )
        {
            const int c = j / 18, h = j % 18;
            Terrain   t;
            t.build( course( c ).m_holes[h] );
            for ( int l = 0; l < 2; ++l )
                for ( int r = 0; r < rounds; ++r )
                {
                    const unsigned s = seed * 7919u + static_cast<unsigned>( r ) * 104729u +
                                       static_cast<unsigned>( h ) * 31u + static_cast<unsigned>( c ) * 1009u + 77u;
                    Autopilot pilot( skillOf( levels[l] ), s * 3u + static_cast<unsigned>( l ) * 17u );
                    sums[( ( l * courses + c ) * 2 + ( h >= 9 ) ) * rounds + r] +=
                        pilotPlayHole( t, pilot, golfer, s ).m_score.m_strokes - t.hole().m_par;
                }
        }
    };
    std::vector<std::thread> pool;
    for ( int i = 0; i < 4; ++i ) pool.emplace_back( work );
    for ( std::thread &th : pool ) th.join();
    for ( int l = 0; l < 2; ++l )
        for ( int n : { 9, 18 } )
        {
            int won[4] = {}, total = 0;
            for ( int c = 0; c < courses; ++c )
                for ( int r = 0; r < rounds; ++r )
                {
                    const int front = sums[( ( l * courses + c ) * 2 ) * rounds + r],
                              back = sums[( ( l * courses + c ) * 2 + 1 ) * rounds + r];
                    if ( n == 18 )
                        ++won[static_cast<int>( medalFor( front + back, 18, 1 ) )], ++total;
                    else
                        for ( int v : { front, back } ) ++won[static_cast<int>( medalFor( v, 9, 1 ) )], ++total;
                }
            const float gold = 100.0f * won[3] / total, silver = 100.0f * ( won[2] + won[3] ) / total,
                        bronze = 100.0f * ( total - won[0] ) / total;
            log.info( "%s, %d holes on medium: gold %.0f %%, silver or better %.0f %%, any medal %.0f %% of %d rounds",
                      skillLevelName( levels[l] ), n, gold, silver, bronze, total );
            if ( l == 1 )
                log.check( gold >= 15.0f && gold <= 65.0f && silver >= 75.0f,
                           "%d holes: gold is within a good player's reach, but not every time (%.0f %%)", n, gold );
            else
                log.check( gold <= 15.0f && silver >= 20.0f && bronze >= 65.0f,
                           "%d holes: a club player wins bronze and silver, hardly gold (%.0f %%)", n, gold );
        }
}

void statsSuite( SimLog &log, unsigned seed )
{
    counting( log );
    fromPlay( log );
    oldSave( log );
    medalRules( log );
    medalLevels( log, seed );
}

const SimSuiteRegistrarS g_stats( "stats", &statsSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
