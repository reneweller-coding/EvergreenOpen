/**
 * @file Crowd.h
 * @brief The spectators of a hole: where they stand, who they are, when they come. Worked out from the terrain alone,
 *        the same on every device and graphics level, without a window (suite `crowd`); CrowdLayer.cpp draws them.
 *
 * They stand in little stands (two rows behind a rope) round the green, a few beside the tee and on a picnic blanket
 * by the fairway: never on a green, a fairway, in a bunker, in water, in a tree or on the line of play. A stand is one soft
 * body for the ball (Obstacles.h, ObstacleKindE::CROWD): it is kept off, nobody is ever hit. The bodies are on the
 * hole only while people stand there, so with "Zuschauer: Aus" every ball flies as it always did.
 *
 * Who comes when: crowdLevel(). The game calls crowdBegin() before it loads a hole (CrowdGame.cpp).
 *
 * @author Rene Weller
 */
#pragma once

#include "Terrain.h"

#include <vector>

namespace evergreen
{

/** @brief The option "Zuschauer" (SettingsS::m_crowd, key crowd_show). */
enum class CrowdShowE : int
{
    EVENTS = 0,   ///< in tournaments and matches, along the last holes
    ALWAYS,       ///< in every round, on every hole; most at the last green
    OFF,          ///< nobody
    COUNT         ///< how many
};

/** @brief How many come to a hole. */
enum CrowdLevelE : int
{
    CROWD_NONE = 0,   ///< nobody
    CROWD_FEW,        ///< a handful at the green, a picnic by the fairway
    CROWD_SOME,       ///< two stands at the green, friends beside the tee
    CROWD_FULL        ///< the last green: stands round it
};

/** @brief What a person holds. */
enum class CrowdHoldE : int
{
    NOTHING = 0,   ///< both hands free (they clap)
    FLAG,          ///< a little flag
    CUP,           ///< a cup of tea
    COUNT          ///< how many
};

/** @brief A spectator. */
struct CrowdPersonS
{
    Vector3    m_at{};                         ///< the feet on the ground (sitting: the seat)
    float      m_yaw = 0.0f;                   ///< which way the body faces (0: +z)
    float      m_size = 1.0f;                  ///< 1 a grown-up, about 0.7 a child
    unsigned   m_seed = 0;                     ///< looks, habits, the own beat
    bool       m_child = false;                ///< a child (hops for joy, always in front)
    bool       m_sits = false;                 ///< on the picnic blanket
    bool       m_rival = false;                ///< the place the closest rival takes when there is one
    int        m_stand = 0;                    ///< which stand (index into CrowdPlanS::m_stands)
    int        m_rank = 0;                     ///< 0, 1, 2 ...: with fewer people (phones) the high ranks stay at home
    CrowdHoldE m_hold = CrowdHoldE::NOTHING;   ///< in the hand
};

/** @brief People standing together: one soft body for the ball. */
struct CrowdStandS
{
    Vector3 m_at{};             ///< the middle, at its highest ground
    float   m_yaw = 0.0f;       ///< which way it looks (0: +z)
    float   m_halfX = 2.0f;     ///< half its width (m)
    float   m_halfZ = 0.6f;     ///< half its depth (m)
    float   m_top = 1.45f;      ///< its height (m)
    bool    m_rope = true;      ///< a rope on little posts in front
    bool    m_picnic = false;   ///< on a blanket
    bool    m_dog = false;      ///< somebody brought the dog
    Vector3 m_dogAt{};          ///< ... it sits here
    float   m_dogYaw = 0.0f;    ///< ... looking there
};

/** @brief A hole's spectators. */
struct CrowdPlanS
{
    std::vector<CrowdPersonS> m_people;   ///< everybody
    std::vector<CrowdStandS>  m_stands;   ///< where they stand
};

/** @brief What decides how many come. */
struct CrowdWishS
{
    int  m_show = 0;        ///< CrowdShowE
    bool m_event = false;   ///< a tournament or a match
    bool m_never = false;   ///< the daily round, a drill, practice, the tutorial, a cosy mode: nobody ever
    int  m_hole = 0;        ///< the hole's place in the round, from 0
    int  m_holes = 1;       ///< how many the round has
};

/**
 * @brief How many come to a hole: in events the last three holes fill up (a third of long rounds' last holes), with
 *        "Immer" a few stand on every hole.
 * @param[in] w  the round
 * @return CrowdLevelE
 */
int crowdLevel( const CrowdWishS &w );

/**
 * @brief Works a hole's spectators out (the same every time).
 * @param[in] t       the hole
 * @param[in] level   CrowdLevelE
 * @param[in] others  what else stands on the ground (the feasts' things): they keep clear of it
 * @return who stands where
 */
CrowdPlanS crowdPlan( const Terrain &t, int level, const std::vector<ObstacleS> &others );

/**
 * @brief The stands' bodies for the ball.
 * @param[in]     p    the plan
 * @param[in,out] out  they are added here
 */
void crowdObstacles( const CrowdPlanS &p, std::vector<ObstacleS> &out );

/**
 * @brief How much of a person stands between an eye and what it looks at: they are never in the way, so the picture
 *        leaves them out (CrowdLayer.cpp).
 * @param[in] at      the person's feet
 * @param[in] height  the person's height with what is held up (m)
 * @param[in] eye     the camera
 * @param[in] what    what must be seen (the ball, the golfer, the cup)
 * @return in the way
 */
bool crowdBlocks( Vector3 at, float height, Vector3 eye, Vector3 what );

/** @return a person's height (m), standing or sitting, without the hat */
float crowdHeight( const CrowdPersonS &p );

// ---- the hole being played (CrowdGame.cpp tells, the layer and the highlights read) ----

/**
 * @brief Who comes to the hole that is loaded next.
 * @param[in] hole   the hole's index on its course
 * @param[in] level  CrowdLevelE
 * @param[in] rival  the closest rival, who watches at the last green (rivalIndex(), -1 nobody)
 * @return it differs from what the loaded hole has: it must be built again
 */
bool crowdBegin( int hole, int level, int rival );

/** @brief A new round: which holes had spectators is forgotten. */
void crowdRoundStart();

/** @return how many came to a hole of this round (CrowdLevelE; for looking at its best shots again) */
int crowdLevelAt( int hole );

/** @return how many stand on the hole that is built (crowdGround()) */
int crowdLevelLoaded();

/** @return the closest rival standing at the green of the hole that is built (rivalIndex()), or -1 */
int crowdRival();

/**
 * @brief The colours of the little flags people wave: the player's shirt and its second colour (CrowdGame.cpp).
 * @param[in] a, b  the cloth, the patch on it
 */
void crowdFlags( Color a, Color b );

/** @brief ... read back. */
void crowdFlagsNow( Color &a, Color &b );

/**
 * @brief The spectators' bodies put on a hole beside what is there already.
 * @param[in]     t     the hole
 * @param[in]     hole  its index on its course (crowdBegin())
 * @param[in,out] list  the feasts' things; the stands are added
 */
void crowdGround( const Terrain &t, int hole, std::vector<ObstacleS> &list );

}   // namespace evergreen
