/**
 * @file Critter_Ground.cpp
 * @brief The land animals: squirrel, rabbit, hedgehog, mole and the caddie dachshund. The four-legged ones share a
 *        small "mammal" rig (body, head, ears, tail, four legs, eyes) built from soft ellipsoids; each kind has its
 *        own proportions, state machine and extras.
 * @author Rene Weller
 */
#include "Critters.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @brief The nodes every mammal has, in this order. */
enum MamNodeE : int
{
    BODY = 0,
    HEAD,
    EARL,
    EARR,
    TAIL,
    FL,
    FR,
    BL,
    BR,
    EYEL,
    EYER,
    X1,   ///< an extra (the squirrel's nut)
    X2
};

/** @brief The proportions of a mammal. */
struct MammalP
{
    Vector3 m_body;            ///< body radii
    Color   m_fur, m_belly, m_inner, m_nose, m_paw;
    Vector3 m_head;            ///< head radii
    float   m_neckY, m_neckZ;  ///< the neck joint from the body's centre (in body radii)
    float   m_snout;           ///< snout length (1 normal)
    Vector3 m_ear;             ///< ear radii
    float   m_earX, m_earDir, m_earTilt;   ///< ears' place on the head (in head radii), +1 up / -1 hanging, outward tilt
    float   m_legLen, m_legR, m_hipX, m_hipFore, m_hipHind;   ///< legs; hips' place (in body radii)
    float   m_haunch;          ///< hind thigh radius (0: none)
    int     m_tail;            ///< 0 none, 1 ball, 2 bushy, 3 thin, 4 stub
    float   m_tailLen;         ///< tail length
    Color   m_tailC;           ///< tail colour
    float   m_walkAmp;         ///< leg swing when walking (rad)
    float   m_eye;             ///< eye radius in head radii

    /** @return the body centre's height above the ground when standing */
    float bodyY() const { return m_legLen + m_body.y * 0.5f + m_legR * 0.8f; }
};

/** @brief Builds the mammal's meshes and its rig. */
void buildMammal( ModelS &m, const MammalP &p )
{
    const Vector3 hc = { 0.0f, p.m_head.y * 0.15f, p.m_head.z * 0.5f };   // head's centre from the neck joint
    MeshBuilder   mb;
    blob( mb, {}, p.m_body, p.m_fur, p.m_belly, 12, 8 );
    m.add( -1, mb, { 0, p.bodyY(), 0 } );
    // head with snout, nose, cheeks
    mb = MeshBuilder();
    blob( mb, hc, p.m_head, p.m_fur, mixColor( p.m_fur, p.m_belly, 0.6f ), 12, 8 );
    const Vector3 sc = { 0.0f, hc.y - p.m_head.y * 0.28f, hc.z + p.m_head.z * 0.7f };
    blob( mb, sc, { p.m_head.x * 0.55f, p.m_head.y * 0.45f, p.m_head.z * 0.45f * p.m_snout }, p.m_belly, 8, 5 );
    blob( mb, { 0.0f, sc.y + p.m_head.y * 0.1f, sc.z + p.m_head.z * 0.42f * p.m_snout }, { p.m_head.x * 0.2f, p.m_head.x * 0.15f, p.m_head.x * 0.17f }, p.m_nose, 6, 4 );
    for ( float sd : { -1.0f, 1.0f } ) blob( mb, { sd * p.m_head.x * 0.62f, hc.y - p.m_head.y * 0.2f, hc.z + p.m_head.z * 0.45f }, { p.m_head.x * 0.28f, p.m_head.y * 0.22f, p.m_head.z * 0.22f }, { 255, 170, 160, 255 }, 6, 4 );
    m.add( BODY, mb, { 0, p.m_body.y * p.m_neckY, p.m_body.z * p.m_neckZ } );
    // ears
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        const float dir = p.m_earDir;
        blob( mb, { 0, dir * p.m_ear.y * 0.9f, 0 }, p.m_ear, p.m_fur, mixColor( p.m_fur, p.m_belly, 0.3f ), 8, 5 );
        if ( dir > 0.0f ) blob( mb, { 0, dir * p.m_ear.y * 0.9f, p.m_ear.z * 0.5f }, { p.m_ear.x * 0.62f, p.m_ear.y * 0.78f, p.m_ear.z * 0.5f }, p.m_inner, 6, 4 );
        m.add( HEAD, mb, { sd * p.m_head.x * p.m_earX, hc.y + p.m_head.y * ( dir > 0.0f ? 0.8f : 0.45f ), hc.z - p.m_head.z * 0.2f },
               { 0, 0, dir > 0.0f ? -sd * p.m_earTilt : sd * p.m_earTilt } );
    }
    // tail
    mb = MeshBuilder();
    const float tl = p.m_tailLen;
    if ( p.m_tail == 1 ) blob( mb, { 0, 0, -tl * 0.5f }, { tl * 0.5f, tl * 0.5f, tl * 0.5f }, p.m_tailC, mixColor( p.m_tailC, p.m_belly, 0.4f ), 8, 5 );
    if ( p.m_tail == 4 ) blob( mb, { 0, 0, -tl * 0.4f }, { tl * 0.3f, tl * 0.3f, tl * 0.5f }, p.m_tailC, 6, 4 );
    if ( p.m_tail == 2 )
        for ( int k = 0; k < 6; ++k )
        {
            const float t = k / 5.0f, a = t * 1.9f, A = tl * 0.5f;
            const float r = tl * ( 0.13f + 0.1f * std::sin( Pi * std::min( 1.0f, t * 1.15f ) ) );
            blob( mb, { 0, A * ( 1.0f - std::cos( a ) ), -A * std::sin( a ) }, { r * 0.85f, r, r }, mixColor( p.m_tailC, { 245, 215, 170, 255 }, t * 0.5f ), p.m_tailC, 8, 5 );
        }
    if ( p.m_tail == 3 )
    {
        mb.tube( {}, { 0, tl * 0.25f, -tl * 0.9f }, 0.014f, 6, p.m_tailC );
        blob( mb, { 0, tl * 0.25f, -tl * 0.9f }, { 0.012f, 0.012f, 0.014f }, p.m_tailC, 6, 4 );
        blob( mb, {}, { 0.018f, 0.018f, 0.018f }, p.m_tailC, 6, 4 );
    }
    m.add( BODY, mb, { 0, p.m_body.y * 0.25f, -p.m_body.z * 0.9f } );
    // legs
    for ( int i = 0; i < 4; ++i )
    {
        const bool  fore = i < 2;
        const float sd = ( i & 1 ) ? -1.0f : 1.0f;
        mb = MeshBuilder();
        mb.tube( {}, { 0, -p.m_legLen, 0 }, p.m_legR, 6, fore ? p.m_paw : p.m_fur );
        blob( mb, { 0, -p.m_legLen + p.m_legR * 0.4f, p.m_legR * 1.3f }, { p.m_legR * 1.35f, p.m_legR * 0.85f, p.m_legR * 2.1f }, p.m_paw, 8, 4 );
        if ( !fore && p.m_haunch > 0.0f ) blob( mb, { 0, -p.m_legLen * 0.2f, -p.m_legR * 0.4f }, { p.m_haunch * 0.85f, p.m_haunch * 1.5f, p.m_haunch * 1.4f }, p.m_fur, 8, 5 );
        m.add( BODY, mb, { sd * p.m_body.x * p.m_hipX, -p.m_body.y * 0.45f, p.m_body.z * ( fore ? p.m_hipFore : -p.m_hipHind ) } );
    }
    // eyes: dark, big, with a bright speck
    const float er = std::min( p.m_head.x, p.m_head.y ) * p.m_eye;
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        blob( mb, {}, { er, er * 1.1f, er * 0.8f }, { 30, 24, 26, 255 }, { 20, 16, 18, 255 }, 8, 5 );
        blob( mb, { er * 0.3f, er * 0.4f, er * 0.55f }, { er * 0.32f, er * 0.32f, er * 0.3f }, { 255, 255, 255, 255 }, 5, 3 );
        m.add( HEAD, mb, { sd * p.m_head.x * 0.7f, hc.y + p.m_head.y * 0.3f, hc.z + p.m_head.z * 0.6f }, { 0, sd * 0.45f, 0 } );
    }
}

/** @brief Poses the mammal from the critter's state (the rest rig is in place). */
void poseMammal( CritterS &c, const MammalP &p, bool hop, float walkRate = 1.0f, float sitK = 1.0f )
{
    NodeS     *n = c.m_pose;
    const float sit = c.m_sit * sitK, phi = sit * 1.05f, k = c.m_airK;
    float       bodyY = p.bodyY(), pitch = 0.0f;
    if ( hop )
    {
        if ( k >= 0.0f ) pitch = -0.4f * std::cos( Pi * k );
        else pitch = 0.12f * c.m_crouch;
    }
    else
        bodyY += 0.012f * c.m_gait * std::fabs( std::sin( 2.0f * Pi * c.m_phase * 2.0f ) ) * p.m_legLen * 3.0f;
    bodyY -= c.m_crouch * p.m_legLen * 0.12f;
    pitch = lerpf( pitch, -phi, sit );
    bodyY = lerpf( bodyY, p.m_body.y * std::cos( phi ) + p.m_body.z * std::sin( phi ) * 0.85f, sit );
    n[BODY].m_pos.y = bodyY;
    n[BODY].m_rot.x = pitch;
    n[HEAD].m_rot = { c.m_headPitch + phi * 0.85f, c.m_headYaw, 0.0f };
    const float bl = c.m_blink < 0.0f ? 0.12f : 1.0f;
    n[EYEL].m_scale.y = n[EYER].m_scale.y = bl;
    float fore = 0.0f, hind = 0.0f, foreB = 0.0f, hindB = 0.0f;
    if ( hop )
    {
        const float air = k >= 0.0f ? std::sin( Pi * k ) : 0.0f;
        fore = foreB = -1.1f * air + 0.3f * c.m_crouch;
        hind = hindB = 0.95f * air + 0.5f * c.m_crouch;
    }
    else
    {
        const float a = p.m_walkAmp * c.m_gait * walkRate, s = std::sin( 2.0f * Pi * c.m_phase );
        fore = a * s;
        hindB = a * s;
        foreB = -a * s;
        hind = -a * s;
    }
    fore = lerpf( fore, -1.3f, sit );
    foreB = lerpf( foreB, -1.3f, sit );
    hind = lerpf( hind, -1.15f, sit );
    hindB = lerpf( hindB, -1.15f, sit );
    n[FL].m_rot.x = fore;
    n[FR].m_rot.x = foreB;
    n[BL].m_rot.x = hind;
    n[BR].m_rot.x = hindB;
    // fore paws together at the chest when sitting up
    n[FL].m_rot.z = -0.12f * sit;
    n[FR].m_rot.z = 0.12f * sit;
}

/** @brief A bit of ear life: a twitch now and then, drooping when sad. */
void earLife( CritterS &c, float droop, float twitch )
{
    NodeS *n = c.m_pose;
    const float tw = twitch * std::max( 0.0f, std::sin( c.m_age * 2.3f + c.m_aux[3] ) - 0.85f ) * 6.0f;
    n[EARL].m_rot.z += droop + tw * 0.4f;
    n[EARR].m_rot.z -= droop + tw * 0.2f;
    n[EARL].m_rot.x += droop * 0.4f + tw * 0.2f;
    n[EARR].m_rot.x += droop * 0.4f;
}

/** @return a ground point near the critter's home in a random direction */
bool pickNear( CritterS &c, const WorldS &w, float minD, float maxD, Vector3 &out )
{
    for ( int i = 0; i < 12; ++i )
    {
        const float a = c.m_rng.range( 0.0f, 2.0f * Pi ), d = c.m_rng.range( minD, maxD );
        const float x = c.m_pos.x + std::sin( a ) * d, z = c.m_pos.z + std::cos( a ) * d;
        if ( std::hypot( x - c.m_home.x, z - c.m_home.z ) > c.m_radius ) continue;
        if ( !w.walkable( x, z ) ) continue;
        out = { x, 0.0f, z };
        return true;
    }
    return false;
}

// ---- Squirrel ----------------------------------------------------------------------------------------------------

const MammalP &squirrelP()
{
    static const MammalP p = { { 0.038f, 0.042f, 0.07f }, { 186, 98, 52, 255 }, { 244, 226, 196, 255 }, { 250, 190, 180, 255 }, { 50, 36, 34, 255 }, { 150, 78, 44, 255 },
                               { 0.04f, 0.04f, 0.042f }, 0.55f, 0.85f, 1.0f, { 0.012f, 0.026f, 0.008f }, 0.55f, 1.0f, 0.2f,
                               0.05f, 0.011f, 0.8f, 0.7f, 0.7f, 0.024f, 2, 0.22f, { 190, 100, 52, 255 }, 0.7f, 0.32f };
    return p;
}

enum SquirrelStateE : int { SQ_SIT = 0, SQ_HOP, SQ_DASH, SQ_CLIMB, SQ_HIDE, SQ_DESCEND };

/** @return the base of a tree (where the squirrel stands at it) */
Vector3 treeFoot( const Terrain &t, int tree, Vector3 from )
{
    const TreeS &tr = t.trees()[static_cast<size_t>( tree )];
    Vector3      d = { from.x - tr.m_pos.x, 0, from.z - tr.m_pos.z };
    const float  l = std::hypot( d.x, d.z );
    d = l > 0.01f ? Vector3{ d.x / l, 0, d.z / l } : Vector3{ 1, 0, 0 };
    return { tr.m_pos.x + d.x * ( tr.m_trunk + 0.3f ), 0.0f, tr.m_pos.z + d.z * ( tr.m_trunk + 0.3f ) };
}

/** @brief The trees near a point the squirrel may go to. */
int pickTree( CritterS &c, const WorldS &w, float minD, float maxD, bool away, Vector3 from )
{
    std::vector<int> near;
    w.m_terrain->treesNear( c.m_pos.x, c.m_pos.z, maxD, near );
    std::vector<int> ok;
    for ( int i : near )
    {
        if ( i == c.m_tree ) continue;
        const TreeS &tr = w.m_terrain->trees()[static_cast<size_t>( i )];
        const float  d = dist2( tr.m_pos, c.m_pos );
        if ( d < minD ) continue;
        if ( std::hypot( tr.m_pos.x - c.m_home.x, tr.m_pos.z - c.m_home.z ) > c.m_radius + 6.0f && !c.m_stage ) continue;
        if ( c.m_stage && std::hypot( tr.m_pos.x - c.m_home.x, tr.m_pos.z - c.m_home.z ) > 5.0f ) continue;
        const Vector3 f = treeFoot( *w.m_terrain, i, c.m_pos );
        if ( !w.walkable( f.x, f.z ) ) continue;
        if ( away && dist2( tr.m_pos, from ) < dist2( c.m_pos, from ) ) continue;
        ok.push_back( i );
    }
    if ( ok.empty() ) return -1;
    return ok[static_cast<size_t>( c.m_rng.below( static_cast<int>( ok.size() ) ) )];
}

void buildSquirrelI( ModelS &m )
{
    buildMammal( m, squirrelP() );
    MeshBuilder mb;
    blob( mb, {}, { 0.016f, 0.018f, 0.016f }, { 156, 108, 66, 255 }, { 116, 76, 46, 255 }, 8, 5 );
    const MammalP &p = squirrelP();
    m.add( HEAD, mb, { 0.0f, p.m_head.y * -0.15f, p.m_head.z * 1.7f } );
}

void updateSquirrelI( CritterS &c, float dt, WorldS &w )
{
    const MammalP &P = squirrelP();
    const Terrain &t = *w.m_terrain;
    if ( c.m_age == 0.0f )
    {
        c.m_carry = c.m_rng.below( 2 );
        c.m_sit = 1.0f;
        c.m_wait = c.m_rng.range( 0.5f, 3.0f );
        if ( c.m_tree < 0 ) c.m_tree = pickTree( c, w, 0.0f, 20.0f, false, c.m_pos );
    }
    poseRest( c, dt );
    float pitchTarget = 0.0f;
    const bool watching = ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 90.0f ) || w.m_since < 2.5f;
    switch ( c.m_state )
    {
    case SQ_SIT:
    {
        c.m_sit = approach( c.m_sit, 1.0f, 6.0f, dt );
        hopRest( c, dt );
        if ( watching ) watchPoint( c, headAt( c, 0.2f ), w.m_ball, dt, 1.1f, 2.5f );
        else headIdle( c, dt, 0.7f );
        if ( c.m_carry && !watching ) c.m_headPitch += 0.18f * std::sin( c.m_age * 17.0f ) * ( std::sin( c.m_age * 1.3f ) > 0.2f ? 1.0f : 0.0f );   // nibbling
        c.m_wait -= dt;
        if ( c.m_wait <= 0.0f && !watching && w.m_cheer <= 0.0f )
        {
            const int tr = pickTree( c, w, 4.0f, 22.0f, false, c.m_pos );
            if ( tr >= 0 )
            {
                c.m_other = tr;
                c.m_target = treeFoot( t, tr, c.m_pos );
                c.m_state = SQ_HOP;
            }
            else
                c.m_wait = c.m_rng.range( 2.0f, 5.0f );
        }
        break;
    }
    case SQ_HOP:
    case SQ_DASH:
    {
        c.m_sit = approach( c.m_sit, 0.0f, 9.0f, dt );
        const bool dash = c.m_state == SQ_DASH;
        headIdle( c, dt, 0.0f );
        if ( c.m_sit < 0.3f && hopTowards( c, w, c.m_target, dt, dash ? 0.62f : 0.5f, dash ? 0.19f : 0.27f, dash ? 0.15f : 0.12f ) )
        {
            c.m_tree = c.m_other;
            if ( dash && c.m_tree >= 0 )
            {
                c.m_state = SQ_CLIMB;
                c.m_aux[0] = 0.0f;
                const TreeS &tr = t.trees()[static_cast<size_t>( c.m_tree )];
                c.m_yaw = yawOf( tr.m_pos.x - c.m_pos.x, tr.m_pos.z - c.m_pos.z );
                const float l = tr.m_trunk + 0.03f;
                c.m_pos.x = tr.m_pos.x - std::sin( c.m_yaw ) * l;
                c.m_pos.z = tr.m_pos.z - std::cos( c.m_yaw ) * l;
            }
            else
            {
                c.m_state = SQ_SIT;
                c.m_wait = c.m_rng.range( 2.5f, 6.0f );
                c.m_carry = c.m_rng.below( 3 ) == 0 ? 1 : c.m_carry;
            }
        }
        break;
    }
    case SQ_CLIMB:
        pitchTarget = -1.5f;
        c.m_sit = approach( c.m_sit, 0.0f, 9.0f, dt );
        c.m_aux[0] += 2.6f * dt;
        c.m_gait = 1.0f;
        if ( c.m_aux[0] > 3.2f )
        {
            c.m_state = SQ_HIDE;
            c.m_visible = false;
            c.m_wait = c.m_rng.range( 5.0f, 9.0f );
        }
        break;
    case SQ_HIDE:
        c.m_wait -= dt;
        if ( c.m_wait <= 0.0f && !w.m_ballFlying && w.m_since > 3.0f )
        {
            c.m_visible = true;
            c.m_state = SQ_DESCEND;
            const TreeS &tr = t.trees()[static_cast<size_t>( c.m_tree )];
            c.m_yaw = yawOf( tr.m_pos.x - c.m_pos.x, tr.m_pos.z - c.m_pos.z );
        }
        break;
    case SQ_DESCEND:
        pitchTarget = 1.5f;
        c.m_aux[0] -= 1.5f * dt;
        c.m_gait = 1.0f;
        if ( c.m_aux[0] <= 0.0f )
        {
            c.m_aux[0] = 0.0f;
            c.m_state = SQ_SIT;
            c.m_wait = 2.0f;
            const TreeS &tr = t.trees()[static_cast<size_t>( c.m_tree )];
            const Vector3 f = treeFoot( t, c.m_tree, c.m_pos );
            c.m_pos.x = f.x, c.m_pos.z = f.z;
            c.m_yaw = yawOf( c.m_pos.x - tr.m_pos.x, c.m_pos.z - tr.m_pos.z );
        }
        break;
    default: break;
    }
    c.m_pitch = approach( c.m_pitch, pitchTarget, 10.0f, dt );
    if ( c.m_state == SQ_CLIMB || c.m_state == SQ_DESCEND )
    {
        c.m_pos.y = w.ground( c.m_pos.x, c.m_pos.z ) + c.m_aux[0];
        // the climbing gait: arms and legs reach alternately
        poseMammal( c, P, false, 0.0f );
        const float s = std::sin( c.m_aux[0] * 14.0f );
        c.m_pose[FL].m_rot.x = -1.3f + 0.4f * s, c.m_pose[FR].m_rot.x = -1.3f - 0.4f * s;
        c.m_pose[BL].m_rot.x = -0.9f - 0.4f * s, c.m_pose[BR].m_rot.x = -0.9f + 0.4f * s;
        c.m_pose[HEAD].m_rot.x = -0.2f * ( c.m_state == SQ_CLIMB ? 1.0f : -1.0f );
        c.m_pose[TAIL].m_rot.x = 0.5f;
        return;
    }
    settle( c, w );
    poseMammal( c, P, true );
    NodeS *n = c.m_pose;
    // applause: the fore paws clap
    const bool clap = w.m_cheer > 0.0f && c.m_state == SQ_SIT;
    if ( clap )
    {
        c.m_sit = approach( c.m_sit, 1.0f, 6.0f, dt );
        const float s = 0.5f + 0.5f * std::sin( c.m_age * 16.0f );
        n[FL].m_rot.x = n[FR].m_rot.x = -1.1f;
        n[FL].m_rot.z = -0.2f - 0.55f * s;
        n[FR].m_rot.z = 0.2f + 0.55f * s;
        c.m_headPitch = -0.15f;
    }
    // the tail: a lazy sway, a flick now and then; low and still when sympathetic
    const float flick = std::max( 0.0f, std::sin( c.m_age * 0.9f + c.m_aux[3] * 3.0f ) - 0.9f ) * 10.0f;
    n[TAIL].m_rot.x = 0.2f * std::sin( c.m_age * 2.0f ) + flick * 0.5f + c.m_sit * 1.2f - 0.15f * ( 1.0f - c.m_sit );
    n[TAIL].m_rot.z = 0.15f * std::sin( c.m_age * 1.6f + 1.0f ) + flick * 0.3f;
    if ( w.m_sad > 0.0f && c.m_state == SQ_SIT )
    {
        n[HEAD].m_rot.z = 0.28f;
        n[HEAD].m_rot.x += 0.25f;
        n[TAIL].m_rot.x += 0.5f;
    }
    earLife( c, w.m_sad > 0.0f ? 0.4f : 0.0f, 1.0f );
    n[X1].m_on = c.m_carry != 0;
    // the nut is held in the fore paws when sitting
    if ( c.m_carry && c.m_state == SQ_SIT ) n[X1].m_pos = { 0.0f, -0.02f, 0.085f };
}

void eventSquirrelI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    if ( c.m_state == SQ_CLIMB || c.m_state == SQ_HIDE || c.m_state == SQ_DESCEND ) return;
    const Vector3 at = e.m_pos;
    if ( e.m_kind == DecorEventE::BALL_LANDED && dist2( at, c.m_pos ) < 9.0f )
    {
        const int tr = pickTree( c, w, 0.0f, 16.0f, false, c.m_pos );
        if ( tr >= 0 )
        {
            c.m_other = tr;
            c.m_target = treeFoot( *w.m_terrain, tr, c.m_pos );
            c.m_state = SQ_DASH;
            w.sound( SoundE::SQUEAK, c.m_pos, 0.8f );
        }
    }
    if ( e.m_kind == DecorEventE::HOLED && c.m_state == SQ_SIT && e.m_strokes < e.m_par ) w.sound( SoundE::SQUEAK, c.m_pos, 0.5f );
}

// ---- Rabbit ------------------------------------------------------------------------------------------------------

const MammalP &rabbitP()
{
    static const MammalP p = { { 0.055f, 0.06f, 0.1f }, { 164, 138, 112, 255 }, { 236, 224, 206, 255 }, { 255, 190, 190, 255 }, { 220, 130, 140, 255 }, { 190, 168, 140, 255 },
                               { 0.048f, 0.048f, 0.06f }, 0.55f, 0.9f, 1.1f, { 0.016f, 0.075f, 0.009f }, 0.45f, 1.0f, 0.12f,
                               0.06f, 0.014f, 0.8f, 0.7f, 0.65f, 0.05f, 1, 0.05f, { 250, 246, 240, 255 }, 0.5f, 0.34f };
    return p;
}

enum RabbitStateE : int { RB_SIT = 0, RB_HOP, RB_BOLT, RB_ALERT };

void buildRabbitI( ModelS &m ) { buildMammal( m, rabbitP() ); }

void updateRabbitI( CritterS &c, float dt, WorldS &w )
{
    const MammalP &P = rabbitP();
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 0.5f, 3.0f );
    poseRest( c, dt );
    const bool watching = w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 60.0f;
    float      droop = 0.0f;
    switch ( c.m_state )
    {
    case RB_SIT:
    {
        const bool up = watching || w.m_since < 2.0f || w.m_cheer > 0.0f;
        c.m_sit = approach( c.m_sit, up ? 1.0f : 0.4f, 5.0f, dt );
        hopRest( c, dt );
        if ( watching ) watchPoint( c, headAt( c, 0.2f ), w.m_ball, dt, 1.0f, 2.0f );
        else headIdle( c, dt, 0.6f );
        if ( !up )
        {
            // nibbling: the head dips and the mouth works
            const float nib = std::max( 0.0f, std::sin( c.m_age * 0.5f + c.m_aux[3] ) );
            c.m_headPitch += 0.45f * nib + 0.08f * nib * std::sin( c.m_age * 20.0f );
        }
        c.m_wait -= dt;
        Vector3 tgt;
        if ( c.m_wait <= 0.0f && !up && pickNear( c, w, 1.0f, 3.5f, tgt ) )
        {
            c.m_target = tgt;
            c.m_state = RB_HOP;
        }
        else if ( c.m_wait <= 0.0f )
            c.m_wait = 2.0f;
        break;
    }
    case RB_HOP:
    case RB_BOLT:
    {
        c.m_sit = approach( c.m_sit, 0.0f, 9.0f, dt );
        const bool bolt = c.m_state == RB_BOLT;
        headIdle( c, dt, 0.0f );
        if ( c.m_sit < 0.3f && hopTowards( c, w, c.m_target, dt, bolt ? 0.75f : 0.4f, bolt ? 0.2f : 0.3f, bolt ? 0.2f : 0.11f ) )
        {
            c.m_state = bolt ? RB_ALERT : RB_SIT;
            c.m_wait = c.m_rng.range( 2.0f, 5.0f );
            c.m_aux[0] = 2.5f;
        }
        break;
    }
    case RB_ALERT:
        c.m_sit = approach( c.m_sit, 1.0f, 7.0f, dt );
        hopRest( c, dt );
        if ( w.m_ballFlying ) watchPoint( c, headAt( c, 0.25f ), w.m_ball, dt, 1.0f, 2.0f );
        else headIdle( c, dt, 0.9f );
        c.m_aux[0] -= dt;
        if ( c.m_aux[0] <= 0.0f ) c.m_state = RB_SIT;
        break;
    default: break;
    }
    if ( w.m_sad > 0.0f && c.m_state == RB_SIT ) droop = 1.0f;
    // joy: little hops on the spot
    float joy = 0.0f;
    if ( w.m_cheer > 0.0f && c.m_state == RB_SIT )
    {
        const float s = std::fabs( std::sin( c.m_age * 6.0f ) );
        joy = 0.07f * s;
        c.m_airK = std::fmod( c.m_age * 3.0f, 1.0f );
    }
    settle( c, w );
    poseMammal( c, P, true );
    c.m_pos.y += joy;
    NodeS *n = c.m_pose;
    // ears: stand up when alert, fall back and out when sad, sit softly otherwise
    const float alert = c.m_sit;
    n[EARL].m_rot.z -= 0.0f;
    earLife( c, droop * 1.0f, 1.0f );
    n[EARL].m_rot.x -= alert * 0.1f;
    n[EARR].m_rot.x -= alert * 0.1f;
    if ( c.m_state == RB_HOP || c.m_state == RB_BOLT )
    {
        n[EARL].m_rot.x += 0.6f;
        n[EARR].m_rot.x += 0.6f;
    }
    if ( droop > 0.0f )
    {
        n[HEAD].m_rot.x += 0.3f;
        n[HEAD].m_rot.z = 0.15f;
    }
    // the nose wiggles
    n[HEAD].m_scale.y = 1.0f + 0.02f * std::sin( c.m_age * 22.0f );
}

void eventRabbitI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    const float d = dist2( e.m_pos, c.m_pos );
    if ( e.m_kind == DecorEventE::BALL_LANDED && d < 11.0f )
    {
        const float dx = c.m_pos.x - e.m_pos.x, dz = c.m_pos.z - e.m_pos.z, l = std::max( std::hypot( dx, dz ), 0.1f );
        for ( float len : { 7.0f, 4.0f, 2.0f } )
        {
            const float x = c.m_pos.x + dx / l * len, z = c.m_pos.z + dz / l * len;
            if ( w.walkable( x, z ) )
            {
                c.m_target = { x, 0, z };
                c.m_state = RB_BOLT;
                break;
            }
        }
    }
    if ( e.m_kind == DecorEventE::SHOT_STRUCK && d < 40.0f && c.m_state == RB_SIT ) c.m_state = RB_ALERT, c.m_aux[0] = 3.0f;
}

// ---- Hedgehog ----------------------------------------------------------------------------------------------------

const MammalP &hedgehogP()
{
    static const MammalP p = { { 0.075f, 0.062f, 0.095f }, { 98, 72, 54, 255 }, { 236, 216, 186, 255 }, { 240, 190, 170, 255 }, { 50, 36, 34, 255 }, { 226, 198, 170, 255 },
                               { 0.042f, 0.04f, 0.05f }, -0.2f, 0.9f, 1.5f, { 0.012f, 0.014f, 0.006f }, 0.7f, 1.0f, 0.1f,
                               0.022f, 0.012f, 0.8f, 0.6f, 0.6f, 0.0f, 0, 0.0f, { 98, 72, 54, 255 }, 0.8f, 0.34f };
    return p;
}

enum HedgehogStateE : int { HG_WALK = 0, HG_SNIFF, HG_CURL };

void buildHedgehogI( ModelS &m )
{
    // The mammal rig, then the body's spikes added to its mesh: rebuild body with spikes.
    buildMammal( m, hedgehogP() );
    const MammalP &p = hedgehogP();
    MeshBuilder    mb;
    blob( mb, {}, p.m_body, { 110, 82, 60, 255 }, { 224, 200, 170, 255 }, 12, 8 );
    Rng rng( 7 );
    const int N = 120;
    for ( int i = 0; i < N; ++i )
    {
        const float y = 1.0f - 2.0f * ( i + 0.5f ) / N, r = std::sqrt( std::max( 0.0f, 1.0f - y * y ) ), th = i * 2.399963f;
        const Vector3 d = { r * std::cos( th ), y, r * std::sin( th ) };
        if ( d.y < -0.15f || ( d.z > 0.55f && d.y < 0.75f ) ) continue;
        const Vector3 nrm = Vector3Normalize( { d.x / p.m_body.x, d.y / p.m_body.y, d.z / p.m_body.z } );
        const Vector3 base = { d.x * p.m_body.x * 0.93f, d.y * p.m_body.y * 0.93f, d.z * p.m_body.z * 0.93f };
        // lean the spikes back a little, like a real coat
        const Vector3 dirv = Vector3Normalize( nrm + Vector3{ 0, 0.1f, -0.45f } );
        const Vector3 apex = base + dirv * ( 0.034f + 0.006f * rng.uniform() );
        Vector3       a = Vector3Normalize( Vector3CrossProduct( nrm, { 0.3f, 1.0f, 0.2f } ) ), b = Vector3CrossProduct( nrm, a );
        const float   rr = 0.013f;
        const Vector3 q[3] = { base + a * rr, base - a * rr * 0.5f + b * rr * 0.87f, base - a * rr * 0.5f - b * rr * 0.87f };
        const Color   cb = { 84, 60, 46, 255 }, ct = { 214, 184, 138, 255 };
        for ( int k = 0; k < 3; ++k )
        {
            const Vector3 u = q[k], v = q[( k + 1 ) % 3];
            Vector3       fn = Vector3Normalize( Vector3CrossProduct( v - u, apex - u ) );
            if ( Vector3DotProduct( fn, nrm ) < 0.0f ) fn = fn * -1.0f;
            // winding: counter-clockwise seen from outside
            Vector3 aa = u, bb = v;
            if ( Vector3DotProduct( Vector3CrossProduct( bb - aa, apex - aa ), nrm ) < 0.0f ) std::swap( aa, bb );
            mb.vertex( aa, fn, cb );
            mb.vertex( bb, fn, cb );
            mb.vertex( apex, fn, ct );
        }
    }
    // swap the body's mesh for the spiky one
    NodeS &bn = m.m_nodes[BODY];
    UnloadMesh( m.m_meshes[static_cast<size_t>( bn.m_mesh )] );
    m.m_meshes[static_cast<size_t>( bn.m_mesh )] = mb.build();
}

void updateHedgehogI( CritterS &c, float dt, WorldS &w )
{
    const MammalP &P = hedgehogP();
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 0.5f, 2.0f );
    poseRest( c, dt );
    c.m_wait -= dt;
    float curlTarget = 0.0f;
    switch ( c.m_state )
    {
    case HG_WALK:
    {
        headIdle( c, dt, 0.3f );
        if ( walkTowards( c, w, c.m_target, dt, 0.16f, 0.07f, 2.5f ) || c.m_wait < -12.0f )
        {
            c.m_state = HG_SNIFF;
            c.m_wait = c.m_rng.range( 2.0f, 5.0f );
        }
        break;
    }
    case HG_SNIFF:
    {
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        c.m_headPitch = 0.18f * std::sin( c.m_age * 3.0f ) - 0.1f;
        c.m_headYaw = 0.4f * std::sin( c.m_age * 0.9f );
        Vector3 tgt;
        if ( c.m_wait <= 0.0f && pickNear( c, w, 1.0f, 3.5f, tgt ) )
        {
            c.m_target = tgt;
            c.m_state = HG_WALK;
            c.m_wait = 0.0f;
        }
        else if ( c.m_wait <= 0.0f )
            c.m_wait = 2.0f;
        break;
    }
    case HG_CURL:
        curlTarget = 1.0f;
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        if ( c.m_wait <= 0.0f && w.m_since > 2.0f ) c.m_state = HG_SNIFF, c.m_wait = 2.0f;
        break;
    default: break;
    }
    c.m_aux[0] = approach( c.m_aux[0], curlTarget, curlTarget > 0.5f ? 9.0f : 2.5f, dt );
    settle( c, w );
    poseMammal( c, P, false, 0.8f );
    NodeS *n = c.m_pose;
    const float cur = c.m_aux[0];
    n[BODY].m_rot.x = 0.95f * cur;
    n[BODY].m_pos.y = P.bodyY() - 0.04f * cur;
    for ( int i : { HEAD, FL, FR, BL, BR, EARL, EARR } ) n[i].m_scale = Vector3Scale( n[i].m_scale, 1.0f - 0.95f * smooth01( cur * 1.4f - 0.4f ) );
    if ( cur > 0.8f ) n[HEAD].m_on = n[FL].m_on = n[FR].m_on = n[BL].m_on = n[BR].m_on = false;
    n[BODY].m_scale = { 1.0f + 0.08f * cur, 1.0f + 0.08f * cur, 1.0f };
    // cheer: a small hop; the nose twitches
    if ( w.m_cheer > 0.0f && c.m_state != HG_CURL ) c.m_pos.y += 0.05f * std::fabs( std::sin( c.m_age * 7.0f ) );
    n[HEAD].m_scale.y *= 1.0f + 0.03f * std::sin( c.m_age * 25.0f );
    n[TAIL].m_on = false;
}

void eventHedgehogI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    (void)w;
    const float d = dist2( e.m_pos, c.m_pos );
    if ( ( e.m_kind == DecorEventE::BALL_LANDED && d < 12.0f ) || ( e.m_kind == DecorEventE::SHOT_STRUCK && d < 14.0f ) )
    {
        c.m_state = HG_CURL;
        c.m_wait = 5.0f;
    }
}

// ---- Dachshund ---------------------------------------------------------------------------------------------------

const MammalP &dachshundP()
{
    static const MammalP p = { { 0.065f, 0.068f, 0.19f }, { 192, 118, 62, 255 }, { 168, 100, 52, 255 }, { 150, 90, 60, 255 }, { 36, 28, 28, 255 }, { 170, 104, 56, 255 },
                               { 0.05f, 0.05f, 0.075f }, 0.45f, 0.9f, 1.4f, { 0.022f, 0.06f, 0.035f }, 0.9f, -1.0f, 0.25f,
                               0.095f, 0.022f, 0.85f, 0.7f, 0.7f, 0.0f, 3, 0.2f, { 160, 96, 54, 255 }, 0.85f, 0.3f };
    return p;
}

enum DogStateE : int { DG_HEEL = 0, DG_FETCH, DG_SIT, DG_SPIN };

void buildDachshundI( ModelS &m )
{
    buildMammal( m, dachshundP() );
}

void updateDachshundI( CritterS &c, float dt, WorldS &w )
{
    const MammalP &P = dachshundP();
    poseRest( c, dt );
    // Where the dog likes to be: a step behind and beside the golfer, on the side away from the pin.
    Vector3 fwd = { w.m_pin.x - w.m_golfer.x, 0, w.m_pin.z - w.m_golfer.z };
    const float fl = std::max( std::hypot( fwd.x, fwd.z ), 0.1f );
    fwd = { fwd.x / fl, 0, fwd.z / fl };
    const Vector3 heel = { w.m_golfer.x + fwd.z * 1.5f - fwd.x * 1.2f, 0, w.m_golfer.z - fwd.x * 1.5f - fwd.z * 1.2f };
    const float   toHeel = dist2( c.m_pos, heel );
    c.m_wait -= dt;
    float   speed = 0.0f;
    bool    moving = false;
    switch ( c.m_state )
    {
    case DG_HEEL:
        if ( toHeel > 0.9f )
        {
            speed = std::min( 1.4f + toHeel * 0.45f, 8.0f );
            moving = !walkTowards( c, w, heel, dt, speed, 0.2f + 0.0f * speed, 8.0f );
        }
        else
        {
            c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
            // a dog at rest turns to the golfer / the ball
            if ( w.m_ballFlying ) c.m_yaw = turnYaw( c.m_yaw, yawOf( w.m_ball.x - c.m_pos.x, w.m_ball.z - c.m_pos.z ), 3.0f, dt );
            else c.m_yaw = turnYaw( c.m_yaw, yawOf( fwd.x, fwd.z ) + 0.5f, 2.0f, dt );
        }
        c.m_sit = approach( c.m_sit, toHeel < 0.9f && w.m_cheer <= 0.0f ? 1.0f : 0.0f, 5.0f, dt );
        break;
    case DG_FETCH:
        c.m_sit = approach( c.m_sit, 0.0f, 8.0f, dt );
        if ( c.m_sit < 0.3f ) speed = 3.2f, moving = !walkTowards( c, w, c.m_target, dt, speed, 0.2f, 7.0f );
        if ( !moving && c.m_sit < 0.3f ) c.m_state = DG_SIT, c.m_wait = 6.0f;
        break;
    case DG_SIT:
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        c.m_sit = approach( c.m_sit, 1.0f, 5.0f, dt );
        if ( w.m_ballFlying ) c.m_yaw = turnYaw( c.m_yaw, yawOf( w.m_ball.x - c.m_pos.x, w.m_ball.z - c.m_pos.z ), 3.0f, dt );
        if ( c.m_wait <= 0.0f || toHeel > 14.0f ) c.m_state = DG_HEEL;
        break;
    case DG_SPIN:
        c.m_sit = approach( c.m_sit, 0.0f, 8.0f, dt );
        c.m_aux[0] += dt;
        c.m_yaw += 9.0f * dt;
        c.m_lift = 0.08f * std::fabs( std::sin( c.m_aux[0] * 6.5f ) );
        if ( c.m_aux[0] > 1.8f )
        {
            c.m_state = DG_HEEL;
            c.m_lift = 0.0f;
        }
        break;
    default: break;
    }
    (void)moving;
    // A dog trots with its head level; watches the ball with its eyes first.
    if ( c.m_state != DG_SPIN )
    {
        if ( w.m_ballFlying && c.m_gait < 0.2f ) watchPoint( c, headAt( c, 0.2f ), w.m_ball, dt, 1.0f, 1.5f );
        else headIdle( c, dt, 0.35f );
    }
    settle( c, w );
    poseMammal( c, P, false, 1.0f, 0.5f );
    NodeS *n = c.m_pose;
    // the tail wags: faster when glad
    const float glad = w.m_cheer > 0.0f || c.m_state == DG_SPIN ? 1.0f : 0.0f;
    const float wag = ( c.m_state == DG_HEEL || c.m_state == DG_SIT ? 0.55f : 0.3f ) + 0.6f * glad;
    n[TAIL].m_rot.y = wag * std::sin( c.m_age * ( 9.0f + 9.0f * glad ) );
    n[TAIL].m_rot.x = -0.35f - 0.2f * glad - 0.3f * c.m_gait;
    if ( w.m_sad > 0.0f && c.m_state != DG_SPIN )
    {
        // sympathy: ears back, head tilted, tail low and slow
        n[HEAD].m_rot.z = 0.3f;
        n[HEAD].m_rot.x += 0.2f;
        n[TAIL].m_rot.y *= 0.3f;
        n[TAIL].m_rot.x = 0.5f;
        c.m_sit = approach( c.m_sit, 1.0f, 4.0f, dt );
    }
    if ( c.m_state == DG_SIT || ( c.m_state == DG_HEEL && c.m_sit > 0.6f ) )
    {
        n[FL].m_rot.x = n[FR].m_rot.x = -0.2f;
        n[FL].m_rot.z = n[FR].m_rot.z = 0.0f;
    }
    earLife( c, 0.0f, 0.0f );
    n[EARL].m_rot.x += 0.12f * c.m_gait * std::sin( c.m_phase * 4.0f * Pi );
    n[EARR].m_rot.x += 0.12f * c.m_gait * std::sin( c.m_phase * 4.0f * Pi + 0.6f );
}

void eventDachshundI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    if ( e.m_kind == DecorEventE::SHOT_STRUCK )
    {
        // trot a little way after the ball along the shot's direction
        const Vector3 d = e.m_strength > 0.0f ? Vector3{ w.m_pin.x - e.m_pos.x, 0, w.m_pin.z - e.m_pos.z } : Vector3{ 0, 0, 1 };
        const float   l = std::max( std::hypot( d.x, d.z ), 0.1f );
        const float   run = 6.0f + 6.0f * clampf( e.m_strength, 0.0f, 1.0f );
        for ( float f : { 1.0f, 0.6f, 0.3f } )
        {
            const Vector3 t = { c.m_pos.x + d.x / l * run * f, 0, c.m_pos.z + d.z / l * run * f };
            if ( w.walkable( t.x, t.z ) )
            {
                c.m_target = t;
                c.m_state = DG_FETCH;
                break;
            }
        }
    }
    if ( e.m_kind == DecorEventE::HOLED && e.m_strokes < e.m_par )
    {
        c.m_state = DG_SPIN;
        c.m_aux[0] = 0.0f;
        w.sound( SoundE::SQUEAK, c.m_pos, 0.6f );
    }
}

// ---- Mole --------------------------------------------------------------------------------------------------------

enum MoleNodeE : int { MO_BODY = 0, MO_HEAD, MO_HANDL, MO_HANDR, MO_EYEL, MO_EYER };
enum MoleStateE : int { ML_HIDE = 0, ML_PEEK, ML_UP, ML_CLAP, ML_JUMP, ML_SAD };

void buildMoleI( ModelS &m )
{
    const Color fur = { 104, 92, 108, 255 }, furLow = { 70, 60, 76, 255 }, pink = { 244, 170, 170, 255 };
    MeshBuilder mb;
    blob( mb, {}, { 0.075f, 0.1f, 0.07f }, fur, furLow, 12, 8 );
    m.add( -1, mb, { 0, 0, 0 } );
    mb = MeshBuilder();
    blob( mb, { 0, 0.02f, 0.01f }, { 0.052f, 0.05f, 0.058f }, fur, furLow, 10, 6 );
    blob( mb, { 0, 0.012f, 0.065f }, { 0.024f, 0.022f, 0.05f }, { 244, 188, 184, 255 }, { 232, 160, 160, 255 }, 8, 5 );   // the long snout
    blob( mb, { 0, 0.014f, 0.112f }, { 0.02f, 0.018f, 0.018f }, pink, { 236, 140, 156, 255 }, 8, 4 );   // the pink nose
    m.add( MO_BODY, mb, { 0, 0.1f, 0.0f } );
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        blob( mb, { 0, -0.03f, 0.01f }, { 0.016f, 0.045f, 0.012f }, pink, { 234, 150, 156, 255 }, 8, 5 );   // the spade-like hand
        for ( int k = -1; k <= 1; ++k ) blob( mb, { 0.01f * k, -0.075f, 0.016f }, { 0.004f, 0.012f, 0.004f }, { 250, 240, 230, 255 }, 5, 3 );
        m.add( MO_BODY, mb, { sd * 0.07f, 0.02f, 0.045f } );
    }
    for ( float sd : { 1.0f, -1.0f } )
    {
        mb = MeshBuilder();
        blob( mb, {}, { 0.011f, 0.012f, 0.009f }, { 20, 18, 22, 255 }, { 14, 12, 16, 255 }, 6, 4 );
        blob( mb, { 0.004f, 0.005f, 0.005f }, { 0.004f, 0.004f, 0.004f }, { 255, 255, 255, 255 }, 4, 3 );
        m.add( MO_HEAD, mb, { sd * 0.034f, 0.038f, 0.052f } );
    }
}

void updateMoleI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 1.0f, 5.0f ), c.m_aux[0] = -0.3f;
    poseRest( c, dt );
    const bool danger = ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 16.0f ) || ( w.m_since < 1.0f && dist2( w.m_ball, c.m_pos ) < 12.0f );
    float      y = -0.3f, handRot = 0.0f, handSwing = 0.0f, headY = 0.0f, headX = 0.0f;
    c.m_wait -= dt;
    // a happy reaction overrides: a birdie is jumped for, a par-or-better clapped
    if ( c.m_state != ML_CLAP && c.m_state != ML_JUMP && w.m_cheer > 0.0f && !danger ) c.m_state = ML_CLAP, c.m_t = 0.0f;
    if ( c.m_state != ML_SAD && c.m_state != ML_CLAP && c.m_state != ML_JUMP && w.m_sad > 0.0f && !danger ) c.m_state = ML_SAD, c.m_t = 0.0f;
    switch ( c.m_state )
    {
    case ML_HIDE:
        y = -0.3f;
        if ( c.m_wait <= 0.0f && !danger && w.m_since > 1.5f ) c.m_state = ML_PEEK, c.m_wait = c.m_rng.range( 2.0f, 3.5f ), c.m_t = 0.0f;
        break;
    case ML_PEEK:
        y = 0.075f;
        headY = 0.7f * std::sin( c.m_age * 1.8f );
        headX = -0.1f + 0.1f * std::sin( c.m_age * 3.3f );
        if ( danger ) c.m_state = ML_HIDE, c.m_wait = 7.0f;
        else if ( c.m_wait <= 0.0f )
        {
            if ( c.m_rng.below( 2 ) ) c.m_state = ML_UP, c.m_wait = c.m_rng.range( 2.0f, 3.5f );
            else c.m_state = ML_HIDE, c.m_wait = c.m_rng.range( 4.0f, 9.0f );
        }
        break;
    case ML_UP:
        y = 0.17f;
        headY = 0.8f * std::sin( c.m_age * 1.5f );
        headX = -0.15f;
        handSwing = 0.15f * std::sin( c.m_age * 3.0f );
        if ( danger ) c.m_state = ML_HIDE, c.m_wait = 7.0f;
        else if ( c.m_wait <= 0.0f ) c.m_state = ML_HIDE, c.m_wait = c.m_rng.range( 4.0f, 9.0f );
        break;
    case ML_CLAP:
        y = 0.19f;
        headX = -0.2f;
        handRot = 1.0f;
        if ( c.m_t > 0.4f && w.m_cheer > 0.0f ) c.m_aux[1] = std::max( c.m_aux[1], 0.0f );
        if ( c.m_t < 0.6f ) handRot = c.m_t / 0.6f;
        if ( w.m_cheer <= 0.0f )
        {
            c.m_state = ML_UP;
            c.m_wait = 1.5f;
        }
        else if ( w.m_cheer > 3.8f && c.m_t > 0.5f && c.m_t < 2.6f )
        {
            // the jump of a birdie: up out of the hill, hands high
            y = 0.19f + 0.42f * std::fabs( std::sin( ( c.m_t - 0.5f ) * Pi / 0.7f ) );
            handRot = 2.0f;
        }
        break;
    case ML_SAD:
        y = 0.1f;
        headX = 0.5f;
        headY = 0.35f * std::sin( c.m_age * 1.4f );
        if ( w.m_sad <= 0.0f ) c.m_state = ML_HIDE, c.m_wait = 2.0f;
        break;
    default: break;
    }
    c.m_aux[0] = approach( c.m_aux[0], y, y > c.m_aux[0] ? 16.0f : 11.0f, dt );
    c.m_pos.y = w.ground( c.m_pos.x, c.m_pos.z );
    c.m_pitch = 0.0f;
    NodeS *n = c.m_pose;
    n[MO_BODY].m_pos.y = c.m_aux[0];
    n[MO_BODY].m_rot.x = 0.1f;
    n[MO_HEAD].m_rot = { headX, headY, 0.0f };
    const float bl = c.m_blink < 0.0f ? 0.15f : 1.0f;
    n[MO_EYEL].m_scale.y = n[MO_EYER].m_scale.y = bl;
    // hands: at rest hanging; clapping swings them in front of the chest
    const float cl = 0.5f + 0.5f * std::sin( c.m_age * 15.0f );
    n[MO_HANDL].m_rot = { -0.4f * handRot - 1.0f * handRot * 0.0f + handSwing, 0.0f, -0.35f - handRot * ( 0.1f + 0.62f * cl ) };
    n[MO_HANDR].m_rot = { -0.4f * handRot + handSwing, 0.0f, 0.35f + handRot * ( 0.1f + 0.62f * cl ) };
    if ( handRot > 1.5f )
    {
        n[MO_HANDL].m_rot = { -0.3f, 0.0f, -2.4f };
        n[MO_HANDR].m_rot = { -0.3f, 0.0f, 2.4f };
    }
    n[MO_HEAD].m_scale.z = 1.0f + 0.03f * std::sin( c.m_age * 24.0f );   // the nose twitches
    c.m_visible = c.m_aux[0] > -0.22f;
}

void eventMoleI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    const float d = dist2( e.m_pos, c.m_pos );
    if ( ( e.m_kind == DecorEventE::BALL_LANDED || e.m_kind == DecorEventE::SHOT_STRUCK ) && d < 14.0f && c.m_state != ML_CLAP )
    {
        c.m_state = ML_HIDE;
        c.m_wait = 7.0f;
    }
    if ( e.m_kind == DecorEventE::HOLED && e.m_strokes < e.m_par )
    {
        c.m_state = ML_CLAP;
        c.m_t = 0.0f;
        w.sound( SoundE::SQUEAK, c.m_pos, 0.7f );
    }
}

}   // namespace

// The kinds' entry points (see Critters.cpp).
#define EVERGREEN_WRAP( N )                                                                                    \
    void build##N( ModelS &m ) { build##N##I( m ); }                                                           \
    void update##N( CritterS &c, float dt, WorldS &w ) { update##N##I( c, dt, w ); }                           \
    void event##N( CritterS &c, const DecorEventS &e, WorldS &w ) { event##N##I( c, e, w ); }
EVERGREEN_WRAP( Squirrel )
EVERGREEN_WRAP( Rabbit )
EVERGREEN_WRAP( Hedgehog )
EVERGREEN_WRAP( Dachshund )
EVERGREEN_WRAP( Mole )

}   // namespace evergreen
