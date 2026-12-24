/**
 * @file GameSoak.cpp
 * @brief --soak (with --demo, --demo-speed N): the computer plays one round or event to its end; the run ends with exit
 *        code 0, or fails when one screen is held for 60 simulated seconds (2, with a dump) or --quit-after comes
 *        first (3).
 * @author Rene Weller
 */
#include "Events.h"
#include "Game.h"

#include <cstdio>

namespace evergreen
{

void Game::soakCheck()
{
    static const char *names[] = { "TITLE", "INTRO", "AIM", "SWING", "FLIGHT", "RESULT", "HOLE_DONE", "SCORECARD", "PAUSE", "CHOICE" };
    const int          s = static_cast<int>( m_screen );
    if ( m_screen != m_soakScreen )
    {
        m_soakScreen = m_screen;
        m_soakSince = m_time;
    }
    if ( m_screen == ScreenE::SCORECARD && m_best.pending() ) return;   // EVERGREEN_BEST=1: its best shots come first
    // A free round ends on its card; an event goes on from the card to its prize-giving in the menu (the title screen).
    const bool over = ( m_screen == ScreenE::SCORECARD && eventKind() == EventKindE::NONE && !eventFinished() && m_screenTime > 1.0f ) ||
                      ( m_screen == ScreenE::TITLE && m_time > 1.0f );
    if ( over && !m_soakDone )
    {
        m_soakDone = true;
        std::printf( "SOAK OK: %.0f s simulated, %d holes, %d players, screen %s\n", m_time, static_cast<int>( m_round.m_holes.size() ),
                     m_round.m_players, names[s] );
        for ( int p = 0; p < m_round.m_players; ++p )
            std::printf( "SOAK player %d: %d strokes over %d holes\n", p + 1, m_round.total( p ), static_cast<int>( m_round.m_card[p].size() ) );
        std::fflush( stdout );
        m_quit = true;
        return;
    }
    const bool stuck = m_time - m_soakSince > 60.0f;
    if ( stuck || ( m_quit && !m_soakDone ) )
    {
        const Vector3 b = m_play.ballPos();
        std::printf( "SOAK FAIL (%s): screen %s for %.1f s at %.0f s; hole index %d (%d of %d), player %d, strokes %d, ball %.1f %.1f %.1f phase %d, "
                     "event %d\n",
                     stuck ? "stuck" : "not finished", names[s], m_time - m_soakSince, m_time, m_loadedHole,
                     static_cast<int>( m_round.m_card[0].size() ) + 1, static_cast<int>( m_round.m_holes.size() ), m_player, m_play.strokes(), b.x, b.y,
                     b.z, static_cast<int>( m_play.ball().m_phase ), static_cast<int>( eventKind() ) );
        std::fflush( stdout );
        m_exitCode = stuck ? 2 : 3;
        m_quit = true;
    }
}

}   // namespace evergreen
