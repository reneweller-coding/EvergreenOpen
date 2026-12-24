/**
 * @file StoryGame.h
 * @brief The stories' short hooks in the competitions (Events.cpp) and what they show in the round: the greeting before the
 *        first hole and the state of play before the last one, both on a card with the speaker's portrait.
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "MatchPlay.h"
#include "Tournament.h"
#include "Ui.h"

#include <string>
#include <vector>

namespace evergreen
{

struct EventResultS;
struct RoundS;

/**
 * @brief A tournament or a match begins: somebody of it says hello.
 * @param[in] s      the settings
 * @param[in] field  the rivals taking part (a match: the one)
 * @param[in] seed   the event's seed
 */
void storyEventStart( const SettingsS &s, const std::vector<int> &field, unsigned seed );

/** @brief No event, or it is left: nobody has anything to say. */
void storyEventQuit();

/**
 * @brief A tournament is over: what its host says, and the next chapter of the host and of whoever watched at the last green.
 * @param[in]     t          the tournament, every hole played
 * @param[in]     round      the player's round
 * @param[in,out] s          the settings
 * @param[in]     recording  progress counts
 * @param[in,out] res        the prize-giving's lines
 */
void storyTournamentOver( const TournamentS &t, const RoundS &round, SettingsS &s, bool recording, EventResultS &res );

/**
 * @brief A match is over: what the opponent says, and their next chapter.
 * @param[in]     m          the match
 * @param[in]     rival      the opponent
 * @param[in]     round      the round
 * @param[in,out] s          the settings
 * @param[in]     recording  progress counts
 * @param[in,out] res        the prize-giving's lines
 */
void storyMatchOver( const MatchS &m, int rival, const RoundS &round, SettingsS &s, bool recording, EventResultS &res );

/**
 * @brief The prize-giving's sample page: an opponent's line after a match.
 * @param[in] rival  the opponent
 * @param[in] m      the match
 * @return the line with their name
 */
std::string storySample( int rival, const MatchS &m );

/**
 * @brief ... and a rival's line after a tournament.
 * @param[in] rival  the rival
 * @param[in] board  the final leaderboard
 * @param[in] who    their place in the field (LeaderRowS::m_who)
 * @return the line with their name
 */
std::string storySample( int rival, const std::vector<LeaderRowS> &board, int who );

/** @return the rival who has just told a chapter (the page opens on them), or -1; asking takes it */
int storyTakeNews();

/** @return somebody has just told a chapter (storyTakeNews() is still to be asked) */
bool storyNews();

/**
 * @param[in] rows  a leaderboard
 * @return the line of the rival closest to the player, or -1
 */
int storyClosestRow( const std::vector<LeaderRowS> &rows );

/**
 * @param[in] t     a tournament
 * @param[in] rows  its leaderboard
 * @return the short line under the player's place before the last hole ("1 Schlag hinter Smilla")
 */
std::string storyGapLine( const TournamentS &t, const std::vector<LeaderRowS> &rows );

/**
 * @brief Draws a rival's little portrait: their own colours, hair and hat in a round frame.
 * @param[in] c      the middle (pixels)
 * @param[in] r      the frame's radius
 * @param[in] rival  the rival
 * @param[in] alpha  0..1
 */
void storyPortrait( Vector2 c, float r, int rival, float alpha = 1.0f );

/**
 * @brief Draws a card with a portrait, a small heading and a text.
 * @param[in] ui     text
 * @param[in] left   its left edge (pixels)
 * @param[in] edge   its top edge, or its bottom edge
 * @param[in] below  edge is the bottom
 * @param[in] width  its width
 * @param[in] rival  whose portrait
 * @param[in] head   the heading
 * @param[in] text   the text
 * @param[in] alpha  0..1
 * @param[in] slim   as a piece of the slim display (HudStyle.h)
 */
void storyCard( const Ui &ui, float left, float edge, bool below, float width, int rival, const std::string &head,
                const std::string &text, float alpha, bool slim = false );

}   // namespace evergreen
