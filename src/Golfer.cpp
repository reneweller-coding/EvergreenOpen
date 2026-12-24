/**
 * @file Golfer.cpp
 * @brief The comic golfer: proportions, the procedural swing, the fidgets and reactions, the cel-shaded drawing.
 * @author Rene Weller
 */
#include "Golfer.h"

#include "Assets.h"
#include "FigureShaders.h"
#include "GolferPoses.h"
#include "Outfit.h"
#include "MeshBuilder.h"
#include "Shaders.h"
#include "Xmas.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <cstdlib>

namespace evergreen
{

namespace
{

using KeyS = Golfer::KeyS;
using pose::AnchorE;
using pose::BodyS;
using pose::mixBody;
using pose::mixExpr;
using pose::PalmAlong;
using pose::PalmOut;
using pose::StandHeel;
using pose::StandS;
using pose::window;

constexpr float BallLift = 0.0214f;   ///< the ball's centre above the ground at address
constexpr float FootHeight = 0.086f;  ///< the ankle above the ground (the base body)
constexpr float KeyArm = 0.56f;       ///< the arm (shoulder to wrist) the swing's key poses were made for

/// The full swing: address, the backswing, the top, the downswing with the club lagging, impact, the release, the
/// finish on the left leg with the right heel up and the chest to the target. The hands are the base body's; they are
/// taken relative to its shoulders and put onto the figure's.
const KeyS Swing[] = {
    { 0.00f, { 0.04f, 0.84f, 0.36f }, { 0, 0, 0 }, 0, 0, 0.00f, 0.0f, 1.0f, 1.0f, -0.17f },
    { 0.33f, { -0.27f, 0.93f, 0.31f }, { -0.97f, 0.10f, 0.20f }, -38, -16, -0.015f, 0.0f, 1.0f, 1.0f, -0.12f },
    { 0.66f, { -0.42f, 1.14f, 0.16f }, { 0.05f, 0.99f, -0.10f }, -70, -32, -0.025f, 0.0f, 1.0f, 0.98f, -0.10f },
    { 1.00f, { -0.40f, 1.28f, -0.02f }, { 0.80f, 0.12f, -0.58f }, -92, -44, -0.03f, 0.0f, 1.0f, 0.96f, -0.07f },
    { 1.35f, { -0.40f, 1.08f, 0.16f }, { 0.30f, 0.94f, -0.15f }, -56, -10, 0.035f, 0.0f, 1.0f, 1.0f, -0.13f },
    { 1.70f, { -0.17f, 0.93f, 0.29f }, { -0.95f, 0.20f, 0.24f }, -20, 22, 0.055f, 0.08f, 1.0f, 1.0f, -0.17f },
    { 2.00f, { 0.08f, 0.85f, 0.36f }, { 0, 0, 0 }, 12, 40, 0.065f, 0.2f, 1.0f, 1.0f, -0.22f },
    { 2.30f, { 0.42f, 0.93f, 0.24f }, { 0.96f, 0.12f, 0.25f }, 55, 62, 0.085f, 0.45f, 0.75f, 0.85f, -0.13f },
    { 2.60f, { 0.48f, 1.12f, 0.0f }, { 0.06f, 0.99f, -0.12f }, 85, 76, 0.10f, 0.85f, 0.25f, 0.5f, -0.05f },
    { 3.00f, { 0.34f, 1.36f, -0.12f }, { -0.78f, -0.18f, -0.60f }, 100, 86, 0.11f, 1.00f, 0.0f, 0.2f, 0.04f } };
constexpr int SwingKeys = static_cast<int>( sizeof( Swing ) / sizeof( Swing[0] ) );

/// The putting address (the stroke swings it as a pendulum).
const KeyS PuttAddress = { 0.0f, { 0.02f, 0.84f, 0.24f }, { 0, 0, 0 }, 0, 0, 0.0f, 0.0f, 1.0f, 1.0f, -0.05f };

/// Where the base body's lead hand ends at address (the static ballOffset() of the average figure).
constexpr Vector3 AddressHand = { 0.06f, 0.935f, 0.325f };
constexpr Vector3 PuttHand = { 0.05f, 0.92f, 0.23f };

/** @return the key pose at a phase (Catmull-Rom on the hands, blended directions and angles) */
KeyS sampleSwing( float p, Vector3 ball )
{
    p = clampf( p, 0.0f, 3.0f );
    int i = 0;
    while ( i + 1 < SwingKeys - 1 && Swing[i + 1].m_at <= p ) ++i;
    const KeyS &a = Swing[i], &b = Swing[i + 1];
    const KeyS &a0 = Swing[std::max( i - 1, 0 )], &b1 = Swing[std::min( i + 2, SwingKeys - 1 )];
    const float t = clampf( ( p - a.m_at ) / ( b.m_at - a.m_at ), 0.0f, 1.0f );
    const float t2 = t * t, t3 = t2 * t;
    KeyS        k;
    k.m_at = p;
    k.m_hands = ( a.m_hands * 2.0f + ( b.m_hands - a0.m_hands ) * t + ( a0.m_hands * 2.0f - a.m_hands * 5.0f + b.m_hands * 4.0f - b1.m_hands ) * t2 +
                  ( a.m_hands * 3.0f - a0.m_hands - b.m_hands * 3.0f + b1.m_hands ) * t3 ) *
                0.5f;
    auto dir = [&]( const KeyS &q ) { return Vector3Length( q.m_dir ) > 0.1f ? Vector3Normalize( q.m_dir ) : Vector3Normalize( ball - q.m_hands ); };
    const float s = smooth01( t );
    k.m_dir = Vector3Normalize( Vector3Lerp( dir( a ), dir( b ), s ) );
    k.m_shoulders = lerpf( a.m_shoulders, b.m_shoulders, s );
    k.m_hips = lerpf( a.m_hips, b.m_hips, s );
    k.m_weight = lerpf( a.m_weight, b.m_weight, s );
    k.m_heel = lerpf( a.m_heel, b.m_heel, s );
    k.m_look = lerpf( a.m_look, b.m_look, s );
    k.m_lean = lerpf( a.m_lean, b.m_lean, s );
    k.m_tilt = lerpf( a.m_tilt, b.m_tilt, s );
    return k;
}

/** @return a mix of two key poses */
KeyS mixKeys( const KeyS &a, const KeyS &b, float w )
{
    KeyS k = a;
    k.m_hands = Vector3Lerp( a.m_hands, b.m_hands, w );
    k.m_dir = Vector3Normalize( Vector3Lerp( a.m_dir, b.m_dir, w ) );
    k.m_shoulders = lerpf( a.m_shoulders, b.m_shoulders, w );
    k.m_hips = lerpf( a.m_hips, b.m_hips, w );
    k.m_weight = lerpf( a.m_weight, b.m_weight, w );
    k.m_heel = lerpf( a.m_heel, b.m_heel, w );
    k.m_look = lerpf( a.m_look, b.m_look, w );
    k.m_lean = lerpf( a.m_lean, b.m_lean, w );
    k.m_tilt = lerpf( a.m_tilt, b.m_tilt, w );
    return k;
}

/** @return a rotation matrix's quaternion from two orthonormal frames (columns f, p, f x p) */
Quaternion frameTurn( Vector3 f0, Vector3 p0, Vector3 f1, Vector3 p1 )
{
    const Vector3 c0 = Vector3CrossProduct( f0, p0 ), c1 = Vector3CrossProduct( f1, p1 );
    Matrix        a = MatrixIdentity(), b = MatrixIdentity();
    a.m0 = f0.x, a.m1 = f0.y, a.m2 = f0.z, a.m4 = p0.x, a.m5 = p0.y, a.m6 = p0.z, a.m8 = c0.x, a.m9 = c0.y, a.m10 = c0.z;
    b.m0 = f1.x, b.m1 = f1.y, b.m2 = f1.z, b.m4 = p1.x, b.m5 = p1.y, b.m6 = p1.z, b.m8 = c1.x, b.m9 = c1.y, b.m10 = c1.z;
    return QuaternionNormalize( QuaternionFromMatrix( MatrixMultiply( MatrixTranspose( a ), b ) ) );
}

/** @return v without its component along a unit axis, normalized (fallback when it vanishes) */
Vector3 orthogonal( Vector3 v, Vector3 axis, Vector3 fallback )
{
    const Vector3 o = v - axis * Vector3DotProduct( v, axis );
    return Vector3Length( o ) > 1e-3f ? Vector3Normalize( o ) : fallback;
}

/** @brief Club meshes: built along -y from the butt end at the origin, the face towards +x, the toe towards +z. */
Mesh buildShaft()
{
    MeshBuilder mb;
    mb.tube( { 0, 0, 0 }, { 0, -0.27f, 0 }, 0.0125f, 8, { 40, 44, 50, 255 } );
    mb.tube( { 0, -0.27f, 0 }, { 0, -1.0f, 0 }, 0.0062f, 6, { 205, 210, 218, 255 } );
    return mb.build();
}

/** @return a club head for a kind: 0 wood, 1 iron, 2 wedge, 3 putter (at the origin, the hosel at the origin) */
Mesh buildHead( int kind )
{
    MeshBuilder mb;
    const Color steel = { 200, 205, 212, 255 }, dark = { 50, 54, 62, 255 };
    switch ( kind )
    {
    case 0:   // a round wood: a squashed blob behind the face
        for ( int i = 0; i < 6; ++i )
        {
            const float y0 = -0.03f + i * 0.008f;
            mb.frustum( { -0.035f, y0, 0.055f }, 0.008f, 0.048f - std::fabs( i - 2.5f ) * 0.006f, 0.048f - std::fabs( i - 1.5f ) * 0.006f, 12, dark, dark );
        }
        mb.cube( { -0.005f, -0.005f, 0.055f }, { 0.006f, 0.045f, 0.085f }, { 230, 230, 235, 255 } );
        break;
    case 3:   // a mallet putter
        mb.cube( { -0.01f, -0.012f, 0.05f }, { 0.04f, 0.025f, 0.11f }, dark );
        mb.cube( { 0.012f, -0.012f, 0.05f }, { 0.004f, 0.024f, 0.10f }, steel );
        break;
    default:   // a blade, taller for the wedges
    {
        const float h = kind == 2 ? 0.06f : 0.048f;
        mb.box( { 0.0f, -0.01f + h * 0.3f, 0.04f }, { 0.009f, 0, 0 }, { 0, h * 0.5f, 0 }, { 0, 0, 0.04f }, steel );
        mb.cube( { -0.006f, 0.0f, 0.004f }, { 0.014f, 0.04f, 0.014f }, steel );
        break;
    }
    }
    return mb.build();
}

/** @return a program in the desktop dialect (as Renderer's) */
Shader loadFigureShader( const char *vs )
{
    const std::string v = shaderSource( defaultGlsl(), vs ), f = shaderSource( defaultGlsl(), FigureFs );
    return LoadShaderFromMemory( v.c_str(), f.c_str() );
}

/** @return a 3x3 scale in a bone's frame: `len` along the unit axis a, `girth` across */
Matrix axisScale( Vector3 a, float len, float girth )
{
    Matrix      m = MatrixIdentity();
    const float d = len - girth;
    m.m0 = girth + d * a.x * a.x, m.m4 = d * a.x * a.y, m.m8 = d * a.x * a.z;
    m.m1 = d * a.y * a.x, m.m5 = girth + d * a.y * a.y, m.m9 = d * a.y * a.z;
    m.m2 = d * a.z * a.x, m.m6 = d * a.z * a.y, m.m10 = girth + d * a.z * a.z;
    return m;
}

/** @return the 3x3 part of a matrix applied to a vector (raylib's column layout) */
Vector3 apply3( const Matrix &m, Vector3 v )
{
    return { m.m0 * v.x + m.m4 * v.y + m.m8 * v.z, m.m1 * v.x + m.m5 * v.y + m.m9 * v.z, m.m2 * v.x + m.m6 * v.y + m.m10 * v.z };
}

/**
 * @brief Moves the joints of a pose to the figure's proportions: each child's offset from its parent scaled in the
 *        parent's frame as its geometry is (parents come before their children in the rig).
 */
void applyProportions( const SkinModel &m, const std::vector<Matrix> &scales, std::vector<Transform> &P )
{
    static thread_local std::vector<Vector3> was;
    was.resize( P.size() );
    for ( size_t i = 0; i < P.size(); ++i ) was[i] = P[i].translation;
    for ( int i = 0; i < m.bones(); ++i )
    {
        const int p = m.parent( i );
        if ( p < 0 || p >= i ) continue;
        const Quaternion q = P[p].rotation;
        const Vector3    local = Vector3RotateByQuaternion( was[i] - was[p], QuaternionInvert( q ) );
        P[i].translation = P[p].translation + Vector3RotateByQuaternion( apply3( scales[p], local ), q );
    }
}

/**
 * @brief Places the pelvis, turns the hips, bends and turns the spine, sets the head.
 * @param[in]     m     the body
 * @param[in,out] Q     the pose
 * @param[in]     b     the torso's pose
 * @param[in]     legs  the legs' length factor (the pelvis lower)
 * @param[in]     feet  the feet's size (the ankle higher)
 */
void poseTorso( const SkinModel &m, std::vector<Transform> &Q, const BodyS &b, float legs, float feet )
{
    const int pelvis = m.bone( "pelvis" ), spine = m.bone( "spine_01" ), neck = m.bone( "neck_01" );
    const float y = FootHeight * feet + ( b.m_pelvisY - FootHeight ) * legs + b.m_hop;
    const Vector3 at = { b.m_weight, y, b.m_pelvisZ * legs };
    m.shift( Q, pelvis, at - Q[pelvis].translation );
    const Quaternion hipQ = QuaternionFromAxisAngle( { 0, 1, 0 }, b.m_hips * DegToRad );
    m.turn( Q, pelvis, hipQ, Q[pelvis].translation );
    m.turn( Q, spine, QuaternionInvert( hipQ ), Q[spine].translation );
    const float   lean = b.m_lean * DegToRad;
    const Vector3 now = Vector3Normalize( Q[neck].translation - Q[spine].translation );
    const Vector3 want = Vector3Normalize( { b.m_tilt, std::cos( lean ), std::sin( lean ) } );
    m.turn( Q, spine, QuaternionFromVector3ToVector3( now, want ), Q[spine].translation );
    m.turn( Q, spine, QuaternionFromAxisAngle( want, b.m_shoulders * DegToRad ), Q[spine].translation );
    // The shoulders up (a shrug): the clavicles turned up about the way the chest faces.
    if ( b.m_shrug > 0.0f )
        for ( int s = 0; s < 2; ++s )
        {
            const int c = m.bone( s == 0 ? "clavicle_l" : "clavicle_r" );
            const Vector3 out = Vector3Normalize( Q[m.bone( s == 0 ? "upperarm_l" : "upperarm_r" )].translation - Q[c].translation );
            const Vector3 axis = Vector3Normalize( Vector3CrossProduct( out, { 0, 1, 0 } ) );
            m.turn( Q, c, QuaternionFromAxisAngle( axis, -14.0f * b.m_shrug * DegToRad ), Q[c].translation );
        }
    // The head: turned back onto the ball as far as it stays there, nodding down at it; then its own turn.
    m.turn( Q, neck, QuaternionFromAxisAngle( want, -b.m_shoulders * DegToRad * b.m_look * 0.85f ), Q[neck].translation );
    const float yaw = b.m_shoulders * ( 1.0f - b.m_look * 0.85f ) * DegToRad;
    const Vector3 side = Vector3RotateByQuaternion( { 1, 0, 0 }, QuaternionFromAxisAngle( want, yaw ) );
    m.turn( Q, neck, QuaternionFromAxisAngle( side, ( b.m_nod * b.m_look + 4.0f - b.m_headPitch ) * DegToRad ), Q[neck].translation );
    if ( std::fabs( b.m_headYaw ) > 0.01f ) m.turn( Q, neck, QuaternionFromAxisAngle( want, b.m_headYaw * DegToRad ), Q[neck].translation );
    if ( std::fabs( b.m_headRoll ) > 0.01f )
    {
        const Vector3 fwd = Vector3CrossProduct( side, want );
        m.turn( Q, neck, QuaternionFromAxisAngle( fwd, b.m_headRoll * DegToRad ), Q[neck].translation );
    }
}

/** @return the hand's frame: f towards the fingers, palm the palm's normal */
void handFrame( const SkinModel &m, const std::vector<Transform> &P, int hand, bool left, Vector3 &f, Vector3 &palm )
{
    const int        mid = m.bone( left ? "middle_01_l" : "middle_01_r" );
    const Quaternion rel = QuaternionMultiply( P[hand].rotation, QuaternionInvert( m.bindPose( hand ).rotation ) );
    f = Vector3Normalize( P[mid].translation - P[hand].translation );
    palm = orthogonal( Vector3RotateByQuaternion( { 0, -1, 0 }, rel ), f, { 0, -1, 0 } );
}

/** @brief Turns a hand so its fingers and palm point as asked, then curls the fingers (0 open .. 1 a fist). */
void setHand( const SkinModel &m, std::vector<Transform> &P, bool left, Vector3 wantF, Vector3 wantPalm, float curl, float thumb )
{
    const int hand = m.bone( left ? "hand_l" : "hand_r" );
    Vector3   f, palm;
    handFrame( m, P, hand, left, f, palm );
    wantF = Vector3Normalize( wantF );
    m.turn( P, hand, frameTurn( f, palm, wantF, orthogonal( wantPalm, wantF, palm ) ), P[hand].translation );
    handFrame( m, P, hand, left, f, palm );
    const Vector3     axis = Vector3Normalize( Vector3CrossProduct( f, palm ) );
    const std::string sfx = left ? "_l" : "_r";
    for ( const char *finger : { "index", "middle", "ring", "pinky" } )
    {
        const float angles[3] = { 65.0f, 85.0f, 60.0f };
        for ( int j = 0; j < 3; ++j )
        {
            const int b = m.bone( std::string( finger ) + "_0" + std::to_string( j + 1 ) + sfx );
            if ( b >= 0 ) m.turn( P, b, QuaternionFromAxisAngle( axis, angles[j] * curl * DegToRad ), P[b].translation );
        }
    }
    for ( int j = 2; j <= 3; ++j )
    {
        const int b = m.bone( "thumb_0" + std::to_string( j ) + sfx );
        if ( b >= 0 ) m.turn( P, b, QuaternionFromAxisAngle( axis, 35.0f * thumb * DegToRad ), P[b].translation );
    }
}

/**
 * @brief The cosy walk's pose: upright, the club carried in the lead hand like a walking stick, the arms swinging
 *        against the legs; or sitting on a bench or on the ground (the legs are set in solve()).
 * @param[in] pose  the walk's weight, the stride's phase, the seat
 * @param[in] time  the clock (breathing)
 * @return the pose
 */
StandS carryPose( const SwingPoseS &pose, float time )
{
    StandS      s;
    BodyS      &b = s.m_body;
    const float w = clampf( pose.m_walk, 0.0f, 1.0f ), c = std::cos( pose.m_stride );
    b.m_weight = 0.0f;
    b.m_pelvisY = 0.935f - 0.012f * w * ( 1.0f - std::fabs( c ) );
    b.m_pelvisZ = 0.0f;
    b.m_hips = 5.0f * w * c;
    b.m_shoulders = -9.0f * w * c;
    b.m_lean = 2.0f + 3.0f * w;
    b.m_look = 0.0f;
    b.m_nod = 0.0f;
    b.m_heel = 0.0f;
    b.m_stance = 0.62f;
    b.m_headPitch = 3.0f + std::sin( time * 1.3f ) * 1.2f - 4.0f * w;
    // The lead (left) arm swings back as the left foot goes forward; the club hangs from it, its head a little ahead.
    s.m_lead = { 0.03f, -0.43f, 0.04f - 0.16f * w * c };
    s.m_leadDir = { 0.10f, -0.90f, 0.42f };
    s.m_trailAt = AnchorE::SHOULDER;
    s.m_trail = { -0.03f, -0.44f, 0.04f + 0.16f * w * c };
    s.m_trailF = { 0.0f, -1.0f, 0.15f };
    s.m_trailPalm = { 0.7f, 0.0f, 0.2f };
    s.m_curl = 0.35f;
    s.m_mood = 0.4f;
    if ( pose.m_sit > 0.0f )
    {
        // Sitting: upright, the hands on the knees, the club leaning against the lead leg.
        b.m_hips = 0.0f, b.m_shoulders = 0.0f, b.m_lean = pose.m_sit > 0.25f ? 4.0f : 12.0f, b.m_stance = 0.75f;
        s.m_lead = { -0.02f, -0.30f, 0.22f };
        s.m_leadDir = { 0.20f, -0.80f, 0.56f };   // the club's head on the ground in front, the grip in the lap
        s.m_trail = { 0.02f, -0.30f, 0.22f };
        s.m_trailF = { 0.0f, -0.4f, 1.0f };
        s.m_trailPalm = { 0.0f, -1.0f, 0.0f };
        s.m_curl = 0.5f;
    }
    return s;
}

/** @return the standing pose of a reaction at a time (or watching the ball fly) */
StandS standPose( ReactionE r, float t, bool watch, float time, const StyleS &style )
{
    StandS s;
    BodyS &b = s.m_body;
    b.m_weight = 0.07f;
    b.m_pelvisY = 0.935f;
    b.m_pelvisZ = -0.01f;
    b.m_hips = 40.0f;
    b.m_shoulders = 18.0f;
    b.m_lean = 6.0f;
    b.m_look = 0.0f;
    b.m_nod = 0.0f;
    b.m_heel = StandHeel;
    b.m_headPitch = 2.0f + std::sin( time * 1.3f ) * 1.5f;
    if ( watch )
    {
        // A hand over the eyes like a visor, the head following the ball out there.
        b.m_shoulders = 30.0f;
        b.m_headYaw = 38.0f;
        b.m_headPitch = 14.0f;
        s.m_trailAt = AnchorE::HEAD;
        s.m_trail = { -0.78f, 0.12f, 0.95f };
        s.m_trailF = { 0.75f, 0.45f, 0.35f };
        s.m_trailPalm = { 0.1f, -0.7f, -0.7f };
        s.m_curl = 0.08f;
        return s;
    }
    // A character's own celebration and "oh well" in place of the shared hop and shrug.
    if ( r == ReactionE::HOP && style.m_celebrate != CelebrateE::HOP ) return pose::celebratePose( style.m_celebrate, t, s );
    if ( r == ReactionE::SHRUG && style.m_ohWell != OhWellE::SHRUG ) return pose::ohWellPose( style.m_ohWell, t, s );
    switch ( r )
    {
    case ReactionE::NOD:
        b.m_headPitch = -10.0f * std::sin( std::min( t, 1.3f ) * 2.0f * Pi / 0.65f ) * ( t < 1.3f ? 1.0f : 0.0f );
        s.m_squash = 0.025f * std::max( 0.0f, -std::sin( std::min( t, 1.3f ) * 2.0f * Pi / 0.65f ) ) * ( t < 1.3f ? 1.0f : 0.0f );
        s.m_mood = 0.6f;
        break;
    case ReactionE::FIST:
    {
        // Two quick pumps of the trail fist, then it stays up a moment.
        const float pump = t < 1.0f ? 0.5f - 0.5f * std::cos( t * 2.0f * Pi / 0.5f ) : 0.6f;
        s.m_trail = { 0.06f, lerpf( -0.30f, -0.04f, pump ), 0.26f };
        s.m_trailF = { 0.3f, 0.8f, 0.4f };
        s.m_trailPalm = { 0.9f, 0, -0.3f };
        s.m_curl = 1.0f;
        b.m_pelvisY -= 0.03f * pump;
        b.m_lean = 10.0f + 6.0f * pump;
        b.m_headPitch = -6.0f * pump;
        s.m_squash = 0.035f * pump;
        s.m_mood = 1.0f;
        break;
    }
    case ReactionE::HOP:
    {
        // Three hops with both arms up, the club held high.
        const float wave = t < 1.86f ? std::sin( t * 2.0f * Pi / 0.62f ) : 0.0f, hop = std::max( 0.0f, wave );
        b.m_hop = 0.10f * hop;
        // Stretched in the air, squashed as the feet land.
        s.m_squash = wave < 0.0f ? -0.09f * wave : -0.04f * hop;
        b.m_heel = 0.0f;
        b.m_lean = 0.0f;
        b.m_hips = 20.0f;
        b.m_shoulders = 10.0f;
        b.m_headPitch = 14.0f;
        s.m_lead = { 0.14f, 0.40f, 0.12f };
        s.m_leadDir = { 0.25f, 0.85f, 0.45f };
        s.m_trail = { -0.14f, 0.40f, 0.12f };
        s.m_trailF = { -0.1f, 1.0f, 0.1f };
        s.m_trailPalm = { 0, 0, 1 };
        s.m_curl = 0.15f;
        s.m_mood = 1.0f;
        break;
    }
    case ReactionE::SHRUG:
    {
        const float k = window( t, 0.1f, 2.2f, 0.35f );
        b.m_shrug = k;
        b.m_headRoll = 12.0f * k;
        s.m_squash = -0.02f * k;
        b.m_hips = 25.0f;
        b.m_shoulders = 8.0f;
        s.m_lead = Vector3Lerp( s.m_lead, { 0.24f, -0.20f, 0.20f }, k );
        s.m_leadDir = Vector3Lerp( s.m_leadDir, { 0.35f, -0.75f, 0.55f }, k );
        s.m_trail = Vector3Lerp( s.m_trail, { -0.26f, -0.17f, 0.20f }, k );
        s.m_trailF = { -0.6f, 0.05f, 0.8f };
        s.m_trailPalm = { 0, 1, 0 };
        s.m_curl = 0.1f;
        s.m_mood = -0.3f;
        break;
    }
    case ReactionE::FOREHEAD:
        s.m_trailAt = AnchorE::HEAD;
        s.m_trail = { -0.66f, -0.60f, 0.86f };
        s.m_trailF = { 0.25f, 1.0f, -0.05f };
        s.m_squash = 0.03f * window( t, 0.0f, 99.0f, 0.4f );
        s.m_trailPalm = { 0.45f, 0.25f, -0.85f };
        s.m_curl = 0.15f;
        b.m_headPitch = 8.0f;
        b.m_headRoll = -10.0f;
        b.m_lean = -2.0f;
        b.m_hips = 25.0f;
        b.m_shoulders = 10.0f;
        s.m_mood = -0.7f;
        break;
    case ReactionE::WAVE:
    {
        // The trail hand up beside the head, waving from side to side; the head tilted, a happy face.
        const float k = window( t, 0.0f, 2.4f, 0.3f ), w = std::sin( t * 2.0f * Pi * 1.6f );
        s.m_trailAt = AnchorE::SHOULDER;
        s.m_trail = Vector3Lerp( s.m_trail, { -0.18f + 0.12f * w, 0.55f, 0.16f }, k );
        s.m_trailF = { 0.15f * w, 1.0f, 0.1f };
        s.m_trailPalm = { 0.0f, 0.0f, 1.0f };
        s.m_curl = 0.05f;
        b.m_headRoll = -8.0f * k + 3.0f * w * k;
        b.m_headPitch = 6.0f * k;
        b.m_hips = 20.0f;
        b.m_shoulders = 6.0f;
        b.m_lean = 0.0f;
        s.m_squash = 0.01f * w * k;
        s.m_mood = 1.0f;
        break;
    }
    case ReactionE::HIGH_FIVE: return pose::highFivePose( t, s );
    case ReactionE::SCRATCH:
        s.m_trailAt = AnchorE::HEAD;
        s.m_trail = { -1.22f, -0.42f + 0.10f * std::sin( t * 22.0f ) * window( t, 0.3f, 1.9f, 0.2f ), -0.12f };
        s.m_trailF = { 0.25f, 1.0f, 0.0f };
        s.m_trailPalm = { 1.0f, 0.0f, 0.1f };
        s.m_curl = 0.45f;
        b.m_headRoll = -10.0f;
        b.m_headPitch = -4.0f;
        b.m_hips = 25.0f;
        b.m_shoulders = 8.0f;
        s.m_mood = -0.3f;
        break;
    default: break;
    }
    return s;
}

using ExprS = Golfer::ExprS;

/** @return set on the shot: the eyes a little narrowed and down on the ball, the brows set, the mouth small */
ExprS focusFace()
{
    ExprS e;
    e.m_open = 0.76f, e.m_browUp = -0.35f, e.m_worry = -0.75f, e.m_smile = 0.1f, e.m_mouthSide = 0.35f, e.m_blush = 0.25f, e.m_lookY = -0.6f;
    return e;
}

/** @return watching the ball fly: wide eyes, brows up, a little "o" */
ExprS hopefulFace()
{
    ExprS e;
    e.m_open = 1.2f, e.m_browUp = 0.95f, e.m_worry = 0.25f, e.m_smile = 0.0f, e.m_mouthOpen = 0.45f, e.m_round = 1.0f, e.m_blush = 0.35f;
    e.m_lookX = 0.35f, e.m_lookY = 0.5f;
    return e;
}

/**
 * @brief The blinks: one in every stretch of 3.7 s, somewhere in it (each figure has its own times), now and then two in
 *        a row; a slow, sleepy one takes longer.
 * @return 0 open .. 1 shut
 */
float blinkNow( float time, const CharacterS &g )
{
    constexpr float Every = 3.7f;
    const unsigned  who = static_cast<unsigned>( std::hash<std::string>{}( g.m_id ) );
    const float     clock = time + static_cast<float>( who % 997u ) * 0.0123f;
    const unsigned  cell = static_cast<unsigned>( clock / Every );
    unsigned        h = ( cell + who ) * 2654435761u;
    h ^= h >> 15, h *= 2246822519u, h ^= h >> 13;
    const float     len = 0.15f + 0.35f * g.m_figure.m_face.m_lids;
    float           t = clock - static_cast<float>( cell ) * Every - 0.2f - 2.6f * static_cast<float>( h & 1023u ) / 1023.0f;
    if ( ( h >> 12 ) % 5u == 0u && t > len + 0.1f ) t -= len + 0.1f;   // twice
    return t > 0.0f && t < len ? std::sin( Pi * t / len ) : 0.0f;
}

/** @return the face of a reaction t seconds in */
ExprS reactionFace( ReactionE r, float t, const StyleS &style )
{
    if ( r == ReactionE::HOP && style.m_celebrate != CelebrateE::HOP ) return pose::celebrateFace( style.m_celebrate, t );
    if ( r == ReactionE::SHRUG && style.m_ohWell != OhWellE::SHRUG ) return pose::ohWellFace( style.m_ohWell, t );
    ExprS e;
    switch ( r )
    {
    case ReactionE::NOD:
        e.m_shape = 0.95f, e.m_smile = 0.85f, e.m_mouthOpen = 0.18f, e.m_blush = 0.5f, e.m_browUp = 0.3f;
        break;
    case ReactionE::FIST:
        e.m_shape = 1.0f, e.m_smile = 1.0f, e.m_mouthOpen = 0.6f, e.m_blush = 0.6f, e.m_browUp = 0.35f, e.m_worry = -0.3f;
        break;
    case ReactionE::HOP:
        e.m_shape = 1.0f, e.m_smile = 1.0f, e.m_mouthOpen = 0.9f, e.m_blush = 0.8f, e.m_browUp = 0.7f;
        break;
    case ReactionE::SHRUG:
        // Sad, but sweet about it.
        e.m_open = 0.95f, e.m_browUp = 0.45f, e.m_worry = 0.95f, e.m_smile = -0.2f, e.m_mouthSide = 0.35f, e.m_blush = 0.35f;
        e.m_lookX = -0.3f, e.m_lookY = 0.15f;
        break;
    case ReactionE::FOREHEAD:
    {
        // Oops: squeezed shut, then a worried look.
        const float k = smooth01( ( t - 1.3f ) / 0.4f );
        e.m_shape = 2.0f * ( 1.0f - k ), e.m_worry = 1.0f, e.m_browUp = 0.3f, e.m_smile = -0.75f, e.m_mouthOpen = 0.35f * ( 1.0f - k );
        e.m_blush = 0.45f, e.m_lookY = -0.4f * k;
        break;
    }
    case ReactionE::WAVE:
        e.m_shape = 1.0f, e.m_smile = 1.0f, e.m_mouthOpen = 0.5f, e.m_blush = 0.6f, e.m_browUp = 0.4f;
        break;
    case ReactionE::HIGH_FIVE: return pose::highFiveFace( t );
    case ReactionE::SCRATCH:
        e.m_browAsym = 0.95f, e.m_worry = 0.1f, e.m_smile = 0.45f, e.m_mouthSide = 0.9f, e.m_lookX = 0.5f, e.m_lookY = 0.6f, e.m_blush = 0.3f;
        break;
    default: break;
    }
    return e;
}

}   // namespace

void Golfer::prefetch( const std::string &assets )
{
    const std::string dir = assets + "/models/quaternius/";
    prefetchAnimations( { dir + "anim_library2.glb", dir + "anim_library.glb" } );
}

bool Golfer::load( const std::string &assets )
{
    // The skeletons and their clips (the bodies' own meshes are not drawn: the figures are built in FigureBody).
    const std::string dir = assets + "/models/quaternius/";
    const char *const bodies[2] = { "Superhero_Male_FullBody.gltf", "Superhero_Female_FullBody.gltf" };
    for ( int b = 0; b < 2; ++b )
    {
        if ( !assetExists( ( dir + bodies[b] ).c_str() ) ) return TraceLog( LOG_WARNING, "GOLFER: no %s%s", dir.c_str(), bodies[b] ), false;
        if ( !m_body[b].load( dir + bodies[b], dir + "anim_library2.glb" ) ) return TraceLog( LOG_WARNING, "GOLFER: cannot load %s", bodies[b] ), false;
        m_body[b].addClips( dir + "anim_library.glb", { "Idle_Loop" } );
        m_body[b].addClips( dir + "anim_library2.glb", { "A_TPose" } );
        m_idle[b] = m_body[b].clip( "Idle_Loop" );
        m_tpose[b] = m_body[b].clip( "A_TPose" );
        if ( m_idle[b] < 0 || m_tpose[b] < 0 ) return false;
    }
    m_shaft = buildShaft();
    for ( int k = 0; k < 4; ++k ) m_heads[k] = buildHead( k );
    m_skinShader = loadFigureShader( FigureSkinVs );
    m_skinShader.locs[SHADER_LOC_BONE_MATRICES] = GetShaderLocation( m_skinShader, "boneMatrices" );
    m_skinShader.locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( m_skinShader, "vertexBoneIds" );
    m_skinShader.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( m_skinShader, "vertexBoneWeights" );
    m_rigidShader = loadFigureShader( FigureRigidVs );
    m_material = LoadMaterialDefault();
    m_ready = m_skinShader.id > 0 && m_rigidShader.id > 0;
    return m_ready;
}

void Golfer::unload()
{
    if ( !m_ready ) return;
    for ( SkinModel &b : m_body ) UnloadModel( b.m_body );
    for ( auto &f : m_figures )
        for ( Mesh *mesh : { &f.second.m_body.m_mesh, &f.second.m_bag, &f.second.m_tee } )
            if ( mesh->vertexCount > 0 ) UnloadMesh( *mesh );
    m_figures.clear();
    m_current = nullptr;
    UnloadMesh( m_shaft );
    for ( Mesh &h : m_heads ) UnloadMesh( h );
    UnloadShader( m_skinShader );
    UnloadShader( m_rigidShader );
    m_material.shader = {};
    UnloadMaterial( m_material );
    m_ready = false;
}

Golfer::FigureCacheS &Golfer::figure( const CharacterS &g )
{
    // Each season's dress is a figure of its own (only winter and autumn change anything).
    const int         season = m_dressSeason == 2 || m_dressSeason == 3 ? m_dressSeason : -1;
    const bool        party = m_dressSeason >= 0 && m_party;                 // the birthday's hats on the terrace ...
    const bool        xmas = m_dressSeason >= 0 && xmasActive() && !party;   // ... Christmas caps wherever the golfers dress for the season
    const std::string key = g.m_id + "#" + std::to_string( g.m_outfit ) + ( season >= 0 ? "#s" + std::to_string( season ) : "" ) + ( xmas ? "#x" : party ? "#p" : "" );
    auto              it = m_figures.find( key );
    if ( it != m_figures.end() && it->second.m_rev == g.m_rev ) return it->second;
    if ( it != m_figures.end() )
    {
        // A custom golfer changed in the editor: its old figure goes, the new one is made.
        for ( Mesh *mesh : { &it->second.m_body.m_mesh, &it->second.m_bag, &it->second.m_tee } )
            if ( mesh->vertexCount > 0 ) UnloadMesh( *mesh );
        if ( m_current == &it->second ) m_current = nullptr;
        m_figures.erase( it );
    }
    FigureCacheS    &c = m_figures[key];
    c.m_rev = g.m_rev;
    c.m_dressed = seasonDressed( g, season );
    if ( xmas ) c.m_dressed = xmasDressed( c.m_dressed );
    if ( party ) c.m_dressed = partyDressed( c.m_dressed );
    const FigureS   &f = c.m_dressed.m_figure;
    const int        which = g.m_female ? 1 : 0;
    const SkinModel &m = m_body[which];

    // The joints' proportions: each bone scaled along itself towards its main child, and across (the child's offset
    // moves with it).
    c.m_scales.assign( m.bones(), MatrixIdentity() );
    auto child = [&]( int b ) -> int
    {
        const std::string n = m.boneName( b );
        const std::string sfx = n.size() > 2 ? n.substr( n.size() - 2 ) : "";
        if ( n == "pelvis" ) return m.bone( "spine_01" );
        if ( n == "spine_01" ) return m.bone( "spine_02" );
        if ( n == "spine_02" ) return m.bone( "spine_03" );
        if ( n == "spine_03" ) return m.bone( "neck_01" );
        if ( n == "neck_01" ) return m.bone( "Head" );
        if ( n.rfind( "clavicle", 0 ) == 0 ) return m.bone( "upperarm" + sfx );
        if ( n.rfind( "upperarm", 0 ) == 0 ) return m.bone( "lowerarm" + sfx );
        if ( n.rfind( "lowerarm", 0 ) == 0 ) return m.bone( "hand" + sfx );
        if ( n.rfind( "thigh", 0 ) == 0 ) return m.bone( "calf" + sfx );
        if ( n.rfind( "calf", 0 ) == 0 ) return m.bone( "foot" + sfx );
        return -1;
    };
    for ( int b = 0; b < m.bones(); ++b )
    {
        const std::string n = m.boneName( b );
        float             len = 1.0f, girth = 1.0f;
        bool              uniform = false;
        if ( n == "pelvis" ) girth = f.m_build;
        else if ( n.rfind( "spine", 0 ) == 0 ) len = f.m_torso, girth = f.m_build;
        else if ( n == "neck_01" ) len = 0.7f, girth = f.m_build;
        else if ( n.rfind( "clavicle", 0 ) == 0 ) len = 0.5f, girth = f.m_build;
        else if ( n.rfind( "upperarm", 0 ) == 0 || n.rfind( "lowerarm", 0 ) == 0 ) len = f.m_arms, girth = f.m_build;
        else if ( n.rfind( "thigh", 0 ) == 0 || n.rfind( "calf", 0 ) == 0 ) len = f.m_legs, girth = f.m_build;
        else if ( n.rfind( "foot", 0 ) == 0 || n.rfind( "ball", 0 ) == 0 ) len = girth = f.m_feet, uniform = true;
        else if ( n.rfind( "hand", 0 ) == 0 || n.find( "index" ) == 0 || n.find( "middle" ) == 0 || n.find( "ring" ) == 0 ||
                  n.find( "pinky" ) == 0 || n.find( "thumb" ) == 0 )
            len = girth = f.m_hands, uniform = true;
        if ( uniform )
        {
            c.m_scales[b] = MatrixScale( len, len, len );
            continue;
        }
        const int k = child( b );
        if ( k < 0 ) continue;
        const Transform &a = m.bindPose( b ), &bk = m.bindPose( k );
        const Vector3    axis = Vector3Normalize( Vector3RotateByQuaternion( bk.translation - a.translation, QuaternionInvert( a.rotation ) ) );
        c.m_scales[b] = axisScale( axis, len, girth );
    }
    // The figure's rest pose (the bind pose in these proportions) and its body, modelled in it.
    c.m_rest.resize( m.bones() );
    for ( int b = 0; b < m.bones(); ++b ) c.m_rest[b] = m.bindPose( b );
    applyProportions( m, c.m_scales, c.m_rest );
    c.m_body = buildFigureBody( m, c.m_rest, c.m_dressed );
    c.m_bag = buildGolfBag( f.m_bag, f.m_bag2, f.m_towel );
    c.m_tee = buildTeePeg( f.m_towel );
    TraceLog( LOG_INFO, "GOLFER: %s (outfit %d) built: %d triangles, head radius %.3f", g.m_name.c_str(), g.m_outfit, c.m_body.m_triangles,
              c.m_body.m_head.m_radii.y );
    return c;
}

void Golfer::solve( const SwingPoseS &pose, const CharacterS &g, const ExtrasS &ex, Vector3 ball, float club )
{
    const SkinModel &m = m_body[m_which];
    const FigureS   &fig = g.m_figure;
    const FigureCacheS &fc = *m_current;
    std::vector<Transform> &P = m_posed;
    static thread_local std::vector<Transform> P0, idle;

    // The base: the symmetric T-pose with the idle clip's breathing mixed in; a copy in the base proportions.
    m.sample( m_tpose[m_which], 0.0f, P );
    m.sample( m_idle[m_which], ex.m_time, idle );
    SkinModel::mix( P, idle, 0.45f );
    P0 = P;
    applyProportions( m, fc.m_scales, P );

    // The key pose for this moment.
    const bool putt = pose.m_putt, chip = pose.m_chip && !putt;
    KeyS       k;
    if ( putt )
    {
        // A pendulum from the shoulders: back, through, a held follow-through.
        const float p = clampf( pose.m_phase, 0.0f, 3.0f ), top = clampf( pose.m_top, 0.15f, 1.0f );
        float       th;
        if ( p < 1.0f ) th = -0.42f * top * smooth01( p );
        else if ( p < 2.0f ) th = -0.42f * top * ( 1.0f - smooth01( p - 1.0f ) );
        else th = 0.5f * top * smooth01( std::min( ( p - 2.0f ) * 1.6f, 1.0f ) );
        k = PuttAddress;
        const Vector3 pivot = { 0.0f, 1.30f, 0.20f };
        const Vector3 d0 = Vector3Normalize( ball - k.m_hands );
        const Vector3 axis = Vector3Normalize( Vector3CrossProduct( { 1, 0, 0 }, pivot - k.m_hands ) );
        const Quaternion q = QuaternionFromAxisAngle( axis, -th );
        k.m_hands = pivot + Vector3RotateByQuaternion( k.m_hands - pivot, q );
        k.m_dir = Vector3RotateByQuaternion( d0, q );
        k.m_shoulders = th * RadToDeg * 0.25f;
        // The head stays down until the ball is well on its way, then turns to follow it.
        k.m_look = 1.0f - smooth01( clampf( ( p - 2.35f ) / 0.5f, 0.0f, 1.0f ) ) * 0.6f;
    }
    else
    {
        const StyleS &st = g.m_style;
        const float   top = clampf( pose.m_top * std::min( st.m_backswing, 1.0f ), 0.25f, chip ? 0.6f : 1.0f );
        const float   p = clampf( pose.m_phase, 0.0f, 3.0f );
        if ( p <= 1.0f )
        {
            // A slow, wide takeaway that eases into the top.
            const float e = lerpf( p, 1.0f - ( 1.0f - p ) * ( 1.0f - p ), 0.55f );
            k = sampleSwing( e * top, ball );
        }
        else if ( p <= 2.0f )
        {
            // The downswing gathers speed: slow out of the top, fastest at the ball.
            const float t = std::pow( p - 1.0f, 1.5f );
            k = mixKeys( sampleSwing( 1.0f + t, ball ), sampleSwing( top, ball ), 1.0f - smooth01( t / 0.45f ) );
        }
        else
        {
            // The release slows into the finish (a chip stops early and low).
            const float t = p - 2.0f, e = 1.0f - ( 1.0f - t ) * ( 1.0f - t );
            k = sampleSwing( 2.0f + e * ( chip ? 0.42f : std::min( st.m_finish, 1.0f ) ), ball );
            // A character's high finish: the hands a little higher still.
            if ( !chip && st.m_finish > 1.0f ) k.m_hands.y += ( st.m_finish - 1.0f ) * 0.9f * e;
        }
        // A character's long backswing: more shoulder turn and the hands higher at the top.
        if ( !chip && st.m_backswing > 1.0f )
        {
            const float w = ( st.m_backswing - 1.0f ) * pose.m_top * ( p <= 1.0f ? smooth01( p ) : p <= 2.0f ? 1.0f - smooth01( ( p - 1.0f ) / 0.35f ) : 0.0f );
            k.m_shoulders -= 110.0f * w, k.m_hands.y += 0.6f * w, k.m_hands.x -= 0.4f * w;
        }
        if ( chip )
        {
            k.m_shoulders *= 0.65f, k.m_hips *= 0.45f, k.m_weight = 0.02f + k.m_weight * 0.3f, k.m_heel *= 0.25f;
            k.m_look = std::max( k.m_look, 0.6f );
        }
        // The settle at the top: the shoulders coil a little more, the hips already start towards the target; it
        // fades as the downswing leaves the top.
        const float settle = ex.m_settle * ( p <= 1.0f ? 1.0f : 1.0f - smooth01( std::pow( p - 1.0f, 1.5f ) / 0.45f ) ) * ( p > 2.0f ? 0.0f : 1.0f );
        k.m_shoulders -= 5.0f * settle * top;
        k.m_hips -= 1.0f * settle * top;
        k.m_weight += 0.018f * settle;
        k.m_hands.y += 0.012f * settle * top;
    }
    // The waggle at address: the club head swings a little back and through about the hands.
    if ( std::fabs( ex.m_waggle ) > 0.001f )
    {
        const Vector3 d = Vector3Length( k.m_dir ) > 0.1f ? k.m_dir : Vector3Normalize( ball - k.m_hands );
        k.m_dir = Vector3RotateByQuaternion( d, QuaternionFromAxisAngle( { 0, 1, 0 }, -0.30f * ex.m_waggle ) );
        k.m_hands.x -= 0.025f * ex.m_waggle;
    }

    // The torso of the swing, and of a standing pose (watching, reacting) blended over it.
    BodyS sw;
    sw.m_weight = k.m_weight;
    sw.m_pelvisY = putt ? 0.89f : lerpf( 0.93f, 0.86f, k.m_lean );
    sw.m_pelvisZ = lerpf( -0.02f, -0.10f, k.m_lean );
    sw.m_hips = k.m_hips;
    sw.m_shoulders = k.m_shoulders;
    sw.m_lean = ( putt ? 34.0f : lerpf( 32.0f, 28.0f, clampf( ( pose.m_clubLength - 0.7f ) / 0.22f, 0.0f, 1.0f ) ) ) * k.m_lean;
    sw.m_tilt = k.m_tilt;
    sw.m_look = k.m_look;
    sw.m_nod = 8.0f;
    sw.m_heel = k.m_heel;
    // At address the chin is up a little and cocked away from the target (the face shows to the cameras behind the
    // ball); the look at the target turns the face down the line, tilted so it stays in view, the eyes doing the rest.
    const float addr = 1.0f - smooth01( clampf( pose.m_phase, 0.0f, 3.0f ) / 0.35f );
    sw.m_headYaw = ( putt ? -16.0f : -26.0f ) * addr * ( 1.0f - ex.m_lookTarget ) + 40.0f * ex.m_lookTarget;
    sw.m_headPitch = ( putt ? 9.0f : 12.0f ) * addr + 10.0f * ex.m_lookTarget;
    sw.m_headRoll = -14.0f * ex.m_lookTarget;
    // A habit at address: the head, the shoulders, the heels.
    const float        standW = pose.m_carry ? 1.0f : clampf( std::max( ex.m_watch, ex.m_react ), 0.0f, 1.0f );
    const pose::HabitS hab = ex.m_habitW > 0.0f ? pose::habitPose( g.m_style.m_habit, ex.m_habitTime ) : pose::HabitS{};
    const float        habW = ex.m_habitW * ( 1.0f - standW ), habHand = hab.m_hand * habW;
    sw.m_headYaw += hab.m_yaw * habW, sw.m_headPitch += hab.m_pitch * habW, sw.m_headRoll += hab.m_roll * habW;
    sw.m_shrug += hab.m_shrug * habW, sw.m_bounce = hab.m_bounce * habW, sw.m_pelvisY -= hab.m_dip * habW;
    // Standing: watching the ball, then the reaction taking over.
    const bool   onCarry = pose.m_carry && pose.m_carryReact && !pose.m_fish.m_on;   // a team's partner: the reaction over the carrying pose
    const float  mixR = onCarry ? ex.m_react : pose.m_carry ? 1.0f : standW > 0.0f ? clampf( ex.m_react / standW, 0.0f, 1.0f ) : 0.0f;
    const StandS sWatch = onCarry ? carryPose( pose, ex.m_time ) : standPose( ReactionE::NONE, 0.0f, true, ex.m_time, g.m_style );
    const FishPoseS &fp = pose.m_fish;
    StandS       sReact = fp.m_on ? pose::fishPose( fp, ex.m_time ) : pose.m_carry && !onCarry ? carryPose( pose, ex.m_time ) : standPose( ex.m_reaction, ex.m_reactTime, false, ex.m_time, g.m_style );
    if ( onCarry )
    {
        // The feet stay where they are: the same stance, both heels down (unless the reaction lifts them itself).
        sReact.m_body.m_stance = sWatch.m_body.m_stance;
        if ( sReact.m_body.m_heel == StandHeel ) sReact.m_body.m_heel = 0.0f;
        sReact.m_body.m_weight *= 0.3f;
    }
    BodyS        body = standW > 0.0f ? mixBody( sw, mixBody( sWatch.m_body, sReact.m_body, mixR ), standW ) : sw;
    const bool seat = fp.m_on ? fp.m_edge : pose.m_sit > 0.25f;   // on something, the legs hanging; else on the ground
    if ( pose.m_carry && pose.m_sit > 0.0f )
    {
        // Sitting: the pelvis on the seat and back over it (its height over the feet's ground, in these proportions).
        body.m_pelvisY = FootHeight + ( pose.m_sit + 0.07f - FootHeight * fig.m_feet ) / std::max( fig.m_legs, 0.3f );
        body.m_pelvisZ = seat ? -0.45f : -0.42f;
        if ( fp.m_on ) body.m_pelvisY = lerpf( 0.935f, body.m_pelvisY, fp.m_down ), body.m_pelvisZ *= smooth01( fp.m_down );
    }
    if ( pose.m_carry ) body.m_headYaw += pose.m_headYaw, body.m_headPitch += pose.m_headPitch;
    m_squash = pose.m_carry && !onCarry ? 0.0f : sReact.m_squash * ex.m_react + hab.m_squash * habW;
    m_spin = body.m_spin;

    poseTorso( m, P0, sw, 1.0f, 1.0f );
    poseTorso( m, P, body, fig.m_legs, fig.m_feet );

    // Legs: the ankles on the ground, the stance wider for the long clubs; the right heel comes up in the finish.
    const float stance = ( putt ? 0.15f : lerpf( 0.17f, 0.24f, clampf( ( pose.m_clubLength - 0.88f ) / 0.24f, 0.0f, 1.0f ) ) ) * ( 0.85f + 0.15f * fig.m_build );
    for ( int s = 0; s < 2; ++s )
    {
        const std::string sfx = s == 0 ? "_l" : "_r";
        const float       sign = s == 0 ? 1.0f : -1.0f;
        const int thigh = m.bone( "thigh" + sfx ), calf = m.bone( "calf" + sfx ), foot = m.bone( "foot" + sfx ), toe = m.bone( "ball" + sfx );
        const float heel = s == 1 ? body.m_heel : 0.0f;
        const float up = std::max( { heel, s == 0 ? body.m_heelL : 0.0f, body.m_bounce } );   // the heel off the ground
        const float kick = s == 1 ? body.m_kick : 0.0f;
        const float ground = ( s == 0 ? pose.m_groundL : pose.m_groundR ) + body.m_hop * 0.92f;
        // The cosy walk: each foot forward and back with the stride, lifted as it swings forward; sitting: in front.
        float walkZ = 0.0f, walkY = 0.0f;
        if ( pose.m_carry )
        {
            const float ph = pose.m_stride + ( s == 0 ? 0.0f : Pi ), w = clampf( pose.m_walk, 0.0f, 1.0f );
            walkZ = 0.26f * w * std::cos( ph ) * fig.m_legs + 0.04f;
            walkY = 0.10f * w * std::max( 0.0f, -std::sin( ph ) ) * fig.m_legs;
            if ( pose.m_sit > 0.0f && seat )
            {
                // On a bench: the thighs along the seat, the calves hanging from its edge (a small figure's feet dangle).
                walkZ = 0.02f;
                walkY = std::max( 0.0f, pose.m_sit + 0.07f - ( 0.935f - FootHeight ) * fig.m_legs * 0.52f - FootHeight * fig.m_feet );
                if ( fp.m_on ) walkZ += 0.05f * fp.m_down * std::sin( ex.m_time * 1.6f + ( s == 0 ? 0.0f : 2.4f ) ), walkY *= fp.m_down;   // the legs swing a little over the water
            }
            else if ( fp.m_on )
                walkZ = lerpf( 0.04f, 0.17f * fig.m_legs, fp.m_down ), walkY = 0.0f;   // on the bank: the feet drawn up, the knees high
            else if ( pose.m_sit > 0.0f )
                walkZ = 0.45f * fig.m_legs, walkY = 0.0f;   // on the ground: the legs out in front
        }
        const Vector3 target = { sign * stance * body.m_stance + body.m_feetSide + heel * 0.12f * fig.m_legs,
                                 FootHeight * fig.m_feet + ground + up * 0.075f * fig.m_feet + kick * 0.07f * fig.m_legs + walkY,
                                 -0.05f + heel * 0.02f + kick * 0.30f * fig.m_legs + walkZ };
        const Vector3 knee = pose.m_carry && pose.m_sit > 0.0f ? Vector3{ sign * ( fp.m_on ? 0.35f : 0.15f ), seat ? 0.0f : 0.8f, 1.0f }
                                                                 : Vector3{ sign * 0.04f + heel * 0.5f, 0.0f, 1.0f };
        m.reach( P, thigh, calf, foot, target, knee );
        const float   yaw = sign * ( s == 0 ? 18.0f : 8.0f ) * DegToRad * ( pose.m_carry ? 0.4f : 1.0f ) + heel * 0.6f;
        const float   point = body.m_hop > 0.01f ? 0.4f : 0.0f;   // toes down in the air
        const Vector3 along = Vector3Normalize( { std::sin( yaw ) * 0.896f, -0.445f - up * 0.75f - point + kick * 0.55f, std::cos( yaw ) * 0.896f } );
        const Vector3 now = Vector3Normalize( P[toe].translation - P[foot].translation );
        m.turn( P, foot, QuaternionFromVector3ToVector3( now, along ), P[foot].translation );
    }

    // Arms. The lead hand's target relative to the shoulder (the key's offset from the base body's shoulder, scaled to
    // these arms), kept within reach; the trail hand below it on the grip, also within reach (else both move).
    const int upL = m.bone( "upperarm_l" ), loL = m.bone( "lowerarm_l" ), hL = m.bone( "hand_l" );
    const int upR = m.bone( "upperarm_r" ), loR = m.bone( "lowerarm_r" ), hR = m.bone( "hand_r" );
    const float armL = Vector3Distance( P[upL].translation, P[loL].translation ) + Vector3Distance( P[loL].translation, P[hL].translation );
    const float armR = Vector3Distance( P[upR].translation, P[loR].translation ) + Vector3Distance( P[loR].translation, P[hR].translation );
    const float grip = 0.08f * fig.m_hands;
    const float p = clampf( pose.m_phase, 0.0f, 3.0f );
    const float atBall = putt || pose.m_carry ? 0.0f
                              : clampf( std::max( 1.0f - p / 0.12f, 1.0f - std::fabs( p - 2.0f ) / 0.12f ), 0.0f, 1.0f ) * ( 1.0f - std::fabs( ex.m_waggle ) );
    // The keys were made for longer arms than the base body's (0.49 m to the wrist): they are scaled to these, taken
    // from the shoulders' middle. Both hands sit on the grip either side of its middle; if one cannot reach, the grip
    // moves towards the shoulders until both can.
    const Vector3 mid = ( P[upL].translation + P[upR].translation ) * 0.5f, mid0 = ( P0[upL].translation + P0[upR].translation ) * 0.5f;
    const float   reach = ( armL + armR ) * 0.5f / KeyArm;
    Vector3       lead = mid + ( k.m_hands - mid0 ) * reach;
    Vector3       dir = Vector3Length( k.m_dir ) > 0.1f ? k.m_dir : Vector3Normalize( ball - lead );
    // The standing pose's hands in the body's frame.
    const Quaternion bodyQ = QuaternionFromAxisAngle( { 0, 1, 0 }, ( body.m_hips + body.m_shoulders ) * 0.5f * DegToRad );
    const Vector3    bx = Vector3RotateByQuaternion( { 1, 0, 0 }, bodyQ ), by = { 0, 1, 0 }, bz = Vector3RotateByQuaternion( { 0, 0, 1 }, bodyQ );
    auto inBody = [&]( Vector3 v ) { return bx * v.x + by * v.y + bz * v.z; };
    if ( standW > 0.0f )
    {
        const Vector3 sl = Vector3Lerp( sWatch.m_lead, sReact.m_lead, mixR ), sd = Vector3Lerp( sWatch.m_leadDir, sReact.m_leadDir, mixR );
        lead = Vector3Lerp( lead, P[upL].translation + inBody( sl ) * fig.m_arms, standW );
        dir = Vector3Normalize( Vector3Lerp( dir, Vector3Normalize( inBody( sd ) ), standW ) );
    }
    const float onGrip = 1.0f - standW;
    Vector3     gm = lead + dir * ( grip * 0.5f * onGrip );
    for ( int it = 0; it < 4; ++it )
    {
        lead = gm - dir * ( grip * 0.5f * onGrip );
        if ( putt && !pose.m_carry ) dir = Vector3Normalize( Vector3Lerp( dir, Vector3Normalize( ball - lead ), 0.8f ) );
        else if ( atBall > 0.0f ) dir = Vector3Normalize( Vector3Lerp( dir, Vector3Normalize( ball - lead ), atBall ) );
        const Vector3 trail = gm + dir * ( grip * 0.5f * onGrip );
        float over = Vector3Distance( lead, P[upL].translation ) - armL * 0.985f;
        if ( onGrip > 0.5f ) over = std::max( over, Vector3Distance( trail, P[upR].translation ) - armR * 0.985f );
        if ( over <= 0.0f ) break;
        const Vector3 to = ( onGrip > 0.5f ? mid : P[upL].translation ) - gm;
        gm = gm + Vector3Normalize( to ) * std::min( over * 1.05f, Vector3Length( to ) * 0.5f );
    }
    // The round body the arms keep clear of: the head with its hair, the tummy, the chest (ellipsoids on their bones).
    const FigureBodyS &fb = fc.m_body;
    struct ObstacleS
    {
        Vector3    m_c;   ///< middle (posed)
        Quaternion m_q;   ///< its turn from the rest pose
        Vector3    m_r;   ///< semi-axes (rest frame)
    };
    auto obstacle = [&]( int bone, Vector3 at, Vector3 r )
    {
        const Quaternion q = QuaternionMultiply( P[bone].rotation, QuaternionInvert( fc.m_rest[bone].rotation ) );
        return ObstacleS{ P[bone].translation + Vector3RotateByQuaternion( at - fc.m_rest[bone].translation, q ), q, r };
    };
    const HeadBallS &hb = fb.m_head;
    const ObstacleS  obs[3] = { obstacle( m.head(), hb.m_centre, hb.m_radii * hb.m_hair ),
                                obstacle( m.bone( "spine_01" ), { 0.0f, fb.m_bellyY, fb.m_bellyZ }, { fb.m_bellyX, fb.m_bellyH, fb.m_belly } ),
                                obstacle( m.bone( "spine_03" ), { 0.0f, fb.m_chestY, fb.m_bellyZ }, { fb.m_chestX, fb.m_chestH, fb.m_chest } ) };
    // How far a point must move to be clear of them (zero if it is).
    auto clear = [&]( Vector3 pt, float pad, bool head )
    {
        Vector3 best = { 0, 0, 0 };
        for ( int i = head ? 0 : 1; i < 3; ++i )
        {
            const ObstacleS &o = obs[i];
            const Vector3    r = o.m_r + Vector3{ pad, pad, pad };
            const Vector3    l = Vector3RotateByQuaternion( pt - o.m_c, QuaternionInvert( o.m_q ) );
            const Vector3    u = { l.x / r.x, l.y / r.y, l.z / r.z };
            const float      d = Vector3Length( u );
            if ( d >= 1.0f || d < 1e-4f ) continue;
            const Vector3 onSurface = { u.x / d * r.x, u.y / d * r.y, u.z / d * r.z };
            const Vector3 push = Vector3RotateByQuaternion( onSurface - l, o.m_q );
            if ( Vector3Length( push ) > Vector3Length( best ) ) best = push;
        }
        return best;
    };
    // The free hand by the head (watching, the forehead, a scratch): the head's ball and its frame.
    Vector3 headC{}, headUp{ 0, 1, 0 }, headF{ 0, 0, 1 }, headX{ 1, 0, 0 };
    {
        const Quaternion turn = obs[0].m_q;
        headUp = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
        headF = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
        headX = Vector3RotateByQuaternion( { 1, 0, 0 }, turn );
        headC = obs[0].m_c;
    }
    const float headR = hb.m_radii.y;
    auto free = [&]( AnchorE where, Vector3 off, Vector3 fw, Vector3 pw, Vector3 &at, Vector3 &f, Vector3 &palm )
    {
        f = inBody( fw ), palm = inBody( pw );
        switch ( where )
        {
        case AnchorE::HEAD:
        {
            auto inHead = [&]( Vector3 v ) { return headX * v.x + headUp * v.y + headF * v.z; };
            at = headC + inHead( off ) * headR;
            f = inHead( fw );
            palm = inHead( pw );
            break;
        }
        case AnchorE::BELLY: at = obs[1].m_c + bz * fb.m_belly + inBody( off ); break;
        case AnchorE::CHEST: at = obs[2].m_c + bz * fb.m_chest + inBody( off ); break;
        case AnchorE::CLUB: at = lead + dir * off.x + inBody( { 0.0f, off.y, off.z } ); break;
        default: at = P[upR].translation + inBody( off ) * fig.m_arms; break;
        }
    };
    auto freeS = [&]( const StandS &st, Vector3 &at, Vector3 &f, Vector3 &palm ) { free( st.m_trailAt, st.m_trail, st.m_trailF, st.m_trailPalm, at, f, palm ); };
    Vector3 freeAt, freeF, freePalm, rAt, rF, rPalm;
    freeS( sWatch, freeAt, freeF, freePalm );
    freeS( sReact, rAt, rF, rPalm );
    freeAt = Vector3Lerp( freeAt, rAt, mixR );
    freeF = Vector3Normalize( Vector3Lerp( Vector3Normalize( freeF ), Vector3Normalize( rF ), mixR ) );
    freePalm = Vector3Lerp( Vector3Normalize( freePalm ), Vector3Normalize( rPalm ), mixR );
    float curl = lerpf( sWatch.m_curl, sReact.m_curl, mixR );
    bool  trailOnHead = standW > 0.5f && ( mixR > 0.5f ? sReact.m_trailAt == AnchorE::HEAD : sWatch.m_trailAt == AnchorE::HEAD );
    // The trail hand's weight off the grip: standing, or a habit at address.
    float freeW = standW;
    if ( habHand > standW )
    {
        free( hab.m_trailAt, hab.m_trail, hab.m_trailF, hab.m_trailPalm, freeAt, freeF, freePalm );
        freeF = Vector3Normalize( freeF ), freePalm = Vector3Normalize( freePalm );
        curl = hab.m_curl, freeW = habHand, trailOnHead = hab.m_trailAt == AnchorE::HEAD && habHand > 0.5f;
    }

    if ( pose.m_handW > 0.0f )
    {
        // The palm to a place of its own (a high five): the wrist that puts it there, the fingers up, the palm forward.
        const float   w = clampf( pose.m_handW, 0.0f, 1.0f );
        const Vector3 wrist = pose.m_handAt - Vector3{ 0.0f, PalmAlong * fig.m_hands, PalmOut * fig.m_hands };
        freeAt = Vector3Lerp( freeAt, wrist, w );
        freeF = Vector3Normalize( Vector3Lerp( freeF, { 0.0f, 1.0f, 0.0f }, w ) );
        freePalm = Vector3Lerp( Vector3Normalize( freePalm ), { 0.0f, 0.0f, 1.0f }, w );
        curl = lerpf( curl, 0.04f, w );
        if ( w > 0.5f ) trailOnHead = false;
    }

    // Fishing: the trail hand on the rod's butt or at the reel; the catch lies across both open hands before the chest.
    const bool rod = fp.m_on && fp.m_show < 0.5f && fp.m_take > 0.5f;
    if ( fp.m_on && fp.m_take < 1.0f )
    {
        // sitting down, getting up: the arms hang, then take the rod out of its fork
        const float w = 1.0f - smooth01( fp.m_take );
        gm = Vector3Lerp( gm, P[upL].translation + inBody( { 0.17f, -0.62f, 0.12f } ) * fig.m_arms, w );
        freeAt = Vector3Lerp( lead + dir * pose::RodTrail, P[upR].translation + inBody( { -0.17f, -0.62f, 0.12f } ) * fig.m_arms, w );
    }
    if ( fp.m_on && fp.m_show > 0.0f )
    {
        const float   half = clampf( fp.m_span * 0.24f, 0.045f, 0.15f );
        Vector3       c = obs[2].m_c + bz * ( fb.m_chest + lerpf( 0.10f, 0.20f, fp.m_give ) ) + by * lerpf( -0.03f, -0.10f, fp.m_give );
        // a tall one lower, so the chin stays over its back (not below the lap)
        c.y = std::max( std::min( c.y, obs[0].m_c.y - obs[0].m_r.y * 0.92f - fp.m_tall ), std::min( c.y, P[m.bone( "pelvis" )].translation.y + 0.16f ) );
        const float   w = smooth01( fp.m_show );
        gm = Vector3Lerp( gm, c + bx * half, w );
        freeAt = Vector3Lerp( lead + dir * pose::RodTrail, c - bx * half, w );
    }

    // Reach, look for the arms in the body, move the hands (or the elbows) out, again.
    Vector3       bendL = Vector3Lerp( { 0.45f, -0.8f, -0.25f }, { 0.4f, -1.0f, -0.2f }, standW );
    Vector3       bendR = Vector3Lerp( { -0.45f, -0.8f, -0.25f }, { -0.5f, -1.0f, -0.3f }, standW );
    Vector3       freeShift = { 0, 0, 0 }, face = { 1, 0, 0 };
    const Vector3 dir0 = dir;
    const int     midL = m.bone( "middle_01_l" ), midR = m.bone( "middle_01_r" );
    for ( int pass = 0; pass < 6; ++pass )
    {
        lead = gm - dir0 * ( grip * 0.5f * onGrip );
        m.reach( P, upL, loL, hL, lead, bendL );
        lead = P[hL].translation;
        dir = dir0;
        if ( putt && !pose.m_carry ) dir = Vector3Normalize( Vector3Lerp( dir, Vector3Normalize( ball - lead ), 0.8f ) );
        else if ( atBall > 0.0f ) dir = Vector3Normalize( Vector3Lerp( dir, Vector3Normalize( ball - lead ), atBall ) );
        // The club face looks where the shoulders do; the palms face each other across the grip.
        const float sh = ( body.m_shoulders * 0.9f + ( standW > 0.0f ? body.m_hips * 0.5f * standW : 0.0f ) ) * DegToRad;
        face = orthogonal( { std::cos( sh ), 0.0f, -std::sin( sh ) }, dir, orthogonal( { 0, 0, 1 }, dir, { 1, 0, 0 } ) );
        const Vector3 trailAt = lead + dir * grip - face * 0.012f;
        // (the rod's butt; at the reel the hand turns the crank beside it)
        if ( rod )
            freeAt = lead + dir * lerpf( pose::RodTrail, 0.05f, fp.m_reel ) +
                     ( face * -0.045f + ( dir * std::cos( fp.m_crank ) + Vector3CrossProduct( face, dir ) * std::sin( fp.m_crank ) ) * 0.035f ) * fp.m_reel;
        const Vector3 trail = freeW > 0.0f ? Vector3Lerp( trailAt, freeAt + freeShift * ( 1.0f - clampf( pose.m_handW, 0.0f, 1.0f ) ), freeW ) : trailAt;
        m.reach( P, upR, loR, hR, trail, bendR );
        if ( pass == 5 ) break;
        // The forearm, the wrist and the mitten clear (the hands move); the elbow clear (it bends out).
        auto pushes = [&]( int lo, int hand, int fingers, bool head, Vector3 &hand3, Vector3 &elbow )
        {
            const Vector3 e = P[lo].translation, w = P[hand].translation;
            const Vector3 mitt = w + Vector3Normalize( P[fingers].translation - w ) * ( 0.06f * fig.m_hands );
            hand3 = clear( ( e + w ) * 0.5f, fb.m_arm, head );
            for ( Vector3 q : { clear( w, fb.m_arm * 0.8f, head ), clear( mitt, 0.04f * fig.m_hands, head ) } )
                if ( Vector3Length( q ) > Vector3Length( hand3 ) ) hand3 = q;
            elbow = clear( e, fb.m_arm, true );
        };
        Vector3 hl, el, hr, er;
        pushes( loL, hL, midL, true, hl, el );
        pushes( loR, hR, midR, !trailOnHead, hr, er );
        bool moved = false;
        if ( Vector3Length( el ) > 0.003f ) bendL = Vector3Normalize( Vector3Normalize( bendL ) + Vector3Normalize( el ) ), moved = true;
        if ( Vector3Length( er ) > 0.003f ) bendR = Vector3Normalize( Vector3Normalize( bendR ) + Vector3Normalize( er ) ), moved = true;
        if ( rod )
        {
            const Vector3 push = Vector3Length( hl ) > Vector3Length( hr ) ? hl : hr;   // the rod goes with both hands
            if ( Vector3Length( push ) > 0.003f ) gm = gm + push * 1.15f, moved = true;
        }
        else if ( onGrip > 0.5f )
        {
            const Vector3 push = Vector3Length( hl ) > Vector3Length( hr ) || freeW > 0.5f ? hl : hr;
            if ( Vector3Length( push ) > 0.003f ) gm = gm + push * 1.15f, moved = true;
            if ( freeW > 0.5f && Vector3Length( hr ) > 0.003f ) freeShift = freeShift + hr * 1.15f, moved = true;
        }
        else
        {
            if ( Vector3Length( hl ) > 0.003f ) gm = gm + hl * 1.15f, moved = true;
            if ( Vector3Length( hr ) > 0.003f ) freeShift = freeShift + hr * 1.15f, moved = true;
        }
        if ( !moved ) break;
    }
    // Hands: the lead round the grip; the trail round it too, or as the standing pose has it.
    if ( fp.m_on && !rod && fp.m_show < 0.5f )
    {
        setHand( m, P, true, by * -1.0f + bz * 0.25f, bx * -1.0f, 0.4f, 0.2f );
        setHand( m, P, false, by * -1.0f + bz * 0.25f, bx, 0.4f, 0.2f );
    }
    else if ( fp.m_on && !rod )
    {
        // The catch lies on both palms, the fingers a little up round it (flat when it slips off).
        const float curlUp = lerpf( 0.42f, 0.10f, fp.m_give );
        setHand( m, P, true, bz * 0.9f - bx * 0.35f + by * 0.15f, by, curlUp, 0.2f );
        setHand( m, P, false, bz * 0.9f + bx * 0.35f + by * 0.15f, by, curlUp, 0.2f );
    }
    else
    {
        setHand( m, P, true, dir * 0.85f + face * 0.2f, face * -1.0f, 1.0f, 1.0f );
        if ( freeW < 0.5f || rod ) setHand( m, P, false, dir * 0.85f - face * 0.2f, face, 1.0f, 1.0f );
        else setHand( m, P, false, freeF, freePalm, curl, curl > 0.7f ? 1.0f : 0.3f );
    }

    // The club from the lead hand.
    {
        Vector3 f, palm;
        handFrame( m, P, hL, true, f, palm );
        const Vector3 X = orthogonal( palm * -1.0f, dir, face );
        const Vector3 Y = dir * -1.0f;
        const Vector3 Z = Vector3CrossProduct( X, Y );
        const float   hs = fig.m_hands;
        const Vector3 butt = P[hL].translation + palm * ( 0.022f * hs ) + f * ( 0.03f * hs ) - dir * 0.07f;
        Matrix        c = MatrixIdentity();
        c.m0 = X.x, c.m1 = X.y, c.m2 = X.z;
        c.m4 = Y.x, c.m5 = Y.y, c.m6 = Y.z;
        c.m8 = Z.x, c.m9 = Z.y, c.m10 = Z.z;
        c.m12 = butt.x, c.m13 = butt.y, c.m14 = butt.z;
        m_clubAt = c;
        m_clubLen = club > 0.0f ? club : Vector3Distance( butt, ball );
        m_head = butt + dir * m_clubLen;
        for ( int s = 0; s < 2; ++s )
        {
            Vector3 hf, hp;
            handFrame( m, P, s == 0 ? hL : hR, s == 0, hf, hp );
            m_palm[s] = P[s == 0 ? hL : hR].translation + hp * ( 0.035f * hs ) + hf * ( 0.06f * hs );
        }
        m_noClub = fp.m_on;
    }
    m.skin( P, fc.m_rest, m_bones );
}

Vector3 Golfer::ballOffset( float lie, bool putt )
{
    const Vector3 h = putt ? PuttHand : AddressHand;
    const float   a = clampf( lie, 40.0f, 80.0f ) * DegToRad;
    const float   flat = ( h.y - BallLift ) / std::tan( a );
    const float   side = putt ? 0.0f : clampf( ( 63.0f - lie ) * 0.018f, 0.0f, 0.11f );   // forward in the stance for the long clubs
    return { h.x + side - 0.02f, BallLift, h.z + flat };
}

float Golfer::drawnLength( float lie, bool putt )
{
    const Vector3 h = putt ? PuttHand : AddressHand;
    return ( h.y - BallLift ) / std::sin( clampf( lie, 40.0f, 80.0f ) * DegToRad ) + 0.07f;
}

Vector3 Golfer::addressBall( float lie, bool putt, const CharacterS &g )
{
    if ( !m_ready ) return ballOffset( lie, putt );
    m_which = g.m_female ? 1 : 0;
    FigureCacheS &fc = figure( g );
    m_current = &fc;
    const int key = static_cast<int>( std::lround( lie * 10.0f ) ) * 2 + ( putt ? 1 : 0 );
    auto      it = fc.m_address.find( key );
    if ( it != fc.m_address.end() ) return it->second.first;
    SwingPoseS pose;
    pose.m_putt = putt;
    pose.m_clubLie = lie;
    pose.m_clubLength = putt ? 0.86f : clampf( 0.86f + ( 63.0f - lie ) * 0.03f, 0.86f, 1.12f );
    const ExtrasS ex;
    // The ball below the lead hand, down the lie; solved again with it, as the hand settles onto it.
    Vector3 ball = ballOffset( lie, putt );
    const float a = clampf( lie, 40.0f, 80.0f ) * DegToRad;
    const float side = putt ? 0.0f : clampf( ( 63.0f - lie ) * 0.018f, 0.0f, 0.11f );
    for ( int i = 0; i < 3; ++i )
    {
        solve( pose, g, ex, ball, -1.0f );
        const Vector3 h = m_posed[m_body[m_which].bone( "hand_l" )].translation;
        ball = { h.x + side - 0.02f, BallLift, h.z + ( h.y - BallLift ) / std::tan( a ) };
    }
    solve( pose, g, ex, ball, -1.0f );
    fc.m_address[key] = { ball, m_clubLen };
    {
        const SkinModel &m = m_body[m_which];
        auto at = [&]( const char *n ) { return m_posed[m.bone( n )].translation; };
        const Vector3 sl = at( "upperarm_l" ), el = at( "lowerarm_l" ), hl = at( "hand_l" ), sr = at( "upperarm_r" ), hr = at( "hand_r" ), hd = at( "Head" ), pv = at( "pelvis" );
        TraceLog( LOG_DEBUG, "GOLFER: addr lie %.0f shL %.2f %.2f %.2f elbow %.2f %.2f %.2f handL %.2f %.2f %.2f shR %.2f %.2f %.2f handR %.2f %.2f %.2f head %.2f %.2f %.2f pelvis %.2f %.2f %.2f ball %.2f %.2f club %.2f",
                  lie, sl.x, sl.y, sl.z, el.x, el.y, el.z, hl.x, hl.y, hl.z, sr.x, sr.y, sr.z, hr.x, hr.y, hr.z, hd.x, hd.y, hd.z, pv.x, pv.y, pv.z, ball.x, ball.z, m_clubLen );
    }
    return ball;
}

void Golfer::update( const SwingPoseS &pose, const CharacterS &golfer, float dt )
{
    if ( !m_ready ) return;
    m_time += dt;
    m_kind = std::clamp( pose.m_clubKind, 0, 3 );
    const Vector3 ball = addressBall( pose.m_clubLie, pose.m_putt, golfer );
    const int     key = static_cast<int>( std::lround( pose.m_clubLie * 10.0f ) ) * 2 + ( pose.m_putt ? 1 : 0 );
    const float   club = figure( golfer ).m_address[key].second;

    // The clocks of the moments around the swing.
    const float p = pose.m_phase;
    m_addressTime = p <= 0.001f && !pose.m_carry ? m_addressTime + dt : 0.0f;
    m_topTime = std::fabs( p - 1.0f ) < 0.002f ? m_topTime + dt : ( p < 0.9f ? 0.0f : m_topTime );
    m_finishTime = p >= 2.999f ? m_finishTime + dt : 0.0f;
    m_lastPhase = p;
    ExtrasS ex;
    ex.m_time = m_time;
    const StyleS &st = golfer.m_style;
    m_habitClock = m_addressTime > 0.0f ? m_habitClock + dt * st.m_tempo : 0.0f;
    if ( pose.m_habitNow && !m_habitAsked && st.m_habit != HabitE::NONE )
    {
        // Asked for (the editor's preview): the clock jumps to where the habit starts.
        const float cycle = 5.0f + pose::HabitLength + 0.4f;
        m_habitClock = std::floor( m_habitClock / cycle ) * cycle + 4.6f;
        m_addressTime = std::max( m_addressTime, 1.0f );
    }
    m_habitAsked = pose.m_habitNow;
    if ( m_addressTime > 0.0f )
    {
        // A waggle now and then, a look at the target in between, then the character's own habit.
        const float cycle = 5.0f + ( st.m_habit != HabitE::NONE ? pose::HabitLength + 0.4f : 0.0f );
        const float t = std::fmod( m_habitClock, cycle );
        const float wt = 0.55f / std::max( st.m_tempo, 0.5f );
        if ( !pose.m_putt ) ex.m_waggle = std::sin( ( t - 0.6f ) * 2.0f * Pi / wt ) * window( t, 0.6f, 1.7f, 0.25f );
        ex.m_lookTarget = smooth01( window( m_habitClock < 1.0f ? 0.0f : t, 2.2f, 3.6f, 0.4f ) ) * ( pose.m_putt ? 0.8f : 1.0f );
        if ( st.m_habit != HabitE::NONE && t > 4.6f )
        {
            ex.m_habitTime = t - 4.6f;
            ex.m_habitW = smooth01( window( ex.m_habitTime, 0.0f, pose::HabitLength, 0.35f ) );
        }
    }
    if ( !pose.m_putt ) ex.m_settle = smooth01( clampf( m_topTime / 0.5f, 0.0f, 1.0f ) );
    if ( !pose.m_putt && !pose.m_chip ) ex.m_watch = smooth01( clampf( ( m_finishTime - 1.0f ) / 0.6f, 0.0f, 1.0f ) );
    // The reaction: its kind (or one by the weight's sign), its clock from when it starts.
    ex.m_react = clampf( std::fabs( pose.m_react ), 0.0f, 1.0f );
    ReactionE r = pose.m_reaction;
    if ( r == ReactionE::NONE && ex.m_react > 0.0f ) r = pose.m_react > 0.0f ? ReactionE::FIST : ReactionE::SHRUG;
    m_reactTime = pose.m_reactClock >= 0.0f ? pose.m_reactClock : ex.m_react > 0.01f ? m_reactTime + dt : 0.0f;
    ex.m_reaction = r;
    ex.m_reactTime = m_reactTime;
    ex.m_react = smooth01( ex.m_react );
    solve( pose, golfer, ex, ball, club );

    // The face: friendly at address (the character's own smile), set on it through the swing, hopeful while the ball
    // flies, then the reaction's.
    ExprS e;
    e.m_lookY = -0.35f;
    e.m_smile = golfer.m_figure.m_face.m_smile;
    e.m_mouthOpen = golfer.m_figure.m_face.m_grin;
    const float focus = pose.m_putt ? window( p, 0.02f, 2.6f, 0.2f ) : window( p, 0.02f, 2.55f, 0.25f );
    e = mixExpr( e, focusFace(), focus );
    // The head is cocked away from the target at address (the face to the camera): the eyes stay on the ball.
    e.m_lookX += 0.45f * ( 1.0f - smooth01( clampf( p / 0.35f, 0.0f, 1.0f ) ) ) * ( 1.0f - ex.m_lookTarget );
    e.m_lookX += 0.7f * ex.m_lookTarget;
    e.m_lookY += 0.45f * ex.m_lookTarget;
    if ( pose.m_carry ) e.m_lookY = 0.0f, e.m_lookX = 0.0f, e.m_smile = std::max( e.m_smile, 0.55f );   // the walk: looking about, pleased
    if ( ex.m_habitW > 0.0f )
    {
        const pose::HabitS h = pose::habitPose( st.m_habit, ex.m_habitTime );
        e = mixExpr( e, h.m_face, h.m_faceW * ex.m_habitW );
    }
    if ( pose.m_fish.m_on ) e = pose::fishFace( pose.m_fish, e );
    e = mixExpr( e, hopefulFace(), ex.m_watch );
    e = mixExpr( e, reactionFace( r, m_reactTime, golfer.m_style ), ex.m_react );
    // EVERGREEN_FACE=1 (close-ups of the faces): the character's own face at rest, looking ahead.
    static const bool restFace = std::getenv( "EVERGREEN_FACE" ) != nullptr;
    if ( restFace )
    {
        e = ExprS{};
        e.m_smile = golfer.m_figure.m_face.m_smile, e.m_mouthOpen = golfer.m_figure.m_face.m_grin;
    }
    // The eyes follow what there is to follow: from the head's own frame, as far as eyes turn.
    if ( pose.m_gazeW > 0.0f )
    {
        const Vector3 q = Vector3Transform( pose.m_gaze, MatrixInvert( m_bones[m_body[m_which].head()] ) ) - m_current->m_body.m_head.m_centre;
        const float   u = std::atan2( q.x, std::max( q.z, 0.01f ) ), v = std::atan2( q.y, std::max( std::hypot( q.x, q.z ), 0.01f ) );
        e.m_lookX = lerpf( e.m_lookX, clampf( u / 0.55f, -1.0f, 1.0f ), pose.m_gazeW );
        e.m_lookY = lerpf( e.m_lookY, clampf( v / 0.45f, -1.0f, 1.0f ), pose.m_gazeW );
    }
    // A blink now and then, each figure at its own times (not while the eyes are arcs or squeezed).
    if ( e.m_shape < 0.5f ) e.m_open *= 1.0f - blinkNow( m_time, golfer );
    m_expr = e;

    // The ball and the tee, the stroke; the ponytail and the bobble swing after the head.
    m_ballAt = ball, m_tee = pose.m_tee && !pose.m_carry, m_putt = pose.m_putt || pose.m_carry, m_phase = p;   // carried: no bag, no tee
    const FigureBodyS &fb = m_current->m_body;
    const std::string  owner = golfer.m_id + "#" + std::to_string( golfer.m_outfit );
    if ( owner != m_swayOwner )
    {
        m_swayOwner = owner;
        for ( SwayS &w : m_sway ) w = SwayS{};
    }
    const int head = m_body[m_which].head();
    for ( int i = 0; i < 2; ++i )
    {
        const int bone = fb.m_sway[i];
        if ( bone < 0 || bone >= static_cast<int>( m_bones.size() ) ) continue;
        SwayS        &w = m_sway[i];
        const Vector3 root = Vector3Transform( fb.m_swayRoot[i], m_bones[head] );
        const float   len = i == 0 ? 0.17f : 0.06f;   // the ponytail hangs, the bobble sits on top
        if ( dt > 1e-4f )
        {
            const Vector3 vel = w.m_valid ? ( root - w.m_root ) / dt : Vector3{ 0, 0, 0 };
            Vector3       acc = w.m_valid ? ( vel - w.m_rootVel ) / dt : Vector3{ 0, 0, 0 };
            if ( Vector3Length( acc ) > 60.0f ) acc = Vector3Normalize( acc ) * 60.0f;
            // A damped spring about a rest a little towards gravity; the root's acceleration throws the tip back.
            const Vector3 rest = i == 0 ? Vector3{ 0.0f, -0.035f, 0.0f } : Vector3{ 0.0f, -0.01f, 0.0f };
            const float   k = i == 0 ? 90.0f : 160.0f, c = i == 0 ? 4.5f : 6.0f;
            const Vector3 force = ( rest - w.m_off ) * k - w.m_vel * c - acc * 0.9f;
            w.m_vel = w.m_vel + force * dt;
            w.m_off = w.m_off + w.m_vel * dt;
            if ( Vector3Length( w.m_off ) > len * 0.9f ) w.m_off = Vector3Normalize( w.m_off ) * ( len * 0.9f );
            w.m_rootVel = vel;
            w.m_root = root;
            w.m_valid = true;
        }
        // The tip's way from the root as the head carries it, turned towards the offset.
        const Vector3 tipRest = i == 0 ? Vector3Normalize( { 0, -0.72f, -0.70f } ) : Vector3{ 0, 1, 0 };
        const Vector3 carried = Vector3Normalize( Vector3Transform( fb.m_swayRoot[i] + tipRest, m_bones[head] ) - root );
        const Vector3 swung = Vector3Normalize( carried * len + w.m_off );
        const Quaternion q = QuaternionFromVector3ToVector3( carried, swung );
        const Matrix turn = MatrixMultiply( MatrixMultiply( MatrixTranslate( -root.x, -root.y, -root.z ), QuaternionToMatrix( q ) ), MatrixTranslate( root.x, root.y, root.z ) );
        m_bones[bone] = MatrixMultiply( m_bones[head], turn );
    }
}

void Golfer::poseOther( const SwingPoseS &pose, const CharacterS &figure )
{
    const float  address = m_addressTime, top = m_topTime, finish = m_finishTime, react = m_reactTime, last = m_lastPhase;
    const float  habit = m_habitClock;
    const bool   asked = m_habitAsked;
    const SwayS  sway0 = m_sway[0], sway1 = m_sway[1];
    const std::string owner = m_swayOwner;
    update( pose, figure, 0.0f );
    m_addressTime = address, m_topTime = top, m_finishTime = finish, m_reactTime = react, m_lastPhase = last;
    m_habitClock = habit, m_habitAsked = asked;
    m_sway[0] = sway0, m_sway[1] = sway1, m_swayOwner = owner;
}

Golfer::ArmS Golfer::armOf( const SwingPoseS &pose, const CharacterS &who )
{
    ArmS a;
    if ( !m_ready ) return a;
    poseOther( pose, who );
    const SkinModel &m = m_body[m_which];
    const int        up = m.bone( "upperarm_r" ), lo = m.bone( "lowerarm_r" ), hand = m.bone( "hand_r" );
    Vector3          f, palm;
    handFrame( m, m_posed, hand, false, f, palm );
    const FigureBodyS &fb = m_current->m_body;
    a.m_hand = m_current->m_dressed.m_figure.m_hands;
    a.m_shoulder = m_posed[up].translation;
    a.m_reach = Vector3Distance( m_posed[up].translation, m_posed[lo].translation ) + Vector3Distance( m_posed[lo].translation, m_posed[hand].translation );
    a.m_palm = m_posed[hand].translation + f * ( PalmAlong * a.m_hand ) + palm * ( PalmOut * a.m_hand );
    const Vector3 head = Vector3Transform( fb.m_head.m_centre, m_bones[m.head()] );
    a.m_top = head.y + fb.m_head.m_radii.y;
    a.m_front = std::max( { fb.m_bellyZ + fb.m_belly, fb.m_bellyZ + fb.m_chest, head.z + fb.m_head.m_radii.z } );
    return a;
}

void Golfer::swapPose( FigurePoseS &k )
{
    std::swap( m_bones, k.m_bones );
    std::swap( m_current, k.m_current );
    std::swap( m_clubAt, k.m_clubAt );
    std::swap( m_head, k.m_head );
    std::swap( m_kind, k.m_kind );
    std::swap( m_expr, k.m_expr );
    std::swap( m_squash, k.m_squash );
    std::swap( m_spin, k.m_spin );
    std::swap( m_putt, k.m_putt );
    std::swap( m_tee, k.m_tee );
    std::swap( m_phase, k.m_phase );
    std::swap( m_ballAt, k.m_ballAt );
}

Vector3 Golfer::headPoint() const
{
    if ( !m_current || m_bones.empty() ) return { 0.0f, 1.4f, 0.0f };
    return Vector3Transform( m_current->m_body.m_head.m_centre, m_bones[m_body[m_which].head()] );
}

void Golfer::draw( Renderer &r, const Matrix &world, [[maybe_unused]] const CharacterS &golfer ) const
{
    if ( !m_ready || !m_current || m_bones.empty() ) return;
    if ( !m_registered )
    {
        r.addLitShader( m_skinShader );
        r.addLitShader( m_rigidShader );
        m_registered = true;
    }
    const FigureBodyS &fb = m_current->m_body;
    const CharacterS  &worn = m_current->m_dressed;   // the outfit as dressed for the season (its uniforms)
    const FigureS     &fig = worn.m_figure;
    // A touch of squash and stretch about the feet, a twirl.
    const Matrix at = MatrixMultiply( MatrixMultiply( MatrixScale( 1.0f + m_squash * 0.5f, 1.0f - m_squash, 1.0f + m_squash * 0.5f ), MatrixRotateY( m_spin * DegToRad ) ),
                                      world );
    // The bag stands beside and behind the golfer (not on a green), leaned back; the tee peg under a teed ball, knocked
    // over after the strike.
    const bool   bag = !m_putt && m_current->m_bag.vertexCount > 0;
    const Matrix bagAt = MatrixMultiply( MatrixMultiply( MatrixMultiply( MatrixRotateY( -0.9f ), MatrixRotateX( -0.16f ) ), MatrixTranslate( -0.42f, 0.0f, -0.78f ) ),
                                         world );
    const bool   knocked = m_phase > 1.98f;
    const Matrix teeAt = MatrixMultiply( knocked ? MatrixMultiply( MatrixRotateZ( -1.45f ), MatrixTranslate( m_ballAt.x + 0.16f, 0.006f, m_ballAt.z + 0.03f ) )
                                                 : MatrixTranslate( m_ballAt.x, TeeLift, m_ballAt.z ),
                                         world );
    const float  len = Vector3Distance( { m_clubAt.m12, m_clubAt.m13, m_clubAt.m14 }, m_head );
    const Matrix shaft = MatrixMultiply( MatrixMultiply( MatrixScale( 1.0f, len, 1.0f ), m_clubAt ), at );
    const Matrix clubHead = MatrixMultiply( MatrixMultiply( MatrixTranslate( 0.0f, -len, 0.0f ), m_clubAt ), at );
    const int    bones = static_cast<int>( m_bones.size() );

    if ( r.inShadowPass() )
    {
        r.drawSkinned( fb.m_mesh, m_material, m_bones.data(), bones, at );
        if ( m_noClub ) return;   // fishing: the rod is the walk's
        r.draw( m_shaft, LitModeE::PLAIN, shaft );
        r.draw( m_heads[m_kind], LitModeE::PLAIN, clubHead );
        if ( bag ) r.draw( m_current->m_bag, LitModeE::PLAIN, bagAt );
        return;
    }

    // The outfit's and the face's uniforms.
    auto          rgb = []( Color c ) { return Vector3{ c.r / 255.0f, c.g / 255.0f, c.b / 255.0f }; };
    const Vector3 cols[4] = { rgb( worn.m_shirt ), rgb( fig.m_top2 ), rgb( fig.m_hairColor ), rgb( fig.m_iris ) };
    const char   *names[4] = { "cTop", "cTop2", "cHair", "cIris" };
    const Vector4 outfit = { static_cast<float>( fig.m_top ), static_cast<float>( fig.m_pattern ), static_cast<float>( fig.m_legwear ), fb.m_stripes };
    const ExprS  &e = m_expr;
    const Vector4 expr[3] = { { e.m_open, e.m_shape, e.m_browUp, e.m_worry },
                              { e.m_smile, e.m_mouthOpen, e.m_round, e.m_blush },
                              { e.m_lookX, e.m_lookY, e.m_browAsym, e.m_mouthSide } };
    const FaceS  &fc = fig.m_face;
    const Vector4 face = { fig.m_freckles ? 1.0f : 0.0f, fig.m_eyes, static_cast<float>( fc.m_eye ), fc.m_lids };
    const Vector4 face2 = { fc.m_browThick, fc.m_browArch, fc.m_browTilt, fc.m_browLen };
    const Vector4 face3 = { fc.m_mouthW, static_cast<float>( fc.m_mouth ), fc.m_dimples ? 1.0f : 0.0f, fc.m_blush };
    const Vector4 face4 = { fc.m_wrinkles, fc.m_eyeGap, fc.m_lashes ? 1.0f : 0.0f, fc.m_browY };
    const Vector2 face5 = { fig.m_beard > 0.0f ? 0.045f + 0.035f * fig.m_beard : 0.0f, fc.m_nose };   // a beard: the mouth in its opening
    const Vector3 brow = fc.m_brow.a > 0 ? rgb( fc.m_brow ) : Vector3{ cols[2].x * 0.62f + 0.04f, cols[2].y * 0.62f + 0.03f, cols[2].z * 0.62f + 0.02f };
    for ( const Shader *sh : { &m_skinShader, &m_rigidShader } )
    {
        for ( int i = 0; i < 4; ++i ) SetShaderValue( *sh, GetShaderLocation( *sh, names[i] ), &cols[i], SHADER_UNIFORM_VEC3 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "outfit" ), &outfit, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "vee" ), &fb.m_vee, SHADER_UNIFORM_VEC3 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "headC" ), &fb.m_head.m_centre, SHADER_UNIFORM_VEC3 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "headR" ), &fb.m_head.m_radii, SHADER_UNIFORM_VEC3 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "expr0" ), &expr[0], SHADER_UNIFORM_VEC4 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "expr1" ), &expr[1], SHADER_UNIFORM_VEC4 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "expr2" ), &expr[2], SHADER_UNIFORM_VEC4 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "face" ), &face, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "face2" ), &face2, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "face3" ), &face3, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "face4" ), &face4, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "face5" ), &face5, SHADER_UNIFORM_VEC2 );
        SetShaderValue( *sh, GetShaderLocation( *sh, "cBrow" ), &brow, SHADER_UNIFORM_VEC3 );
    }
    const int locPartS = GetShaderLocation( m_skinShader, "part" ), locOutS = GetShaderLocation( m_skinShader, "outline" );
    const int locPartR = GetShaderLocation( m_rigidShader, "part" ), locOutR = GetShaderLocation( m_rigidShader, "outline" );
    Material  rigid = m_material;
    rigid.shader = m_rigidShader;
    auto drawRigid = [&]( const Mesh &mesh, const Matrix &where, float outline )
    {
        const int part = 1;
        SetShaderValue( m_rigidShader, locPartR, &part, SHADER_UNIFORM_INT );
        SetShaderValue( m_rigidShader, locOutR, &outline, SHADER_UNIFORM_FLOAT );
        DrawMesh( mesh, rigid, where );
    };
    auto drawAll = [&]( float outline )
    {
        const int part = 0;
        SetShaderValue( m_skinShader, locPartS, &part, SHADER_UNIFORM_INT );
        SetShaderValue( m_skinShader, locOutS, &outline, SHADER_UNIFORM_FLOAT );
        Mesh     mesh = fb.m_mesh;
        Material mat = m_material;
        mesh.boneMatrices = const_cast<Matrix *>( m_bones.data() );
        mesh.boneCount = bones;
        mat.shader = m_skinShader;
        DrawMesh( mesh, mat, at );
        if ( m_noClub ) return;
        drawRigid( m_shaft, shaft, outline * 0.5f );
        drawRigid( m_heads[m_kind], clubHead, outline * 0.6f );
        if ( bag ) drawRigid( m_current->m_bag, bagAt, outline * 0.8f );
        if ( m_tee && m_current->m_tee.vertexCount > 0 ) drawRigid( m_current->m_tee, teeAt, outline * 0.3f );
    };
    // A left-hander is drawn mirrored (a world matrix that turns the figure inside out): the triangles' winding turns with
    // it, so the faces to cull change places.
    const bool mirrored = MatrixDeterminant( world ) < 0.0f;
    rlDrawRenderBatchActive();
    if ( mirrored ) rlSetCullFace( RL_CULL_FACE_FRONT );
    drawAll( 0.0f );
    // The outline: the back faces, pushed out.
    rlDrawRenderBatchActive();
    rlSetCullFace( mirrored ? RL_CULL_FACE_BACK : RL_CULL_FACE_FRONT );
    drawAll( 0.0065f );
    rlDrawRenderBatchActive();
    rlSetCullFace( RL_CULL_FACE_BACK );
}

}   // namespace evergreen
