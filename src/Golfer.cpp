/**
 * @file Golfer.cpp
 * @brief The procedural swing.
 * @author Rene Weller
 */
#include "Golfer.h"

#include "MeshBuilder.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr float BallLift = 0.0214f;   ///< the ball's centre above the ground at address

/** @brief A key pose of the swing (model space, see Golfer.h). */
struct KeyS
{
    float   m_at;          ///< phase
    Vector3 m_hands;       ///< the lead (left) wrist
    Vector3 m_dir;         ///< from the hands to the club head (zero: towards the ball)
    float   m_shoulders;   ///< turn of the shoulders (deg, - away from the target)
    float   m_hips;        ///< turn of the hips (deg)
    float   m_weight;      ///< the pelvis's shift towards the target (m)
    float   m_heel;        ///< the right heel lifted 0..1
    float   m_look;        ///< 1 the head stays on the ball .. 0 it turns with the shoulders
    float   m_lean;        ///< share of the forward bend (1 address, 0 upright)
    float   m_tilt;        ///< the spine's tilt away from the target (- right shoulder low)
};

/// The full swing: address, the backswing, the top, the downswing with the club lagging, impact, the release, the
/// finish on the left leg with the right heel up and the chest to the target.
const KeyS Swing[] = {
    { 0.00f, { 0.04f, 0.84f, 0.36f }, { 0, 0, 0 }, 0, 0, 0.00f, 0.0f, 1.0f, 1.0f, -0.12f },
    { 0.33f, { -0.27f, 0.95f, 0.30f }, { -0.97f, 0.10f, 0.20f }, -35, -15, -0.01f, 0.0f, 1.0f, 1.0f, -0.12f },
    { 0.66f, { -0.40f, 1.20f, 0.18f }, { 0.05f, 0.99f, -0.10f }, -66, -30, -0.02f, 0.0f, 1.0f, 1.0f, -0.10f },
    { 1.00f, { -0.30f, 1.44f, 0.04f }, { 0.80f, 0.05f, -0.60f }, -88, -42, -0.03f, 0.0f, 1.0f, 1.0f, -0.08f },
    { 1.35f, { -0.38f, 1.14f, 0.18f }, { 0.30f, 0.94f, -0.15f }, -58, -14, 0.03f, 0.0f, 1.0f, 1.0f, -0.12f },
    { 1.70f, { -0.17f, 0.93f, 0.29f }, { -0.95f, 0.20f, 0.24f }, -22, 18, 0.05f, 0.05f, 1.0f, 1.0f, -0.16f },
    { 2.00f, { 0.08f, 0.85f, 0.36f }, { 0, 0, 0 }, 12, 38, 0.06f, 0.15f, 1.0f, 1.0f, -0.18f },
    { 2.30f, { 0.40f, 0.97f, 0.26f }, { 0.96f, 0.12f, 0.25f }, 55, 60, 0.08f, 0.40f, 0.6f, 0.85f, -0.12f },
    { 2.60f, { 0.40f, 1.40f, 0.08f }, { 0.06f, 0.99f, -0.12f }, 85, 75, 0.10f, 0.80f, 0.2f, 0.5f, -0.04f },
    { 3.00f, { 0.10f, 1.66f, -0.02f }, { -0.50f, -0.55f, -0.67f }, 100, 85, 0.11f, 1.00f, 0.0f, 0.2f, 0.04f } };
constexpr int SwingKeys = static_cast<int>( sizeof( Swing ) / sizeof( Swing[0] ) );

/// The putting address (the stroke swings it as a pendulum).
const KeyS PuttAddress = { 0.0f, { 0.02f, 0.84f, 0.24f }, { 0, 0, 0 }, 0, 0, 0.0f, 0.0f, 1.0f, 1.0f, -0.05f };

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
    mb.tube( { 0, 0, 0 }, { 0, -0.27f, 0 }, 0.0115f, 8, { 40, 44, 50, 255 } );
    mb.tube( { 0, -0.27f, 0 }, { 0, -1.0f, 0 }, 0.0055f, 6, { 205, 210, 218, 255 } );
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

/** @return a cap: a soft dome with a peak towards +z */
Mesh buildCap()
{
    MeshBuilder mb;
    const int   rings = 5, segs = 16;
    for ( int i = 0; i < rings; ++i )
        for ( int j = 0; j < segs; ++j )
        {
            auto p = [&]( int ii, int jj )
            {
                const float th = 0.5f * Pi * ii / rings, ph = 2.0f * Pi * jj / segs;
                return Vector3{ std::sin( th ) * std::cos( ph ), std::cos( th ), std::sin( th ) * std::sin( ph ) };
            };
            const Vector3 a = p( i, j ), b = p( i, j + 1 ), c = p( i + 1, j ), d = p( i + 1, j + 1 );
            const Color   col = WHITE;
            mb.vertex( a, a, col ), mb.vertex( b, b, col ), mb.vertex( d, d, col );
            mb.vertex( a, a, col ), mb.vertex( d, d, col ), mb.vertex( c, c, col );
        }
    // The peak: a flat half disc in front, a little thick.
    for ( int j = 0; j < 10; ++j )
    {
        const float a0 = Pi * j / 10, a1 = Pi * ( j + 1 ) / 10;
        const Vector3 c = { 0, 0.02f, 0.6f };
        const Vector3 p0 = { std::cos( a0 ) * 0.9f, 0.0f, 0.55f + std::sin( a0 ) * 0.75f };
        const Vector3 p1 = { std::cos( a1 ) * 0.9f, 0.0f, 0.55f + std::sin( a1 ) * 0.75f };
        mb.triangle( c, p1, p0, { 230, 230, 230, 255 } );
        mb.triangle( c - Vector3{ 0, 0.05f, 0 }, p0 - Vector3{ 0, 0.05f, 0 }, p1 - Vector3{ 0, 0.05f, 0 }, { 200, 200, 200, 255 } );
    }
    return mb.build();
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
        m_body[b].addClips( dir + "anim_library2.glb", { "A_TPose", "Yes", "Idle_No_Loop" } );
        m_idle[b] = m_body[b].clip( "Idle_Loop" );
        m_tpose[b] = m_body[b].clip( "A_TPose" );
        m_joy[b] = m_body[b].clip( "Yes" );
        m_sad[b] = m_body[b].clip( "Idle_No_Loop" );
        if ( m_idle[b] < 0 || m_tpose[b] < 0 ) return false;
        for ( int i = 0; i < m_body[b].m_body.meshCount; ++i )
        {
            Texture2D &t = m_body[b].m_body.materials[m_body[b].m_body.meshMaterial[i]].maps[MATERIAL_MAP_ALBEDO].texture;
            if ( t.id > 0 )
            {
                GenTextureMipmaps( &t );
                SetTextureFilter( t, TEXTURE_FILTER_TRILINEAR );
            }
        }
    }
    m_shaft = buildShaft();
    for ( int k = 0; k < 4; ++k ) m_heads[k] = buildHead( k );
    m_cap = buildCap();
    m_ready = true;
    return true;
}

void Golfer::unload()
{
    if ( !m_ready ) return;
    for ( SkinModel &b : m_body ) UnloadModel( b.m_body );
    UnloadMesh( m_shaft );
    for ( Mesh &h : m_heads ) UnloadMesh( h );
    UnloadMesh( m_cap );
    m_ready = false;
}

namespace
{

/// Where the lead hand really ends at address (the IK cannot always reach the key's place with this body's arms).
constexpr Vector3 AddressHand = { 0.06f, 0.935f, 0.325f };
constexpr Vector3 PuttHand = { 0.05f, 0.92f, 0.23f };

}   // namespace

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
void Golfer::update( const SwingPoseS &pose, const CharacterS &golfer, float dt )
{
    if ( !m_ready ) return;
    m_time += dt;
    m_which = golfer.m_female ? 1 : 0;
    m_kind = std::clamp( pose.m_clubKind, 0, 3 );
    const SkinModel &m = m_body[m_which];
    std::vector<Transform> &P = m_posed;

    // The base: the symmetric T-pose with the idle clip's breathing mixed in.
    m.sample( m_tpose[m_which], 0.0f, P );
    {
        static thread_local std::vector<Transform> idle;
        m.sample( m_idle[m_which], m_time, idle );
        SkinModel::mix( P, idle, 0.45f );
    }
    const Vector3 ball = ballOffset( pose.m_clubLie, pose.m_putt );

    // The key pose for this moment.
    KeyS k;
    if ( pose.m_putt )
    {
        // A pendulum from the shoulders: back, through, a held follow-through.
        const float p = clampf( pose.m_phase, 0.0f, 3.0f ), top = clampf( pose.m_top, 0.15f, 1.0f );
        float       th;
        if ( p < 1.0f ) th = -0.42f * top * smooth01( p );
        else if ( p < 2.0f ) th = -0.42f * top * ( 1.0f - smooth01( p - 1.0f ) );
        else th = 0.5f * top * smooth01( p - 2.0f );
        k = PuttAddress;
        const Vector3 pivot = { 0.0f, 1.30f, 0.20f };
        const Vector3 d0 = Vector3Normalize( ball - k.m_hands );
        const Vector3 axis = Vector3Normalize( Vector3CrossProduct( { 1, 0, 0 }, pivot - k.m_hands ) );
        const Quaternion q = QuaternionFromAxisAngle( axis, -th );
        k.m_hands = pivot + Vector3RotateByQuaternion( k.m_hands - pivot, q );
        k.m_dir = Vector3RotateByQuaternion( d0, q );
        k.m_shoulders = th * RadToDeg * 0.25f;
    }
    else
    {
        const float top = clampf( pose.m_top, 0.25f, 1.0f );
        const float p = clampf( pose.m_phase, 0.0f, 3.0f );
        if ( p <= 1.0f )
            k = sampleSwing( p * top, ball );
        else if ( p <= 2.0f )
            k = mixKeys( sampleSwing( p, ball ), sampleSwing( top, ball ), 1.0f - smooth01( ( p - 1.0f ) / 0.45f ) );
        else
            k = sampleSwing( p, ball );
        // At address and impact the club points at the ball exactly.
        const float atBall = std::max( 1.0f - std::fabs( p ) / 0.12f, 1.0f - std::fabs( p - 2.0f ) / 0.12f );
        if ( atBall > 0.0f ) k.m_dir = Vector3Normalize( Vector3Lerp( k.m_dir, Vector3Normalize( ball - k.m_hands ), clampf( atBall, 0.0f, 1.0f ) ) );
    }

    // Hips, then the spine bent towards the ball and turned about itself, the head kept on the ball.
    const int pelvis = m.bone( "pelvis" ), spine = m.bone( "spine_01" ), neck = m.bone( "neck_01" ), head = m.head();
    const float bend = pose.m_putt ? 44.0f : lerpf( 42.0f, 38.0f, clampf( ( pose.m_clubLength - 0.9f ) / 0.22f, 0.0f, 1.0f ) );
    const float lean = bend * k.m_lean * DegToRad;
    const Vector3 pelvisAt = { k.m_weight, pose.m_putt ? 0.89f : lerpf( 0.93f, 0.86f, k.m_lean ), lerpf( -0.02f, -0.10f, k.m_lean ) };
    m.shift( P, pelvis, pelvisAt - P[pelvis].translation );
    const Quaternion hipQ = QuaternionFromAxisAngle( { 0, 1, 0 }, k.m_hips * DegToRad );
    m.turn( P, pelvis, hipQ, P[pelvis].translation );
    m.turn( P, spine, QuaternionInvert( hipQ ), P[spine].translation );
    {
        const Vector3 now = Vector3Normalize( P[neck].translation - P[spine].translation );
        const Vector3 want = Vector3Normalize( { k.m_tilt, std::cos( lean ), std::sin( lean ) } );
        m.turn( P, spine, QuaternionFromVector3ToVector3( now, want ), P[spine].translation );
        m.turn( P, spine, QuaternionFromAxisAngle( want, k.m_shoulders * DegToRad ), P[spine].translation );
        // The head: turned back onto the ball as far as it stays there, nodding down at it.
        const Quaternion back = QuaternionFromAxisAngle( want, -k.m_shoulders * DegToRad * k.m_look * 0.85f );
        m.turn( P, neck, back, P[neck].translation );
        const Vector3 side = Vector3Normalize( Vector3CrossProduct( { 0, 1, 0 }, want ) );
        (void)side;
        m.turn( P, neck, QuaternionFromAxisAngle( { 1, 0, 0 }, ( 18.0f * k.m_look + 4.0f ) * DegToRad ), P[neck].translation );
    }

    // Legs: the ankles on the ground, the stance wider for the long clubs; the right heel comes up in the finish.
    const float stance = pose.m_putt ? 0.15f : lerpf( 0.17f, 0.24f, clampf( ( pose.m_clubLength - 0.88f ) / 0.24f, 0.0f, 1.0f ) );
    const char *sides[2] = { "_l", "_r" };
    for ( int s = 0; s < 2; ++s )
    {
        const std::string sfx = sides[s];
        const float       sign = s == 0 ? 1.0f : -1.0f;
        const int thigh = m.bone( "thigh" + sfx ), calf = m.bone( "calf" + sfx ), foot = m.bone( "foot" + sfx ), toe = m.bone( "ball" + sfx );
        const float heel = s == 1 ? k.m_heel : 0.0f;
        const float ground = s == 0 ? pose.m_groundL : pose.m_groundR;
        const Vector3 target = { sign * stance + heel * 0.12f, 0.086f + ground + heel * 0.075f, -0.05f + heel * 0.02f };
        m.reach( P, thigh, calf, foot, target, { sign * 0.15f + heel * 0.5f, 0.0f, 1.0f } );
        const float   yaw = sign * ( s == 0 ? 18.0f : 8.0f ) * DegToRad + heel * 0.6f;
        const Vector3 along = Vector3Normalize( { std::sin( yaw ) * 0.896f, -0.445f - heel * 0.75f, std::cos( yaw ) * 0.896f } );
        const Vector3 now = Vector3Normalize( P[toe].translation - P[foot].translation );
        m.turn( P, foot, QuaternionFromVector3ToVector3( now, along ), P[foot].translation );
    }

    // Arms: the lead hand to its place, the trail hand below it on the grip; elbows down.
    const int upL = m.bone( "upperarm_l" ), loL = m.bone( "lowerarm_l" ), hL = m.bone( "hand_l" );
    const int upR = m.bone( "upperarm_r" ), loR = m.bone( "lowerarm_r" ), hR = m.bone( "hand_r" );
    m.reach( P, upL, loL, hL, k.m_hands, { 0.12f, -1.0f, -0.5f } );
    const Vector3 lead = P[hL].translation;
    if ( !pose.m_putt )
    {
        const float p = clampf( pose.m_phase, 0.0f, 3.0f );
        const float atBall = clampf( std::max( 1.0f - p / 0.12f, 1.0f - std::fabs( p - 2.0f ) / 0.12f ), 0.0f, 1.0f );
        if ( atBall > 0.0f ) k.m_dir = Vector3Normalize( Vector3Lerp( k.m_dir, Vector3Normalize( ball - lead ), atBall ) );
    }
    else
        k.m_dir = Vector3Normalize( Vector3Lerp( k.m_dir, Vector3Normalize( ball - lead ), clampf( 1.0f - std::fabs( Vector3Angle( k.m_dir, ball - k.m_hands ) ) * 3.0f, 0.0f, 1.0f ) ) );
    Vector3       dir = k.m_dir;
    // The club face looks where the shoulders do; the palms face each other across the grip.
    const float   sh = ( k.m_shoulders * 0.9f ) * DegToRad;
    const Vector3 face = orthogonal( { std::cos( sh ), 0.0f, -std::sin( sh ) }, dir, orthogonal( { 0, 0, 1 }, dir, { 1, 0, 0 } ) );
    m.reach( P, upR, loR, hR, lead + dir * 0.095f - face * 0.01f, { -0.12f, -1.0f, -0.5f } );
    auto handFrame = [&]( int hand, Vector3 &f, Vector3 &palm )
    {
        const int        mid = m.bone( hand == hL ? "middle_01_l" : "middle_01_r" );
        const Quaternion rel = QuaternionMultiply( P[hand].rotation, QuaternionInvert( m.bindPose( hand ).rotation ) );
        f = Vector3Normalize( P[mid].translation - P[hand].translation );
        palm = orthogonal( Vector3RotateByQuaternion( { 0, -1, 0 }, rel ), f, { 0, -1, 0 } );
    };
    for ( int hand : { hL, hR } )
    {
        Vector3 f, palm;
        handFrame( hand, f, palm );
        const Vector3 wantPalm = hand == hL ? face * -1.0f : face;
        const Vector3 wantF = Vector3Normalize( dir * 0.85f + wantPalm * -0.2f );
        m.turn( P, hand, frameTurn( f, palm, wantF, orthogonal( wantPalm, wantF, palm ) ), P[hand].translation );
        // The fingers closed round the grip.
        handFrame( hand, f, palm );
        const Vector3 axis = Vector3Normalize( Vector3CrossProduct( f, palm ) );
        const std::string sfx = hand == hL ? "_l" : "_r";
        for ( const char *finger : { "index", "middle", "ring", "pinky" } )
        {
            const float angles[3] = { 65.0f, 85.0f, 60.0f };
            for ( int j = 0; j < 3; ++j )
            {
                const int b = m.bone( std::string( finger ) + "_0" + std::to_string( j + 1 ) + sfx );
                if ( b >= 0 ) m.turn( P, b, QuaternionFromAxisAngle( axis, angles[j] * DegToRad ), P[b].translation );
            }
        }
        for ( int j = 2; j <= 3; ++j )
        {
            const int b = m.bone( "thumb_0" + std::to_string( j ) + sfx );
            if ( b >= 0 ) m.turn( P, b, QuaternionFromAxisAngle( axis, 35.0f * DegToRad ), P[b].translation );
        }
    }

    // A reaction: the clip over the swing's end.
    const float w = clampf( std::fabs( pose.m_react ), 0.0f, 1.0f );
    if ( w > 0.01f )
    {
        m_reactTime += dt;
        const int clip = pose.m_react > 0.0f ? m_joy[m_which] : m_sad[m_which];
        if ( clip >= 0 )
        {
            static thread_local std::vector<Transform> r;
            m.sample( clip, m_reactTime, r );
            SkinModel::mix( P, r, w );
            Vector3 f, palm;
            handFrame( hL, f, palm );
            dir = Vector3Normalize( Vector3Lerp( dir, f, w ) );
        }
    }
    else
        m_reactTime = 0.0f;

    // The club from the lead hand.
    {
        Vector3 f, palm;
        handFrame( hL, f, palm );
        const Vector3 X = orthogonal( palm * -1.0f, dir, face );
        const Vector3 Y = dir * -1.0f;
        const Vector3 Z = Vector3CrossProduct( X, Y );
        const Vector3 butt = P[hL].translation + palm * 0.022f + f * 0.03f - dir * 0.07f;
        const float   L = pose.m_clubLength;
        Matrix        c = MatrixIdentity();
        c.m0 = X.x, c.m1 = X.y, c.m2 = X.z;
        c.m4 = Y.x, c.m5 = Y.y, c.m6 = Y.z;
        c.m8 = Z.x, c.m9 = Z.y, c.m10 = Z.z;
        c.m12 = butt.x, c.m13 = butt.y, c.m14 = butt.z;
        m_clubAt = c;
        (void)L;
        m_head = butt + dir * drawnLength( pose.m_clubLie, pose.m_putt );
    }

    // The cap rides on the head.
    {
        const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    up = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
        const Vector3    fwd = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
        const Vector3    left = Vector3CrossProduct( up, fwd );
        const Vector3    c = P[head].translation + up * 0.105f + fwd * 0.012f;
        const float      s = 0.122f;
        Matrix           b = MatrixIdentity();
        b.m0 = left.x * s, b.m1 = left.y * s, b.m2 = left.z * s;
        b.m4 = up.x * s * 0.72f, b.m5 = up.y * s * 0.72f, b.m6 = up.z * s * 0.72f;
        b.m8 = fwd.x * s * 1.05f, b.m9 = fwd.y * s * 1.05f, b.m10 = fwd.z * s * 1.05f;
        b.m12 = c.x, b.m13 = c.y, b.m14 = c.z;
        m_capAt = b;
    }
    m.skin( P, m_bones );
}

void Golfer::draw( Renderer &r, const Matrix &world, const CharacterS &golfer ) const
{
    if ( !m_ready ) return;
    const SkinModel &m = m_body[m_which];
    r.setOutfit( golfer.m_shirt, golfer.m_trousers, golfer.m_shoes, golfer.m_skin );
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        if ( !m.m_skinned[i] ) continue;
        r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], m_bones.data(),
                       static_cast<int>( m_bones.size() ), world );
    }
    r.draw( m_cap, LitModeE::PLAIN, MatrixMultiply( m_capAt, world ), golfer.m_cap );
    // The shaft scaled to the club's length (its mesh is 1 m), the head at its end.
    const float  len = Vector3Distance( { m_clubAt.m12, m_clubAt.m13, m_clubAt.m14 }, m_head );
    const Matrix shaft = MatrixMultiply( MatrixScale( 1.0f, len, 1.0f ), m_clubAt );
    r.draw( m_shaft, LitModeE::PLAIN, MatrixMultiply( shaft, world ) );
    const Matrix head = MatrixMultiply( MatrixTranslate( 0.0f, -len, 0.0f ), m_clubAt );
    r.draw( m_heads[m_kind], LitModeE::PLAIN, MatrixMultiply( head, world ) );
}

}   // namespace evergreen
