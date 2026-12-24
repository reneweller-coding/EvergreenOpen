/**
 * @file TeamHud.h
 * @brief What the screen says about a team round: the line under the hole's panel (the team, whose turn, which ball
 *        counts, what the partner says), the choice of the best ball, the words on the scorecards.
 * @author Rene Weller
 */
#pragma once

#include "GameHud.h"
#include "GameTeam.h"
#include "Round.h"
#include "Scorecard.h"

#include <raylib.h>

#include <string>

namespace evergreen
{

/** @brief What the team's line needs beyond the HUD's snapshot (Game sets it every frame). */
struct TeamHudS
{
    std::string m_words;               ///< what the partner says now ("" nothing)
    float       m_wordsAge = 99.0f;    ///< seconds since
    int         m_speaker = -1;        ///< who says it
    bool        m_choosing = false;    ///< the choice of the best ball shows
};

/** @return the running one */
TeamHudS &teamHud();

/** @return the height that the team's line takes under the hole's panel (design pixels; 0: no team round) */
float teamHudHeight();

/**
 * @brief Whose turn it is and what comes next, in one short line for the hole's panel: with the touch buttons on the
 *        screen there is no room for the team's own line.
 * @param[in] round   the round
 * @param[in] player  who strikes
 * @return the text ("" without teams)
 */
std::string teamTurnText( const RoundS &round, int player );

/** @brief What the choice's panel needs. */
struct ChoiceViewS
{
    const Ui       *m_ui = nullptr;         ///< text and panels
    const RoundS   *m_round = nullptr;      ///< the round
    const HolePlay *m_plays = nullptr;      ///< every player's ball
    Camera3D        m_camera{};             ///< the picture's camera (the balls' name tags)
    const char     *m_names[4] = {};        ///< the players' names
    Color           m_shirts[4] = {};       ///< ... and colours
    bool            m_gamepad = false;      ///< a gamepad is in use
    bool            m_touch = false;        ///< the touch layer is on
    bool            m_slim = false;         ///< the slim display (HudStyle.h)
    bool            m_takeBack = false;     ///< the marked ball can be taken back
    int             m_mulligans = 0;        ///< ... so often
};

/**
 * @brief Draws the choice of the best ball: a card per ball, a tag over each ball.
 * @param[in]     v  the round
 * @param[in,out] c  the choice (its cards' places are kept for taps)
 */
void drawTeamChoice( const ChoiceViewS &v, TeamChoiceS &c );

/**
 * @brief The scorecard's words for the teams: a row per team, who is in it, whose ball counted how often.
 * @param[in]     round  the round
 * @param[in,out] view   the card's view (names, colours, the extra line)
 */
void teamCardView( const RoundS &round, CardViewS &view );

}   // namespace evergreen
