/**
 * @file GameFriends.cpp
 * @brief The game's side of the friendship with the companions (Friends.h) and of the terrace's acorns (Terrace.h): a hole
 *        played together, a pat, a new heart's note, the acorns at the round's end; what the terrace pages show.
 * @author Rene Weller
 */
#include "Achievements.h"
#include "Companion.h"
#include "Friends.h"
#include "Game.h"
#include "Lang.h"
#include "TeamPlay.h"
#include "Terrace.h"

#include <algorithm>

namespace evergreen
{

namespace
{

/** @brief Tells of a heart just won and of the trick it brings. */
void heartToast( int companion, int heart )
{
    if ( heart <= 0 ) return;
    const CompanionInfoS &c = companionInfo( companion );
    const FriendTrickS   &t = friendTrick( companion, heart - 1 );
    toastShow( TextFormat( L( "%s: das %d. Herz", "%s: heart number %d" ), L( c.m_nameDe, c.m_nameEn ), heart ),
               TextFormat( L( "Neues Kunststück: %s", "A new trick: %s" ), L( t.m_nameDe, t.m_nameEn ) ),
               { 236, 120, 124, 255 } );
}

}   // namespace

void Game::friendsHole()
{
    // Each companion that came along: once a hole, however many golfers it went with.
    unsigned done = 0;
    for ( int p = 0; p < m_round.m_players; ++p )
    {
        if ( m_round.m_computer[p] ) continue;
        const int who = companionOf( m_settings, character( m_round.m_character[p] ).m_id );
        if ( who < 0 || ( done >> who & 1u ) ) continue;
        done |= 1u << who;
        heartToast( who, friendHole( m_settings, who ) );
    }
    // A team's hole counts once for the team (the statistics know only one's own).
    const TeamRoundS &t = teamRound();
    for ( int k = 0; t.active() && k < t.m_teams; ++k )
        if ( const std::vector<HoleScoreS> &card = m_round.m_card[t.m_members[k].front()];
             teamOfPlayers( k ) && !card.empty() )
            terraceTeamHole( m_settings, m_terrain.hole().m_par, card.back().m_strokes, card.back().m_pickedUp );
}

bool Game::teamOfPlayers( int team ) const
{
    const std::vector<int> &m = teamRound().m_members[team & 1];
    return std::any_of( m.begin(), m.end(), [&]( int p ) { return !m_round.m_computer[p]; } );
}

void Game::friendsPet( int companion )
{
    if ( m_demo || !m_launch.m_screenshot.empty() ) return;
    heartToast( companion, friendPet( m_settings, companion ) );
}

void Game::acornsRound()
{
    int               n = 0;
    const TeamRoundS &t = teamRound();
    for ( int p = 0; p < m_round.m_players; ++p )
    {
        // each player's card, in a team round one a team
        const bool counts =
            t.active() ? p == t.mates( p ).front() && teamOfPlayers( t.m_teamOf[p] ) : !m_round.m_computer[p];
        for ( size_t i = 0; counts && i < m_round.m_card[p].size() && i < m_round.m_holes.size(); ++i )
        {
            const HoleScoreS &h = m_round.m_card[p][i];
            n += terraceHoleAcorns( course( m_round.m_course ).m_holes[static_cast<size_t>( m_round.m_holes[i] )].m_par,
                                    h.m_strokes, h.m_pickedUp );
        }
    }
    acornToast( n );
}

void Game::acornToast( int n )
{
    if ( n <= 0 || terraceAll( m_settings ) || terraceOwnedCount( m_settings ) >= TerraceItems - 1 )
        return;   // nothing left to trade for
    toastShow(
        TextFormat( L( "%d Eicheln gesammelt", "%d acorns gathered" ), n ),
        terraceAffordable( m_settings ) > 0
            ? L( "Das Eichhörnchen hat etwas für deine Terrasse.", "The squirrel has something for your terrace." )
            : L( "Sie warten auf der Terrasse auf dich.", "They are waiting on your terrace." ),
        { 206, 150, 88, 255 } );
}

}   // namespace evergreen
