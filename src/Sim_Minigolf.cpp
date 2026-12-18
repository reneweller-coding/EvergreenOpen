/**
 * @file Sim_Minigolf.cpp
 * @brief The sim suite "minigolf": every lane of the clubhouse garden holed by a planned sequence of putts within three
 *        strokes (the windmill's sails turning), the ball never off the felt nor stuck in many random putts, the
 *        windmill's door both blocked and passable, the cup reachable from the tee round the rails.
 * @author Rene Weller
 */
#include "Minigolf.h"
#include "Rng.h"
#include "Sim.h"

#include <cmath>
#include <cstdlib>

namespace evergreen
{

namespace
{

void minigolfSuite( SimLog &log, unsigned seed )
{
    Rng rng( seed * 977u + 13u );
    for ( int i = 0; i < MiniHoleCount; ++i )
    {
        const MiniHoleS &h = miniHole( i );
        // The cup can be reached from the tee at all (round the rails).
        const float way = miniWayLeft( h, h.m_tee );
        log.check( way < 1e8f, "lane %d %s: the cup is reached from the tee round the rails (%.1f m)", i + 1, h.m_nameEn.c_str(), way );

        // A planned sequence: plan, wait for the sails where there are any, putt; at most three strokes.
        Vector2 at = h.m_tee;
        float   t = 0.0f;
        int     strokes = 0;
        bool    holed = false;
        while ( strokes < 3 && !holed )
        {
            const MiniPlanS p = miniPlan( h, at, 180, 22 );
            const float     ts = miniStrikeTime( h, at, p, t );
            MiniBallS       b;
            b.m_pos = at;
            miniStrike( b, p.m_aim, p.m_power );
            bool esc = false;
            miniSimulate( b, h, ts, &esc );
            ++strokes;
            log.info( "lane %d stroke %d: aim %.0f deg, power %.2f -> %s at %.2f %.2f%s", i + 1, strokes, p.m_aim * RadToDeg, p.m_power,
                      b.m_phase == MiniPhaseE::HOLED ? "in" : b.m_phase == MiniPhaseE::WATER ? "pond" : "rest", b.m_pos.x, b.m_pos.y, esc ? " (escaped!)" : "" );
            if ( b.m_phase == MiniPhaseE::HOLED ) holed = true;
            else if ( b.m_phase == MiniPhaseE::WATER ) ++strokes;   // a stroke more, again from where it was
            else at = b.m_pos;
            t = ts + b.m_time + 3.0f;
        }
        log.check( holed, "lane %d %s: holed by a planned sequence within 3 strokes (%d)", i + 1, h.m_nameEn.c_str(), strokes );

        // Random putts, one after the other from where the ball came to rest: never off the felt, never endless.
        int     escapes = 0, endless = 0, inCup = 0, splashes = 0;
        Vector2 from = h.m_tee;
        for ( int k = 0; k < 260; ++k )
        {
            MiniBallS b;
            b.m_pos = from;
            const float power = k % 5 == 0 ? 1.0f : rng.range( 0.05f, 1.0f );
            miniStrike( b, rng.range( -Pi, Pi ), power );
            bool esc = false;
            miniSimulate( b, h, rng.range( 0.0f, 40.0f ), &esc, 60.0f );
            escapes += esc ? 1 : 0;
            endless += b.m_time >= 44.9f ? 1 : 0;
            if ( b.m_time >= 44.9f && std::getenv( "EVERGREEN_MINI_DEBUG" ) )
            {
                MiniBallS d;
                d.m_pos = from;
                (void)d;
                log.info( "endless from %.2f %.2f, ended %.3f %.3f vel %.4f %.4f slope %.4f %.4f", from.x, from.y, b.m_pos.x, b.m_pos.y, b.m_vel.x, b.m_vel.y,
                          h.slope( b.m_pos ).x, h.slope( b.m_pos ).y );
            }
            if ( !esc && b.m_phase == MiniPhaseE::REST && !h.onFloor( b.m_pos ) ) ++escapes;
            if ( b.m_phase == MiniPhaseE::HOLED ) ++inCup, from = h.m_tee;
            else if ( b.m_phase == MiniPhaseE::WATER ) ++splashes;
            else from = b.m_pos;
        }
        log.check( escapes == 0, "lane %d %s: the ball never leaves the felt in 260 random putts (%d escapes; %d in, %d in the pond)", i + 1,
                   h.m_nameEn.c_str(), escapes, inCup, splashes );
        log.check( endless == 0, "lane %d %s: every random putt comes to rest (%d endless)", i + 1, h.m_nameEn.c_str(), endless );

        if ( !h.m_mill ) continue;
        // The windmill: the sails close the door for a part of each turn, and the planned putt from the tee gets
        // through at some moments and not at others.
        int blocked = 0, samples = 0;
        for ( float s = 0.0f; s < h.m_millPeriod; s += 0.02f, ++samples ) blocked += h.millBlocks( s ) ? 1 : 0;
        const float share = static_cast<float>( blocked ) / samples;
        log.check( share > 0.12f && share < 0.4f, "windmill: the sails close the door %.0f %% of the time", share * 100.0f );
        MiniPlanS straight;
        straight.m_aim = std::atan2( h.m_millDoor.x - h.m_tee.x, h.m_millDoor.y - h.m_tee.y );
        straight.m_power = 0.75f;
        int through = 0, stopped = 0;
        for ( float s = 0.0f; s < h.m_millPeriod; s += 0.1f )
        {
            MiniBallS b;
            b.m_pos = h.m_tee;
            miniStrike( b, straight.m_aim, straight.m_power );
            miniSimulate( b, h, s );
            if ( b.m_pos.y > h.m_millDoor.y + h.m_millDepth || b.m_phase == MiniPhaseE::HOLED ) ++through;
            else ++stopped;
        }
        log.check( through > 0 && stopped > 0, "windmill: a putt through the door gets through at %d moments of 80 and is turned back at %d", through,
                   stopped );
    }
}

const SimSuiteRegistrarS g_minigolf( "minigolf", &minigolfSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
