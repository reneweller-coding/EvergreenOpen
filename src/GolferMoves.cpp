/**
 * @file GolferMoves.cpp
 * @brief Each character's own moves around the shared swing (see GolferPoses.h): the idle habit at address, the birdie
 *        celebration and the sweet "oh well" after a bad shot, with their faces. All procedural, cheap, kind.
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

using ExprS = Golfer::ExprS;

/** @return a sine of a frequency (Hz) at a time */
float wave( float t, float hz, float phase = 0.0f )
{
    return std::sin( 2.0f * Pi * hz * t + phase );
}

/** @return 0..1..0: a soft bump over [a, b] */
float bump( float t, float a, float b )
{
    if ( t <= a || t >= b ) return 0.0f;
    return 0.5f - 0.5f * std::cos( 2.0f * Pi * ( t - a ) / ( b - a ) );
}

/** @return the happy face of a celebration */
ExprS joy()
{
    ExprS e;
    e.m_shape = 1.0f, e.m_smile = 1.0f, e.m_mouthOpen = 0.8f, e.m_blush = 0.8f, e.m_browUp = 0.6f;
    return e;
}

/** @brief Arms hanging loose, the club down in the lead hand. */
void armsDown( StandS &s )
{
    s.m_lead = { 0.05f, -0.46f, 0.12f };
    s.m_leadDir = { 0.12f, -0.9f, 0.42f };
    s.m_trailAt = AnchorE::SHOULDER;
    s.m_trail = { -0.04f, -0.46f, 0.07f };
    s.m_trailF = { 0.0f, -1.0f, 0.1f };
    s.m_trailPalm = { 0.8f, 0.0f, 0.1f };
    s.m_curl = 0.3f;
}

}   // namespace

ExprS mixExpr( const ExprS &a, const ExprS &b, float w )
{
    if ( w <= 0.0f ) return a;
    ExprS r;
    r.m_open = lerpf( a.m_open, b.m_open, w );
    r.m_shape = lerpf( a.m_shape, b.m_shape, w );
    r.m_browUp = lerpf( a.m_browUp, b.m_browUp, w );
    r.m_worry = lerpf( a.m_worry, b.m_worry, w );
    r.m_smile = lerpf( a.m_smile, b.m_smile, w );
    r.m_mouthOpen = lerpf( a.m_mouthOpen, b.m_mouthOpen, w );
    r.m_round = lerpf( a.m_round, b.m_round, w );
    r.m_blush = lerpf( a.m_blush, b.m_blush, w );
    r.m_lookX = lerpf( a.m_lookX, b.m_lookX, w );
    r.m_lookY = lerpf( a.m_lookY, b.m_lookY, w );
    r.m_browAsym = lerpf( a.m_browAsym, b.m_browAsym, w );
    r.m_mouthSide = lerpf( a.m_mouthSide, b.m_mouthSide, w );
    return r;
}

HabitS habitPose( HabitE h, float t )
{
    HabitS s;
    ExprS &e = s.m_face;
    s.m_faceW = 1.0f;
    e.m_smile = 0.5f;
    switch ( h )
    {
    case HabitE::TUG_HAT:
    {
        // Two little tugs at the front of the hat, the head ducking into them.
        const float tug = bump( t, 0.45f, 0.85f ) + bump( t, 0.85f, 1.25f );
        s.m_hand = 1.0f, s.m_trailAt = AnchorE::HEAD;
        s.m_trail = { -0.34f, 0.52f - 0.16f * tug, 0.98f };
        s.m_trailF = { 0.25f, 1.0f, 0.35f }, s.m_trailPalm = { 0.2f, 0.1f, -1.0f }, s.m_curl = 0.55f;
        s.m_pitch = 6.0f - 5.0f * tug, s.m_yaw = -6.0f;
        e.m_shape = 0.5f * tug, e.m_smile = 0.6f, e.m_lookY = 0.3f, e.m_blush = 0.4f;
        break;
    }
    case HabitE::GLASSES:
    {
        // A fingertip pushes the glasses back up the nose; a satisfied little blink.
        const float push = bump( t, 0.5f, 1.2f );
        s.m_hand = 1.0f, s.m_trailAt = AnchorE::HEAD;
        s.m_trail = { -0.08f, -0.86f + 0.16f * push, 1.22f };
        s.m_trailF = { 0.12f, 1.0f, -0.25f }, s.m_trailPalm = { 0.0f, -0.2f, -1.0f }, s.m_curl = 0.6f;
        s.m_pitch = 6.0f, s.m_yaw = -4.0f;
        e.m_lookY = 0.25f, e.m_browUp = 0.3f * push, e.m_open = 1.0f - 0.8f * bump( t, 1.2f, 1.45f ), e.m_smile = 0.55f;
        break;
    }
    case HabitE::BOUNCE:
    {
        // Up on the toes and down, three times, too excited to stand still.
        const float b = std::max( 0.0f, wave( t, 2.4f, -1.2f ) ) * window( t, 0.1f, 1.7f, 0.2f );
        s.m_bounce = b, s.m_dip = -0.035f * b, s.m_squash = -0.03f * b, s.m_pitch = 4.0f;
        e.m_smile = 0.95f, e.m_mouthOpen = 0.45f, e.m_shape = 0.35f, e.m_blush = 0.6f;
        break;
    }
    case HabitE::BEARD:
    {
        // The hand strokes the beard down, twice, the eyes on the target, thinking it over.
        const float k = std::fmod( std::max( t - 0.35f, 0.0f ), 0.6f ) / 0.6f;
        s.m_hand = 1.0f, s.m_trailAt = AnchorE::HEAD;
        s.m_trail = { -0.10f, -0.80f - 0.24f * smooth01( k ), 1.02f };
        s.m_trailF = { 0.3f, 0.8f, 0.5f }, s.m_trailPalm = { 0.3f, 0.5f, -0.8f }, s.m_curl = 0.45f;
        s.m_pitch = 9.0f, s.m_yaw = 12.0f;
        e.m_lookX = 0.65f, e.m_lookY = 0.35f, e.m_browAsym = 0.55f, e.m_smile = 0.3f, e.m_mouthSide = 0.3f;
        break;
    }
    case HabitE::TUCK_HAIR:
    {
        // A strand tucked behind the ear, the head tilted to it, a shy little smile.
        const float k = smooth01( ( t - 0.4f ) / 0.8f );
        s.m_hand = 1.0f, s.m_trailAt = AnchorE::HEAD;
        s.m_trail = { -1.12f, -0.30f + 0.10f * k, 0.30f - 0.40f * k };
        s.m_trailF = { 0.15f, 1.0f, -0.25f }, s.m_trailPalm = { 1.0f, 0.0f, 0.1f }, s.m_curl = 0.3f;
        s.m_roll = -12.0f, s.m_pitch = 5.0f, s.m_yaw = -8.0f;
        e.m_lookX = -0.35f, e.m_lookY = 0.1f, e.m_smile = 0.6f, e.m_blush = 0.7f, e.m_shape = 0.3f;
        break;
    }
    case HabitE::NECK_ROLL:
    {
        // The head rolled round once, the shoulders up and dropped, the eyes shut.
        const float a = 2.0f * Pi * smooth01( ( t - 0.2f ) / 1.4f );
        s.m_roll = 16.0f * std::sin( a ), s.m_pitch = 6.0f - 10.0f * ( 0.5f - 0.5f * std::cos( a ) );
        s.m_shrug = 0.7f * bump( t, 0.1f, 0.9f );
        e.m_open = 0.12f, e.m_smile = 0.45f, e.m_browUp = 0.2f;
        break;
    }
    case HabitE::PAT_TUMMY:
    {
        // Pat, pat on the tummy, very content.
        const float pat = std::fabs( wave( t, 1.8f ) ) * window( t, 0.3f, 1.6f, 0.15f );
        s.m_hand = 1.0f, s.m_trailAt = AnchorE::BELLY;
        s.m_trail = { 0.0f, -0.04f, 0.05f + 0.04f * pat };
        s.m_trailF = { 0.85f, -0.2f, 0.1f }, s.m_trailPalm = { 0.0f, 0.0f, -1.0f }, s.m_curl = 0.15f;
        s.m_pitch = 4.0f, s.m_squash = 0.015f * pat;
        e.m_shape = 0.8f, e.m_smile = 0.95f, e.m_blush = 0.6f, e.m_mouthOpen = 0.2f;
        break;
    }
    case HabitE::WIND_FINGER:
    {
        // A finger up into the wind, the eyes up the line.
        s.m_hand = 1.0f, s.m_trailAt = AnchorE::SHOULDER;
        s.m_trail = { 0.0f, 0.48f, 0.22f };
        s.m_trailF = { 0.05f, 1.0f, 0.1f }, s.m_trailPalm = { 0.7f, 0.0f, 0.7f }, s.m_curl = 0.75f;
        s.m_pitch = 14.0f, s.m_yaw = 28.0f;
        e.m_lookX = 0.6f, e.m_lookY = 0.8f, e.m_browUp = 0.35f, e.m_smile = 0.2f, e.m_round = 0.6f, e.m_mouthOpen = 0.12f;
        break;
    }
    default: s.m_faceW = 0.0f; break;
    }
    return s;
}

StandS celebratePose( CelebrateE c, float t, const StandS &base )
{
    StandS s = base;
    BodyS &b = s.m_body;
    s.m_mood = 1.0f;
    switch ( c )
    {
    case CelebrateE::WOBBLE:
    {
        // A happy belly wobble from hip to hip, the club up high, the other hand waving.
        const float w = wave( t, 1.7f ), k = window( t, 0.0f, 99.0f, 0.3f );
        b.m_weight = 0.04f + 0.06f * w * k, b.m_hips = 26.0f + 14.0f * w * k, b.m_shoulders = 6.0f - 8.0f * w * k;
        b.m_headRoll = 10.0f * w * k, b.m_tilt = 0.06f * w * k, b.m_lean = 2.0f, b.m_headPitch = 10.0f;
        b.m_heel = 0.5f * std::max( 0.0f, w ) * k, b.m_heelL = 0.5f * std::max( 0.0f, -w ) * k;
        s.m_squash = 0.035f * wave( t, 3.4f ) * k;
        s.m_lead = { 0.10f, 0.42f, 0.10f }, s.m_leadDir = { 0.15f, 1.0f, 0.25f };
        s.m_trail = { -0.14f, 0.36f + 0.05f * w, 0.12f }, s.m_trailF = { -0.1f + 0.3f * w, 1.0f, 0.1f }, s.m_trailPalm = { 0, 0, 1 }, s.m_curl = 0.12f;
        break;
    }
    case CelebrateE::TWIRL:
    {
        // A twirl on her toes, arms out, then a little curtsy.
        const float spin = smooth01( ( t - 0.15f ) / 0.95f ), curtsy = window( t, 1.25f, 2.3f, 0.3f );
        b.m_spin = 360.0f * spin, b.m_bounce = window( t, 0.1f, 1.15f, 0.15f );
        b.m_hips = 0.0f, b.m_shoulders = 0.0f, b.m_weight = 0.0f, b.m_heel = 0.0f;
        b.m_pelvisY -= 0.05f * curtsy, b.m_lean = 4.0f + 8.0f * curtsy, b.m_headRoll = 12.0f * curtsy, b.m_headPitch = 8.0f - 10.0f * curtsy;
        b.m_kick = -0.0f, b.m_stance = 1.0f - 0.35f * curtsy;
        const float out = window( t, 0.05f, 1.2f, 0.2f );
        s.m_lead = Vector3Lerp( { 0.14f, -0.36f, 0.12f }, { 0.34f, -0.08f, 0.08f }, out ), s.m_leadDir = Vector3Lerp( { 0.3f, -0.9f, 0.2f }, { 0.6f, -0.5f, 0.3f }, out );
        s.m_trail = Vector3Lerp( { -0.14f, -0.36f, 0.14f }, { -0.34f, -0.05f, 0.08f }, out ), s.m_trailF = Vector3Lerp( { 0.0f, -1.0f, 0.3f }, { -1.0f, 0.2f, 0.1f }, out );
        s.m_trailPalm = { 0, -1, 0 }, s.m_curl = 0.1f;
        s.m_squash = -0.03f * b.m_bounce;
        break;
    }
    case CelebrateE::BOW:
    {
        // A deep, courteous bow, a hand on the tummy, the club held out to the side.
        const float k = window( t, 0.3f, 2.0f, 0.45f );
        b.m_hips = 6.0f, b.m_shoulders = 0.0f, b.m_weight = 0.0f, b.m_heel = 0.0f, b.m_stance = 0.65f;
        b.m_lean = 4.0f + 40.0f * k, b.m_pelvisZ = -0.01f - 0.05f * k, b.m_headPitch = 6.0f - 12.0f * k;
        s.m_lead = { 0.34f, -0.24f, 0.0f }, s.m_leadDir = { 0.4f, -0.85f, 0.15f };
        s.m_trailAt = AnchorE::BELLY, s.m_trail = { -0.02f, 0.02f, 0.04f }, s.m_trailF = { 0.9f, -0.1f, 0.1f }, s.m_trailPalm = { 0, 0, -1 }, s.m_curl = 0.2f;
        break;
    }
    case CelebrateE::HEEL_CLICK:
    {
        // Crouch, a jump with the heels clicked together to the side, a landing, then fist pumps.
        const float crouch = window( t, 0.0f, 0.32f, 0.12f ), air = t > 0.3f && t < 0.9f ? std::sin( Pi * ( t - 0.3f ) / 0.6f ) : 0.0f;
        const float click = window( t, 0.42f, 0.8f, 0.1f ), land = window( t, 0.88f, 1.1f, 0.08f );
        b.m_hips = 20.0f, b.m_shoulders = 10.0f, b.m_heel = 0.0f, b.m_lean = 4.0f, b.m_headPitch = 14.0f;
        b.m_pelvisY -= 0.07f * crouch + 0.05f * land, b.m_hop = 0.26f * air;
        b.m_stance = 1.0f - 0.82f * click, b.m_feetSide = -0.12f * click, b.m_bounce = click;
        s.m_squash = 0.06f * crouch - 0.07f * air + 0.07f * land;
        const float pump = t > 1.1f ? std::max( 0.0f, wave( t - 1.1f, 2.2f ) ) : 0.0f;
        b.m_hop += 0.05f * pump;
        s.m_lead = { 0.22f, 0.34f, 0.10f }, s.m_leadDir = { 0.4f, 0.8f, 0.2f };
        s.m_trail = { -0.14f, 0.34f + 0.06f * pump, 0.12f }, s.m_trailF = { 0.0f, 1.0f, 0.2f }, s.m_trailPalm = { 0.9f, 0, 0 }, s.m_curl = 1.0f;
        break;
    }
    case CelebrateE::STEP_DANCE:
    {
        // A little side-step dance, the club tapping like a cane, the other hand swinging along.
        const float w = wave( t, 1.1f ), k = window( t, 0.0f, 99.0f, 0.3f );
        b.m_weight = 0.06f * w * k, b.m_hips = 18.0f + 12.0f * w * k, b.m_shoulders = 4.0f - 10.0f * w * k, b.m_headRoll = 9.0f * w * k;
        b.m_heel = std::max( 0.0f, w ) * 0.8f * k, b.m_heelL = std::max( 0.0f, -w ) * 0.8f * k, b.m_pelvisY -= 0.025f * std::fabs( w ) * k;
        b.m_lean = 4.0f, b.m_headPitch = 8.0f;
        s.m_squash = 0.02f * std::fabs( wave( t, 2.2f ) ) * k;
        s.m_lead = { 0.12f, -0.30f, 0.30f }, s.m_leadDir = { 0.1f, -0.95f, 0.25f };
        s.m_trail = { -0.02f + 0.10f * w, -0.06f, 0.26f }, s.m_trailF = { 0.2f, 1.0f, 0.2f }, s.m_trailPalm = { 0, 0, 1 }, s.m_curl = 0.1f;
        break;
    }
    case CelebrateE::LEAP:
    {
        // Crouch, leap with a knee up and the fist high, land, and pull the fist down: "yes!"
        const float crouch = window( t, 0.0f, 0.27f, 0.1f ), air = t > 0.25f && t < 0.82f ? std::sin( Pi * ( t - 0.25f ) / 0.57f ) : 0.0f;
        const float land = window( t, 0.8f, 1.0f, 0.08f ), pull = window( t, 1.0f, 2.6f, 0.25f );
        b.m_hips = 22.0f, b.m_shoulders = 10.0f, b.m_heel = 0.0f, b.m_headPitch = 16.0f - 22.0f * pull;
        b.m_pelvisY -= 0.07f * crouch + 0.05f * land + 0.04f * pull, b.m_hop = 0.30f * air, b.m_kick = 0.7f * air, b.m_lean = 4.0f + 14.0f * pull;
        s.m_squash = 0.06f * crouch - 0.08f * air + 0.06f * land;
        s.m_lead = { 0.26f, 0.06f, -0.02f }, s.m_leadDir = { 0.6f, 0.3f, -0.6f };
        s.m_trail = Vector3Lerp( { -0.08f, 0.46f, 0.12f }, { -0.02f, -0.22f, 0.26f }, pull );
        s.m_trailF = Vector3Lerp( { 0.0f, 1.0f, 0.1f }, { 0.3f, 0.6f, 0.6f }, pull ), s.m_trailPalm = { 0.9f, 0, 0 }, s.m_curl = 1.0f;
        break;
    }
    case CelebrateE::LAUGH:
    {
        // Both fists up, the head back, a belly laugh shaking the shoulders.
        const float k = window( t, 0.0f, 99.0f, 0.3f ), sh = wave( t, 5.0f ) * k;
        b.m_shrug = 0.45f * k + 0.3f * sh, b.m_headPitch = 22.0f * k, b.m_lean = -8.0f * k, b.m_hips = 24.0f, b.m_shoulders = 6.0f;
        s.m_squash = 0.028f * sh;
        s.m_lead = { 0.16f, 0.38f, 0.12f }, s.m_leadDir = { 0.3f, 0.9f, 0.3f };
        s.m_trail = { -0.16f, 0.36f + 0.03f * sh, 0.12f }, s.m_trailF = { 0.0f, 1.0f, 0.2f }, s.m_trailPalm = { 0.9f, 0, 0 }, s.m_curl = 1.0f;
        break;
    }
    case CelebrateE::CHAMPION:
    {
        // The club held up over the head with both hands, pumped, up on the toes.
        const float k = window( t, 0.0f, 99.0f, 0.3f ), pump = std::max( 0.0f, wave( t, 1.6f ) ) * k;
        b.m_hips = 0.0f, b.m_shoulders = 0.0f, b.m_weight = 0.0f, b.m_heel = 0.0f, b.m_headPitch = 18.0f * k, b.m_lean = -2.0f;
        b.m_bounce = 0.6f * pump, b.m_pelvisY += 0.02f * pump;
        s.m_squash = -0.03f * pump;
        s.m_lead = { 0.22f, 0.44f + 0.05f * pump, 0.08f }, s.m_leadDir = { -0.55f, 0.83f, 0.05f };
        s.m_trailAt = AnchorE::CLUB, s.m_trail = { 0.30f, 0.0f, 0.0f }, s.m_trailF = { -0.1f, 1.0f, 0.2f }, s.m_trailPalm = { 0, 0, 1 }, s.m_curl = 0.9f;
        break;
    }
    default: break;
    }
    return s;
}

StandS ohWellPose( OhWellE o, float t, const StandS &base )
{
    StandS s = base;
    BodyS &b = s.m_body;
    s.m_mood = -0.3f;
    armsDown( s );
    b.m_hips = 25.0f, b.m_shoulders = 8.0f;
    switch ( o )
    {
    case OhWellE::SIGH:
    {
        // A big breath in, the shoulders up; then all of it out, slumping, eyes shut, a little smile.
        const float in = window( t, 0.05f, 0.95f, 0.35f ), out = smooth01( ( t - 0.9f ) / 0.5f );
        b.m_shrug = 0.9f * in * ( 1.0f - out ), b.m_lean = 4.0f + 12.0f * out, b.m_headPitch = 10.0f * in - 12.0f * out, b.m_headRoll = 9.0f * out;
        s.m_squash = -0.035f * in * ( 1.0f - out ) + 0.05f * out;
        break;
    }
    case OhWellE::CHEEK:
        // A hand to the cheek, the head leaning into it.
        s.m_trailAt = AnchorE::HEAD, s.m_trail = { -0.92f, -0.85f, 0.55f }, s.m_trailF = { 0.2f, 1.0f, 0.15f }, s.m_trailPalm = { 0.9f, 0.0f, -0.3f };
        s.m_curl = 0.15f, b.m_headRoll = -15.0f * window( t, 0.2f, 99.0f, 0.4f ), b.m_headPitch = 4.0f;
        break;
    case OhWellE::GLASSES:
    {
        // The glasses pushed up, then the hand to the chin, a slow wise nod.
        const float push = bump( t, 0.25f, 0.85f ), chin = smooth01( ( t - 0.9f ) / 0.4f );
        s.m_trailAt = AnchorE::HEAD;
        s.m_trail = Vector3Lerp( { -0.08f, -0.86f + 0.16f * push, 1.22f }, { -0.12f, -1.25f, 0.85f }, chin );
        s.m_trailF = Vector3Lerp( { 0.12f, 1.0f, -0.25f }, { 0.3f, 0.8f, 0.5f }, chin ), s.m_trailPalm = { 0.0f, 0.2f, -1.0f }, s.m_curl = 0.55f;
        b.m_headPitch = 4.0f - 8.0f * std::sin( 2.0f * Pi * std::max( t - 1.2f, 0.0f ) / 0.8f ) * window( t, 1.2f, 2.8f, 0.2f );
        break;
    }
    case OhWellE::KICK:
    {
        // A kick at the turf, a pout, then a shrug it off.
        const float k1 = bump( t, 0.25f, 0.75f ), k2 = bump( t, 0.9f, 1.3f ) * 0.6f;
        b.m_kick = k1 + k2, b.m_headPitch = -16.0f * window( t, 0.1f, 1.5f, 0.3f ), b.m_lean = 8.0f;
        b.m_shrug = 0.7f * bump( t, 1.5f, 2.4f );
        break;
    }
    case OhWellE::HEAD_SHAKE:
        // A hand on the heart, a gentle shake of the head: oh dear, never mind.
        s.m_trailAt = AnchorE::CHEST, s.m_trail = { -0.03f, 0.0f, 0.035f }, s.m_trailF = { 0.85f, 0.4f, 0.0f }, s.m_trailPalm = { 0, 0, -1 }, s.m_curl = 0.2f;
        b.m_headYaw = 12.0f * wave( t, 1.6f ) * window( t, 0.2f, 2.0f, 0.3f ), b.m_headRoll = 6.0f, b.m_headPitch = 2.0f;
        break;
    case OhWellE::PUFF:
    {
        // Cheeks full of air, the head back, then let it all out.
        const float k = window( t, 0.15f, 1.6f, 0.35f );
        b.m_headPitch = 20.0f * k, b.m_shrug = 0.5f * k, b.m_lean = -4.0f * k;
        s.m_squash = -0.03f * k + 0.03f * bump( t, 1.5f, 2.1f );
        s.m_lead = { 0.07f, -0.47f, 0.06f }, s.m_trail = { -0.07f, -0.47f, 0.04f };
        break;
    }
    case OhWellE::NECK_RUB:
        // Rubs the back of the neck, a sheepish grin.
        s.m_trailAt = AnchorE::HEAD, s.m_trail = { -0.40f + 0.16f * wave( t, 2.2f ), -0.95f, -0.90f };
        s.m_trailF = { 0.3f, 1.0f, 0.2f }, s.m_trailPalm = { 0.0f, 0.1f, 1.0f }, s.m_curl = 0.25f;
        b.m_headPitch = -10.0f, b.m_headRoll = 8.0f;
        break;
    case OhWellE::HANDS_HIPS:
        // A hand on the hip, a wry shake of the head.
        s.m_trailAt = AnchorE::BELLY, s.m_trail = { -0.20f, -0.05f, -0.10f }, s.m_trailF = { 0.3f, -0.5f, 0.7f }, s.m_trailPalm = { 1.0f, 0.0f, 0.0f };
        s.m_curl = 0.3f, b.m_headYaw = 9.0f * wave( t, 1.3f ) * window( t, 0.3f, 2.2f, 0.3f ), b.m_lean = -3.0f, b.m_hips = 32.0f;
        break;
    default: break;
    }
    return s;
}

StandS highFivePose( float t, const StandS &base )
{
    StandS s = base;
    BodyS &b = s.m_body;
    armsDown( s );
    // Facing the partner: the hand drawn back beside the head, then forward to theirs; both a little up on the way.
    const float back = smooth01( t / 0.22f ) * ( 1.0f - smooth01( ( t - 0.30f ) / ( FiveMeet - 0.30f ) ) );
    const float at = smooth01( ( t - 0.30f ) / ( FiveMeet - 0.30f ) ) * ( 1.0f - smooth01( ( t - FivePart ) / 0.35f ) );
    const float glad = smooth01( ( t - FivePart - 0.10f ) / 0.25f ), end = smooth01( ( t - 2.0f ) / 0.35f );
    b.m_weight = 0.0f, b.m_heel = 0.0f, b.m_hips = 0.0f, b.m_pelvisY = 0.935f - 0.02f * back;
    b.m_shoulders = -16.0f * back + 14.0f * at;   // the free shoulder back, then forward
    b.m_lean = 3.0f - 5.0f * back + 5.0f * at;
    b.m_headPitch = 5.0f + 3.0f * at, b.m_headRoll = -4.0f * at;
    // The lead hand with the club stays low, the club behind it (away from the partner).
    s.m_lead = { 0.14f, -0.38f, 0.02f }, s.m_leadDir = { 0.55f, -0.62f, -0.50f };
    const Vector3 rest = s.m_trail, up = { -0.24f, 0.20f, -0.06f };
    s.m_trail = Vector3Lerp( rest, up, std::max( back, smooth01( t / 0.22f ) * ( 1.0f - glad ) ) );
    s.m_trailF = Vector3Lerp( { 0.0f, -1.0f, 0.1f }, { 0.0f, 1.0f, 0.0f }, smooth01( t / 0.16f ) ), s.m_trailPalm = { 0.0f, 0.0f, 1.0f }, s.m_curl = 0.06f;
    // Two little hops for joy, the hand a fist before the chest (never before the face), then it comes down.
    const float   hop = t > 1.02f && t < 1.98f ? std::sin( ( t - 1.02f ) * 2.0f * Pi / 0.48f ) : 0.0f;
    const Vector3 fist = { -0.10f, -0.17f + 0.05f * hop, 0.20f };
    s.m_trail = Vector3Lerp( Vector3Lerp( s.m_trail, fist, glad ), rest, end );
    if ( glad > 0.0f )
    {
        s.m_trailF = Vector3Lerp( Vector3Lerp( { 0.0f, 1.0f, 0.0f }, { 0.25f, 0.85f, 0.45f }, glad ), { 0.0f, -1.0f, 0.1f }, end );
        s.m_trailPalm = Vector3Lerp( Vector3Lerp( { 0.0f, 0.0f, 1.0f }, { 0.75f, 0.0f, -0.65f }, glad ), { 0.8f, 0.0f, 0.1f }, end );
        s.m_curl = 0.06f + 0.94f * glad * ( 1.0f - end ) + 0.24f * end;
    }
    b.m_hop = 0.055f * std::max( 0.0f, hop );
    s.m_squash = hop < 0.0f ? -0.05f * hop : -0.025f * hop;
    s.m_mood = 1.0f;
    return s;
}

ExprS highFiveFace( float t )
{
    // Wide awake and looking forward to it, then happy arcs from the clap on.
    ExprS e;
    e.m_smile = 0.9f, e.m_mouthOpen = 0.35f, e.m_blush = 0.5f, e.m_browUp = 0.6f, e.m_lookY = 0.35f;
    return mixExpr( e, joy(), smooth01( ( t - FiveMeet + 0.08f ) / 0.12f ) );
}

ExprS celebrateFace( CelebrateE c, float t )
{
    ExprS e = joy();
    switch ( c )
    {
    case CelebrateE::WOBBLE: e.m_mouthOpen = 0.7f + 0.2f * wave( t, 3.4f ); break;
    case CelebrateE::TWIRL: e.m_mouthOpen = 0.45f, e.m_blush = 1.0f; break;
    case CelebrateE::BOW: e.m_mouthOpen = 0.15f, e.m_smile = 0.8f, e.m_browUp = 0.2f; break;
    case CelebrateE::HEEL_CLICK: e.m_mouthOpen = 1.0f; break;
    case CelebrateE::STEP_DANCE: e.m_mouthOpen = 0.4f, e.m_blush = 1.0f; break;
    case CelebrateE::LEAP: e.m_mouthOpen = t > 1.0f ? 0.5f : 1.0f, e.m_worry = t > 1.0f ? -0.6f : 0.0f; break;
    case CelebrateE::LAUGH: e.m_mouthOpen = 1.0f, e.m_shape = 1.0f; break;
    case CelebrateE::CHAMPION: e.m_mouthOpen = 0.85f; break;
    default: break;
    }
    return e;
}

ExprS ohWellFace( OhWellE o, float t )
{
    // Sad, but sweet about it: the base, then each one's own.
    ExprS e;
    e.m_open = 0.95f, e.m_browUp = 0.45f, e.m_worry = 0.95f, e.m_smile = 0.0f, e.m_blush = 0.4f;
    switch ( o )
    {
    case OhWellE::SIGH:
    {
        const float out = smooth01( ( t - 0.9f ) / 0.5f );
        e.m_open = lerpf( 1.05f, 0.1f, out ), e.m_lookY = 0.5f * ( 1.0f - out ), e.m_round = 0.8f * ( 1.0f - out ), e.m_mouthOpen = 0.2f * ( 1.0f - out );
        e.m_smile = -0.35f;
        break;
    }
    case OhWellE::CHEEK: e.m_lookX = -0.35f, e.m_lookY = 0.3f, e.m_blush = 0.7f, e.m_smile = -0.3f; break;
    case OhWellE::GLASSES: e.m_browAsym = 0.8f, e.m_worry = 0.3f, e.m_smile = 0.25f, e.m_mouthSide = 0.7f, e.m_lookY = 0.2f; break;
    case OhWellE::KICK:
    {
        const float over = smooth01( ( t - 1.5f ) / 0.4f );
        e.m_smile = lerpf( -0.65f, 0.5f, over ), e.m_mouthSide = 0.35f * ( 1.0f - over ), e.m_lookY = -0.7f * ( 1.0f - over ), e.m_worry = 0.6f;
        break;
    }
    case OhWellE::HEAD_SHAKE: e.m_shape = 0.6f, e.m_smile = 0.6f, e.m_worry = 0.45f, e.m_blush = 0.6f; break;
    case OhWellE::PUFF:
    {
        const float k = window( t, 0.15f, 1.6f, 0.3f );
        e.m_round = 1.0f * k, e.m_mouthOpen = lerpf( 0.3f, 0.03f, k ), e.m_open = lerpf( 0.9f, 0.15f, k ), e.m_blush = 0.4f + 0.6f * k;
        e.m_smile = 0.3f;
        break;
    }
    case OhWellE::NECK_RUB: e.m_smile = 0.5f, e.m_worry = 0.75f, e.m_mouthSide = 0.6f, e.m_lookX = -0.4f, e.m_lookY = -0.2f, e.m_blush = 0.6f; break;
    case OhWellE::HANDS_HIPS: e.m_smile = 0.4f, e.m_mouthSide = 0.85f, e.m_browAsym = 0.7f, e.m_worry = 0.25f, e.m_lookY = 0.15f; break;
    default: break;
    }
    return e;
}

}   // namespace pose

}   // namespace evergreen
