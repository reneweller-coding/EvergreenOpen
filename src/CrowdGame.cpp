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
#include "Tournament.h"

#include <cstdlib>
#include <string>
#include <vector>

namespace evergreen
{

int crowdClosestRival()
{
    if ( const TournamentS *t = eventTournament() )
    {
        // Whoever is nearest on the leaderboard; ahead rather than behind.
        const std::vector<LeaderRowS> rows = leaderboard( *t, static_cast<int>( t->m_player.size() ) );
        int                           own = 0;
        for ( const LeaderRowS &r : rows )
            if ( r.m_who < 0 ) own = r.m_toPar;
        int best = -1, gap = 1000;
        for ( const LeaderRowS &r : rows )
        {
            if ( r.m_who < 0 || r.m_who >= static_cast<int>( t->m_field.size() ) ) continue;
            const int d = 2 * std::abs( r.m_toPar - own ) + ( r.m_toPar > own ? 1 : 0 );
            if ( d < gap ) gap = d, best = t->m_field[static_cast<size_t>( r.m_who )];
        }
        return best;
    }
    return -1;
}

bool crowdHole( const RoundS &round, const SettingsS &s, int hole, bool stay )
{
    CrowdWishS w;
    w.m_show = s.m_crowd;
    w.m_event = eventTournament() || eventMatch();
    w.m_never = stay || round.m_practice || eventDaily() || eventDrill();
    w.m_hole = round.m_current, w.m_holes = static_cast<int>( round.m_holes.size() );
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
