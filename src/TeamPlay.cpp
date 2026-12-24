/**
 * @file TeamPlay.cpp
 * @brief The team rounds' rules and the one that runs.
 * @author Rene Weller
 */
#include "TeamPlay.h"

#include "Autopilot.h"
#include "CharacterEditor.h"
#include "Characters.h"
#include "Lang.h"
#include "Palette.h"
#include "Records.h"
#include "Stickers.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace evergreen
{

namespace
{

/** @brief Two balls of a team closer than this are the same choice (m). */
constexpr float SameSpot = 0.25f;

TeamRoundS                 g_team;    ///< the team round that runs
std::unique_ptr<Autopilot> g_pilot;   ///< the computer partner's mind

/**
 * @brief Copies a ball to all of its team; its last shot can no longer be taken back unless they share every shot.
 * @param[in]     t       the team round
 * @param[in,out] plays   every player's ball
 * @param[in]     player  whose ball
 * @param[in]     forget  the last shot is settled
 */
void share( const TeamRoundS &t, HolePlay *plays, int player, bool forget )
{
    if ( forget ) plays[player].forgetUndo();
    for ( int m : t.mates( player ) )
        if ( m != player ) plays[m] = plays[player];
}

/**
 * @brief Which team plays: first those who have not teed off, by honour, then the one farther from the cup.
 * @param[in] t      the team round
 * @param[in] plays  every player's ball
 * @return the step
 */
TeamStepS nextTeam( const TeamRoundS &t, const HolePlay *plays )
{
    std::vector<TurnS> turns( static_cast<size_t>( t.m_teams ) );
    for ( int k = 0; k < t.m_teams; ++k )
    {
        const HolePlay &b = plays[t.m_members[k].front()];
        turns[k] = { b.finished(), b.strokes(), b.distanceToPin() };
    }
    const int team = nextToPlay( turns, t.m_honour );
    if ( team < 0 ) return { TeamNextE::HOLE_DONE, t.m_members[0].front() };
    return { TeamNextE::PLAY, t.turnOf( team ) };
}

/**
 * @brief The next one of a team.
 * @param[in,out] t     the team round
 * @param[in]     team  0 or 1
 */
void pass( TeamRoundS &t, int team )
{
    t.m_turn[team] = ( t.m_turn[team] + 1 ) % static_cast<int>( t.m_members[team].size() );
}

}   // namespace

int TeamRoundS::turnOf( int team ) const
{
    return turnAfter( team, 0 );
}

int TeamRoundS::turnAfter( int team, int by ) const
{
    const std::vector<int> &m = m_members[team & 1];
    return m.empty() ? 0 : m[static_cast<size_t>( m_turn[team & 1] + by ) % m.size()];
}

void teamMake( TeamRoundS &t, TeamModeE mode, int players, bool split )
{
    t = TeamRoundS{};
    if ( mode == TeamModeE::EACH || players < 2 ) return;
    t.m_mode = mode;
    t.m_players = std::min( players, 4 );
    t.m_teams = split && t.m_players == 4 ? 2 : 1;
    for ( int p = 0; p < t.m_players; ++p )
    {
        t.m_teamOf[p] = t.m_teams == 2 ? p / 2 : 0;
        t.m_members[t.m_teamOf[p]].push_back( p );
    }
}

int teamHoleStart( TeamRoundS &t, int hole )
{
    for ( int k = 0; k < t.m_teams; ++k )
    {
        t.m_first[k] = t.m_turn[k] = std::max( 0, hole ) % static_cast<int>( t.m_members[k].size() );
        t.m_shots[k] = 0;
        t.m_last[k] = -1;
    }
    std::fill( std::begin( t.m_takenHole ), std::end( t.m_takenHole ), 0 );
    t.m_struck = 0;
    t.m_rescue = false;
    t.m_choosing = -1;
    return t.turnOf( t.m_honour[0] );
}

TeamStepS teamShotDone( TeamRoundS &t, HolePlay *plays, int player )
{
    const int team = t.m_teamOf[player];
    t.m_last[team] = player;
    if ( t.m_mode == TeamModeE::ALTERNATE )
    {
        // A penalty stroke is nobody's: the partner strikes next all the same.
        share( t, plays, player, false );
        pass( t, team );
        return nextTeam( t, plays );
    }
    if ( plays[player].holed() ) return teamChoose( t, plays, player );   // no partner can do better from the same spot
    ++t.m_shots[team];
    t.m_struck |= 1u << player;
    if ( t.m_shots[team] < static_cast<int>( t.m_members[team].size() ) )
    {
        pass( t, team );
        return { TeamNextE::PLAY, t.turnOf( team ) };
    }
    const std::vector<int> c = teamCandidates( t, team, plays );
    if ( c.empty() ) return teamChoose( t, plays, player );   // every ball is picked up
    if ( c.size() == 1 ) return teamChoose( t, plays, c.front() );
    t.m_choosing = team;
    return { TeamNextE::CHOOSE, t.m_members[team].front() };
}

std::vector<int> teamCandidates( const TeamRoundS &t, int team, const HolePlay *plays )
{
    std::vector<int>   out;
    std::vector<float> value;
    for ( int m : t.m_members[team & 1] )
    {
        const HolePlay &b = plays[m];
        if ( b.finished() && !b.holed() ) continue;
        const float v =
            static_cast<float>( b.strokes() ) + ( b.holed() ? -100.0f : positionValue( b.terrain(), b.ballPos() ) );
        const bool twin = std::any_of( out.begin(), out.end(),
                                       [&]( int o )
                                       {
                                           return plays[o].strokes() == b.strokes() &&
                                                  Vector3Distance( plays[o].ballPos(), b.ballPos() ) < SameSpot;
                                       } );
        if ( twin ) continue;
        size_t at = 0;
        while ( at < out.size() && value[at] <= v ) ++at;
        out.insert( out.begin() + at, m );
        value.insert( value.begin() + at, v );
    }
    return out;
}

TeamStepS teamChoose( TeamRoundS &t, HolePlay *plays, int player )
{
    const int team = t.m_teamOf[player];
    for ( int m : t.m_members[team] ) t.m_rescue = t.m_rescue || ( m != player && t.struck( m ) && plays[m].strokes() > plays[player].strokes() );
    share( t, plays, player, true );
    for ( int m : t.m_members[team] ) t.m_struck &= ~( 1u << m );
    ++t.m_takenHole[player];
    t.m_shots[team] = 0;
    t.m_turn[team] = t.m_first[team];
    t.m_choosing = -1;
    return nextTeam( t, plays );
}

int teamTakeBackShared( TeamRoundS &t, HolePlay *plays, int player )
{
    const int team = t.m_teamOf[player], who = t.m_last[team] >= 0 ? t.m_last[team] : player;
    plays[player].takeBack();
    share( t, plays, player, true );
    for ( size_t i = 0; i < t.m_members[team].size(); ++i )
        if ( t.m_members[team][i] == who ) t.m_turn[team] = static_cast<int>( i );
    return who;
}

void teamTakeBackBall( TeamRoundS &t, HolePlay *plays, int player )
{
    const int team = t.m_teamOf[player];
    plays[player].takeBack();
    t.m_struck &= ~( 1u << player );
    t.m_choosing = -1;
    t.m_shots[team] = std::max( 0, static_cast<int>( t.m_members[team].size() ) - 1 );
    for ( size_t i = 0; i < t.m_members[team].size(); ++i )
        if ( t.m_members[team][i] == player ) t.m_turn[team] = static_cast<int>( i );
}

void teamHoleDone( TeamRoundS &t, const RoundS &r )
{
    for ( int p = 0; p < 4; ++p ) t.m_taken[p] += t.m_takenHole[p], t.m_takenHole[p] = 0;
    if ( t.m_teams < 2 ) return;
    const std::vector<HoleScoreS> &a = r.m_card[t.m_members[t.m_honour[0]].front()],
                                  &b = r.m_card[t.m_members[t.m_honour[1]].front()];
    if ( !a.empty() && !b.empty() && b.back().m_strokes < a.back().m_strokes )
        std::swap( t.m_honour[0], t.m_honour[1] );
}

RoundS teamCards( const TeamRoundS &t, const RoundS &r )
{
    RoundS out = r;
    out.m_players = std::max( 1, t.m_teams );
    for ( int k = 0; k < 4; ++k )
    {
        const int p = k < t.m_teams ? t.m_members[k].front() : 0;
        out.m_card[k] = k < t.m_teams ? r.m_card[p] : std::vector<HoleScoreS>{};
        out.m_character[k] = r.m_character[p];
    }
    return out;
}

std::string teamKey( TeamModeE mode, int size, const std::string &course, const std::string &length )
{
    return std::string( mode == TeamModeE::ALTERNATE ? "team_alt" : "team_ball" ) + std::to_string( size ) + ":" +
           course + ":" + length;
}

bool teamRecord( SettingsS &s, const TeamRoundS &t, const RoundS &r, int team )
{
    if ( !t.active() || team < 0 || team >= t.m_teams ) return false;
    const int p = t.m_members[team].front(), total = r.total( p );
    if ( total <= 0 || r.m_card[p].size() != r.m_holes.size() ) return false;
    const std::string key = teamKey( t.m_mode, static_cast<int>( t.m_members[team].size() ),
                                     evergreen::course( r.m_course ).m_id, roundLength( r ) );
    const int         old = bestOf( s, key );
    if ( old > 0 && old <= total ) return false;
    s.m_best[key] = total;
    return old > 0;
}

void teamHoleMoments( const TeamRoundS &t, const RoundS &r, int par )
{
    for ( int k = 0; k < t.m_teams; ++k )
    {
        const std::vector<int>        &m = t.m_members[k];
        const std::vector<HoleScoreS> &card = r.m_card[m.front()];
        if ( card.empty() ) continue;
        if ( !card.back().m_pickedUp && card.back().m_strokes < par ) stickerMoment( "team_birdie" );
        if ( t.m_mode == TeamModeE::BEST_BALL && std::all_of( m.begin(), m.end(), [&]( int p ) { return t.m_takenHole[p] > 0; } ) ) stickerMoment( "team_both" );
    }
    if ( t.m_rescue ) stickerMoment( "team_rescue" );
}

void teamRoundMoments( const TeamRoundS &t )
{
    stickerMoment( t.m_mode == TeamModeE::ALTERNATE ? "team_alternate" : "team_best" );
}

float teamPartnerSkill( int difficulty )
{
    static const float Skill[3] = { 0.42f, 0.55f, 0.70f };   // the rivals of a difficulty: 0.45, 0.6, 0.8
    return Skill[std::clamp( difficulty, 0, 2 )];
}

const char *teamModeName( TeamModeE m )
{
    switch ( m )
    {
    case TeamModeE::ALTERNATE: return L( "Abwechselnd", "Alternate shot" );
    case TeamModeE::BEST_BALL: return L( "Bester Ball", "Best ball" );
    default: return L( "Jeder für sich", "Everyone for themselves" );
    }
}

bool teamWished( const SettingsS &s )
{
    return s.m_teamMode != static_cast<int>( TeamModeE::EACH );
}

int teamSizeWished( const SettingsS &s )
{
    if ( !teamWished( s ) ) return 0;
    const int n = std::max( 2, s.m_players );
    return n == 4 && s.m_teamSplit ? 2 : n;
}

TeamRoundS &teamRound()
{
    return g_team;
}

void teamRoundStart( RoundS &r, const SettingsS &s, bool free, bool demo, unsigned seed )
{
    teamRoundEnd();
    if ( !free ) return;
    TeamModeE mode = static_cast<TeamModeE>( std::clamp( s.m_teamMode, 0, TeamModeCount - 1 ) );
    bool      split = s.m_teamSplit;
    if ( demo )
    {
        // A demo plays for themselves whatever the settings say, unless a test asks for teams.
        const char *env = std::getenv( "EVERGREEN_TEAM" );
        mode = !env                                  ? TeamModeE::EACH
               : std::strncmp( env, "alt", 3 ) == 0  ? TeamModeE::ALTERNATE
               : std::strncmp( env, "ball", 4 ) == 0 ? TeamModeE::BEST_BALL
                                                     : TeamModeE::EACH;
        split = env && std::strstr( env, "split" ) != nullptr;
    }
    if ( mode == TeamModeE::EACH ) return;
    const bool alone = r.m_players < 2;
    if ( alone )
    {
        const int c = std::clamp( s.m_teamPartner, 0, std::max( 0, characterCount() - 1 ) );
        const int mulligans = r.m_mulligans[0];
        r.m_players = 2;
        r.m_character[1] = c;
        r.m_computer[1] = true;
        r.begin( mulligans );
        const int o = playerOutfit( r.m_character, s.m_playerOutfit,
                                    1 );   // somebody who plays with their double sees it in another outfit
        r.m_hasLook[1] = o != characterOutfit( c );
        if ( r.m_hasLook[1] ) r.m_look[1] = dressed( character( c ), o );
        g_pilot = std::make_unique<Autopilot>( teamPartnerSkill( s.m_difficulty ), seed );
    }
    teamMake( g_team, mode, r.m_players, split );
    if ( alone ) g_team.m_partner = 1;
}

void teamRoundEnd()
{
    g_team = TeamRoundS{};
    g_pilot.reset();
}

Autopilot *teamPilot( const RoundS &r, int player )
{
    return g_team.active() && player >= 0 && player == g_team.m_partner && r.m_computer[player] ? g_pilot.get()
                                                                                                : nullptr;
}

std::string teamName( int team )
{
    if ( g_team.m_teams < 2 ) return L( "Unser Team", "Our team" );
    return team == 0 ? L( "Team Klee", "Team Clover" ) : L( "Team Mohn", "Team Poppy" );
}

Color teamColor( int team )
{
    static const Color Of[2] = { { 92, 164, 88, 255 }, { 224, 104, 84, 255 } };
    return playerMarkColor( team & 1, Of[team & 1] );
}

}   // namespace evergreen
