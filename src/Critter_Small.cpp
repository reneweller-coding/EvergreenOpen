/**
 * @file Critter_Small.cpp
 * @brief The small ones: the frog on its lily pad, the fish that jumps after a splash, butterflies, dragonflies and
 *        the evening's fireflies.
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

enum FrogNodeE : int { FG_BODY = 0, FG_EYEL, FG_EYER, FG_THROAT, FG_FL, FG_FR, FG_BL, FG_BR };
enum FrogStateE : int { FR_SIT = 0, FR_JUMP, FR_UNDER, FR_RISE };

void buildFrogI( ModelS &m )
{
    const Color top = { 96, 176, 78, 255 }, low = { 196, 226, 150, 255 };
    MeshBuilder mb;
    blob( mb, {}, { 0.036f, 0.026f, 0.046f }, top, low, 12, 8 );
    blob( mb, { 0, 0.006f, 0.03f }, { 0.03f, 0.02f, 0.025f }, top, 8, 5 );
    for ( float sd : { 1.0f, -1.0f } ) blob( mb, { sd * 0.024f, -0.004f, 0.036f }, { 0.01f, 0.007f, 0.007f }, { 255, 170, 170, 255 }, 6, 3 );   // blush
    m.add( -1, mb, { 0, 0.03f, 0 } );
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        blob( mb, {}, { 0.013f, 0.014f, 0.013f }, top, { 120, 190, 90, 255 }, 8, 5 );
        blob( mb, { 0, 0.002f, 0.009f }, { 0.0095f, 0.0105f, 0.006f }, { 24, 20, 22, 255 }, 6, 4 );
        blob( mb, { 0.003f, 0.006f, 0.014f }, { 0.003f, 0.003f, 0.003f }, { 255, 255, 255, 255 }, 4, 3 );
        m.add( FG_BODY, mb, { sd * 0.02f, 0.02f, 0.03f }, { 0, sd * 0.35f, 0 } );
    }
    mb = MeshBuilder();
    blob( mb, { 0, 0, 0.0f }, { 0.016f, 0.012f, 0.014f }, { 236, 244, 190, 255 }, { 226, 230, 170, 255 }, 8, 4 );
    m.add( FG_BODY, mb, { 0, -0.012f, 0.035f } );
    for ( float sd : { 1.0f, -1.0f } )   // fore legs
    {
        mb = MeshBuilder();
        mb.tube( {}, { 0, -0.02f, 0.004f }, 0.005f, 5, top );
        blob( mb, { 0, -0.024f, 0.012f }, { 0.011f, 0.003f, 0.012f }, low, 6, 3 );
        m.add( FG_BODY, mb, { sd * 0.024f, -0.004f, 0.026f } );
    }
    for ( float sd : { 1.0f, -1.0f } )   // hind legs, folded
    {
        mb = MeshBuilder();
        blob( mb, { 0, 0.004f, -0.016f }, { 0.012f, 0.02f, 0.026f }, top, { 120, 190, 90, 255 }, 8, 5 );
        mb.tube( { 0, -0.008f, -0.03f }, { 0, -0.018f, 0.014f }, 0.0055f, 5, top );
        blob( mb, { 0, -0.022f, 0.022f }, { 0.013f, 0.003f, 0.02f }, low, 6, 3 );
        m.add( FG_BODY, mb, { sd * 0.03f, -0.002f, -0.02f } );
    }
}

void updateFrogI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 1.0f, 4.0f ), c.m_pos.y = c.m_home.y + 0.025f;
    poseRest( c, dt );
    c.m_wait -= dt;
    float jump = -1.0f;
    switch ( c.m_state )
    {
    case FR_SIT:
        if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 40.0f ) watchPoint( c, headAt( c, 0.04f ), w.m_ball, dt, 0.8f, 1.5f );
        else headIdle( c, dt, 0.5f );
        if ( w.m_cheer > 0.0f && std::fmod( c.m_age, 1.4f ) < 0.3f ) c.m_pos.y = c.m_home.y + 0.025f + 0.03f * std::sin( std::fmod( c.m_age, 1.4f ) / 0.3f * Pi );
        else c.m_pos.y = c.m_home.y + 0.025f;
        c.m_scale = kindOps( CritterKindE::FROG ).m_scale;
        break;
    case FR_JUMP:
    {
        const float u = clampf( c.m_t / 0.55f, 0.0f, 1.0f );
        c.m_pos.x = lerpf( c.m_vel.x, c.m_target.x, u );
        c.m_pos.z = lerpf( c.m_vel.z, c.m_target.z, u );
        c.m_pos.y = c.m_home.y + 0.025f + 0.32f * 4.0f * u * ( 1.0f - u ) - 0.05f * u * u * u;
        jump = u;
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
    n[FG_BODY].m_rot = { c.m_headPitch * 0.6f, c.m_headYaw * 0.6f, 0.0f };
    const float bl = c.m_blink < 0.0f ? 0.1f : 1.0f;
    n[FG_EYEL].m_scale.y = n[FG_EYER].m_scale.y = bl;
    const float br = 1.0f + 0.35f * std::max( 0.0f, std::sin( c.m_age * 4.0f ) );   // the throat pulses
    n[FG_THROAT].m_scale = { br, br, br };
    if ( jump >= 0.0f )
    {
        const float s = std::sin( Pi * jump );
        n[FG_BODY].m_rot.x = -0.5f * s;
        n[FG_BL].m_rot.x = n[FG_BR].m_rot.x = 1.4f * s;
        n[FG_FL].m_rot.x = n[FG_FR].m_rot.x = -1.0f * s;
        n[FG_BL].m_scale.z = n[FG_BR].m_scale.z = 1.0f + 0.5f * s;
    }
    else
    {
        n[FG_BODY].m_rot.x += -0.12f;   // sits up a little on its fore legs
        n[FG_BODY].m_pos.y += 0.006f * ( w.m_sad > 0.0f ? -1.0f : 0.0f );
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
        for ( float len : { 1.6f, 1.1f, 0.7f } )
        {
            const Vector3 t = { c.m_pos.x + dx / l * len, 0, c.m_pos.z + dz / l * len };
            if ( w.swimmable( t.x, t.z, c.m_home.y ) )
            {
                c.m_target = t;
                c.m_vel = c.m_pos;
                c.m_state = FR_JUMP;
                c.m_t = 0.0f;
                c.m_yaw = yawOf( dx, dz );
                return;
            }
        }
        c.m_state = FR_JUMP;
        c.m_target = { c.m_pos.x + std::sin( c.m_yaw ) * 0.3f, 0, c.m_pos.z + std::cos( c.m_yaw ) * 0.3f };
        c.m_vel = c.m_pos;
        c.m_t = 0.0f;
    }
}

// ---- Fish --------------------------------------------------------------------------------------------------------

enum FishNodeE : int { FS_BODY = 0, FS_TAIL, FS_EYEL, FS_EYER };
enum FishStateE : int { FI_WAIT = 0, FI_LEAD, FI_JUMP };

void buildFishI( ModelS &m )
{
    MeshBuilder mb;
    blob( mb, {}, { 0.032f, 0.036f, 0.09f }, { 238, 150, 70, 255 }, { 250, 232, 200, 255 }, 10, 7 );
    blob( mb, { 0, 0.034f, -0.01f }, { 0.004f, 0.022f, 0.04f }, { 224, 110, 60, 255 }, 5, 4 );   // the back fin
    m.add( -1, mb, { 0, 0, 0 } );
    mb = MeshBuilder();
    blob( mb, { 0, 0, -0.03f }, { 0.004f, 0.036f, 0.032f }, { 224, 110, 60, 255 }, 6, 4 );
    m.add( FS_BODY, mb, { 0, 0, -0.085f } );
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        blob( mb, {}, { 0.008f, 0.009f, 0.006f }, { 20, 16, 18, 255 }, 6, 4 );
        blob( mb, { 0.003f, 0.003f, 0.004f }, { 0.0025f, 0.0025f, 0.0025f }, { 255, 255, 255, 255 }, 4, 3 );
        m.add( FS_BODY, mb, { sd * 0.026f, 0.008f, 0.062f }, { 0, sd * 0.5f, 0 } );
    }
}

void updateFishI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 8.0f, 20.0f ), c.m_visible = false;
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
            c.m_wait = c.m_rng.range( 25.0f, 45.0f );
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
        n[FS_BODY].m_rot.z = 0.0f;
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

void buildButterflyI( ModelS &m )
{
    MeshBuilder mb;
    blob( mb, {}, { 0.004f, 0.004f, 0.022f }, { 60, 44, 40, 255 }, 6, 4 );
    blob( mb, { 0, 0.001f, 0.026f }, { 0.0055f, 0.0055f, 0.005f }, { 60, 44, 40, 255 }, 6, 4 );
    mb.tube( { 0, 0.003f, 0.03f }, { 0.006f, 0.014f, 0.042f }, 0.0008f, 4, { 60, 44, 40, 255 } );
    mb.tube( { 0, 0.003f, 0.03f }, { -0.006f, 0.014f, 0.042f }, 0.0008f, 4, { 60, 44, 40, 255 } );
    m.add( -1, mb, { 0, 0, 0 } );
    // wings: variant colours are set by tinting two meshes' colours in build (the default is an orange one)
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        blob( mb, { sd * 0.026f, 0.0f, 0.012f }, { 0.028f, 0.0015f, 0.022f }, { 255, 170, 60, 255 }, { 255, 130, 40, 255 }, 10, 3 );
        blob( mb, { sd * 0.02f, 0.0f, -0.016f }, { 0.02f, 0.0015f, 0.017f }, { 250, 190, 70, 255 }, { 240, 150, 50, 255 }, 10, 3 );
        blob( mb, { sd * 0.034f, 0.0008f, 0.016f }, { 0.007f, 0.001f, 0.007f }, { 60, 40, 50, 255 }, 6, 3 );
        m.add( WG_BODY, mb, { sd * 0.003f, 0.002f, 0.004f } );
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
                if ( std::hypot( x - c.m_home.x, z - c.m_home.z ) > c.m_radius ) continue;
                c.m_target = { x, w.ground( x, z ) + c.m_rng.range( 0.4f, 1.7f ), z };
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
    }
    else
    {
        c.m_phase += 0.5f * dt;
        if ( c.m_wait <= 0.0f ) c.m_state = 0, c.m_wait = 0.1f;
    }
    Vector3 d = c.m_target - c.m_pos;
    const float dist = Vector3Length( d );
    if ( dist > 0.05f )
    {
        d = d / dist;
        const float speed = c.m_state == 0 ? 0.7f : 0.5f;
        c.m_pos += d * ( std::min( speed, dist * 2.0f ) * dt );
        c.m_yaw = turnYaw( c.m_yaw, yawOf( d.x, d.z ), 3.0f, dt );
    }
    // the unsteady flutter: bobbing on every wing beat
    const float bob = c.m_state == 0 ? 0.03f * std::sin( 2.0f * Pi * c.m_phase * 1.0f ) : 0.0f;
    c.m_pos.y = std::max( c.m_pos.y + bob * dt * 20.0f, ground + 0.03f );
    c.m_pitch = c.m_state == 0 ? 0.25f * std::sin( 2.0f * Pi * c.m_phase ) : 0.0f;
    const float a = c.m_state == 0 ? 0.15f + 0.95f * std::sin( 2.0f * Pi * c.m_phase ) : 1.3f + 0.15f * std::sin( 2.0f * Pi * c.m_phase * 6.0f );
    c.m_pose[WG_WL1].m_rot.z = a;
    c.m_pose[WG_WR1].m_rot.z = -a;
}

void eventButterflyI( CritterS &, const DecorEventS &, WorldS & ) {}

void buildDragonflyI( ModelS &m )
{
    MeshBuilder mb;
    const Color body = { 60, 190, 200, 255 }, dark = { 30, 100, 130, 255 };
    blob( mb, { 0, 0, 0.02f }, { 0.006f, 0.006f, 0.014f }, body, dark, 6, 4 );   // thorax
    blob( mb, { 0, 0.001f, 0.038f }, { 0.007f, 0.007f, 0.007f }, body, dark, 6, 4 );   // head
    blob( mb, { 0.004f, 0.004f, 0.042f }, { 0.004f, 0.004f, 0.004f }, { 20, 20, 30, 255 }, 5, 3 );
    blob( mb, { -0.004f, 0.004f, 0.042f }, { 0.004f, 0.004f, 0.004f }, { 20, 20, 30, 255 }, 5, 3 );
    for ( int i = 0; i < 6; ++i ) blob( mb, { 0, 0, -0.005f - 0.012f * i }, { 0.0035f, 0.0035f, 0.008f }, i % 2 ? dark : body, 5, 3 );
    m.add( -1, mb, { 0, 0, 0 } );
    for ( float sd : { 1.0f, -1.0f } )
        for ( int k = 0; k < 2; ++k )
        {
            mb = MeshBuilder();
            blob( mb, { sd * 0.024f, 0.0f, 0.0f }, { 0.026f, 0.0012f, 0.007f }, { 220, 240, 255, 255 }, { 200, 228, 250, 255 }, 8, 3 );
            m.add( WG_BODY, mb, { sd * 0.004f, 0.005f, 0.026f - 0.012f * k }, { 0, sd * ( k ? -0.2f : 0.2f ), 0 } );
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
    Vector3 d = c.m_target - c.m_pos;
    const float dist = Vector3Length( d );
    if ( dist > 0.04f )
    {
        d = d / dist;
        c.m_pos += d * ( std::min( 2.6f, dist * 5.0f ) * dt );
        c.m_yaw = turnYaw( c.m_yaw, yawOf( d.x, d.z ), 14.0f, dt );
    }
    c.m_pos.y = std::max( c.m_pos.y, w.ground( c.m_pos.x, c.m_pos.z ) + 0.2f ) + 0.0f;
    const float hover = 0.004f * std::sin( c.m_age * 17.0f );
    c.m_pos.y += hover;
    c.m_pitch = clampf( -d.y * 0.4f, -0.3f, 0.3f );
    NodeS *n = c.m_pose;
    const float f = 0.45f * std::sin( c.m_phase * 2.0f * Pi / 6.0f * 6.0f );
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
    blob( mb, {}, { 0.03f, 0.03f, 0.03f }, { 210, 255, 110, 255 }, { 170, 240, 80, 255 }, 8, 5 );
    m.add( -1, mb, { 0, 0, 0 } );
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
        if ( std::hypot( x - c.m_home.x, z - c.m_home.z ) < c.m_radius )
            c.m_target = { x, w.ground( x, z ) + c.m_rng.range( 0.4f, 1.6f ), z };
        c.m_wait = c.m_rng.range( 2.0f, 4.0f );
    }
    Vector3 d = c.m_target - c.m_pos;
    const float dist = Vector3Length( d );
    if ( dist > 0.05f ) c.m_pos += d / dist * ( 0.3f * dt );
    c.m_pos.y = std::max( c.m_pos.y, w.ground( c.m_pos.x, c.m_pos.z ) + 0.2f );
    const float s = std::sin( c.m_age * 1.9f + c.m_aux[2] );
    c.m_aux[0] = std::pow( std::max( 0.0f, s ), 2.0f ) * 0.95f;
}

void eventFireflyI( CritterS &, const DecorEventS &, WorldS & ) {}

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

}   // namespace evergreen
