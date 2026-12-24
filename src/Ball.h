/**
 * @file Ball.h
 * @brief The ball's physics in fixed steps: drag, Magnus lift from back- and sidespin, wind, bounces and rolling by
 *        surface, slopes, trees (the crown slows, the trunk bounces), the flagstick, the cup with lip-outs, water.
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"
#include "Surface.h"

#include <vector>

namespace evergreen
{

class Terrain;
class Wind;
class Rng;

constexpr float BallRadius = 0.02135f;     ///< m
constexpr float CupRadius = 0.054f;        ///< m
constexpr float FlagHeight = 2.3f;         ///< the flagstick above the green (m)
constexpr float PhysicsStep = 1.0f / 240.0f;   ///< s

/** @brief What the ball is doing. */
enum class BallPhaseE : int
{
    REST,     ///< lying still
    FLIGHT,   ///< in the air (also between bounces)
    ROLL,     ///< rolling on the ground
    HOLED,    ///< in the cup
    WATER,    ///< in the water
    OUT       ///< left the grid
};

/** @brief The ball. */
struct BallS
{
    Vector3    m_pos{};                     ///< centre
    Vector3    m_vel{};                     ///< m/s
    Vector3    m_spin{};                    ///< angular velocity (rad/s)
    BallPhaseE m_phase = BallPhaseE::REST;  ///< phase
    float      m_time = 0.0f;               ///< seconds since the shot
    int        m_bounces = 0;               ///< ground contacts with a bounce
    bool       m_landed = false;            ///< touched the ground once
    Vector3    m_landing{};                 ///< where it first touched the ground
    float      m_apex = 0.0f;               ///< highest point above the start (m)
    Vector3    m_start{};                   ///< where the shot began
    bool       m_inCrown = false;           ///< inside a tree's crown now
    bool       m_lip = false;               ///< over the cup's lip now
    Vector3    m_splash{};                  ///< where it went into the water
    float      m_touch = 0.0f;              ///< leaning on an obstacle (Obstacles.h): how long that still counts (s)
    float      m_lean = 0.0f;               ///< ... and how long it has hardly moved there (s)
    int        m_hops = 0;                  ///< hops out from between two obstacles
};

/** @brief Something the ball did (sounds, the camera, the critters). */
enum class BallEventE : int
{
    LAND,        ///< first touch of the ground
    BOUNCE,      ///< a later bounce
    TRUNK,       ///< hit a tree's trunk
    LEAVES,      ///< went into a tree's crown
    FLAGSTICK,   ///< hit the flagstick
    LIP_OUT,     ///< rolled over the cup's lip
    HOLED,       ///< dropped into the cup
    SPLASH,      ///< went into the water
    REST,        ///< came to rest
    OUT,         ///< left the grid
    OBSTACLE     ///< bounced off a thing on the ground (Obstacles.h)
};

/** @brief One event. */
struct BallEventS
{
    BallEventE m_kind;       ///< what
    Vector3    m_pos;        ///< where
    float      m_strength;   ///< 0..1 (speed of the impact)
    SurfaceE   m_surface;    ///< the ground there
};

/** @brief What the ball's step needs to know besides the ball. */
struct BallWorldS
{
    const Terrain *m_terrain = nullptr;   ///< the hole (nullptr: flat fairway at y = 0, endless)
    const Wind    *m_wind = nullptr;      ///< the wind (nullptr: calm)
    float          m_windTime = 0.0f;     ///< the wind's clock at the shot's start
    float          m_windScale = 1.0f;    ///< the difficulty's wind factor
    Vector3        m_pin{};               ///< the cup
    bool           m_flagstick = true;    ///< the flagstick is in
    bool           m_trees = true;        ///< trees collide
    Rng           *m_rng = nullptr;       ///< deflections in the trees (nullptr: none)
    SurfaceE       m_flat = SurfaceE::FAIRWAY;   ///< the ground without a terrain (the tests)
    float          m_cupHelp = 0.0f;      ///< 0..1: how far a dying ball is let reach the cup (the player's help)
};

/**
 * @brief Starts a shot.
 * @param[out] b     the ball
 * @param[in]  pos   where it lies
 * @param[in]  vel   its launch velocity
 * @param[in]  spin  its spin (rad/s)
 */
void launchBall( BallS &b, Vector3 pos, Vector3 vel, Vector3 spin );

/**
 * @brief One fixed step.
 * @param[in,out] b       the ball
 * @param[in]     w       the world
 * @param[in]     dt      seconds (PhysicsStep, the planners use twice that)
 * @param[out]    events  what happened (may be nullptr)
 */
void stepBall( BallS &b, const BallWorldS &w, float dt, std::vector<BallEventS> *events );

/**
 * @brief Flies a ball to its first touch of a flat fairway in calm air.
 * @param[in] speed   m/s
 * @param[in] launch  launch angle (deg)
 * @param[in] spinRpm backspin (rpm)
 * @return carry (m)
 */
float flatCarry( float speed, float launch, float spinRpm );

/**
 * @brief Plays a shot to its end (rest, cup, water, out, or a time limit).
 * @param[in,out] b       the launched ball
 * @param[in]     w       the world
 * @param[in]     dt      the step
 * @param[out]    path    the ball's centre every few steps (may be nullptr)
 * @param[in]     maxTime seconds
 */
void simulateBall( BallS &b, const BallWorldS &w, float dt, std::vector<Vector3> *path, float maxTime = 40.0f );

/**
 * @brief The ball's spin as backspin and sidespin for its direction of travel.
 * @param[in] dir  horizontal direction of travel (unit)
 * @param[in] back backspin (rad/s, + makes it climb)
 * @param[in] side sidespin (rad/s, + curves it to the left, a draw)
 * @return the angular velocity
 */
Vector3 spinVector( Vector3 dir, float back, float side );

}   // namespace evergreen
