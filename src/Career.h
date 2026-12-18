/**
 * @file Career.h
 * @brief The career, "Evergreen Tour": a season of events over all eight courses (9-hole openers, 18-hole tournaments,
 *        a match-play cup, a final), a points table, and the unlocks earned by playing (courses beyond the first two,
 *        characters 5-8, the stronger rival tiers). Everything lives in SettingsS::m_stats ("career:*", "unlock:*") so
 *        no new settings keys are needed. The option "Alles freigeschaltet" / "Everything unlocked" lifts every lock.
 *        No window needed.
 * @author Rene Weller
 */
#pragma once

#include "Config.h"

#include <string>
#include <utility>
#include <vector>

namespace evergreen
{

/** @brief One event of the season. */
struct TourEventS
{
    const char *m_id;          ///< short id
    const char *m_nameDe;      ///< name (German)
    const char *m_nameEn;      ///< ... (English)
    const char *m_course;      ///< the course's id
    int         m_holes;       ///< 9 or 18
    bool        m_back9;       ///< with 9 holes: the back nine
    bool        m_match;       ///< match play against one rival (else stroke play against a field)
    const char *m_opponent;    ///< the match's rival (its id)
    int         m_difficulty;  ///< the field's strength (0..2)
    int         m_fieldSize;   ///< rivals in the field
    float       m_points;      ///< factor on the points (the final counts double)
};

/** @return how many events a season has */
int tourEventCount();

/**
 * @param[in] i  0 .. tourEventCount() - 1 (clamped)
 * @return the event
 */
const TourEventS &tourEvent( int i );

/**
 * @param[in] i  an event
 * @return its name in the current language
 */
const char *tourEventName( int i );

/**
 * @param[in] s  the settings
 * @return the next event of the season (tourEventCount() when the season is over)
 */
int careerNext( const SettingsS &s );

/**
 * @param[in] s  the settings
 * @return seasons finished
 */
int careerSeasons( const SettingsS &s );

/**
 * @param[in] place     1-based place
 * @param[in] tiedWith  how many share it (1: alone)
 * @param[in] factor    the event's factor
 * @return points for it (shared places share the points of the places they cover, rounded up)
 */
int tourPoints( int place, int tiedWith, float factor );

/**
 * @param[in] won     +1 won, 0 halved, -1 lost
 * @param[in] factor  the event's factor
 * @return points for a match
 */
int matchPoints( int won, float factor );

/** @brief A line of the season's table. */
struct StandingS
{
    std::string m_who;      ///< "you" or a rival's id
    std::string m_name;     ///< shown name
    int         m_points = 0;
    int         m_pos = 1;  ///< place (shared by ties)
};

/**
 * @param[in] s  the settings
 * @return the season's table, best first (the player and every rival)
 */
std::vector<StandingS> careerStandings( const SettingsS &s );

/** @brief Something unlocked. */
struct UnlockS
{
    std::string m_key;     ///< "course:<id>", "char:<id>", "tier:<n>"
    std::string m_nameDe;  ///< for the toast (German)
    std::string m_nameEn;  ///< ... (English)
};

/**
 * @param[in] event  an event
 * @return what finishing it unlocks
 */
std::vector<UnlockS> tourUnlocksAfter( int event );

/**
 * @brief An event is over: points to everybody by place, the season moves on, unlocks are stored.
 * @param[in,out] s       the settings
 * @param[in]     event   the event that was played
 * @param[in]     places  who finished where: ("you" or a rival's id, points)
 * @return what was newly unlocked (to announce)
 */
std::vector<UnlockS> careerFinishEvent( SettingsS &s, int event, const std::vector<std::pair<std::string, int>> &places );

/**
 * @brief Starts a new season (points back to zero; the unlocks stay).
 * @param[in,out] s  the settings
 */
void careerNewSeason( SettingsS &s );

/** @return every lock is lifted (the option; on unless "Freischalten durch Spielen" was chosen) */
bool unlockAll( const SettingsS &s );

/**
 * @brief Sets the option.
 * @param[in,out] s   the settings
 * @param[in]     on  everything unlocked
 */
void setUnlockAll( SettingsS &s, bool on );

/**
 * @param[in] s    the settings
 * @param[in] key  "course:<id>", "char:<id>"
 * @return it is unlocked (stored, or the option)
 */
bool isUnlocked( const SettingsS &s, const std::string &key );

/**
 * @param[in] s  the settings
 * @param[in] c  a course's index
 * @return it can be played (the first two always)
 */
bool courseUnlocked( const SettingsS &s, int c );

/**
 * @param[in] s  the settings
 * @param[in] c  a character's index
 * @return it can be chosen (the first four always)
 */
bool characterUnlocked( const SettingsS &s, int c );

/**
 * @param[in] s  the settings
 * @return the strongest rival level that may play (SkillLevelE as int; 1 club players at the start)
 */
int tierUnlocked( const SettingsS &s );

/**
 * @param[in] s    the settings
 * @param[in] key  a menu choice ("tourney:course" ...)
 * @param[in] def  its default
 * @return the stored choice
 */
int menuChoice( const SettingsS &s, const std::string &key, int def );

/**
 * @brief Stores a menu choice (kept in the settings file).
 * @param[in,out] s    the settings
 * @param[in]     key  the choice
 * @param[in]     v    its value
 */
void setMenuChoice( SettingsS &s, const std::string &key, int v );

}   // namespace evergreen
