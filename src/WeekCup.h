/**
 * @file WeekCup.h
 * @brief The "Wochenpokal" (weekly cup): the seven daily holes (Daily.h) of a week, Monday to Sunday, add up to a cup.
 *        A day left out can be caught up until the week is over; what a week has won stays won.
 *
 * The week is the calendar's (whole days, no hours and no time zone): neither a change of the clocks nor the turn of a
 * year moves it. A day counts with its fewest strokes, on the day itself (SettingsS::m_best["daily:<yyyymmdd>"], as
 * ever) or caught up later in the week (["cup_late:<yyyymmdd>"]). The two are kept apart, so the day's best and the
 * streak only know what was played on its day. The par of a day played is written down with it (["cup_par:<yyyymmdd>"]):
 * a week from the past keeps its result even if a later version draws other holes.
 *
 * No window needed (Sim_Cup.cpp checks it), but for the little cups on the clubhouse's shelf (WeekCupShelf.cpp). The
 * page is MenuDaily.cpp.
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Renderer.h"
#include "Stats.h"

#include <string>
#include <vector>

namespace evergreen
{

constexpr int CupGoldToPar = -3;    ///< seven days at three under par or better: the golden cup
constexpr int CupSilverToPar = 0;   ///< level par or better: silver (bronze: all seven played, however)

/** @brief A day of a week. */
struct CupDayS
{
    int  m_date = 0;       ///< the day (yyyymmdd)
    int  m_par = 4;        ///< its hole's par
    int  m_strokes = 0;    ///< the fewest strokes (0: not played)
    bool m_late = false;   ///< they were made on a later day of the week
    bool m_open = false;   ///< it can be played now (today, or an earlier day of this week)
};

/** @brief A week. */
struct CupWeekS
{
    int     m_monday = 0;             ///< its first day (yyyymmdd)
    CupDayS m_days[7];                ///< Monday to Sunday
    int     m_played = 0;             ///< days played
    int     m_toPar = 0;              ///< the played days' strokes against their par
    MedalE  m_medal = MedalE::NONE;   ///< the cup won (all seven days are played)
};

/**
 * @param[in] date  yyyymmdd
 * @return the Monday of its week
 */
int cupMonday( int date );

/**
 * @brief The day that a try is for.
 * @param[in] wish   the day asked for (0: today)
 * @param[in] today  the day it is
 * @return the wish when it is an earlier day of this week, else today
 */
int cupPlayDay( int wish, int today );

/**
 * @param[in] played  days played
 * @param[in] toPar   their strokes against par
 * @return the cup for it
 */
MedalE cupMedal( int played, int toPar );

/**
 * @param[in] s     the settings
 * @param[in] date  yyyymmdd
 * @return the fewest strokes for the cup, on the day or caught up (0: not played)
 */
int cupBest( const SettingsS &s, int date );

/** @brief What a try changed. */
struct CupTryS
{
    bool   m_kept = false;         ///< the day's first result or a better one
    bool   m_better = false;       ///< better than one there was
    bool   m_onDay = false;        ///< it was the day itself (the streak, the day's best)
    MedalE m_won = MedalE::NONE;   ///< the week's cup, when this try won it or made it a better one
};

/**
 * @brief A try at a day's hole is over: kept for the day itself, or for the cup when it was caught up in the same week.
 *        Any other day's hole (played against a friend's ghost) is kept nowhere.
 * @param[in,out] s        the settings
 * @param[in]     date     the hole's day (yyyymmdd)
 * @param[in]     started  the day the try was started
 * @param[in]     strokes  the strokes (> 0)
 * @return what it changed
 */
CupTryS cupRecord( SettingsS &s, int date, int started, int strokes );

/**
 * @param[in] s      the settings
 * @param[in] date   any day of the week
 * @param[in] today  the day it is
 * @return the week
 */
CupWeekS cupWeek( const SettingsS &s, int date, int today );

/**
 * @param[in] s      the settings
 * @param[in] today  the day it is
 * @param[in] most   how many at most
 * @return the weeks before this one with a day played, the last first
 */
std::vector<CupWeekS> cupPast( const SettingsS &s, int today, int most );

/**
 * @param[in] s  the settings
 * @return the cups ever won: bit 0 bronze, bit 1 silver, bit 2 gold
 */
int cupsWon( const SettingsS &s );

/**
 * @param[in] day  0 Monday .. 6 Sunday
 * @return "Mo" / "Mon"
 */
const char *cupDayName( int day );

/**
 * @param[in] week  a week
 * @return "14.–20.12." / "14 – 20 Dec"
 */
std::string cupWeekText( const CupWeekS &week );

/**
 * @brief Draws a cup of a metal as a small picture (the page).
 * @param[in] c      its middle (pixels)
 * @param[in] h      its height (pixels)
 * @param[in] medal  the metal (NONE: only its outline's shade)
 */
void drawCupIcon( Vector2 c, float h, MedalE medal );

/**
 * @brief Draws the cups won, the best in the middle, on a small bracket of their own beside the clubhouse's trophy shelf
 *        (WeekCupShelf.cpp).
 * @param[in,out] r      the renderer
 * @param[in]     world  the terrace's frame
 * @param[in]     at     the first place on the shelf's upper board (the terrace's frame; the board runs along +z, its front
 *                       edge is at -x)
 * @param[in]     cups   cupsWon()
 */
void cupShelfDraw( Renderer &r, const Matrix &world, Vector3 at, int cups );

}   // namespace evergreen
