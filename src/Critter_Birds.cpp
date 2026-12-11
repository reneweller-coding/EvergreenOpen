/**
 * @file Critter_Birds.cpp
 * @brief The birds, all on one small rig (body, two neck joints, head, tail, wings, legs, eyes): the sparrows by the
 *        tee (and the one that perches on the flagstick), the ducks with their ducklings, the swan, the heron at the
 *        bank, the gulls of the links and the evening's owl.
 * @author Rene Weller
 */
#include "Critters.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @brief The nodes of every bird, in this order. */
enum BirdNodeE : int { B_BODY = 0, B_N1, B_N2, B_HEAD, B_TAIL, B_WINGL, B_WINGR, B_LEGL, B_LEGR, B_SHINL, B_SHINR, B_EYEL, B_EYER, B_X1 };

/** @brief What a bird's builder fills in. */
struct BirdShapeS
{
    Sculpt  body, n1, n2, head, tail, wing[2], leg[2], shin[2];
    Vector3 n1At{}, n2At{}, headAt{}, tailAt{}, wingAt{}, legAt{}, shinAt{};
    Vector3 eyeAt{};                 ///< roughly where the eye is: it is put onto the head's surface
    Vector3 headC{}, headR{};        ///< the head's ellipsoid (for the eyes)
    float   eyeR = 0.01f, eyeYaw = 0.5f;
    Color   iris = { 30, 22, 22, 255 };
    float   bodyY = 0.05f;
    float   outline = 0.0025f, shadow = 0.05f;
    Vector3 tailRot{}, wingRot{};
};

/** @brief Turns the shapes into the rig. */
void addBird( ModelS &m, BirdShapeS &b )
{
    m.m_outline = b.outline;
    m.m_shadow = b.shadow;
    m.add( -1, b.body, { 0.0f, b.bodyY, 0.0f }, {}, 32 );
    m.add( B_BODY, b.n1, b.n1At, {}, 22 );
    m.add( B_N1, b.n2, b.n2At, {}, 22 );
    m.add( B_N2, b.head, b.headAt, {}, 30 );
    m.add( B_BODY, b.tail, b.tailAt, b.tailRot, 20 );
    for ( int s = 0; s < 2; ++s )
    {
        const float sd = s == 0 ? 1.0f : -1.0f;
        m.add( B_BODY, b.wing[s], { sd * b.wingAt.x, b.wingAt.y, b.wingAt.z }, { b.wingRot.x, sd * b.wingRot.y, sd * b.wingRot.z }, 24 );
    }
    for ( int s = 0; s < 2; ++s ) m.add( B_BODY, b.leg[s], { ( s == 0 ? 1.0f : -1.0f ) * b.legAt.x, b.legAt.y, b.legAt.z }, {}, 16 );
    for ( int s = 0; s < 2; ++s ) m.add( B_LEGL + s, b.shin[s], b.shinAt, {}, 16 );
    Vector3 eye = b.eyeAt;
    if ( b.headR.x > 0.0f )
    {
        const Vector3 d = Vector3Normalize( { ( eye.x - b.headC.x ) / b.headR.x, ( eye.y - b.headC.y ) / b.headR.y, ( eye.z - b.headC.z ) / b.headR.z } );
        const Vector3 n = Vector3Normalize( { d.x / b.headR.x, d.y / b.headR.y, d.z / b.headR.z } );
        eye = Vector3{ b.headC.x + d.x * b.headR.x, b.headC.y + d.y * b.headR.y, b.headC.z + d.z * b.headR.z } - n * ( b.eyeR * 0.3f );
        b.eyeYaw = std::atan2( n.x, n.z );
    }
    m.eyes( B_HEAD, eye, b.eyeR, b.eyeYaw, b.iris );
}

/** @brief A wing: a soft, flattened leaf along -z from the shoulder, with lighter bars or dark tips painted on. */
void wingShape( Sculpt &s, float sd, float len, float width, float thick, Color c, Color tip, Color bar )
{
    s.ellipsoid( { sd * thick * 0.4f, 0.0f, -len * 0.45f }, { thick, width, len * 0.55f }, c, 0.0f, { 0.12f, 0.0f, 0.0f } );
    s.ellipsoid( { sd * thick * 0.2f, -width * 0.15f, -len * 0.85f }, { thick * 0.8f, width * 0.6f, len * 0.3f }, tip, len * 0.15f, { 0.2f, 0.0f, 0.0f } );
    if ( bar.a ) s.paint( { sd * thick, width * 0.1f, -len * 0.4f }, { thick * 2.0f, width * 0.22f, len * 0.3f }, bar, 0.4f );
}

/** @brief Thin legs with toes (the foot at -len). */
void legShape( Sculpt &s, float len, float r, float toe, Color c, bool foot )
{
    s.cone( {}, { 0.0f, -len, 0.0f }, r, r * 0.8f, c, 0.0f );
    if ( !foot ) return;
    for ( float a : { -0.5f, 0.0f, 0.5f } ) s.cone( { 0.0f, -len, 0.0f }, { std::sin( a ) * toe, -len - r * 0.2f, std::cos( a ) * toe }, r * 0.75f, r * 0.55f, c, r * 0.6f );
    s.cone( { 0.0f, -len, 0.0f }, { 0.0f, -len - r * 0.2f, -toe * 0.5f }, r * 0.7f, r * 0.5f, c, r * 0.6f );
}

// ---- Sparrow ---------------------------------------------------------------------------------------------------

enum SparrowStateE : int { SP_GROUND = 0, SP_FLY, SP_GONE, SP_RETURN, SP_PERCH };

constexpr float SpLeg = 0.024f;   ///< leg length

void buildSparrowI( ModelS &m )
{
    const Color back = { 172, 114, 70, 255 }, belly = { 248, 238, 220, 255 }, cap = { 140, 132, 136, 255 }, beak = { 255, 190, 104, 255 };
    BirdShapeS  b;
    b.body.ellipsoid( {}, { 0.03f, 0.03f, 0.038f }, back, 0.0f );
    b.body.ellipsoid( { 0.0f, -0.004f, 0.012f }, { 0.027f, 0.027f, 0.028f }, back, 0.02f );
    b.body.paint( { 0.0f, -0.016f, 0.014f }, { 0.028f, 0.028f, 0.034f }, belly, 0.4f );
    b.body.paint( { 0.0f, 0.03f, -0.005f }, { 0.012f, 0.01f, 0.03f }, scaleColor( back, 0.85f ), 0.5f );
    b.n1At = { 0.0f, 0.022f, 0.02f };
    b.n2At = {};
    b.headAt = {};
    b.head.ellipsoid( { 0.0f, 0.012f, 0.006f }, { 0.028f, 0.027f, 0.027f }, { 176, 118, 74, 255 }, 0.0f );
    b.head.cone( { 0.0f, 0.007f, 0.028f }, { 0.0f, 0.004f, 0.045f }, 0.008f, 0.0025f, beak, 0.003f );
    b.head.paint( { 0.0f, 0.032f, 0.0f }, { 0.022f, 0.012f, 0.024f }, cap, 0.45f );   // the grey cap
    for ( float sd : { 1.0f, -1.0f } ) b.head.paint( { sd * 0.022f, 0.002f, 0.012f }, { 0.012f, 0.012f, 0.014f }, { 252, 246, 236, 255 }, 0.4f );   // white cheeks
    b.head.paint( { 0.0f, -0.012f, 0.02f }, { 0.012f, 0.012f, 0.012f }, { 62, 50, 48, 255 }, 0.35f );   // the little black bib
    for ( float sd : { 1.0f, -1.0f } ) b.head.paint( { sd * 0.021f, 0.0f, 0.018f }, { 0.007f, 0.005f, 0.006f }, { 255, 150, 140, 140 }, 0.5f );
    b.eyeAt = { 0.017f, 0.02f, 0.02f }, b.eyeR = 0.0085f, b.eyeYaw = 0.55f;
    b.headC = { 0.0f, 0.012f, 0.006f }, b.headR = { 0.028f, 0.027f, 0.027f };
    b.tailAt = { 0.0f, 0.004f, -0.034f }, b.tailRot = { -0.2f, 0.0f, 0.0f };
    b.tail.ellipsoid( { 0.0f, 0.0f, -0.022f }, { 0.016f, 0.005f, 0.028f }, { 136, 92, 60, 255 }, 0.0f );
    for ( int s = 0; s < 2; ++s ) wingShape( b.wing[s], s == 0 ? 1.0f : -1.0f, 0.05f, 0.018f, 0.006f, { 156, 100, 62, 255 }, { 112, 76, 50, 255 }, { 250, 236, 210, 255 } );
    b.wingAt = { 0.025f, 0.008f, 0.014f };
    for ( int s = 0; s < 2; ++s ) legShape( b.leg[s], SpLeg, 0.0028f, 0.009f, { 230, 164, 132, 255 }, true );
    b.legAt = { 0.011f, -0.018f, 0.004f };
    b.bodyY = SpLeg + 0.02f;
    b.outline = 0.0018f, b.shadow = 0.03f;
    addBird( m, b );
}

/** @brief The sparrow's pose in the air or on the ground. */
void poseSparrow( CritterS &c, bool flying, bool perched )
{
    NodeS *n = c.m_pose;
    n[B_HEAD].m_rot = { c.m_headPitch, c.m_headYaw, 0.0f };
    const float bl = c.m_blink < 0.0f ? 0.12f : 1.0f;
    n[B_EYEL].m_scale.y = n[B_EYER].m_scale.y = bl;
    const float br = std::sin( c.m_breath * 9.0f );
    n[B_BODY].m_scale = { 1.0f + 0.03f * br, 1.0f + 0.03f * br, 1.0f };
    if ( flying )
    {
        const float f = std::sin( 2.0f * Pi * c.m_phase );
        n[B_WINGL].m_rot = { 0.0f, -1.45f, 0.2f + 1.0f * f };
        n[B_WINGR].m_rot = { 0.0f, 1.45f, -0.2f - 1.0f * f };
        n[B_LEGL].m_rot.x = n[B_LEGR].m_rot.x = 1.3f;
        n[B_BODY].m_pos.y -= 0.02f;
        n[B_TAIL].m_rot.x = -0.1f - 0.15f * f;
    }
    else
    {
        const float hop = c.m_airK >= 0.0f ? std::sin( Pi * c.m_airK ) : 0.0f;
        n[B_LEGL].m_rot.x = n[B_LEGR].m_rot.x = -0.6f * hop + 0.3f * c.m_crouch;
        n[B_BODY].m_pos.y -= 0.007f * c.m_crouch;
        n[B_BODY].m_rot.x = 0.12f + 0.75f * c.m_aux[1] + 0.12f * hop - ( perched ? 0.1f : 0.0f );
        n[B_HEAD].m_rot.x += -0.05f - 0.5f * c.m_aux[1];
        // the tail flicks up when it lands
        n[B_TAIL].m_rot.x += 0.5f * c.m_crouch - 0.3f * c.m_aux[1] + ( perched ? 0.25f * std::sin( c.m_age * 2.0f ) : 0.0f ) + c.m_spring * 0.8f;
        n[B_WINGL].m_rot.z += 0.15f * hop;
        n[B_WINGR].m_rot.z -= 0.15f * hop;
    }
}

void updateSparrowI( CritterS &c, float dt, WorldS &w )
{
    const bool     flag = c.m_variant == 1;
    const Terrain &t = *w.m_terrain;
    if ( c.m_age == 0.0f )
    {
        c.m_wait = c.m_rng.range( 0.4f, 2.0f );
        if ( flag )
        {
            c.m_state = SP_PERCH;   // already up there when the hole starts
            c.m_home = t.pin();
            c.m_home.y += FlagHeight + 0.015f;
        }
    }
    poseRest( c, dt );
    const Vector3 perch = flag ? c.m_home : Vector3{};
    c.m_wait -= dt;
    switch ( c.m_state )
    {
    case SP_GROUND:
    {
        // hop a little, peck, look about
        c.m_aux[1] = 0.0f;
        c.m_phase = 0.0f;
        if ( c.m_aux[2] > 0.0f )
        {
            // pecking: a few quick dips
            c.m_aux[2] -= dt;
            c.m_aux[1] = std::max( 0.0f, std::sin( c.m_aux[2] * 12.0f ) ) * 0.9f + 0.1f;
            hopRest( c, dt );
            if ( c.m_aux[2] <= 0.0f ) c.m_wait = c.m_rng.range( 0.2f, 0.9f );
        }
        else if ( c.m_aux[0] > 0.0f && ( dist2( c.m_target, c.m_pos ) > 0.05f || c.m_airK >= 0.0f ) )
        {
            if ( hopTowards( c, w, c.m_target, dt, 0.1f, 0.24f, 0.03f ) ) c.m_aux[0] = 0.0f, c.m_aux[2] = c.m_rng.range( 0.8f, 2.4f );
        }
        else
        {
            hopRest( c, dt );
            c.m_aux[0] = 0.0f;
            headIdle( c, dt, 0.9f );
            if ( w.m_cheer > 0.0f )
            {
                // a happy hop on the spot, wings a-flutter
                const float u = std::fmod( c.m_age * 2.5f, 1.0f );
                c.m_lift = 0.03f * std::sin( Pi * u );
                c.m_airK = u;
            }
            if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 70.0f ) watchPoint( c, headAt( c, 0.05f ), w.m_ball, dt, 1.3f, 3.0f );
            if ( c.m_wait <= 0.0f && w.m_cheer <= 0.0f )
            {
                // hop on: a new place near home
                for ( int i = 0; i < 10; ++i )
                {
                    const float a = c.m_rng.range( 0.0f, 2.0f * Pi ), d = c.m_rng.range( 0.25f, 1.0f );
                    const float x = c.m_pos.x + std::sin( a ) * d, z = c.m_pos.z + std::cos( a ) * d;
                    if ( std::hypot( x - c.m_home.x, z - c.m_home.z ) < c.m_radius && w.walkable( x, z ) )
                    {
                        c.m_target = { x, 0, z };
                        c.m_aux[0] = 1.0f;
                        break;
                    }
                }
                if ( c.m_aux[0] <= 0.0f ) c.m_aux[2] = 1.0f;
            }
        }
        settle( c, w );
        followThrough( c, dt, 20.0f );
        poseSparrow( c, false, false );
        if ( w.m_cheer > 0.0f && c.m_aux[0] <= 0.0f )
        {
            const float f = std::sin( c.m_age * 30.0f );
            c.m_pose[B_WINGL].m_rot = { 0.0f, -0.6f, 0.6f + 0.4f * f };
            c.m_pose[B_WINGR].m_rot = { 0.0f, 0.6f, -0.6f - 0.4f * f };
        }
        break;
    }
    case SP_FLY:
    {
        // away and up
        c.m_phase += 9.0f * dt;
        c.m_pos += c.m_vel * dt;
        c.m_vel.y += 0.6f * dt;
        c.m_yaw = turnYaw( c.m_yaw, yawOf( c.m_vel.x, c.m_vel.z ), 8.0f, dt );
        c.m_pitch = approach( c.m_pitch, -0.5f, 6.0f, dt );
        poseSparrow( c, true, false );
        if ( c.m_t > 2.2f )
        {
            c.m_state = SP_GONE;
            c.m_visible = false;
            c.m_wait = c.m_rng.range( 9.0f, 15.0f );
        }
        break;
    }
    case SP_GONE:
        if ( c.m_wait <= 0.0f && w.m_since > 4.0f && !w.m_ballFlying )
        {
            // back from the air: a glide in towards its place
            const Vector3 home = flag ? perch : c.m_home;
            const float   a = c.m_rng.range( 0.0f, 2.0f * Pi );
            c.m_pos = { home.x + std::sin( a ) * 14.0f, home.y + 6.0f, home.z + std::cos( a ) * 14.0f };
            c.m_pos.y = std::max( c.m_pos.y, w.ground( c.m_pos.x, c.m_pos.z ) + 4.0f );
            c.m_state = SP_RETURN;
            c.m_visible = true;
            c.m_t = 0.0f;
            c.m_aux[0] = c.m_aux[1] = c.m_aux[2] = 0.0f;
            poseSparrow( c, true, false );
        }
        break;
    case SP_RETURN:
    {
        const Vector3 home = flag ? perch : Vector3{ c.m_home.x, w.ground( c.m_home.x, c.m_home.z ), c.m_home.z };
        Vector3       d = home - c.m_pos;
        const float   dist = Vector3Length( d );
        const float   speed = clampf( dist * 0.9f, 1.2f, 7.0f );
        c.m_phase += ( dist > 1.0f ? 9.0f : 5.0f ) * dt;
        if ( dist < 0.08f )
        {
            c.m_pos = home;
            c.m_state = flag ? SP_PERCH : SP_GROUND;
            c.m_pitch = 0.0f;
            c.m_wait = c.m_rng.range( 1.0f, 2.0f );
            c.m_yaw = c.m_rng.range( -Pi, Pi );
            c.m_target = c.m_pos;
            c.m_crouch = 1.0f;
            break;
        }
        d = d / dist;
        c.m_pos += d * ( std::min( speed * dt, dist ) );
        // stays above the tee and the water until right over its place, then drops in
        if ( dist2( c.m_pos, home ) > 0.3f ) c.m_pos.y = std::max( c.m_pos.y, w.ground( c.m_pos.x, c.m_pos.z ) + 0.35f );
        c.m_yaw = turnYaw( c.m_yaw, yawOf( d.x, d.z ), 8.0f, dt );
        c.m_pitch = approach( c.m_pitch, dist > 1.5f ? 0.25f : -0.7f, 5.0f, dt );
        poseSparrow( c, true, false );
        break;
    }
    case SP_PERCH:
    {
        // on the flagstick's top: looks about, bobs its tail; leaves when the ball comes
        c.m_pos = perch;
        c.m_pitch = 0.0f;
        c.m_aux[1] = 0.0f;
        c.m_crouch = approach( c.m_crouch, 0.0f, 6.0f, dt );
        headIdle( c, dt, 1.2f );
        if ( w.m_ballFlying ) watchPoint( c, perch, w.m_ball, dt, 1.4f, 2.0f );
        if ( w.m_cheer > 0.0f ) c.m_pos.y += 0.01f * std::fabs( std::sin( c.m_age * 9.0f ) );
        poseSparrow( c, false, true );
        if ( w.m_ballFlying && dist2( w.m_ball, perch ) < 70.0f )
        {
            const Vector3 away = { c.m_pos.x - w.m_ball.x, 0, c.m_pos.z - w.m_ball.z };
            const float   l = std::max( std::hypot( away.x, away.z ), 0.1f );
            c.m_state = SP_FLY;
            c.m_t = 0.0f;
            c.m_vel = { away.x / l * 5.5f, 3.5f, away.z / l * 5.5f };
            w.sound( SoundE::CHIRP, c.m_pos, 0.8f );
        }
        break;
    }
    default: break;
    }
    if ( w.m_sad > 0.0f && ( c.m_state == SP_GROUND || c.m_state == SP_PERCH ) )
    {
        c.m_pose[B_HEAD].m_rot.z = 0.35f;
        c.m_pose[B_HEAD].m_rot.x += 0.25f;
        c.m_pose[B_TAIL].m_rot.x -= 0.3f;
    }
}

void eventSparrowI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    if ( c.m_state != SP_GROUND ) return;
    const float d = dist2( e.m_pos, c.m_pos );
    const bool  scare = ( e.m_kind == DecorEventE::SHOT_STRUCK && d < 12.0f ) || ( e.m_kind == DecorEventE::BALL_LANDED && d < 9.0f );
    if ( scare )
    {
        // flutter off, away from what scared it
        Vector3     away = { c.m_pos.x - e.m_pos.x, 0, c.m_pos.z - e.m_pos.z };
        const float l = std::hypot( away.x, away.z );
        if ( l < 0.1f ) away = { std::sin( c.m_yaw ), 0, std::cos( c.m_yaw ) };
        else away = { away.x / l, 0, away.z / l };
        c.m_state = SP_FLY;
        c.m_t = 0.0f;
        c.m_vel = { away.x * 3.5f, 2.6f, away.z * 3.5f };
        c.m_pitch = 0.0f;
        w.sound( SoundE::CHIRP, c.m_pos, 0.7f );
    }
    if ( e.m_kind == DecorEventE::HOLED && e.m_strokes < e.m_par ) w.sound( SoundE::CHIRP, c.m_pos, 0.5f );
}

// ---- Duck and swan -----------------------------------------------------------------------------------------------

enum DuckStateE : int { DK_IDLE = 0, DK_SWIM, DK_DABBLE, DK_FLAP, DK_FLEE };

/** @brief Builds the duck (0 hen, 1 drake, 2 duckling) or the swan (3). */
void buildBird( ModelS &m, int v )
{
    const bool  swan = v == 3, drake = v == 1, chick = v == 2;
    const Color body = swan ? Color{ 252, 252, 248, 255 } : chick ? Color{ 255, 220, 90, 255 } : drake ? Color{ 196, 196, 198, 255 } : Color{ 196, 150, 104, 255 };
    const Color belly = swan ? Color{ 236, 240, 246, 255 } : chick ? Color{ 255, 240, 160, 255 } : drake ? Color{ 236, 232, 226, 255 } : Color{ 232, 204, 160, 255 };
    const Color head = swan ? body : chick ? Color{ 255, 226, 104, 255 } : drake ? Color{ 52, 150, 96, 255 } : Color{ 180, 136, 94, 255 };
    const Color beak = swan ? Color{ 255, 140, 60, 255 } : chick ? Color{ 255, 160, 70, 255 } : Color{ 255, 196, 60, 255 };
    const float S = swan ? 1.45f : chick ? 1.0f : 1.0f;
    BirdShapeS  b;
    // the boat-shaped body riding on the water, the tail tipped up
    const Vector3 br = chick ? Vector3{ 0.07f, 0.065f, 0.085f } : Vector3{ 0.08f * S, 0.058f * S, 0.13f * S };
    b.body.ellipsoid( {}, br, body, 0.0f );
    b.body.ellipsoid( { 0.0f, 0.012f * S, br.z * 0.55f }, { br.x * 0.85f, br.y * 0.9f, br.z * 0.5f }, drake ? Color{ 150, 92, 70, 255 } : body, br.y * 0.6f );
    if ( !chick ) b.body.ellipsoid( { 0.0f, br.y * 0.45f, -br.z * 0.85f }, { br.x * 0.5f, br.y * 0.4f, br.z * 0.3f }, body, br.y * 0.5f );
    b.body.paintBelow( -br.y * 0.15f, br.y * 0.3f, belly );
    if ( !swan && !chick ) b.body.paint( { 0.0f, br.y * 0.8f, -br.z * 0.1f }, { br.x * 0.7f, br.y * 0.4f, br.z * 0.8f }, drake ? Color{ 150, 150, 156, 255 } : Color{ 150, 112, 76, 255 }, 0.5f );
    if ( drake ) b.body.paint( { 0.0f, br.y * 0.55f, -br.z * 0.95f }, { br.x * 0.5f, br.y * 0.4f, br.z * 0.18f }, { 40, 40, 44, 255 }, 0.4f );
    b.bodyY = 0.02f * S;
    // the neck: short for a duck, an S for the swan (two joints)
    const float hr = swan ? 0.045f : chick ? 0.058f : 0.046f;
    if ( swan )
    {
        b.n1At = { 0.0f, br.y * 0.55f, br.z * 0.82f };
        b.n1.tube( {}, { 0.0f, 0.07f, 0.05f }, { 0.0f, 0.14f, 0.0f }, 0.04f, 0.03f, 0.004f, body, body, 8, 0.0f );
        b.n2At = { 0.0f, 0.14f, 0.0f };
        b.n2.tube( {}, { 0.0f, 0.07f, -0.04f }, { 0.0f, 0.14f, 0.0f }, 0.03f, 0.028f, 0.002f, body, body, 8, 0.0f );
        b.headAt = { 0.0f, 0.14f, 0.0f };
    }
    else
    {
        b.n1At = { 0.0f, br.y * ( chick ? 0.75f : 0.8f ), br.z * ( chick ? 0.55f : 0.72f ) };
        if ( !chick ) b.n1.cone( { 0.0f, -0.02f, -0.01f }, { 0.0f, 0.03f, 0.0f }, 0.04f, 0.033f, head, 0.0f );
        if ( drake ) b.n1.paint( { 0.0f, -0.005f, 0.0f }, { 0.05f, 0.008f, 0.05f }, { 252, 252, 248, 255 }, 0.3f );   // the white collar
        b.n2At = { 0.0f, chick ? 0.0f : 0.03f, 0.0f };
        b.headAt = {};
    }
    b.head.ellipsoid( { 0.0f, hr * 0.55f, hr * 0.15f }, { hr * 0.92f, hr, hr * 1.05f }, head, 0.0f );
    if ( swan )
    {
        b.head.cone( { 0.0f, hr * 0.45f, hr * 0.8f }, { 0.0f, hr * 0.15f, hr * 2.0f }, hr * 0.32f, hr * 0.16f, beak, hr * 0.15f );
        b.head.ellipsoid( { 0.0f, hr * 0.6f, hr * 0.85f }, { hr * 0.3f, hr * 0.28f, hr * 0.22f }, { 40, 34, 34, 255 }, hr * 0.12f );   // the black knob
        b.head.paint( { 0.0f, hr * 0.15f, hr * 2.0f }, { hr * 0.2f, hr * 0.15f, hr * 0.15f }, { 50, 40, 36, 255 }, 0.3f );
    }
    else
    {
        // the flat, wide bill
        b.head.ellipsoid( { 0.0f, hr * 0.3f, hr * 1.25f }, { hr * 0.48f, hr * 0.2f, hr * ( chick ? 0.5f : 0.7f ) }, beak, hr * 0.2f );
        b.head.paint( { 0.0f, hr * 0.3f, hr * ( chick ? 1.7f : 1.9f ) }, { hr * 0.25f, hr * 0.2f, hr * 0.12f }, scaleColor( beak, 0.7f ), 0.4f );
        if ( !drake && !chick ) b.head.paint( { 0.0f, hr * 0.75f, hr * 0.6f }, { hr * 1.2f, hr * 0.1f, hr * 0.6f }, { 110, 80, 54, 255 }, 0.5f );   // eye stripe
    }
    for ( float sd : { 1.0f, -1.0f } ) b.head.paint( { sd * hr * 0.75f, hr * 0.35f, hr * 0.55f }, { hr * 0.25f, hr * 0.18f, hr * 0.25f }, { 255, 140, 130, 110 }, 0.5f );
    b.eyeAt = { hr * 0.62f, hr * 0.78f, hr * 0.68f }, b.eyeR = chick ? hr * 0.22f : hr * 0.18f, b.eyeYaw = 0.6f;
    b.headC = { 0.0f, hr * 0.55f, hr * 0.15f }, b.headR = { hr * 0.92f, hr, hr * 1.05f };
    // tail, wings
    b.tailAt = { 0.0f, br.y * 0.45f, -br.z * 0.9f };
    b.tailRot = { -0.6f, 0.0f, 0.0f };
    if ( !chick ) b.tail.ellipsoid( { 0.0f, 0.0f, -0.025f * S }, { 0.03f * S, 0.012f * S, 0.04f * S }, drake ? Color{ 60, 60, 66, 255 } : body, 0.0f );
    const Color wc = drake ? Color{ 160, 140, 128, 255 } : swan ? Color{ 246, 246, 240, 255 } : chick ? Color{ 250, 206, 80, 255 } : Color{ 160, 118, 80, 255 };
    for ( int s = 0; s < 2; ++s )
        wingShape( b.wing[s], s == 0 ? 1.0f : -1.0f, chick ? 0.05f : 0.13f * S, chick ? 0.025f : 0.04f * S, chick ? 0.012f : 0.012f * S, wc, swan ? wc : scaleColor( wc, 0.8f ),
                   !swan && !chick ? Color{ 70, 110, 210, 255 } : Color{ 0, 0, 0, 0 } );
    b.wingAt = { br.x * 0.8f, br.y * 0.35f, br.z * 0.3f };
    b.outline = chick ? 0.0035f : 0.003f * S, b.shadow = 0.0f;
    addBird( m, b );
}

void buildDuckI( ModelS &m ) { buildBird( m, 0 ); }
void buildSwanI( ModelS &m ) { buildBird( m, 3 ); }

/** @brief Paddles towards a point on the water. */
bool paddle( CritterS &c, const WorldS &w, Vector3 target, float dt, float speed, float turn )
{
    const float dx = target.x - c.m_pos.x, dz = target.z - c.m_pos.z, dist = std::hypot( dx, dz );
    if ( dist < 0.1f )
    {
        c.m_gait = approach( c.m_gait, 0.0f, 3.0f, dt );
        return true;
    }
    const float want = yawOf( dx, dz );
    c.m_yaw = turnYaw( c.m_yaw, want, turn, dt );
    const float err = std::fabs( wrapAngle( want - c.m_yaw ) );
    const float step = std::min( speed * dt * std::max( 0.0f, 1.0f - err / 1.2f ), dist );
    const float nx = c.m_pos.x + std::sin( c.m_yaw ) * step, nz = c.m_pos.z + std::cos( c.m_yaw ) * step;
    if ( !w.swimmable( nx, nz, c.m_home.y ) )
    {
        c.m_gait = approach( c.m_gait, 0.0f, 3.0f, dt );
        return true;
    }
    c.m_pos.x = nx;
    c.m_pos.z = nz;
    c.m_phase += step / 0.35f;
    c.m_gait = approach( c.m_gait, 1.0f, 4.0f, dt );
    return false;
}

/** @brief A new place on the pond. */
bool pickWater( CritterS &c, const WorldS &w, float minD, float maxD, Vector3 &out )
{
    for ( int i = 0; i < 14; ++i )
    {
        const float a = c.m_rng.range( 0.0f, 2.0f * Pi ), d = c.m_rng.range( minD, maxD );
        const float x = c.m_pos.x + std::sin( a ) * d, z = c.m_pos.z + std::cos( a ) * d;
        if ( std::hypot( x - c.m_home.x, z - c.m_home.z ) > c.m_radius || !w.swimmable( x, z, c.m_home.y ) ) continue;
        out = { x, 0, z };
        return true;
    }
    return false;
}

void updateWaterBird( CritterS &c, float dt, WorldS &w, bool swan )
{
    const bool chick = c.m_variant == 2;
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 0.5f, 3.0f );
    poseRest( c, dt );
    c.m_wait -= dt;
    float           dabble = 0.0f, flap = 0.0f, bow = 0.0f;
    const CritterS *mother = chick && w.m_all && c.m_other >= 0 ? &( *w.m_all )[static_cast<size_t>( c.m_other )] : nullptr;
    if ( mother )
    {
        // ducklings follow the one before them in a row
        const Vector3 tgt = { mother->m_pos.x - std::sin( mother->m_yaw ) * 0.4f, 0, mother->m_pos.z - std::cos( mother->m_yaw ) * 0.4f };
        const float   d = dist2( tgt, c.m_pos );
        paddle( c, w, tgt, dt, clampf( d * 3.5f, 0.0f, 1.4f ), 5.0f );
        if ( d < 0.25f ) c.m_yaw = turnYaw( c.m_yaw, mother->m_yaw, 3.0f, dt );
        c.m_state = mother->m_state == DK_FLEE ? DK_FLEE : DK_SWIM;
        if ( w.m_cheer > 0.0f ) flap = 0.6f * std::max( 0.0f, std::sin( c.m_age * 3.0f + c.m_aux[3] ) );
    }
    else
        switch ( c.m_state )
        {
        case DK_IDLE:
        {
            c.m_gait = approach( c.m_gait, 0.0f, 3.0f, dt );
            if ( c.m_wait <= 0.0f )
            {
                Vector3 tgt;
                if ( c.m_rng.below( 4 ) == 0 ) c.m_state = DK_DABBLE, c.m_t = 0.0f;
                else if ( pickWater( c, w, 2.0f, 6.0f, tgt ) ) c.m_target = tgt, c.m_state = DK_SWIM;
                c.m_wait = c.m_rng.range( 1.0f, 3.0f );
            }
            break;
        }
        case DK_SWIM:
            if ( paddle( c, w, c.m_target, dt, swan ? 0.28f : 0.38f, swan ? 1.2f : 2.2f ) ) c.m_state = DK_IDLE, c.m_wait = c.m_rng.range( 1.0f, 4.0f );
            break;
        case DK_DABBLE:
            c.m_gait = approach( c.m_gait, 0.0f, 3.0f, dt );
            dabble = smooth01( c.m_t / 0.5f ) * smooth01( ( 2.2f - c.m_t ) / 0.5f );
            if ( c.m_t > 2.2f ) c.m_state = DK_IDLE, c.m_wait = 1.0f;
            break;
        case DK_FLAP:
            c.m_gait = approach( c.m_gait, 0.0f, 3.0f, dt );
            flap = smooth01( c.m_t / 0.2f ) * smooth01( ( 1.6f - c.m_t ) / 0.3f );
            if ( swan ) bow = flap, flap *= 0.6f;
            if ( c.m_t > 1.6f ) c.m_state = DK_IDLE, c.m_wait = 1.0f;
            break;
        case DK_FLEE:
        {
            if ( paddle( c, w, c.m_target, dt, 1.3f, 5.0f ) || c.m_t > 4.0f ) c.m_state = DK_IDLE, c.m_wait = 2.0f;
            flap = c.m_t < 0.7f ? 1.0f - c.m_t / 0.7f : 0.0f;
            break;
        }
        default: break;
        }
    // cheer: flap and quack (the swan bows)
    if ( !mother && w.m_cheer > 4.0f && c.m_state != DK_FLAP && c.m_state != DK_FLEE && c.m_aux[0] <= 0.0f )
    {
        c.m_state = DK_FLAP;
        c.m_t = 0.0f;
        c.m_aux[0] = 5.0f;
        if ( !swan ) w.sound( SoundE::QUACK, c.m_pos, 0.7f );
    }
    c.m_aux[0] -= dt;
    c.m_pos.y = c.m_home.y + 0.005f * std::sin( c.m_age * 1.7f + c.m_aux[3] );
    c.m_pitch = 0.0f;
    NodeS      *n = c.m_pose;
    const float pad = std::sin( 2.0f * Pi * c.m_phase );
    // the body rocks a little with each paddle, the head nods; on the spot it bobs on the ripples
    n[B_BODY].m_rot.z = 0.04f * std::sin( c.m_age * 1.3f + c.m_aux[3] ) + 0.04f * pad * c.m_gait;
    n[B_BODY].m_rot.x = 0.95f * dabble - 0.45f * flap + 0.02f * std::sin( c.m_age * 1.1f );
    n[B_BODY].m_pos.y += -0.012f * dabble + 0.015f * flap;
    const float br = std::sin( c.m_breath * 3.0f );
    n[B_BODY].m_scale = { 1.0f + 0.015f * br, 1.0f + 0.02f * br, 1.0f };
    const float look = w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 70.0f ? 1.0f : 0.0f;
    if ( look > 0.0f ) watchPoint( c, headAt( c, 0.15f ), w.m_ball, dt, 1.1f, 0.0f );
    else headIdle( c, dt, 0.5f );
    const float sadK = w.m_sad > 0.0f ? 1.0f : 0.0f;
    if ( swan )
    {
        // the S-shaped neck: a slow sway; it bows deeply to a birdie, sinks a little when sad
        const float sway = 0.06f * std::sin( c.m_age * 0.8f );
        n[B_N1].m_rot = { -0.1f + sway + 0.5f * dabble + 0.5f * bow + 0.25f * sadK, c.m_headYaw * 0.4f, 0 };
        n[B_N2].m_rot = { 0.35f + 0.08f * std::sin( c.m_age * 0.8f + 1.0f ) + 0.8f * dabble + 0.7f * bow + 0.2f * sadK, c.m_headYaw * 0.4f, 0 };
        n[B_HEAD].m_rot = { 0.15f + 0.4f * dabble + 0.3f * sadK + c.m_headPitch * 0.5f - 0.3f * bow, c.m_headYaw * 0.3f, 0.0f };
    }
    else
    {
        n[B_N1].m_rot = { 0.12f * pad * c.m_gait + 0.3f * sadK, c.m_headYaw * 0.5f, 0 };
        n[B_HEAD].m_rot = { c.m_headPitch + 0.35f * dabble - 0.25f * flap, c.m_headYaw * 0.5f, 0.25f * sadK };
    }
    const float bl = c.m_blink < 0.0f ? 0.12f : 1.0f;
    n[B_EYEL].m_scale.y = n[B_EYER].m_scale.y = bl;
    n[B_TAIL].m_rot.y += 0.35f * std::sin( c.m_age * 5.0f ) * ( c.m_state == DK_IDLE ? 1.0f : 0.3f );   // the tail waggle
    n[B_TAIL].m_rot.x += 0.9f * dabble;
    const float fl = std::sin( c.m_age * 26.0f );
    n[B_WINGL].m_rot.z = flap * ( 0.9f + 0.7f * fl );
    n[B_WINGR].m_rot.z = -flap * ( 0.9f + 0.7f * fl );
    n[B_WINGL].m_rot.y = -flap * 0.5f;
    n[B_WINGR].m_rot.y = flap * 0.5f;
}

void updateDuckI( CritterS &c, float dt, WorldS &w ) { updateWaterBird( c, dt, w, false ); }
void updateSwanI( CritterS &c, float dt, WorldS &w ) { updateWaterBird( c, dt, w, true ); }

void eventWaterBird( CritterS &c, const DecorEventS &e, WorldS &w, bool swan )
{
    if ( c.m_variant == 2 ) return;
    const float d = dist2( e.m_pos, c.m_pos );
    if ( ( e.m_kind == DecorEventE::SPLASH && d < 14.0f ) || ( e.m_kind == DecorEventE::BALL_LANDED && d < 9.0f ) )
    {
        // away from it, quickly, with a flap and a quack
        Vector3     away = { c.m_pos.x - e.m_pos.x, 0, c.m_pos.z - e.m_pos.z };
        const float l = std::max( std::hypot( away.x, away.z ), 0.1f );
        for ( float len : { 6.0f, 3.5f, 2.0f } )
        {
            const Vector3 t = { c.m_pos.x + away.x / l * len, 0, c.m_pos.z + away.z / l * len };
            if ( w.swimmable( t.x, t.z, c.m_home.y ) )
            {
                c.m_target = t;
                c.m_state = DK_FLEE;
                c.m_t = 0.0f;
                if ( !swan ) w.sound( SoundE::QUACK, c.m_pos, 0.8f );
                return;
            }
        }
        c.m_state = DK_FLAP;
        c.m_t = 0.0f;
    }
}

void eventDuckI( CritterS &c, const DecorEventS &e, WorldS &w ) { eventWaterBird( c, e, w, false ); }
void eventSwanI( CritterS &c, const DecorEventS &e, WorldS &w ) { eventWaterBird( c, e, w, true ); }

// ---- Heron -------------------------------------------------------------------------------------------------------

enum HeronStateE : int { HR_STAND = 0, HR_STALK, HR_STRIKE, HR_FLY, HR_GONE, HR_RETURN };

constexpr float HrThigh = 0.09f, HrShin = 0.2f;

void buildHeronI( ModelS &m )
{
    const Color grey = { 128, 140, 160, 255 }, light = { 244, 246, 250, 255 }, dark = { 54, 56, 66, 255 }, beak = { 250, 196, 80, 255 }, leg = { 214, 178, 110, 255 };
    BirdShapeS  b;
    b.body.ellipsoid( {}, { 0.07f, 0.075f, 0.13f }, grey, 0.0f, { -0.35f, 0.0f, 0.0f } );
    b.body.ellipsoid( { 0.0f, 0.04f, 0.07f }, { 0.055f, 0.055f, 0.05f }, grey, 0.05f );
    b.body.paint( { 0.0f, 0.0f, 0.1f }, { 0.04f, 0.07f, 0.035f }, light, 0.5f );
    b.bodyY = HrThigh + HrShin + 0.03f;
    // the long neck: two soft curves
    b.n1At = { 0.0f, 0.06f, 0.08f };
    b.n1.tube( {}, { 0.0f, 0.06f, 0.05f }, { 0.0f, 0.11f, 0.02f }, 0.032f, 0.024f, 0.0f, light, light, 6, 0.0f );
    b.n2At = { 0.0f, 0.11f, 0.02f };
    b.n2.tube( {}, { 0.0f, 0.04f, -0.03f }, { 0.0f, 0.1f, 0.01f }, 0.024f, 0.022f, 0.0f, light, light, 6, 0.0f );
    b.n2.paint( { 0.0f, 0.05f, 0.022f }, { 0.008f, 0.05f, 0.01f }, { 90, 92, 104, 255 }, 0.4f );   // the dark streak down the front
    b.headAt = { 0.0f, 0.1f, 0.01f };
    b.head.ellipsoid( { 0.0f, 0.018f, 0.012f }, { 0.032f, 0.032f, 0.038f }, light, 0.0f );
    b.head.cone( { 0.0f, 0.014f, 0.035f }, { 0.0f, 0.008f, 0.11f }, 0.011f, 0.002f, beak, 0.006f );
    b.head.paint( { 0.0f, 0.038f, -0.004f }, { 0.03f, 0.008f, 0.03f }, dark, 0.4f );   // the black crest stripe
    b.head.cone( { 0.0f, 0.035f, -0.015f }, { 0.0f, 0.02f, -0.07f }, 0.005f, 0.002f, dark, 0.004f );   // the plume
    b.eyeAt = { 0.021f, 0.027f, 0.03f }, b.eyeR = 0.0095f, b.eyeYaw = 0.6f, b.iris = { 60, 46, 30, 255 };
    b.headC = { 0.0f, 0.018f, 0.012f }, b.headR = { 0.032f, 0.032f, 0.038f };
    b.tailAt = { 0.0f, -0.03f, -0.12f }, b.tailRot = { 0.3f, 0.0f, 0.0f };
    b.tail.ellipsoid( { 0.0f, 0.0f, -0.03f }, { 0.04f, 0.012f, 0.045f }, grey, 0.0f );
    for ( int s = 0; s < 2; ++s ) wingShape( b.wing[s], s == 0 ? 1.0f : -1.0f, 0.2f, 0.06f, 0.012f, grey, dark, { 0, 0, 0, 0 } );
    b.wingAt = { 0.06f, 0.03f, 0.06f };
    for ( int s = 0; s < 2; ++s )
    {
        legShape( b.leg[s], HrThigh, 0.008f, 0.0f, leg, false );
        legShape( b.shin[s], HrShin, 0.006f, 0.03f, leg, true );
    }
    b.legAt = { 0.025f, -0.03f, 0.0f };
    b.shinAt = { 0.0f, -HrThigh, 0.0f };
    b.outline = 0.0035f, b.shadow = 0.09f;
    addBird( m, b );
}

/** @return a heron may stand here: dry or shallow, never on the tee, green or sand */
bool heronOk( const WorldS &w, float x, float z )
{
    const Terrain &t = *w.m_terrain;
    const SurfaceE s = t.surfaceAt( x, z );
    if ( s == SurfaceE::TEE || s == SurfaceE::PUTTING_GREEN || s == SurfaceE::FRINGE || s == SurfaceE::BUNKER || s == SurfaceE::OB || s == SurfaceE::WATER ) return false;
    return t.waterLevelAt( x, z ) == Terrain::NoWater;
}

void updateHeronI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f )
    {
        c.m_wait = c.m_rng.range( 2.0f, 6.0f );
        // face the water
        float best = 1e9f;
        for ( int k = 0; k < 16; ++k )
        {
            const float a = k * Pi / 8.0f;
            if ( w.m_terrain->waterLevelAt( c.m_pos.x + std::sin( a ) * 1.6f, c.m_pos.z + std::cos( a ) * 1.6f ) != Terrain::NoWater && k < best ) best = static_cast<float>( k ), c.m_yaw = a;
        }
        c.m_aux[2] = c.m_yaw;   // the water's way
    }
    poseRest( c, dt );
    c.m_wait -= dt;
    NodeS *n = c.m_pose;
    float  oneLeg = 0.0f, strike = 0.0f, fly = 0.0f, tuck = 0.0f, step = 0.0f;
    switch ( c.m_state )
    {
    case HR_STAND:
        c.m_gait = approach( c.m_gait, 0.0f, 4.0f, dt );
        oneLeg = std::sin( c.m_age * 0.07f + c.m_aux[3] ) > 0.2f ? 1.0f : 0.0f;
        tuck = std::sin( c.m_age * 0.05f + c.m_aux[3] * 2.0f ) > 0.5f ? 1.0f : 0.0f;
        if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 60.0f ) watchPoint( c, headAt( c, 0.5f ), w.m_ball, dt, 1.2f, 0.0f ), tuck = 0.0f;
        else headIdle( c, dt, 0.5f );
        if ( c.m_wait <= 0.0f && w.m_cheer <= 0.0f )
        {
            if ( c.m_rng.below( 3 ) == 0 ) c.m_state = HR_STRIKE, c.m_t = 0.0f;
            else
                for ( int i = 0; i < 8; ++i )
                {
                    const float a = c.m_aux[2] + c.m_rng.range( -1.8f, 1.8f ), d = c.m_rng.range( 0.4f, 1.2f );
                    const float x = c.m_pos.x + std::sin( a ) * d, z = c.m_pos.z + std::cos( a ) * d;
                    if ( std::hypot( x - c.m_home.x, z - c.m_home.z ) < c.m_radius && heronOk( w, x, z ) )
                    {
                        c.m_target = { x, 0.0f, z };
                        c.m_state = HR_STALK;
                        break;
                    }
                }
            c.m_wait = c.m_rng.range( 4.0f, 9.0f );
        }
        break;
    case HR_STALK:
    {
        // slow, deliberate steps: one foot lifted high, set down, the next
        const float dx = c.m_target.x - c.m_pos.x, dz = c.m_target.z - c.m_pos.z, d = std::hypot( dx, dz );
        c.m_yaw = turnYaw( c.m_yaw, yawOf( dx, dz ), 1.5f, dt );
        c.m_phase += dt * 0.6f;
        const float ph = std::fmod( c.m_phase, 1.0f );
        step = std::sin( Pi * std::fmod( ph * 2.0f, 1.0f ) );
        if ( d < 0.05f || !heronOk( w, c.m_pos.x + dx / std::max( d, 0.01f ) * 0.05f, c.m_pos.z + dz / std::max( d, 0.01f ) * 0.05f ) )
        {
            c.m_state = HR_STAND;
            c.m_yaw = c.m_yaw;
            break;
        }
        const float v = 0.12f * step * dt;
        c.m_pos.x += dx / d * std::min( v, d );
        c.m_pos.z += dz / d * std::min( v, d );
        c.m_gait = 1.0f;
        headIdle( c, dt, 0.2f );
        break;
    }
    case HR_STRIKE:
    {
        // a long look down, then a quick stab
        const float t = c.m_t;
        strike = t < 1.5f ? smooth01( t / 1.5f ) * 0.4f : t < 1.7f ? 0.4f + 0.6f * ( t - 1.5f ) / 0.2f : std::max( 0.0f, 1.0f - ( t - 1.7f ) / 0.6f );
        if ( t > 2.5f ) c.m_state = HR_STAND, c.m_wait = c.m_rng.range( 3.0f, 6.0f );
        break;
    }
    case HR_FLY:
    {
        // big slow wingbeats, up and away
        fly = 1.0f;
        c.m_phase += 2.2f * dt;
        c.m_pos += c.m_vel * dt;
        c.m_vel.y = approach( c.m_vel.y, 0.8f, 1.0f, dt );
        c.m_yaw = turnYaw( c.m_yaw, yawOf( c.m_vel.x, c.m_vel.z ), 2.0f, dt );
        c.m_pitch = approach( c.m_pitch, -0.15f, 2.0f, dt );
        if ( c.m_t > 5.0f ) c.m_state = HR_GONE, c.m_visible = false, c.m_wait = c.m_rng.range( 10.0f, 16.0f );
        break;
    }
    case HR_GONE:
        if ( c.m_wait <= 0.0f && !w.m_ballFlying && w.m_since > 4.0f )
        {
            // back from the land side, so the last low glide is over the bank, never over the water
            const float a = c.m_aux[2] + Pi + c.m_rng.range( -0.5f, 0.5f );
            c.m_pos = { c.m_home.x + std::sin( a ) * 22.0f, c.m_home.y + 7.0f, c.m_home.z + std::cos( a ) * 22.0f };
            c.m_pos.y = std::max( c.m_pos.y, w.ground( c.m_pos.x, c.m_pos.z ) + 5.0f );
            c.m_state = HR_RETURN;
            fly = 1.0f;
            c.m_visible = true;
        }
        break;
    case HR_RETURN:
    {
        fly = 1.0f;
        Vector3     d = c.m_home - c.m_pos;
        const float dist = Vector3Length( d );
        c.m_phase += ( dist > 3.0f ? 1.0f : 2.4f ) * dt;   // a glide, beats to land
        if ( dist < 0.06f )
        {
            c.m_pos = c.m_home;
            c.m_state = HR_STAND;
            c.m_pitch = 0.0f;
            c.m_yaw = c.m_aux[2];
            c.m_wait = 3.0f;
            break;
        }
        d = d / dist;
        c.m_pos += d * std::min( clampf( dist * 0.8f, 0.8f, 5.0f ) * dt, dist );
        if ( dist2( c.m_pos, c.m_home ) > 0.3f || !heronOk( w, c.m_pos.x, c.m_pos.z ) ) c.m_pos.y = std::max( c.m_pos.y, w.ground( c.m_pos.x, c.m_pos.z ) + 0.45f );
        c.m_yaw = turnYaw( c.m_yaw, yawOf( d.x, d.z ), 3.0f, dt );
        c.m_pitch = approach( c.m_pitch, dist > 2.0f ? 0.1f : -0.4f, 3.0f, dt );
        break;
    }
    default: break;
    }
    if ( fly <= 0.0f && c.m_state != HR_GONE )
    {
        c.m_pos.y = w.ground( c.m_pos.x, c.m_pos.z );
        c.m_pitch = approach( c.m_pitch, 0.0f, 4.0f, dt );
    }
    const float sad = w.m_sad > 0.0f && fly <= 0.0f ? 1.0f : 0.0f;
    const float cheer = w.m_cheer > 0.0f && fly <= 0.0f ? 1.0f : 0.0f;
    // neck: tucked (an S down on the shoulders), stretched, the strike
    n[B_N1].m_rot = { -0.2f + 0.7f * tuck + 0.9f * strike + 0.3f * sad, c.m_headYaw * 0.3f, 0.0f };
    n[B_N2].m_rot = { -0.4f + 0.6f * tuck + 0.4f * strike + 0.2f * sad, c.m_headYaw * 0.3f, 0.0f };
    n[B_HEAD].m_rot = { 0.3f + c.m_headPitch * 0.6f - 0.9f * tuck + 0.3f * strike, c.m_headYaw * 0.4f, 0.2f * sad };
    n[B_N1].m_scale.y = 1.0f - 0.25f * tuck;
    const float br = std::sin( c.m_breath * 1.5f );
    n[B_BODY].m_scale = { 1.0f + 0.015f * br, 1.0f + 0.02f * br, 1.0f };
    n[B_BODY].m_rot.x = -0.05f + 0.25f * strike + 0.25f * sad;
    const float bl = c.m_blink < 0.0f ? 0.12f : 1.0f;
    n[B_EYEL].m_scale.y = n[B_EYER].m_scale.y = bl;
    if ( fly > 0.0f )
    {
        const float f = std::sin( 2.0f * Pi * c.m_phase );
        n[B_WINGL].m_rot = { 0.0f, -1.4f, 0.1f + 0.8f * f };
        n[B_WINGR].m_rot = { 0.0f, 1.4f, -0.1f - 0.8f * f };
        n[B_LEGL].m_rot.x = n[B_LEGR].m_rot.x = 1.4f;   // the legs trail behind
        n[B_N1].m_rot.x = 0.9f, n[B_N2].m_rot.x = -0.6f, n[B_HEAD].m_rot.x = -0.2f;   // the neck folded back in flight
        n[B_BODY].m_rot.x = 0.3f;
    }
    else
    {
        // standing on one leg; stalking lifts each foot high in turn
        const bool  first = std::fmod( c.m_phase, 1.0f ) < 0.5f;
        n[B_LEGL].m_rot.x = -0.9f * oneLeg - ( first ? 0.6f * step : 0.0f );
        n[B_SHINL].m_rot.x = 1.9f * oneLeg + ( first ? 1.0f * step : 0.0f );
        n[B_LEGR].m_rot.x = -( !first ? 0.6f * step : 0.0f );
        n[B_SHINR].m_rot.x = ( !first ? 1.0f * step : 0.0f );
        n[B_LEGR].m_rot.z = 0.08f * oneLeg;   // under the body's middle
        n[B_BODY].m_pos.y -= 0.01f * oneLeg;
        // a birdie: the wings open in a little dance
        const float wo = cheer * ( 0.6f + 0.3f * std::sin( c.m_age * 6.0f ) );
        n[B_WINGL].m_rot = { 0.0f, -0.4f * cheer, wo };
        n[B_WINGR].m_rot = { 0.0f, 0.4f * cheer, -wo };
        if ( cheer > 0.0f ) c.m_pos.y += 0.03f * std::fabs( std::sin( c.m_age * 6.0f ) );
    }
}

void eventHeronI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    if ( c.m_state == HR_FLY || c.m_state == HR_GONE || c.m_state == HR_RETURN ) return;
    const float d = dist2( e.m_pos, c.m_pos );
    if ( ( e.m_kind == DecorEventE::SPLASH && d < 12.0f ) || ( e.m_kind == DecorEventE::BALL_LANDED && d < 8.0f ) )
    {
        const float dx = c.m_pos.x - e.m_pos.x, dz = c.m_pos.z - e.m_pos.z, l = std::max( std::hypot( dx, dz ), 0.1f );
        c.m_state = HR_FLY;
        c.m_t = 0.0f;
        c.m_vel = { dx / l * 3.5f, 1.6f, dz / l * 3.5f };
        (void)w;
    }
}

// ---- Gull --------------------------------------------------------------------------------------------------------

enum GullStateE : int { GL_SAIL = 0, GL_STAND, GL_WALK, GL_UP, GL_LAND };

void buildGullI( ModelS &m )
{
    const Color white = { 252, 252, 250, 255 }, grey = { 176, 188, 202, 255 }, black = { 50, 50, 58, 255 }, beak = { 255, 214, 70, 255 }, leg = { 250, 170, 150, 255 };
    BirdShapeS  b;
    b.body.ellipsoid( {}, { 0.052f, 0.05f, 0.09f }, white, 0.0f );
    b.body.ellipsoid( { 0.0f, 0.0f, 0.04f }, { 0.046f, 0.046f, 0.05f }, white, 0.04f );
    b.body.paint( { 0.0f, 0.05f, -0.03f }, { 0.05f, 0.025f, 0.08f }, grey, 0.4f );
    b.bodyY = 0.05f;
    b.n1At = { 0.0f, 0.035f, 0.06f };
    b.n2At = {};
    b.headAt = {};
    b.head.ellipsoid( { 0.0f, 0.016f, 0.01f }, { 0.033f, 0.032f, 0.036f }, white, 0.0f );
    b.head.cone( { 0.0f, 0.01f, 0.038f }, { 0.0f, 0.004f, 0.07f }, 0.009f, 0.004f, beak, 0.004f );
    b.head.paint( { 0.0f, 0.004f, 0.064f }, { 0.006f, 0.006f, 0.006f }, { 236, 70, 60, 255 }, 0.3f );   // the red spot
    for ( float sd : { 1.0f, -1.0f } ) b.head.paint( { sd * 0.026f, 0.004f, 0.022f }, { 0.009f, 0.006f, 0.008f }, { 255, 160, 150, 110 }, 0.5f );
    b.eyeAt = { 0.021f, 0.022f, 0.022f }, b.eyeR = 0.009f, b.eyeYaw = 0.6f;
    b.headC = { 0.0f, 0.016f, 0.01f }, b.headR = { 0.033f, 0.032f, 0.036f };
    b.tailAt = { 0.0f, 0.01f, -0.085f }, b.tailRot = { -0.15f, 0.0f, 0.0f };
    b.tail.ellipsoid( { 0.0f, 0.0f, -0.025f }, { 0.028f, 0.008f, 0.035f }, white, 0.0f );
    for ( int s = 0; s < 2; ++s ) wingShape( b.wing[s], s == 0 ? 1.0f : -1.0f, 0.15f, 0.034f, 0.006f, grey, black, { 0, 0, 0, 0 } );
    b.wingAt = { 0.044f, 0.024f, 0.035f };
    for ( int s = 0; s < 2; ++s ) legShape( b.leg[s], 0.04f, 0.0045f, 0.016f, leg, true );
    b.legAt = { 0.018f, -0.03f, 0.0f };
    b.outline = 0.003f, b.shadow = 0.05f;
    addBird( m, b );
}

void updateGullI( CritterS &c, float dt, WorldS &w )
{
    const float postH = 1.15f;   // the post's top above the ground (the layer draws the post)
    if ( c.m_age == 0.0f )
    {
        c.m_state = c.m_variant == 0 ? GL_SAIL : GL_STAND;
        c.m_aux[0] = c.m_rng.range( 0.0f, 2.0f * Pi );   // the angle on its circle
        c.m_aux[1] = c.m_rng.range( 8.0f, 13.0f );       // the circle's radius
        c.m_wait = c.m_rng.range( 2.0f, 6.0f );
        if ( c.m_variant != 0 ) c.m_home.y = w.ground( c.m_home.x, c.m_home.z ) + ( c.m_variant == 1 ? postH : 0.0f );
    }
    poseRest( c, dt );
    c.m_wait -= dt;
    NodeS      *n = c.m_pose;
    float       flap = 0.0f, call = 0.0f;
    bool        air = false;
    const float stand = c.m_variant == 1 ? c.m_home.y : w.ground( c.m_pos.x, c.m_pos.z );
    switch ( c.m_state )
    {
    case GL_SAIL:
    case GL_UP:
    {
        // wheeling on the wind: a wide circle round home, banking, a few beats now and then
        air = true;
        const float r = c.m_aux[1];
        c.m_aux[0] += dt * 2.4f / r;
        const Vector3 want = { c.m_home.x + std::sin( c.m_aux[0] ) * r, ( c.m_variant == 0 ? c.m_home.y : w.ground( c.m_home.x, c.m_home.z ) + 8.0f ) + 1.2f * std::sin( c.m_aux[0] * 2.0f ),
                               c.m_home.z + std::cos( c.m_aux[0] ) * r };
        const Vector3 d = want - c.m_pos;
        c.m_pos += d * std::min( 1.0f, 1.5f * dt );
        const float tang = c.m_aux[0] + Pi * 0.5f;
        c.m_yaw = turnYaw( c.m_yaw, yawOf( std::sin( tang ), std::cos( tang ) ), 3.0f, dt );
        c.m_pitch = approach( c.m_pitch, 0.0f, 2.0f, dt );
        flap = std::sin( c.m_age * 0.6f + c.m_aux[3] ) > 0.6f ? 1.0f : 0.0f;
        if ( c.m_state == GL_UP && c.m_t > 8.0f && !w.m_ballFlying && w.m_since > 3.0f ) c.m_state = GL_LAND, c.m_t = 0.0f;
        break;
    }
    case GL_LAND:
    {
        air = true;
        const Vector3 home = { c.m_home.x, c.m_variant == 1 ? c.m_home.y : w.ground( c.m_home.x, c.m_home.z ), c.m_home.z };
        Vector3       d = home - c.m_pos;
        const float   dist = Vector3Length( d );
        flap = dist < 2.0f ? 1.0f : 0.0f;
        if ( dist < 0.06f )
        {
            c.m_pos = home;
            c.m_state = GL_STAND;
            c.m_pitch = 0.0f;
            c.m_wait = 3.0f;
            c.m_crouch = 1.0f;
            break;
        }
        d = d / dist;
        c.m_pos += d * std::min( clampf( dist, 1.0f, 5.0f ) * dt, dist );
        c.m_yaw = turnYaw( c.m_yaw, yawOf( d.x, d.z ), 3.0f, dt );
        c.m_pitch = approach( c.m_pitch, dist < 2.0f ? -0.5f : 0.15f, 3.0f, dt );
        break;
    }
    case GL_STAND:
    {
        c.m_pos.y = stand;
        c.m_crouch = approach( c.m_crouch, 0.0f, 5.0f, dt );
        c.m_gait = approach( c.m_gait, 0.0f, 6.0f, dt );
        if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 60.0f ) watchPoint( c, headAt( c, 0.1f ), w.m_ball, dt, 1.3f, 2.0f );
        else headIdle( c, dt, 1.0f );
        // the call: the head thrown back, the beak to the sky
        const float u = std::fmod( c.m_age * 0.13f + c.m_aux[3], 1.0f );
        if ( u < 0.07f ) call = std::sin( Pi * u / 0.07f );
        if ( u < 0.005f ) w.sound( SoundE::CHIRP, c.m_pos, 0.35f );
        if ( c.m_variant == 2 && c.m_wait <= 0.0f )
        {
            for ( int i = 0; i < 8; ++i )
            {
                const float a = c.m_rng.range( 0.0f, 2.0f * Pi ), dd = c.m_rng.range( 0.5f, 2.0f );
                const float x = c.m_pos.x + std::sin( a ) * dd, z = c.m_pos.z + std::cos( a ) * dd;
                if ( std::hypot( x - c.m_home.x, z - c.m_home.z ) < c.m_radius && w.walkable( x, z ) )
                {
                    c.m_target = { x, 0.0f, z };
                    c.m_state = GL_WALK;
                    break;
                }
            }
            c.m_wait = c.m_rng.range( 3.0f, 7.0f );
        }
        break;
    }
    case GL_WALK:
        if ( walkTowards( c, w, c.m_target, dt, 0.35f, 0.09f, 4.0f ) ) c.m_state = GL_STAND;
        settle( c, w );
        headIdle( c, dt, 0.3f );
        break;
    default: break;
    }
    const float bl = c.m_blink < 0.0f ? 0.12f : 1.0f;
    n[B_EYEL].m_scale.y = n[B_EYER].m_scale.y = bl;
    n[B_HEAD].m_rot = { c.m_headPitch - 0.9f * call, c.m_headYaw, 0.0f };
    n[B_N1].m_rot.x = -0.2f * call;
    if ( air )
    {
        const float f = flap * std::sin( c.m_age * 9.0f );
        const float bank = c.m_state == GL_SAIL || c.m_state == GL_UP ? 0.35f : 0.0f;
        n[B_WINGL].m_rot = { 0.0f, -1.45f, 0.15f + 0.7f * f };
        n[B_WINGR].m_rot = { 0.0f, 1.45f, -0.15f - 0.7f * f };
        n[B_BODY].m_rot.z = bank;
        n[B_LEGL].m_rot.x = n[B_LEGR].m_rot.x = 1.3f;
        n[B_BODY].m_pos.y -= 0.03f;
    }
    else
    {
        float lift = 0.0f;
        const float a = legCycle( c.m_phase, 0.4f, lift ) * c.m_gait, b2 = legCycle( c.m_phase + 0.5f, 0.4f, lift ) * c.m_gait;
        n[B_LEGL].m_rot.x = a;
        n[B_LEGR].m_rot.x = b2;
        n[B_BODY].m_rot.z = 0.08f * c.m_gait * std::sin( 2.0f * Pi * c.m_phase );
        n[B_BODY].m_pos.y -= 0.01f * c.m_crouch;
        if ( w.m_cheer > 0.0f )
        {
            const float wo = 0.5f + 0.5f * std::sin( c.m_age * 10.0f );
            n[B_WINGL].m_rot = { 0.0f, -0.5f, wo };
            n[B_WINGR].m_rot = { 0.0f, 0.5f, -wo };
        }
        if ( w.m_sad > 0.0f ) n[B_HEAD].m_rot.x += 0.4f, n[B_HEAD].m_rot.z = 0.3f;
    }
    const float br = std::sin( c.m_breath * 3.5f );
    n[B_BODY].m_scale = { 1.0f + 0.02f * br, 1.0f + 0.02f * br, 1.0f };
}

void eventGullI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    if ( c.m_state != GL_STAND && c.m_state != GL_WALK ) return;
    const float d = dist2( e.m_pos, c.m_pos );
    if ( ( e.m_kind == DecorEventE::SHOT_STRUCK && d < 15.0f ) || ( e.m_kind == DecorEventE::BALL_LANDED && d < 10.0f ) )
    {
        c.m_state = GL_UP;
        c.m_t = 0.0f;
        c.m_aux[0] = std::atan2( c.m_pos.x - c.m_home.x, c.m_pos.z - c.m_home.z );
        w.sound( SoundE::CHIRP, c.m_pos, 0.6f );
    }
}

// ---- Owl ---------------------------------------------------------------------------------------------------------

void buildOwlI( ModelS &m )
{
    const Color fur = { 156, 112, 74, 255 }, face = { 250, 232, 200, 255 }, belly = { 236, 210, 170, 255 }, dark = { 112, 78, 52, 255 };
    BirdShapeS  b;
    b.body.ellipsoid( {}, { 0.062f, 0.075f, 0.058f }, fur, 0.0f );
    b.body.paint( { 0.0f, -0.01f, 0.04f }, { 0.045f, 0.06f, 0.035f }, belly, 0.45f );
    for ( int k = 0; k < 6; ++k ) b.body.paint( { ( k % 2 ? 0.015f : -0.015f ), -0.035f + 0.013f * k, 0.056f }, { 0.006f, 0.004f, 0.006f }, dark, 0.3f );   // little chevrons
    b.bodyY = 0.08f;
    b.n1At = { 0.0f, 0.05f, 0.0f };
    b.n2At = {};
    b.headAt = {};
    b.head.ellipsoid( { 0.0f, 0.035f, 0.0f }, { 0.066f, 0.056f, 0.058f }, fur, 0.0f );
    for ( float sd : { 1.0f, -1.0f } )
    {
        b.head.paint( { sd * 0.024f, 0.035f, 0.05f }, { 0.026f, 0.026f, 0.02f }, face, 0.3f );   // the face's two round discs
        b.head.cone( { sd * 0.035f, 0.07f, 0.0f }, { sd * 0.05f, 0.1f, -0.008f }, 0.013f, 0.003f, fur, 0.008f );   // the ear tufts
    }
    b.head.cone( { 0.0f, 0.03f, 0.048f }, { 0.0f, 0.016f, 0.062f }, 0.008f, 0.003f, { 240, 180, 80, 255 }, 0.004f );
    b.eyeAt = { 0.022f, 0.04f, 0.046f }, b.eyeR = 0.014f, b.eyeYaw = 0.3f, b.iris = { 40, 28, 20, 255 };
    b.headC = { 0.0f, 0.035f, 0.0f }, b.headR = { 0.066f, 0.056f, 0.058f };
    b.tailAt = { 0.0f, -0.06f, -0.04f }, b.tailRot = { 0.6f, 0.0f, 0.0f };
    b.tail.ellipsoid( { 0.0f, -0.02f, 0.0f }, { 0.025f, 0.03f, 0.01f }, dark, 0.0f );
    for ( int s = 0; s < 2; ++s ) wingShape( b.wing[s], s == 0 ? 1.0f : -1.0f, 0.08f, 0.05f, 0.012f, fur, dark, { 236, 210, 170, 255 } );
    b.wingAt = { 0.055f, 0.03f, 0.03f };
    b.wingRot = { -1.1f, 0.0f, 0.0f };
    for ( int s = 0; s < 2; ++s ) legShape( b.leg[s], 0.012f, 0.008f, 0.014f, { 240, 180, 90, 255 }, true );
    b.legAt = { 0.02f, -0.07f, 0.02f };
    b.outline = 0.003f, b.shadow = 0.0f;
    addBird( m, b );
    // the golden ring round each eye
    for ( float sd : { 1.0f, -1.0f } )
    {
        Sculpt s;
        s.ellipsoid( {}, { 0.017f, 0.018f, 0.007f }, { 250, 180, 60, 255 } );
        m.add( B_HEAD, s, { sd * 0.022f, 0.04f, 0.042f }, { 0.0f, sd * 0.3f, 0.0f }, 14, 0 );
    }
}

void updateOwlI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f ) c.m_aux[2] = c.m_yaw;
    poseRest( c, dt );
    NodeS *n = c.m_pose;
    // an owl turns its head, never its body; very far round, and back slowly
    if ( w.m_ballFlying ) watchPoint( c, headAt( c, 0.15f ), w.m_ball, dt, 2.4f, 0.0f );
    else
    {
        const float k = std::min( 1.0f, 1.5f * dt );
        const float glance = std::floor( c.m_age * 0.25f + c.m_aux[3] );
        c.m_headYaw += ( 1.3f * std::sin( glance * 7.31f ) - c.m_headYaw ) * k;
        c.m_headPitch += ( 0.1f * std::sin( c.m_age * 0.4f ) - c.m_headPitch ) * k;
    }
    c.m_yaw = c.m_aux[2];
    // the slow owl blink (and now and then a wink)
    const float blinkT = std::fmod( c.m_age * 0.22f + c.m_aux[3], 1.0f );
    const float shut = blinkT < 0.08f ? std::sin( Pi * blinkT / 0.08f ) : 0.0f;
    const bool  wink = std::fmod( std::floor( c.m_age * 0.22f + c.m_aux[3] ), 3.0f ) < 1.0f;
    const float sleepy = w.m_sad > 0.0f ? 0.5f : 0.0f;
    n[B_EYEL].m_scale.y = 1.0f - std::max( 0.9f * shut, sleepy );
    n[B_EYER].m_scale.y = 1.0f - std::max( wink ? 0.0f : 0.9f * shut, sleepy );
    n[B_HEAD].m_rot = { c.m_headPitch, c.m_headYaw, 0.25f * std::sin( c.m_age * 0.3f ) * ( w.m_ballFlying ? 0.0f : 1.0f ) };
    const float br = std::sin( c.m_breath * 2.0f );
    const float puff = w.m_sad > 0.0f ? 0.08f : 0.0f;
    n[B_BODY].m_scale = { 1.0f + 0.025f * br + puff, 1.0f + 0.03f * br + puff, 1.0f + puff };
    if ( w.m_cheer > 0.0f )
    {
        // a birdie: the wings flutter, a happy bob
        const float f = std::sin( c.m_age * 18.0f );
        n[B_WINGL].m_rot.z += 0.7f + 0.4f * f;
        n[B_WINGR].m_rot.z -= 0.7f + 0.4f * f;
        n[B_BODY].m_pos.y += 0.01f * std::fabs( std::sin( c.m_age * 7.0f ) );
    }
}

void eventOwlI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    if ( e.m_kind == DecorEventE::HOLED && e.m_strokes < e.m_par ) w.sound( SoundE::CHIRP, c.m_pos, 0.3f );
}

}   // namespace

void buildDuckVariant( ModelS &m, int v )
{
    buildBird( m, v );
}

#define EVERGREEN_WRAP( N )                                                                                    \
    void build##N( ModelS &m ) { build##N##I( m ); }                                                           \
    void update##N( CritterS &c, float dt, WorldS &w ) { update##N##I( c, dt, w ); }                           \
    void event##N( CritterS &c, const DecorEventS &e, WorldS &w ) { event##N##I( c, e, w ); }
EVERGREEN_WRAP( Sparrow )
EVERGREEN_WRAP( Duck )
EVERGREEN_WRAP( Swan )
EVERGREEN_WRAP( Heron )
EVERGREEN_WRAP( Gull )
EVERGREEN_WRAP( Owl )

}   // namespace evergreen
