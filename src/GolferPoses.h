/**
 * @file GolferPoses.h
 * @brief The standing poses the golfer is put into around the swing (shared by Golfer.cpp and GolferMoves.cpp): the
 *        torso's pose (BodyS), a standing pose with the hands (StandS), and each character's own moves: the idle habit
 *        at address, the birdie celebration and the sweet "oh well" (see Characters.h: HabitE, CelebrateE, OhWellE).
 * @author Rene Weller
 */
#pragma once

#include "Characters.h"
#include "Golfer.h"
#include "MathUtil.h"

namespace evergreen
{

namespace pose
{

/** @brief The torso's (and the feet's) pose for one moment. */
struct BodyS
{
    float m_weight = 0.0f;      ///< the pelvis towards the target (m)
    float m_pelvisY = 0.93f;    ///< the pelvis's height for the base body
    float m_pelvisZ = -0.02f;   ///< ... and its place back and forth
    float m_hips = 0.0f;        ///< deg
    float m_shoulders = 0.0f;   ///< deg, about the spine
    float m_lean = 0.0f;        ///< the forward bend (deg)
    float m_tilt = 0.0f;        ///< the spine's sideways tilt
    float m_look = 1.0f;        ///< the head kept on the ball
    float m_nod = 22.0f;        ///< the head's nod down (deg, with m_look)
    float m_headYaw = 0.0f;     ///< the head turned towards the target (deg)
    float m_headPitch = 0.0f;   ///< the head up (deg, - down)
    float m_headRoll = 0.0f;    ///< the head tilted (deg)
    float m_shrug = 0.0f;       ///< the shoulders up (0..1)
    float m_heel = 0.0f;        ///< the right heel up
    float m_hop = 0.0f;         ///< both feet off the ground (m)
    float m_heelL = 0.0f;       ///< the left heel up
    float m_bounce = 0.0f;      ///< both heels up (on the toes, 0..1)
    float m_stance = 1.0f;      ///< the feet's distance apart (factor)
    float m_feetSide = 0.0f;    ///< both feet moved sideways (m, + towards the target; a heel click)
    float m_kick = 0.0f;        ///< the trail foot kicks forward (0..1)
    float m_spin = 0.0f;        ///< the whole figure turned about its feet (deg, a twirl)
};

/** @return a mix of two torso poses */
inline BodyS mixBody( const BodyS &a, const BodyS &b, float w )
{
    BodyS r;
    r.m_weight = lerpf( a.m_weight, b.m_weight, w );
    r.m_pelvisY = lerpf( a.m_pelvisY, b.m_pelvisY, w );
    r.m_pelvisZ = lerpf( a.m_pelvisZ, b.m_pelvisZ, w );
    r.m_hips = lerpf( a.m_hips, b.m_hips, w );
    r.m_shoulders = lerpf( a.m_shoulders, b.m_shoulders, w );
    r.m_lean = lerpf( a.m_lean, b.m_lean, w );
    r.m_tilt = lerpf( a.m_tilt, b.m_tilt, w );
    r.m_look = lerpf( a.m_look, b.m_look, w );
    r.m_nod = lerpf( a.m_nod, b.m_nod, w );
    r.m_headYaw = lerpf( a.m_headYaw, b.m_headYaw, w );
    r.m_headPitch = lerpf( a.m_headPitch, b.m_headPitch, w );
    r.m_headRoll = lerpf( a.m_headRoll, b.m_headRoll, w );
    r.m_shrug = lerpf( a.m_shrug, b.m_shrug, w );
    r.m_heel = lerpf( a.m_heel, b.m_heel, w );
    r.m_hop = lerpf( a.m_hop, b.m_hop, w );
    r.m_heelL = lerpf( a.m_heelL, b.m_heelL, w );
    r.m_bounce = lerpf( a.m_bounce, b.m_bounce, w );
    r.m_stance = lerpf( a.m_stance, b.m_stance, w );
    r.m_feetSide = lerpf( a.m_feetSide, b.m_feetSide, w );
    r.m_kick = lerpf( a.m_kick, b.m_kick, w );
    r.m_spin = lerpf( a.m_spin, b.m_spin, w );
    return r;
}

/** @brief Where the free (trail) hand is held from. */
enum class AnchorE : int
{
    SHOULDER = 0,   ///< from its shoulder (body frame: x left, y up, z forward; metres times the arms' length)
    HEAD,           ///< from the head's middle (head frame, in head radii)
    BELLY,          ///< from the tummy's front (body frame, metres)
    CLUB,           ///< on the club's shaft: x metres along it from the lead hand
    CHEST           ///< from the chest's front (body frame, metres)
};

/// The trail heel of the standing poses (0..1; the golfer has just finished a swing).
constexpr float StandHeel = 0.15f;
/// The middle of the mitten's palm from the wrist: along the fingers, out of the palm (m, for hands of size 1).
constexpr float PalmAlong = 0.058f, PalmOut = 0.034f;

/** @brief A standing pose (reactions, watching): the torso, the hands relative to the body, the mood. */
struct StandS
{
    BodyS   m_body;
    Vector3 m_lead{ 0.05f, -0.40f, 0.20f };   ///< the lead hand from the lead shoulder (body frame: x left, y up, z forward)
    Vector3 m_leadDir{ 0.10f, -0.62f, 0.78f }; ///< the club from the lead hand (body frame)
    AnchorE m_trailAt = AnchorE::SHOULDER;     ///< where the trail hand is held from
    Vector3 m_trail{ -0.04f, -0.42f, 0.10f };  ///< ... offset (see AnchorE)
    Vector3 m_trailF{ 0, -1, 0.2f };            ///< its fingers (body / head frame)
    Vector3 m_trailPalm{ 0.6f, 0, 0.3f };       ///< its palm
    float   m_curl = 0.4f;                      ///< its fingers' curl
    float   m_mood = 0.0f;                      ///< -1 .. 1
    float   m_squash = 0.0f;                    ///< the whole figure squashed (+) or stretched (-)
};

/** @brief A habit at address on top of the address pose: the trail hand off the grip, the head, the heels. */
struct HabitS
{
    float   m_hand = 0.0f;                     ///< 0..1 the trail hand off the grip, to the place below
    AnchorE m_trailAt = AnchorE::HEAD;         ///< where it goes
    Vector3 m_trail{ 0, 0, 0 };                ///< ... offset (see AnchorE)
    Vector3 m_trailF{ 0, 1, 0 };                ///< its fingers
    Vector3 m_trailPalm{ 0, 0, -1 };            ///< its palm
    float   m_curl = 0.3f;                      ///< its fingers' curl
    float   m_yaw = 0.0f;                       ///< the head turned (deg, + towards the target)
    float   m_pitch = 0.0f;                     ///< the head up (deg)
    float   m_roll = 0.0f;                      ///< the head tilted (deg)
    float   m_shrug = 0.0f;                     ///< the shoulders up
    float   m_bounce = 0.0f;                    ///< up on the toes
    float   m_dip = 0.0f;                       ///< the knees bent (m, the pelvis lower)
    float   m_squash = 0.0f;                    ///< squash and stretch
    Golfer::ExprS m_face;                       ///< the face meanwhile
    float   m_faceW = 0.0f;                     ///< ... its weight
};

/** @return 0..1..0 over [a, b] with soft edges of length e */
inline float window( float t, float a, float b, float e )
{
    return clampf( std::min( ( t - a ) / e, ( b - t ) / e ), 0.0f, 1.0f );
}

/** @return a mix of two faces */
Golfer::ExprS mixExpr( const Golfer::ExprS &a, const Golfer::ExprS &b, float w );

/**
 * @param[in] h  the habit
 * @param[in] t  seconds into it (it lasts HabitLength)
 * @return the habit's pose at that time
 */
HabitS habitPose( HabitE h, float t );

/// How long a habit lasts (s, at tempo 1).
constexpr float HabitLength = 1.9f;

/**
 * @param[in] c     the celebration
 * @param[in] t     seconds into it
 * @param[in] base  the standing pose to start from
 * @return its pose
 */
StandS celebratePose( CelebrateE c, float t, const StandS &base );

/**
 * @param[in] o     the "oh well"
 * @param[in] t     seconds into it
 * @param[in] base  the standing pose to start from
 * @return its pose
 */
StandS ohWellPose( OhWellE o, float t, const StandS &base );

/// When the two hands of a high five meet (s into it), and when they part again.
constexpr float FiveMeet = 0.52f, FivePart = 0.78f;

/**
 * @brief A high five: the hand drawn back, the clap (the hand itself goes to SwingPoseS::m_handAt), two little hops.
 * @param[in] t     seconds into it
 * @param[in] base  the standing pose to start from
 * @return its pose
 */
StandS highFivePose( float t, const StandS &base );

/**
 * @param[in] t  seconds into a high five
 * @return its face
 */
Golfer::ExprS highFiveFace( float t );

/// Where the trail hand holds the fishing rod: metres along it from the lead hand (behind it, at the butt).
constexpr float RodTrail = -0.15f;

/**
 * @brief Sitting by the water with the rod (GolferFishing.cpp).
 * @param[in] f     how far each part goes
 * @param[in] time  the clock (breathing)
 * @return its pose (the hands round the catch are set in Golfer::solve())
 */
StandS fishPose( const FishPoseS &f, float time );

/**
 * @param[in] f     how far each part goes
 * @param[in] base  the figure's own face on the walk
 * @return the face
 */
Golfer::ExprS fishFace( const FishPoseS &f, const Golfer::ExprS &base );

/**
 * @param[in] c  the celebration
 * @param[in] t  seconds into it
 * @return its face
 */
Golfer::ExprS celebrateFace( CelebrateE c, float t );

/**
 * @param[in] o  the "oh well"
 * @param[in] t  seconds into it
 * @return its face
 */
Golfer::ExprS ohWellFace( OhWellE o, float t );

}   // namespace pose

}   // namespace evergreen
