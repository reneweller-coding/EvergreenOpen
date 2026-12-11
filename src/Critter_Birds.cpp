/**
 * @file Critter_Birds.cpp
 * @brief The birds: the sparrows by the tee (and the one that perches on the flagstick), the ducks with their
 *        ducklings, and the swan.
 * @author Rene Weller
 */
#include "Critters.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

// ---- Sparrow ---------------------------------------------------------------------------------------------------

enum SparrowNodeE : int { SB_BODY = 0, SB_HEAD, SB_WINGL, SB_WINGR, SB_TAIL, SB_LEGL, SB_LEGR, SB_EYEL, SB_EYER };
enum SparrowStateE : int { SP_GROUND = 0, SP_FLY, SP_GONE, SP_RETURN, SP_PERCH };

constexpr float SpLeg = 0.03f;   ///< leg length

void buildSparrowI( ModelS &m )
{
    const Color back = { 148, 104, 70, 255 }, belly = { 238, 226, 206, 255 }, crown = { 176, 98, 58, 255 }, beak = { 255, 196, 110, 255 };
    MeshBuilder mb;
    blob( mb, {}, { 0.03f, 0.031f, 0.046f }, back, belly, 12, 8 );
    m.add( -1, mb, { 0, SpLeg + 0.022f, 0 } );
    mb = MeshBuilder();
    blob( mb, { 0, 0.012f, 0.012f }, { 0.027f, 0.026f, 0.028f }, crown, { 226, 214, 190, 255 }, 10, 6 );
    blob( mb, { 0, 0.004f, 0.04f }, { 0.011f, 0.009f, 0.015f }, beak, { 240, 170, 90, 255 }, 6, 4 );
    blob( mb, { 0, -0.012f, 0.028f }, { 0.012f, 0.008f, 0.01f }, { 70, 58, 54, 255 }, 6, 3 );   // the black bib
    m.add( SB_BODY, mb, { 0, 0.02f, 0.03f } );
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        blob( mb, { 0.0f, 0.0f, -0.028f }, { 0.006f, 0.017f, 0.04f }, { 124, 86, 60, 255 }, { 96, 68, 48, 255 }, 8, 5 );
        m.add( SB_BODY, mb, { sd * 0.027f, 0.006f, 0.014f } );
    }
    mb = MeshBuilder();
    blob( mb, { 0, 0, -0.03f }, { 0.012f, 0.005f, 0.032f }, { 120, 84, 58, 255 }, { 96, 68, 48, 255 }, 6, 4 );
    m.add( SB_BODY, mb, { 0, 0.0f, -0.034f }, { -0.15f, 0, 0 } );
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        mb.tube( {}, { 0, -SpLeg, 0 }, 0.0035f, 5, { 220, 160, 130, 255 } );
        blob( mb, { 0, -SpLeg + 0.002f, 0.007f }, { 0.006f, 0.0035f, 0.012f }, { 220, 160, 130, 255 }, 6, 3 );
        m.add( SB_BODY, mb, { sd * 0.014f, -0.018f, 0.005f } );
    }
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        blob( mb, {}, { 0.0075f, 0.0085f, 0.006f }, { 20, 16, 18, 255 }, 6, 4 );
        blob( mb, { 0.003f, 0.003f, 0.004f }, { 0.0025f, 0.0025f, 0.0025f }, { 255, 255, 255, 255 }, 4, 3 );
        m.add( SB_HEAD, mb, { sd * 0.019f, 0.02f, 0.026f }, { 0, sd * 0.4f, 0 } );
    }
}

/** @brief The sparrow's pose in the air or on the ground. */
void poseSparrow( CritterS &c, bool flying, bool perched )
{
    NodeS *n = c.m_pose;
    n[SB_HEAD].m_rot = { c.m_headPitch, c.m_headYaw, 0.0f };
    const float bl = c.m_blink < 0.0f ? 0.12f : 1.0f;
    n[SB_EYEL].m_scale.y = n[SB_EYER].m_scale.y = bl;
    if ( flying )
    {
        const float f = std::sin( 2.0f * Pi * c.m_phase );
        n[SB_WINGL].m_rot = { 0.0f, -1.45f, 0.2f + 0.95f * f };
        n[SB_WINGR].m_rot = { 0.0f, 1.45f, -0.2f - 0.95f * f };
        n[SB_LEGL].m_rot.x = n[SB_LEGR].m_rot.x = 1.35f;
        n[SB_BODY].m_pos.y = SpLeg + 0.022f - 0.03f;
        n[SB_TAIL].m_rot.x = -0.15f - 0.1f * f;
    }
    else
    {
        n[SB_WINGL].m_rot = n[SB_WINGR].m_rot = { 0.0f, 0.0f, 0.0f };
        const float hop = c.m_airK >= 0.0f ? std::sin( Pi * c.m_airK ) : 0.0f;
        n[SB_LEGL].m_rot.x = n[SB_LEGR].m_rot.x = -0.7f * hop + 0.25f * c.m_crouch;
        n[SB_BODY].m_pos.y = SpLeg + 0.022f - 0.006f * c.m_crouch;
        n[SB_BODY].m_rot.x = 0.2f + 0.7f * c.m_aux[1] + 0.12f * hop - ( perched ? 0.15f : 0.0f );
        n[SB_HEAD].m_rot.x += -0.1f - 0.55f * c.m_aux[1];
        n[SB_TAIL].m_rot.x = -0.2f - 0.3f * c.m_aux[1] + ( perched ? 0.25f * std::sin( c.m_age * 2.0f ) : 0.0f );
    }
}

void updateSparrowI( CritterS &c, float dt, WorldS &w )
{
    const bool flag = c.m_variant == 1;
    const Terrain &t = *w.m_terrain;
    if ( c.m_age == 0.0f )
    {
        c.m_wait = c.m_rng.range( 0.4f, 2.0f );
        if ( flag )
        {
            c.m_state = SP_GONE;
            c.m_visible = false;
            c.m_wait = 3.0f;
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
        bool hopping = false;
        if ( c.m_aux[2] > 0.0f )
        {
            // pecking: a few quick dips
            c.m_aux[2] -= dt;
            c.m_aux[1] = std::max( 0.0f, std::sin( c.m_aux[2] * 12.0f ) ) * 0.9f + 0.1f;
            hopRest( c, dt );
            if ( c.m_aux[2] <= 0.0f ) c.m_wait = c.m_rng.range( 0.2f, 0.9f );
        }
        else if ( c.m_aux[0] > 0.0f && dist2( c.m_target, c.m_pos ) > 0.05f )
        {
            hopping = true;
            if ( hopTowards( c, w, c.m_target, dt, 0.13f, 0.2f, 0.035f ) ) c.m_aux[0] = 0.0f, c.m_aux[2] = c.m_rng.range( 0.8f, 2.4f );
        }
        else
        {
            hopRest( c, dt );
            c.m_aux[0] = 0.0f;
            headIdle( c, dt, 0.9f );
            if ( w.m_cheer > 0.0f ) c.m_lift = 0.02f * std::fabs( std::sin( c.m_age * 8.0f ) );
            if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 70.0f ) watchPoint( c, headAt( c, 0.05f ), w.m_ball, dt, 1.3f, 3.0f );
            if ( c.m_wait <= 0.0f )
            {
                // hop on: a new place near home
                for ( int i = 0; i < 10; ++i )
                {
                    const float a = c.m_rng.range( 0.0f, 2.0f * Pi ), d = c.m_rng.range( 0.25f, 1.1f );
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
        (void)hopping;
        settle( c, w );
        poseSparrow( c, false, false );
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
            c.m_state = SP_RETURN;
            c.m_visible = true;
            c.m_t = 0.0f;
            c.m_aux[0] = c.m_aux[1] = c.m_aux[2] = 0.0f;
            poseSparrow( c, true, false );
        }
        break;
    case SP_RETURN:
    {
        const Vector3 home = flag ? perch : Vector3{ c.m_home.x, w.ground( c.m_home.x, c.m_home.z ) + 0.05f, c.m_home.z };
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
            break;
        }
        d = d / dist;
        c.m_pos += d * ( speed * dt );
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
    if ( w.m_sad > 0.0f && ( c.m_state == SP_GROUND || c.m_state == SP_PERCH ) ) c.m_pose[SB_HEAD].m_rot.z = 0.3f;
}

void eventSparrowI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    if ( c.m_state != SP_GROUND ) return;
    const float d = dist2( e.m_pos, c.m_pos );
    const bool  scare = ( e.m_kind == DecorEventE::SHOT_STRUCK && d < 30.0f ) || ( e.m_kind == DecorEventE::BALL_LANDED && d < 9.0f );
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

enum DuckNodeE : int { DB_BODY = 0, DB_N1, DB_N2, DB_N3, DB_HEAD, DB_TAIL, DB_WINGL, DB_WINGR, DB_EYEL, DB_EYER };
enum DuckStateE : int { DK_IDLE = 0, DK_SWIM, DK_DABBLE, DK_FLAP, DK_FLEE };

/** @brief Builds the duck (0 hen, 1 drake, 2 duckling) or the swan (3). */
void buildBird( ModelS &m, int v )
{
    const bool swan = v == 3, drake = v == 1, chick = v == 2;
    Color      body = swan ? Color{ 248, 246, 240, 255 } : chick ? Color{ 252, 216, 92, 255 } : drake ? Color{ 150, 150, 152, 255 } : Color{ 176, 134, 92, 255 };
    Color      belly = swan ? Color{ 196, 206, 218, 255 } : chick ? Color{ 255, 236, 150, 255 } : drake ? Color{ 214, 208, 200, 255 } : Color{ 214, 184, 142, 255 };
    Color      head = swan ? Color{ 248, 246, 240, 255 } : chick ? Color{ 252, 220, 100, 255 } : drake ? Color{ 40, 128, 84, 255 } : Color{ 164, 124, 86, 255 };
    const Color beak = swan ? Color{ 250, 140, 60, 255 } : Color{ 255, 170, 50, 255 };
    const float S = swan ? 1.5f : 1.0f;
    MeshBuilder mb;
    blob( mb, {}, { 0.085f * S, 0.062f * S, 0.145f * S }, body, belly, 12, 8 );
    blob( mb, { 0, 0.01f * S, 0.1f * S }, { 0.07f * S, 0.055f * S, 0.07f * S }, drake ? Color{ 132, 84, 64, 255 } : body, belly, 10, 6 );   // the chest
    m.add( -1, mb, { 0, 0.032f * S, 0 } );
    // the neck: short for a duck, three segments for a swan
    const float nl = swan ? 0.1f : 0.03f;
    for ( int i = 0; i < 3; ++i )
    {
        mb = MeshBuilder();
        if ( swan || i == 0 )
            blob( mb, { 0, nl * 0.5f, 0 }, { swan ? 0.038f : 0.036f, swan ? nl * 0.72f : 0.035f, swan ? 0.038f : 0.036f }, head, mixColor( head, { 210, 220, 230, 255 }, 0.3f ), 10, 6 );
        if ( drake && !swan && i == 0 ) blob( mb, { 0, 0.0f, 0.0f }, { 0.04f, 0.012f, 0.04f }, { 250, 250, 246, 255 }, 8, 3 );   // the white collar
        const Vector3 pos = i == 0 ? Vector3{ 0, ( swan ? 0.1f : 0.06f ) * S, ( swan ? 0.17f : 0.1f ) * S } : Vector3{ 0, swan ? nl * 1.05f : 0.0f, 0 };
        m.add( i == 0 ? DB_BODY : DB_N1 + i - 1, mb, pos );
    }
    // the head
    mb = MeshBuilder();
    const float hr = swan ? 0.042f : chick ? 0.05f : 0.042f;
    blob( mb, { 0, hr * 0.5f, hr * 0.2f }, { hr * 0.95f, hr, hr * 1.1f }, head, mixColor( head, belly, 0.4f ), 10, 6 );
    blob( mb, { 0, hr * 0.2f, hr * 1.35f }, { hr * 0.5f, hr * 0.28f, hr * ( swan ? 1.1f : 1.0f ) }, beak, { 240, 130, 50, 255 }, 8, 4 );
    if ( swan ) blob( mb, { 0, hr * 0.4f, hr * 0.98f }, { hr * 0.36f, hr * 0.16f, hr * 0.28f }, { 40, 34, 34, 255 }, 6, 3 );   // the swan's black mask
    m.add( DB_N3, mb, { 0, swan ? nl * 1.05f : 0.0f, 0 } );
    // tail
    mb = MeshBuilder();
    blob( mb, { 0, 0.012f * S, -0.03f * S }, { 0.03f * S, 0.018f * S, 0.05f * S }, body, belly, 8, 4 );
    m.add( DB_BODY, mb, { 0, 0.02f * S, -0.12f * S }, { -0.5f, 0, 0 } );
    // wings, folded at the sides
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        blob( mb, { sd * 0.012f * S, 0.0f, -0.07f * S }, { 0.012f * S, 0.04f * S, 0.1f * S }, drake ? Color{ 130, 110, 100, 255 } : swan ? Color{ 240, 238, 232, 255 } : Color{ 150, 110, 76, 255 }, body, 8, 5 );
        if ( !swan && !chick ) blob( mb, { sd * 0.02f * S, 0.0f, -0.09f * S }, { 0.004f, 0.025f, 0.035f }, { 70, 120, 200, 255 }, 6, 3 );   // the blue speculum
        m.add( DB_BODY, mb, { sd * 0.07f * S, 0.02f * S, 0.04f * S } );
    }
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        const float er = swan ? 0.007f : chick ? 0.012f : 0.0095f;
        blob( mb, {}, { er, er * 1.1f, er * 0.8f }, { 20, 16, 18, 255 }, 6, 4 );
        blob( mb, { er * 0.3f, er * 0.4f, er * 0.55f }, { er * 0.3f, er * 0.3f, er * 0.3f }, { 255, 255, 255, 255 }, 4, 3 );
        m.add( DB_HEAD, mb, { sd * hr * 0.8f, hr * 0.72f, hr * 0.7f }, { 0, sd * 0.4f, 0 } );
    }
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
    float dabble = 0.0f, flap = 0.0f;
    const CritterS *mother = chick && w.m_all && c.m_other >= 0 ? &( *w.m_all )[static_cast<size_t>( c.m_other )] : nullptr;
    if ( mother )
    {
        // ducklings follow the one before them in a row
        const Vector3 tgt = { mother->m_pos.x - std::sin( mother->m_yaw ) * 0.38f, 0, mother->m_pos.z - std::cos( mother->m_yaw ) * 0.38f };
        const float   d = dist2( tgt, c.m_pos );
        paddle( c, w, tgt, dt, clampf( d * 3.5f, 0.0f, 1.4f ), 5.0f );
        if ( d < 0.25f ) c.m_yaw = turnYaw( c.m_yaw, mother->m_yaw, 3.0f, dt );
        c.m_state = mother->m_state == DK_FLEE ? DK_FLEE : DK_SWIM;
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
    // cheer: flap and quack
    if ( !mother && w.m_cheer > 4.0f && c.m_state != DK_FLAP && c.m_state != DK_FLEE && c.m_aux[0] <= 0.0f )
    {
        c.m_state = DK_FLAP;
        c.m_t = 0.0f;
        c.m_aux[0] = 5.0f;
        w.sound( SoundE::QUACK, c.m_pos, 0.7f );
    }
    c.m_aux[0] -= dt;
    c.m_pos.y = c.m_home.y + 0.005f * std::sin( c.m_age * 1.7f + c.m_aux[3] );
    c.m_pitch = 0.0f;
    NodeS *n = c.m_pose;
    const float pad = std::sin( 2.0f * Pi * c.m_phase );
    // the body rocks a little with each paddle, the head nods; on the spot it bobs on the ripples
    n[DB_BODY].m_rot.z = 0.04f * std::sin( c.m_age * 1.3f + c.m_aux[3] ) + 0.04f * pad * c.m_gait;
    n[DB_BODY].m_rot.x = 0.9f * dabble - 0.5f * flap + 0.02f * std::sin( c.m_age * 1.1f );
    n[DB_BODY].m_pos.y += 0.0f - 0.012f * dabble + 0.012f * flap;
    const float S = swan ? 1.5f : 1.0f;
    const float look = w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 70.0f ? 1.0f : 0.0f;
    if ( look > 0.0f ) watchPoint( c, headAt( c, 0.15f ), w.m_ball, dt, 1.1f, 0.0f );
    else headIdle( c, dt, 0.5f );
    const float sadK = w.m_sad > 0.0f ? 1.0f : 0.0f;
    if ( swan )
    {
        // the S-shaped neck: a slow sway, bows in a dabble, sinks a little when sad
        const float sway = 0.07f * std::sin( c.m_age * 0.8f );
        n[DB_N1].m_rot = { -0.5f + sway - 0.6f * dabble + 0.2f * sadK, c.m_headYaw * 0.4f, 0 };
        n[DB_N2].m_rot = { 1.0f + 0.1f * std::sin( c.m_age * 0.8f + 1.0f ) + 1.0f * dabble, c.m_headYaw * 0.4f, 0 };
        n[DB_N3].m_rot = { 0.1f + 0.1f * std::sin( c.m_age * 1.1f ) + 0.5f * dabble + 0.4f * sadK + c.m_headPitch * 0.5f, c.m_headYaw * 0.4f, 0 };
        n[DB_HEAD].m_rot.x = 0.0f;
    }
    else
    {
        n[DB_N1].m_rot = { 0.12f * pad * c.m_gait + 0.3f * sadK, c.m_headYaw * 0.5f, 0 };
        n[DB_N3].m_rot = { c.m_headPitch + 0.35f * dabble - 0.25f * flap, c.m_headYaw * 0.5f, 0.2f * sadK };
    }
    (void)S;
    const float bl = c.m_blink < 0.0f ? 0.12f : 1.0f;
    n[DB_EYEL].m_scale.y = n[DB_EYER].m_scale.y = bl;
    n[DB_TAIL].m_rot.x += 0.25f * std::sin( c.m_age * 3.0f ) * ( c.m_state == DK_IDLE ? 1.0f : 0.0f ) + 0.9f * dabble;
    const float fl = std::sin( c.m_age * 26.0f );
    n[DB_WINGL].m_rot.z = -( 0.12f * 0.0f ) + flap * ( 0.9f + 0.7f * fl );
    n[DB_WINGR].m_rot.z = -flap * ( 0.9f + 0.7f * fl );
    n[DB_WINGL].m_rot.y = flap * 0.3f;
    n[DB_WINGR].m_rot.y = -flap * 0.3f;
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
        Vector3 away = { c.m_pos.x - e.m_pos.x, 0, c.m_pos.z - e.m_pos.z };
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

}   // namespace evergreen
