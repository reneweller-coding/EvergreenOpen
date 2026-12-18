/**
 * @file Training.h
 * @brief Training and challenges: the driving range (targets at distances, the shots' dispersion), the putting green
 *        (random putts, a streak counter), approach practice (nearest to the pin from 60-150 m), longest drive,
 *        nearest to the pin on a course's par 3s, and the daily challenge (a date-seeded hole, wind and pin; the first
 *        attempt of the day counts, retries are free). Scores and records live in SettingsS::m_best ("train:*").
 *        The rules and the scoring need no window; the HUD panel and the target rings are registered here too.
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Course.h"
#include "Round.h"

#include <string>
#include <vector>

namespace evergreen
{

/** @brief What is practised. */
enum class DrillE : int
{
    RANGE = 0,      ///< the driving range: targets at 100, 150, 200 and 250 m
    PUTTING,        ///< the putting green: random putts, a streak
    APPROACH,       ///< approach shots from 60-150 m, nearest to the pin
    LONGEST,        ///< longest drive (a course's longest hole, the driver)
    NEAREST,        ///< nearest to the pin on each par 3 of a course
    DAILY,          ///< the daily challenge: one hole, as few strokes as possible
    TARGET,         ///< a cosy target game: five balls at the course's object ("Triff den Heuballen", TargetGames.cpp)
    COUNT           ///< how many
};

/**
 * @param[in] d  a drill
 * @return its name (German or English by the language)
 */
const char *drillName( DrillE d );

/**
 * @param[in] d  a drill
 * @return a line about it
 */
const char *drillLine( DrillE d );

/** @brief One ball of a session, as it ended. */
struct DrillShotS
{
    Vector2 m_rel{};          ///< where it rests, seen from where it was struck: x to the left of the line, y along it
    Vector2 m_pinRel{};       ///< where it rests, seen from the pin in the same frame (approach, nearest)
    float   m_dist = 0.0f;    ///< the drill's measure: carry/length (range, longest), metres to the pin (approach,
                              ///< nearest), metres to the cup before the putt (putting)
    int     m_points = 0;     ///< points earned
    bool    m_holed = false;  ///< in the cup
    bool    m_counts = true;  ///< it counts (a drive must stay on the short grass)
};

/** @brief A session of a drill. */
struct DrillSessionS
{
    DrillE           m_drill = DrillE::RANGE;
    int              m_course = 0;        ///< the course
    std::vector<int> m_holes;             ///< the holes it uses (indices into the course)
    int              m_balls = 10;        ///< how many balls
    unsigned         m_seed = 1;          ///< the positions' seed
    std::vector<DrillShotS> m_shots;      ///< the balls struck so far
    int              m_streak = 0;        ///< putts holed in a row
    int              m_bestStreak = 0;    ///< the session's best streak
    int              m_score = 0;         ///< points
    bool             m_counted = true;    ///< the daily challenge's first attempt today (it counts)
    int              m_dailyDate = 0;     ///< the daily challenge's date (yyyymmdd)
    Vector2          m_pin{};             ///< the daily challenge's pin
    bool             m_hasPin = false;    ///< ... is set
    Vector3          m_from{};            ///< where the current ball lies before its shot
    float            m_aimYaw = 0.0f;     ///< the line of the drill (tee to target)
    Vector3          m_target{};          ///< the target game's object (on the ground)
    bool             m_hasTarget = false; ///< ... is placed

    /** @return the session is over */
    bool over() const;
};

/**
 * @brief Sets up a session.
 * @param[in] drill   the drill
 * @param[in] course  the course (range, approach, longest, nearest; the daily challenge picks its own)
 * @param[in] seed    the positions' seed
 * @param[in] date    today (yyyymmdd; the daily challenge)
 * @return the session (its holes chosen)
 */
DrillSessionS drillSetup( DrillE drill, int course, unsigned seed, int date );

/**
 * @brief The daily challenge of a date: course, hole, wind seed and pin all come from the date alone.
 * @param[in]  date     yyyymmdd
 * @param[out] course   the course
 * @param[out] hole     the hole (index into the course)
 * @param[out] wind     the wind's seed
 * @param[out] pin      the pin (on the green, a puttable spot)
 */
void dailyChallenge( int date, int &course, int &hole, unsigned &wind, Vector2 &pin );

/** @return today as yyyymmdd (local time) */
int todayDate();

/**
 * @brief Puts the ball where the next one of the session is struck from (the hole's terrain is built).
 * @param[in,out] s     the session
 * @param[in,out] play  the hole (restarted)
 * @param[in]     seed  the hole's wind
 * @param[in]     wind  the difficulty's wind factor
 */
void drillPlaceBall( DrillSessionS &s, HolePlay &play, unsigned seed, float wind );

/**
 * @brief Scores a ball that came to rest (or went in, or into the water).
 * @param[in,out] s     the session
 * @param[in]     play  the hole after the shot
 * @param[in]     outcome how the shot ended
 * @return the ball's result
 */
DrillShotS drillScoreShot( DrillSessionS &s, const HolePlay &play, OutcomeE outcome );

/**
 * @param[in] s  the settings
 * @param[in] d  a drill
 * @return the record line of a drill ("Bestwert 42" ...), empty when there is none
 */
std::string drillRecordText( const SettingsS &s, DrillE d, int course );

/**
 * @brief A session is over: its records.
 * @param[in,out] s        the settings
 * @param[in]     session  the session
 * @return a new record was set
 */
bool drillRecord( SettingsS &s, const DrillSessionS &session );

/**
 * @param[in] pin  the hole's pin
 * @return where the shot aims: a running target game's object, else the pin
 */
Vector3 drillAimPoint( Vector3 pin );

/** @return a target game runs and its object is placed (the game aims and measures at it) */
bool drillHasTarget();

// ---- The target games (TargetGames.cpp) ----------------------------------------------------------------------

/**
 * @param[in] course  a course
 * @return the target game's title for it ("Triff den Heuballen")
 */
std::string targetTitle( int course );

/**
 * @param[in] course  a course
 * @return the hole its target game is played on
 */
int targetHole( int course );

/**
 * @brief Places the target game's object on its hole (the first ball).
 * @param[in,out] s  the session
 * @param[in]     t  the hole
 */
void targetPlace( DrillSessionS &s, const Terrain &t );

/**
 * @brief The target game's thing in the ball's way: a ball flying low into it or rolling against it stops at its foot.
 * @param[in]  ball  the ball's centre
 * @param[out] stop  where it comes to rest (on the ground, just clear of the thing)
 * @return it hit the thing
 */
bool targetBlocks( Vector3 ball, Vector2 &stop );

/** @return the target rings' radii (m), the points they give: inner first */
const std::vector<std::pair<float, int>> &targetRings();

/** @return the running session (the HUD and the target rings read it), or nullptr */
const DrillSessionS *activeDrill();

/**
 * @brief Makes a session the running one (or none).
 * @param[in] s  the session (nullptr: none)
 */
void setActiveDrill( DrillSessionS *s );

/**
 * @param[in] s  a session
 * @return the targets of the driving range: (distance along the line, radius)
 */
std::vector<Vector2> rangeTargets( const DrillSessionS &s );

}   // namespace evergreen
