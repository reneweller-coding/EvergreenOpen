/**
 * @file CrowdGame.cpp
 * @brief Who comes to a hole of the round being played (CrowdGame.h).
 * @author Rene Weller
 */
#include "CrowdGame.h"

#include "Characters.h"
#include "Crowd.h"
#include "Events.h"
#include "MatchPlay.h"
#include "Renderer.h"
#include "Rivals.h"
#include "Story.h"
#include "StoryGame.h"
#include "Tournament.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace evergreen
{

int crowdClosestRival()
{
    if ( const TournamentS *t = eventTournament() )
    {
        const std::vector<LeaderRowS> rows = leaderboard( *t, static_cast<int>( t->m_player.size() ) );
        const int                     k = storyClosestRow( rows );
        const int                     who = k >= 0 ? rows[static_cast<size_t>( k )].m_who : -1;
        return who >= 0 && who < static_cast<int>( t->m_field.size() ) ? t->m_field[static_cast<size_t>( who )] : -1;
    }
    return eventMatch() ? storyFriend( eventRival() ) : -1;
}

bool crowdHole( const RoundS &round, const SettingsS &s, int hole, bool stay )
{
    CrowdWishS w;
    w.m_show = s.m_crowd;
    w.m_event = eventTournament() || eventMatch();
    w.m_never = stay || round.m_practice || eventDaily() || eventDrill();
    w.m_hole = round.m_current, w.m_holes = static_cast<int>( round.m_holes.size() );
    if ( const MatchS *m = eventMatch() )
    {
        // A match may be decided before its last hole: they come to where it can end.
        const int left = std::max( 1, matchHolesLeft( *m ) ), up = std::abs( m->m_up );
        const int go = std::clamp( ( left - up ) / 2 + 1, 1, left );
        w.m_hole = std::max( w.m_hole, w.m_holes - go );
    }
    int level = crowdLevel( w );
    // Tests: EVERGREEN_CROWD=0..3 says how many come.
    static const char *env = std::getenv( "EVERGREEN_CROWD" );
    if ( env && !stay ) level = std::atoi( env );
    if ( renderProfile().m_crowd <= 0.0f )
        level = CROWD_NONE;   // the weakest phones: nobody to see, nothing to bounce off
    int                rival = level >= CROWD_FULL ? crowdClosestRival() : -1;
    static const char *who = std::getenv( "EVERGREEN_CROWD_RIVAL" );
    if ( who && level > CROWD_NONE ) rival = rivalIndex( who );
    const CharacterS &c = round.m_hasLook[0] ? round.m_look[0] : character( round.m_character[0] );
    crowdFlags( c.m_shirt, c.m_figure.m_top2 );
    return crowdBegin( hole, level, rival );
}

}   // namespace evergreen
