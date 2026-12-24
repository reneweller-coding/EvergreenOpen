/**
 * @file Story.h
 * @brief The rivals' stories: how far each is told, who tells the next chapter, what they say before and after a round.
 *        Pure rules over the settings, no window (the hooks: StoryGame.h, the page: StoryPage.cpp, the words: StoryTexts.h).
 *
 * Every tournament and every match played to its end with a rival tells one chapter of theirs, won or lost. In a match
 * that is the opponent; in a tournament the one who greeted before the round (storyHost()) and the one who watched at the
 * last green. Kept in the settings (SettingsS::m_stats, so in every backup): `story:<id>` chapters told, `story:read:<id>`
 * chapters read on the page, `story:met:<id>` rounds together, `story:won:<id>` rounds the player was better in.
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "StoryTexts.h"

#include <string>
#include <vector>

namespace evergreen
{

/** @brief What a round against a rival came to, as they talk about it. */
struct StoryRoundS
{
    bool        m_match = false;   ///< match play
    int         m_margin = 0;      ///< how much better the player was: strokes, or holes up (negative: the rival)
    std::string m_result;          ///< match play: the result ("3 & 2")
    int         m_birdies = 0;     ///< the player's holes under par
    bool        m_cup = false;     ///< the player won the tournament
};

/**
 * @param[in] s      the settings
 * @param[in] rival  a rival (Rivals.h)
 * @return how many chapters of their story are told, 0 .. StorySteps
 */
int storyTold( const SettingsS &s, int rival );

/**
 * @param[in] s      the settings
 * @param[in] rival  a rival
 * @return rounds played together
 */
int storyMet( const SettingsS &s, int rival );

/**
 * @param[in] s      the settings
 * @param[in] rival  a rival
 * @return how many of them the player was better in
 */
int storyAhead( const SettingsS &s, int rival );

/**
 * @param[in] s      the settings
 * @param[in] rival  a rival
 * @return the page has not shown their latest chapter yet
 */
bool storyUnread( const SettingsS &s, int rival );

/**
 * @param[in] s  the settings
 * @return how many rivals have a chapter waiting to be read
 */
int storyUnreadCount( const SettingsS &s );

/**
 * @brief The page has shown everything a rival told.
 * @param[in,out] s      the settings
 * @param[in]     rival  the rival
 */
void storyMarkRead( SettingsS &s, int rival );

/**
 * @brief A round together is over: counts it and tells the next chapter.
 * @param[in,out] s      the settings
 * @param[in]     rival  the rival
 * @param[in]     ahead  the player was better
 * @return the chapter told (0-based), or -1: the story is told already
 */
int storyTell( SettingsS &s, int rival, bool ahead );

/**
 * @brief Who of a field greets the player, and tells a chapter afterwards: rather someone whose story has begun, never
 *        someone who is through while others are not.
 * @param[in] s      the settings
 * @param[in] field  the rivals taking part
 * @param[in] seed   the tournament's seed
 * @return the rival, or -1 (nobody takes part)
 */
int storyHost( const SettingsS &s, const std::vector<int> &field, unsigned seed );

/**
 * @param[in] rival  a rival
 * @return the one they get on with best, or -1
 */
int storyFriend( int rival );

/**
 * @param[in] s      the settings
 * @param[in] rival  a rival
 * @return what they say before the round, in the language that is set
 */
std::string storyGreeting( const SettingsS &s, int rival );

/**
 * @param[in] rival  a rival
 * @param[in] r      how the round went
 * @return what they say after it, in the language that is set
 */
std::string storyAfter( int rival, const StoryRoundS &r );

/**
 * @param[in] strokes  a difference in strokes (> 0)
 * @return "um drei Schläge" / "by three strokes"
 */
std::string storyStrokes( int strokes );

/**
 * @param[in] n  how many birdies (> 0)
 * @return "zwei Birdies" / "two birdies"
 */
std::string storyBirdies( int n );

/**
 * @brief How a match stands on a hole that can end it.
 * @param[in] up     holes the player leads by (negative: behind)
 * @param[in] left   holes to play, this one included
 * @param[in] rival  the opponent
 * @return a line, or "" (this hole cannot end the match)
 */
std::string storyStandMatch( int up, int left, int rival );

/**
 * @brief How a tournament stands before its last hole.
 * @param[in] pos     the player's place
 * @param[in] gap     strokes to the closest rival (positive: the player is ahead)
 * @param[in] rival   that rival, or -1
 * @param[in] behind  strokes to the leader (0: the player leads)
 * @return a line
 */
std::string storyStandTour( int pos, int gap, int rival, int behind );

}   // namespace evergreen
