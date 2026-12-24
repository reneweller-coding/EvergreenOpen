/**
 * @file GolferFishing.cpp
 * @brief The golfer by the water: sitting with the rod in both hands, casting, leaning back against a fish, holding the
 *        catch up and leaning down to let it go; the faces that go with it. The legs, the hands round the rod's butt
 *        and under the catch are set in Golfer::solve(); the rod, the line and the fish are the walk's
 *        (WalkFishing.cpp).
 * @author Rene Weller
 */
#include "GolferPoses.h"

#include <cmath>

namespace evergreen
{

namespace pose
{

namespace
{

/** @brief One of the poses the fishing is mixed from: the torso, the lead hand and the rod. */
struct RodS
{
    float   m_lean;    ///< the torso's bend forward (deg)
    float   m_turn;    ///< the shoulders' turn (deg, + the trail shoulder forward)
    float   m_pitch;   ///< the head up (deg)
    Vector3 m_lead;    ///< the lead hand from its shoulder (body frame)
    Vector3 m_dir;     ///< the rod
};

const RodS Hold = {
    9.0f, 0.0f, 4.0f, { -0.13f, -0.31f, 0.27f }, { -0.02f, 0.46f, 0.88f }
};   ///< waiting, the butt in the lap
const RodS Back = {
    -3.0f, 14.0f, 6.0f, { 0.10f, -0.07f, 0.24f }, { 0.50f, 0.78f, -0.42f }
};   ///< swung back beside the head
const RodS Out = {
    21.0f, -8.0f, 12.0f, { -0.14f, -0.16f, 0.42f }, { 0.00f, 0.10f, 0.99f }
};   ///< thrown out over the water
const RodS Pull = { -11.0f, 4.0f, -2.0f, { -0.11f, -0.20f, 0.25f }, { 0.04f, 0.84f, 0.54f } };   ///< against the fish

/** @brief a towards b by w. */
RodS mix( const RodS &a, const RodS &b, float w )
{
    return { lerpf( a.m_lean, b.m_lean, w ), lerpf( a.m_turn, b.m_turn, w ), lerpf( a.m_pitch, b.m_pitch, w ),
             Vector3Lerp( a.m_lead, b.m_lead, w ),
             Vector3Normalize( Vector3Lerp( Vector3Normalize( a.m_dir ), Vector3Normalize( b.m_dir ), w ) ) };
}

}   // namespace

StandS fishPose( const FishPoseS &f, float time )
{
    StandS s;
    BodyS &b = s.m_body;
    RodS   r = mix( mix( mix( Hold, Pull, f.m_pull ), Back, f.m_back ), Out, f.m_out );
    // The catch: upright and proud, then bent down to the water.
    const float show = smooth01( f.m_show ), give = smooth01( f.m_give );
    r.m_lean = lerpf( r.m_lean, lerpf( 2.0f, 24.0f, give ), show );
    r.m_turn *= 1.0f - show;
    r.m_pitch = lerpf( r.m_pitch, lerpf( 1.0f, -9.0f, give ), show );
    b.m_weight = 0.0f;
    b.m_hips = 0.0f;
    b.m_shoulders = r.m_turn;
    b.m_lean = r.m_lean + 0.8f * std::sin( time * 1.1f );   // breathing
    b.m_look = 0.0f;
    b.m_nod = 0.0f;
    b.m_heel = 0.0f;
    b.m_stance = f.m_edge ? 0.80f : 0.95f;
    b.m_headPitch = r.m_pitch + 1.2f * std::sin( time * 0.7f + 1.0f );
    b.m_headYaw = f.m_turn;
    b.m_headRoll = 5.0f * std::sin( time * 0.45f ) * ( 1.0f - f.m_tense ) + 7.0f * f.m_joy * show;
    s.m_lead = r.m_lead;
    s.m_leadDir = r.m_dir;
    s.m_trailAt = AnchorE::CLUB;
    s.m_trail = { RodTrail, 0.0f, 0.0f };
    s.m_curl = 1.0f;
    s.m_mood = 0.4f;
    return s;
}

Golfer::ExprS fishFace( const FishPoseS &f, const Golfer::ExprS &base )
{
    using ExprS = Golfer::ExprS;
    ExprS calm = base;   // content, looking at the float
    calm.m_smile = std::max( calm.m_smile, 0.5f );
    calm.m_mouthOpen *= 0.4f;
    calm.m_lookY = -0.15f;
    ExprS tense = calm;   // set on it: the brows down, the lips pressed (the gap-toothed one's tongue shows)
    tense.m_open = 0.92f, tense.m_browUp = -0.45f, tense.m_worry = -0.55f, tense.m_smile = 0.12f,
    tense.m_mouthOpen = 0.0f, tense.m_mouthSide = 0.35f;
    ExprS wow = calm;   // astonished: big eyes, a round mouth
    wow.m_open = 1.22f, wow.m_browUp = 1.0f, wow.m_worry = 0.15f, wow.m_smile = 0.1f, wow.m_round = 0.95f,
    wow.m_mouthOpen = 0.6f;
    ExprS joy = calm;   // beaming
    joy.m_shape = 1.0f, joy.m_browUp = 0.65f, joy.m_smile = 1.0f, joy.m_mouthOpen = 0.75f, joy.m_blush = 0.6f;
    ExprS wry = calm;   // a wry smile: one brow up, the mouth to one side
    wry.m_browAsym = 0.95f, wry.m_smile = 0.45f, wry.m_mouthSide = 0.75f, wry.m_mouthOpen = 0.0f, wry.m_open = 0.95f;
    ExprS e = mixExpr( calm, tense, clampf( f.m_tense, 0.0f, 1.0f ) );
    e = mixExpr( e, wry, clampf( f.m_wry, 0.0f, 1.0f ) );
    e = mixExpr( e, wow, clampf( f.m_wow, 0.0f, 1.0f ) );
    e = mixExpr( e, joy, clampf( f.m_joy, 0.0f, 1.0f ) );
    e.m_shape =
        clampf( ( e.m_shape - 0.40f ) / 0.2f, 0.0f, 1.0f );   // the laughing eyes come and go at once, no grey between
    return e;
}

}   // namespace pose

}   // namespace evergreen
