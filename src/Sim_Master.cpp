/**
 * @file Sim_Master.cpp
 * @brief The suite "master": every course has one master hole, both its ways can be played, and both are worth it. The
 *        computer golfers are sent along each way (Autopilot::setRoute()) with the same winds; the table shows the
 *        averages, the spread and what the bold way gains. Few rounds a hole say little, so the check looks at all
 *        eight together; for one hole take a few hundred rounds. Also: where a ball from the water is dropped, the
 *        landmarks out of play, the stickers and their reward, the hint, an old ghost.
 *
 * Environment for designing: EVERGREEN_MASTER_ROUNDS (rounds per way and level, default 20), EVERGREEN_MASTER_THREADS
 * (default 8), EVERGREEN_MASTER_FULL=1 (club golfers too, and everyone as they like), EVERGREEN_SIM_COURSES ("0,3":
 * only these), EVERGREEN_MASTER_SHOTS=1 (every stroke as a line: course, level, way, round, stroke, x, z, surface,
 * outcome, strokes on the card).
 *
 * @author Rene Weller
 */
#include "Achievements.h"
#include "Autopilot.h"
#include "BallLook.h"
#include "Characters.h"
#include "Clubs.h"
#include "Config.h"
#include "Course.h"
#include "CritterAlbum.h"
#include "Ghost.h"
#include "Master.h"
#include "MathUtil.h"
#include "Sim.h"
#include "Stickers.h"
#include "Terrain.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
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
    double m_sum = 0.0;       ///< strokes
    double m_square = 0.0;    ///< their squares
    double m_penalty = 0.0;   ///< penalty strokes
    int    m_n = 0;           ///< holes played
    int    m_best = 0;        ///< a birdie or better
    int    m_stuck = 0;       ///< a ball never came to rest
    int    m_picked = 0;      ///< picked up
    int    m_tried = 0;       ///< a stroke flew over the gate
    int    m_made = 0;        ///< ... and stayed dry
    double m_left = 0.0;      ///< metres to the pin after it (the dry ones)

    /** @brief Adds another's numbers. */
    void operator+=( const WayStatS &o )
    {
        m_sum += o.m_sum, m_square += o.m_square, m_penalty += o.m_penalty, m_left += o.m_left;
        m_n += o.m_n, m_best += o.m_best, m_stuck += o.m_stuck, m_picked += o.m_picked, m_tried += o.m_tried,
            m_made += o.m_made;
    }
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
    HoleScoreS                        m_score;           ///< the card's cell
    bool                              m_stuck = false;   ///< a ball never came to rest
    int                               m_gate = 0;        ///< 1: a stroke flew over the gate, 2: ... and stayed dry
    float                             m_left = 0.0f;     ///< metres to the pin after that stroke
    std::vector<std::array<float, 4>> m_shots;           ///< every stroke: x, z, surface, outcome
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
            if ( o == OutcomeE::NONE || o == OutcomeE::HOLED )
                over = over ||
                       ( far && masterGateCrossed( t.hole(), { at.x, at.z }, { play.ballPos().x, play.ballPos().z } ) );
            at = play.ballPos();
        }
        out.m_stuck = o == OutcomeE::NONE;
        out.m_shots.push_back(
            { at.x, at.z, static_cast<float>( t.surfaceAt( at.x, at.z ) ), static_cast<float>( o ) } );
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
    const RouteS          routes[2] = { masterRoute( t.hole(), false ), masterRoute( t.hole(), true ) };
    const CharacterS      golfer = averageCharacter();
    std::vector<WayPlayS> out( static_cast<size_t>( Levels * Ways * rounds ) );
    std::atomic<int>      next{ 0 };
    auto                  work = [&]()
    {
        for ( int j = next++; j < static_cast<int>( out.size() ); j = next++ )
        {
            const int r = j / ( Levels * Ways ), level = j % Levels, way = j / Levels % Ways;
            if ( !full && ( way == 2 || level == static_cast<int>( SkillLevelE::CLUB ) ) ) continue;
            const unsigned s = mixed( seed * 7919u + t.hole().m_seed * 131u + static_cast<unsigned>( r ) );
            Autopilot      pilot( skillOf( static_cast<SkillLevelE>( level ) ),
                                  mixed( s + static_cast<unsigned>( level ) + 1u ) );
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
            std::printf( "shot,%u,%d,%d,%d,%d,%.1f,%.1f,%.0f,%.0f,%d\n", t.hole().m_seed,
                         static_cast<int>( j ) % Levels, static_cast<int>( j ) / Levels % Ways,
                         static_cast<int>( j ) / ( Levels * Ways ), static_cast<int>( k ), out[j].m_shots[k][0],
                         out[j].m_shots[k][1], out[j].m_shots[k][2], out[j].m_shots[k][3], out[j].m_score.m_strokes );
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

/** @brief Prints a hole's table, a line a level. */
void printWays( const WayStatS ( &stats )[Levels][Ways] )
{
    for ( int l = 0; l < Levels; ++l )
    {
        const WayStatS &a = stats[l][0], &b = stats[l][1], &f = stats[l][2];
        if ( a.m_n == 0 || b.m_n == 0 ) continue;
        std::printf(
            "    %-11s gain %+.2f  safe %.2f +-%.2f pen %.2f birdie %2d%%  bold %.2f +-%.2f pen %.2f birdie %2d%%, over the gate %d%% %d%% (%d%% dry, %.0f m left)",
            skillLevelName( static_cast<SkillLevelE>( l ) ), a.mean() - b.mean(), a.mean(), a.sigma(),
            a.m_penalty / a.m_n, 100 * a.m_best / a.m_n, b.mean(), b.sigma(), b.m_penalty / b.m_n,
            100 * b.m_best / b.m_n, 100 * a.m_tried / a.m_n, 100 * b.m_tried / b.m_n,
            b.m_tried > 0 ? 100 * b.m_made / b.m_tried : 0, b.m_made > 0 ? b.m_left / b.m_made : 0.0 );
        if ( f.m_n > 0 ) std::printf( "  as they like %.2f, over the gate %d%%", f.mean(), 100 * f.m_tried / f.m_n );
        std::printf( "\n" );
    }
    std::fflush( stdout );
}

/** @brief The hole's data: names, ways, gate, landmark. */
void dataChecks( SimLog &log, int c, int hi, const Terrain &t )
{
    const HoleSpecS &h = t.hole();
    const MasterS   &m = h.m_master;
    int              masters = 0, par = 0;
    for ( const HoleSpecS &o : course( c ).m_holes ) masters += o.m_master.m_on ? 1 : 0, par += o.m_par;
    log.check( masters == 1 && course( c ).m_holes.size() == 18 && par >= 70 && par <= 72,
               "%s: one master hole (%d %s) among 18, par %d", course( c ).m_id.c_str(), hi + 1, h.m_nameEn.c_str(),
               par );
    // Every landing spot on short grass, the bold way over the gate by a stroke from afar, the safe one not.
    bool short_ = !m.m_safe.empty() && !m.m_bold.empty();
    int  over[2] = {};
    for ( const bool bold : { false, true } )
    {
        const std::vector<Vector2> way = masterLine( h, bold );
        for ( size_t k = 0; k + 1 < way.size(); ++k )
        {
            const SurfaceE s = t.surfaceAt( way[k + 1].x, way[k + 1].y );
            short_ = short_ && ( s == SurfaceE::FAIRWAY || s == SurfaceE::PUTTING_GREEN || s == SurfaceE::FRINGE );
            over[bold ? 1 : 0] += masterFromAfar( h, way[k] ) && masterGateCrossed( h, way[k], way[k + 1] ) ? 1 : 0;
        }
    }
    log.check( short_ && over[0] == 0 && over[1] == 1,
               "... both ways land on short grass, only the bold one crosses the trouble (%d, %d)", over[0], over[1] );
    log.check( !m.m_hintDe.empty() && !m.m_hintEn.empty() && m.m_hintDe.size() < 80 && m.m_hintEn.size() < 80 &&
                   m.m_hintDe != m.m_hintEn,
               "... its choice in a sentence, both languages" );
    // The landmark: solid, off the fairways and the greens, not in a way.
    const std::vector<ObstacleS> solid = masterObstacles( t, {} );
    const SurfaceE               s = t.surfaceAt( m.m_markPos.x, m.m_markPos.y );
    log.check( ( !solid.empty() || m.m_mark == "gardenbridge" ) && s != SurfaceE::FAIRWAY &&
                   s != SurfaceE::PUTTING_GREEN && s != SurfaceE::FRINGE && s != SurfaceE::TEE,
               "... the %s stands out of play (%d solid parts)", m.m_mark.c_str(), static_cast<int>( solid.size() ) );
}

/** @brief Balls that go into the hole's water along each stroke of both ways, up to 16 degrees off: where they are dropped. */
void dropChecks( SimLog &log, const Terrain &t )
{
    int              n = 0, bad = 0, far = 0;
    float            longest = 0.0f, steepest = 0.0f;
    std::vector<int> near;
    const Vector2    lo = t.gridMin(), hi = t.gridMax();
    for ( const bool bold : { false, true } )
    {
        const std::vector<Vector2> way = masterLine( t.hole(), bold );
        for ( size_t k = 0; k + 1 < way.size(); ++k )
            for ( float z = lo.y; z < hi.y; z += 4.0f )
                for ( float x = lo.x; x < hi.x; x += 4.0f )
                {
                    if ( t.surfaceAt( x, z ) != SurfaceE::WATER ) continue;
                    const Vector2 o = way[k], b = Vector2{ x, z } - o;
                    const float   reach = Vector2Length( b ), aim = Vector2Distance( way[k], way[k + 1] );
                    if ( reach < 30.0f || reach > aim + 15.0f ||
                         Vector2DotProduct( b, way[k + 1] - o ) < std::cos( 16.0f * DegToRad ) * reach * aim )
                        continue;
                    const Vector3 d =
                        findDrop( t, { x, t.waterLevelAt( x, z ), z }, { o.x, t.heightAt( o.x, o.y ), o.y } );
                    const SurfaceE s = t.surfaceAt( d.x, d.z );
                    const float    steep = std::acos( clampf( t.normalAt( d.x, d.z ).y, -1.0f, 1.0f ) ) * RadToDeg,
                                   back = std::hypot( d.x - x, d.z - z );
                    near.clear();
                    t.treesNear( d.x, d.z, 0.4f, near );
                    ++n;
                    bad += s == SurfaceE::WATER || s == SurfaceE::OB || s == SurfaceE::BUNKER || steep > 34.0f ||
                                   !near.empty()
                               ? 1
                               : 0;
                    far += back > 160.0f ? 1 : 0;   // all the way back to where it was struck
                    longest = std::max( longest, back ), steepest = std::max( steepest, steep );
                }
    }
    log.check(
        n > 0 && bad * 100 <= n && far * 50 <= n,
        "... %d balls out of the water: %d dropped badly, %d back where they were struck, up to %.0f m, %.0f degrees steep",
        n, bad, far, longest, steepest );
}

/** @brief A made-up stroke from a to b, 240 frames, seen by the watcher. */
void watchStroke( const Terrain &t, const std::string &id, Vector2 a, Vector2 b, OutcomeE end, bool counts )
{
    for ( int i = 0; i <= 240; ++i )
    {
        const Vector2 p = Vector2Lerp( a, b, static_cast<float>( i ) / 240.0f );
        masterFlight( t, id, { p.x, t.heightAt( p.x, p.y ) + 10.0f, p.y }, i < 240 ? OutcomeE::NONE : end, counts );
    }
}

/** @brief The game's side of a hole: the hint of the first time, the sticker only for the bold way, an old ghost. */
void playChecks( SimLog &log, int c, const Terrain &t, SettingsS &s )
{
    const HoleSpecS  &h = t.hole();
    const std::string id = course( c ).m_id, sticker = "moment:master_" + id;
    const bool        first = !masterHint( t, id, s ).empty(), again = !masterHint( t, id, s ).empty();
    log.check( first && !again, "... the hint comes the first time only" );
    const std::vector<Vector2> safe = masterLine( h, false ), bold = masterLine( h, true );
    for ( size_t k = 0; k + 1 < safe.size(); ++k ) watchStroke( t, id, safe[k], safe[k + 1], OutcomeE::REST, true );
    const bool none = s.m_discovered.count( sticker ) == 0;
    for ( const auto &[end, counts] : { std::pair{ OutcomeE::WATER, true }, std::pair{ OutcomeE::REST, false } } )
        for ( size_t k = 0; k + 1 < bold.size(); ++k ) watchStroke( t, id, bold[k], bold[k + 1], end, counts );
    const bool still = s.m_discovered.count( sticker ) == 0 && !stickerPageComplete( "page:master" ) &&
                       !albumRewardEarned( REWARD_MASTER_PLATE );
    for ( size_t k = 0; k + 1 < bold.size(); ++k ) watchStroke( t, id, bold[k], bold[k + 1], OutcomeE::REST, true );
    log.check(
        none && still && s.m_discovered.count( sticker ) == 1,
        "... the sticker: not for the safe way, not for one in the water or a computer's, but for the bold way done" );
    // A ghost that played this ground fits; one from before the hole was rebuilt stays away.
    GhostHoleS g;
    for ( size_t k = 0; k + 1 < bold.size(); ++k )
    {
        GhostShotS shot;
        for ( const Vector2 &p : { bold[k], bold[k + 1] } )
            shot.m_path.push_back(
                { static_cast<int>( shot.m_path.size() ) * 4000, { p.x, t.heightAt( p.x, p.y ) + BallRadius, p.y } } );
        g.m_shots.push_back( shot );
    }
    GhostHoleS old = g;
    for ( GhostShotS &shot : old.m_shots )
        for ( GhostPointS &p : shot.m_path ) p.m_pos.y += 1.5f;
    log.check( ghostFits( g, t ) && !ghostFits( old, t ),
               "... a ghost from here plays along, one from the old ground stays away" );
}

/** @brief All eight stickers: the page, the plate, the ball, and all of it from the file again. */
void rewardChecks( SimLog &log, const SettingsS &s )
{
    log.check( stickerPageComplete( "page:master" ) && albumRewardEarned( REWARD_MASTER_PLATE ) &&
                   ballLookOpen( static_cast<int>( BallLookE::MASTER_GOLD ), s ),
               "all eight done: the page is full and gives the plate and the ball" );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    achievementsBind( &back );
    log.check( stickerPageComplete( "page:master" ) && albumRewardEarned( REWARD_MASTER_PLATE ),
               "... and the settings file keeps it" );
    achievementsBind( nullptr );
    log.check( static_cast<int>( REWARD_MASTER_PLATE ) == 17 && static_cast<int>( BallLookE::MASTER_GOLD ) == 15,
               "the saved numbers are the agreed ones (reward 17, ball 15)" );
}

void masterSuite( SimLog &log, unsigned seed )
{
    const int  rounds = envInt( "EVERGREEN_MASTER_ROUNDS", 20 ), threads = envInt( "EVERGREEN_MASTER_THREADS", 8 );
    const bool full = std::getenv( "EVERGREEN_MASTER_FULL" ) != nullptr;
    (void)club( 0 );   // the club table is calibrated once, before the threads
    SettingsS s;
    achievementsBind( &s );
    WayStatS all[Levels][Ways];
    int      holes = 0;
    for ( int c = 0; c < courseCount(); ++c )
    {
        if ( !simCourse( c ) ) continue;
        const int hi = masterHoleOf( c );
        log.check( hi >= 0, "%s has a master hole", course( c ).m_id.c_str() );
        if ( hi < 0 ) continue;
        const HoleSpecS &h = course( c ).m_holes[hi];
        Terrain          t;
        t.build( h );
        dataChecks( log, c, hi, t );
        t.setObstacles( masterObstacles( t, {} ) );   // as in the game
        dropChecks( log, t );
        playChecks( log, c, t, s );
        WayStatS stats[Levels][Ways];
        playWays( t, seed, rounds, threads, full, stats );
        std::printf( "  %s %d %s (par %d, %.0f m)\n", course( c ).m_id.c_str(), hi + 1, h.m_nameDe.c_str(), h.m_par,
                     holeLength( h ) );
        printWays( stats );
        int stuck = 0, picked = 0, played = 0;
        for ( const auto &l : stats )
            for ( const WayStatS &w : l ) stuck += w.m_stuck, picked += w.m_picked, played += w.m_n;
        log.check( stuck == 0 && picked * 50 <= played, "%s: both ways played, no ball stuck (%d), %d of %d picked up",
                   h.m_nameEn.c_str(), stuck, picked, played );
        for ( int l = 0; l < Levels; ++l )
            for ( int w = 0; w < Ways; ++w ) all[l][w] += stats[l][w];
        ++holes;
    }
    if ( holes == courseCount() )
    {
        rewardChecks( log, s );
        std::printf( "  all eight\n" );
        printWays( all );
        const auto &beg = all[static_cast<int>( SkillLevelE::BEGINNER )],
                   &good = all[static_cast<int>( SkillLevelE::GOOD )];
        const double gain = good[0].mean() - good[1].mean(), lost = beg[0].mean() - beg[1].mean();
        log.check( gain > 0.08 && gain < 0.5, "the bold way pays for good golfers: %.2f strokes", gain );
        log.check( lost < 0.2 && lost < gain - 0.05, "... but not for beginners: %.2f", lost );
        log.check( good[1].m_penalty > good[0].m_penalty && beg[1].m_penalty > 1.5 * beg[0].m_penalty,
                   "... and costs more penalty strokes" );
    }
    achievementsBind( nullptr );
}

const SimSuiteRegistrarS g_master( "master", &masterSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
