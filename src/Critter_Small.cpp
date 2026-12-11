/**
 * @file Critter_Small.cpp
 * @brief The small ones: the frog on its lily pad, the fish that jumps after a splash, butterflies, dragonflies, the
 *        evening's fireflies and the orchard's bees.
 * @author Rene Weller
 */
#include "Critters.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

// ---- Frog ------------------------------------------------------------------------------------------------------

enum FrogNodeE : int { FG_BODY = 0, FG_THROAT, FG_FL, FG_FR, FG_BL, FG_BR, FG_EYEL, FG_EYER };
enum FrogStateE : int { FR_SIT = 0, FR_JUMP, FR_UNDER, FR_RISE };

void buildFrogI( ModelS &m )
{
    const Color top = { 110, 196, 84, 255 }, low = { 226, 244, 176, 255 }, spot = { 76, 150, 64, 255 };
    m.m_outline = 0.0018f;
    m.m_shadow = 0.0f;
    {
        Sculpt s;   // a soft round body and a wide, smiling head in one piece, with bulging eye domes
        s.ellipsoid( { 0.0f, 0.0f, -0.008f }, { 0.036f, 0.026f, 0.04f }, top, 0.0f );
        s.ellipsoid( { 0.0f, 0.008f, 0.026f }, { 0.034f, 0.022f, 0.026f }, top, 0.018f );
        for ( float sd : { 1.0f, -1.0f } ) s.ellipsoid( { sd * 0.019f, 0.026f, 0.03f }, { 0.014f, 0.013f, 0.013f }, top, 0.008f );
        s.paintBelow( -0.006f, 0.008f, low );
        s.paint( { 0.0f, 0.0f, 0.05f }, { 0.03f, 0.012f, 0.02f }, low, 0.4f );
        s.paint( { 0.0f, 0.004f, 0.05f }, { 0.022f, 0.0018f, 0.01f }, { 60, 110, 50, 255 }, 0.3f );   // the wide smile
        for ( float sd : { 1.0f, -1.0f } ) s.paint( { sd * 0.026f, 0.002f, 0.036f }, { 0.008f, 0.006f, 0.008f }, { 255, 150, 150, 160 }, 0.5f );
        s.paint( { 0.012f, 0.024f, -0.02f }, { 0.007f, 0.004f, 0.007f }, spot, 0.4f );
        s.paint( { -0.01f, 0.022f, -0.006f }, { 0.006f, 0.004f, 0.006f }, spot, 0.4f );
        m.add( -1, s, { 0.0f, 0.026f, 0.0f }, {}, 30 );
    }
    {
        Sculpt s;   // the throat pouch
        s.ellipsoid( {}, { 0.015f, 0.01f, 0.012f }, { 244, 250, 200, 255 } );
        m.add( FG_BODY, s, { 0.0f, -0.012f, 0.036f }, {}, 12 );
    }
    for ( float sd : { 1.0f, -1.0f } )   // fore legs with round toes
    {
        Sculpt s;
        s.cone( {}, { 0.0f, -0.02f, 0.006f }, 0.0055f, 0.0045f, top, 0.0f );
        for ( float a : { -0.5f, 0.0f, 0.5f } ) s.ellipsoid( { std::sin( a ) * 0.008f, -0.022f, 0.006f + std::cos( a ) * 0.008f }, { 0.0035f, 0.0025f, 0.0035f }, low, 0.003f );
        m.add( FG_BODY, s, { sd * 0.022f, -0.006f, 0.024f }, {}, 12 );
    }
    for ( float sd : { 1.0f, -1.0f } )   // hind legs, folded at the sides, with big webbed feet
    {
        Sculpt s;
        s.ellipsoid( { 0.0f, 0.004f, -0.012f }, { 0.012f, 0.016f, 0.024f }, top, 0.0f );
        s.cone( { 0.0f, -0.006f, -0.028f }, { 0.0f, -0.018f, 0.01f }, 0.006f, 0.005f, top, 0.004f );
        s.ellipsoid( { 0.0f, -0.021f, 0.02f }, { 0.012f, 0.003f, 0.016f }, low, 0.004f );
        m.add( FG_BODY, s, { sd * 0.029f, -0.004f, -0.016f }, {}, 14 );
    }
    m.eyes( FG_BODY, { 0.019f, 0.03f, 0.038f }, 0.0085f, 0.4f );
}

void updateFrogI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 1.0f, 4.0f ), c.m_pos.y = c.m_home.y + 0.025f;
    poseRest( c, dt );
    c.m_wait -= dt;
    float jump = -1.0f, squat = 0.0f;
    switch ( c.m_state )
    {
    case FR_SIT:
        if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 40.0f ) watchPoint( c, headAt( c, 0.04f ), w.m_ball, dt, 0.8f, 1.5f );
        else headIdle( c, dt, 0.5f );
        c.m_pos.y = c.m_home.y + 0.025f;
        if ( w.m_cheer > 0.0f )
        {
            // happy hops on the pad: squat, spring, land
            const float u = std::fmod( c.m_age, 1.1f ) / 1.1f;
            if ( u < 0.2f ) squat = std::sin( Pi * u / 0.2f );
            else if ( u < 0.6f ) c.m_pos.y += 0.05f * c.m_scale * std::sin( Pi * ( u - 0.2f ) / 0.4f ), jump = 0.25f * std::sin( Pi * ( u - 0.2f ) / 0.4f );
        }
        c.m_scale = kindOps( CritterKindE::FROG ).m_scale;
        break;
    case FR_JUMP:
    {
        const float u = clampf( c.m_t / 0.6f, 0.0f, 1.0f );
        if ( u < 0.15f ) squat = std::sin( Pi * u / 0.15f * 0.5f );   // anticipation
        else
        {
            const float k = ( u - 0.15f ) / 0.85f;
            c.m_pos.x = lerpf( c.m_vel.x, c.m_target.x, k );
            c.m_pos.z = lerpf( c.m_vel.z, c.m_target.z, k );
            c.m_pos.y = c.m_home.y + 0.025f + 0.32f * 4.0f * k * ( 1.0f - k ) - 0.05f * k * k * k;
            jump = k;
        }
        if ( u >= 1.0f )
        {
            w.sound( SoundE::PLOP, c.m_pos, 0.9f );
            c.m_state = FR_UNDER;
            c.m_visible = false;
            c.m_wait = c.m_rng.range( 6.0f, 10.0f );
        }
        break;
    }
    case FR_UNDER:
        if ( c.m_wait <= 0.0f && !w.m_ballFlying && w.m_since > 3.0f )
        {
            c.m_pos = c.m_home;
            c.m_pos.y = c.m_home.y + 0.025f;
            c.m_visible = true;
            c.m_state = FR_RISE;
            c.m_t = 0.0f;
        }
        break;
    case FR_RISE:
        c.m_scale = kindOps( CritterKindE::FROG ).m_scale * smooth01( c.m_t / 0.5f );
        if ( c.m_t > 0.5f ) c.m_state = FR_SIT, c.m_wait = 2.0f;
        break;
    default: break;
    }
    c.m_pitch = 0.0f;
    NodeS *n = c.m_pose;
    n[FG_BODY].m_rot = { c.m_headPitch * 0.5f, c.m_headYaw * 0.6f, 0.0f };
    const float bl = c.m_blink < 0.0f ? 0.1f : 1.0f;
    n[FG_EYEL].m_scale.y = n[FG_EYER].m_scale.y = bl;
    const float br = 1.0f + 0.4f * std::max( 0.0f, std::sin( c.m_age * 4.0f ) );   // the throat pulses
    n[FG_THROAT].m_scale = { br, br, br };
    n[FG_BODY].m_pos.y -= 0.01f * squat;
    n[FG_BODY].m_scale = { 1.0f + 0.08f * squat, 1.0f - 0.1f * squat, 1.0f };
    if ( jump >= 0.0f )
    {
        const float s = std::sin( Pi * jump );
        n[FG_BODY].m_rot.x = -0.5f * s;
        n[FG_BL].m_rot.x = n[FG_BR].m_rot.x = 1.4f * s;
        n[FG_FL].m_rot.x = n[FG_FR].m_rot.x = -1.0f * s;
        n[FG_BL].m_scale.z = n[FG_BR].m_scale.z = 1.0f + 0.6f * s;
    }
    else
    {
        n[FG_BODY].m_rot.x += -0.12f;   // sits up a little on its fore legs
        if ( w.m_sad > 0.0f ) n[FG_BODY].m_pos.y -= 0.008f, n[FG_BODY].m_rot.x += 0.25f, n[FG_EYEL].m_scale.y *= 0.6f, n[FG_EYER].m_scale.y *= 0.6f;
    }
}

void eventFrogI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    if ( c.m_state != FR_SIT ) return;
    const float d = dist2( e.m_pos, c.m_pos );
    if ( ( e.m_kind == DecorEventE::SPLASH && d < 16.0f ) || ( e.m_kind == DecorEventE::BALL_LANDED && d < 6.0f ) )
    {
        // jump in, away from it
        const float dx = c.m_pos.x - e.m_pos.x, dz = c.m_pos.z - e.m_pos.z, l = std::max( std::hypot( dx, dz ), 0.1f );
        c.m_state = FR_JUMP;
        c.m_t = 0.0f;
        c.m_vel = c.m_pos;
        for ( float len : { 1.6f, 1.1f, 0.7f } )
        {
            const Vector3 t = { c.m_pos.x + dx / l * len, 0, c.m_pos.z + dz / l * len };
            if ( w.swimmable( t.x, t.z, c.m_home.y ) )
            {
                c.m_target = t;
                c.m_yaw = yawOf( dx, dz );
                return;
            }
        }
        c.m_target = { c.m_pos.x + std::sin( c.m_yaw ) * 0.3f, 0, c.m_pos.z + std::cos( c.m_yaw ) * 0.3f };
    }
}

// ---- Fish --------------------------------------------------------------------------------------------------------

enum FishNodeE : int { FS_BODY = 0, FS_TAIL, FS_EYEL, FS_EYER };
enum FishStateE : int { FI_WAIT = 0, FI_LEAD, FI_JUMP };

void buildFishI( ModelS &m )
{
    const Color orange = { 255, 150, 64, 255 }, light = { 255, 238, 206, 255 }, fin = { 250, 110, 70, 255 };
    m.m_outline = 0.0025f;
    m.m_shadow = 0.0f;
    {
        Sculpt s;   // a chubby little fish with a round face
        s.ellipsoid( {}, { 0.03f, 0.038f, 0.075f }, orange, 0.0f );
        s.ellipsoid( { 0.0f, 0.004f, 0.035f }, { 0.03f, 0.034f, 0.04f }, orange, 0.02f );
        s.ellipsoid( { 0.0f, 0.036f, -0.01f }, { 0.004f, 0.02f, 0.035f }, fin, 0.006f );
        for ( float sd : { 1.0f, -1.0f } ) s.ellipsoid( { sd * 0.028f, -0.012f, 0.02f }, { 0.004f, 0.01f, 0.018f }, fin, 0.004f, { 0.0f, sd * 0.3f, 0.0f } );
        s.paintBelow( -0.008f, 0.012f, light );
        s.paint( { 0.0f, -0.004f, 0.074f }, { 0.012f, 0.004f, 0.008f }, { 200, 80, 60, 255 }, 0.3f );
        for ( float sd : { 1.0f, -1.0f } ) s.paint( { sd * 0.026f, -0.004f, 0.05f }, { 0.006f, 0.005f, 0.006f }, { 255, 140, 150, 150 }, 0.5f );
        m.add( -1, s, {}, {}, 28 );
    }
    {
        Sculpt s;
        s.ellipsoid( { 0.0f, 0.012f, -0.025f }, { 0.004f, 0.024f, 0.022f }, fin, 0.0f, { -0.5f, 0.0f, 0.0f } );
        s.ellipsoid( { 0.0f, -0.012f, -0.025f }, { 0.004f, 0.024f, 0.022f }, fin, 0.006f, { 0.5f, 0.0f, 0.0f } );
        m.add( FS_BODY, s, { 0.0f, 0.0f, -0.07f }, {}, 16 );
    }
    m.eyes( FS_BODY, { 0.022f, 0.012f, 0.052f }, 0.0085f, 0.7f );
}

void updateFishI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( c.m_stage ? 3.0f : 8.0f, c.m_stage ? 5.0f : 20.0f ), c.m_visible = false;
    poseRest( c, dt );
    c.m_wait -= dt;
    NodeS *n = c.m_pose;
    switch ( c.m_state )
    {
    case FI_WAIT:
        c.m_visible = false;
        if ( c.m_wait <= 0.0f )
        {
            // an idle jump somewhere in the pond, when someone could see it
            for ( int i = 0; i < 8; ++i )
            {
                const float a = c.m_rng.range( 0.0f, 2.0f * Pi ), d = c.m_rng.range( 0.5f, c.m_radius );
                const float x = c.m_home.x + std::sin( a ) * d, z = c.m_home.z + std::cos( a ) * d;
                if ( !w.swimmable( x, z, c.m_home.y ) ) continue;
                c.m_vel = { x, 0, z };
                c.m_state = FI_LEAD;
                c.m_t = 0.0f;
                break;
            }
            c.m_wait = c.m_rng.range( c.m_stage ? 4.0f : 25.0f, c.m_stage ? 6.0f : 45.0f );
        }
        break;
    case FI_LEAD:   // a short wait before the jump (the splash's ripples)
        c.m_visible = false;
        if ( c.m_t > 0.25f )
        {
            const float a = c.m_rng.range( 0.0f, 2.0f * Pi );
            c.m_yaw = a;
            c.m_state = FI_JUMP;
            c.m_t = 0.0f;
            c.m_pos = { c.m_vel.x, c.m_home.y, c.m_vel.z };
            c.m_target = { c.m_vel.x + std::sin( a ) * 0.9f, c.m_home.y, c.m_vel.z + std::cos( a ) * 0.9f };
            w.sound( SoundE::PLOP, c.m_pos, 0.6f );
        }
        break;
    case FI_JUMP:
    {
        c.m_visible = true;
        const float u = clampf( c.m_t / 0.8f, 0.0f, 1.0f );
        c.m_pos.x = lerpf( c.m_vel.x, c.m_target.x, u );
        c.m_pos.z = lerpf( c.m_vel.z, c.m_target.z, u );
        c.m_pos.y = c.m_home.y - 0.03f + 0.62f * 4.0f * u * ( 1.0f - u );
        c.m_pitch = clampf( -( 1.0f - 2.0f * u ) * 1.15f, -1.2f, 1.2f );
        n[FS_TAIL].m_rot.y = 0.5f * std::sin( c.m_t * 30.0f );
        n[FS_BODY].m_rot.y = 0.12f * std::sin( c.m_t * 30.0f - 1.0f );
        if ( u >= 1.0f )
        {
            w.sound( SoundE::PLOP, c.m_pos, 0.7f );
            c.m_state = FI_WAIT;
            c.m_visible = false;
        }
        break;
    }
    default: break;
    }
}

void eventFishI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    if ( e.m_kind == DecorEventE::SPLASH && c.m_state == FI_WAIT && dist2( e.m_pos, c.m_home ) < 30.0f )
    {
        // curious: it jumps beside the splash
        for ( float len : { 1.4f, 2.4f, 0.9f } )
        {
            const float x = e.m_pos.x + len, z = e.m_pos.z - len * 0.5f;
            if ( w.swimmable( x, z, c.m_home.y ) )
            {
                c.m_vel = { x, 0, z };
                c.m_state = FI_LEAD;
                c.m_t = -0.5f;
                return;
            }
        }
    }
}

// ---- Butterfly and dragonfly -------------------------------------------------------------------------------------

enum WingedNodeE : int { WG_BODY = 0, WG_WL1, WG_WR1, WG_WL2, WG_WR2 };

/** @brief The butterflies' colours (front wing, its edge, the hind wing, the spot). */
const Color ButterflyColours[4][4] = {
    { { 255, 170, 60, 255 }, { 120, 70, 50, 255 }, { 255, 200, 90, 255 }, { 255, 250, 230, 255 } },    // a fox-orange
    { { 140, 190, 255, 255 }, { 70, 90, 160, 255 }, { 180, 210, 255, 255 }, { 255, 255, 255, 255 } },   // a blue
    { { 255, 246, 170, 255 }, { 200, 170, 80, 255 }, { 255, 250, 200, 255 }, { 255, 160, 80, 255 } },   // a brimstone
    { { 255, 180, 210, 255 }, { 150, 80, 110, 255 }, { 255, 210, 230, 255 }, { 255, 255, 255, 255 } },  // a pink
};

void buildButterflyI( ModelS &m )
{
    m.m_outline = 0.001f;
    m.m_shadow = 0.0f;
    {
        Sculpt s;
        s.ellipsoid( {}, { 0.0045f, 0.0045f, 0.02f }, { 70, 54, 50, 255 } );
        s.ellipsoid( { 0.0f, 0.001f, 0.022f }, { 0.006f, 0.006f, 0.006f }, { 70, 54, 50, 255 }, 0.003f );
        for ( float sd : { 1.0f, -1.0f } )
        {
            s.cone( { sd * 0.002f, 0.004f, 0.026f }, { sd * 0.008f, 0.016f, 0.04f }, 0.0009f, 0.0009f, { 70, 54, 50, 255 }, 0.001f );
            s.ellipsoid( { sd * 0.008f, 0.016f, 0.04f }, { 0.0022f, 0.0022f, 0.0022f }, { 70, 54, 50, 255 }, 0.001f );
        }
        m.add( -1, s, {}, {}, 18 );
    }
    // one set of wings per colour (WG_WL1.. for the first, the rest switched by the variant)
    for ( int v = 0; v < 4; ++v )
        for ( float sd : { 1.0f, -1.0f } )
        {
            const Color *c = ButterflyColours[v];
            Sculpt       s;
            s.ellipsoid( { sd * 0.026f, 0.0f, 0.012f }, { 0.026f, 0.0016f, 0.021f }, c[0], 0.0f, { 0.0f, sd * 0.25f, 0.0f } );
            s.ellipsoid( { sd * 0.019f, 0.0f, -0.014f }, { 0.019f, 0.0016f, 0.016f }, c[2], 0.004f );
            s.paint( { sd * 0.046f, 0.0f, 0.022f }, { 0.012f, 0.01f, 0.012f }, c[1], 0.4f );
            s.paint( { sd * 0.03f, 0.0f, 0.014f }, { 0.006f, 0.01f, 0.006f }, c[3], 0.3f );
            m.add( WG_BODY, s, { sd * 0.003f, 0.002f, 0.004f }, {}, 22 );
        }
}

void updateButterflyI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f )
    {
        c.m_target = c.m_pos;
        c.m_wait = c.m_rng.range( 0.0f, 2.0f );
        c.m_aux[0] = c.m_rng.range( 0.0f, 6.0f );
    }
    poseRest( c, dt );
    c.m_wait -= dt;
    const float ground = w.ground( c.m_pos.x, c.m_pos.z );
    if ( c.m_state == 0 )   // fluttering
    {
        c.m_phase += 7.5f * dt;
        if ( c.m_wait <= 0.0f )
        {
            for ( int i = 0; i < 8; ++i )
            {
                const float a = c.m_rng.range( 0.0f, 2.0f * Pi ), d = c.m_rng.range( 1.0f, 3.5f );
                const float x = c.m_pos.x + std::sin( a ) * d, z = c.m_pos.z + std::cos( a ) * d;
                if ( std::hypot( x - c.m_home.x, z - c.m_home.z ) > c.m_radius || w.m_terrain->waterLevelAt( x, z ) != Terrain::NoWater ) continue;
                c.m_target = { x, w.ground( x, z ) + c.m_rng.range( 0.4f, 1.5f ), z };
                break;
            }
            c.m_wait = c.m_rng.range( 2.0f, 4.0f );
            if ( c.m_rng.below( 5 ) == 0 )
            {
                c.m_state = 1;   // lands for a while
                c.m_target.y = w.ground( c.m_target.x, c.m_target.z ) + 0.04f;
                c.m_wait = c.m_rng.range( 3.0f, 5.0f );
            }
        }
        // a birdie: they dance round each other a little higher
        if ( w.m_cheer > 0.0f ) c.m_target.y = std::max( c.m_target.y, ground + 1.2f );
    }
    else
    {
        c.m_phase += 0.5f * dt;
        if ( c.m_wait <= 0.0f || w.m_since < 1.0f ) c.m_state = 0, c.m_wait = 0.1f;
    }
    Vector3     d = c.m_target - c.m_pos;
    const float dist = Vector3Length( d );
    if ( dist > 0.05f )
    {
        d = d / dist;
        const float speed = c.m_state == 0 ? 0.7f : 0.5f;
        c.m_pos += d * ( std::min( speed, dist * 2.0f ) * dt );
        c.m_yaw = turnYaw( c.m_yaw, yawOf( d.x, d.z ), 3.0f, dt );
    }
    // the unsteady flutter: bobbing on every wing beat
    const float bob = c.m_state == 0 ? 0.03f * std::sin( 2.0f * Pi * c.m_phase ) : 0.0f;
    c.m_pos.y = std::max( c.m_pos.y + bob * dt * 20.0f, ground + 0.03f );
    c.m_pitch = c.m_state == 0 ? 0.25f * std::sin( 2.0f * Pi * c.m_phase ) : 0.0f;
    const float a = c.m_state == 0 ? 0.15f + 0.95f * std::sin( 2.0f * Pi * c.m_phase ) : 1.3f + 0.15f * std::sin( 2.0f * Pi * c.m_phase * 6.0f );
    const int   v = c.m_variant & 3;
    for ( int k = 0; k < 4; ++k )
    {
        c.m_pose[1 + k * 2].m_on = c.m_pose[2 + k * 2].m_on = k == v;
        c.m_pose[1 + k * 2].m_rot.z = a;
        c.m_pose[2 + k * 2].m_rot.z = -a;
    }
}

void eventButterflyI( CritterS &, const DecorEventS &, WorldS & ) {}

void buildDragonflyI( ModelS &m )
{
    const Color body = { 60, 190, 210, 255 }, dark = { 30, 100, 140, 255 };
    m.m_outline = 0.001f;
    m.m_shadow = 0.0f;
    {
        Sculpt s;
        s.ellipsoid( { 0.0f, 0.0f, 0.02f }, { 0.006f, 0.006f, 0.012f }, body );
        s.ellipsoid( { 0.0f, 0.001f, 0.036f }, { 0.0075f, 0.0065f, 0.006f }, body, 0.003f );
        for ( float sd : { 1.0f, -1.0f } ) s.ellipsoid( { sd * 0.0045f, 0.003f, 0.039f }, { 0.004f, 0.004f, 0.004f }, { 40, 60, 90, 255 }, 0.002f );
        s.cone( { 0.0f, 0.0f, 0.01f }, { 0.0f, 0.004f, -0.065f }, 0.0035f, 0.002f, body, 0.003f );
        for ( int i = 0; i < 6; ++i ) s.paint( { 0.0f, 0.0f, -0.004f - 0.011f * i }, { 0.006f, 0.006f, 0.002f }, dark, 0.3f );
        m.add( -1, s, {}, {}, 22 );
    }
    for ( float sd : { 1.0f, -1.0f } )
        for ( int k = 0; k < 2; ++k )
        {
            Sculpt s;
            s.ellipsoid( { sd * 0.026f, 0.0f, 0.0f }, { 0.027f, 0.0012f, 0.0065f }, { 226, 244, 255, 255 } );
            s.paint( { sd * 0.048f, 0.0f, 0.0f }, { 0.004f, 0.004f, 0.004f }, { 90, 120, 150, 255 }, 0.3f );
            m.add( WG_BODY, s, { sd * 0.004f, 0.005f, 0.026f - 0.011f * k }, { 0, sd * ( k ? -0.2f : 0.2f ), 0 }, 18 );
        }
}

void updateDragonflyI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f ) c.m_target = c.m_pos, c.m_wait = c.m_rng.range( 0.2f, 2.0f );
    poseRest( c, dt );
    c.m_wait -= dt;
    c.m_phase += 28.0f * dt;
    if ( c.m_wait <= 0.0f )
    {
        for ( int i = 0; i < 10; ++i )
        {
            const float a = c.m_rng.range( 0.0f, 2.0f * Pi ), d = c.m_rng.range( 1.0f, 4.0f );
            const float x = c.m_pos.x + std::sin( a ) * d, z = c.m_pos.z + std::cos( a ) * d;
            if ( std::hypot( x - c.m_home.x, z - c.m_home.z ) > c.m_radius ) continue;
            c.m_target = { x, std::max( w.ground( x, z ), c.m_home.y ) + c.m_rng.range( 0.35f, 1.1f ), z };
            break;
        }
        c.m_wait = c.m_rng.range( 1.0f, 2.8f );
    }
    Vector3     d = c.m_target - c.m_pos;
    const float dist = Vector3Length( d );
    if ( dist > 0.04f )
    {
        d = d / dist;
        c.m_pos += d * ( std::min( 2.6f, dist * 5.0f ) * dt );
        c.m_yaw = turnYaw( c.m_yaw, yawOf( d.x, d.z ), 14.0f, dt );
    }
    c.m_pos.y = std::max( c.m_pos.y, w.ground( c.m_pos.x, c.m_pos.z ) + 0.2f );
    c.m_pos.y += 0.004f * std::sin( c.m_age * 17.0f );
    c.m_pitch = clampf( -d.y * 0.4f, -0.3f, 0.3f );
    NodeS      *n = c.m_pose;
    const float f = 0.45f * std::sin( c.m_phase * 2.0f * Pi );
    n[1].m_rot.z = f;
    n[2].m_rot.z = -f;
    n[3].m_rot.z = -f * 0.8f;
    n[4].m_rot.z = f * 0.8f;
}

void eventDragonflyI( CritterS &, const DecorEventS &, WorldS & ) {}

// ---- Firefly -----------------------------------------------------------------------------------------------------

void buildFireflyI( ModelS &m )
{
    MeshBuilder mb;
    blob( mb, {}, { 0.03f, 0.03f, 0.03f }, { 230, 255, 130, 255 }, { 190, 250, 90, 255 }, 8, 5 );
    m.add( -1, mb, { 0, 0, 0 } );
    m.m_shadow = 0.0f;
}

void updateFireflyI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f ) c.m_target = c.m_pos, c.m_aux[2] = c.m_rng.range( 0.0f, 6.0f );
    poseRest( c, dt );
    c.m_wait -= dt;
    if ( c.m_wait <= 0.0f )
    {
        const float a = c.m_rng.range( 0.0f, 2.0f * Pi ), d = c.m_rng.range( 0.5f, 2.5f );
        const float x = c.m_pos.x + std::sin( a ) * d, z = c.m_pos.z + std::cos( a ) * d;
        if ( std::hypot( x - c.m_home.x, z - c.m_home.z ) < c.m_radius ) c.m_target = { x, w.ground( x, z ) + c.m_rng.range( 0.4f, 1.6f ), z };
        c.m_wait = c.m_rng.range( 2.0f, 4.0f );
    }
    Vector3     d = c.m_target - c.m_pos;
    const float dist = Vector3Length( d );
    if ( dist > 0.05f ) c.m_pos += d / dist * ( 0.3f * dt );
    c.m_pos.y = std::max( c.m_pos.y, w.ground( c.m_pos.x, c.m_pos.z ) + 0.2f );
    const float s = std::sin( c.m_age * ( w.m_cheer > 0.0f ? 6.0f : 1.9f ) + c.m_aux[2] );
    c.m_aux[0] = std::pow( std::max( 0.0f, s ), 2.0f ) * 0.95f;
}

void eventFireflyI( CritterS &, const DecorEventS &, WorldS & ) {}

// ---- Bee ---------------------------------------------------------------------------------------------------------

void buildBeeI( ModelS &m )
{
    const Color yellow = { 255, 206, 60, 255 }, black = { 60, 46, 40, 255 };
    m.m_outline = 0.0012f;
    m.m_shadow = 0.0f;
    {
        Sculpt s;   // a round, fuzzy little bee with stripes, a big head and a smile
        s.ellipsoid( { 0.0f, 0.0f, -0.006f }, { 0.011f, 0.01f, 0.014f }, yellow );
        s.ellipsoid( { 0.0f, 0.002f, 0.012f }, { 0.009f, 0.009f, 0.008f }, black, 0.004f );
        s.cone( { 0.0f, -0.002f, -0.018f }, { 0.0f, -0.003f, -0.024f }, 0.002f, 0.0005f, black, 0.002f );
        for ( int i = 0; i < 2; ++i ) s.paint( { 0.0f, 0.0f, -0.003f - 0.008f * i }, { 0.014f, 0.014f, 0.0022f }, black, 0.25f );
        for ( float sd : { 1.0f, -1.0f } ) s.cone( { sd * 0.003f, 0.008f, 0.016f }, { sd * 0.007f, 0.016f, 0.02f }, 0.0008f, 0.0008f, black, 0.0008f );
        m.add( -1, s, {}, {}, 20 );
    }
    for ( float sd : { 1.0f, -1.0f } )
    {
        Sculpt s;
        s.ellipsoid( { sd * 0.009f, 0.0f, -0.002f }, { 0.01f, 0.0012f, 0.006f }, { 236, 248, 255, 255 }, 0.0f, { 0.0f, sd * 0.3f, 0.0f } );
        m.add( WG_BODY, s, { sd * 0.003f, 0.009f, 0.002f }, {}, 14 );
    }
    m.eyes( WG_BODY, { 0.0045f, 0.0045f, 0.017f }, 0.0028f, 0.5f );
}

void updateBeeI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f ) c.m_target = c.m_pos, c.m_aux[0] = c.m_rng.range( 0.0f, 6.0f );
    poseRest( c, dt );
    c.m_wait -= dt;
    c.m_phase += 40.0f * dt;
    // busy loops round the blossom, stopping at a flower now and then
    if ( c.m_wait <= 0.0f )
    {
        const float a = c.m_rng.range( 0.0f, 2.0f * Pi ), d = c.m_rng.range( 0.2f, c.m_radius );
        c.m_target = { c.m_home.x + std::sin( a ) * d, c.m_home.y + c.m_rng.range( -1.0f, 0.8f ), c.m_home.z + std::cos( a ) * d };
        c.m_target.y = std::max( c.m_target.y, w.ground( c.m_target.x, c.m_target.z ) + 0.25f );
        c.m_wait = c.m_rng.range( 0.8f, 2.2f );
    }
    Vector3     d = c.m_target - c.m_pos;
    const float dist = Vector3Length( d );
    if ( dist > 0.03f )
    {
        d = d / dist;
        c.m_pos += d * ( std::min( 1.4f, dist * 3.0f ) * dt );
        c.m_yaw = turnYaw( c.m_yaw, yawOf( d.x, d.z ), 8.0f, dt );
    }
    // the bumble: a wobble on top of the path; a birdie makes a happy loop
    const float loop = w.m_cheer > 0.0f ? 1.0f : 0.0f;
    c.m_pos.x += 0.12f * dt * std::sin( c.m_age * 7.0f + c.m_aux[0] ) + loop * 0.6f * dt * std::cos( c.m_age * 5.0f );
    c.m_pos.y += 0.1f * dt * std::sin( c.m_age * 9.0f ) + loop * 0.6f * dt * std::sin( c.m_age * 5.0f );
    c.m_pos.y = std::max( c.m_pos.y, w.ground( c.m_pos.x, c.m_pos.z ) + 0.15f );
    c.m_pitch = 0.1f * std::sin( c.m_age * 5.0f );
    const float f = 0.6f * std::sin( c.m_phase * 2.0f * Pi );
    c.m_pose[1].m_rot.z = f;
    c.m_pose[2].m_rot.z = -f;
}

void eventBeeI( CritterS &, const DecorEventS &, WorldS & ) {}

}   // namespace

#define EVERGREEN_WRAP( N )                                                                                    \
    void build##N( ModelS &m ) { build##N##I( m ); }                                                           \
    void update##N( CritterS &c, float dt, WorldS &w ) { update##N##I( c, dt, w ); }                           \
    void event##N( CritterS &c, const DecorEventS &e, WorldS &w ) { event##N##I( c, e, w ); }
EVERGREEN_WRAP( Frog )
EVERGREEN_WRAP( Fish )
EVERGREEN_WRAP( Butterfly )
EVERGREEN_WRAP( Dragonfly )
EVERGREEN_WRAP( Firefly )
EVERGREEN_WRAP( Bee )

}   // namespace evergreen
