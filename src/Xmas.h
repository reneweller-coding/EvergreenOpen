/**
 * @file Xmas.h
 * @brief Christmas time: from 20 December to 6 January (the system's date) the courses, the clubhouse, the golfers and
 *        the companions wear a little Christmas (docs/PLAN_0.6.md, A). No GPU in here: when it is Christmas, what that
 *        does to the season, and what the round's moments give to the sticker page "Weihnachten".
 *
 * The rules:
 * - Settings key `xmas`: 0 automatic (the date), 1 always on, 2 off. `--xmas 0|1` overrides it for a run.
 * - Sims, demos and every hidden run (LaunchS::background()) never look at the date nor at the setting: there it is
 *   Christmas with `--xmas 1` only, so the suites and the comparison pictures stay the same all year.
 * - The season: with the wish "As the course" (-1) Christmas time is winter. A season chosen by the player stays: in
 *   winter everything is decorated, in the other three only the clubhouse and the hats (no snowman in the summer sun).
 *
 * Game::loadHole() and Cosy::loadGarden() ask xmasBegin() whenever a hole is built; xmasActive() is what is shown.
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Round.h"
#include "Season.h"

namespace evergreen
{

/** @brief The setting (SettingsS::m_xmas). */
enum class XmasWishE : int
{
    AUTO = 0,   ///< by the date
    ON = 1,     ///< all year round
    OFF = 2,    ///< never
    COUNT       ///< how many
};

/**
 * @param[in] month  1 .. 12
 * @param[in] day    1 .. 31
 * @return it is Christmas time (20 December to 6 January, both days included)
 */
bool xmasDate( int month, int day );

/**
 * @brief Whether it is Christmas in this run.
 * @param[in] setting   XmasWishE as a number
 * @param[in] launch    --xmas (-1: not given)
 * @param[in] scripted  a sim, a demo or a hidden run: only the switch counts
 * @param[in] month     today's month (1 .. 12)
 * @param[in] day       today's day (1 .. 31)
 * @return yes or no
 */
bool xmasDecide( int setting, int launch, bool scripted, int month, int day );

/**
 * @brief Works out whether it is Christmas now (settings, switch, system date) and keeps it for xmasActive().
 * @param[in] s  the settings
 * @param[in] o  the command line
 * @return it changed since the last call (what is decorated must be built again)
 */
bool xmasBegin( const SettingsS &s, const LaunchS &o );

/** @return it is Christmas: the clubhouse, the hats, the hole-out moment (false before any hole) */
bool xmasActive();

/** @return the course itself is decorated: Christmas and winter is being shown (activeSeason()) */
bool xmasCourse();

/**
 * @brief Christmas time is winter unless the player wants another season.
 * @param[in] wish  the season wished for (-1: as the course)
 * @return the wish to resolve (resolveSeason())
 */
int xmasSeasonWish( int wish );

/**
 * @brief Christmas brings a present for good: the candy-cane ball and the Christmas stars behind it (BallLook.h).
 * @param[in] s  the settings (stats "xmas:gift")
 * @return it is Christmas, or this player has seen one
 */
bool xmasGift( const SettingsS &s );

/**
 * @brief A hole finished in a real round (Records.cpp, recordHole()): the sticker page's moments of it.
 * @param[in,out] s    the settings
 * @param[in]     par  the hole's par
 * @param[in]     h    its score
 */
void xmasHoleMoments( SettingsS &s, int par, const HoleScoreS &h );

/** @brief A round finished at Christmas time (recordRound()). */
void xmasRoundMoments();

/**
 * @brief Sets the state directly (the sims).
 * @param[in] on  it is Christmas
 */
void setXmasActive( bool on );

/**
 * @param[in] setting  XmasWishE as a number
 * @return its name in the language in use
 */
const char *xmasWishName( int setting );

}   // namespace evergreen
