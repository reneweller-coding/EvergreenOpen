/**
 * @file CrowdActing.cpp
 * @brief What the spectators do (CrowdActing.h).
 * @author Rene Weller
 */
#include "CrowdActing.h"

#include "MathUtil.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr float CrowdEyes = 0.90f;      ///< the eyes' height, standing (size 1)
constexpr float CrowdHeadLow = 0.67f;   ///< ... sitting

/** @return 0 at the ends of 0..len, 1 between (up in a seconds, down in b) */
float within( float t, float len, float a, float b )
{
    return clampf( std::min( t / a, ( len - t ) / b ), 0.0f, 1.0f );
}

/** @return x eased */
float ease( float x )
{
    x = clampf( x, 0.0f, 1.0f );
    return x * x * ( 3.0f - 2.0f * x );
}

/** @return an angle in -pi .. pi */
float wrap( float a )
{
    return std::atan2( std::sin( a ), std::cos( a ) );
}

/** @return a value moving to where it wants */
float glide( float v, float to, float rate, float dt )
{
    return v + ( to - v ) * ( 1.0f - std::exp( -rate * dt ) );
}

}   // namespace

float CrowdActor::roll()
{
    m_dice = m_dice * 1664525u + 1013904223u;
    return static_cast<float>( ( m_dice >> 9 ) & 0x3fffu ) / 16384.0f;
}

void CrowdActor::start( const CrowdPersonS &p, CrowdPropE prop, float smile )
{
    *this = CrowdActor();
    m_who = p;
    m_prop = prop;
    m_rest = smile;
    m_dice = p.m_seed * 7919u + 31u;
    for ( int i = 0; i < 3; ++i ) roll();
    m_clock = roll() * 60.0f;
    m_beat = ( p.m_child ? 1.18f : 1.0f ) * ( 0.88f + 0.26f * roll() );
    m_blink = 1.0f + 3.0f * roll();
    m_gazeLeft = roll() * 3.0f;
    m_pose.m_hand[0] = { 0.17f, 0.40f, 0.06f }, m_pose.m_hand[1] = { -0.17f, 0.40f, 0.06f };
}

void CrowdActor::begin( CrowdCueE cue, float len, float strength )
{
    m_cue = cue, m_cueLen = len, m_strength = strength;
}

void CrowdActor::cue( CrowdCueE cue, float strength, float delay )
{
    strength = clampf( strength, 0.0f, 1.0f );
    float len = 1.4f + 2.6f * strength;
    m_nextLen = 0.0f;
    switch ( cue )
    {
    case CrowdCueE::CHEER:
        len = 1.7f + 1.0f * strength;
        m_next = CrowdCueE::CLAP, m_nextLen = 2.2f + 1.6f * strength;
        break;
    case CrowdCueE::GASP:
        len = 1.5f;
        m_next = CrowdCueE::SIGH, m_nextLen = 1.8f;
        break;
    case CrowdCueE::SIGH:
        len = 1.7f;
        m_next = CrowdCueE::CLAP, m_nextLen = 1.3f;   // never mind, well tried
        break;
    case CrowdCueE::DUCK: len = 1.9f; break;
    case CrowdCueE::WAVE: len = 1.8f; break;
    default: break;
    }
    begin( cue, len * ( 0.88f + 0.24f * roll() ), strength );
    m_cueAt = -delay - 0.05f - 0.30f * roll();
}

void CrowdActor::update( float dt, const CrowdSceneS &s )
{
    if ( dt <= 0.0f ) return;
    dt = std::min( dt, 0.1f );
    m_clock += dt;
    const CrowdPoseS was = m_pose;
    CrowdPoseS      &q = m_pose;
    m_calm = glide( m_calm, s.m_hush ? 1.0f : 0.0f, s.m_hush ? 9.0f : 3.0f, dt );
    const float lively = 1.0f - m_calm, t = m_clock;

    // ---- the cue ----
    if ( m_cueLen > 0.0f ) m_cueAt += dt;
    if ( m_cueLen > 0.0f && m_cueAt >= m_cueLen )
    {
        m_cueLen = 0.0f;
        if ( m_nextLen > 0.0f ) begin( m_next, m_nextLen, m_strength ), m_nextLen = 0.0f, m_cueAt = 0.0f;
    }
    if ( s.m_hush && m_cueLen > 0.0f && m_cueAt > 0.0f && m_cue != CrowdCueE::DUCK )
        m_cueLen = std::min( m_cueLen, m_cueAt + 0.25f ), m_nextLen = 0.0f;   // hush!
    const bool  on = m_cueLen > 0.0f && m_cueAt >= 0.0f;
    const float at = on ? m_cueAt : 0.0f, in = on ? ease( within( at, m_cueLen, 0.18f, 0.30f ) ) : 0.0f;
    const float clap = on && m_cue == CrowdCueE::CLAP ? in : 0.0f, cheer = on && m_cue == CrowdCueE::CHEER ? in : 0.0f,
                gasp = on && m_cue == CrowdCueE::GASP ? in : 0.0f, sigh = on && m_cue == CrowdCueE::SIGH ? in : 0.0f,
                duck = on && m_cue == CrowdCueE::DUCK ? in : 0.0f, wave = on && m_cue == CrowdCueE::WAVE ? in : 0.0f;
    m_clap = clap;

    // ---- where to look ----
    m_gazeLeft -= dt;
    if ( m_gazeLeft <= 0.0f )
    {
        const float r = roll();
        m_gazeAt = r < 0.52f ? 1 : r < 0.74f ? 0 : r < 0.90f ? 2 : 3;
        m_gazeLeft = m_gazeAt == 2 ? 1.2f + 1.2f * roll() : 2.0f + 3.0f * roll();
    }
    const int   gaze = s.m_flying ? 0
                       : s.m_done ? ( m_gazeAt == 2 ? 2 : 1 )
                       : s.m_hush ? ( m_gazeAt == 0 ? 0 : 1 )
                                  : m_gazeAt;
    const float eyeY = m_who.m_at.y + m_who.m_size * ( m_who.m_sits ? CrowdHeadLow : CrowdEyes );
    Vector3     target = gaze == 0   ? s.m_ball
                         : gaze == 3 ? s.m_pin
                                     : Vector3{ s.m_golfer.x, s.m_golfer.y + 0.95f, s.m_golfer.z };
    if ( gaze == 2 )
    {
        const float side = ( m_who.m_seed & 4u ) ? 1.0f : -1.0f;
        target = { m_who.m_at.x + std::sin( m_who.m_yaw + side * 1.25f ) * 1.0f, eyeY,
                   m_who.m_at.z + std::cos( m_who.m_yaw + side * 1.25f ) * 1.0f };
    }
    if ( on && ( m_cue == CrowdCueE::DUCK ) && at > 0.7f ) target = s.m_ball;
    const float dx = target.x - m_who.m_at.x, dz = target.z - m_who.m_at.z,
                flat = std::max( std::hypot( dx, dz ), 0.15f );
    const float want = clampf( wrap( std::atan2( dx, dz ) - m_who.m_yaw ), -2.0f, 2.0f );
    const float nod = clampf( -std::atan2( target.y - eyeY, flat ), -0.80f, 0.55f );
    // The body follows a far turn a little; the eyes are there first, the head comes after.
    q.m_turn = glide( q.m_turn, m_who.m_sits ? want * 0.15f : clampf( want * 0.45f, -0.75f, 0.75f ), 2.6f, dt );
    const float headWant = clampf( want - q.m_turn, -1.15f, 1.15f ), rate = s.m_flying ? 9.0f : 5.0f;
    q.m_headYaw = glide( q.m_headYaw, headWant, rate, dt );
    q.m_headPitch = glide( q.m_headPitch,
                           nod + 0.10f * sigh - 0.12f * cheer + 0.32f * duck * ( at < 0.6f ? 1.0f : 0.0f ), rate, dt );
    const float restYaw = clampf( ( want - q.m_turn - q.m_headYaw ) * 2.6f, -1.0f, 1.0f ),
                restPitch = clampf( ( q.m_headPitch - nod ) * 2.4f, -1.0f, 1.0f );
    q.m_look = { glide( q.m_look.x, restYaw, 22.0f, dt ), glide( q.m_look.y, restPitch, 22.0f, dt ) };
    const float ownTilt = std::sin( t * 0.37f + static_cast<float>( m_who.m_seed % 7u ) ) * 0.06f * lively;
    q.m_headRoll = glide( q.m_headRoll,
                          ownTilt + ( ( m_who.m_seed & 8u ) ? 0.26f : -0.26f ) * sigh +
                              0.10f * std::sin( t * 5.0f * m_beat ) * ( cheer + 0.35f * clap ),
                          7.0f, dt );

    // ---- the body ----
    const float hopT = t * 2.15f * m_beat, hop = std::fabs( std::sin( hopT * Pi ) );
    const float jumps = m_who.m_sits ? 0.0f
                                     : cheer * ( m_who.m_child ? 0.17f : 0.09f ) +
                                           ( m_who.m_child ? clap * 0.045f * m_strength : 0.0f );
    q.m_up = jumps * hop;
    const float sway = std::sin( t * 0.9f * m_beat ) * 0.030f * lively;
    q.m_lean.x = glide( q.m_lean.x, sway + 0.05f * std::sin( t * 3.4f * m_beat ) * ( cheer + 0.5f * wave ), 6.0f, dt );
    q.m_lean.y = glide( q.m_lean.y,
                        0.012f * std::sin( t * 0.7f + 1.0f ) * lively + ( s.m_flying ? 0.05f : 0.0f ) + 0.05f * gasp +
                            0.06f * sigh + ( at < 0.6f ? 0.32f : -0.04f ) * duck,
                        8.0f, dt );

    // ---- the hands ----
    const float sit = m_who.m_sits ? 1.0f : 0.0f;
    const int   habit = static_cast<int>( ( m_who.m_seed >> 5 ) % 4u );
    const float breath = std::sin( t * 1.6f ) * 0.004f;
    Vector3     l, r;
    if ( sit > 0.5f )
        l = { 0.13f, 0.400f, 0.17f }, r = { -0.13f, 0.400f, 0.17f };   // on the knees
    else if ( habit == 0 )
        l = { 0.035f, 0.485f + breath, 0.185f }, r = { -0.035f, 0.475f + breath, 0.190f };   // folded in front
    else if ( habit == 1 )
        l = { 0.172f, 0.470f + breath, 0.045f }, r = { -0.172f, 0.470f + breath, 0.045f };   // on the hips
    else
        l = { 0.185f, 0.375f, 0.035f }, r = { -0.185f, 0.375f, 0.035f };   // hanging
    Vector2 prop{};
    // A place by the face goes along with the head's turn.
    const float cy = std::cos( q.m_headYaw ), sy = std::sin( q.m_headYaw );
    auto        byFace = [cy, sy]( Vector3 v ) { return Vector3{ v.x * cy + v.z * sy, v.y, -v.x * sy + v.z * cy }; };
    // Clapping: the palms meet, apart faster than together.
    const float beat = t * ( 2.6f + 1.5f * m_strength ) * m_beat, saw = beat - std::floor( beat );
    const float gap =
        0.030f + ( 0.050f + 0.055f * m_strength ) * ( 0.5f - 0.5f * std::cos( 2.0f * Pi * std::pow( saw, 0.75f ) ) );
    const float ch = 0.575f + 0.050f * m_strength;
    const bool  free = m_prop == CrowdPropE::NONE;
    if ( free )
    {
        l = Vector3Lerp( l, { gap, ch, 0.245f }, clap ), r = Vector3Lerp( r, { -gap, ch - 0.015f, 0.245f }, clap );
        l = Vector3Lerp( l, { 0.255f + 0.03f * std::sin( t * 9.0f * m_beat ), 1.02f + 0.04f * hop, 0.06f }, cheer );
        r = Vector3Lerp( r, { -0.255f + 0.03f * std::sin( t * 9.0f * m_beat + 1.0f ), 1.02f + 0.04f * hop, 0.06f },
                         cheer );
        r = Vector3Lerp( r, { -0.255f + 0.075f * std::sin( t * 8.5f * m_beat ), 0.99f, 0.10f }, wave );
        r = Vector3Lerp( r, byFace( { -0.135f, 0.835f, 0.150f } ), gasp );
        r = Vector3Lerp( r, { 0.030f, 0.600f, 0.165f }, sigh );
    }
    else
    {
        // One hand carries: the other one does what it can, a flag is waved, an umbrella dances a little.
        Vector3 hold = { -0.170f, 0.560f, 0.190f }, lifted = { -0.225f, 0.90f, 0.130f };
        float   swing = 0.0f;
        switch ( m_prop )
        {
        case CrowdPropE::FLAG:
            hold = { -0.185f, 0.555f, 0.165f }, lifted = { -0.235f, 0.93f, 0.110f };
            swing = 0.10f * std::sin( t * 1.1f ) * lively;
            break;
        case CrowdPropE::CUP:
        {
            hold = { -0.105f, 0.575f, 0.205f }, lifted = { -0.200f, 0.74f, 0.200f };
            // A sip now and then.
            const float sip = std::fmod( t * 0.071f * m_beat, 1.0f ),
                        up = ease( within( ( sip - 0.86f ) * 14.0f, 1.9f, 0.5f, 0.5f ) ) * lively *
                             ( 1.0f - std::max( { clap, cheer, gasp, sigh, duck } ) );
            hold = Vector3Lerp( hold, byFace( { -0.030f, 0.795f, 0.225f } ), sip > 0.86f ? up : 0.0f );
            prop.y = sip > 0.86f ? -0.55f * up : 0.0f;
            break;
        }
        case CrowdPropE::UMBRELLA:
            hold = { -0.110f, 0.590f, 0.150f }, lifted = { -0.130f, 0.72f, 0.140f };
            prop = { 0.10f + 0.03f * std::sin( t * 0.8f ), 0.10f };
            break;
        case CrowdPropE::PAPER: hold = { -0.175f, 0.600f, 0.200f }, lifted = { -0.190f, 0.86f, 0.170f }; break;
        default: hold = { -0.195f, 0.500f, 0.190f }, lifted = { -0.215f, 0.80f, 0.170f }; break;
        }
        const float glad = std::max( { cheer, clap * ( m_prop == CrowdPropE::FLAG ? 1.0f : 0.35f ), wave } );
        if ( sit > 0.5f ) hold.z += 0.02f;
        r = Vector3Lerp( hold, lifted, glad );
        prop.x += swing + glad * ( m_prop == CrowdPropE::FLAG ? 0.62f * std::sin( t * 9.5f * m_beat )
                                                              : 0.14f * std::sin( t * 6.0f * m_beat ) );
        if ( m_prop == CrowdPropE::LANTERN || m_prop == CrowdPropE::PAPER )
            prop.x += 0.09f * std::sin( t * 2.1f ) * lively;
        // the free hand pats along, or goes up
        l = Vector3Lerp( l, { 0.060f + 0.5f * gap, 0.60f, 0.225f }, clap * 0.85f );
        l = Vector3Lerp( l, { 0.250f, 1.02f + 0.04f * hop, 0.06f }, cheer );
    }
    l = Vector3Lerp( l, byFace( { 0.135f, 0.835f, 0.150f } ), gasp );
    if ( duck > 0.0f && at < 0.75f )
    {
        l = Vector3Lerp( l, { 0.140f, 0.955f, 0.165f }, duck );
        if ( free ) r = Vector3Lerp( r, { -0.140f, 0.955f, 0.165f }, duck );
    }
    const float quick = clap > 0.3f ? 40.0f : 13.0f;
    for ( int k = 0; k < 2; ++k )
    {
        const Vector3 w = k ? r : l;
        Vector3      &h = q.m_hand[k];
        h = { glide( h.x, w.x, quick, dt ), glide( h.y, w.y, quick, dt ), glide( h.z, w.z, quick, dt ) };
    }
    q.m_prop = { glide( q.m_prop.x, prop.x, 20.0f, dt ), glide( q.m_prop.y, prop.y, 12.0f, dt ) };

    // ---- the face ----
    m_blink -= dt;
    float lids = 1.0f;
    if ( m_blink < 0.14f ) lids = m_blink > 0.05f ? 0.0f : 0.45f;
    if ( m_blink <= 0.0f ) m_blink = roll() < 0.15f ? 0.30f : 1.8f + 3.6f * roll();
    const float laugh = duck * ( at > 0.75f ? 1.0f : 0.0f ), fright = duck - laugh,
                glad = std::max( { cheer, laugh, clap * ( 0.35f + 0.5f * m_strength ) } );
    const float thrill = s.m_flying ? 1.0f : 0.0f;   // the ball is in the air
    q.m_eyes = lids * ( 1.0f + 0.12f * thrill + 0.20f * gasp );
    q.m_eyeShape = glide( q.m_eyeShape, glad > 0.55f ? 1.0f : fright > 0.4f ? 2.0f : 0.0f, 16.0f, dt );
    if ( fright <= 0.4f && q.m_eyeShape > 1.0f && glad <= 0.55f ) q.m_eyeShape = 0.0f;
    q.m_smile = glide( q.m_smile, m_rest + 0.35f * glad - 0.10f * thrill - 0.75f * sigh - 0.35f * gasp, 10.0f, dt );
    q.m_mouth = glide( q.m_mouth,
                       0.72f * cheer + 0.62f * laugh + 0.30f * clap * m_strength +
                           0.16f * thrill * ( ( m_who.m_seed & 16u ) ? 1.0f : 0.0f ),
                       12.0f, dt );
    q.m_round = glide( q.m_round, gasp > 0.3f || fright > 0.3f ? 1.0f : 0.0f, 14.0f, dt );
    if ( q.m_round > 0.3f ) q.m_mouth = std::max( q.m_mouth, 0.45f );
    q.m_brows = glide( q.m_brows, 0.45f * thrill + 0.90f * gasp + 0.55f * glad + 0.35f * m_calm, 9.0f, dt );
    q.m_worry = glide( q.m_worry, 0.85f * sigh + 0.55f * gasp + 0.12f * m_calm, 9.0f, dt );
    q.m_blush = glide( q.m_blush, 0.25f + 0.6f * glad, 4.0f, dt );
    m_stir = ( Vector3Distance( was.m_hand[0], q.m_hand[0] ) + Vector3Distance( was.m_hand[1], q.m_hand[1] ) +
               std::fabs( was.m_up - q.m_up ) ) /
             dt;

    if ( s.m_dog )
    {
        // A dog: the head as above, no hands; the tail wags, faster when people are happy.
        const float wag = std::max( { glad, thrill * 0.6f, 0.25f * lively } );
        q.m_hand[1] = { 0.0f, 0.075f, -0.165f }, q.m_hand[0] = {};
        q.m_prop = { 0.62f * std::sin( t * ( 5.0f + 9.0f * wag ) ) * ( 0.25f + 0.75f * wag ), 0.0f };
        q.m_up = glad > 0.6f ? 0.035f * hop : 0.0f;
        q.m_lean = { 0.0f, 0.0f };
        q.m_turn = glide( was.m_turn, clampf( want * 0.3f, -0.5f, 0.5f ), 2.0f, dt );
    }
}

}   // namespace evergreen
