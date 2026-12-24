/**
 * @file Impact.h
 * @brief How a strike feels: what a perfect, a good, a thin or a fat one does to the picture, the sound and the hand, and
 *        the ball dropping into the cup. The option "Schlagwirkung" (settings swing_impact) has three levels:
 *
 *  - full: a perfect strike holds the moment of contact (at most ImpactHoldMost), the camera is nudged by a hair, layers
 *    lie under the club's sound, sparks fly, the gamepad answers;
 *  - gentle: no hold, no nudge, softer layers, fewer sparks, half the rumble;
 *  - off: the club's plain sound and the short rumble of a perfect strike, as the game had it before.
 *
 * What it never does: it does not touch the ball, the wind's clock or the meter. The hold leaves out whole frames of the
 * flight before the first one (HoldS): the ball, the ghosts and the replay's recorder all start a moment later together
 * and see the same steps as without it. A computer golfer's shot has no hold, no nudge and no rumble.
 *
 * strikeFeel() is a plain table and is checked by the suite "swing"; the sparks are a decor layer (Impact.cpp).
 *
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Clubs.h"
#include "Shot.h"
#include "Surface.h"

#include <raylib.h>

#include <vector>

namespace evergreen
{

/** @brief The option's levels (settings swing_impact). */
enum class ImpactLevelE : int
{
    FULL = 0,     ///< everything (the default)
    GENTLE = 1,   ///< a still picture, half of the rest
    OFF = 2,      ///< the plain sound
    COUNT = 3     ///< how many
};

/** @brief How the ball was met. */
enum class StrikeE : int
{
    PERFECT = 0,   ///< the middle of the club
    GOOD,          ///< inside half the window
    DECENT,        ///< inside it
    THIN,          ///< too late: the edge clips the ball
    FAT,           ///< too early: the turf first
    MISSED         ///< the third click never came
};

constexpr float ImpactHoldMost = 0.08f;   ///< the longest hold (s)
constexpr int   ImpactLayers = 3;         ///< sounds under the club's own at most

/** @brief A gamepad's rumble. */
struct RumbleS
{
    float m_low = 0.0f;    ///< the heavy motor, 0..1
    float m_high = 0.0f;   ///< the light one
    float m_time = 0.0f;   ///< seconds
};

/** @brief A sound under the strike's own. */
struct SoundLayerS
{
    SoundE m_sound = SoundE::COUNT;   ///< COUNT: none
    float  m_strength = 0.0f;         ///< 0..1
};

/** @brief What was struck. */
struct StrikeFactsS
{
    SwingResultS m_swing;                        ///< the swing
    ClubKindE    m_club = ClubKindE::IRON;       ///< with what
    SurfaceE     m_lie = SurfaceE::FAIRWAY;      ///< from where
    bool         m_putt = false;                 ///< a putt
    bool         m_computer = false;             ///< by a computer golfer
};

/** @brief What it does. */
struct StrikeFeelS
{
    StrikeE     m_kind = StrikeE::DECENT;       ///< how it was met
    float       m_hold = 0.0f;                  ///< the moment of contact is held so long (s)
    float       m_nudge = 0.0f;                 ///< the camera's nudge (rad, downwards)
    float       m_body = 1.0f;                  ///< factor on the strength of the club's own sound
    SoundLayerS m_layers[ImpactLayers];         ///< the sounds under it
    RumbleS     m_rumble;                       ///< the gamepad
    int         m_sparks = 0;                   ///< sparks
    int         m_turf = 0;                     ///< bits of grass and earth more than the divot's
    bool        m_ring = false;                 ///< a ring runs out over the grass
};

/** @return how the ball was met */
StrikeE strikeKind( const SwingResultS &r );

/**
 * @param[in] f      the strike
 * @param[in] level  the option
 * @return what it does
 */
StrikeFeelS strikeFeel( const StrikeFactsS &f, ImpactLevelE level );

/**
 * @brief The camera's nudge: a short push that comes to rest within a fifth of a second.
 * @param[in] since  seconds since the strike
 * @return its share (0..1)
 */
float impactPush( float since );

/** @brief The hold: whole frames left out before the flight begins. */
struct HoldS
{
    float m_length = 0.0f;   ///< the hold (s)
    float m_used = 0.0f;     ///< so much of it is over

    /** @brief A strike. */
    void start( float seconds ) { m_length = seconds < ImpactHoldMost ? seconds : ImpactHoldMost, m_used = 0.0f; }

    /**
     * @brief One frame.
     * @param[in] dt  its length
     * @return it still fits into the hold: the flight does not move on in it
     */
    bool frame( float dt )
    {
        if ( m_length <= 0.0f ) return false;
        m_used += dt;
        if ( m_used <= m_length + 1e-4f ) return true;
        m_length = 0.0f;
        return false;
    }
};

/**
 * @brief The strike's sparks, turf and ring.
 * @param[in] f    what it does
 * @param[in] at   the ball's place
 * @param[in] aim  the shot's direction (rad)
 * @param[in] lie  what it lay on
 */
void impactShow( const StrikeFeelS &f, Vector3 at, float aim, SurfaceE lie );

/**
 * @brief The ball is in: rings of light run out from the cup and a few sparks rise.
 * @param[in] cup    the cup
 * @param[in] joy    par or better
 * @param[in] level  the option
 */
void impactHoleOut( Vector3 cup, bool joy, ImpactLevelE level );

/** @brief How the ball's trail looks (ballTrailRibbon(), BallLook.h). */
struct FlightTrailS
{
    Color m_color = WHITE;    ///< with its strength
    float m_width = 0.05f;    ///< width (m)
    float m_grow = 0.004f;    ///< more per metre from the camera
    bool  m_twined = false;   ///< two strands that wind about each other (BallTrailE::RIBBON)
    bool  m_perfect = false;  ///< after a perfect strike: a little brighter, its core warm
    Vector3 m_from{};         ///< where the shot began: the strands' turns are counted from there
};

constexpr float FlightTrailTime = 0.75f;   ///< the trail's length (s of flight), whatever the frame rate

/**
 * @brief The trail behind the ball: a wide breath of light, and in its younger part a fine bright core, both fading to
 *        the far end. Nothing within 12 m of the camera (it would be a band across the picture).
 * @param[in] r      renderer
 * @param[in] path   the ball's places, one a frame, the newest last
 * @param[in] frame  a frame's length (s)
 * @param[in] look   the player's trail
 */
void flightTrail( class Renderer &r, const std::vector<Vector3> &path, float frame, const FlightTrailS &look );

}   // namespace evergreen
