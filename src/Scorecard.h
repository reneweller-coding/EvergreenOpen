/**
 * @file Scorecard.h
 * @brief The classic scorecard: holes in columns, par, a row per player, circles for birdies and eagles, squares for
 *        bogeys, out/in/total, relative to par, and a friendly verdict. The sums and the marks need no window.
 * @author Rene Weller
 */
#pragma once

#include "Round.h"
#include "Ui.h"

#include <string>

namespace evergreen
{

/** @brief The mark around a score on the card. */
enum class MarkE : int
{
    NONE = 0,       ///< par
    BIRDIE = 1,     ///< a circle
    EAGLE = 2,      ///< two circles (an ace too)
    BOGEY = 3,      ///< a square
    DOUBLE = 4      ///< two squares (double bogey or worse)
};

/**
 * @param[in] strokes  strokes on a hole
 * @param[in] par      its par
 * @return the mark
 */
MarkE markFor( int strokes, int par );

/** @brief Sums over a stretch of holes. */
struct CardSumsS
{
    int  m_strokes = 0;      ///< strokes on the holes played in the stretch
    int  m_par = 0;          ///< par of the whole stretch
    int  m_parPlayed = 0;    ///< par of the holes played in it
    int  m_played = 0;       ///< holes played in it
    bool m_complete = false; ///< all of its holes are played
};

/**
 * @param[in] round   the round
 * @param[in] player  0-based
 * @param[in] first   first position in round.m_holes
 * @param[in] last    one past the last position
 * @return the sums
 */
CardSumsS cardSums( const RoundS &round, int player, int first, int last );

/**
 * @param[in] round  a finished round
 * @return the winner's index when one player has the lowest total alone, else -1 (one player: 0)
 */
int roundWinner( const RoundS &round );

/**
 * @param[in] relative  strokes relative to par over the whole round
 * @param[in] holes     how many holes
 * @return a friendly line about a round (never mocking)
 */
std::string verdictFor( int relative, int holes );

/** @brief What the card shows besides the numbers. */
struct CardViewS
{
    std::string m_title;          ///< the heading
    bool        m_final = false;  ///< the round is over: totals and the verdict
    std::string m_button;               ///< a button over the hint ("" none; the best shots, HighlightShow.h)
    Rectangle  *m_buttonAt = nullptr;   ///< ... where it was drawn
    std::string m_hint;           ///< a line at the bottom ("Taste drücken")
    bool        m_teams = false;  ///< the rows are teams (TeamHud.cpp): their names, longer names and colours instead of the players'
    std::string m_names[4];       ///< ... in the table
    std::string m_long[4];        ///< ... in the totals
    Color       m_colors[4] = {}; ///< ... their dots
    std::string m_extra;          ///< a line under the course's name (who is in the team, whose ball counted)
    std::string m_match;          ///< how a match ended, in words ("" no match): the holes decide it, not the strokes
    int         m_matchUp = 0;    ///< ... holes the player is up
};

/**
 * @param[in] round  a finished round
 * @param[in] view   the card; knows a match's result
 * @return who the card says has won: a match's winner, else roundWinner()
 */
int cardWinner( const RoundS &round, const CardViewS &view );

/**
 * @brief Draws the card over the whole screen (a soft panel).
 * @param[in] ui     text
 * @param[in] round  the round
 * @param[in] view   what to show
 * @return where the card is (the messages go above it or into its corner: toastsDraw())
 */
Rectangle drawScorecard( const Ui &ui, const RoundS &round, const CardViewS &view );

}   // namespace evergreen
