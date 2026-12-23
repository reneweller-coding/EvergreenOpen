/**
 * @file Stats.h
 * @brief The statistics per course and overall, and the medals. No window needed: Sim_Stats.cpp checks the arithmetic,
 *        MenuStats.cpp shows it.
 *
 * Counted are the player's own finished holes (Game::recording(): no demo, no practice, no drill or daily round, no
 * minigolf, no walk). recordHole() and recordRound() (Records.h) call in here. The numbers live in the settings like
 * the other records: SettingsS::m_stats "cs:<course>:<what>" (holes, strokes, putts, fwh, fw, gir, birdies, eagles,
 * aces) and SettingsS::m_best "long:<course>" (the longest shot, decimetres), "medal:<course>" (1 bronze .. 3 gold).
 * What older versions counted for all courses together stays in the overall numbers.
 *
 * The medals are looks only: nothing is unlocked by them. A round of 9 or 18 holes earns one by its score against par;
 * the harder the difficulty, the more strokes it allows. The limits come from the balance suite's computer golfers: on
 * medium a good player (+1 on average over 18) wins gold in about two rounds of five, a club player (+7) silver.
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

/** @brief The numbers of a course, or of all of them. */
struct CourseStatsS
{
    int   m_rounds = 0;         ///< rounds finished
    int   m_holes = 0;          ///< holes played
    int   m_strokes = 0;        ///< strokes on them
    int   m_putts = 0;          ///< putts on them
    int   m_fairwayHoles = 0;   ///< par 4 and 5 holes
    int   m_fairways = 0;       ///< ... whose fairway the tee shot found
    int   m_greens = 0;         ///< greens in regulation
    int   m_birdies = 0;        ///< one under par
    int   m_eagles = 0;         ///< two or more under par (a hole in one counts as that alone)
    int   m_aces = 0;           ///< holes in one
    float m_longest = 0.0f;     ///< the longest shot (m)
    float m_putt = 0.0f;        ///< the longest putt holed (m)
    int   m_best[4] = {};       ///< the best round over 3, the front 9, the back 9 and 18 holes (0: none)

    /** @return fairways hit, percent */
    float fairwayPct() const { return m_fairwayHoles > 0 ? 100.0f * m_fairways / m_fairwayHoles : 0.0f; }
    /** @return greens in regulation, percent */
    float greenPct() const { return m_holes > 0 ? 100.0f * m_greens / m_holes : 0.0f; }
    /** @return putts per hole */
    float puttsPerHole() const { return m_holes > 0 ? static_cast<float>( m_putts ) / m_holes : 0.0f; }
    /** @return strokes per hole */
    float strokesPerHole() const { return m_holes > 0 ? static_cast<float>( m_strokes ) / m_holes : 0.0f; }
};

/** @brief A medal. */
enum class MedalE : int
{
    NONE = 0,   ///< none yet
    BRONZE,     ///< a decent round
    SILVER,     ///< a good one
    GOLDEN,     ///< a very good one (GOLD is a macro of raylib)
    COUNT       ///< how many
};

/**
 * @brief Counts a finished hole of the player (recordHole() calls it).
 * @param[in,out] s      the settings
 * @param[in]     c      the course
 * @param[in]     par    the hole's par
 * @param[in]     score  what was done
 */
void statsHole( SettingsS &s, const CourseSpecS &c, int par, const HoleScoreS &score );

/**
 * @param[in] s       the settings
 * @param[in] course  the course, or -1: all of them
 * @return its numbers
 */
CourseStatsS courseStats( const SettingsS &s, int course );

/**
 * @brief The most strokes against par that still win a medal.
 * @param[in] medal       BRONZE .. GOLDEN
 * @param[in] holes       9 or 18
 * @param[in] difficulty  0 easy .. 2 hard
 * @return strokes against par
 */
int medalLimit( MedalE medal, int holes, int difficulty );

/**
 * @param[in] toPar       strokes against par
 * @param[in] holes       the round's holes (only 9 and 18 win one)
 * @param[in] difficulty  0 easy .. 2 hard
 * @return the medal of a round
 */
MedalE medalFor( int toPar, int holes, int difficulty );

/**
 * @brief A finished round: the course's medal, if it is a better one (recordRound() calls it).
 * @param[in,out] s       the settings (their difficulty counts)
 * @param[in]     round   the round
 * @param[in]     player  0-based
 * @return the medal newly won, or NONE
 */
MedalE medalRound( SettingsS &s, const RoundS &round, int player );

/**
 * @param[in] s       the settings
 * @param[in] course  a course
 * @return its medal: the one kept, or what an old best round is worth by the strictest limits (its difficulty is not known)
 */
MedalE medalOf( const SettingsS &s, int course );

/** @return a medal's name ("Gold") in the language in use, "–" for none */
const char *medalName( MedalE medal );

}   // namespace evergreen
