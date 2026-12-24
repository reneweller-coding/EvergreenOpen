/**
 * @file Sim_Highlights.cpp
 * @brief The highlights suite: the round's best shots (Highlights.h). Which shots count, three different ones, a shot
 *        taken back, the memory over a long round, the thinned paths; the cameras of real rounds on every course: room to
 *        stand, above the ground, the ball in view.
 * @author Rene Weller
 */
#include "Course.h"
#include "Highlights.h"
#include "Rng.h"
#include "Sim.h"
#include "SimRound.h"

#include <raymath.h>

#include <cmath>
#include <set>

namespace evergreen
{

namespace
{

/** @return a straight shot from the origin along +z */
HighlightS shotOf( ShotTypeE type, int hole, int stroke, float from, float to, float seconds = 3.0f )
{
    HighlightS h;
    h.m_type = type;
    h.m_hole = hole;
    h.m_stroke = stroke;
    h.m_lie = stroke == 1 ? SurfaceE::TEE : type == ShotTypeE::PUTT ? SurfaceE::PUTTING_GREEN : SurfaceE::FAIRWAY;
    h.m_pin = { 0, 0, from };
    for ( int i = 0; i <= 180; ++i ) h.m_path.push_back( { seconds * i / 180.0f, { 0, 0, to * i / 180.0f } } );
    return h;
}

/** @return the facts of a shot at rest */
HighlightFactsS rest( SurfaceE end, int par = 4 )
{
    return { OutcomeE::REST, end, par };
}

/** @brief Which shots count. */
void judging( SimLog &log )
{
    const HighlightFactsS in = { OutcomeE::HOLED, SurfaceE::PUTTING_GREEN, 4 };
    auto                  kind = [&]( HighlightS h, HighlightFactsS f )
    { return highlightJudge( h, f ) ? static_cast<int>( h.m_kind ) : -1; };
    log.check( kind( shotOf( ShotTypeE::NORMAL, 0, 1, 140, 140 ), in ) == static_cast<int>( HighlightE::ACE ),
               "a hole-in-one" );
    log.check( kind( shotOf( ShotTypeE::CHIP, 0, 3, 14, 14 ), in ) == static_cast<int>( HighlightE::CHIP_IN ),
               "a chip that goes in" );
    log.check( kind( shotOf( ShotTypeE::PUTT, 0, 3, 8, 8 ), in ) == static_cast<int>( HighlightE::LONG_PUTT ) &&
                   kind( shotOf( ShotTypeE::PUTT, 0, 3, 0.8f, 0.8f ), in ) < 0,
               "a long putt, no tap-in" );
    log.check( kind( shotOf( ShotTypeE::NORMAL, 0, 2, 120, 118 ), rest( SurfaceE::PUTTING_GREEN ) ) ==
                       static_cast<int>( HighlightE::APPROACH ) &&
                   kind( shotOf( ShotTypeE::NORMAL, 0, 2, 120, 100 ), rest( SurfaceE::PUTTING_GREEN ) ) < 0,
               "an approach close to the pin, none at the green's far end" );
    log.check( kind( shotOf( ShotTypeE::NORMAL, 0, 1, 360, 220 ), rest( SurfaceE::FAIRWAY ) ) ==
                       static_cast<int>( HighlightE::DRIVE ) &&
                   kind( shotOf( ShotTypeE::NORMAL, 0, 1, 360, 220 ), rest( SurfaceE::ROUGH ) ) < 0,
               "a long drive on the fairway, none in the rough" );
    bool lost = false;
    for ( OutcomeE o : { OutcomeE::WATER, OutcomeE::OB, OutcomeE::PICKUP, OutcomeE::NONE } )
        lost = lost || kind( shotOf( ShotTypeE::NORMAL, 0, 2, 120, 119 ), { o, SurfaceE::PUTTING_GREEN, 4 } ) >= 0;
    log.check( !lost, "nothing that went into the water or out of bounds" );
    log.check( kind( shotOf( ShotTypeE::PUTT, 0, 3, 8, 5 ), rest( SurfaceE::PUTTING_GREEN ) ) < 0,
               "a missed putt is not shown" );
    HighlightS a = shotOf( ShotTypeE::NORMAL, 0, 1, 140, 140 ), b = shotOf( ShotTypeE::PUTT, 0, 3, 20, 20 ),
               c = shotOf( ShotTypeE::CHIP, 0, 3, 30, 30 );
    highlightJudge( a, in ), highlightJudge( b, in ), highlightJudge( c, in );
    log.check( a.m_score > c.m_score && c.m_score > b.m_score, "an ace before a chip-in before the longest putt" );
}

/** @brief Three of them. */
void choosing( SimLog &log )
{
    const HighlightFactsS in = { OutcomeE::HOLED, SurfaceE::PUTTING_GREEN, 4 };
    Highlights            best;
    log.check( best.choose().empty(), "nothing in a round without a shot" );
    // A round with four lovely putts, a fair approach and a drive: not three putts.
    for ( int i = 0; i < 4; ++i ) best.add( shotOf( ShotTypeE::PUTT, i, 3, 9.0f + i, 9.0f + i ), in );
    best.add( shotOf( ShotTypeE::NORMAL, 4, 2, 130, 127 ), rest( SurfaceE::PUTTING_GREEN ) );
    best.add( shotOf( ShotTypeE::NORMAL, 5, 1, 380, 215 ), rest( SurfaceE::FAIRWAY ) );
    std::vector<HighlightS> three = best.choose();
    std::set<HighlightE>    kinds;
    std::set<int>           holes;
    for ( const HighlightS &h : three ) kinds.insert( h.m_kind ), holes.insert( h.m_hole );
    log.check( three.size() == 3 && kinds.size() == 3 && holes.size() == 3, "three of three kinds, on three holes" );
    log.check( three.size() == 3 && three[2].m_kind == HighlightE::LONG_PUTT && three[2].m_value > 11.9f,
               "the best comes last: the longest putt (%.1f m)", three.empty() ? 0.0f : three.back().m_value );
    // Where there is only one kind, three of it, none twice.
    best.clear();
    for ( int i = 0; i < 9; ++i ) best.add( shotOf( ShotTypeE::PUTT, i, 3, 2.0f + i, 2.0f + i ), in );
    three = best.choose();
    log.check( three.size() == 3 && three[0].m_hole != three[1].m_hole && three[1].m_hole != three[2].m_hole &&
                   three[0].m_hole != three[2].m_hole,
               "only putts: three different ones" );
    best.clear();
    best.add( shotOf( ShotTypeE::PUTT, 0, 3, 5, 5 ), in );
    log.check( best.choose().size() == 1, "one nice shot in a short round: just that one" );
    // Taken back: the last one of that player only.
    HighlightS other = shotOf( ShotTypeE::PUTT, 0, 3, 7, 7 );
    other.m_player = 1;
    best.add( other, in );
    best.takeBack( 0 );
    three = best.choose();
    log.check( three.size() == 1 && three[0].m_player == 1, "a shot taken back is gone, the other player's stays" );
    best.add( shotOf( ShotTypeE::PUTT, 2, 3, 6, 6 ), in );
    best.add( shotOf( ShotTypeE::NORMAL, 3, 1, 380, 230 ),
              rest( SurfaceE::ROUGH ) );   // judged as nothing: the putt before counts now
    best.takeBack( 0 );
    log.check( best.choose().size() == 2, "taking back a plain shot does not take the nice one before it" );
    best.holeAgain( 2 );
    log.check( best.choose().size() == 1, "a hole started again forgets its shots" );
}

/** @brief The memory of a long round, the thinned paths. */
void memory( SimLog &log, unsigned seed )
{
    Highlights best;
    Rng        rng( seed + 5u );
    size_t     most = 0;
    int        count = 0;
    for ( int hole = 0; hole < 18; ++hole )
        for ( int p = 0; p < 4; ++p )
            for ( int k = 0; k < 6; ++k )
            {
                HighlightS h = shotOf( k == 5 ? ShotTypeE::PUTT : ShotTypeE::NORMAL, hole, k + 1,
                                       100.0f + 60.0f * rng.uniform(), 100.0f + 60.0f * rng.uniform(), 9.0f );
                h.m_player = p;
                // A wild path with a point a frame, over a minute: nothing to thin away.
                h.m_path.clear();
                for ( int i = 0; i < 4200; ++i )
                    h.m_path.push_back(
                        { i / 60.0f,
                          { rng.uniform() * 9.0f, rng.uniform() * 9.0f, static_cast<float>( i ) * 0.03f } } );
                best.add( h, { k % 2 ? OutcomeE::HOLED : OutcomeE::REST, SurfaceE::PUTTING_GREEN, 4 } );
                most = std::max( most, best.bytes() );
                count = std::max( count, best.count() );
            }
    log.check( count <= static_cast<int>( HighlightE::COUNT ) * HighlightsPerKind + 4 && most < 1000u * 1024u,
               "18 holes, four players, the worst paths there can be: %d shots kept, %d KB at most", count,
               static_cast<int>( most / 1024 ) );
    // A bouncing ball: the thinned path tells it to 1.5 cm.
    std::vector<HighlightPointS> full;
    float                        y = 20.0f, v = 12.0f, z = 0.0f;
    for ( int i = 0; i < 700; ++i )
    {
        full.push_back( { i / 60.0f, { 0, y, z } } );
        v -= 9.81f / 60.0f, y += v / 60.0f, z += 0.4f * std::exp( -i * 0.004f );
        if ( y < 0.0f ) y = -y, v = -v * 0.45f;
    }
    HighlightS thin;
    thin.m_path = highlightThin( full );
    float worst = 0.0f;
    for ( const HighlightPointS &p : full ) worst = std::max( worst, Vector3Distance( thin.at( p.m_t ), p.m_pos ) );
    log.check( worst <= 0.0152f && thin.m_path.size() < full.size() / 2,
               "a path of %d points in %d, %.1f cm off at most", static_cast<int>( full.size() ),
               static_cast<int>( thin.m_path.size() ), worst * 100.0f );
    log.check( highlightThin( {} ).empty() && highlightThin( { { 0.0f, {} } } ).size() == 1, "no path, one point" );
    std::vector<HighlightPointS> endless;
    for ( int i = 0; i < 9000; ++i ) endless.push_back( { i / 60.0f, { rng.uniform() * 5.0f, 0, i * 0.01f } } );
    const std::vector<HighlightPointS> cut = highlightThin( endless );
    log.check( static_cast<int>( cut.size() ) <= HighlightMaxPoints && cut.back().m_t == endless.back().m_t,
               "the longest roll has %d points and still its end", static_cast<int>( cut.size() ) );
}

/** @brief The cameras of a computer's rounds on every course. */
void cameras( SimLog &log, unsigned seed )
{
    int   shots = 0, places = 0, noRoom = 0, blind = 0, badMoments = 0, hidden = 0;
    float least = 1.0f, meanSeen = 0.0f, lowest = 1e9f;
    int   kinds[static_cast<int>( HighlightE::COUNT )] = {};
    for ( int c = 0; c < courseCount(); ++c )
        for ( int hole : { 1, 4, 8, 12, 17 } )
        {
            if ( hole >= static_cast<int>( course( c ).m_holes.size() ) ) continue;
            Terrain t;
            t.build( course( c ).m_holes[static_cast<size_t>( hole )] );
            GhostRecorder rec;
            rec.start( "x", 20261224, 1 );
            float off = 0.0f;
            simRecordHole( rec, t, hole, seed * 7u + static_cast<unsigned>( c * 40 + hole ), off );
            const GhostHoleS &played = rec.run().m_holes.front();
            for ( size_t k = 0; k < played.m_shots.size(); ++k )
            {
                const GhostShotS &g = played.m_shots[k];
                if ( g.m_lost || g.m_path.size() < 3 ) continue;
                HighlightS h;
                h.m_hole = hole;
                h.m_stroke = static_cast<int>( k ) + 1;
                h.m_origin = g.m_path.front().m_pos;
                h.m_pin = t.pin();
                const SurfaceE lie = t.surfaceAt( h.m_origin.x, h.m_origin.z );
                const Vector3  end = g.m_path.back().m_pos;
                h.m_type = lie == SurfaceE::PUTTING_GREEN ? ShotTypeE::PUTT : ShotTypeE::NORMAL;
                h.m_lie = lie;
                h.m_aim = std::atan2( end.x - h.m_origin.x, end.z - h.m_origin.z );
                float top = -1e9f;
                for ( const GhostPointS &p : g.m_path )
                    h.m_path.push_back( { p.m_ms / 1000.0f, p.m_pos } ),
                        top = std::max( top, p.m_pos.y - t.heightAt( p.m_pos.x, p.m_pos.z ) );
                if ( h.m_type != ShotTypeE::PUTT && top > 0.4f )   // the first time it comes down
                {
                    bool up = false;
                    for ( const HighlightPointS &p : h.m_path )
                    {
                        const float over = p.m_pos.y - t.heightAt( p.m_pos.x, p.m_pos.z );
                        up = up || over > 0.3f;
                        if ( up && over < 0.25f )
                        {
                            h.m_land = p.m_t;
                            break;
                        }
                    }
                }
                if ( !highlightJudge( h, { g.m_holed ? OutcomeE::HOLED : OutcomeE::REST, t.surfaceAt( end.x, end.z ),
                                           t.hole().m_par } ) )
                    continue;
                ++shots;
                ++kinds[static_cast<int>( h.m_kind )];
                const std::vector<HighlightCamS> plan = highlightPlan( t, h );
                bool                             order =
                    !plan.empty() && plan.front().m_from < 0.0f && std::fabs( plan.back().m_to - h.duration() ) < 1e-3f;
                if ( !plan.empty() )
                    for ( float up : { 0.35f, 1.0f } )
                        if ( !highlightSees( t, plan[0].m_pos, h.m_origin + Vector3{ 0, up, 0 } ) )
                        {
                            ++hidden;
                            log.info( "%s %d, shot %d (kind %d): the golfer is hidden at %.2f m",
                                      course( c ).m_id.c_str(), hole + 1, h.m_stroke, static_cast<int>( h.m_kind ),
                                      up );
                        }
                for ( size_t i = 0; i < plan.size(); ++i )
                {
                    const HighlightCamS &cam = plan[i];
                    ++places;
                    order = order && cam.m_to > cam.m_from && ( i == 0 || cam.m_from >= plan[i - 1].m_to - 1e-4f );
                    const float over = cam.m_pos.y - std::max( t.heightAt( cam.m_pos.x, cam.m_pos.z ),
                                                               t.waterLevelAt( cam.m_pos.x, cam.m_pos.z ) );
                    lowest = std::min( lowest, over );
                    if ( !highlightRoom( t, cam.m_pos, 0.5f ) )
                    {
                        ++noRoom;
                        log.info( "%s %d, shot %d: no room for camera %d", course( c ).m_id.c_str(), hole + 1,
                                  h.m_stroke, static_cast<int>( i ) );
                    }
                    int       see = 0;
                    const int n = 24;
                    for ( int s = 0; s <= n; ++s )
                        see += highlightSees(
                            t, cam.m_pos,
                            h.at( lerpf( std::max( 0.0f, cam.m_from ), cam.m_to, static_cast<float>( s ) / n ) ) +
                                Vector3{ 0, 0.06f, 0 } );
                    const float share = static_cast<float>( see ) / ( n + 1 );
                    meanSeen += share;
                    least = std::min( least, share );
                    if ( share < 0.6f )
                    {
                        ++blind;
                        log.info( "%s %d, shot %d (kind %d): camera %d sees the ball %.0f %% of the time",
                                  course( c ).m_id.c_str(), hole + 1, h.m_stroke, static_cast<int>( h.m_kind ),
                                  static_cast<int>( i ), share * 100.0f );
                    }
                }
                badMoments += !order;
            }
        }
    log.info( "%d shots: %d aces, %d chipped in, %d putts, %d approaches, %d drives", shots, kinds[0], kinds[1],
              kinds[2], kinds[3], kinds[4] );
    log.check( shots >= 40 && kinds[2] > 0 && kinds[3] > 0 && kinds[4] > 0,
               "real rounds on every course have shots worth showing (%d)", shots );
    log.check( badMoments == 0, "the cameras follow each other, from before the strike to the ball's rest" );
    log.check( noRoom == 0,
               "no camera stands in a tree, in the ground or in the water (%d places, the lowest %.2f m over it)",
               places, lowest );
    log.check( hidden * 25 <= shots,
               "the golfer is in view at the strike, from the knees to the head (%d of %d hidden)", hidden, shots );
    log.check( blind * 25 <= places && places > 0,
               "the ball is in view: %.0f %% of the time on average, %d of %d cameras under 60 %%",
               100.0f * meanSeen / std::max( 1, places ), blind, places );
}

void highlightsSuite( SimLog &log, unsigned seed )
{
    judging( log );
    choosing( log );
    memory( log, seed );
    cameras( log, seed );
}

const SimSuiteRegistrarS g_highlights( "highlights", &highlightsSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
