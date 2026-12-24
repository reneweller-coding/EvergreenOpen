/**
 * @file TeamPlay.h
 * @brief Playing together (docs/PLAN_0.7.md A): the rules of "Abwechselnd" (one ball per team, the partners strike in
 *        turn) and "Bester Ball" (all of the team strike, the best ball counts), the team round that runs, the computer
 *        golfer who partners somebody playing alone, the team's own records.
 *
 * A team round is an ordinary round (Round.h) whose players share their ball: after a stroke the team's ball is copied
 * to all of its members, so every member's card says the team's score. The rules (TeamRoundS and the functions on it)
 * need no window. Whatever the game shows of it is in GameTeam.cpp and TeamHud.cpp, the menu's rows in MenuTeam.cpp.
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Round.h"

#include <string>
#include <vector>

namespace evergreen
{

class Autopilot;

/** @brief How a round is played ("Spielart"; saved as team_mode, do not renumber). */
enum class TeamModeE : int
{
    EACH = 0,        ///< everybody for themselves
    ALTERNATE = 1,   ///< one ball per team, the partners strike in turn; who tees off alternates by hole
    BEST_BALL = 2    ///< all of the team strike from the same spot, all play on from the best ball
};

/** @brief How many ways of playing there are. */
constexpr int TeamModeCount = 3;

/** @brief A team round: who plays with whom, and whose turn it is. */
struct TeamRoundS
{
    TeamModeE        m_mode = TeamModeE::EACH;   ///< how it is played (EACH: no team round)
    int              m_players = 0;              ///< the round's players
    int              m_teams = 0;                ///< 1 or 2
    int              m_teamOf[4] = {};           ///< each player's team
    std::vector<int> m_members[2];               ///< each team's players, in the order they strike
    int              m_honour[2] = { 0, 1 };     ///< the tee order of the teams (first = honour)
    int              m_turn[2] = {};             ///< index into m_members: who strikes the team's next shot
    int              m_first[2] = {};            ///< ... who began the hole
    int              m_shots[2] = {};            ///< best ball: how many of the team have struck from this spot
    int              m_last[2] = { -1, -1 };     ///< the player who struck the team's last shot
    int              m_choosing = -1;            ///< the team that has a ball to choose (-1: none)
    int              m_taken[4] = {};            ///< best ball: how often each player's ball counted on the holes done
    int              m_takenHole[4] = {};        ///< ... on this hole
    int              m_partner = -1;             ///< the computer golfer's player index (-1: none)
    bool             m_rescue = false;           ///< best ball: on this hole a partner's ball saved a penalty stroke

    unsigned         m_struck = 0;               ///< best ball: who has struck from this spot (a bit per player)

    /**
     * @param[in] player  0-based
     * @return they have struck from this spot: their ball lies somewhere of its own
     */
    bool struck( int player ) const { return ( m_struck >> ( player & 3 ) & 1u ) != 0; }
    /** @return a team round runs */
    bool active() const { return m_mode != TeamModeE::EACH && m_teams > 0; }
    /** @return the players of a team share one ball at every moment */
    bool shared() const { return active() && m_mode == TeamModeE::ALTERNATE; }
    /**
     * @param[in] player  0-based
     * @return the players of their team
     */
    const std::vector<int> &mates( int player ) const { return m_members[m_teamOf[player & 3] & 1]; }
    /**
     * @param[in] team  0 or 1
     * @return the player who strikes the team's next shot
     */
    int turnOf( int team ) const;
    /**
     * @param[in] team  0 or 1
     * @param[in] by    how many shots later (1: the one after the next)
     * @return who strikes then
     */
    int turnAfter( int team, int by ) const;
};

/** @brief What comes after a team's shot. */
enum class TeamNextE : int
{
    PLAY = 0,       ///< a player strikes
    CHOOSE = 1,     ///< a team chooses its ball
    HOLE_DONE = 2   ///< all teams have finished the hole
};

/** @brief ... and who. */
struct TeamStepS
{
    TeamNextE m_next = TeamNextE::PLAY;   ///< what
    int       m_player = 0;               ///< the player who strikes, or the first one of the team that chooses
};

/**
 * @brief Makes the teams.
 * @param[out] t        the team round
 * @param[in]  mode     how it is played
 * @param[in]  players  2..4 (one player alone makes no team)
 * @param[in]  split    four players: two teams of two (1st and 2nd against 3rd and 4th)
 */
void teamMake( TeamRoundS &t, TeamModeE mode, int players, bool split );

/**
 * @brief A hole begins: who tees off (within a team it alternates from hole to hole).
 * @param[in,out] t     the team round
 * @param[in]     hole  the position in the round (0-based)
 * @return the player who begins
 */
int teamHoleStart( TeamRoundS &t, int hole );

/**
 * @brief A shot has ended: the shared ball goes to the partners, and what comes next.
 * @param[in,out] t       the team round
 * @param[in,out] plays   every player's ball on this hole (the striker's is up to date)
 * @param[in]     player  who struck
 * @return what comes next
 */
TeamStepS teamShotDone( TeamRoundS &t, HolePlay *plays, int player );

/**
 * @brief The balls a team can choose from (best ball): not picked up, and each spot only once.
 * @param[in] t      the team round
 * @param[in] team   0 or 1
 * @param[in] plays  every player's ball
 * @return the players whose balls they are, the best one first
 */
std::vector<int> teamCandidates( const TeamRoundS &t, int team, const HolePlay *plays );

/**
 * @brief The team takes a ball: everybody plays on from there, with its count.
 * @param[in,out] t       the team round
 * @param[in,out] plays   every player's ball
 * @param[in]     player  whose ball
 * @return what comes next
 */
TeamStepS teamChoose( TeamRoundS &t, HolePlay *plays, int player );

/**
 * @brief The shared ball's last shot is taken back (alternate shot): the one who struck it strikes again.
 * @param[in,out] t       the team round
 * @param[in,out] plays   every player's ball
 * @param[in]     player  one of the team
 * @return who strikes again
 */
int teamTakeBackShared( TeamRoundS &t, HolePlay *plays, int player );

/**
 * @brief One of the balls a team chooses from is taken back (best ball): its player strikes again.
 * @param[in,out] t       the team round (choosing)
 * @param[in,out] plays   every player's ball
 * @param[in]     player  whose ball
 */
void teamTakeBackBall( TeamRoundS &t, HolePlay *plays, int player );

/**
 * @brief A hole is on the cards: the honour goes to the better team, a tie keeps it.
 * @param[in,out] t      the team round
 * @param[in]     round  the round (every member's card says the team's score)
 */
void teamHoleDone( TeamRoundS &t, const RoundS &round );

/**
 * @brief The round as the teams see it: one "player" per team (scorecard, winner).
 * @param[in] t      the team round
 * @param[in] round  the round
 * @return the round with a row per team
 */
RoundS teamCards( const TeamRoundS &t, const RoundS &round );

/**
 * @param[in] mode    how it was played
 * @param[in] size    the team's players
 * @param[in] course  the course's id
 * @param[in] length  "3", "9", "9b", "18" (roundLength())
 * @return the key of a team's record ("team_alt2:heath:9"; the map of best scores)
 */
std::string teamKey( TeamModeE mode, int size, const std::string &course, const std::string &length );

/**
 * @brief Keeps a team's record.
 * @param[in,out] s      the settings
 * @param[in]     t      the team round
 * @param[in]     round  the finished round
 * @param[in]     team   0 or 1
 * @return an older record was beaten
 */
bool teamRecord( SettingsS &s, const TeamRoundS &t, const RoundS &round, int team );

/**
 * @param[in] difficulty  the player's (0 easy .. 2 hard)
 * @return how well the computer partner plays (Autopilot's skill): a friendly golfer of the player's own class, a
 *         little below the rivals of that difficulty
 */
float teamPartnerSkill( int difficulty );

/**
 * @param[in] mode  a way of playing
 * @return its name
 */
const char *teamModeName( TeamModeE mode );

/** @return the settings ask for a team round (a free round; alone: with the computer partner) */
bool teamWished( const SettingsS &s );

/**
 * @param[in] s  the settings
 * @return how many players a team of the coming round has (0: no teams)
 */
int teamSizeWished( const SettingsS &s );

/**
 * @brief The stickers of the page "Gemeinsam" that a hole earns (call before teamHoleDone()).
 * @param[in] t      the team round
 * @param[in] round  the round, the hole on its cards
 * @param[in] par    the hole's par
 */
void teamHoleMoments( const TeamRoundS &t, const RoundS &round, int par );

/**
 * @brief ... and that the finished round earns.
 * @param[in] t  the team round
 */
void teamRoundMoments( const TeamRoundS &t );

// ---- The team round that runs (one at a time, like the events) ----

/** @return the team round that runs (active() false: none) */
TeamRoundS &teamRound();

/**
 * @brief A round begins: makes the teams, and for somebody alone the computer partner.
 * @param[in,out] round  the round, set up (its players and mulligans change when a partner joins)
 * @param[in]     s      the settings
 * @param[in]     free   a free round (no event, no tutorial): only that can be a team round
 * @param[in]     demo   the computer plays all (its environment variable EVERGREEN_TEAM=alt|ball[,split] asks for teams)
 * @param[in]     seed   the partner's little errors
 */
void teamRoundStart( RoundS &round, const SettingsS &s, bool free, bool demo, unsigned seed );

/** @brief The round is left. */
void teamRoundEnd();

/**
 * @param[in] round   the round
 * @param[in] player  0-based
 * @return the computer partner's mind (nullptr: this player is no computer partner)
 */
Autopilot *teamPilot( const RoundS &round, int player );

/**
 * @param[in] team  0 or 1
 * @return the team's name ("Unser Team"; two teams: "Team Klee", "Team Mohn")
 */
std::string teamName( int team );

/**
 * @param[in] team  0 or 1
 * @return the team's colour (one of the players' marks with the colour-blind palettes)
 */
Color teamColor( int team );

}   // namespace evergreen
