/**
 * @file Events.h
 * @brief The seam between the game's flow and the competitive modes: a tournament against a field, match play
 *        against one rival, a training drill, and the career's events. The menu asks for an event
 *        (eventRequest*()), the game's ordinary round machinery plays it and calls the hooks below at a handful of
 *        places (Game.cpp: startRound, loadHole, beginShot, endTurn, finishHole, the hole's card, the round's end).
 *        Without an event every hook does nothing, so free play is untouched.
 * @author Rene Weller
 */
#pragma once

#include "Autopilot.h"
#include "Career.h"
#include "MatchPlay.h"
#include "Menu.h"
#include "Tournament.h"
#include "Training.h"
#include "Ui.h"

#include <string>
#include <vector>

namespace evergreen
{

/** @brief What kind of event is played. */
enum class EventKindE : int
{
    NONE = 0,     ///< free play
    TOURNAMENT,   ///< stroke play against a field
    MATCH,        ///< match play against one rival
    TRAINING      ///< a drill or a challenge
};

/** @brief How an event ended (the prize-giving page reads it). */
struct EventResultS
{
    EventKindE               m_kind = EventKindE::NONE;
    int                      m_career = -1;        ///< the tour event, or -1
    std::string              m_title;              ///< the event's name
    std::vector<LeaderRowS>  m_board;              ///< the final leaderboard (tournament)
    std::vector<std::string> m_lines;              ///< the podium's or the match's lines
    std::string              m_says;               ///< what a rival says about it (StoryGame.h)
    int                      m_sayer = -1;         ///< who (Rivals.h)
    std::vector<UnlockS>     m_unlocks;            ///< what was unlocked
    int                      m_points = 0;         ///< the player's tour points from it
    MatchS                   m_match;              ///< the match (match play)
    int                      m_rival = -1;         ///< the match's rival
    DrillSessionS            m_drill;              ///< the drill (training)
    bool                     m_record = false;     ///< a new training record
    bool                     m_valid = false;      ///< there is a result to show
};

/**
 * @brief Asks for a tournament (it starts with the next round).
 * @param[in] course      the course
 * @param[in] holes       9 or 18
 * @param[in] back9       with 9 holes: the back nine
 * @param[in] rounds      1 or 2
 * @param[in] difficulty  the field's strength 0..2
 * @param[in] fieldSize   rivals in the field
 * @param[in] seed        the field's seed
 * @param[in] career      the tour event, or -1
 */
void eventRequestTournament( int course, int holes, bool back9, int rounds, int difficulty, int fieldSize, unsigned seed, int career = -1 );

/**
 * @brief Asks for a match.
 * @param[in] course  the course
 * @param[in] holes   9 or 18
 * @param[in] back9   with 9 holes: the back nine
 * @param[in] rival   the opponent
 * @param[in] seed    the opponent's errors
 * @param[in] career  the tour event, or -1
 */
void eventRequestMatch( int course, int holes, bool back9, int rival, unsigned seed, int career = -1 );

/**
 * @brief Asks for a drill.
 * @param[in] drill   the drill
 * @param[in] course  the course
 * @param[in] seed    the balls' positions
 */
void eventRequestDrill( DrillE drill, int course, unsigned seed );

/**
 * @brief Asks for the career's next event (from the settings).
 * @param[in] s     the settings
 * @param[in] seed  a seed
 * @return there is one (false: the season is over)
 */
bool eventRequestCareer( const SettingsS &s, unsigned seed );

/**
 * @brief Asks for an event named by the environment variable EVERGREEN_EVENT (tournament, tournament9, match,
 *        match9, career, range, putting, approach, longest, nearest, daily) - for --demo and test runs.
 * @param[in] s       the settings
 * @param[in] course  the course (-1: the settings')
 * @return one was asked for
 */
bool eventRequestFromEnv( const SettingsS &s, int course );

/** @return an event waits to start */
bool eventPending();

/** @return the event being played (NONE in free play) */
EventKindE eventKind();

/** @return the last finished event's result */
const EventResultS &eventResult();

/** @return the drill being played, or nullptr */
const DrillSessionS *eventDrill();

/** @return the tournament being played, or nullptr (its field's strokes as far as they are simulated) */
const TournamentS *eventTournament();

/** @return the match being played, or nullptr */
const MatchS *eventMatch();

/** @return the match's rival, or -1 */
int eventRival();

// ---- The hooks the game calls --------------------------------------------------------------------------------

/**
 * @brief startRound(): sets the round up for the pending event (players, holes, the rival's look and pilot).
 * @param[in,out] round  the round (already set up for free play; overwritten)
 * @param[in]     s      the settings (the player's character)
 * @return an event was started
 */
bool eventSetupRound( RoundS &round, const SettingsS &s );

/**
 * @param[in] round   the round
 * @param[in] player  a player
 * @return the computer golfer playing this player, or nullptr (a human)
 */
Autopilot *eventPilot( const RoundS &round, int player );

/**
 * @brief loadHole(): the hole as the event wants it (the daily round's pin and wind).
 * @param[in] hole  the course's hole
 * @return the hole to build
 */
HoleSpecS eventHoleSpec( const HoleSpecS &hole );

/**
 * @param[in] seed  the hole's wind seed
 * @return the event's (the daily round's own)
 */
unsigned eventHoleSeed( unsigned seed );

/** @return the daily round being played (Daily.h), or nullptr */
const DailyS *eventDaily();

/**
 * @brief loadHole(): the daily round is played in the day's wind on every device, whatever the difficulty there.
 * @param[in] factor  the difficulty's wind factor
 * @return the factor to play with
 */
float eventWindScale( float factor );

/**
 * @param[in] wish  the player's season (-1: the course's own)
 * @return the event's (the daily round's), else the wish
 */
int eventSeason( int wish );

/**
 * @param[in] wish  the player's weather (-1: as the course likes)
 * @return the event's (the daily round's), else the wish
 */
int eventWeather( int wish );

/** @return the event's tee time (MoodE as a number; the daily round's), or -1 */
int eventMood();

/**
 * @brief loadHole(): a drill puts the first ball where it belongs.
 * @param[in,out] play  the hole (started)
 * @param[in]     seed  the hole's wind seed
 * @param[in]     wind  the difficulty's wind factor
 */
void eventHoleStart( HolePlay &play, unsigned seed, float wind );

/** @brief What endTurn() does after a drill's ball. */
enum class DrillStepE : int
{
    NONE = 0,      ///< no drill: the ordinary turn order
    NEXT_BALL,     ///< the next ball is placed: set up a shot
    NEXT_HOLE,     ///< the hole is done (nearest to the pin): finish it
    DONE           ///< the session is over: back to the menu
};

/**
 * @brief endTurn(): a drill scores the ball and places the next.
 * @param[in,out] play     the hole
 * @param[in]     outcome  how the shot ended
 * @param[in]     seed     the hole's wind seed
 * @param[in]     wind     the difficulty's wind factor
 * @return what to do
 */
DrillStepE eventShotDone( HolePlay &play, OutcomeE outcome, unsigned seed, float wind );

/**
 * @brief beginShot(): in match play the rival gives the player a short putt.
 * @param[in]  round   the round
 * @param[in]  player  whose turn it is
 * @param[in]  play    their hole
 * @param[in]  other   the opponent's hole
 * @param[out] giver   the rival's name
 * @return the putt is conceded
 */
bool eventConcedes( const RoundS &round, int player, const HolePlay &play, const HolePlay &other, std::string *giver );

/**
 * @param[in] round   the round
 * @param[in] player  whose turn it is
 * @param[in] play    their hole
 * @return the player may concede this (the rival's) putt now
 */
bool eventCanConcede( const RoundS &round, int player, const HolePlay &play );

/**
 * @brief finishHole() (after the cards and the hole count moved on): the field, the match, the pressure.
 * @param[in,out] round   the round (a decided match ends it early)
 * @param[out]    banner  a message (empty: none)
 * @param[out]    sub     a line under it
 */
void eventHoleDone( RoundS &round, std::string &banner, std::string &sub );

/**
 * @brief The hole's card: the leaderboard ("Zwischenstand"), the match's state, the drill's hole.
 * @param[in] ui     text
 * @param[in] round  the round
 * @param[in] time   seconds on the card (animation)
 * @return it drew (instead of the scorecard)
 */
bool eventDrawBetween( const Ui &ui, const RoundS &round, float time );

/**
 * @brief The round is over: results, the tour's points and unlocks (toasts), records.
 * @param[in]     round      the round
 * @param[in,out] s          the settings
 * @param[in]     recording  progress counts (no demo, no screenshot run)
 */
void eventRoundOver( const RoundS &round, SettingsS &s, bool recording );

/** @return the round's final scorecard is skipped (a drill; a two-round tournament) */
bool eventSkipScorecard();

/**
 * @brief The menu pages to open after an event (bottom first), e.g. MAIN, TOURNAMENT, PRIZES.
 * @return the pages (MAIN alone in free play)
 */
std::vector<PageE> eventAfterPages();

/** @brief The event is left (quit to the menu, a demo moves on): the field stops, nothing is counted. */
void eventAbandon();

/** @brief The game ends: the field's worker thread is stopped and joined (call before the window closes). */
void eventShutdown();

/** @return an event has ended and its result waits to be shown (the demo then opens the prize-giving) */
bool eventFinished();

/**
 * @brief Fills a finished sample result (the --page screenshots of the result pages).
 * @param[in] kind  a tournament, a match or a drill
 */
void eventSampleResults( EventKindE kind );

/**
 * @brief Draws a leaderboard.
 * @param[in] ui       text
 * @param[in] r        where
 * @param[in] board    the rows
 * @param[in] maxRows  how many at most (the player's row is always shown)
 */
void drawLeaderboard( const Ui &ui, Rectangle r, const std::vector<LeaderRowS> &board, int maxRows );

}   // namespace evergreen
