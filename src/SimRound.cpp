/**
 * @file SimRound.cpp
 * @brief A computer's round for the suites.
 * @author Rene Weller
 */
#include "SimRound.h"

#include "Autopilot.h"
#include "Characters.h"
#include "Clubs.h"
#include "Config.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace evergreen
{

void simRecordHole( GhostRecorder &rec, const Terrain &t, int hole, unsigned seed, float &worst )
{
    Autopilot        pilot( skillOf( SkillLevelE::CLUB ), seed );
    const CharacterS golfer = averageCharacter();
    HolePlay         play;
    play.start( t, seed );
    pilot.beginHole();
    rec.holeStart( hole, t.hole().m_par );
    while ( !play.finished() )
    {
        const ShotPlanS plan = pilot.plan( play, golfer );
        play.hit( computeLaunch(
            plan.m_setup, pilot.swing( plan, meterWindow( plan.m_setup, golfer, play.lie(), difficultyFor( 1 ) ) ),
            golfer, play.lie() ) );
        rec.strike( play.shotOrigin() );
        std::vector<Vector3>    flown;
        std::vector<BallEventS> events;
        OutcomeE                o = OutcomeE::NONE;
        for ( int i = 0; i < 60 * 70 && o == OutcomeE::NONE; ++i )
        {
            events.clear();
            o = play.update( 1.0f / 60.0f, &events );
            bool keep = false;
            for ( const BallEventS &e : events )
                keep = keep || e.m_kind == BallEventE::LAND || e.m_kind == BallEventE::BOUNCE;
            const bool lost = o == OutcomeE::WATER || o == OutcomeE::OB || o == OutcomeE::PICKUP;
            if ( !lost || flown.empty() ) flown.push_back( play.ballPos() );
            rec.step( 1.0f / 60.0f, flown.back(), keep );
        }
        rec.shotEnd( flown.back(), o == OutcomeE::HOLED, o == OutcomeE::WATER || o == OutcomeE::OB );
        const GhostShotS &shot = rec.run().m_holes.back().m_shots.back();
        for ( size_t i = 0; i < flown.size(); ++i )
            worst = std::max( worst, Vector3Distance( shot.at( ( i + 1 ) / 60.0f ), flown[i] ) );
        if ( o == OutcomeE::NONE ) break;
    }
    rec.holeDone( play.strokes() );
}

bool simSameRun( const GhostRunS &a, const GhostRunS &b, float &worst )
{
    if ( a.m_key != b.m_key || a.m_date != b.m_date || a.m_difficulty != b.m_difficulty ||
         a.m_holes.size() != b.m_holes.size() )
        return false;
    for ( size_t h = 0; h < a.m_holes.size(); ++h )
    {
        const GhostHoleS &p = a.m_holes[h], &q = b.m_holes[h];
        if ( p.m_hole != q.m_hole || p.m_par != q.m_par || p.m_strokes != q.m_strokes ||
             p.m_shots.size() != q.m_shots.size() )
            return false;
        for ( size_t s = 0; s < p.m_shots.size(); ++s )
        {
            const GhostShotS &x = p.m_shots[s], &y = q.m_shots[s];
            if ( x.m_holed != y.m_holed || x.m_lost != y.m_lost || x.m_path.size() != y.m_path.size() ) return false;
            for ( size_t i = 0; i < x.m_path.size(); ++i )
            {
                if ( x.m_path[i].m_ms != y.m_path[i].m_ms ) return false;
                worst = std::max( worst, Vector3Distance( x.m_path[i].m_pos, y.m_path[i].m_pos ) );
            }
        }
    }
    return true;
}

}   // namespace evergreen
