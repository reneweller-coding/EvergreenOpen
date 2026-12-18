/**
 * @file Minigolf.h
 * @brief Minigolf in the clubhouse garden: the nine lanes (wave, bridge, snail, tunnel, slalom, ramp, bank, pond,
 *        windmill) as data, and the ball's own small physics on them (the felt's rolling, the lane's height, the timber
 *        rails as segments, posts, the cup, the pond, the windmill's sails). The planner that the computer, the power
 *        mark and the sim suite share. No window needed; the drawing is in MinigolfScene.cpp, the play in
 *        MinigolfPlay.cpp.
 *
 * Lane coordinates: x across the lane (+ to the player's left, as the holes' frame), z along it from the tee, y up;
 * metres. A lane stands in the garden at MiniHoleS::m_origin (its z axis along the world's +z).
 *
 * @author Rene Weller
 */
#pragma once

#include "Ball.h"
#include "MathUtil.h"

#include <string>
#include <vector>

namespace evergreen
{

constexpr int   MiniHoleCount = 9;        ///< lanes in the garden
constexpr int   MiniStrokeLimit = 6;      ///< strokes on a lane at most (not in after them: 7 on the card)
constexpr float MiniMaxSpeed = 4.4f;      ///< the ball's speed at full power (m/s)
constexpr float MiniRollDecel = 0.55f;    ///< the felt's rolling resistance (m/s^2)
constexpr float MiniStep = 1.0f / 240.0f; ///< the physics' step (s)

/** @brief A timber rail or a wall: a segment the ball bounces off. */
struct MiniSegS
{
    Vector2 m_a{};              ///< one end (lane x, z)
    Vector2 m_b{};              ///< the other
    float   m_half = 0.0f;      ///< half its thickness about the line (0: the line is the rail's inner face)
    float   m_bounce = 0.72f;   ///< how much of the speed into it comes back
    float   m_top = 0.09f;      ///< its height over the felt (drawing)
    bool    m_draw = true;      ///< drawn as a timber rail (false: part of something drawn otherwise)
};

/** @brief A round post (slalom, the snail's middle). */
struct MiniPostS
{
    Vector2 m_c{};              ///< middle
    float   m_r = 0.05f;        ///< radius
    float   m_height = 0.35f;   ///< drawn this tall
};

/** @brief How a piece of the lane is shaped. */
enum class MiniShapeE : int
{
    WAVE,    ///< bumps across the lane: m_amp high, m_count of them between m_z0 and m_z1
    RAMP,    ///< from 0 at m_z0 up to m_amp at m_z1, a ledge beyond
    BOWL,    ///< a funnel round m_c: m_amp deep at the middle, flat at m_r
    ARCH     ///< a bridge's hump between m_z0 and m_z1, m_amp high, only for |x - m_c.x| < m_r
};

/** @brief A shaped piece of the lane (heights add up). */
struct MiniShapeS
{
    MiniShapeE m_kind = MiniShapeE::WAVE;
    float      m_z0 = 0.0f;     ///< where it starts (along the lane)
    float      m_z1 = 0.0f;     ///< where it ends
    float      m_amp = 0.0f;    ///< its height (m)
    int        m_count = 1;     ///< waves
    Vector2    m_c{};           ///< the bowl's or the arch's middle
    float      m_r = 0.0f;      ///< the bowl's radius, the arch's half width
};

/** @brief The garden's lane: its floor, its rails and obstacles, the tee and the cup. */
struct MiniHoleS
{
    std::string                       m_nameDe;          ///< "Welle"
    std::string                       m_nameEn;          ///< "Wave"
    int                               m_par = 2;         ///< par
    Vector2                           m_tee{};           ///< the tee (lane x, z)
    Vector2                           m_cup{};           ///< the cup
    std::vector<std::vector<Vector2>> m_floor;           ///< the felt: convex or simple polygons (counter-clockwise seen from above)
    std::vector<MiniSegS>             m_rails;           ///< rails and walls
    std::vector<MiniPostS>            m_posts;           ///< posts
    std::vector<MiniShapeS>           m_shapes;          ///< the height pieces
    std::vector<Vector3>              m_water;           ///< ponds: x, z, radius (a ball in them splashes)
    Rectangle                         m_bridge{};        ///< the bridge's planks (x, z, width, length; width 0: none)
    Rectangle                         m_tunnel{};        ///< a log tunnel over the lane (width 0: none)
    bool                              m_mill = false;    ///< the windmill stands over the lane
    Vector2                           m_millDoor{};      ///< the middle of its door (lane x, z of the front wall)
    float                             m_millHalf = 0.16f;   ///< half the door's width
    float                             m_millDepth = 1.2f;   ///< the house's depth along the lane
    float                             m_millPeriod = 8.0f;  ///< seconds for a turn of the sails
    Vector3                           m_origin{};        ///< where the lane's (0, 0, 0) stands in the garden
    Rectangle                         m_gridArea{};      ///< the rails' lookup grid's extent (miniPrepare())
    int                               m_gridW = 0;       ///< its cells across
    int                               m_gridH = 0;       ///< its cells along
    std::vector<std::vector<int>>     m_grid;            ///< per cell the rails near it

    /**
     * @param[in] p  lane x, z
     * @return the felt's height there over the lane's origin
     */
    float height( Vector2 p ) const;

    /**
     * @param[in] p  lane x, z
     * @return the height's slope (dh/dx, dh/dz)
     */
    Vector2 slope( Vector2 p ) const;

    /**
     * @param[in] p      lane x, z
     * @param[in] inset  how far inside the floor's edge (m; negative: that far outside still counts)
     * @return the point is on the felt
     */
    bool onFloor( Vector2 p, float inset = 0.0f ) const;

    /**
     * @param[in] t  the garden's clock (s)
     * @return the sails' angle (rad, 0: one sail straight up; the sails at 0, 90, 180, 270 degrees from it)
     */
    float millAngle( float t ) const;

    /**
     * @param[in] t  the garden's clock (s)
     * @return a sail hangs in front of the door now
     */
    bool millBlocks( float t ) const;

    /** @return the lane's extent (x0, z0, x1, z1 as a rectangle x, y = z, width, height) */
    Rectangle bounds() const;

    /**
     * @param[in] p  lane x, y (height over the lane's origin), z
     * @return in the garden
     */
    Vector3 toWorld( Vector3 p ) const { return m_origin + p; }
};

/** @brief What the ball does. */
enum class MiniPhaseE : int
{
    REST,    ///< lying still
    ROLL,    ///< rolling
    HOLED,   ///< in the cup
    WATER    ///< in the pond
};

/** @brief The ball on a lane. */
struct MiniBallS
{
    Vector2    m_pos{};                    ///< lane x, z
    Vector2    m_vel{};                    ///< m/s
    MiniPhaseE m_phase = MiniPhaseE::REST; ///< what it does
    float      m_time = 0.0f;              ///< seconds since the stroke
    float      m_spin = 0.0f;              ///< the drawn ball's roll (rad)
    bool       m_onBridge = false;         ///< on the bridge's planks now
};

/** @brief Something the ball did (the sounds). */
enum class MiniEventE : int
{
    RAIL,      ///< off a rail or a wall (strength: the speed into it)
    POST,      ///< off a post
    SAIL,      ///< off the windmill's sail
    BRIDGE,    ///< onto the bridge (strength: its speed)
    CUP,       ///< in
    LIP,       ///< over the cup, too fast
    WATER,     ///< into the pond
    REST       ///< came to rest
};

/** @brief An event. */
struct MiniEventS
{
    MiniEventE m_kind;
    Vector2    m_pos;
    float      m_strength;
};

/**
 * @brief Strikes the ball.
 * @param[in,out] b      the ball (at rest)
 * @param[in]     aim    the direction (rad from the lane's +z towards +x)
 * @param[in]     power  0..1 of the meter
 */
void miniStrike( MiniBallS &b, float aim, float power );

/**
 * @brief One step.
 * @param[in,out] b       the ball
 * @param[in]     h       the lane
 * @param[in]     t       the garden's clock at this step (the windmill)
 * @param[out]    events  what happened (may be nullptr)
 * @param[out]    escaped the ball was found off the felt (and put back; may be nullptr)
 */
void miniStep( MiniBallS &b, const MiniHoleS &h, float t, std::vector<MiniEventS> *events, bool *escaped = nullptr );

/**
 * @brief Plays a stroke to its end.
 * @param[in,out] b        the struck ball
 * @param[in]     h        the lane
 * @param[in]     t0       the garden's clock at the strike (< 0: the windmill's door stays open)
 * @param[out]    escaped  the ball left the felt somewhere (may be nullptr)
 * @param[in]     maxTime  seconds
 */
void miniSimulate( MiniBallS &b, const MiniHoleS &h, float t0, bool *escaped = nullptr, float maxTime = 30.0f );

/** @brief A planned stroke. */
struct MiniPlanS
{
    float m_aim = 0.0f;       ///< direction
    float m_power = 0.5f;     ///< 0..1
    float m_cost = 1e9f;      ///< where it ends: 0 holed, else the way left to the cup (m) and penalties
    bool  m_holes = false;    ///< it goes in
};

/**
 * @param[in] h  the lane
 * @return metres from each cell of a 4 cm grid over the lane's extent to the cup, round the rails (cached per lane)
 */
float miniWayLeft( const MiniHoleS &h, Vector2 p );

/**
 * @brief The best stroke from a place (the windmill's door open).
 * @param[in] h      the lane
 * @param[in] from   where the ball lies
 * @param[in] aimSteps  directions tried round the circle
 * @param[in] powerSteps powers tried
 * @return the plan
 */
MiniPlanS miniPlan( const MiniHoleS &h, Vector2 from, int aimSteps = 180, int powerSteps = 20 );

/**
 * @brief The power for a given aim (the power mark).
 * @param[in] h     the lane
 * @param[in] from  where the ball lies
 * @param[in] aim   the aim
 * @return the plan along that aim
 */
MiniPlanS miniPlanPower( const MiniHoleS &h, Vector2 from, float aim );

/**
 * @brief When to strike a planned stroke through the windmill: the first moment from a time on at which it gets as
 *        far as with the door open.
 * @param[in] h      the lane
 * @param[in] from   where the ball lies
 * @param[in] plan   the stroke
 * @param[in] t0     the earliest moment (the garden's clock)
 * @return the moment (t0 when the lane has no mill or nothing helps)
 */
float miniStrikeTime( const MiniHoleS &h, Vector2 from, const MiniPlanS &plan, float t0 );

/**
 * @brief Makes the rails' lookup grid of a lane (after its rails are set; the lanes come prepared).
 * @param[in,out] h  the lane
 */
void miniPrepare( MiniHoleS &h );

/**
 * @param[in] i  0..MiniHoleCount - 1
 * @return the garden's lane
 */
const MiniHoleS &miniHole( int i );

}   // namespace evergreen
