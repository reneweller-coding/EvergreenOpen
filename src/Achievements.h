/**
 * @file Achievements.h
 * @brief The cosy achievements (about twenty, German and English), the toasts that announce them, and the records and
 *        statistics that feed them. Window-free except for drawing the toasts.
 *
 * Anything may call achievementUnlock( "id" ) once achievementsBind() was given the settings (the game does that at
 * start); the unlock is kept in SettingsS::m_achieved and a toast appears. Counter-based ones are checked by
 * achievementsCheck() after records change.
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Round.h"
#include "Ui.h"

#include <string>

namespace evergreen
{

/** @brief One achievement. */
struct AchievementS
{
    const char *m_id;       ///< short id (settings)
    const char *m_nameDe;   ///< name (German)
    const char *m_nameEn;   ///< name (English)
    const char *m_descDe;   ///< how to earn it (German)
    const char *m_descEn;   ///< ... (English)
};

/** @return how many achievements there are */
int achievementCount();

/**
 * @param[in] i  0 .. achievementCount() - 1 (clamped)
 * @return the achievement
 */
const AchievementS &achievement( int i );

/**
 * @brief Tells the achievements where to keep their state (the game binds its settings; the checks bind their own).
 * @param[in] settings  the settings (may be nullptr to unbind)
 */
void achievementsBind( SettingsS *settings );

/** @return the bound settings (nullptr when none) */
SettingsS *achievementsSettings();

/**
 * @brief Unlocks an achievement (callable from anywhere): kept in the settings, announced by a toast. Unknown ids and
 *        ones already unlocked do nothing.
 * @param[in] id  the achievement's id
 * @return it was newly unlocked
 */
bool achievementUnlock( const std::string &id );

/**
 * @param[in] id  the achievement's id
 * @return it is unlocked
 */
bool achievementDone( const std::string &id );

/** @return how many are unlocked */
int achievementsUnlocked();

/** @brief Unlocks what the counters in the settings already earn (fairways, greens, the album, the courses). */
void achievementsCheck();

/**
 * @brief Announces something for a moment at the top of the screen.
 * @param[in] title  a few words
 * @param[in] sub    a line under it (may be empty)
 * @param[in] color  the accent colour
 * @param[in] first  true: before the ones that wait (a medal among a round's many small news), and never dropped when the
 *                   queue is full
 */
void toastShow( const std::string &title, const std::string &sub, Color color, bool first = false );

/**
 * @brief Moves the toasts on.
 * @param[in] dt  seconds
 */
void toastsUpdate( float dt );

struct HudContextS;

/** @brief The same as a slip of the slim display, in the column under the hole's line. @param[in] h the snapshot */
void toastsSlim( const HudContextS &h );

/**
 * @brief Draws the toasts.
 * @param[in] ui      text and panels
 * @param[in] bottom  at the bottom of the screen (over a menu) instead of under the wind gauge
 * @param[in] card    a scorecard shows there: above it, or beside its heading when it fills the screen (null: none)
 */
void toastsDraw( const Ui &ui, bool bottom = false, const Rectangle *card = nullptr );

/** @return how many toasts wait or show (the checks) */
int toastsPending();

}   // namespace evergreen
