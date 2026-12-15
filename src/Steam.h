/**
 * @file Steam.h
 * @brief Steamworks, when the game is built with it (EVERGREEN_STEAM and the SDK); otherwise every function here does
 *        nothing. Steam being absent at run time (not started, no App ID) does nothing either: the game runs on,
 *        achievements and records stay in the settings file. See docs/STEAM.md.
 *
 * Only real runs call it: the game starts Steam only without --demo, --soak, --screenshot, --sim and the like, and
 * the callers (Achievements.cpp, Records.cpp, Events.cpp) are the very places that write achievements and records.
 *
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace evergreen
{

struct SettingsS;

/** @return Steam is there and running (always false without the SDK, or when Steam is not started) */
bool steamInit();

/** @brief Lets Steam go. */
void steamShutdown();

/** @brief Steam's callbacks, once a frame. */
void steamUpdate();

/** @brief Right after steamInit(): hands over what was achieved before Steam (or offline): achievements and statistics. */
void steamCatchUp( const SettingsS &settings );

/**
 * @brief Hands an achievement to Steam (the ids of achievementUnlock() are the API names).
 * @param[in] id  its id
 */
void steamUnlock( const char *id );

/**
 * @brief Hands the statistics to Steam: rounds played, holes in one, longest drive, animals found, best 18-hole round
 *        per course.
 * @param[in] settings  the settings (records and counters)
 */
void steamStats( const SettingsS &settings );

/**
 * @brief A finished round: the best 18-hole score of the course goes to its leaderboard "round18_<course>" (lowest is
 *        best). Other lengths and rounds of several players do nothing.
 * @param[in] courseId  the course's id
 * @param[in] length    roundLength(): "18", "9", ...
 * @param[in] players   how many played (one: the Steam user)
 * @param[in] strokes   the round's total
 */
void steamRound( const std::string &courseId, const std::string &length, int players, int strokes );

/**
 * @brief A new longest drive: leaderboard "longest_drive" (highest is best).
 * @param[in] metres  the drive's length
 */
void steamDrive( int metres );

/**
 * @brief The daily challenge: leaderboard "daily_<yyyymmdd>" (one per day, lowest is best).
 * @param[in] date     the day, yyyymmdd
 * @param[in] strokes  the strokes
 */
void steamDaily( int date, int strokes );

/**
 * @brief What friends see ("Spielt Loch 7 auf Lindenhain").
 * @param[in] courseId  the course's id; nullptr or empty: in the menu
 * @param[in] hole      the hole's number (1-based); called every frame, only changes go to Steam
 */
void steamPresence( const char *courseId, int hole );

}   // namespace evergreen
