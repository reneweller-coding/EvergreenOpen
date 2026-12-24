/**
 * @file MenuTeam.cpp
 * @brief The play setup's rows for team rounds (TeamPlay.h): how the round is played, four players' teams, the computer
 *        partner of somebody playing alone; the team's record beside the list.
 * @author Rene Weller
 */
#include "Career.h"
#include "Characters.h"
#include "Course.h"
#include "Lang.h"
#include "Menu.h"
#include "Records.h"
#include "TeamPlay.h"

#include <algorithm>

namespace evergreen
{

namespace
{

/** @return i moved on by d (0: confirm, also forward) in 0..n-1 */
int turned( int i, int d, int n )
{
    return ( i + ( d < 0 ? n - 1 : 1 ) ) % std::max( 1, n );
}

}   // namespace

void Menu::teamRows( std::vector<RowS> &rows, SettingsS &st )
{
    auto add = [&]( const std::string &label, const std::string &value, std::function<void( int )> act, const std::string &hint )
    {
        RowS row;
        row.m_label = label;
        row.m_value = value;
        row.m_act = std::move( act );
        row.m_arrows = true;
        row.m_hint = hint;
        rows.push_back( row );
    };
    const TeamModeE mode = static_cast<TeamModeE>( std::clamp( st.m_teamMode, 0, TeamModeCount - 1 ) );
    const char     *hint = mode == TeamModeE::ALTERNATE ? L( "Ein Ball für das ganze Team: ihr schlagt abwechselnd, auch beim Abschlag von Loch zu Loch.",
                                                             "One ball for the whole team: you take turns with every shot, and on the tee from hole to hole." )
                           : mode == TeamModeE::BEST_BALL ? L( "Alle schlagen, dann sucht das Team den besten Ball aus – von dort spielen alle weiter.",
                                                               "Everybody plays, then the team picks the best ball – all play on from there." )
                                                          : L( "Jeder spielt seinen eigenen Ball. Links/Rechts: zusammen als Team spielen.",
                                                               "Everybody plays a ball of their own. Left/right: play together as a team." );
    add( L( "Spielart", "Format" ), teamModeName( mode ), [&st]( int d ) { st.m_teamMode = turned( st.m_teamMode, d, TeamModeCount ); }, hint );
    if ( mode == TeamModeE::EACH ) return;
    if ( st.m_players == 4 )
        add( std::string( "      " ) + L( "Teams", "Teams" ), st.m_teamSplit ? L( "2 gegen 2", "2 against 2" ) : L( "alle zusammen", "all together" ),
             [&st]( int ) { st.m_teamSplit = !st.m_teamSplit; },
             L( "2 gegen 2: Spieler 1 und 2 gegen Spieler 3 und 4.", "2 against 2: players 1 and 2 against players 3 and 4." ) );
    if ( st.m_players > 1 ) return;
    // Alone: the computer golfer who partners you.
    const int chars = std::max( 1, characterCount() );
    st.m_teamPartner = std::clamp( st.m_teamPartner, 0, chars - 1 );
    if ( !characterUnlocked( st, st.m_teamPartner ) ) st.m_teamPartner = 1 % chars;
    const CharacterS &c = character( st.m_teamPartner );
    add( std::string( "      " ) + L( "Partner", "Partner" ), c.m_name,
         [&st, chars]( int d )
         {
             for ( int k = 0; k < chars; ++k )
             {
                 st.m_teamPartner = turned( st.m_teamPartner, d, chars );
                 if ( characterUnlocked( st, st.m_teamPartner ) ) break;
             }
         },
         L( "Dein Partner: der Computer spielt mit, freundlich und etwa so stark wie die Schwierigkeit.",
            "Your partner: the computer plays along, friendly and about as well as the difficulty." ) );
    rows.back().m_chip = c.m_shirt;
}

std::string Menu::teamBestText( const SettingsS &st, const RoundS &round, int par ) const
{
    const int size = teamSizeWished( st );
    const int best = bestOf( st, teamKey( static_cast<TeamModeE>( std::clamp( st.m_teamMode, 0, TeamModeCount - 1 ) ), size, course( round.m_course ).m_id, roundLength( round ) ) );
    if ( best <= 0 ) return "–";
    return TextFormat( best == par ? "%d (E)" : "%d (%+d)", best, best - par );
}

}   // namespace evergreen
