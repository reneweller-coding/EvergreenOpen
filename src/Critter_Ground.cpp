/**
 * @file Critter_Ground.cpp
 * @brief The garden's land animals: squirrel, rabbit, hedgehog, mole and the caddie dachshund. The four-legged ones
 *        share the toy quadruped (CritterQuad.h); each kind has its own proportions, state machine and extras.
 * @author Rene Weller
 */
#include "CritterQuad.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

// ---- Squirrel ----------------------------------------------------------------------------------------------------

const QuadP &squirrelP()
{
    static const QuadP p = []
    {
        QuadP q;
        q.m_body = { 0.04f, 0.044f, 0.06f };
        q.m_haunch = 0.032f;
        q.m_fur = { 226, 120, 52, 255 };
        q.m_belly = { 255, 242, 218, 255 };
        q.m_inner = { 255, 196, 180, 255 };
        q.m_nose = { 96, 54, 50, 255 };
        q.m_head = { 0.05f, 0.046f, 0.047f };
        q.m_neckY = 0.55f, q.m_neckZ = 0.85f;
        q.m_muzzle = 0.65f, q.m_muzzleW = 0.95f, q.m_cheek = 0.85f;
        q.m_ear = EarE::POINTED, q.m_earR = { 0.014f, 0.034f, 0.007f }, q.m_earX = 0.48f, q.m_earTilt = 0.2f;
        q.m_twoSeg = false, q.m_legUp = 0.022f, q.m_legLow = 0.016f, q.m_legR = 0.0095f, q.m_pawR = 0.011f;
        q.m_hipX = 0.62f, q.m_hipFore = 0.62f, q.m_hipHind = 0.42f, q.m_hindFoot = 1.5f;
        q.m_tail = TailE::BUSHY, q.m_tailLen = 0.22f, q.m_tailC = { 230, 126, 58, 255 }, q.m_tailTip = { 252, 206, 152, 255 };
        q.m_eye = 0.3f, q.m_eyeX = 0.46f, q.m_eyeY = 0.14f;
        q.m_stride = 0.1f, q.m_sitPitch = 1.15f, q.m_upright = true, q.m_outline = 0.0026f;
        return q;
    }();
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

/** @brief A tree near the squirrel it may go to. */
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
    const QuadP &p = squirrelP();
    buildQuad( m, p );
    // the nut (held in the fore paws when sitting)
    Sculpt s;
    s.ellipsoid( {}, { 0.016f, 0.019f, 0.016f }, { 176, 118, 66, 255 } );
    s.ellipsoid( { 0.0f, 0.016f, 0.0f }, { 0.017f, 0.008f, 0.017f }, { 120, 84, 52, 255 }, 0.003f );
    m.add( Q_BODY, s, { 0.0f, 0.0f, 0.07f }, {}, 14 );
}

void updateSquirrelI( CritterS &c, float dt, WorldS &w )
{
    const QuadP   &P = squirrelP();
    const Terrain &t = *w.m_terrain;
    if ( c.m_age == 0.0f )
    {
        c.m_carry = c.m_rng.below( 2 );
        c.m_sit = 1.0f;
        c.m_wait = c.m_rng.range( 0.5f, 3.0f );
        if ( c.m_tree < 0 ) c.m_tree = pickTree( c, w, 0.0f, 20.0f, false, c.m_pos );
    }
    poseRest( c, dt );
    float      pitchTarget = 0.0f;
    const bool watching = ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 90.0f ) || w.m_since < 2.5f;
    switch ( c.m_state )
    {
    case SQ_SIT:
    {
        c.m_sit = approach( c.m_sit, 1.0f, 6.0f, dt );
        hopRest( c, dt );
        if ( watching ) watchPoint( c, headAt( c, 0.2f ), w.m_ball, dt, 1.1f, 2.5f );
        else headIdle( c, dt, 0.7f );
        if ( c.m_carry && !watching ) c.m_headPitch += 0.14f * std::sin( c.m_age * 17.0f ) * ( std::sin( c.m_age * 1.3f ) > 0.2f ? 1.0f : 0.0f );   // nibbling
        c.m_wait -= dt;
        if ( c.m_wait <= 0.0f && !watching && w.m_cheer <= 0.0f && w.m_sad <= 0.0f )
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
        if ( c.m_sit < 0.3f && hopTowards( c, w, c.m_target, dt, dash ? 0.7f : 0.5f, dash ? 0.24f : 0.34f, dash ? 0.12f : 0.09f ) )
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
        pitchTarget = -1.5f;
        c.m_aux[0] -= 1.5f * dt;
        if ( c.m_aux[0] <= 0.0f )
        {
            c.m_aux[0] = 0.0f;
            c.m_state = SQ_SIT;
            c.m_wait = 2.0f;
            const TreeS  &tr = t.trees()[static_cast<size_t>( c.m_tree )];
            const Vector3 f = treeFoot( t, c.m_tree, c.m_pos );
            c.m_pos.x = f.x, c.m_pos.z = f.z;
            c.m_yaw = yawOf( c.m_pos.x - tr.m_pos.x, c.m_pos.z - tr.m_pos.z );
        }
        break;
    default: break;
    }
    c.m_pitch = approach( c.m_pitch, pitchTarget, 10.0f, dt );
    NodeS *n = c.m_pose;
    if ( c.m_state == SQ_CLIMB || c.m_state == SQ_DESCEND )
    {
        // head up the trunk (going down it looks back over its shoulder), arms and legs reach alternately
        c.m_pos.y = w.ground( c.m_pos.x, c.m_pos.z ) + c.m_aux[0];
        c.m_gait = 0.0f;
        poseQuad( c, P, GaitE::WALK );
        const float s = std::sin( c.m_aux[0] * 14.0f );
        n[Q_FL].m_rot.x = -1.2f + 0.45f * s, n[Q_FR].m_rot.x = -1.2f - 0.45f * s;
        n[Q_BL].m_rot.x = -0.8f - 0.45f * s, n[Q_BR].m_rot.x = -0.8f + 0.45f * s;
        n[Q_HEAD].m_rot.x = c.m_state == SQ_CLIMB ? 0.5f : 0.9f;
        n[Q_HEAD].m_rot.y = c.m_state == SQ_CLIMB ? 0.0f : 0.8f;
        followThrough( c, dt );
        quadTail( c, P, -0.6f, 0.15f, 9.0f );
        n[Q_X1].m_on = false;
        return;
    }
    settle( c, w );
    poseQuad( c, P, GaitE::HOP );
    followThrough( c, dt );
    // applause: up tall, the fore paws clap in front of the chest, a happy bounce
    const bool clap = w.m_cheer > 0.0f && c.m_state == SQ_SIT;
    if ( clap )
    {
        c.m_sit = approach( c.m_sit, 1.0f, 6.0f, dt );
        const float s = 0.5f + 0.5f * std::sin( c.m_age * 15.0f );
        n[Q_FL].m_rot.x = n[Q_FR].m_rot.x = -0.9f + P.m_sitPitch;
        n[Q_FL].m_rot.z = -0.05f - 0.5f * s;
        n[Q_FR].m_rot.z = 0.05f + 0.5f * s;
        c.m_headPitch = approach( c.m_headPitch, -0.25f, 6.0f, dt );
        c.m_pos.y += 0.035f * std::fabs( std::sin( c.m_age * 7.5f ) ) * c.m_scale;
    }
    // the tail: curled up behind when sitting, streaming when hopping; a flick now and then; low when sympathetic
    const float flick = std::max( 0.0f, std::sin( c.m_age * 0.9f + c.m_aux[3] * 3.0f ) - 0.9f ) * 10.0f;
    const bool  sad = w.m_sad > 0.0f && c.m_state == SQ_SIT;
    quadTail( c, P, 0.2f * c.m_sit - 0.45f * ( 1.0f - c.m_sit ) + flick * 0.25f - ( sad ? 0.7f : 0.0f ), 0.12f + flick * 0.1f, 1.7f );
    if ( sad )
    {
        n[Q_HEAD].m_rot.z = 0.3f;
        n[Q_HEAD].m_rot.x += 0.35f;
    }
    quadEars( c, P, sad ? 0.8f : 0.0f, watching ? 1.0f : 0.0f );
    n[Q_X1].m_on = c.m_carry != 0 && !clap;
    // the nut is held up in the fore paws when sitting, else carried in the mouth
    if ( c.m_state == SQ_SIT ) n[Q_X1].m_pos = { 0.0f, 0.0f + 0.02f * c.m_sit, 0.068f + 0.012f * c.m_sit };
    else n[Q_X1].m_pos = { 0.0f, P.m_body.y * 0.55f, P.m_body.z * 1.6f };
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

const QuadP &rabbitP()
{
    static const QuadP p = []
    {
        QuadP q;
        q.m_body = { 0.052f, 0.052f, 0.07f };
        q.m_haunch = 0.048f;
        q.m_fur = { 206, 178, 146, 255 };
        q.m_belly = { 255, 250, 240, 255 };
        q.m_inner = { 255, 186, 190, 255 };
        q.m_nose = { 236, 130, 150, 255 };
        q.m_head = { 0.05f, 0.047f, 0.05f };
        q.m_neckY = 0.55f, q.m_neckZ = 0.85f;
        q.m_muzzle = 0.7f, q.m_cheek = 0.95f;
        q.m_ear = EarE::LONG, q.m_earR = { 0.018f, 0.078f, 0.008f }, q.m_earX = 0.36f, q.m_earTilt = 0.14f;
        q.m_twoSeg = false, q.m_legUp = 0.024f, q.m_legLow = 0.018f, q.m_legR = 0.012f, q.m_pawR = 0.013f;
        q.m_hipX = 0.6f, q.m_hipFore = 0.65f, q.m_hipHind = 0.5f, q.m_hindFoot = 2.0f;
        q.m_tail = TailE::PUFF, q.m_tailLen = 0.05f, q.m_tailC = { 255, 252, 246, 255 };
        q.m_eye = 0.28f, q.m_eyeX = 0.5f, q.m_eyeY = 0.16f;
        q.m_stride = 0.12f, q.m_sitPitch = 0.95f, q.m_upright = true, q.m_outline = 0.0028f;
        return q;
    }();
    return p;
}

enum RabbitStateE : int { RB_SIT = 0, RB_HOP, RB_BOLT, RB_ALERT };

void buildRabbitI( ModelS &m ) { buildQuad( m, rabbitP() ); }

void updateRabbitI( CritterS &c, float dt, WorldS &w )
{
    const QuadP &P = rabbitP();
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 0.5f, 3.0f );
    poseRest( c, dt );
    const bool watching = w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 60.0f;
    float      droop = 0.0f;
    bool       up = false;
    switch ( c.m_state )
    {
    case RB_SIT:
    {
        up = watching || w.m_since < 2.0f || w.m_cheer > 0.0f;
        c.m_sit = approach( c.m_sit, up ? 1.0f : 0.0f, 5.0f, dt );
        if ( w.m_cheer <= 0.0f ) hopRest( c, dt );
        if ( watching ) watchPoint( c, headAt( c, 0.2f ), w.m_ball, dt, 1.0f, 2.0f );
        else headIdle( c, dt, 0.6f );
        if ( !up )
        {
            // nibbling: the head dips and the mouth works
            const float nib = std::max( 0.0f, std::sin( c.m_age * 0.5f + c.m_aux[3] ) );
            c.m_headPitch += 0.5f * nib + 0.06f * nib * std::sin( c.m_age * 20.0f );
        }
        c.m_wait -= dt;
        Vector3 tgt;
        if ( c.m_wait <= 0.0f && !up && w.m_sad <= 0.0f && pickNear( c, w, 0.8f, 2.5f, tgt ) )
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
        if ( c.m_sit < 0.3f && hopTowards( c, w, c.m_target, dt, bolt ? 0.7f : 0.3f, bolt ? 0.28f : 0.42f, bolt ? 0.16f : 0.08f ) )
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
        up = true;
        if ( w.m_ballFlying ) watchPoint( c, headAt( c, 0.25f ), w.m_ball, dt, 1.0f, 2.0f );
        else headIdle( c, dt, 0.9f );
        c.m_aux[0] -= dt;
        if ( c.m_aux[0] <= 0.0f ) c.m_state = RB_SIT;
        break;
    default: break;
    }
    if ( w.m_sad > 0.0f && c.m_state == RB_SIT ) droop = 1.0f;
    // joy: happy little jumps on the spot ("binkies")
    if ( w.m_cheer > 0.0f && c.m_state == RB_SIT )
    {
        const float u = std::fmod( c.m_age * 1.6f, 1.0f );
        c.m_airK = u < 0.6f ? u / 0.6f : -1.0f;
        c.m_lift = u < 0.6f ? 0.09f * std::sin( Pi * u / 0.6f ) : 0.0f;
        c.m_crouch = u >= 0.6f ? std::sin( Pi * ( u - 0.6f ) / 0.4f ) : 0.0f;
        c.m_sit = approach( c.m_sit, 0.0f, 8.0f, dt );
    }
    settle( c, w );
    poseQuad( c, P, GaitE::HOP );
    followThrough( c, dt, 12.0f );
    NodeS *n = c.m_pose;
    if ( w.m_cheer > 0.0f && c.m_state == RB_SIT && c.m_airK >= 0.0f ) n[Q_BODY].m_rot.z = 0.35f * std::sin( Pi * c.m_airK ) * ( std::fmod( c.m_age * 0.8f, 1.0f ) < 0.5f ? 1.0f : -1.0f );
    quadEars( c, P, droop, up ? 1.0f : 0.0f );
    if ( c.m_state == RB_HOP || c.m_state == RB_BOLT )
    {
        // ears stream back in the hop
        n[Q_EARL].m_rot.x -= 0.5f * c.m_gait;
        n[Q_EARR].m_rot.x -= 0.5f * c.m_gait;
    }
    if ( droop > 0.0f )
    {
        n[Q_HEAD].m_rot.x += 0.35f;
        n[Q_HEAD].m_rot.z = 0.15f;
    }
    quadTail( c, P, 0.2f, 0.0f, 0.0f );
    // the nose wiggles
    n[Q_HEAD].m_scale.y = 1.0f + 0.015f * std::sin( c.m_age * 22.0f );
}

void eventRabbitI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    const float d = dist2( e.m_pos, c.m_pos );
    if ( e.m_kind == DecorEventE::BALL_LANDED && d < 11.0f )
    {
        const float dx = c.m_pos.x - e.m_pos.x, dz = c.m_pos.z - e.m_pos.z, l = std::max( std::hypot( dx, dz ), 0.1f );
        for ( float len : { 6.0f, 3.5f, 2.0f } )
        {
            const float x = c.m_pos.x + dx / l * len, z = c.m_pos.z + dz / l * len;
            if ( w.walkable( x, z ) && std::hypot( x - c.m_home.x, z - c.m_home.z ) < c.m_radius + 6.0f )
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

const QuadP &hedgehogP()
{
    static const QuadP p = []
    {
        QuadP q;
        q.m_body = { 0.07f, 0.056f, 0.084f };
        q.m_fur = { 214, 176, 136, 255 };
        q.m_belly = { 250, 232, 204, 255 };
        q.m_inner = { 240, 180, 170, 255 };
        q.m_nose = { 50, 36, 34, 255 };
        q.m_head = { 0.043f, 0.04f, 0.046f };
        q.m_neckY = -0.1f, q.m_neckZ = 0.82f;
        q.m_muzzle = 1.6f, q.m_muzzleW = 0.8f, q.m_cheek = 0.55f;
        q.m_ear = EarE::SMALL, q.m_earR = { 0.012f, 0.014f, 0.006f }, q.m_earX = 0.62f;
        q.m_twoSeg = false, q.m_legUp = 0.012f, q.m_legLow = 0.01f, q.m_legR = 0.01f, q.m_pawR = 0.011f;
        q.m_hipX = 0.6f, q.m_hipFore = 0.55f, q.m_hipHind = 0.55f;
        q.m_eye = 0.24f, q.m_eyeX = 0.5f, q.m_eyeY = 0.2f;
        q.m_stride = 0.05f, q.m_outline = 0.0028f;
        return q;
    }();
    return p;
}

/** @brief The hedgehog's coat: soft, rounded spines all over the back. */
void hedgehogBody( Sculpt &s, const QuadP &p )
{
    const Color coat = { 128, 94, 70, 255 }, spine = { 150, 112, 82, 255 };
    s.ellipsoid( { 0.0f, p.m_body.y * 0.12f, -p.m_body.z * 0.05f }, p.m_body * 1.02f, coat, 0.01f );
    const int N = 90;
    for ( int i = 0; i < N; ++i )
    {
        const float y = 1.0f - 2.0f * ( i + 0.5f ) / N, r = std::sqrt( std::max( 0.0f, 1.0f - y * y ) ), th = i * 2.399963f;
        const Vector3 d = { r * std::cos( th ), y, r * std::sin( th ) };
        if ( d.y < -0.05f || ( d.z > 0.62f && d.y < 0.55f ) ) continue;
        const Vector3 base = { d.x * p.m_body.x, d.y * p.m_body.y + p.m_body.y * 0.12f, d.z * p.m_body.z - p.m_body.z * 0.05f };
        const Vector3 dir = Vector3Normalize( Vector3Normalize( { d.x / p.m_body.x, d.y / p.m_body.y, d.z / p.m_body.z } ) + Vector3{ 0.0f, 0.15f, -0.6f } );
        s.cone( base, base + dir * 0.028f, 0.011f, 0.0035f, spine, 0.006f );
    }
}

enum HedgehogStateE : int { HG_WALK = 0, HG_SNIFF, HG_CURL };

void buildHedgehogI( ModelS &m ) { buildQuad( m, hedgehogP(), nullptr, &hedgehogBody ); }

void updateHedgehogI( CritterS &c, float dt, WorldS &w )
{
    const QuadP &P = hedgehogP();
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 0.5f, 2.0f );
    poseRest( c, dt );
    c.m_wait -= dt;
    float curlTarget = 0.0f;
    switch ( c.m_state )
    {
    case HG_WALK:
        headIdle( c, dt, 0.3f );
        if ( walkTowards( c, w, c.m_target, dt, 0.14f, P.m_stride, 2.5f ) || c.m_wait < -12.0f )
        {
            c.m_state = HG_SNIFF;
            c.m_wait = c.m_rng.range( 2.0f, 5.0f );
        }
        break;
    case HG_SNIFF:
    {
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        c.m_headPitch = 0.22f + 0.12f * std::sin( c.m_age * 3.0f );
        c.m_headYaw = 0.4f * std::sin( c.m_age * 0.9f );
        if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 40.0f ) watchPoint( c, headAt( c, 0.08f ), w.m_ball, dt, 0.9f, 0.0f );
        Vector3 tgt;
        if ( c.m_wait <= 0.0f && w.m_sad <= 0.0f && pickNear( c, w, 0.8f, 3.0f, tgt ) )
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
    // cheer: a little hop on the spot
    if ( w.m_cheer > 0.0f && c.m_state != HG_CURL ) c.m_pos.y += 0.05f * c.m_scale * std::fabs( std::sin( c.m_age * 7.0f ) );
    poseQuad( c, P, GaitE::WALK );
    followThrough( c, dt );
    NodeS      *n = c.m_pose;
    const float cur = c.m_aux[0];
    n[Q_BODY].m_rot.x += 0.9f * cur;
    n[Q_BODY].m_pos.y -= 0.03f * cur;
    const float hide = 1.0f - 0.95f * smooth01( cur * 1.4f - 0.4f );
    for ( int i : { Q_HEAD, Q_FL, Q_FR, Q_BL, Q_BR } ) n[i].m_scale = Vector3Scale( n[i].m_scale, hide );
    if ( cur > 0.85f ) n[Q_HEAD].m_on = n[Q_FL].m_on = n[Q_FR].m_on = n[Q_BL].m_on = n[Q_BR].m_on = false;
    n[Q_BODY].m_scale = { n[Q_BODY].m_scale.x * ( 1.0f + 0.08f * cur ), n[Q_BODY].m_scale.y * ( 1.0f + 0.1f * cur ), 1.0f - 0.1f * cur };
    if ( w.m_sad > 0.0f && c.m_state != HG_CURL ) n[Q_HEAD].m_rot.x += 0.35f;
    n[Q_HEAD].m_scale.z *= 1.0f + 0.03f * std::sin( c.m_age * 25.0f );   // the nose twitches
    quadEars( c, P, w.m_sad > 0.0f ? 0.5f : 0.0f, 0.0f );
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

const QuadP &dachshundP()
{
    static const QuadP p = []
    {
        QuadP q;
        q.m_body = { 0.058f, 0.06f, 0.17f };
        q.m_chest = 1.1f;
        q.m_fur = { 190, 104, 50, 255 };
        q.m_belly = { 236, 176, 120, 255 };
        q.m_inner = { 150, 80, 50, 255 };
        q.m_nose = { 40, 30, 30, 255 };
        q.m_blush = { 255, 140, 120, 90 };
        q.m_head = { 0.064f, 0.06f, 0.062f };
        q.m_neckY = 0.6f, q.m_neckZ = 0.92f;
        q.m_muzzle = 1.7f, q.m_muzzleW = 0.85f, q.m_cheek = 0.3f;
        q.m_ear = EarE::FLOPPY, q.m_earR = { 0.028f, 0.072f, 0.011f }, q.m_earTilt = 0.22f;
        q.m_twoSeg = true, q.m_legUp = 0.034f, q.m_legLow = 0.03f, q.m_legR = 0.017f, q.m_pawR = 0.019f;
        q.m_hipX = 0.6f, q.m_hipFore = 0.7f, q.m_hipHind = 0.74f;
        q.m_tail = TailE::THIN, q.m_tailLen = 0.16f;
        q.m_eye = 0.25f, q.m_eyeX = 0.44f, q.m_eyeY = 0.22f;
        q.m_stride = 0.14f, q.m_sitPitch = 0.32f, q.m_outline = 0.0036f;
        return q;
    }();
    return p;
}

enum DogStateE : int { DG_HEEL = 0, DG_FETCH, DG_SIT, DG_SPIN };

void buildDachshundI( ModelS &m )
{
    const QuadP &p = dachshundP();
    buildQuad( m, p );
    // a red collar with a golden tag round the neck
    const Vector3 a = { 0.0f, p.m_body.y * 0.15f, p.m_body.z * 0.55f }, b = { 0.0f, p.m_body.y * p.m_neckY, p.m_body.z * p.m_neckZ };
    const Vector3 c = Vector3Lerp( a, b, 0.62f ), ax = Vector3Normalize( b - a );
    const Vector3 u = Vector3Normalize( Vector3CrossProduct( ax, { 1, 0, 0 } ) ), v = { 1, 0, 0 };
    const float   r = lerpf( std::min( p.m_body.x, p.m_body.y ) * 0.75f, p.m_head.x * 0.55f, 0.62f ) + 0.004f;
    Sculpt        s;
    for ( int k = 0; k < 16; ++k )
    {
        const float t = k * 2.0f * Pi / 16.0f;
        s.ellipsoid( c + u * ( std::cos( t ) * r ) + v * ( std::sin( t ) * r ), { 0.009f, 0.009f, 0.009f }, { 220, 58, 58, 255 }, 0.006f );
    }
    s.ellipsoid( c - u * ( r + 0.006f ), { 0.009f, 0.011f, 0.004f }, { 250, 206, 80, 255 }, 0.002f );
    m.add( Q_BODY, s, {}, {}, 22 );
}

void updateDachshundI( CritterS &c, float dt, WorldS &w )
{
    const QuadP &P = dachshundP();
    poseRest( c, dt );
    // Where the dog likes to be: beside the golfer
    Vector3     fwd = { w.m_pin.x - w.m_golfer.x, 0, w.m_pin.z - w.m_golfer.z };
    const float fl = std::max( std::hypot( fwd.x, fwd.z ), 0.1f );
    fwd = { fwd.x / fl, 0, fwd.z / fl };
    // (on the player's right, a little behind: in the aiming camera's view, clear of the HUD and the swing)
    const Vector3 heel = { w.m_golfer.x - fwd.z * 2.3f - fwd.x * 0.6f, 0, w.m_golfer.z + fwd.x * 2.3f - fwd.z * 0.6f };
    const float   toHeel = dist2( c.m_pos, heel );
    c.m_wait -= dt;
    GaitE gait = GaitE::WALK;
    switch ( c.m_state )
    {
    case DG_HEEL:
        if ( toHeel > 0.9f && w.m_sad <= 0.0f )
        {
            const float speed = std::min( 0.9f + toHeel * 0.45f, 7.0f );
            gait = speed > 1.4f ? GaitE::TROT : GaitE::WALK;
            walkTowards( c, w, heel, dt, speed, P.m_stride * ( gait == GaitE::TROT ? 1.5f : 1.0f ), 8.0f );
        }
        else
        {
            c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
            // a dog at rest turns to the golfer / the ball
            if ( w.m_ballFlying ) c.m_yaw = turnYaw( c.m_yaw, yawOf( w.m_ball.x - c.m_pos.x, w.m_ball.z - c.m_pos.z ), 3.0f, dt );
            else c.m_yaw = turnYaw( c.m_yaw, yawOf( fwd.x, fwd.z ) + 0.5f, 2.0f, dt );
        }
        c.m_sit = approach( c.m_sit, toHeel < 0.9f && w.m_cheer <= 0.0f && c.m_gait < 0.2f ? 1.0f : 0.0f, 5.0f, dt );
        break;
    case DG_FETCH:
        c.m_sit = approach( c.m_sit, 0.0f, 8.0f, dt );
        gait = GaitE::TROT;
        if ( c.m_sit < 0.3f && walkTowards( c, w, c.m_target, dt, 2.6f, P.m_stride * 1.5f, 7.0f ) ) c.m_state = DG_SIT, c.m_wait = 6.0f;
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
        // a happy spin with little hops: the feet patter round
        c.m_yaw += 8.0f * dt;
        c.m_phase += 2.2f * dt;
        c.m_gait = 0.8f;
        gait = GaitE::TROT;
        c.m_lift = 0.06f * std::fabs( std::sin( c.m_aux[0] * 7.0f ) );
        if ( c.m_aux[0] > 2.0f )
        {
            c.m_state = DG_HEEL;
            c.m_lift = 0.0f;
        }
        break;
    default: break;
    }
    // A dog trots with its head level; watches the ball with its eyes first.
    if ( c.m_state != DG_SPIN )
    {
        if ( w.m_ballFlying && c.m_gait < 0.2f ) watchPoint( c, headAt( c, 0.2f ), w.m_ball, dt, 1.0f, 1.5f );
        else headIdle( c, dt, 0.35f );
    }
    settle( c, w );
    poseQuad( c, P, gait );
    followThrough( c, dt, 11.0f );
    NodeS *n = c.m_pose;
    const float glad = w.m_cheer > 0.0f || c.m_state == DG_SPIN ? 1.0f : 0.0f;
    const bool  sad = w.m_sad > 0.0f && c.m_state != DG_SPIN;
    if ( sad )
    {
        // sympathy: lies down, chin low, eyes up, the tail a slow thump
        c.m_sit = approach( c.m_sit, 0.0f, 4.0f, dt );
        c.m_crouch = approach( c.m_crouch, 1.0f, 3.0f, dt );
        n[Q_HEAD].m_rot.x += 0.3f;
        n[Q_HEAD].m_rot.z = 0.25f;
    }
    else
        c.m_crouch = approach( c.m_crouch, 0.0f, 4.0f, dt );
    // the tail wags: faster and higher when glad, slow and low when sad
    const float wag = sad ? 0.2f : ( c.m_gait > 0.3f ? 0.3f : 0.55f ) + 0.5f * glad;
    quadTail( c, P, sad ? -0.5f : 0.45f + 0.25f * glad - 0.2f * c.m_gait, wag, sad ? 3.0f : 11.0f + 9.0f * glad );
    quadEars( c, P, sad ? 1.0f : 0.0f, w.m_ballFlying ? 1.0f : 0.0f );
    // a happy pant at a birdie
    if ( glad > 0.0f ) n[Q_HEAD].m_rot.x += 0.04f * std::sin( c.m_age * 18.0f );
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
enum MoleStateE : int { ML_HIDE = 0, ML_PEEK, ML_UP, ML_CLAP, ML_SAD };

void buildMoleI( ModelS &m )
{
    const Color fur = { 96, 86, 112, 255 }, light = { 150, 138, 160, 255 }, pink = { 255, 176, 180, 255 };
    m.m_outline = 0.003f;
    m.m_shadow = 0.0f;
    {
        Sculpt s;   // a soft pear: the body rising out of the hill
        s.ellipsoid( { 0.0f, 0.0f, 0.0f }, { 0.072f, 0.1f, 0.066f }, fur, 0.0f );
        s.ellipsoid( { 0.0f, 0.07f, 0.01f }, { 0.06f, 0.06f, 0.058f }, fur, 0.04f );
        s.paint( { 0.0f, 0.0f, 0.06f }, { 0.05f, 0.08f, 0.04f }, light, 0.5f );
        m.add( -1, s, {}, {}, 30 );
    }
    {
        Sculpt s;   // the head with its long pink snout
        s.ellipsoid( { 0.0f, 0.025f, 0.012f }, { 0.056f, 0.052f, 0.056f }, fur, 0.0f );
        s.cone( { 0.0f, 0.012f, 0.05f }, { 0.0f, 0.008f, 0.1f }, 0.022f, 0.014f, pink, 0.012f );
        s.ellipsoid( { 0.0f, 0.012f, 0.108f }, { 0.019f, 0.016f, 0.014f }, { 255, 150, 170, 255 }, 0.004f );
        s.paint( { 0.0f, 0.012f, 0.112f }, { 0.012f, 0.01f, 0.01f }, { 230, 110, 140, 255 }, 0.3f );
        s.paint( { 0.0f, 0.005f, 0.05f }, { 0.04f, 0.03f, 0.03f }, light, 0.5f );
        for ( float sd : { 1.0f, -1.0f } ) s.paint( { sd * 0.036f, 0.006f, 0.04f }, { 0.012f, 0.009f, 0.012f }, { 255, 150, 170, 150 }, 0.5f );
        m.add( MO_BODY, s, { 0.0f, 0.1f, 0.0f }, {}, 30 );
    }
    for ( float sd : { 1.0f, -1.0f } )
    {
        Sculpt s;   // big pink spade hands with little white claws
        s.cone( {}, { 0.0f, -0.035f, 0.008f }, 0.013f, 0.014f, fur, 0.0f );
        s.ellipsoid( { 0.0f, -0.05f, 0.014f }, { 0.024f, 0.022f, 0.01f }, pink, 0.01f );
        for ( int k = -1; k <= 1; ++k ) s.ellipsoid( { 0.011f * k, -0.072f, 0.016f }, { 0.0045f, 0.009f, 0.0045f }, { 252, 246, 236, 255 }, 0.003f );
        m.add( MO_BODY, s, { sd * 0.066f, 0.03f, 0.04f }, {}, 18 );
    }
    m.eyes( MO_HEAD, { 0.031f, 0.044f, 0.052f }, 0.0085f, 0.5f );
}

void updateMoleI( CritterS &c, float dt, WorldS &w )
{
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 1.0f, 5.0f ), c.m_aux[0] = -0.3f;
    poseRest( c, dt );
    const bool danger = ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 16.0f ) || ( w.m_since < 1.0f && dist2( w.m_ball, c.m_pos ) < 12.0f );
    float      y = -0.3f, handRot = 0.0f, handSwing = 0.0f, headY = 0.0f, headX = 0.0f, lean = 0.0f;
    c.m_wait -= dt;
    // a happy reaction overrides: a birdie is clapped (and jumped for)
    if ( c.m_state != ML_CLAP && w.m_cheer > 0.0f && !danger ) c.m_state = ML_CLAP, c.m_t = 0.0f;
    if ( c.m_state != ML_SAD && c.m_state != ML_CLAP && w.m_sad > 0.0f && !danger ) c.m_state = ML_SAD, c.m_t = 0.0f;
    switch ( c.m_state )
    {
    case ML_HIDE:
        y = -0.3f;
        if ( c.m_wait <= 0.0f && !danger && w.m_since > 1.5f ) c.m_state = ML_PEEK, c.m_wait = c.m_rng.range( 2.0f, 3.5f ), c.m_t = 0.0f;
        break;
    case ML_PEEK:
        y = -0.02f;
        headY = 0.6f * std::sin( c.m_age * 1.8f );
        headX = -0.1f + 0.1f * std::sin( c.m_age * 3.3f );
        if ( danger ) c.m_state = ML_HIDE, c.m_wait = 7.0f;
        else if ( c.m_wait <= 0.0f )
        {
            if ( c.m_rng.below( 3 ) ) c.m_state = ML_UP, c.m_wait = c.m_rng.range( 3.0f, 6.0f );
            else c.m_state = ML_HIDE, c.m_wait = c.m_rng.range( 3.0f, 7.0f );
        }
        break;
    case ML_UP:
        y = 0.07f;
        headY = 0.8f * std::sin( c.m_age * 1.2f );
        headX = -0.15f + 0.05f * std::sin( c.m_age * 2.0f );
        handSwing = 0.15f * std::sin( c.m_age * 3.0f );
        if ( danger ) c.m_state = ML_HIDE, c.m_wait = 7.0f;
        else if ( c.m_wait <= 0.0f ) c.m_state = ML_HIDE, c.m_wait = c.m_rng.range( 3.0f, 7.0f );
        break;
    case ML_CLAP:
        y = 0.09f;
        headX = -0.25f;
        handRot = c.m_t < 0.4f ? c.m_t / 0.4f : 1.0f;
        if ( w.m_cheer <= 0.0f )
        {
            c.m_state = ML_UP;
            c.m_wait = 1.5f;
        }
        else if ( w.m_cheer > 3.6f && c.m_t > 0.5f && c.m_t < 2.6f )
        {
            // the birdie's jump: up out of the hill, arms high
            y = 0.09f + 0.26f * std::fabs( std::sin( ( c.m_t - 0.5f ) * Pi / 0.7f ) );
            handRot = 2.0f;
        }
        break;
    case ML_SAD:
        y = 0.0f;
        headX = 0.45f;
        lean = 0.2f;
        headY = 0.3f * std::sin( c.m_age * 1.4f );
        if ( w.m_sad <= 0.0f ) c.m_state = ML_HIDE, c.m_wait = 2.0f;
        break;
    default: break;
    }
    // up with a little overshoot (anticipation down first), down quickly
    const float prev = c.m_aux[0];
    c.m_aux[1] += ( ( y - c.m_aux[0] ) * 260.0f - c.m_aux[1] * 22.0f ) * dt;
    c.m_aux[0] += c.m_aux[1] * dt;
    if ( y < prev - 0.05f ) c.m_aux[0] = approach( prev, y, 14.0f, dt ), c.m_aux[1] = 0.0f;
    c.m_pos.y = w.ground( c.m_pos.x, c.m_pos.z );
    c.m_pitch = 0.0f;
    NodeS      *n = c.m_pose;
    const float br = std::sin( c.m_breath * 4.0f );
    n[MO_BODY].m_pos.y = c.m_aux[0];
    n[MO_BODY].m_rot.x = 0.08f + lean;
    n[MO_BODY].m_scale = { 1.0f + 0.02f * br, 1.0f + 0.025f * br, 1.0f };
    n[MO_HEAD].m_rot = { headX - c.m_aux[1] * 0.03f, headY, 0.0f };
    const float bl = c.m_blink < 0.0f ? 0.12f : 1.0f;
    n[MO_EYEL].m_scale.y = n[MO_EYER].m_scale.y = bl;
    // hands: at rest by the sides; clapping meets them in front of the chest
    const float cl = 0.5f + 0.5f * std::sin( c.m_age * 14.0f );
    n[MO_HANDL].m_rot = { -1.0f * std::min( handRot, 1.0f ) + handSwing - 0.2f, 0.0f, -0.3f - std::min( handRot, 1.0f ) * ( -0.2f + 0.75f * cl ) };
    n[MO_HANDR].m_rot = { -1.0f * std::min( handRot, 1.0f ) - handSwing - 0.2f, 0.0f, 0.3f + std::min( handRot, 1.0f ) * ( -0.2f + 0.75f * cl ) };
    if ( handRot > 1.5f )
    {
        n[MO_HANDL].m_rot = { -0.3f, 0.0f, -2.5f };
        n[MO_HANDR].m_rot = { -0.3f, 0.0f, 2.5f };
    }
    if ( c.m_state == ML_SAD ) n[MO_HANDL].m_rot.x = n[MO_HANDR].m_rot.x = -1.4f;   // hands over the eyes... nearly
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

const QuadP &dachshundQuad() { return dachshundP(); }
const QuadP &hedgehogQuad() { return hedgehogP(); }
void hedgehogCoat( Sculpt &s, const QuadP &p ) { hedgehogBody( s, p ); }

}   // namespace evergreen
