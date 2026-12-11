/**
 * @file Golfer.cpp
 * @brief The comic golfer: proportions, the procedural swing, the fidgets and reactions, the cel-shaded drawing.
 * @author Rene Weller
 */
#include "Golfer.h"

#include "FigureShaders.h"
#include "MeshBuilder.h"
#include "Shaders.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

using KeyS = Golfer::KeyS;

constexpr float BallLift = 0.0214f;   ///< the ball's centre above the ground at address
constexpr float FootHeight = 0.086f;  ///< the ankle above the ground (the base body)
constexpr float KeyArm = 0.56f;       ///< the arm (shoulder to wrist) the swing's key poses were made for

/// The full swing: address, the backswing, the top, the downswing with the club lagging, impact, the release, the
/// finish on the left leg with the right heel up and the chest to the target. The hands are the base body's; they are
/// taken relative to its shoulders and put onto the figure's.
const KeyS Swing[] = {
    { 0.00f, { 0.04f, 0.84f, 0.36f }, { 0, 0, 0 }, 0, 0, 0.00f, 0.0f, 1.0f, 1.0f, -0.17f },
    { 0.33f, { -0.27f, 0.93f, 0.31f }, { -0.97f, 0.10f, 0.20f }, -38, -16, -0.015f, 0.0f, 1.0f, 1.0f, -0.12f },
    { 0.66f, { -0.40f, 1.20f, 0.18f }, { 0.05f, 0.99f, -0.10f }, -70, -32, -0.025f, 0.0f, 1.0f, 0.98f, -0.10f },
    { 1.00f, { -0.30f, 1.44f, 0.04f }, { 0.80f, 0.05f, -0.60f }, -92, -44, -0.03f, 0.0f, 1.0f, 0.96f, -0.07f },
    { 1.35f, { -0.38f, 1.14f, 0.18f }, { 0.30f, 0.94f, -0.15f }, -56, -10, 0.035f, 0.0f, 1.0f, 1.0f, -0.13f },
    { 1.70f, { -0.17f, 0.93f, 0.29f }, { -0.95f, 0.20f, 0.24f }, -20, 22, 0.055f, 0.08f, 1.0f, 1.0f, -0.17f },
    { 2.00f, { 0.08f, 0.85f, 0.36f }, { 0, 0, 0 }, 12, 40, 0.065f, 0.2f, 1.0f, 1.0f, -0.22f },
    { 2.30f, { 0.40f, 0.97f, 0.26f }, { 0.96f, 0.12f, 0.25f }, 55, 62, 0.085f, 0.45f, 0.75f, 0.85f, -0.13f },
    { 2.60f, { 0.40f, 1.40f, 0.08f }, { 0.06f, 0.99f, -0.12f }, 85, 76, 0.10f, 0.85f, 0.25f, 0.5f, -0.05f },
    { 3.00f, { 0.10f, 1.66f, -0.02f }, { -0.50f, -0.55f, -0.67f }, 100, 86, 0.11f, 1.00f, 0.0f, 0.2f, 0.04f } };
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
    const std::string v = shaderSource( GlslE::DESKTOP_330, vs ), f = shaderSource( GlslE::DESKTOP_330, FigureFs );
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

/** @brief The torso's pose for one moment. */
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
};

BodyS mixBody( const BodyS &a, const BodyS &b, float w )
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
    return r;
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

/** @return 0..1..0 over [a, b] with soft edges of length e */
float window( float t, float a, float b, float e )
{
    return clampf( std::min( ( t - a ) / e, ( b - t ) / e ), 0.0f, 1.0f );
}

/** @brief A standing pose (reactions, watching): the torso, the hands relative to the body, the mood. */
struct StandS
{
    BodyS   m_body;
    Vector3 m_lead{ 0.05f, -0.40f, 0.20f };   ///< the lead hand from the lead shoulder (body frame: x left, y up, z forward)
    Vector3 m_leadDir{ 0.10f, -0.62f, 0.78f }; ///< the club from the lead hand (body frame)
    int     m_trailAt = 0;                     ///< the trail hand: 0 from its shoulder, 1 from the head's middle
    Vector3 m_trail{ -0.04f, -0.42f, 0.10f };  ///< ... offset (body frame; from the head: head frame, scaled by its size)
    Vector3 m_trailF{ 0, -1, 0.2f };            ///< its fingers (body / head frame)
    Vector3 m_trailPalm{ 0.6f, 0, 0.3f };       ///< its palm
    float   m_curl = 0.4f;                      ///< its fingers' curl
    float   m_mood = 0.0f;                      ///< -1 .. 1
};

/** @return the standing pose of a reaction at a time (or watching the ball fly) */
StandS standPose( ReactionE r, float t, bool watch, float time )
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
    b.m_heel = 0.15f;
    b.m_headPitch = 2.0f + std::sin( time * 1.3f ) * 1.5f;
    if ( watch )
    {
        // A hand over the eyes like a visor, the head following the ball out there.
        b.m_shoulders = 30.0f;
        b.m_headYaw = 38.0f;
        b.m_headPitch = 14.0f;
        s.m_trailAt = 1;
        s.m_trail = { 0.0f, 0.075f, 0.125f };
        s.m_trailF = { 1.0f, 0.05f, 0.25f };
        s.m_trailPalm = { 0, -0.6f, -0.8f };
        s.m_curl = 0.08f;
        return s;
    }
    switch ( r )
    {
    case ReactionE::NOD:
        b.m_headPitch = -10.0f * std::sin( std::min( t, 1.3f ) * 2.0f * Pi / 0.65f ) * ( t < 1.3f ? 1.0f : 0.0f );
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
        s.m_mood = 1.0f;
        break;
    }
    case ReactionE::HOP:
    {
        // Three hops with both arms up, the club held high.
        const float hop = t < 1.9f ? std::max( 0.0f, std::sin( t * 2.0f * Pi / 0.62f ) ) : 0.0f;
        b.m_hop = 0.085f * hop;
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
        b.m_hips = 25.0f;
        b.m_shoulders = 8.0f;
        s.m_lead = Vector3Lerp( s.m_lead, { 0.20f, -0.30f, 0.22f }, k );
        s.m_trail = { -0.22f, -0.30f, 0.22f };
        s.m_trailF = { -0.5f, 0.0f, 0.85f };
        s.m_trailPalm = { 0, 1, 0 };
        s.m_curl = 0.1f;
        s.m_mood = -0.3f;
        break;
    }
    case ReactionE::FOREHEAD:
        s.m_trailAt = 1;
        s.m_trail = { -0.01f, 0.08f, 0.10f };
        s.m_trailF = { 1.0f, 0.15f, 0.0f };
        s.m_trailPalm = { 0, -0.2f, -1.0f };
        s.m_curl = 0.15f;
        b.m_headPitch = 16.0f;
        b.m_lean = -2.0f;
        b.m_hips = 25.0f;
        b.m_shoulders = 10.0f;
        s.m_mood = -0.7f;
        break;
    case ReactionE::SCRATCH:
        s.m_trailAt = 1;
        s.m_trail = { -0.085f, 0.115f + 0.008f * std::sin( t * 26.0f ) * window( t, 0.3f, 1.6f, 0.2f ), -0.01f };
        s.m_trailF = { 0.3f, 1.0f, 0.0f };
        s.m_trailPalm = { 1.0f, 0.0f, 0.0f };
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

}   // namespace

bool Golfer::load( const std::string &assets )
{
    const std::string dir = assets + "/models/quaternius/";
    const char *const bodies[2] = { "Superhero_Male_FullBody.gltf", "Superhero_Female_FullBody.gltf" };
    for ( int b = 0; b < 2; ++b )
    {
        if ( !FileExists( ( dir + bodies[b] ).c_str() ) ) return false;
        if ( !m_body[b].load( dir + bodies[b], dir + "anim_library2.glb" ) ) return false;
        m_body[b].addClips( dir + "anim_library.glb", { "Idle_Loop" } );
        m_body[b].addClips( dir + "anim_library2.glb", { "A_TPose" } );
        m_idle[b] = m_body[b].clip( "Idle_Loop" );
        m_tpose[b] = m_body[b].clip( "A_TPose" );
        if ( m_idle[b] < 0 || m_tpose[b] < 0 ) return false;

        // Measure the head: the eyes from the eye mesh, the face's surface and the head's size from the body.
        const Model &md = m_body[b].m_body;
        HeadShapeS  &h = m_dims[b];
        int          body = 0, eyes = -1;
        for ( int i = 0; i < md.meshCount; ++i )
        {
            if ( md.meshes[i].vertexCount > md.meshes[body].vertexCount ) body = i;
            if ( md.meshes[i].vertexCount > 500 && md.meshes[i].vertexCount < 600 ) eyes = i;
        }
        Vector3 eye = { 0.034f, b == 0 ? 1.699f : 1.656f, 0.08f };
        if ( eyes >= 0 )
        {
            Vector3 sum = {};
            int     n = 0;
            for ( int v = 0; v < md.meshes[eyes].vertexCount; ++v )
            {
                const float *p = md.meshes[eyes].vertices + v * 3;
                if ( p[0] > 0.0f ) sum = sum + Vector3{ p[0], p[1], p[2] }, ++n;
            }
            if ( n > 0 ) eye = sum * ( 1.0f / n );
        }
        const Mesh &bm = md.meshes[body];
        float       surf = eye.z, top = 0.0f, hw = 0.0f, front = -1.0f, back = 1.0f;
        const float brim = eye.y + 0.045f;
        for ( int v = 0; v < bm.vertexCount; ++v )
        {
            const float *p = bm.vertices + v * 3;
            if ( p[1] < 1.5f ) continue;
            top = std::max( top, p[1] );
            if ( std::fabs( p[0] - eye.x ) < 0.012f && std::fabs( p[1] - eye.y ) < 0.012f ) surf = std::max( surf, p[2] );
            if ( std::fabs( p[1] - brim ) < 0.02f )
            {
                hw = std::max( hw, std::fabs( p[0] ) );
                if ( std::fabs( p[0] ) < 0.02f ) front = std::max( front, p[2] ), back = std::min( back, p[2] );
            }
        }
        // The face is pressed flat in front of this (the shader), the eyes sit on it.
        const float flat = surf - 0.012f;
        h.m_eye = { eye.x, eye.y - 0.004f, flat + ( surf - flat ) * 0.35f - 0.001f };
        h.m_flat = flat;
        h.m_mouth = eye.y - ( b == 0 ? 0.072f : 0.066f );
        h.m_top = top;
        h.m_halfWidth = hw;
        h.m_front = front;
        h.m_back = back;
        h.m_brim = brim;
        TraceLog( LOG_INFO, "GOLFER: body %d eye %.3f %.3f %.3f (surface %.3f) top %.3f half width %.3f front %.3f back %.3f", b, eye.x, eye.y,
                  eye.z, surf, top, hw, front, back );
    }
    // The hair styles (HairE order from BUZZED), then the beard; each modelled on one of the bodies.
    const char *const hair[] = { "Hair_Buzzed", "Hair_SimpleParted", "Hair_Long", "Hair_Buns", "Hair_BuzzedFemale", "Hair_Beard" };
    const int         hairBody[] = { 0, 0, 1, 1, 1, 0 };
    for ( int i = 0; i < 6; ++i )
    {
        HairS       h;
        std::string file = dir + "hair/" + hair[i] + ".gltf";
        if ( FileExists( file.c_str() ) )
        {
            h.m_model = LoadModel( file.c_str() );
            h.m_box = GetModelBoundingBox( h.m_model );
        }
        h.m_body = hairBody[i];
        m_hair.push_back( h );
    }
    m_shaft = buildShaft();
    for ( int k = 0; k < 4; ++k ) m_heads[k] = buildHead( k );
    m_skinShader = loadFigureShader( FigureSkinVs );
    m_skinShader.locs[SHADER_LOC_BONE_MATRICES] = GetShaderLocation( m_skinShader, "boneMatrices" );
    m_skinShader.locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( m_skinShader, "vertexBoneIds" );
    m_skinShader.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( m_skinShader, "vertexBoneWeights" );
    m_rigidShader = loadFigureShader( FigureRigidVs );
    m_ready = m_skinShader.id > 0 && m_rigidShader.id > 0;
    return m_ready;
}

void Golfer::unload()
{
    if ( !m_ready ) return;
    for ( SkinModel &b : m_body ) UnloadModel( b.m_body );
    for ( HairS &h : m_hair )
        if ( h.m_model.meshCount > 0 ) UnloadModel( h.m_model );
    m_hair.clear();
    for ( auto &f : m_figures )
        for ( Mesh *mesh : { &f.second.m_headwear, &f.second.m_face, &f.second.m_brows[0], &f.second.m_brows[1], &f.second.m_extra, &f.second.m_skirt } )
            if ( mesh->vertexCount > 0 ) UnloadMesh( *mesh );
    m_figures.clear();
    UnloadMesh( m_shaft );
    for ( Mesh &h : m_heads ) UnloadMesh( h );
    UnloadShader( m_skinShader );
    UnloadShader( m_rigidShader );
    m_ready = false;
}

Golfer::FigureCacheS &Golfer::figure( const CharacterS &g )
{
    auto it = m_figures.find( g.m_id );
    if ( it != m_figures.end() ) return it->second;
    FigureCacheS    &c = m_figures[g.m_id];
    const FigureS   &f = g.m_figure;
    const int        which = g.m_female ? 1 : 0;
    const SkinModel &m = m_body[which];

    // The scales: along each bone towards its main child, and across.
    c.m_scales.assign( m.bones(), MatrixIdentity() );
    auto child = [&]( int b ) -> int
    {
        const std::string n = m.boneName( b );
        auto              find = [&]( const char *name ) { return m.bone( name ); };
        const std::string sfx = n.size() > 2 ? n.substr( n.size() - 2 ) : "";
        if ( n == "pelvis" ) return find( "spine_01" );
        if ( n == "spine_01" ) return find( "spine_02" );
        if ( n == "spine_02" ) return find( "spine_03" );
        if ( n == "spine_03" ) return find( "neck_01" );
        if ( n == "neck_01" ) return find( "Head" );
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
        if ( n == "Head" ) len = girth = f.m_head, uniform = true;
        else if ( n == "pelvis" ) girth = f.m_build * ( 1.0f + 0.06f * f.m_belly );
        else if ( n == "spine_01" ) len = f.m_torso, girth = f.m_build * ( 1.0f + 0.28f * f.m_belly );
        else if ( n == "spine_02" ) len = f.m_torso, girth = f.m_build * ( 1.0f + 0.2f * f.m_belly );
        else if ( n == "spine_03" ) len = f.m_torso, girth = f.m_build;
        else if ( n == "neck_01" ) len = 0.7f, girth = 0.5f * ( f.m_build + f.m_head ) * 0.95f;
        else if ( n.rfind( "clavicle", 0 ) == 0 ) len = 0.55f, girth = f.m_build;
        else if ( n.rfind( "upperarm", 0 ) == 0 || n.rfind( "lowerarm", 0 ) == 0 ) len = f.m_arms, girth = f.m_build;
        else if ( n.rfind( "thigh", 0 ) == 0 || n.rfind( "calf", 0 ) == 0 ) len = f.m_legs, girth = f.m_build * 1.04f;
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

    // The head's pieces: eyes, brows, the hair and what is on it.
    const HeadShapeS &h = m_dims[which];
    c.m_face = buildEyes( h, f.m_iris );
    for ( int s = 0; s < 2; ++s ) c.m_brows[s] = buildBrow( h, s, f.m_hairColor, c.m_browAt[s] );
    const int hairIndex[] = { -1, 0, 1, 2, 3, 4 };
    // Under a cap or a hat short hair is a crop.
    const bool covered = f.m_headwear == HeadwearE::CAP || f.m_headwear == HeadwearE::BOBBLE || f.m_headwear == HeadwearE::FLATCAP;
    c.m_hair = hairIndex[static_cast<int>( covered && f.m_hair == HairE::PARTED ? HairE::BUZZED : f.m_hair )];
    if ( g.m_female && ( f.m_hair == HairE::BUZZED || ( covered && f.m_hair == HairE::PARTED ) ) ) c.m_hair = 4;   // the female crop
    if ( c.m_hair >= 0 && ( c.m_hair >= (int)m_hair.size() || m_hair[c.m_hair].m_model.meshCount == 0 ) ) c.m_hair = -1;
    c.m_beard = f.m_beard && m_hair.size() > 5 && m_hair[5].m_model.meshCount > 0 ? 5 : -1;
    HeadShapeS wear = h;
    if ( c.m_hair >= 0 )
    {
        // The headwear goes over the hair: the hair's extent above the brim (moved onto this body's head).
        const HairS &hs = m_hair[c.m_hair];
        const float  dy = m_dims[which].m_eye.y - m_dims[hs.m_body].m_eye.y;
        wear.m_top = std::max( wear.m_top, hs.m_box.max.y + dy );
        wear.m_halfWidth = std::max( wear.m_halfWidth, std::min( hs.m_box.max.x, wear.m_halfWidth + 0.02f ) );
        wear.m_back = std::min( wear.m_back, std::max( hs.m_box.min.z, wear.m_back - 0.02f ) );
    }
    c.m_headwear = buildHeadwear( wear, f.m_headwear, g.m_cap, f.m_headwear2 );
    if ( f.m_glasses ) c.m_extra = buildGlasses( h );
    if ( f.m_hair == HairE::PONYTAIL )
    {
        if ( c.m_extra.vertexCount > 0 ) UnloadMesh( c.m_extra );
        c.m_extra = buildPonytail( wear, f.m_hairColor, f.m_top2 );
    }
    if ( f.m_legwear == LegwearE::SKIRT ) c.m_skirt = buildSkirt( f.m_legs, f.m_build, g.m_trousers );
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
        const float top = clampf( pose.m_top, 0.25f, chip ? 0.6f : 1.0f );
        const float p = clampf( pose.m_phase, 0.0f, 3.0f );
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
            k = sampleSwing( 2.0f + e * ( chip ? 0.42f : 1.0f ), ball );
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
    sw.m_lean = ( putt ? 44.0f : lerpf( 42.0f, 38.0f, clampf( ( pose.m_clubLength - 0.9f ) / 0.22f, 0.0f, 1.0f ) ) ) * k.m_lean;
    sw.m_tilt = k.m_tilt;
    sw.m_look = k.m_look;
    sw.m_nod = 12.0f;
    sw.m_heel = k.m_heel;
    sw.m_headYaw = 70.0f * ex.m_lookTarget;
    sw.m_headPitch = 10.0f * ex.m_lookTarget;
    // Standing: watching the ball, then the reaction taking over.
    const float  standW = clampf( std::max( ex.m_watch, ex.m_react ), 0.0f, 1.0f );
    const float  mixR = standW > 0.0f ? clampf( ex.m_react / standW, 0.0f, 1.0f ) : 0.0f;
    const StandS sWatch = standPose( ReactionE::NONE, 0.0f, true, ex.m_time );
    const StandS sReact = standPose( ex.m_reaction, ex.m_reactTime, false, ex.m_time );
    const BodyS  body = standW > 0.0f ? mixBody( sw, mixBody( sWatch.m_body, sReact.m_body, mixR ), standW ) : sw;
    m_moodNow = sReact.m_mood * ex.m_react;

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
        const float ground = ( s == 0 ? pose.m_groundL : pose.m_groundR ) + body.m_hop * 0.92f;
        const Vector3 target = { sign * stance + heel * 0.12f * fig.m_legs, FootHeight * fig.m_feet + ground + heel * 0.075f * fig.m_feet, -0.05f + heel * 0.02f };
        m.reach( P, thigh, calf, foot, target, { sign * 0.04f + heel * 0.5f, 0.0f, 1.0f } );
        const float   yaw = sign * ( s == 0 ? 18.0f : 8.0f ) * DegToRad + heel * 0.6f;
        const float   point = body.m_hop > 0.01f ? 0.4f : 0.0f;   // toes down in the air
        const Vector3 along = Vector3Normalize( { std::sin( yaw ) * 0.896f, -0.445f - heel * 0.75f - point, std::cos( yaw ) * 0.896f } );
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
    const float atBall = putt ? 0.0f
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
        if ( putt ) dir = Vector3Normalize( Vector3Lerp( dir, Vector3Normalize( ball - lead ), 0.8f ) );
        else if ( atBall > 0.0f ) dir = Vector3Normalize( Vector3Lerp( dir, Vector3Normalize( ball - lead ), atBall ) );
        const Vector3 trail = gm + dir * ( grip * 0.5f * onGrip );
        float over = Vector3Distance( lead, P[upL].translation ) - armL * 0.985f;
        if ( onGrip > 0.5f ) over = std::max( over, Vector3Distance( trail, P[upR].translation ) - armR * 0.985f );
        if ( over <= 0.0f ) break;
        const Vector3 to = ( onGrip > 0.5f ? mid : P[upL].translation ) - gm;
        gm = gm + Vector3Normalize( to ) * std::min( over * 1.05f, Vector3Length( to ) * 0.5f );
    }
    lead = gm - dir * ( grip * 0.5f * onGrip );
    m.reach( P, upL, loL, hL, lead, Vector3Lerp( { 0.45f, -0.8f, -0.25f }, { 0.4f, -1.0f, -0.2f }, standW ) );
    lead = P[hL].translation;
    if ( putt ) dir = Vector3Normalize( Vector3Lerp( dir, Vector3Normalize( ball - lead ), 0.8f ) );
    else if ( atBall > 0.0f ) dir = Vector3Normalize( Vector3Lerp( dir, Vector3Normalize( ball - lead ), atBall ) );

    // The club face looks where the shoulders do; the palms face each other across the grip.
    const float   sh = ( body.m_shoulders * 0.9f + ( standW > 0.0f ? body.m_hips * 0.5f * standW : 0.0f ) ) * DegToRad;
    const Vector3 face = orthogonal( { std::cos( sh ), 0.0f, -std::sin( sh ) }, dir, orthogonal( { 0, 0, 1 }, dir, { 1, 0, 0 } ) );
    // The trail hand: on the grip, or where the standing pose puts it.
    Vector3 trailAt = lead + dir * grip - face * 0.012f;
    Vector3 headC{}, headUp{ 0, 1, 0 }, headF{ 0, 0, 1 }, headX{ 1, 0, 0 };
    {
        const int        head = m.head();
        const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        headUp = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
        headF = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
        headX = Vector3RotateByQuaternion( { 1, 0, 0 }, turn );
        headC = P[head].translation + headUp * ( 0.10f * fig.m_head ) + headF * ( 0.01f * fig.m_head );
    }
    auto free = [&]( const StandS &st, Vector3 &at, Vector3 &f, Vector3 &palm )
    {
        if ( st.m_trailAt == 1 )
        {
            auto inHead = [&]( Vector3 v ) { return headX * v.x + headUp * v.y + headF * v.z; };
            at = headC + inHead( st.m_trail ) * fig.m_head;
            f = inHead( st.m_trailF );
            palm = inHead( st.m_trailPalm );
        }
        else
        {
            at = P[upR].translation + inBody( st.m_trail ) * fig.m_arms;
            f = inBody( st.m_trailF );
            palm = inBody( st.m_trailPalm );
        }
    };
    Vector3 freeAt, freeF, freePalm, rAt, rF, rPalm;
    free( sWatch, freeAt, freeF, freePalm );
    free( sReact, rAt, rF, rPalm );
    freeAt = Vector3Lerp( freeAt, rAt, mixR );
    freeF = Vector3Normalize( Vector3Lerp( Vector3Normalize( freeF ), Vector3Normalize( rF ), mixR ) );
    freePalm = Vector3Lerp( Vector3Normalize( freePalm ), Vector3Normalize( rPalm ), mixR );
    const float curl = lerpf( sWatch.m_curl, sReact.m_curl, mixR );
    const Vector3 trail = standW > 0.0f ? Vector3Lerp( trailAt, freeAt, standW ) : trailAt;
    m.reach( P, upR, loR, hR, trail, Vector3Lerp( { -0.45f, -0.8f, -0.25f }, { -0.5f, -1.0f, -0.3f }, standW ) );
    // Hands: the lead round the grip; the trail round it too, or as the standing pose has it.
    setHand( m, P, true, dir * 0.85f + face * 0.2f, face * -1.0f, 1.0f, 1.0f );
    if ( standW < 0.5f ) setHand( m, P, false, dir * 0.85f - face * 0.2f, face, 1.0f, 1.0f );
    else setHand( m, P, false, freeF, freePalm, curl, curl > 0.7f ? 1.0f : 0.3f );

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
    }
    m.skin( P, fc.m_scales, m_bones );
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
        const Vector3 a = at( "upperarm_l" ), b = at( "lowerarm_l" ), c = at( "hand_l" ), d = at( "upperarm_r" ), e = at( "hand_r" ), hd = at( "Head" ), pv = at( "pelvis" );
        TraceLog( LOG_INFO, "GOLFER: addr lie %.0f shL %.2f %.2f %.2f elbow %.2f %.2f %.2f handL %.2f %.2f %.2f shR %.2f %.2f %.2f handR %.2f %.2f %.2f head %.2f %.2f %.2f pelvis %.2f %.2f %.2f ball %.2f %.2f club %.2f",
                  lie, a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z, d.x, d.y, d.z, e.x, e.y, e.z, hd.x, hd.y, hd.z, pv.x, pv.y, pv.z, ball.x, ball.z, m_clubLen );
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
    m_addressTime = p <= 0.001f ? m_addressTime + dt : 0.0f;
    m_topTime = std::fabs( p - 1.0f ) < 0.002f ? m_topTime + dt : ( p < 0.9f ? 0.0f : m_topTime );
    m_finishTime = p >= 2.999f ? m_finishTime + dt : 0.0f;
    m_lastPhase = p;
    ExtrasS ex;
    ex.m_time = m_time;
    if ( m_addressTime > 0.0f )
    {
        // A waggle now and then, a look at the target in between.
        const float t = std::fmod( m_addressTime, 5.0f );
        if ( !pose.m_putt ) ex.m_waggle = std::sin( ( t - 0.6f ) * 2.0f * Pi / 0.55f ) * window( t, 0.6f, 1.7f, 0.25f );
        ex.m_lookTarget = smooth01( window( m_addressTime < 1.0f ? 0.0f : t, 2.2f, 3.6f, 0.4f ) ) * ( pose.m_putt ? 0.8f : 1.0f );
    }
    if ( !pose.m_putt ) ex.m_settle = smooth01( clampf( m_topTime / 0.5f, 0.0f, 1.0f ) );
    if ( !pose.m_putt && !pose.m_chip ) ex.m_watch = smooth01( clampf( ( m_finishTime - 1.0f ) / 0.6f, 0.0f, 1.0f ) );
    // The reaction: its kind (or one by the weight's sign), its clock from when it starts.
    ex.m_react = clampf( std::fabs( pose.m_react ), 0.0f, 1.0f );
    ReactionE r = pose.m_reaction;
    if ( r == ReactionE::NONE && ex.m_react > 0.0f ) r = pose.m_react > 0.0f ? ReactionE::FIST : ReactionE::SHRUG;
    m_reactTime = ex.m_react > 0.01f ? m_reactTime + dt : 0.0f;
    ex.m_reaction = r;
    ex.m_reactTime = m_reactTime;
    ex.m_react = smooth01( ex.m_react );
    solve( pose, golfer, ex, ball, club );
}

void Golfer::draw( Renderer &r, const Matrix &world, const CharacterS &golfer ) const
{
    if ( !m_ready || !m_current || m_bones.empty() ) return;
    if ( !m_registered )
    {
        r.addLitShader( m_skinShader );
        r.addLitShader( m_rigidShader );
        m_registered = true;
    }
    const SkinModel    &m = m_body[m_which];
    const FigureCacheS &fc = *m_current;
    const FigureS      &fig = golfer.m_figure;
    const Matrix        headM = MatrixMultiply( m_bones[m.head()], world );
    const int           pelvis = m.bone( "pelvis" );
    const Matrix        pelvisM = MatrixMultiply( m_bones[pelvis], world );
    const float         len = Vector3Distance( { m_clubAt.m12, m_clubAt.m13, m_clubAt.m14 }, m_head );
    const Matrix        shaft = MatrixMultiply( MatrixMultiply( MatrixScale( 1.0f, len, 1.0f ), m_clubAt ), world );
    const Matrix        clubHead = MatrixMultiply( MatrixMultiply( MatrixTranslate( 0.0f, -len, 0.0f ), m_clubAt ), world );
    // The hair (and beard) of the other body: moved onto this body's eyes.
    auto hairAt = [&]( int i )
    {
        const Vector3 d = m_dims[m_which].m_eye - m_dims[m_hair[i].m_body].m_eye;
        return MatrixMultiply( MatrixTranslate( 0.0f, d.y, d.z ), headM );
    };
    // The brows: raised when happy, the inner ends up when worried.
    auto browAt = [&]( int s )
    {
        const Vector3 c = fc.m_browAt[s];
        const float   raise = 0.004f * std::max( m_moodNow, 0.0f ) + 0.002f * std::max( -m_moodNow, 0.0f );
        const float   tilt = ( s == 0 ? -1.0f : 1.0f ) * 0.30f * std::max( -m_moodNow, 0.0f ) + ( s == 0 ? 1.0f : -1.0f ) * 0.08f * std::max( m_moodNow, 0.0f );
        const Matrix  t = MatrixMultiply( MatrixMultiply( MatrixTranslate( -c.x, -c.y, -c.z ), MatrixRotateZ( tilt ) ), MatrixTranslate( c.x, c.y + raise, c.z ) );
        return MatrixMultiply( t, headM );
    };

    if ( r.inShadowPass() )
    {
        for ( int i = 0; i < m.m_body.meshCount; ++i )
            if ( m.m_skinned[i] && m.m_body.meshes[i].vertexCount > 2000 )
                r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], m_bones.data(), static_cast<int>( m_bones.size() ), world );
        if ( fc.m_hair >= 0 )
            for ( int i = 0; i < m_hair[fc.m_hair].m_model.meshCount; ++i ) r.draw( m_hair[fc.m_hair].m_model.meshes[i], LitModeE::PLAIN, hairAt( fc.m_hair ) );
        r.draw( fc.m_headwear, LitModeE::PLAIN, headM );
        r.draw( fc.m_skirt, LitModeE::PLAIN, pelvisM );
        r.draw( m_shaft, LitModeE::PLAIN, shaft );
        r.draw( m_heads[m_kind], LitModeE::PLAIN, clubHead );
        return;
    }

    // The outfit's uniforms.
    auto rgb = []( Color c ) { return Vector3{ c.r / 255.0f, c.g / 255.0f, c.b / 255.0f }; };
    const Vector3 cols[8] = { rgb( golfer.m_skin ), rgb( golfer.m_shirt ), rgb( fig.m_top2 ), rgb( golfer.m_trousers ),
                              rgb( golfer.m_shoes ), rgb( fig.m_socks ), rgb( fig.m_glove ), rgb( fig.m_hairColor ) };
    const char   *names[8] = { "cSkin", "cTop", "cTop2", "cLegs", "cShoes", "cSocks", "cGlove", "cHair" };
    const HeadShapeS &h = m_dims[m_which];
    const Vector4 outfit = { static_cast<float>( fig.m_top ), static_cast<float>( fig.m_pattern ), static_cast<float>( fig.m_legwear ), h.m_eye.y };
    const Vector4 face = { h.m_mouth + ( m_moodNow > 0.0f ? 0.0f : 0.004f * -m_moodNow ), h.m_flat, fig.m_freckles ? 1.0f : 0.0f, h.m_eye.x };
    for ( const Shader *s : { &m_skinShader, &m_rigidShader } )
    {
        for ( int i = 0; i < 8; ++i ) SetShaderValue( *s, GetShaderLocation( *s, names[i] ), &cols[i], SHADER_UNIFORM_VEC3 );
        SetShaderValue( *s, GetShaderLocation( *s, "outfit" ), &outfit, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *s, GetShaderLocation( *s, "face" ), &face, SHADER_UNIFORM_VEC4 );
    }
    const int locPartS = GetShaderLocation( m_skinShader, "part" ), locOutS = GetShaderLocation( m_skinShader, "outline" );
    const int locPartR = GetShaderLocation( m_rigidShader, "part" ), locOutR = GetShaderLocation( m_rigidShader, "outline" );
    Material rigid = LoadMaterialDefault();
    rigid.shader = m_rigidShader;
    auto drawRigid = [&]( const Mesh &mesh, const Matrix &at, int part, Color tint, float outline )
    {
        if ( mesh.vertexCount == 0 ) return;
        SetShaderValue( m_rigidShader, locPartR, &part, SHADER_UNIFORM_INT );
        SetShaderValue( m_rigidShader, locOutR, &outline, SHADER_UNIFORM_FLOAT );
        rigid.maps[MATERIAL_MAP_DIFFUSE].color = tint;
        DrawMesh( mesh, rigid, at );
    };
    auto drawBody = [&]( float outline )
    {
        const int part = 0;
        SetShaderValue( m_skinShader, locPartS, &part, SHADER_UNIFORM_INT );
        SetShaderValue( m_skinShader, locOutS, &outline, SHADER_UNIFORM_FLOAT );
        for ( int i = 0; i < m.m_body.meshCount; ++i )
        {
            if ( !m.m_skinned[i] || m.m_body.meshes[i].vertexCount <= 2000 ) continue;
            Mesh     mesh = m.m_body.meshes[i];
            Material mat = m.m_body.materials[m.m_body.meshMaterial[i]];
            mesh.boneMatrices = const_cast<Matrix *>( m_bones.data() );
            mesh.boneCount = static_cast<int>( m_bones.size() );
            mat.shader = m_skinShader;
            DrawMesh( mesh, mat, world );
        }
    };
    auto drawAll = [&]( float outline )
    {
        drawBody( outline );
        if ( fc.m_hair >= 0 )
            for ( int i = 0; i < m_hair[fc.m_hair].m_model.meshCount; ++i ) drawRigid( m_hair[fc.m_hair].m_model.meshes[i], hairAt( fc.m_hair ), 2, fig.m_hairColor, outline );
        if ( fc.m_beard >= 0 )
            for ( int i = 0; i < m_hair[fc.m_beard].m_model.meshCount; ++i ) drawRigid( m_hair[fc.m_beard].m_model.meshes[i], hairAt( fc.m_beard ), 2, fig.m_hairColor, outline );
        drawRigid( fc.m_headwear, headM, 1, WHITE, outline );
        drawRigid( fc.m_extra, headM, 1, WHITE, outline * 0.6f );
        drawRigid( fc.m_skirt, pelvisM, 1, WHITE, outline );
        drawRigid( m_shaft, shaft, 1, WHITE, outline * 0.5f );
        drawRigid( m_heads[m_kind], clubHead, 1, WHITE, outline * 0.6f );
        if ( outline <= 0.0f )
        {
            drawRigid( fc.m_face, headM, 3, WHITE, 0.0f );
            for ( int s = 0; s < 2; ++s ) drawRigid( fc.m_brows[s], browAt( s ), 1, WHITE, 0.0f );
        }
    };
    drawAll( 0.0f );
    // The outline: the back faces, pushed out.
    rlDrawRenderBatchActive();
    rlSetCullFace( RL_CULL_FACE_FRONT );
    drawAll( 0.0075f );
    rlDrawRenderBatchActive();
    rlSetCullFace( RL_CULL_FACE_BACK );
    rigid.shader = {};
    RL_FREE( rigid.maps );
}

}   // namespace evergreen
