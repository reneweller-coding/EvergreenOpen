/**
 * @file Critter_Tricks.cpp
 * @brief The tricks the companions show their friends (Friends.h), each fitted to the animal's body: what sits on its
 *        haunches keeps them in place, what rolls travels as far as it turns, what turns on the spot does so in little hops
 *        or steps. Also the companion asleep in its bed and on the terrace's stage. Presentation only.
 * @author Rene Weller
 */
#include "CompanionRig.h"

#include "Companion.h"
#include "CritterSculpt.h"
#include "Friends.h"
#include "MathUtil.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return 0..1..0: in over in seconds, out over out seconds before len */
float envelope( float at, float in, float out, float len )
{
    return smooth01( std::min( at / in, ( len - at ) / out ) );
}

/** @return 0..1 from a to b */
float ramp( float at, float a, float b )
{
    return smooth01( clampf( ( at - a ) / ( b - a ), 0.0f, 1.0f ) );
}

/** @brief A companion's numbers for the tricks. */
struct BodyS
{
    const QuadP *m_p;       ///< its proportions (null: the duck)
    int          m_k;       ///< which
    float        m_scale;   ///< its size
};

BodyS bodyOf( const CritterS &c )
{
    const int k = std::clamp( c.m_companion, 0, companionCount() - 1 );
    return { companionIsQuad( k ) ? &companionQuad( k ) : nullptr, k, c.m_scale };
}

/** @return a direction of the companion's own (x its left, z ahead) in the world */
Vector3 own( const CritterS &c, float x, float z )
{
    return { std::cos( c.m_yaw ) * x + std::sin( c.m_yaw ) * z, 0.0f,
             -std::sin( c.m_yaw ) * x + std::cos( c.m_yaw ) * z };
}

/** @brief The haunches' place (y, z) in the root's frame for a body tipped up by phi with its middle at (0, y). */
Vector2 haunch( const QuadP &p, float phi )
{
    const float hy = -p.m_body.y * 0.35f, hz = -p.m_body.z * p.m_hipHind;
    return { hy * std::cos( phi ) + hz * std::sin( phi ), -hy * std::sin( phi ) + hz * std::cos( phi ) };
}

/**
 * @brief Tips the body up over its hind legs, the haunches staying where they are.
 * @param[in,out] c      posed standing or sitting
 * @param[in]     p      its proportions
 * @param[in]     k      0 as posed .. 1 up
 * @param[in]     phi    how far up (rad)
 * @param[in]     hipY   the hips' height
 * @param[in]     thigh  the thighs' angle in the world (0 down, negative forward)
 * @param[in]     knee   the knees' angle
 */
void tipUp( CritterS &c, const QuadP &p, float k, float phi, float hipY, float thigh, float knee )
{
    NodeS        *n = c.m_pose;
    const float   was = -n[Q_BODY].m_rot.x;   // as posed
    const Vector2 h0 = haunch( p, was );
    const float   now = lerpf( was, phi, k );
    const Vector2 h1 = haunch( p, now );
    n[Q_BODY].m_pos.y = lerpf( n[Q_BODY].m_pos.y, hipY - h1.x, k );
    n[Q_BODY].m_pos.z += h0.y - h1.y;
    n[Q_BODY].m_rot.x = -now;
    for ( int i = 2; i < 4; ++i )
    {
        n[Q_FL + i].m_rot.x = lerpf( n[Q_FL + i].m_rot.x, thigh + now, k );
        n[Q_FLL + i].m_rot.x = lerpf( n[Q_FLL + i].m_rot.x, p.m_twoSeg ? knee : 0.0f, k );
    }
    n[Q_HEAD].m_rot.x += ( now - was ) * 0.88f;   // it looks ahead, not at the sky
    n[Q_TAIL].m_rot.x += ( now - was ) * 0.85f;
}

/** @brief Half shut, happy eyes. */
void happyEyes( CritterS &c, float k, float shut = 0.34f )
{
    const bool q = companionIsQuad( c.m_companion );
    for ( int i : { q ? static_cast<int>( Q_EYEL ) : static_cast<int>( D_EYEL ),
                    q ? static_cast<int>( Q_EYER ) : static_cast<int>( D_EYER ) } )
        c.m_pose[i].m_scale.y = std::min( c.m_pose[i].m_scale.y, lerpf( 1.0f, shut, k ) );
}

/** @brief The legs drawn in under a lying body. */
void foldLegs( CritterS &c, const QuadP &p, float k, float fore, float hind )
{
    NodeS *n = c.m_pose;
    for ( int i = 0; i < 4; ++i )
    {
        const bool f = i < 2;
        n[Q_FL + i].m_rot.x = lerpf( n[Q_FL + i].m_rot.x, f ? fore : hind, k );
        n[Q_FLL + i].m_rot.x = lerpf( n[Q_FLL + i].m_rot.x,
                                      !p.m_twoSeg ? 0.0f
                                      : f         ? ( fore > 0.0f ? -2.5f : 0.35f )
                                                  : 2.5f,
                                      k );
    }
}

/** @return the body's height over the ground when it lies turned by an angle (its section is an ellipse) */
float lying( const QuadP &p, float turn )
{
    return std::hypot( p.m_body.y * std::cos( turn ), p.m_body.x * std::sin( turn ) ) * 1.02f;
}

/** @return a node's place in its parent */
Matrix placed( const NodeS &n )
{
    const Matrix r = MatrixMultiply( MatrixMultiply( MatrixRotateX( n.m_rot.x ), MatrixRotateY( n.m_rot.y ) ),
                                     MatrixRotateZ( n.m_rot.z ) );
    return MatrixMultiply( MatrixMultiply( MatrixScale( n.m_scale.x, n.m_scale.y, n.m_scale.z ), r ),
                           MatrixTranslate( n.m_pos.x, n.m_pos.y, n.m_pos.z ) );
}

/**
 * @brief Whatever a trick did: no paw and no nose goes through the ground. A leg that is too long for its hip's height bends
 *        (a stubby one is drawn in), a head that is too low lifts its nose.
 * @param[in,out] c  posed
 * @param[in]     p  its proportions
 */
void onGround( CritterS &c, const QuadP &p )
{
    NodeS       *n = c.m_pose;
    const float  floor = -c.m_lift / std::max( c.m_scale, 0.01f ) - 0.004f;   // the paws' pads give a little
    const Matrix body = placed( n[Q_BODY] );
    for ( int i = 0; i < 4; ++i )
    {
        NodeS      &up = n[Q_FL + i], &lo = n[Q_FLL + i];
        const float thigh = up.m_rot.x, knee = lo.m_rot.x, high = up.m_scale.y;
        auto        paw = [&]( float k )
        {
            if ( p.m_twoSeg )
                up.m_rot.x = thigh - 1.2f * k, lo.m_rot.x = knee + 2.4f * k;
            else
                up.m_scale.y = high * ( 1.0f - 0.75f * k );
            const Matrix m = MatrixMultiply( MatrixMultiply( placed( lo ), placed( up ) ), body );
            return Vector3Transform( { 0.0f, -( p.m_twoSeg ? p.m_legLow : 0.0f ) - p.m_pawR * 0.5f, p.m_pawR * 0.3f },
                                     m )
                .y;   // its sole
        };
        if ( paw( 0.0f ) >= floor ) continue;
        float a = 0.0f, b = 1.0f;
        for ( int s = 0; s < 9; ++s )
        {
            const float k = 0.5f * ( a + b );
            ( paw( k ) < floor ? a : b ) = k;
        }
        paw( b );
    }
    const Vector3 hc = quadHeadCentre( p ), mouth = companionMouth( c.m_companion );
    for ( int s = 0; s < 6; ++s )
    {
        const Matrix  m = MatrixMultiply( placed( n[Q_HEAD] ), body );
        const Vector3 chin = Vector3Transform( { 0.0f, hc.y - p.m_head.y * 0.95f, hc.z }, m ),
                      nose = Vector3Transform( { 0.0f, mouth.y - p.m_head.y * 0.18f, mouth.z }, m );
        const float   deep = floor - std::min( chin.y, nose.y );
        if ( deep <= 0.0005f ) break;
        if ( nose.y < chin.y )
            n[Q_HEAD].m_rot.x -= deep / std::max( mouth.z, 0.02f );
        else
            n[Q_HEAD].m_pos.y += deep;
    }
}

// ---- The roll: out over the back to the left and home again ----

constexpr float RollDown = 0.45f, RollTime = 1.05f, RollRest = 0.3f, RollUp = 0.5f;

/** @return the roll's turn at a time (0 .. 2 pi .. 0) */
float rollTurn( float at )
{
    const float a = ramp( at, RollDown, RollDown + RollTime ),
                b = ramp( at, RollDown + RollTime + RollRest, RollDown + 2.0f * RollTime + RollRest );
    return 2.0f * Pi * ( a - b );
}

/** @return how far a body that rolled by an angle has come (model units) */
float rollWay( const QuadP &p, float turn )
{
    return -turn * 0.5f * ( p.m_body.x + p.m_body.y );
}

// ---- The hedgehog's peekaboo ----

/** @return how far the hedgehog is curled up in "Kuckuck" (0 .. 1) */
float ballShut( float at, float len )
{
    const float peek =
        envelope( at - 1.15f, 0.2f, 0.2f, 0.65f ) * 0.8f + envelope( at - 2.1f, 0.2f, 0.2f, 0.65f ) * 0.9f;
    return envelope( at, 0.45f, 0.5f, len ) * ( 1.0f - peek );
}

/** @return ... and how far it has rolled over its nose, so that the prickles cover its face; it rocks a little (rad) */
float ballTurn( float at, float len )
{
    return 1.35f * ballShut( at, len ) +
           0.22f * std::sin( at * 7.0f ) * std::exp( -at * 0.7f ) * envelope( at, 0.45f, 0.5f, len );
}

// ---- The belly rub: over onto the back, and home again ----

/** @return the turn at a time (0 .. nearly pi .. 0) */
float bellyTurn( float at, float len )
{
    return Pi * 0.94f * ( ramp( at, 0.45f, 1.05f ) - ramp( at, len - 1.1f, len - 0.5f ) );
}

// ---- The somersault: the hedgehog's ball rolls forward and back ----

/** @return the turn at a time (0 .. 2 pi .. 0) */
float tumbleTurn( float at )
{
    return 2.0f * Pi * ( ramp( at, 0.5f, 1.35f ) - ramp( at, 1.65f, 2.5f ) );
}

/** @brief The two-beat of a dance: which foot is up (-1 .. 1) and the hops. */
float beatOf( float at, float rate )
{
    return std::sin( Pi * at * rate );
}

/** @brief A body dancing on its hind legs: how fast its feet tap, how it turns and sways. */
struct DanceS
{
    float m_rate;   ///< taps a second
    float m_turn;   ///< whole turns in the dance
    float m_sway;   ///< to the sides (rad)
    float m_phi;    ///< how upright (rad)
    float m_hop;    ///< hops (m, model units)
};

DanceS danceOf( int k )
{
    switch ( static_cast<CompanionE>( k ) )
    {
    case CompanionE::BADGER: return { 3.2f, 0.0f, 0.2f, 1.2f, 0.0f };   // it only sways, left and right
    case CompanionE::FOX_CUB: return { 5.0f, 2.0f, 0.07f, 1.22f, 0.018f };
    case CompanionE::HEDGEHOG: return { 5.5f, 3.0f, 0.05f, 1.15f, 0.012f };
    default: return { 4.4f, 1.0f, 0.12f, 1.22f, 0.012f };
    }
}

constexpr float DanceUp = 0.45f, DanceDown = 0.5f;   ///< seconds to get up on two legs and down again

/** @brief Crumbs, a flower: where the ground under a point of the companion is. */
Vector3 ground( const CritterS &c, float x, float z )
{
    const Vector3 d = own( c, x * c.m_scale, z * c.m_scale );
    return { c.m_pos.x + d.x, c.m_pos.y - c.m_lift, c.m_pos.z + d.z };
}

/** @return the frame crosses a moment */
bool crossed( float at, float dt, float moment )
{
    return at >= moment && at - dt < moment;
}

}   // namespace

float companionTrickLen( int companion, int heart )
{
    switch ( friendTrick( companion, heart ).m_trick )
    {
    case TrickE::PAW: return 3.0f;
    case TrickE::BEG: return 3.4f;
    case TrickE::ROLL: return RollDown + 2.0f * RollTime + RollRest + RollUp;
    case TrickE::BRING: return 3.6f;
    case TrickE::DANCE: return 4.2f;
    case TrickE::GREET: return 2.6f;
    case TrickE::DIG: return 3.0f;
    case TrickE::BELLY: return 4.8f;
    case TrickE::CHASE: return 3.8f;
    case TrickE::POUNCE: return 3.0f;
    case TrickE::BALL: return 3.6f;
    case TrickE::TUMBLE: return 3.1f;
    case TrickE::WAVE: return 2.8f;
    case TrickE::BOW: return 2.6f;
    case TrickE::FLUTTER: return 2.2f;
    case TrickE::WADDLE: return 3.8f;
    case TrickE::RUB: return 2.8f;
    case TrickE::BUCK: return 2.3f;
    case TrickE::TWIST: return 1.9f;
    case TrickE::RING: return 3.4f;
    }
    return 2.0f;
}

bool companionTrickSits( int companion, int heart )
{
    const TrickE t = friendTrick( companion, heart ).m_trick;
    return t == TrickE::PAW || t == TrickE::BEG;
}

bool companionTrickBrings( int companion, int heart )
{
    return friendTrick( companion, heart ).m_trick == TrickE::BRING;
}

float companionTrickReach( int companion, int heart )
{
    const float s = companionScale( companion );
    switch ( friendTrick( companion, heart ).m_trick )
    {
    case TrickE::ROLL: return std::fabs( rollWay( companionQuad( companion ), 2.0f * Pi ) ) * s;
    case TrickE::BELLY: return std::fabs( rollWay( companionQuad( companion ), Pi ) ) * s;
    case TrickE::TUMBLE: return 2.0f * Pi * ( companionQuad( companion ).m_body.y * 1.25f + 0.02f ) * s;
    case TrickE::RING: return 0.64f;
    default: return 0.0f;
    }
}

void companionTrickMove( CritterS &c, int heart, float at, float dt )
{
    const BodyS  b = bodyOf( c );
    const float  len = companionTrickLen( b.m_k, heart );
    const TrickE t = friendTrick( b.m_k, heart ).m_trick;
    const float  was = std::max( 0.0f, at - dt );
    auto         shift = [&]( float dx, float dz )
    {
        const Vector3 d = own( c, dx * b.m_scale, dz * b.m_scale );
        c.m_pos.x += d.x;
        c.m_pos.z += d.z;
    };
    c.m_lift = 0.0f;
    c.m_airK = -1.0f;
    c.m_carry = t == TrickE::BRING && at < 2.55f
                    ? ( b.m_k == static_cast<int>( CompanionE::HEDGEHOG ) ? FX_LEAF : FX_FLOWER )
                    : 0;
    switch ( t )
    {
    case TrickE::ROLL: shift( rollWay( *b.m_p, rollTurn( at ) ) - rollWay( *b.m_p, rollTurn( was ) ), 0.0f ); break;
    case TrickE::BELLY:
        shift( rollWay( *b.m_p, bellyTurn( at, len ) ) - rollWay( *b.m_p, bellyTurn( was, len ) ), 0.0f );
        break;
    case TrickE::TUMBLE:
        shift( 0.0f, ( tumbleTurn( at ) - tumbleTurn( was ) ) * ( b.m_p->m_body.y * 1.25f + 0.02f ) );
        break;
    case TrickE::BALL:
        shift( 0.0f, ( ballTurn( at, len ) - ballTurn( was, len ) ) * ( b.m_p->m_body.y * 1.25f + 0.02f ) );
        break;
    case TrickE::DANCE:
    {
        const DanceS d = danceOf( b.m_k );
        auto         turned = [&]( float x )
        {
            // it turns with the hops only: between two taps, not while both feet stand
            const float a = clampf( ( x - DanceUp ) / ( len - DanceUp - DanceDown ), 0.0f, 1.0f );
            const float taps = std::max( 1.0f, std::round( d.m_rate * ( len - DanceUp - DanceDown ) ) ), u = a * taps;
            return ( std::floor( u ) + smooth01( ( u - std::floor( u ) - 0.25f ) / 0.6f ) ) / taps * d.m_turn * 2.0f *
                   Pi;
        };
        c.m_yaw += turned( at ) - turned( was );
        const float up = envelope( at, DanceUp, DanceDown, len );
        c.m_lift = d.m_hop * b.m_scale * up * std::fabs( beatOf( at - DanceUp, d.m_rate ) );
        break;
    }
    case TrickE::CHASE:
        if ( at < 2.1f )
        {
            // round after its own tail: the feet patter round with it
            const float rate = 7.6f * envelope( at, 0.35f, 0.4f, 2.1f );
            c.m_yaw += rate * dt;
            c.m_phase += rate * dt * 0.36f;
            c.m_gait = std::min( 1.0f, rate / 4.0f );
        }
        break;
    case TrickE::POUNCE:
        if ( at > 0.95f && at < 1.55f )
        {
            c.m_airK = ( at - 0.95f ) / 0.6f;
            c.m_lift = 0.3f * std::sin( Pi * c.m_airK );
        }
        break;
    case TrickE::FLUTTER:
        if ( at > 0.35f && at < 1.75f )
        {
            // up with strong beats, down slowly on spread wings
            const float u = ( at - 0.35f ) / 1.4f;
            c.m_airK = u;
            c.m_lift = 0.42f * ( u < 0.35f ? std::sin( 0.5f * Pi * u / 0.35f )
                                           : 0.5f + 0.5f * std::cos( Pi * ( u - 0.35f ) / 0.65f ) );
        }
        break;
    case TrickE::BUCK:
    {
        // two bucks
        const float u = std::fmod( std::max( 0.0f, at - 0.2f ), 0.95f );
        if ( at > 0.2f && at < 2.1f && u > 0.2f && u < 0.7f )
        {
            c.m_airK = ( u - 0.2f ) / 0.5f;
            c.m_lift = 0.15f * std::sin( Pi * c.m_airK );
        }
        break;
    }
    case TrickE::TWIST:
        if ( at > 0.4f && at < 1.15f )
        {
            c.m_airK = ( at - 0.4f ) / 0.75f;
            c.m_lift = 0.4f * std::sin( Pi * c.m_airK );
        }
        c.m_yaw += 2.0f * Pi * ( ramp( at, 0.45f, 1.1f ) - ramp( was, 0.45f, 1.1f ) );
        break;
    case TrickE::RING:
    {
        // a round of 0.3 m to its left, one lap: the way along the ring moves the feet
        constexpr float R = 0.3f;
        const float     a = ramp( at, 0.15f, 2.5f ), a0 = ramp( was, 0.15f, 2.5f ), turn = 2.0f * Pi * ( a - a0 );
        c.m_yaw += 0.5f * turn;
        const Vector3 d = own( c, 0.0f, turn * R );
        c.m_pos.x += d.x, c.m_pos.z += d.z;
        c.m_yaw += 0.5f * turn;
        c.m_phase += turn * R / ( 1.5f * b.m_p->m_stride * b.m_scale );
        c.m_gait = dt > 0.0f ? clampf( turn * R / dt / 0.45f, 0.0f, 1.0f ) : 0.0f;
        if ( at > 2.6f && at < 3.1f )
        {
            c.m_airK = ( at - 2.6f ) / 0.5f;
            c.m_lift = 0.15f * std::sin( Pi * c.m_airK );
        }
        break;
    }
    case TrickE::WADDLE:
    {
        const float e = envelope( at, 0.3f, 0.4f, len );
        c.m_phase += 1.35f * e * dt;   // steps on the spot, turning with them
        c.m_yaw += 0.55f * std::cos( 2.0f * Pi * at / 1.9f ) * e * dt * 2.0f;
        break;
    }
    default: break;
    }
}

namespace
{

/** @brief A quadruped's trick over its standing or sitting pose. */
void quadTrick( CritterS &c, const BodyS &b, TrickE t, float at, float len, float dt )
{
    const QuadP &p = *b.m_p;
    NodeS       *n = c.m_pose;
    float        tailUp = 0.45f, wag = 0.5f, rate = 12.0f, droop = 0.0f, alert = 0.5f;
    if ( b.m_k == static_cast<int>( CompanionE::LAMB ) ) tailUp = 0.2f, wag = 0.6f, rate = 14.0f;
    if ( b.m_k == static_cast<int>( CompanionE::BADGER ) ) tailUp = 0.1f, wag = 0.3f;
    if ( b.m_k == static_cast<int>( CompanionE::FOX_CUB ) ) tailUp = 0.25f, wag = 0.4f;
    switch ( t )
    {
    case TrickE::PAW:
    {
        // the left paw up and shaken; the weight goes over to the other side, the head tips
        const float e = envelope( at, 0.45f, 0.45f, len ) * c.m_sit,
                    shake = std::sin( at * 9.0f ) * ramp( at, 0.6f, 0.9f );
        n[Q_FL].m_rot.x -= ( 1.45f + 0.16f * shake ) * e;
        n[Q_FLL].m_rot.x += ( 0.5f - 0.1f * shake ) * e;
        n[Q_FL].m_rot.z += 0.1f * e;
        n[Q_HEAD].m_rot.z -= 0.24f * e;
        n[Q_HEAD].m_rot.x -= 0.08f * e;
        wag = 0.7f, rate = 17.0f;
        break;
    }
    case TrickE::BEG:
    {
        // up on the haunches, the paws hanging before the chest, a little balancing
        const float e = envelope( at, 0.55f, 0.6f, len ) * c.m_sit, bal = std::sin( at * 4.2f );
        tipUp( c, p, e, 1.3f, p.legLen() * 0.42f, -1.3f, 2.5f );
        n[Q_BODY].m_rot.z += 0.035f * e * bal;
        n[Q_HEAD].m_rot.z -= 0.05f * e * bal;
        for ( int i = 0; i < 2; ++i )
        {
            n[Q_FL + i].m_rot.x = lerpf( n[Q_FL + i].m_rot.x, -0.85f + 0.12f * std::sin( at * 6.0f + i * 1.4f ), e );
            n[Q_FLL + i].m_rot.x = lerpf( n[Q_FLL + i].m_rot.x, 1.5f, e );
        }
        wag = 0.4f, rate = 15.0f, alert = 1.0f;
        break;
    }
    case TrickE::ROLL:
    case TrickE::BELLY:
    {
        const bool  belly = t == TrickE::BELLY;
        const float turn = belly ? bellyTurn( at, len ) : rollTurn( at );
        const float down = belly ? envelope( at, 0.42f, 0.45f, len ) : envelope( at, 0.42f, RollUp * 0.9f, len );
        const float over = 0.5f - 0.5f * std::cos( turn );   // 1 on the back
        n[Q_BODY].m_pos.y = lerpf( n[Q_BODY].m_pos.y, lying( p, turn ), down );
        n[Q_BODY].m_rot.x = lerpf( n[Q_BODY].m_rot.x, 0.0f, down );
        n[Q_BODY].m_rot.z = turn;
        foldLegs( c, p, down, 1.35f, -1.3f );
        // the head comes down into the body's line, so that it rolls along with it
        const float hc = p.m_neckY * p.m_body.y + quadHeadCentre( p ).y;
        n[Q_HEAD].m_pos.y -= hc * 0.86f * down;
        n[Q_HEAD].m_pos.z += p.m_head.z * 0.25f * down;
        n[Q_BODY].m_pos.y += std::max( 0.0f, p.m_head.y * 0.9f - lying( p, turn ) ) * down;
        n[Q_HEAD].m_rot.x = lerpf( n[Q_HEAD].m_rot.x, 0.05f, down );
        n[Q_HEAD].m_rot.y *= 1.0f - down;
        if ( belly )
        {
            // on its back: the paws in the air, wriggling while its belly is tickled
            const float w = over * envelope( at - 0.9f, 0.3f, 0.3f, len - 2.0f );
            n[Q_BODY].m_rot.z += 0.13f * w * std::sin( at * 8.0f );
            n[Q_BODY].m_rot.y += 0.07f * w * std::sin( at * 8.0f + 0.9f );
            n[Q_HEAD].m_rot.y += 0.35f * w * std::sin( at * 4.0f );
            for ( int i = 0; i < 4; ++i )
                n[Q_FL + i].m_rot.x = lerpf(
                    n[Q_FL + i].m_rot.x, ( i < 2 ? -0.35f : 0.35f ) + 0.45f * std::sin( at * 10.0f + i * 1.7f ), w );
            for ( int i = 0; i < 4; ++i ) n[Q_FL + i].m_rot.z += ( i % 2 ? -0.28f : 0.28f ) * w;
        }
        else
            for ( int i = 0; i < 4; ++i ) n[Q_FL + i].m_rot.x *= 1.0f - 0.35f * over * down;
        happyEyes( c, down );
        tailUp = lerpf( tailUp, 0.0f, down ), wag = belly ? 0.5f : 0.15f, droop = 0.2f * down, alert = 0.0f;
        break;
    }
    case TrickE::BRING:
    {
        // proudly held up, then laid down; a look up at the golfer
        const float show = envelope( at, 0.3f, 0.3f, 2.0f ), down = envelope( at - 1.9f, 0.5f, 0.45f, 1.2f );
        n[Q_HEAD].m_rot.x -= 0.22f * show;
        n[Q_HEAD].m_rot.z += 0.16f * show * std::sin( at * 3.2f );
        const float reach = p.m_twoSeg ? 1.0f : 0.7f;
        n[Q_BODY].m_rot.x += 0.36f * reach * down;
        n[Q_BODY].m_pos.y -= 0.24f * p.legLen() * down;
        for ( int i = 0; i < 2; ++i )
        {
            n[Q_FL + i].m_rot.x -= ( 0.36f * reach + 0.5f ) * down;
            n[Q_FLL + i].m_rot.x += p.m_twoSeg ? 0.9f * down : 0.0f;
        }
        for ( int i = 2; i < 4; ++i ) n[Q_FL + i].m_rot.x -= 0.36f * reach * down;
        n[Q_HEAD].m_rot.x += 0.55f * down;
        n[Q_HEAD].m_rot.z -= 0.2f * ramp( at, 2.9f, 3.2f ) * ( 1.0f - ramp( at, 3.4f, len ) );
        if ( crossed( at, dt, 2.55f ) )
            companionPuff(
                c, ground( c, 0.0f, p.m_body.z * p.m_neckZ + p.m_head.z * 2.4f ) + Vector3{ 0, 0.012f * b.m_scale, 0 },
                {}, b.m_scale, 9.0f, b.m_k == static_cast<int>( CompanionE::HEDGEHOG ) ? FX_LEAF : FX_FLOWER, c.m_yaw );
        wag = 0.75f, rate = 17.0f, tailUp += 0.2f;
        break;
    }
    case TrickE::DANCE:
    {
        const DanceS d = danceOf( b.m_k );
        const float  e = envelope( at, DanceUp, DanceDown, len ), beat = beatOf( at - DanceUp, d.m_rate ),
                     sway = beatOf( at - DanceUp, d.m_rate * 0.5f );
        tipUp( c, p, e, d.m_phi, p.legLen() * 0.96f, 0.0f, 0.0f );
        n[Q_BODY].m_rot.z += d.m_sway * e * sway;
        n[Q_HEAD].m_rot.z -= d.m_sway * 1.3f * e * sway;
        for ( int i = 2; i < 4; ++i )
        {
            // tap, tap: one foot after the other
            const float up = e * std::max( 0.0f, i == 2 ? beat : -beat );
            n[Q_FL + i].m_rot.x -= 0.6f * up;
            n[Q_FLL + i].m_rot.x += p.m_twoSeg ? 1.0f * up : 0.0f;
        }
        for ( int i = 0; i < 2; ++i )
        {
            const float s = i == 0 ? sway : -sway;
            n[Q_FL + i].m_rot.x = lerpf( n[Q_FL + i].m_rot.x, -1.05f - 0.55f * s, e );
            n[Q_FL + i].m_rot.z += ( i == 0 ? 0.35f : -0.35f ) * e;
            n[Q_FLL + i].m_rot.x = lerpf( n[Q_FLL + i].m_rot.x, p.m_twoSeg ? 0.7f : 0.0f, e );
        }
        happyEyes( c, e, 0.45f );
        wag = 0.6f, rate = 18.0f, alert = 1.0f;
        break;
    }
    case TrickE::GREET:
    {
        // the nose up, sniff sniff; then two nudges
        const float e = envelope( at, 0.4f, 0.4f, len ), sn = e * ( 1.0f - ramp( at, 1.2f, 1.5f ) );
        const float nudge =
            std::pow( std::max( 0.0f, std::sin( Pi * clampf( ( at - 1.4f ) / 0.8f, 0.0f, 1.0f ) * 2.0f - 0.0f ) ),
                      2.0f ) *
            ( at > 1.4f ? 1.0f : 0.0f );
        n[Q_HEAD].m_rot.x -= 0.38f * sn - 0.1f * nudge;
        n[Q_HEAD].m_scale.z *= 1.0f + 0.05f * sn * std::sin( at * 32.0f );
        n[Q_HEAD].m_pos.z += p.m_head.z * ( 0.22f * e + 0.3f * nudge );
        n[Q_BODY].m_rot.x += 0.05f * nudge;
        n[Q_BODY].m_pos.z += p.m_head.z * 0.18f * nudge;   // a lean: the feet stay
        for ( int i = 0; i < 4; ++i )
            n[Q_FL + i].m_rot.x += ( p.m_head.z * 0.18f / std::max( p.legLen(), 0.01f ) ) * nudge - 0.05f * nudge;
        happyEyes( c, ramp( at, 1.5f, 1.8f ) * e );
        break;
    }
    case TrickE::DIG:
    {
        // the front down, both paws by turns; a look with an earthy nose, and on
        const float e = envelope( at, 0.35f, 0.4f, len ), look = envelope( at - 1.35f, 0.15f, 0.15f, 0.6f ),
                    work = e * ( 1.0f - look );
        n[Q_BODY].m_rot.x += 0.2f * e;
        n[Q_BODY].m_rot.z += 0.05f * work * std::sin( at * 20.0f );
        n[Q_BODY].m_pos.y -= 0.1f * p.legLen() * e;
        for ( int i = 0; i < 2; ++i )
            n[Q_FL + i].m_rot.x += ( -0.75f + 0.62f * std::sin( at * 20.0f + i * Pi ) ) * work - 0.2f * e * look;
        for ( int i = 2; i < 4; ++i ) n[Q_FL + i].m_rot.x -= 0.2f * e;
        n[Q_HEAD].m_rot.x += 0.32f * work - 0.3f * look;
        if ( work > 0.6f && std::fmod( at, 0.07f ) < dt )
        {
            const float   a = c.m_rng.range( -0.5f, 0.5f ), sp = c.m_rng.range( 0.5f, 1.0f );
            const Vector3 v = own( c, std::sin( a ) * sp, -std::cos( a ) * sp );   // flung back between its hind legs
            companionPuff( c, ground( c, c.m_rng.range( -0.03f, 0.03f ), p.m_body.z * 0.9f ) + Vector3{ 0, 0.02f, 0 },
                           { v.x, c.m_rng.range( 0.7f, 1.3f ), v.z }, c.m_rng.range( 0.022f, 0.036f ), 0.6f, FX_CRUMB );
        }
        break;
    }
    case TrickE::CHASE:
    {
        const float run = envelope( at, 0.3f, 0.35f, 2.1f ), dizzy = envelope( at - 2.1f, 0.3f, 0.5f, len - 2.1f );
        n[Q_HEAD].m_rot.y += 0.95f * run;   // after the tail, bent into the turn
        n[Q_BODY].m_rot.z -= 0.12f * run;
        n[Q_BODY].m_rot.y += 0.16f * run;
        n[Q_TAIL].m_rot.y -= 0.9f * run;
        n[Q_TAIL2].m_rot.y -= 0.6f * run;
        // dizzy: it sways in circles, the eyes half shut
        n[Q_BODY].m_rot.z += 0.13f * dizzy * std::sin( at * 6.5f );
        n[Q_HEAD].m_rot.z += 0.24f * dizzy * std::sin( at * 6.5f + 0.8f );
        n[Q_HEAD].m_rot.x += 0.12f * dizzy * std::cos( at * 6.5f );
        happyEyes( c, dizzy, 0.5f );
        wag = 0.15f + 0.2f * dizzy, rate = 8.0f, droop = 0.4f * dizzy;
        break;
    }
    case TrickE::POUNCE:
    {
        // crouch and wiggle, up in an arc, down nose first; the nose stays in the grass a moment
        const float crouch = envelope( at, 0.35f, 0.12f, 0.95f ),
                    wig = ramp( at, 0.4f, 0.6f ) * crouch * std::sin( at * 24.0f );
        const float air = c.m_airK >= 0.0f ? c.m_airK : 0.0f, fly = c.m_airK >= 0.0f ? std::sin( Pi * air ) : 0.0f;
        const float stuck = envelope( at - 1.5f, 0.2f, 0.3f, 0.95f ),
                    look = ramp( at, 2.3f, 2.6f ) * ( 1.0f - ramp( at, 2.8f, len ) );
        n[Q_BODY].m_pos.y -= 0.42f * p.legLen() * crouch;
        n[Q_BODY].m_rot.y += 0.12f * wig;
        n[Q_BODY].m_rot.x += 0.06f * crouch;
        for ( int i = 0; i < 4; ++i )
            n[Q_FL + i].m_rot.x += ( i < 2 ? -0.75f : -0.5f ) * crouch,
                n[Q_FLL + i].m_rot.x += ( i < 2 ? 1.2f : 1.0f ) * crouch;
        n[Q_BODY].m_rot.x += fly * ( -0.75f + 1.75f * smooth01( air ) );
        for ( int i = 0; i < 4; ++i ) n[Q_FL + i].m_rot.x += ( i < 2 ? -0.9f : 0.7f ) * fly;
        // landed: the front down on its elbows, the tail up
        n[Q_BODY].m_rot.x += 0.4f * stuck;
        n[Q_BODY].m_pos.y -= 0.24f * p.legLen() * stuck;
        n[Q_FL].m_rot.x -= 1.1f * stuck, n[Q_FR].m_rot.x -= 1.1f * stuck;
        n[Q_FLL].m_rot.x += 0.8f * stuck, n[Q_FRL].m_rot.x += 0.8f * stuck;
        n[Q_BL].m_rot.x -= 0.4f * stuck, n[Q_BR].m_rot.x -= 0.4f * stuck;
        n[Q_HEAD].m_rot.x += 0.5f * stuck + 0.3f * fly * air - 0.25f * look;
        n[Q_HEAD].m_rot.y += 0.25f * stuck * std::sin( at * 9.0f );
        n[Q_HEAD].m_rot.z += 0.3f * look;
        tailUp += 0.5f * stuck + 0.3f * crouch, wag = 0.3f + 0.4f * stuck, rate = 16.0f, alert = 1.0f;
        break;
    }
    case TrickE::BALL:
    {
        // curled up, the prickles over its face, rocking; it peeks out once, then again, then out
        companionCurl( c, p, ballShut( at, len ), ballTurn( at, len ) );
        break;
    }
    case TrickE::TUMBLE: companionCurl( c, p, envelope( at, 0.45f, 0.5f, len ), tumbleTurn( at ) ); break;
    case TrickE::RUB:
    {
        const float e = envelope( at, 0.4f, 0.5f, len );
        n[Q_HEAD].m_rot.x += 0.3f * e;
        n[Q_HEAD].m_rot.y += 0.4f * e * std::sin( at * 3.6f );
        n[Q_HEAD].m_rot.z += 0.32f * e * std::sin( at * 3.6f + 0.5f );
        n[Q_BODY].m_rot.z += 0.07f * e * std::sin( at * 3.6f );
        n[Q_BODY].m_pos.z += p.m_head.z * 0.15f * e;
        for ( int i = 0; i < 4; ++i ) n[Q_FL + i].m_rot.x += p.m_head.z * 0.15f / std::max( p.legLen(), 0.01f ) * e;
        happyEyes( c, e );
        break;
    }
    case TrickE::BUCK:
    case TrickE::TWIST:
    case TrickE::RING:
    {
        const float air = c.m_airK >= 0.0f ? c.m_airK : 0.0f, fly = c.m_airK >= 0.0f ? std::sin( Pi * air ) : 0.0f;
        float       squat = 0.0f;
        if ( t == TrickE::TWIST )
            squat = envelope( at, 0.3f, 0.08f, 0.42f ) + envelope( at - 1.13f, 0.08f, 0.25f, 0.4f );
        if ( t == TrickE::BUCK )
        {
            const float u = std::fmod( std::max( 0.0f, at - 0.2f ), 0.95f );
            if ( at > 0.2f && at < 2.1f )
                squat = envelope( u, 0.13f, 0.08f, 0.21f ) + envelope( u - 0.68f, 0.09f, 0.16f, 0.26f );
        }
        if ( t == TrickE::RING )
            squat = envelope( at - 2.45f, 0.1f, 0.06f, 0.16f ) + envelope( at - 3.08f, 0.07f, 0.2f, 0.3f );
        n[Q_BODY].m_pos.y -= 0.22f * p.legLen() * squat;
        for ( int i = 0; i < 4; ++i ) n[Q_FL + i].m_rot.x -= 0.5f * squat, n[Q_FLL + i].m_rot.x += 1.0f * squat;
        if ( t == TrickE::BUCK )
        {
            // the front lands first while the hind legs kick out behind
            const float kick = smooth01( clampf( ( air - 0.15f ) / 0.4f, 0.0f, 1.0f ) ) *
                               ( 1.0f - smooth01( clampf( ( air - 0.7f ) / 0.3f, 0.0f, 1.0f ) ) );
            n[Q_BODY].m_rot.x += 0.5f * kick - 0.2f * fly * ( 1.0f - kick );
            n[Q_BL].m_rot.x += 1.1f * kick, n[Q_BR].m_rot.x += 1.1f * kick;
            n[Q_FL].m_rot.x -= 0.5f * fly, n[Q_FR].m_rot.x -= 0.5f * fly;
            n[Q_HEAD].m_rot.x -= 0.45f * kick;
        }
        else
        {
            n[Q_FL].m_rot.x -= 0.45f * fly, n[Q_FR].m_rot.x -= 0.45f * fly;
            n[Q_BL].m_rot.x += 0.45f * fly, n[Q_BR].m_rot.x += 0.45f * fly;
            n[Q_FLL].m_rot.x += 0.8f * fly, n[Q_FRL].m_rot.x += 0.8f * fly;
            n[Q_HEAD].m_rot.x -= 0.15f * fly;
        }
        if ( t == TrickE::RING )
        {
            // prancing: the knees high, the head up and nodding
            for ( int i = 0; i < 4; ++i )
                n[Q_FL + i].m_rot.x -= 0.35f * c.m_gait * std::max( 0.0f, n[Q_FLL + i].m_rot.x );
            n[Q_HEAD].m_rot.x -= 0.15f * c.m_gait - 0.09f * c.m_gait * std::sin( 4.0f * Pi * c.m_phase );
        }
        happyEyes( c, 0.5f + 0.5f * fly, 0.55f );
        wag = 0.8f, rate = 20.0f, tailUp += 0.3f;
        break;
    }
    default: break;
    }
    quadTail( c, p, tailUp, wag, rate );
    quadEars( c, p, droop, alert );
}

/** @brief The duck's trick over its standing pose. */
void duckTrick( CritterS &c, const BodyS &b, TrickE t, float at, float len, float dt )
{
    NodeS *n = c.m_pose;
    float  spread = 0.0f, beat = 0.0f, tail = 0.35f * std::sin( c.m_age * 6.0f );   // both wings: held out, beating
    float  oneUp = 0.0f, oneWave = 0.0f;
    switch ( t )
    {
    case TrickE::WAVE:
    {
        const float e = envelope( at, 0.4f, 0.45f, len );
        oneUp = 1.75f * e, oneWave = 0.38f * e * std::sin( at * 9.5f );
        n[D_BODY].m_rot.z -= 0.12f * e;
        n[D_HEAD].m_rot.z += 0.2f * e;
        n[D_HEAD].m_rot.y += 0.25f * e;
        break;
    }
    case TrickE::BOW:
    {
        const float e = envelope( at, 0.55f, 0.6f, len );
        n[D_BODY].m_rot.x += 0.42f * e;
        n[D_NECK].m_rot.x += 0.75f * e;
        n[D_HEAD].m_rot.x += 0.1f * e;
        for ( int s = 0; s < 2; ++s ) n[D_LEGL + s].m_rot.x -= 0.42f * e;
        spread = 0.55f * e;
        n[D_TAIL].m_rot.x -= 0.3f * e;
        happyEyes( c, e, 0.4f );
        break;
    }
    case TrickE::FLUTTER:
    {
        const float squat = envelope( at, 0.25f, 0.1f, 0.38f ) + envelope( at - 1.72f, 0.08f, 0.3f, 0.45f );
        n[D_BODY].m_pos.y -= 0.35f * DuckLeg * squat;
        for ( int s = 0; s < 2; ++s ) n[D_LEGL + s].m_scale.y *= 1.0f - 0.35f * squat;
        const float air = c.m_airK >= 0.0f ? envelope( c.m_airK, 0.12f, 0.12f, 1.0f ) : 0.0f;
        spread = 1.0f * air + 0.25f * squat;
        beat = air * ( c.m_airK < 0.4f ? 0.8f : 0.32f );
        for ( int s = 0; s < 2; ++s ) n[D_LEGL + s].m_rot.x += 0.7f * air;
        n[D_BODY].m_rot.x -= 0.22f * air;
        n[D_NECK].m_rot.x -= 0.15f * air;
        break;
    }
    case TrickE::BRING:
    {
        const float show = envelope( at, 0.3f, 0.3f, 2.0f ), down = envelope( at - 1.9f, 0.5f, 0.45f, 1.2f );
        n[D_NECK].m_rot.x -= 0.18f * show;
        n[D_HEAD].m_rot.z += 0.18f * show * std::sin( at * 3.2f );
        n[D_BODY].m_rot.x += 0.5f * down;
        n[D_NECK].m_rot.x += 1.0f * down;
        n[D_HEAD].m_rot.x += 0.1f * down;
        for ( int s = 0; s < 2; ++s ) n[D_LEGL + s].m_rot.x -= 0.5f * down;
        tail = 0.6f * std::sin( c.m_age * 20.0f );
        if ( crossed( at, dt, 2.55f ) )
            companionPuff( c, ground( c, 0.0f, 0.19f ) + Vector3{ 0, 0.012f * b.m_scale, 0 }, {}, b.m_scale, 9.0f,
                           FX_FLOWER, c.m_yaw );
        break;
    }
    case TrickE::WADDLE:
    {
        // left, right: the body rolls over the standing foot, the other one comes up; the neck keeps time
        const float e = envelope( at, 0.3f, 0.4f, len ), w = std::sin( 2.0f * Pi * c.m_phase );
        n[D_BODY].m_rot.z += 0.24f * e * w;
        n[D_LEGL].m_rot.z -= 0.24f * e * w, n[D_LEGR].m_rot.z -= 0.24f * e * w;
        n[D_LEGL].m_scale.y *= 1.0f - 0.3f * e * std::max( 0.0f, -w );
        n[D_LEGR].m_scale.y *= 1.0f - 0.3f * e * std::max( 0.0f, w );
        n[D_NECK].m_rot.x += 0.22f * e * std::fabs( w ) - 0.1f * e;
        n[D_NECK].m_rot.z -= 0.3f * e * w;
        spread = 0.62f * e, beat = 0.16f * e;
        tail = 0.6f * w;
        happyEyes( c, e, 0.45f );
        break;
    }
    default: break;
    }
    const float fl = std::sin( c.m_age * 26.0f );
    n[D_WINGL].m_rot.z = spread * 0.95f + beat * fl + oneUp + oneWave;
    n[D_WINGR].m_rot.z = -( spread * 0.95f + beat * fl );
    n[D_WINGL].m_rot.y = -0.5f * ( spread + 0.45f * std::min( 1.0f, oneUp ) );
    n[D_WINGR].m_rot.y = 0.5f * spread;
    n[D_TAIL].m_rot.y += tail;
}

}   // namespace

void companionTrickPose( CritterS &c, int heart, float at, float dt )
{
    const BodyS  b = bodyOf( c );
    const TrickE t = friendTrick( b.m_k, heart ).m_trick;
    const float  len = companionTrickLen( b.m_k, heart );
    if ( b.m_p )
    {
        quadTrick( c, b, t, at, len, dt );
        const bool rolls = t == TrickE::ROLL || t == TrickE::BELLY || t == TrickE::BALL ||
                           t == TrickE::TUMBLE;   // these lie on their fur, the legs drawn in
        if ( !rolls ) onGround( c, *b.m_p );
    }
    else
        duckTrick( c, b, t, at, len, dt );
}

Vector3 companionMouth( int companion )
{
    if ( !companionIsQuad( companion ) )
    {
        const float hr = 0.047f;   // buildDuckMate()'s head
        return { 0.0f, hr * 0.12f, hr * 1.7f };
    }
    const QuadP  &p = companionQuad( companion );
    const Vector3 hc = quadHeadCentre( p ), H = p.m_head;
    return { 0.0f, hc.y - H.y * 0.46f, hc.z + H.z * ( 0.55f + 0.54f * p.m_muzzle ) };
}

void companionDrawFx( ToonList &toon, const ModelS &fx, const CritterS &c, Vector3 camera, const Matrix &world )
{
    for ( const CaddieFxS &x : c.m_caddie.m_fx )
    {
        if ( x.m_age < 0.0f || x.m_age > x.m_life || x.m_kind < 0 ||
             static_cast<size_t>( x.m_kind ) >= fx.m_nodes.size() )
            continue;
        const int mi = fx.m_nodes[static_cast<size_t>( x.m_kind )].m_mesh;
        if ( mi < 0 ) continue;
        const bool  lies = x.m_kind == FX_FLOWER || x.m_kind == FX_LEAF,
                    falls = x.m_kind == FX_DROP || x.m_kind == FX_CRUMB;
        const float pop = lies || falls ? 1.0f
                                        : std::min( smooth01( x.m_age / 0.18f ) * 1.15f,
                                                    1.0f + 0.15f * ( 1.0f - smooth01( ( x.m_age - 0.18f ) / 0.2f ) ) );
        const float sz = x.m_size * pop * smooth01( ( x.m_life - x.m_age ) / ( lies ? 0.8f : 0.3f ) );
        if ( sz < 0.004f ) continue;
        const float  yaw = lies ? x.m_yaw : std::atan2( camera.x - x.m_pos.x, camera.z - x.m_pos.z );
        const float  tilt = lies    ? 0.0f
                            : falls ? std::atan2( std::hypot( x.m_vel.x, x.m_vel.z ), -x.m_vel.y )
                                    : 0.12f * std::sin( x.m_age * 6.0f );
        const Matrix at = MatrixMultiply(
            MatrixMultiply( MatrixMultiply( MatrixScale( sz, sz, sz ), MatrixRotateZ( tilt ) ), MatrixRotateY( yaw ) ),
            MatrixTranslate( x.m_pos.x, x.m_pos.y, x.m_pos.z ) );
        toon.add( fx.m_meshes[static_cast<size_t>( mi )], MatrixMultiply( at, world ), 0,
                  lies ? 0.0022f * sz : 0.05f * sz );
    }
}

void companionDrawCarried( ToonList &toon, const ModelS &fx, const CritterS &c, const Matrix &head, float size )
{
    if ( c.m_carry <= 0 || static_cast<size_t>( c.m_carry ) >= fx.m_nodes.size() ) return;
    const int mi = fx.m_nodes[static_cast<size_t>( c.m_carry )].m_mesh;
    if ( mi < 0 ) return;
    const Vector3 m = companionMouth( c.m_companion );
    toon.add( fx.m_meshes[static_cast<size_t>( mi )], MatrixMultiply( MatrixTranslate( m.x, m.y, m.z ), head ), 0,
              0.0022f * size );
}

// ---- The terrace --------------------------------------------------------------------------------------------------

void companionStage( CritterS &c, CompanionStageE mode, int heart, float dt, Vector3 look )
{
    CaddieStateS &s = c.m_caddie;
    const BodyS   b = bodyOf( c );
    poseRest( c, dt );
    c.m_age += dt;
    c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
    c.m_crouch = 0.0f;
    c.m_lift = approach( c.m_lift, 0.0f, 20.0f, dt );
    c.m_airK = -1.0f;
    s.m_actT += dt;
    const float len = companionTrickLen( b.m_k, heart );
    // a somersault goes across the picture, not into it
    const float face =
        s.m_demoYaw +
        ( mode == CompanionStageE::TRICK && friendTrick( b.m_k, heart ).m_trick == TrickE::TUMBLE ? -1.35f : 0.0f );
    bool on = false;
    if ( mode == CompanionStageE::TRICK )
    {
        // the trick, a pause sitting there, the trick again
        if ( s.m_act != heart + 1 || s.m_actT > len + 1.4f )
            s.m_act = heart + 1, s.m_actT = 0.0f, c.m_pos = c.m_home, c.m_yaw = face;
        on = s.m_actT <= len;
    }
    if ( !on ) c.m_carry = 0;
    if ( on )
        companionTrickMove( c, heart, s.m_actT, dt );
    else if ( mode != CompanionStageE::SLEEP )
        c.m_yaw = turnYaw( c.m_yaw, face, 3.0f, dt );
    c.m_pos.y = c.m_home.y + c.m_lift;
    const bool sits = mode == CompanionStageE::SIT ||
                      ( mode == CompanionStageE::TRICK && ( !on || companionTrickSits( b.m_k, heart ) ) );
    c.m_sit = approach( c.m_sit, sits ? 1.0f : 0.0f, on ? 9.0f : 5.0f, dt );
    if ( mode == CompanionStageE::SLEEP )
        c.m_headYaw = c.m_headPitch = 0.0f;
    else
        watchPoint( c, headAt( c, companionHeadHeight( b.m_k ) ), look, dt, 1.0f, 0.0f );
    followThrough( c, dt, 11.0f );
    NodeS *n = c.m_pose;
    if ( mode == CompanionStageE::SLEEP )
    {
        // curled up on its side of the bed: the chin on the paws, the tail round it, breathing slowly; an ear twitches
        c.m_breath -= dt * 0.45f;
        c.m_sit = 0.0f;
        const float breath = std::sin( c.m_age * 1.5f );
        if ( !b.m_p )
        {
            companionDuckRest( c, dt );
            // the bill tucked back into the feathers
            n[D_BODY].m_pos.y = DuckBody.y * 0.74f;
            n[D_BODY].m_rot = {};
            n[D_LEGL].m_on = n[D_LEGR].m_on = false;
            n[D_NECK].m_rot = { -0.25f, 0.35f, 0.0f };
            n[D_HEAD].m_rot = { 0.3f, 1.9f, 0.0f };
            n[D_BODY].m_scale = { 1.0f + 0.018f * breath, 1.0f + 0.025f * breath, 1.0f };
            n[D_TAIL].m_rot.y = 0.0f;
            for ( int i : { D_EYEL, D_EYER } ) n[i].m_scale.y = 0.12f;
            return;
        }
        const QuadP &p = *b.m_p;
        poseQuad( c, p, GaitE::WALK );
        n[Q_BODY].m_pos.y = p.m_body.y * 0.94f;
        n[Q_BODY].m_rot = { 0.0f, 0.0f, 0.14f };
        n[Q_BODY].m_scale = { 1.0f + 0.018f * breath, 1.0f + 0.03f * breath, 1.0f };
        const bool wool = b.m_k == static_cast<int>( CompanionE::LAMB );
        foldLegs( c, p, 1.0f, wool ? 1.45f : -1.42f, -1.3f );
        // the head down beside the paws, a little to the side
        const Vector3 hc = quadHeadCentre( p );
        const float   low = n[Q_BODY].m_pos.y + p.m_neckY * p.m_body.y + hc.y - p.m_head.y * ( wool ? 1.25f : 0.98f );
        n[Q_HEAD].m_pos.y -= std::max( 0.0f, low );
        n[Q_HEAD].m_rot = { 0.06f + 0.015f * breath, 0.42f, 0.2f };
        n[Q_TAIL].m_rot.y += 1.25f;
        n[Q_TAIL2].m_rot.y += 0.9f;
        n[Q_TAIL].m_rot.x -= 0.1f;
        quadEars( c, p, 0.45f, 0.0f );
        for ( int i : { Q_EYEL, Q_EYER } ) n[i].m_scale.y = 0.1f;
        companionMoveFx( c, dt );
        return;
    }
    if ( b.m_p )
    {
        QuadP q = *b.m_p;
        if ( b.m_k == static_cast<int>( CompanionE::LAMB ) ) c.m_sit = 0.0f;   // the lamb stands rather than sits here
        q.m_stride *= 1.5f;
        poseQuad( c, q, GaitE::TROT );
        if ( on )
            companionTrickPose( c, heart, s.m_actT, dt );
        else
            quadTail( c, q, 0.4f, 0.5f, 10.0f ), quadEars( c, q, 0.0f, 0.3f );
    }
    else
    {
        companionDuckRest( c, dt );
        if ( on ) companionTrickPose( c, heart, s.m_actT, dt );
    }
    companionMoveFx( c, dt );
}

}   // namespace evergreen
