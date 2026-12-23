/**
 * @file Daily.h
 * @brief The "Tagesrunde" (daily round): every local date has one hole. The course, the hole, the pin, the wind, the
 *        weather, the tee time and the season come from the date alone (Rng.h, whole numbers wherever a choice is
 *        made), so the PC, the Deck and the phone play the same on the same day. No network. Every hole of every
 *        course comes once before any comes again.
 *
 * Any number of tries; the day's fewest strokes are kept as SettingsS::m_best["daily:<yyyymmdd>"], one key per day
 * played. The streak (days in a row) is worked out from the set of those keys and nothing else, so a clock that was
 * set back or forward can never break it. Trying a day out: `--daily-date JJJJ-MM-TT`.
 *
 * No window needed (Sim_Daily.cpp checks it). The page is MenuDaily.cpp, the round runs as a drill (Training.h
 * DrillE::DAILY, Events.h's hooks).
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Course.h"
#include "Season.h"
#include "Weather.h"

#include <string>

namespace evergreen
{

/** @brief A day's hole. */
struct DailyS
{
    int       m_date = 0;                   ///< the day (yyyymmdd; 0: none)
    int       m_course = 0;                 ///< the course
    int       m_hole = 0;                   ///< the hole (index into the course)
    unsigned  m_seed = 1;                   ///< the gusts' and the trees' seed
    HoleWindS m_wind;                       ///< the day's wind
    Vector2   m_pin{};                      ///< the day's pin (on the green, a puttable spot)
    MoodE     m_mood = MoodE::AFTERNOON;    ///< the tee time
    SeasonE   m_season = SeasonE::SUMMER;   ///< the calendar's season (northern half)
    WeatherE  m_weather = WeatherE::FAIR;   ///< the weather
};

/** @brief How often the daily round was played. */
struct DailyStreakS
{
    int  m_current = 0;     ///< days in a row up to today (or yesterday, while today is still open)
    int  m_longest = 0;     ///< the longest run ever
    int  m_days = 0;        ///< days played in all
    bool m_today = false;   ///< today is played
};

/** @return today as yyyymmdd (local time, or what dailySetToday() said) */
int todayDate();

/**
 * @brief Pretends another day for this run (--daily-date).
 * @param[in] date  yyyymmdd (0: the clock again)
 */
void dailySetToday( int date );

/**
 * @brief Reads "2026-12-24" (or "20261224").
 * @param[in] text  the date
 * @return yyyymmdd, 0 when it is none
 */
int parseDate( const std::string &text );

/**
 * @param[in] date  yyyymmdd
 * @return the days since 1970-01-01 (the calendar's, no time zone)
 */
int daysOfDate( int date );

/**
 * @param[in] days  days since 1970-01-01
 * @return yyyymmdd
 */
int dateOfDays( int days );

/**
 * @param[in] date  yyyymmdd
 * @return "Mittwoch, 23. Dezember 2026" / "Wednesday, 23 December 2026"
 */
std::string dateText( int date );

/**
 * @brief A day's hole (the last eight are remembered, a week's pages turn among them: working one out builds the hole, which takes up to a second).
 * @param[in] date  yyyymmdd
 * @return the hole, its pin, wind, weather, tee time and season
 */
DailyS dailyOf( int date );

/**
 * @brief Has a day's hole worked out on a thread of its own (the menu's pages ask every frame and wait without a hitch).
 * @param[in] date  yyyymmdd
 * @return dailyOf() answers at once
 */
bool dailyReady( int date );

/**
 * @param[in] d  a day's hole
 * @return the hole to build: the course's with the day's pin and wind
 */
HoleSpecS dailyHole( const DailyS &d );

/** @brief Where a day plays. */
struct DailyPlaceS
{
    int m_course = 0;   ///< the course
    int m_hole = 0;     ///< its hole
};

/**
 * @param[in] date  yyyymmdd
 * @return the day's course and hole (at once: nothing is built)
 */
DailyPlaceS dailyPlace( int date );

/**
 * @param[in] date  yyyymmdd
 * @return the par of the day's hole (at once, too)
 */
int dailyPar( int date );

/**
 * @param[in] s     the settings
 * @param[in] date  yyyymmdd
 * @return the fewest strokes of that day, 0 when it was not played
 */
int dailyBest( const SettingsS &s, int date );

/**
 * @brief A try is over: the day's best is kept.
 * @param[in,out] s        the settings
 * @param[in]     date     yyyymmdd (the day the try was started)
 * @param[in]     strokes  the strokes (> 0)
 * @return the day's first result or a better one
 */
bool dailyRecord( SettingsS &s, int date, int strokes );

/**
 * @param[in] s      the settings
 * @param[in] today  yyyymmdd
 * @return the streak, from the days played
 */
DailyStreakS dailyStreak( const SettingsS &s, int today );

}   // namespace evergreen
