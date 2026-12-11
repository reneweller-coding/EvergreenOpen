/**
 * @file Round.h
 * @brief The rules: one hole played shot by shot (strokes, penalties and drops, holing out, picking up), and a round
 *        of holes with its scorecard. No window needed: the game, the autopilot and the sim checks share it.
 * @author Rene Weller
 */
#pragma once

#include "Ball.h"
#include "Rng.h"
#include "Shot.h"
#include "Terrain.h"
#include "Wind.h"

#include <string>
#include <vector>

namespace evergreen
{

/** @brief How a shot ended. */
enum class OutcomeE : int
{
    NONE,     ///< still moving
    REST,     ///< lies somewhere playable
    HOLED,    ///< in the cup
    WATER,    ///< penalty, dropped
    OB,       ///< penalty, played again from where it was
    PICKUP    ///< too many strokes: the hole is over
};

/** @brief One hole being played. */
class HolePlay
{
public:
    /**
     * @brief Starts the hole: the ball on the tee.
     * @param[in] terrain    the hole (must outlive this)
     * @param[in] seed       wind gusts, tree deflections
     * @param[in] windScale  the difficulty's wind factor
     */
    void start( const Terrain &terrain, unsigned seed, float windScale = 1.0f );

    /**
     * @brief Puts the ball somewhere else (the checks, --start approach|green).
     * @param[in] p  x, z
     */
    void placeBall( Vector2 p );

    /**
     * @brief Hits the ball.
     * @param[in] launch  its start
     */
    void hit( const BallLaunchS &launch );

    /**
     * @brief Moves time on: the ball in fixed steps, the wind's clock.
     * @param[in]  dt      seconds
     * @param[out] events  what the ball did (may be nullptr)
     * @return how the shot ended this frame (NONE while it moves or nothing was hit)
     */
    OutcomeE update( float dt, std::vector<BallEventS> *events );

    /**
     * @brief Adds a spin to the ball in the air (the arcade spin while it flies).
     * @param[in] back  backspin (rad/s)
     * @param[in] side  sidespin (rad/s, + left)
     */
    void nudgeSpin( float back, float side );

    /** @return the ball */
    const BallS &ball() const { return m_ball; }
    /** @return the ball is moving */
    bool moving() const { return m_ball.m_phase == BallPhaseE::FLIGHT || m_ball.m_phase == BallPhaseE::ROLL; }
    /** @return strokes so far, penalties included */
    int strokes() const { return m_strokes; }
    /** @return the hole is over (holed or picked up) */
    bool finished() const { return m_finished; }
    /** @return holed (not picked up) */
    bool holed() const { return m_holed; }
    /** @return where the ball lies now */
    Vector3 ballPos() const { return m_ball.m_pos; }
    /** @return the lie */
    SurfaceE lie() const { return m_terrain->surfaceAt( m_ball.m_pos.x, m_ball.m_pos.z ); }
    /** @return the ball lies on the tee box and no shot was played yet */
    bool onTee() const { return m_strokes == 0; }
    /** @return metres to the cup (in xz) */
    float distanceToPin() const;
    /** @return the hole */
    const Terrain &terrain() const { return *m_terrain; }
    /** @return the wind */
    const Wind &wind() const { return m_wind; }
    /** @return the wind's clock */
    float windTime() const { return m_windTime; }
    /** @return the difficulty's wind factor */
    float windScale() const { return m_windScale; }
    /** @return the flagstick is in (it comes out once the ball is on the green) */
    bool flagIn() const { return m_flagIn; }
    /** @return the world the ball flies through now (for previews and the planner) */
    BallWorldS world() const;
    /** @return the strokes at which the hole ends anyway */
    int pickupAt() const { return m_terrain->hole().m_par + 5; }
    /** @return where the last shot began */
    Vector3 shotOrigin() const { return m_origin; }
    /** @return where the last shot first landed */
    Vector3 lastLanding() const { return m_ball.m_landing; }

private:
    const Terrain *m_terrain = nullptr;
    Wind           m_wind;
    float          m_windTime = 0.0f;
    float          m_windScale = 1.0f;
    BallS          m_ball;
    Vector3        m_origin{};
    int            m_strokes = 0;
    bool           m_finished = false;
    bool           m_holed = false;
    bool           m_flagIn = true;
    float          m_accum = 0.0f;
    Rng            m_rng;

    /** @brief Finds where to drop after the water. */
    Vector3 dropPoint( Vector3 splash ) const;
};

/**
 * @brief A playable point near another one (not in water, out of bounds or sand).
 * @param[in] terrain  the hole
 * @param[in] from     the point it was lost at
 * @param[in] towards  the direction to go back (the shot's origin)
 * @return the drop
 */
Vector3 findDrop( const Terrain &terrain, Vector3 from, Vector3 towards );

/**
 * @param[in] strokes  strokes on a hole
 * @param[in] par      its par
 * @return the score's name, friendly ("Birdie!", "Par", "Bogey" ...)
 */
const char *scoreName( int strokes, int par );

/** @brief A round of holes for one player (stroke play). */
struct RoundS
{
    int              m_course = 0;     ///< the course
    std::vector<int> m_holes;          ///< the holes played, in order (indices into the course)
    std::vector<int> m_strokes;        ///< strokes per hole played so far
    int              m_current = 0;    ///< index into m_holes
    int              m_mulligans = 0;  ///< take-backs left (TODO(assists): not used yet)

    /** @return the round is over */
    bool over() const { return m_current >= static_cast<int>( m_holes.size() ); }
    /** @return total strokes so far */
    int total() const;
    /** @return the par of the holes played so far */
    int parSoFar() const;
};

/** @brief A game mode: what a round is made of. Registered like the courses (Modes.cpp). */
struct GameModeS
{
    std::string m_id;          ///< short id
    std::string m_nameDe;      ///< shown name (German)
    std::string m_nameEn;      ///< ... (English)
    int         m_order = 0;   ///< sorts the menu
    /**
     * @brief Sets up a round.
     * @param[in] course  the course's index
     * @return the round
     */
    RoundS ( *m_setup )( int course ) = nullptr;
};

/** @brief Registers a game mode from a static object. */
struct GameModeRegistrarS
{
    /**
     * @brief Registers.
     * @param[in] make  builds the mode
     */
    explicit GameModeRegistrarS( GameModeS ( *make )() );
};

/** @return how many modes there are */
int gameModeCount();

/**
 * @param[in] id  a mode's id ("quick", "front9", "back9", "full18")
 * @return its index, or -1
 */
int gameModeIndex( const std::string &id );

/**
 * @param[in] i  0 .. gameModeCount() - 1 (clamped)
 * @return the mode
 */
const GameModeS &gameMode( int i );

}   // namespace evergreen
