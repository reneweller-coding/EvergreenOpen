/**
 * @file Sim_Crowd.cpp
 * @brief The spectators' suite (Crowd.h, Obstacles.h, docs/PLAN_0.8.md section 8): when they come; on every hole of every
 *        course that nobody stands on a green, a fairway, in a bunker, in water, in a tree or on the line of play; that a
 *        ball is kept off every one of them and always comes free; that without them every flight is the same to the last
 *        bit; that nobody stays in the picture between a camera and the ball. The rivals' stories: Sim_Story.cpp's part
 *        runs in the same suite.
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Ball.h"
#include "Characters.h"
#include "Clubs.h"
#include "Config.h"
#include "Course.h"
#include "Crowd.h"
#include "CrowdActing.h"
#include "CrowdMesh.h"
#include "CrowdShaders.h"
#include "CrowdSound.h"
#include "FigureShaders.h"
#include "Master.h"
#include "MathUtil.h"
#include "Obstacles.h"
#include "Round.h"
#include "SaveBackup.h"
#include "Sim.h"
#include "Sim_Story.h"
#include "Terrain.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace evergreen
{

namespace
{

/** @return a point's distance from the segment a-b */
float offLine( Vector2 p, Vector2 a, Vector2 b )
{
    const Vector2 d = b - a;
    const float   k =
        std::clamp( Vector2DotProduct( p - a, d ) / std::max( Vector2DotProduct( d, d ), 1e-6f ), 0.0f, 1.0f );
    return Vector2Distance( p, a + d * k );
}

/** @brief When they come. */
void whenSuite( SimLog &log )
{
    CrowdWishS w;
    w.m_event = true;
    int seq[3][18] = {};
    int lengths[3] = { 3, 9, 18 };
    for ( int k = 0; k < 3; ++k )
        for ( int h = 0; h < lengths[k]; ++h )
        {
            w.m_hole = h, w.m_holes = lengths[k];
            seq[k][h] = crowdLevel( w );
        }
    log.check( seq[0][0] == CROWD_FEW && seq[0][1] == CROWD_SOME && seq[0][2] == CROWD_FULL &&
                   seq[1][5] == CROWD_NONE && seq[1][6] == CROWD_FEW && seq[1][8] == CROWD_FULL &&
                   seq[2][12] == CROWD_NONE && seq[2][13] == CROWD_FEW && seq[2][16] == CROWD_SOME &&
                   seq[2][17] == CROWD_FULL,
               "events: nobody early on, a few on the last holes, the most at the last green" );
    w.m_holes = 9, w.m_hole = 8, w.m_event = false;
    const int plain = crowdLevel( w );
    w.m_show = static_cast<int>( CrowdShowE::ALWAYS );
    const int always = crowdLevel( w );
    w.m_hole = 0;
    const int first = crowdLevel( w );
    w.m_never = true;
    const int never = crowdLevel( w );
    w.m_never = false, w.m_event = true, w.m_hole = 8, w.m_show = static_cast<int>( CrowdShowE::OFF );
    log.check(
        plain == CROWD_NONE && always == CROWD_FULL && first == CROWD_FEW && never == CROWD_NONE &&
            crowdLevel( w ) == CROWD_NONE,
        "a free round: nobody, with \"always\" a few on every hole; never in the daily round or a drill; off is off" );
    SettingsS         s, back, old;
    std::stringstream io, was( "language=1\nsurprises=0\n" ), odd( "crowd_show=77\n" );
    s.m_crowd = 2;
    writeSettings( io, s );
    readSettings( io, back );
    readSettings( was, old );
    log.check( back.m_crowd == 2 && old.m_crowd == 0,
               "the option survives a round trip; a file from 0.7 has them in events" );
    log.check( !saveDeviceKey( "crowd_show" ) && !saveDeviceKey( "stat:story:paula" ),
               "the option and the stories come back with a restored save" );
    readSettings( odd, old );
    log.check( old.m_crowd >= 0 && old.m_crowd < static_cast<int>( CrowdShowE::COUNT ), "a wrong number does no harm" );
}

/** @brief The sums over the holes. */
struct PlacesS
{
    int   m_holes = 0, m_people = 0, m_full = 0, m_least = 999, m_most = 0, m_empty = 0, m_dogs = 0, m_sit = 0,
          m_kids = 0, m_noRival = 0;
    int   m_surface = 0, m_water = 0, m_line = 0, m_tree = 0, m_outside = 0, m_unstable = 0, m_float = 0, m_close = 0,
          m_away = 0, m_bodies = 0;
    float m_nearPin = 1e9f, m_nearTee = 1e9f;
    int   m_thrown = 0, m_met = 0, m_stuck = 0, m_hit = 0, m_onTop = 0;
    float m_longest = 0.0f, m_fastest = 0.0f;
    int   m_reliefs = 0, m_noRelief = 0, m_badRelief = 0;
    int   m_far = 0, m_farOther = 0, m_atTee = 0;
    int   m_wet = 0, m_wetBad = 0, m_boards = 0, m_boardIn = 0;
    int   m_plays = 0, m_playStuck = 0, m_restIn = 0, m_strokes = 0, m_bare = 0, m_hits = 0, m_drops = 0;
    int   m_looks = 0, m_blocked = 0;
    float m_slowest = 0.0f;

    /** @brief Adds another one. */
    void add( const PlacesS &o )
    {
        m_holes += o.m_holes, m_people += o.m_people, m_full += o.m_full, m_empty += o.m_empty, m_dogs += o.m_dogs,
            m_sit += o.m_sit, m_kids += o.m_kids, m_noRival += o.m_noRival, m_bodies += o.m_bodies;
        m_least = std::min( m_least, o.m_least ), m_most = std::max( m_most, o.m_most );
        m_surface += o.m_surface, m_water += o.m_water, m_line += o.m_line, m_tree += o.m_tree,
            m_outside += o.m_outside, m_unstable += o.m_unstable, m_float += o.m_float, m_close += o.m_close,
            m_away += o.m_away;
        m_nearPin = std::min( m_nearPin, o.m_nearPin ), m_nearTee = std::min( m_nearTee, o.m_nearTee );
        m_thrown += o.m_thrown, m_met += o.m_met, m_stuck += o.m_stuck, m_hit += o.m_hit, m_onTop += o.m_onTop;
        m_longest = std::max( m_longest, o.m_longest ), m_fastest = std::max( m_fastest, o.m_fastest );
        m_reliefs += o.m_reliefs, m_noRelief += o.m_noRelief, m_badRelief += o.m_badRelief, m_far += o.m_far,
            m_farOther += o.m_farOther, m_atTee += o.m_atTee;
        m_wet += o.m_wet, m_wetBad += o.m_wetBad, m_boards += o.m_boards, m_boardIn += o.m_boardIn;
        m_slowest = std::max( m_slowest, o.m_slowest );
        m_plays += o.m_plays, m_playStuck += o.m_playStuck, m_restIn += o.m_restIn, m_strokes += o.m_strokes,
            m_bare += o.m_bare, m_hits += o.m_hits, m_drops += o.m_drops, m_looks += o.m_looks,
            m_blocked += o.m_blocked;
    }
};

/** @brief Keeps a line for the log (TextFormat()'s buffers are not for several threads). */
template <typename... Args>
void note( std::vector<std::string> &notes, const char *fmt, Args... args )
{
    char line[256];
    std::snprintf( line, sizeof( line ), fmt, args... );
    if ( notes.size() < 24 ) notes.push_back( line );
}

/** @brief Rolls, hits or drops one ball at a stand and looks where it ends and whether it came to anybody. */
void throwAt( const Terrain &t, const CrowdPlanS &plan, const ObstacleS &b, float yaw, int kind, PlacesS &sum )
{
    const Vector2 d = { std::sin( yaw ), std::cos( yaw ) };
    const float   away = b.reach() + ( kind == 1 ? 3.0f : 1.2f );
    BallWorldS    w;
    w.m_terrain = &t, w.m_pin = t.pin(), w.m_trees = false;
    BallS ball;
    if ( kind == 2 )
    {
        // straight down on them, as a high wedge
        launchBall( ball, { b.m_at.x + d.x * b.m_halfX * 0.6f, b.m_at.y + 9.0f, b.m_at.z + d.y * b.m_halfZ * 0.6f },
                    { d.x * 2.0f, -14.0f, d.y * 2.0f }, {} );
        ball.m_phase = BallPhaseE::FLIGHT;
    }
    else
    {
        const float x = b.m_at.x - d.x * away, z = b.m_at.z - d.y * away;
        if ( obstacleDistance( t.obstacles(), x, z ) < 0.12f ) return;
        const Vector3 p = { x, t.heightAt( x, z ) + BallRadius, z };
        if ( kind == 0 )
            launchBall( ball, p, { d.x * 9.0f, 0.4f, d.y * 9.0f }, {} );   // rolled at them
        else
            launchBall( ball, p, { d.x * 42.0f, 6.0f, d.y * 42.0f },
                        spinVector( { d.x, 0, d.y }, 300.0f, 0.0f ) );   // a thin iron from three metres
    }
    ++sum.m_thrown;
    std::vector<BallEventS> events;
    float                   time = 0.0f;
    bool                    hit = false;
    while ( ( ball.m_phase == BallPhaseE::FLIGHT || ball.m_phase == BallPhaseE::ROLL ) && time < 40.0f )
    {
        stepBall( ball, w, PhysicsStep, &events );
        time += PhysicsStep;
        for ( const CrowdPersonS &q : plan.m_people )
            hit = hit || ( std::hypot( ball.m_pos.x - q.m_at.x, ball.m_pos.z - q.m_at.z ) < 0.20f &&
                           ball.m_pos.y < q.m_at.y + crowdHeight( q ) );
        for ( const CrowdStandS &s : plan.m_stands )
            hit = hit || ( s.m_dog && std::hypot( ball.m_pos.x - s.m_dogAt.x, ball.m_pos.z - s.m_dogAt.z ) < 0.14f &&
                           ball.m_pos.y < s.m_dogAt.y + 0.4f );
    }
    bool met = false;
    for ( const BallEventS &e : events ) met = met || e.m_kind == BallEventE::OBSTACLE;
    sum.m_met += met ? 1 : 0;
    sum.m_longest = std::max( sum.m_longest, time );
    sum.m_stuck += time >= 40.0f ? 1 : 0;
    sum.m_hit += hit ? 1 : 0;
    if ( ball.m_phase == BallPhaseE::REST )
        sum.m_onTop += obstacleDistance( t.obstacles(), ball.m_pos.x, ball.m_pos.z ) < 0.0f ? 1 : 0;
}

/** @brief The free drop beside or behind a stand. */
void reliefAt( const Terrain &t, const ObstacleS &b, float yaw, float gap, PlacesS &sum )
{
    const float    r = b.reach() + gap, x = b.m_at.x + std::sin( yaw ) * r, z = b.m_at.z + std::cos( yaw ) * r;
    const Vector3  from = { x, t.heightAt( x, z ) + BallRadius, z };
    const SurfaceE lie = t.surfaceAt( x, z );
    if ( lie == SurfaceE::WATER || lie == SurfaceE::OB || lie == SurfaceE::PUTTING_GREEN ) return;
    const bool needs =
        obstacleCrowdInWay( t.obstacles(), from, t.pin() ) || obstacleDistance( t.obstacles(), x, z ) < ReliefAt;
    Vector3 to{};
    if ( !obstacleRelief( t, from, to ) )
    {
        sum.m_noRelief += needs ? 1 : 0;
        return;
    }
    ++sum.m_reliefs;
    const Vector2  pin = { t.pin().x, t.pin().z };
    const SurfaceE s = t.surfaceAt( to.x, to.z );
    const bool     nearer = Vector2Distance( { to.x, to.z }, pin ) < Vector2Distance( { x, z }, pin ) - 0.03f;
    sum.m_badRelief += nearer || obstacleDistance( t.obstacles(), to.x, to.z ) < ReliefTo - 0.02f ||
                               s == SurfaceE::WATER || s == SurfaceE::OB || s == SurfaceE::BUNKER ||
                               s == SurfaceE::PUTTING_GREEN
                           ? 1
                           : 0;
}

/** @brief One play of a hole by the computer golfer; what the usual cameras see on the way. */
int playHole( const Terrain &t, unsigned seed, const CrowdPlanS &plan, PlacesS &sum, bool &stuck )
{
    HolePlay         play;
    const CharacterS golfer = averageCharacter();
    Autopilot        pilot( skillOf( static_cast<SkillLevelE>( 1 ) ), seed * 3u + 5u );
    play.start( t, seed, 1.0f );
    pilot.beginHole();
    const DifficultyS diff = difficultyFor( 1 );
    stuck = false;
    while ( !play.finished() )
    {
        const ShotPlanS plan2 = pilot.plan( play, golfer );
        // From behind the ball towards the pin: who stands in between is left out of the picture; count how often.
        const Vector3 ball = play.ballPos(), pin = t.pin();
        const Vector2 to = Vector2Normalize( { pin.x - ball.x, pin.z - ball.z } );
        const Vector3 eye = { ball.x - to.x * 5.0f, ball.y + 1.7f, ball.z - to.y * 5.0f };
        for ( const CrowdPersonS &q : plan.m_people )
        {
            ++sum.m_looks;
            sum.m_blocked += crowdBlocks( q.m_at, crowdHeight( q ), eye, ball ) ? 1 : 0;
        }
        play.hit( computeLaunch( plan2.m_setup,
                                 pilot.swing( plan2, meterWindow( plan2.m_setup, golfer, play.lie(), diff ) ), golfer,
                                 play.lie() ) );
        OutcomeE                o = OutcomeE::NONE;
        std::vector<BallEventS> events;
        for ( int i = 0; i < 60 * 70 && o == OutcomeE::NONE; ++i ) o = play.update( 1.0f / 60.0f, &events );
        for ( const BallEventS &e : events ) sum.m_hits += e.m_kind == BallEventE::OBSTACLE ? 1 : 0;
        if ( o == OutcomeE::NONE )
        {
            stuck = true;
            break;
        }
        sum.m_drops += play.relieved() ? 1 : 0;
        if ( !play.finished() )
            sum.m_restIn += !play.onTee() && obstacleDistance( t.obstacles(), play.ballPos().x, play.ballPos().z ) <
                                                 ReliefAt - 0.02f
                                ? 1
                                : 0;
    }
    return play.strokes();
}

/** @brief Tee shots, with a body nothing reaches and with none: the same to the last bit. */
void farBody( Terrain &t, PlacesS &sum )
{
    std::vector<ObstacleS> farAway( 1 );
    farAway[0].m_kind = ObstacleKindE::CROWD;
    farAway[0].m_at = { t.gridMin().x - 400.0f, 0.0f, t.gridMin().y - 400.0f };
    const Vector3 tee = t.tee(), pin = t.pin();
    for ( int k = 0; k < 4; ++k )
    {
        const float yaw = std::atan2( pin.x - tee.x, pin.z - tee.z ) + 0.12f * ( static_cast<float>( k ) - 1.5f );
        BallS       a, b;
        for ( int pass = 0; pass < 2; ++pass )
        {
            t.setObstacles( pass ? farAway : std::vector<ObstacleS>{} );
            Rng        rng( 77u + static_cast<unsigned>( k ) );
            BallWorldS w;
            w.m_terrain = &t, w.m_pin = pin, w.m_rng = &rng;
            BallS      &x = pass ? b : a;
            const float v = 32.0f + 8.0f * static_cast<float>( k );
            launchBall(
                x, { tee.x, tee.y + BallRadius, tee.z }, { std::sin( yaw ) * v, 10.0f, std::cos( yaw ) * v },
                spinVector( { std::sin( yaw ), 0, std::cos( yaw ) }, 260.0f, 12.0f * static_cast<float>( k - 2 ) ) );
            simulateBall( x, w, PhysicsStep, nullptr );
        }
        ++sum.m_far;
        sum.m_farOther += std::memcmp( &a.m_pos, &b.m_pos, sizeof( Vector3 ) ) != 0 || a.m_phase != b.m_phase ? 1 : 0;
    }
    t.setObstacles( {} );
}

/** @brief Everybody of a hole at a level stands where they may. */
void placeChecks( const Terrain &t, const CrowdPlanS &p, int level, const std::string &name, PlacesS &sum,
                  std::vector<std::string> &notes )
{
    const Vector2 tee = { t.tee().x, t.tee().z }, pin = { t.pin().x, t.pin().z };
    auto          ground = [&]( Vector3 at, float r, const char *who )
    {
        const Vector2 q = { at.x, at.z };
        for ( int k = 0; k < 5; ++k )
        {
            const float    x = q.x + ( k == 1 ? r : k == 2 ? -r : 0.0f ), z = q.y + ( k == 3 ? r : k == 4 ? -r : 0.0f );
            const SurfaceE s = t.surfaceAt( x, z );
            if ( s != SurfaceE::ROUGH && s != SurfaceE::SEMIROUGH && s != SurfaceE::FOREST )
            {
                ++sum.m_surface;
                note( notes, "  %s: %s on surface %d", name.c_str(), who, static_cast<int>( s ) );
                break;
            }
        }
        sum.m_water += t.waterLevelAt( q.x, q.y ) != Terrain::NoWater ? 1 : 0;
        const float along = t.alongOf( q );
        if ( offLine( q, tee, pin ) < 3.4f || Vector2Distance( q, t.centreAt( along ) ) < 3.4f ||
             t.fairwayEdgeAt( q.x, q.y ) < 0.5f )
        {
            ++sum.m_line;
            note( notes, "  %s: %s %.1f m from the line to the pin, %.1f m from the middle", name.c_str(), who,
                  offLine( q, tee, pin ), Vector2Distance( q, t.centreAt( along ) ) );
        }
        std::vector<int> near;
        t.treesNear( q.x, q.y, 6.0f, near );
        for ( int i : near )
        {
            const TreeS &tr = t.trees()[static_cast<size_t>( i )];
            const float  d = std::hypot( tr.m_pos.x - q.x, tr.m_pos.z - q.y ),
                         c = std::hypot( tr.m_pos.x + tr.m_crownOff.x - q.x, tr.m_pos.z + tr.m_crownOff.y - q.y );
            if ( d > tr.m_trunk + 0.25f && c > crownReach( tr, 0.6f ) && c > crownReach( tr, 1.2f ) ) continue;
            ++sum.m_tree;
            note( notes, "  %s: %s in a tree", name.c_str(), who );
        }
        sum.m_float += std::fabs( at.y - t.heightAt( q.x, q.y ) ) > 0.03f ? 1 : 0;
        sum.m_nearPin = std::min( sum.m_nearPin, Vector2Distance( q, pin ) ),
        sum.m_nearTee = std::min( sum.m_nearTee, Vector2Distance( q, tee ) );
    };
    int rivals = 0;
    for ( size_t i = 0; i < p.m_people.size(); ++i )
    {
        const CrowdPersonS &q = p.m_people[i];
        ground( q.m_at, 0.25f, "somebody" );
        rivals += q.m_rival ? 1 : 0, sum.m_kids += q.m_child ? 1 : 0, sum.m_sit += q.m_sits ? 1 : 0;
        for ( size_t j = 0; j < i; ++j )
            sum.m_close +=
                Vector2Distance( { q.m_at.x, q.m_at.z }, { p.m_people[j].m_at.x, p.m_people[j].m_at.z } ) < 0.45f ? 1
                                                                                                                  : 0;
        // Everybody is well inside their stand's body.
        const CrowdStandS     &s = p.m_stands[static_cast<size_t>( q.m_stand )];
        std::vector<ObstacleS> all, one;
        crowdObstacles( p, all );
        one.push_back( all[static_cast<size_t>( q.m_stand )] );
        if ( obstacleDistance( one, q.m_at.x, q.m_at.z ) > -0.2f ||
             q.m_at.y + crowdHeight( q ) > s.m_at.y + s.m_top + 0.04f )
        {
            ++sum.m_outside;
            note( notes, "  %s: somebody sticks out of the stand (%.2f m, %.2f m over it)", name.c_str(),
                  obstacleDistance( one, q.m_at.x, q.m_at.z ), q.m_at.y + crowdHeight( q ) - s.m_at.y - s.m_top );
        }
        if ( !q.m_sits && std::hypot( q.m_at.x - pin.x, q.m_at.z - pin.y ) < 40.0f )
        {
            float d = q.m_yaw - std::atan2( pin.x - q.m_at.x, pin.y - q.m_at.z );
            d = std::atan2( std::sin( d ), std::cos( d ) );
            sum.m_away += std::fabs( d ) > 0.2f ? 1 : 0;
        }
    }
    for ( const CrowdStandS &s : p.m_stands )
        if ( s.m_dog ) ground( s.m_dogAt, 0.15f, "a dog" ), ++sum.m_dogs;
    if ( Vector3 board{}; masterBoardAt( t, board ) )
    {
        // The board with the two ways stands free, not among the friends beside the tee.
        std::vector<ObstacleS> all;
        crowdObstacles( p, all );
        ++sum.m_boards;
        if ( !all.empty() && obstacleDistance( all, board.x, board.z ) < 1.5f )
        {
            ++sum.m_boardIn;
            note( notes, "  %s: the board stands %.1f m from the spectators", name.c_str(),
                  obstacleDistance( all, board.x, board.z ) );
        }
    }
    const int n = static_cast<int>( p.m_people.size() );
    sum.m_people += n, sum.m_empty += n == 0 ? 1 : 0, sum.m_bodies += static_cast<int>( p.m_stands.size() );
    if ( level == CROWD_FULL )
    {
        sum.m_full += n, sum.m_least = std::min( sum.m_least, n ), sum.m_most = std::max( sum.m_most, n );
        sum.m_noRival += rivals != 1 ? 1 : 0;
        if ( n < 16 ) note( notes, "  %s: only %d at the last green", name.c_str(), n );
    }
}

/** @brief Balls in the water near the green: where they are dropped nobody stands right before them. */
void waterDrops( const Terrain &t, PlacesS &sum )
{
    const Vector3 pin = t.pin();
    for ( float z = pin.z - 36.0f; z <= pin.z + 36.0f; z += 3.0f )
        for ( float x = pin.x - 36.0f; x <= pin.x + 36.0f; x += 3.0f )
        {
            if ( t.surfaceAt( x, z ) != SurfaceE::WATER ) continue;
            const Vector3 at = findDrop( t, { x, t.heightAt( x, z ), z }, t.tee() );
            ++sum.m_wet;
            if ( obstacleDistance( t.obstacles(), at.x, at.z ) < ReliefAt ||
                 obstacleCrowdInWay( t.obstacles(), at, pin ) )
                ++sum.m_wetBad;
        }
}

/** @brief Everything about one hole. */
void holeChecks( const HoleSpecS &h, PlacesS &sum, std::vector<std::string> &notes )
{
    Terrain t;
    t.build( h );
    ++sum.m_holes;
    farBody( t, sum );
    bool      stuck = false;
    PlacesS   ignore;
    const int bare = playHole( t, h.m_seed + 9u, {}, ignore, stuck );
    for ( const int level : { CROWD_FEW, CROWD_SOME, CROWD_FULL } )
    {
        const auto       t0 = std::chrono::steady_clock::now();
        const CrowdPlanS plan = crowdPlan( t, level, {} );
        sum.m_slowest = std::max(
            sum.m_slowest, std::chrono::duration<float, std::milli>( std::chrono::steady_clock::now() - t0 ).count() );
        const CrowdPlanS again = crowdPlan( t, level, {} );
        bool same = plan.m_people.size() == again.m_people.size() && plan.m_stands.size() == again.m_stands.size();
        for ( size_t i = 0; same && i < plan.m_people.size(); ++i )
            same = std::memcmp( &plan.m_people[i].m_at, &again.m_people[i].m_at, sizeof( Vector3 ) ) == 0;
        sum.m_unstable += same ? 0 : 1;
        placeChecks( t, plan, level, h.m_nameEn, sum, notes );
        std::vector<ObstacleS> bodies;
        crowdObstacles( plan, bodies );
        t.setObstacles( bodies );
        if ( level != CROWD_FULL ) continue;
        for ( const ObstacleS &b : bodies )
        {
            for ( int k = 0; k < 6; ++k )
            {
                throwAt( t, plan, b, static_cast<float>( k ) * Pi / 3.0f + 0.2f, k % 2, sum );
                reliefAt( t, b, static_cast<float>( k ) * Pi / 3.0f + 0.5f, k % 2 ? 0.1f : 2.5f, sum );
            }
            for ( int k = 0; k < 3; ++k ) throwAt( t, plan, b, 0.4f + 2.1f * static_cast<float>( k ), 2, sum );
        }
        waterDrops( t, sum );
        // Tee shots: the way the hole goes and to the flag, ten degrees to both sides, off low as with a long club.
        const Vector2 tee = { t.tee().x, t.tee().z }, pin = { t.pin().x, t.pin().z };
        for ( const float along : { 60.0f, 150.0f, -1.0f } )
        {
            const Vector2 aim = along > 0.0f ? t.centreAt( along ) : pin;
            const float   yaw = std::atan2( aim.x - tee.x, aim.y - tee.y );
            for ( int k = -4; k <= 4; ++k )
            {
                const float a = yaw + static_cast<float>( k ) * 2.5f * DegToRad;
                BallWorldS  w;
                w.m_terrain = &t, w.m_pin = t.pin(), w.m_trees = false;
                BallS                   b;
                std::vector<BallEventS> ev;
                launchBall( b, { t.tee().x, t.tee().y + BallRadius + 0.02f, t.tee().z },
                            { std::sin( a ) * 55.0f, 8.0f, std::cos( a ) * 55.0f },
                            spinVector( { std::sin( a ), 0, std::cos( a ) }, 250.0f, 0.0f ) );
                for ( int i = 0; i < 400 && b.m_phase == BallPhaseE::FLIGHT &&
                                 Vector2Distance( { b.m_pos.x, b.m_pos.z }, tee ) < 45.0f;
                      ++i )
                    stepBall( b, w, PhysicsStep, &ev );
                for ( const BallEventS &e : ev ) sum.m_atTee += e.m_kind == BallEventE::OBSTACLE ? 1 : 0;
            }
        }
        sum.m_strokes += playHole( t, h.m_seed + 9u, plan, sum, stuck ), sum.m_bare += bare;
        ++sum.m_plays, sum.m_playStuck += stuck ? 1 : 0;
    }
}

/** @brief All holes of all courses, shared among a few threads. */
void placesSuite( SimLog &log )
{
    struct JobS
    {
        int m_course, m_hole;
    };
    std::vector<JobS> jobs;
    for ( int c = 0; c < courseCount(); ++c )
        for ( int h = 0; h < static_cast<int>( course( c ).m_holes.size() ); ++h ) jobs.push_back( { c, h } );
    std::vector<PlacesS>                  sums( jobs.size() );
    std::vector<std::vector<std::string>> notes( jobs.size() );
    std::atomic<size_t>                   next{ 0 };
    const unsigned                        n = std::clamp( std::thread::hardware_concurrency(), 1u, 6u );
    std::vector<std::thread>              pool;
    for ( unsigned k = 0; k < n; ++k )
        pool.emplace_back(
            [&]()
            {
                for ( size_t i = next++; i < jobs.size(); i = next++ )
                    holeChecks( course( jobs[i].m_course ).m_holes[static_cast<size_t>( jobs[i].m_hole )], sums[i],
                                notes[i] );
            } );
    for ( std::thread &th : pool ) th.join();
    PlacesS s;
    int     shown = 0;
    for ( size_t i = 0; i < jobs.size(); ++i )
    {
        s.add( sums[i] );
        for ( const std::string &l : notes[i] )
            if ( shown++ < 16 ) log.info( "%s", l.c_str() );
    }
    log.check( s.m_farOther == 0, "without spectators every flight is the same to the last bit (%d of %d differ)",
               s.m_farOther, s.m_far );
    log.check(
        s.m_unstable == 0 && s.m_empty == 0,
        "%d holes, three times: %d people, the same places every time (%d not), somebody on every hole (%d empty)",
        s.m_holes, s.m_people, s.m_unstable, s.m_empty );
    log.check( s.m_surface == 0 && s.m_water == 0,
               "nobody on a green, a fairway, a tee, a path, in a bunker or in water (%d, %d)", s.m_surface,
               s.m_water );
    log.check( s.m_line == 0, "nobody on the line of play (%d); the nearest %.1f m from the pin, %.1f m from the tee",
               s.m_line, s.m_nearPin, s.m_nearTee );
    log.check( s.m_tree == 0 && s.m_float == 0 && s.m_close == 0 && s.m_away == 0,
               "nobody in a tree (%d), over the ground (%d), in a neighbour (%d) or turned away (%d)", s.m_tree,
               s.m_float, s.m_close, s.m_away );
    log.check( s.m_outside == 0, "everybody stands inside the stand's soft body (%d do not)", s.m_outside );
    const float full = static_cast<float>( s.m_full ) / static_cast<float>( std::max( 1, s.m_holes ) );
    log.check(
        full > 24.0f && full < 40.0f && s.m_least >= 12 && s.m_most <= 46 && s.m_noRival == 0,
        "a last hole has %.0f people (%d to %d), one place for the rival (%d without); %d dogs, %d children, %d on blankets",
        full, s.m_least, s.m_most, s.m_noRival, s.m_dogs, s.m_kids, s.m_sit );
    log.check( s.m_met * 10 > s.m_thrown * 7 && s.m_stuck == 0 && s.m_onTop == 0,
               "%d balls thrown at them: %d kept off, none stuck (%d) or left on top (%d), the longest rolls %.0f s",
               s.m_thrown, s.m_met, s.m_stuck, s.m_onTop, s.m_longest );
    log.check( s.m_hit == 0, "nobody is ever hit (%d)", s.m_hit );
    log.check( s.m_badRelief == 0 && s.m_noRelief * 25 < s.m_reliefs,
               "free drops: %d, never nearer the hole, in water or sand (%d are); %d without a place", s.m_reliefs,
               s.m_badRelief, s.m_noRelief );
    log.check( s.m_wet > 0 && s.m_wetBad == 0,
               "%d balls in the water by a green are dropped with nobody right before them (%d are not)", s.m_wet,
               s.m_wetBad );
    log.check( s.m_boards >= 24 && s.m_boardIn == 0,
               "the master holes' boards stand clear of the friends beside the tee (%d of %d do not)", s.m_boardIn,
               s.m_boards );
    log.check( s.m_atTee == 0, "a tee shot up to ten degrees off meets nobody near the tee (%d do)", s.m_atTee );
    const float more = static_cast<float>( s.m_strokes - s.m_bare ) / static_cast<float>( std::max( 1, s.m_holes ) );
    log.check(
        s.m_playStuck == 0 && s.m_restIn == 0 && std::fabs( more ) < 0.2f,
        "%d holes played before a full house: no ball stuck (%d) or left at a stand (%d); %d knocks, %d free drops, %+.3f strokes a hole",
        s.m_plays, s.m_playStuck, s.m_restIn, s.m_hits, s.m_drops, more );
    log.info( "  the slowest plan took %.1f ms", s.m_slowest );
    log.info( "  %d of %d looks from behind the ball would have met somebody (left out of the picture)", s.m_blocked,
              s.m_looks );
}

/** @brief A round's best shots build its holes again: each one with its own guests. */
void againSuite( SimLog &log )
{
    Terrain t;
    t.build( course( 0 ).m_holes[0] );
    crowdRoundStart();
    crowdBegin( 16, CROWD_SOME, -1 );
    crowdBegin( 17, CROWD_FULL, 3 );
    auto build = [&]( int hole, int level, int rival )
    {
        std::vector<ObstacleS> list;
        crowdGround( t, hole, list );
        return crowdLevelLoaded() == level && crowdRival() == rival && list.empty() == ( level == CROWD_NONE );
    };
    const bool last = build( 17, CROWD_FULL, 3 ), before = build( 16, CROWD_SOME, -1 ), back = build( 17, CROWD_FULL, 3 ),
               none = build( 5, CROWD_NONE, -1 );
    log.check( last && before && back && none,
               "a hole built again has its own guests: the rival only at the last green (%d %d %d %d)", last, before, back,
               none );
    crowdRoundStart();
}

/** @brief Who stands between a camera and the ball is left out of the picture. */
void viewSuite( SimLog &log )
{
    const Vector3 ball = { 0.0f, 0.02f, 0.0f }, eye = { 0.0f, 1.8f, -6.0f };
    log.check( crowdBlocks( { 0.1f, 0.0f, -3.0f }, 1.2f, eye, ball ) &&
                   crowdBlocks( { -0.2f, 0.0f, -0.6f }, 1.2f, eye, ball ),
               "somebody before the ball is in the way" );
    log.check( !crowdBlocks( { 0.1f, 0.0f, 3.0f }, 1.2f, eye, ball ) &&
                   !crowdBlocks( { 2.6f, 0.0f, -3.0f }, 1.2f, eye, ball ) &&
                   !crowdBlocks( { 0.0f, 0.0f, -8.0f }, 1.2f, eye, ball ),
               "behind the ball, well beside the look and behind the camera nobody is" );
    log.check( !crowdBlocks( { 0.0f, 0.0f, 20.0f }, 1.2f, { 0.0f, 9.0f, 0.0f }, { 0.0f, 9.0f, 60.0f } ),
               "a look over their heads is free" );
    log.check( crowdBlocks( { 0.3f, 0.0f, 0.2f }, 1.2f, { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, -9.0f } ),
               "a camera standing among them sees nobody's coat" );
}

/** @brief The figures: every piece is there, the golfers' shader still has what the crowd's is made of. */
void figureSuite( SimLog &log )
{
    int empty = 0, corners = 0;
    for ( int k = 0; k < static_cast<int>( CrowdPieceE::COUNT ); ++k )
    {
        Mesh m = crowdPiece( k, false );
        empty += m.vertexCount > 0 ? 0 : 1;
        corners += m.vertexCount;
        crowdPieceFree( m );
    }
    int               missed = -1;
    const std::string fs = crowdFragment( FigureFs, &missed );
    log.check( empty == 0 && corners < 60000, "every piece of the figures has its mesh (%d corners in all)", corners );
    log.check( missed == 0 && !fs.empty(), "the crowd's shading is the golfers' (%d of its parts not found)", missed );
}

/** @brief They follow the ball, keep still during a swing, clap when there is a reason to. */
void actingSuite( SimLog &log )
{
    constexpr float Dt = 1.0f / 60.0f;
    float           loudest = 0.0f, lively = 0.0f, worstGaze = 0.0f;
    int             clapped = 0, quiet = 0, people = 0;
    for ( unsigned seed = 1; seed <= 24; ++seed )
    {
        CrowdPersonS p;
        p.m_at = { 0.0f, 0.0f, 0.0f }, p.m_yaw = 0.0f, p.m_seed = seed * 977u, p.m_child = seed % 5 == 0,
        p.m_size = p.m_child ? 0.7f : 1.0f;
        CrowdActor a;
        a.start( p, static_cast<CrowdPropE>( seed % 4 ), 0.6f );
        CrowdSceneS s;
        s.m_ball = { 3.0f, 0.0f, 6.0f }, s.m_golfer = { 3.4f, 0.0f, 6.0f }, s.m_pin = { 0.0f, 0.0f, 9.0f };
        ++people;
        for ( int i = 0; i < 180; ++i ) a.update( Dt, s ), s.m_time += Dt, lively = std::max( lively, a.stir() );
        // A swing: a moment to fall still, then nothing moves.
        s.m_hush = true;
        for ( int i = 0; i < 60; ++i ) a.update( Dt, s ), s.m_time += Dt;
        for ( int i = 0; i < 180; ++i ) a.update( Dt, s ), s.m_time += Dt, loudest = std::max( loudest, a.stir() );
        // The ball flies past from the left to the right: the heads turn with it.
        s.m_hush = false, s.m_flying = true;
        for ( int i = 0; i < 120; ++i )
        {
            s.m_ball = { 7.0f - 14.0f * static_cast<float>( i ) / 119.0f, 2.0f, 8.0f };
            a.update( Dt, s ), s.m_time += Dt;
            if ( i > 40 && !a.clapping() )
                worstGaze = std::max( worstGaze, std::fabs( std::atan2( s.m_ball.x, s.m_ball.z ) -
                                                            ( a.pose().m_turn + a.pose().m_headYaw ) ) );
        }
        s.m_flying = false;
        a.cue( CrowdCueE::CLAP, 0.8f );
        bool claps = false;
        for ( int i = 0; i < 150; ++i ) a.update( Dt, s ), s.m_time += Dt, claps = claps || a.clapping();
        clapped += claps ? 1 : 0;
        for ( int i = 0; i < 600; ++i ) a.update( Dt, s ), s.m_time += Dt;
        quiet += a.clapping() ? 0 : 1;
    }
    log.check( loudest < 0.02f && lively > loudest,
               "during a swing everybody holds still (%.4f at most, else up to %.2f)", loudest, lively );
    log.check( worstGaze < 0.8f,
               "a ball that flies past is followed (%.0f degrees behind at most, the eyes do the rest)",
               worstGaze * 180.0f / Pi );
    log.check( clapped == people && quiet == people, "%d of %d clap when asked to, and all stop again", clapped,
               people );
}

/** @brief The applause comes from where they stand. */
void soundSuite( SimLog &log )
{
    float l = 0.0f, r = 0.0f, l2 = 0.0f, r2 = 0.0f;
    galleryGains( 0.7f, 0.0f, l, r );
    log.check( l == 1.0f && r == 1.0f, "with nobody there every sound is as it was" );
    galleryGains( -0.8f, 1.0f, l, r );
    galleryGains( 0.8f, 1.0f, l2, r2 );
    log.check( l > r * 1.5f && std::fabs( l - r2 ) < 1e-4f && std::fabs( r - l2 ) < 1e-4f,
               "from the left it is louder on the left (%.2f, %.2f), and the other way round", l, r );
    bool smooth = true;
    for ( int k = 0; k <= 20; ++k )
    {
        galleryGains( 0.3f, static_cast<float>( k ) / 20.0f, l, r );
        smooth = smooth && l >= 0.0f && r >= 0.0f && l <= 2.0f && r <= 2.0f;
    }
    log.check( smooth, "no distance makes it burst" );
}

/** @brief The suite. */
void crowdSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    whenSuite( log );
    viewSuite( log );
    figureSuite( log );
    actingSuite( log );
    soundSuite( log );
    againSuite( log );
    storySuite( log );
    placesSuite( log );
}

const SimSuiteRegistrarS g_suite( "crowd", &crowdSuite );   ///< --suite crowd

}   // namespace

}   // namespace evergreen
