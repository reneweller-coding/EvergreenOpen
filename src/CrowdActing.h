/**
 * @file CrowdActing.h
 * @brief What a spectator does: follows the ball with eyes and head, keeps still while somebody swings, claps, waves a
 *        flag, gasps, sighs kindly (never mocks), ducks laughing from a ball at the rope, chats, sips tea. Window-free;
 *        the layer (CrowdLayer.cpp) draws the pose.
 * @author Rene Weller
 */
#pragma once

#include "CrowdWear.h"

#include <raylib.h>

namespace evergreen
{

/** @brief Something to react to. */
enum class CrowdCueE : int
{
    CLAP = 0,   ///< friendly applause (strength: how long and how lively)
    CHEER,      ///< arms up, a hop: a birdie, an ace
    GASP,       ///< hands to the cheeks: into the water, just past the hole
    SIGH,       ///< "ach!": the head to one side, a hand on the heart, then a little clap to cheer up
    DUCK,       ///< a ball at the rope: ducks, then laughs
    WAVE        ///< a wave to the player
};

/** @brief What everybody sees. */
struct CrowdSceneS
{
    Vector3 m_ball{};           ///< the ball
    Vector3 m_golfer{};         ///< the golfer's feet
    Vector3 m_pin{};            ///< the pin
    bool    m_hush = false;     ///< somebody swings: quiet, everybody holds still
    bool    m_flying = false;   ///< the ball moves: all eyes on it
    bool    m_done = false;     ///< the hole is over: eyes on the golfer
    bool    m_dog = false;      ///< the pose is a dog's
    float   m_time = 0.0f;      ///< seconds
};

/** @brief A pose, as the shader wants it (CrowdShaders.h). */
struct CrowdPoseS
{
    float   m_turn = 0.0f;        ///< the body turned from where it stands (rad)
    float   m_up = 0.0f;          ///< off the ground: a hop (m, size 1)
    Vector2 m_lean{};             ///< to the side, ahead
    float   m_headYaw = 0.0f;     ///< the head's turn (to its left +)
    float   m_headPitch = 0.0f;   ///< its nod (down +)
    float   m_headRoll = 0.0f;    ///< its tilt
    Vector3 m_hand[2] = {};       ///< the left hand, the right one (the figure's own frame)
    Vector2 m_prop{};             ///< the carried thing's tilt: side, ahead (a dog's tail: its wag)
    float   m_eyes = 1.0f;        ///< open
    float   m_eyeShape = 0.0f;    ///< 0 oval, 1 happy arcs, 2 squeezed
    float   m_smile = 0.5f;       ///< -1 .. 1
    float   m_mouth = 0.0f;       ///< open
    float   m_brows = 0.0f;       ///< up
    float   m_worry = 0.0f;       ///< worried
    float   m_round = 0.0f;       ///< the mouth an "o"
    float   m_blush = 0.2f;       ///< rosy
    Vector2 m_look{};             ///< the eyes' look (left +, up +; -1 .. 1)
};

/** @brief One spectator's body and mind. */
class CrowdActor
{
public:
    /**
     * @brief Takes the place.
     * @param[in] p      the person
     * @param[in] prop   what the hand carries
     * @param[in] smile  the smile when nothing happens
     */
    void start( const CrowdPersonS &p, CrowdPropE prop, float smile );

    /**
     * @brief Something else in the hand (another weather), and the face at rest.
     * @param[in] prop   what the hand carries
     * @param[in] smile  the smile when nothing happens
     */
    void carry( CrowdPropE prop, float smile ) { m_prop = prop, m_rest = smile; }

    /**
     * @brief A cue; everybody answers on their own beat.
     * @param[in] cue       what
     * @param[in] strength  0 .. 1
     * @param[in] delay     seconds until it starts (the person's own reaction time is added)
     */
    void cue( CrowdCueE cue, float strength, float delay = 0.0f );

    /**
     * @brief Moves on.
     * @param[in] dt  seconds
     * @param[in] s   what there is to see
     */
    void update( float dt, const CrowdSceneS &s );

    /** @return the pose now */
    const CrowdPoseS &pose() const { return m_pose; }

    /** @return claps this frame (0 .. 1 how hard; for the suite) */
    bool clapping() const { return m_clap > 0.5f; }

    /** @return how fast the hands and the head move now (m/s, rad/s; for the suite: still during the swing) */
    float stir() const { return m_stir; }

private:
    CrowdPersonS m_who;                       ///< the person
    CrowdPropE   m_prop = CrowdPropE::NONE;   ///< in the hand
    CrowdPoseS   m_pose;                      ///< the pose
    CrowdCueE    m_cue = CrowdCueE::CLAP;     ///< the cue being answered
    float        m_cueAt = -1.0f;             ///< seconds since it started (negative: waiting to start)
    float        m_cueLen = 0.0f;             ///< how long it lasts, 0 none
    float        m_strength = 0.0f;           ///< ... how lively
    CrowdCueE    m_next = CrowdCueE::CLAP;    ///< the cue after it
    float        m_nextLen = 0.0f;            ///< ... how long, 0 none
    float        m_clock = 0.0f;              ///< the person's own time
    float        m_beat = 1.0f;               ///< claps and hops this fast (own)
    float        m_blink = 2.0f;              ///< seconds to the next blink
    float        m_gazeLeft = 0.0f;           ///< seconds until the eyes wander on
    int          m_gazeAt = 0;                ///< 0 the ball, 1 the golfer, 2 the neighbour, 3 the green
    float        m_rest = 0.7f;               ///< the smile at rest
    float        m_calm = 0.0f;               ///< 1: holding still
    float        m_clap = 0.0f;               ///< how much of the pose is clapping
    float        m_stir = 0.0f;               ///< see stir()
    unsigned     m_dice = 1;                  ///< the person's own dice

    float roll();
    void begin( CrowdCueE cue, float len, float strength );
};

}   // namespace evergreen
