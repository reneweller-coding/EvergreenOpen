/**
 * @file Records.h
 * @brief Personal records per course and round length, and the statistics behind the statistics page. Everything is
 *        kept in SettingsS::m_best and SettingsS::m_stats, so it survives like any setting. No window needed.
 *
 * Keys in m_best: "course:<id>:<len>" best round (len "3", "9", "9b", "18"), "hole:<id>:<n>" best on hole n,
 * "ace:<id>" holes in one, "drive:<id>" longest drive and "putt:<id>" longest holed putt (both in decimetres).
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Course.h"
#include "Round.h"

#include <string>

namespace evergreen
{

/** @brief What a hole or a round newly set. */
enum RecordFlagE : unsigned
{
    REC_NONE = 0,
    REC_HOLE = 1,     ///< a new best on the hole
    REC_DRIVE = 2,    ///< a new longest drive on the course
    REC_PUTT = 4,     ///< a new longest putt
    REC_ACE = 8,      ///< a hole in one
    REC_ROUND = 16,   ///< a new best round
    REC_MEDAL = 32    ///< a better medal on the course (Stats.h)
};

/**
 * @param[in] round  a round
 * @return its length's key part: "3", "9", "9b" (the back nine) or "18"; else the number of holes
 */
std::string roundLength( const RoundS &round );

/**
 * @param[in] courseId  a course's id
 * @param[in] length    see roundLength()
 * @return the key of the best round
 */
std::string roundKey( const std::string &courseId, const std::string &length );

/**
 * @brief The sticker book's moments of a finished hole that belong to the day, not to a score of one's own: the rainbow,
 *        Christmas, the feasts. A team's hole has them too (GameTeam.cpp).
 * @param[in,out] s      the settings
 * @param[in]     par    the hole's par
 * @param[in]     score  what was done
 */
void holeMoments( SettingsS &s, int par, const HoleScoreS &score );

/**
 * @brief ... and those of a finished round: a round in the snow, at Christmas, one that lasted until the stars came out.
 * @param[in] s  the settings
 * @param[in] c  the course
 */
void roundMoments( const SettingsS &s, const CourseSpecS &c );

/**
 * @brief Records one finished hole of one player (records and counters; achievements are looked at).
 * @param[in,out] s      the settings
 * @param[in]     c      the course
 * @param[in]     hole   the hole's index (0-based)
 * @param[in]     score  what was done
 * @return RecordFlagE bits
 */
unsigned recordHole( SettingsS &s, const CourseSpecS &c, int hole, const HoleScoreS &score );

/**
 * @brief Records a finished round of one player.
 * @param[in,out] s       the settings
 * @param[in]     round   the round (all holes played)
 * @param[in]     player  0-based
 * @return RecordFlagE bits (REC_ROUND for a new best, REC_MEDAL for a better medal)
 */
unsigned recordRound( SettingsS &s, const RoundS &round, int player );

/**
 * @param[in] s   the settings
 * @param[in] key a key of m_best
 * @return its value, or 0
 */
int bestOf( const SettingsS &s, const std::string &key );

/** @brief The numbers of the statistics page. */
struct StatsViewS
{
    int   m_rounds = 0;            ///< rounds finished
    int   m_holes = 0;             ///< holes played
    float m_fairwayPct = 0.0f;     ///< fairways hit, percent of the holes that have one
    float m_girPct = 0.0f;         ///< greens in regulation, percent of the holes
    float m_puttsPerRound = 0.0f;  ///< putts, scaled to 18 holes
    float m_strokesPerHole = 0.0f; ///< average strokes on a hole
    int   m_birdies = 0;           ///< birdies and better
    int   m_pars = 0;              ///< pars
    int   m_aces = 0;              ///< holes in one
};

/**
 * @param[in] s  the settings
 * @return the statistics
 */
StatsViewS statsView( const SettingsS &s );

}   // namespace evergreen
