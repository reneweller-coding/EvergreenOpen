/**
 * @file Sim_Master.cpp
 * @brief The suite "master": every course has one master hole, both its ways can be played, and both are worth it. The
 *        computer golfers are sent along each way (Autopilot::setRoute()) with the same winds; the table shows the
 *        averages, the spread and what the bold way gains.
 *
 * Environment for designing: EVERGREEN_MASTER_ROUNDS (rounds per way and level, default 24), EVERGREEN_MASTER_THREADS
 * (default 2), EVERGREEN_MASTER_FULL=1 (club golfers too, and everyone as they like), EVERGREEN_SIM_COURSES ("0,3":
 * only these), EVERGREEN_MASTER_SHOTS=1 (every stroke as a line: course, level, way, round, stroke, x, z, surface,
 * outcome, strokes on the card).
 *
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Characters.h"
#include "Clubs.h"
#include "Course.h"
#include "Master.h"
#include "Sim.h"
#include "Terrain.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

namespace evergreen
{

namespace
{

constexpr int Levels = static_cast<int>( SkillLevelE::COUNT );   ///< the skill levels
constexpr int Ways = 3;                                          ///< safe, bold, as the golfer likes

/** @brief One way's strokes at one level. */
struct WayStatS
{
    double m_sum = 0.0;     ///< strokes
    double m_square = 0.0;  ///< their squares
    double m_penalty = 0.0; ///< penalty strokes
    int    m_n = 0;         ///< holes played
    int    m_best = 0;      ///< a birdie or better
    int    m_stuck = 0;     ///< a ball never came to rest
    int    m_picked = 0;    ///< picked up
    int    m_tried = 0;     ///< a stroke flew over the gate
    int    m_made = 0;      ///< ... and stayed dry
    double m_left = 0.0;    ///< metres to the pin after it (the dry ones)

    /** @return the average */
    double mean() const { return m_n > 0 ? m_sum / m_n : 0.0; }
    /** @return the spread (standard deviation) */
    double sigma() const { return m_n > 1 ? std::sqrt( std::max( 0.0, m_square / m_n - mean() * mean() ) ) : 0.0; }
};

/** @return a number from the environment, or the fallback */
int envInt( const char *name, int fallback )
{
    const char *e = std::getenv( name );
    return e && *e ? std::max( 1, std::atoi( e ) ) : fallback;
}

/** @return a well mixed number (neighbouring rounds share nothing) */
unsigned mixed( unsigned x )
{
    x = ( x ^ ( x >> 16 ) ) * 0x45d9f3bu;
    x = ( x ^ ( x >> 16 ) ) * 0x45d9f3bu;
    return x ^ ( x >> 16 );
}

/** @brief A hole played along a way. */
struct WayPlayS
{
    HoleScoreS m_score;           ///< the card's cell
    bool       m_stuck = false;   ///< a ball never came to rest
    int        m_gate = 0;        ///< 1: a stroke flew over the gate, 2: ... and stayed dry
    float      m_left = 0.0f;     ///< metres to the pin after that stroke
    std::vector<std::array<float, 4>> m_shots;   ///< every stroke: x, z, surface, outcome
};

/** @brief Plays a hole as pilotPlayHole() does, watching the gate. */
WayPlayS playWay( const Terrain &t, Autopilot &pilot, const CharacterS &golfer, unsigned seed )
{
    WayPlayS out;
    HolePlay play;
    play.start( t, seed );
    pilot.beginHole();
    while ( !play.finished() && !out.m_stuck )
    {
        const ShotPlanS    plan = pilot.plan( play, golfer );
        const SwingResultS sw = pilot.swing( plan, 0.065f );
        Vector3            at = play.ballPos();
        bool               over = false;
        const bool         far = masterFromAfar( t.hole(), { at.x, at.z } );
        play.hit( computeLaunch( plan.m_setup, sw, golfer, play.lie() ) );
        OutcomeE o = OutcomeE::NONE;
        for ( int i = 0; i < 60 * 70 && o == OutcomeE::NONE; ++i )
        {
            o = play.update( 1.0f / 60.0f, nullptr );
            if ( o == OutcomeE::NONE || o == OutcomeE::HOLED ) over = over || ( far && masterGateCrossed( t.hole(), { at.x, at.z }, { play.ballPos().x, play.ballPos().z } ) );
            at = play.ballPos();
        }
        out.m_stuck = o == OutcomeE::NONE;
        out.m_shots.push_back( { at.x, at.z, static_cast<float>( t.surfaceAt( at.x, at.z ) ), static_cast<float>( o ) } );
        if ( over && out.m_gate == 0 )
        {
            out.m_gate = o == OutcomeE::WATER || o == OutcomeE::OB ? 1 : 2;
            out.m_left = play.distanceToPin();
        }
    }
    out.m_score = holeScoreOf( play );
    if ( !play.finished() ) out.m_score.m_strokes = play.pickupAt(), out.m_score.m_pickedUp = true;
    return out;
}

/** @brief Plays one master hole along every way at every level. */
void playWays( const Terrain &t, unsigned seed, int rounds, int threads, bool full, WayStatS ( &stats )[Levels][Ways] )
{
    const RouteS             routes[2] = { masterRoute( t.hole(), false ), masterRoute( t.hole(), true ) };
    const CharacterS         golfer = averageCharacter();
    std::vector<WayPlayS>    out( static_cast<size_t>( Levels * Ways * rounds ) );
    std::atomic<int>         next{ 0 };
    auto                     work = [&]()
    {
        for ( int j = next++; j < static_cast<int>( out.size() ); j = next++ )
        {
            const int r = j / ( Levels * Ways ), level = j % Levels, way = j / Levels % Ways;
            if ( !full && ( way == 2 || level == static_cast<int>( SkillLevelE::CLUB ) ) ) continue;
            const unsigned s = mixed( seed * 7919u + t.hole().m_seed * 131u + static_cast<unsigned>( r ) );
            Autopilot      pilot( skillOf( static_cast<SkillLevelE>( level ) ), mixed( s + static_cast<unsigned>( level ) + 1u ) );
            if ( way < 2 ) pilot.setRoute( &routes[way] );
            out[static_cast<size_t>( j )] = playWay( t, pilot, golfer, s );
        }
    };
    std::vector<std::thread> pool;
    for ( int i = 1; i < threads; ++i ) pool.emplace_back( work );
    work();
    for ( std::thread &th : pool ) th.join();
    const bool lines = std::getenv( "EVERGREEN_MASTER_SHOTS" ) != nullptr;
    for ( size_t j = 0; j < out.size(); ++j )
    {
        for ( size_t k = 0; lines && k < out[j].m_shots.size(); ++k )
            std::printf( "shot,%u,%d,%d,%d,%d,%.1f,%.1f,%.0f,%.0f,%d\n", t.hole().m_seed, static_cast<int>( j ) % Levels, static_cast<int>( j ) / Levels % Ways,
                         static_cast<int>( j ) / ( Levels * Ways ), static_cast<int>( k ), out[j].m_shots[k][0], out[j].m_shots[k][1], out[j].m_shots[k][2], out[j].m_shots[k][3],
                         out[j].m_score.m_strokes );
        WayStatS         &w = stats[j % Levels][j / Levels % Ways];
        const HoleScoreS &s = out[j].m_score;
        if ( s.m_strokes == 0 ) continue;   // not played
        w.m_sum += s.m_strokes, w.m_square += s.m_strokes * s.m_strokes, w.m_penalty += s.m_penalties, ++w.m_n;
        w.m_best += s.m_strokes < t.hole().m_par ? 1 : 0;
        w.m_stuck += out[j].m_stuck ? 1 : 0;
        w.m_picked += s.m_pickedUp ? 1 : 0;
        w.m_tried += out[j].m_gate > 0 ? 1 : 0;
        w.m_made += out[j].m_gate > 1 ? 1 : 0;
        w.m_left += out[j].m_gate > 1 ? out[j].m_left : 0.0f;
    }
}

void masterSuite( SimLog &log, unsigned seed )
{
    const int rounds = envInt( "EVERGREEN_MASTER_ROUNDS", 24 ), threads = envInt( "EVERGREEN_MASTER_THREADS", 2 );
    const bool full = std::getenv( "EVERGREEN_MASTER_FULL" ) != nullptr;
    (void)club( 0 );   // the club table is calibrated once, before the threads
    for ( int c = 0; c < courseCount(); ++c )
    {
        if ( !simCourse( c ) ) continue;
        const int hi = masterHoleOf( c );
        if ( hi < 0 ) continue;
        const HoleSpecS &h = course( c ).m_holes[hi];
        Terrain          t;
        t.build( h );
        WayStatS stats[Levels][Ways];
        playWays( t, seed, rounds, threads, full, stats );
        std::printf( "  %s %d %s (par %d, %.0f m)\n", course( c ).m_id.c_str(), hi + 1, h.m_nameDe.c_str(), h.m_par, holeLength( h ) );
        for ( int l = 0; l < Levels; ++l )
        {
            const WayStatS &a = stats[l][0], &b = stats[l][1], &f = stats[l][2];
            if ( a.m_n == 0 || b.m_n == 0 ) continue;
            std::printf( "    %-11s gain %+.2f  safe %.2f +-%.2f pen %.2f birdie %2d%%  bold %.2f +-%.2f pen %.2f birdie %2d%%, over the gate %d%% %d%% (%d%% dry, %.0f m left)",
                         skillLevelName( static_cast<SkillLevelE>( l ) ), a.mean() - b.mean(), a.mean(), a.sigma(), a.m_penalty / a.m_n, 100 * a.m_best / a.m_n, b.mean(), b.sigma(),
                         b.m_penalty / b.m_n, 100 * b.m_best / b.m_n, 100 * a.m_tried / a.m_n, 100 * b.m_tried / b.m_n, b.m_tried > 0 ? 100 * b.m_made / b.m_tried : 0,
                         b.m_made > 0 ? b.m_left / b.m_made : 0.0 );
            if ( f.m_n > 0 ) std::printf( "  as they like %.2f, over the gate %d%%", f.mean(), 100 * f.m_tried / f.m_n );
            std::printf( "\n" );
        }
        std::fflush( stdout );
        int stuck = 0;
        for ( const auto &l : stats )
            for ( const WayStatS &w : l ) stuck += w.m_stuck;
        log.check( stuck == 0, "%s: no ball stuck (%d)", h.m_nameEn.c_str(), stuck );
    }
}

const SimSuiteRegistrarS g_master( "master", &masterSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
