/**
 * @file Critter_Wild.cpp
 * @brief The landscapes' own four-legged animals: the roe deer and its fawn at the forest edge (park, autumn woods),
 *        the fox in the dunes (links), the sheep and lambs and the whistling marmots of the alpine meadow, and the
 *        orchard's cat on its bench. All on the toy quadruped (CritterQuad.h).
 * @author Rene Weller
 */
#include "CritterQuad.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

// ---- Deer --------------------------------------------------------------------------------------------------------

QuadP deerP( bool fawn )
{
    QuadP q;
    q.m_body = { 0.09f, 0.1f, 0.19f };
    q.m_chest = 1.05f;
    q.m_fur = fawn ? Color{ 206, 128, 72, 255 } : Color{ 200, 134, 80, 255 };
    q.m_belly = { 255, 242, 222, 255 };
    q.m_inner = { 255, 206, 196, 255 };
    q.m_nose = { 52, 40, 40, 255 };
    q.m_blush = { 255, 150, 140, 90 };
    q.m_head = fawn ? Vector3{ 0.078f, 0.072f, 0.08f } : Vector3{ 0.07f, 0.066f, 0.078f };
    q.m_neckY = 0.45f, q.m_neckZ = 0.75f, q.m_neckLen = fawn ? 0.13f : 0.17f;
    q.m_muzzle = 1.35f, q.m_muzzleW = 0.8f, q.m_cheek = 0.25f;
    q.m_ear = EarE::ROUND, q.m_earR = { 0.036f, 0.075f, 0.012f }, q.m_earX = 0.62f, q.m_earTilt = 0.75f;
    q.m_twoSeg = true, q.m_legUp = fawn ? 0.15f : 0.16f, q.m_legLow = fawn ? 0.16f : 0.17f, q.m_legR = 0.021f, q.m_pawR = 0.017f;
    q.m_paw = { 70, 52, 44, 255 };
    q.m_hipX = 0.55f, q.m_hipFore = 0.65f, q.m_hipHind = 0.7f;
    q.m_tail = TailE::FLAT, q.m_tailLen = 0.07f, q.m_tailTip = { 255, 252, 246, 255 };
    q.m_eye = fawn ? 0.3f : 0.26f, q.m_eyeX = 0.55f, q.m_eyeY = 0.2f;
    q.m_stride = 0.42f, q.m_sitPitch = 0.3f, q.m_outline = 0.006f;
    return q;
}

const QuadP &deerAdult()
{
    static const QuadP p = deerP( false );
    return p;
}

const QuadP &deerFawn()
{
    static const QuadP p = deerP( true );
    return p;
}

/** @brief The fawn's white spots. */
void fawnBody( Sculpt &s, const QuadP &p )
{
    Rng r( 11 );
    for ( int i = 0; i < 18; ++i )
    {
        const float z = r.range( -0.8f, 0.7f ), x = ( i % 2 ? 1.0f : -1.0f ) * r.range( 0.35f, 0.8f );
        const float y = std::sqrt( std::max( 0.05f, 1.0f - x * x - z * z ) );
        s.paint( { x * p.m_body.x, y * p.m_body.y, z * p.m_body.z }, { 0.012f, 0.012f, 0.012f }, { 255, 248, 236, 255 }, 0.3f );
    }
}

enum DeerStateE : int { DR_GRAZE = 0, DR_WALK, DR_ALERT, DR_FLEE, DR_BACK };

void buildDeerI( ModelS &m ) { buildQuad( m, deerAdult() ); }

void updateDeerI( CritterS &c, float dt, WorldS &w )
{
    const QuadP &P = c.m_variant == 1 ? deerFawn() : deerAdult();
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 2.0f, 6.0f );
    poseRest( c, dt );
    c.m_wait -= dt;
    GaitE gait = GaitE::WALK;
    float graze = 0.0f, alert = 0.0f;
    switch ( c.m_state )
    {
    case DR_GRAZE:
        hopRest( c, dt );
        c.m_gait = approach( c.m_gait, 0.0f, 4.0f, dt );
        graze = std::sin( c.m_age * 0.25f + c.m_aux[3] ) > -0.4f ? 1.0f : 0.0f;
        if ( graze < 0.5f ) headIdle( c, dt, 0.7f );
        if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 70.0f ) c.m_state = DR_ALERT, c.m_wait = 4.0f;
        if ( c.m_wait <= 0.0f )
        {
            Vector3 t;
            if ( pickNear( c, w, 0.6f, 1.8f, t ) ) c.m_target = t, c.m_state = DR_WALK;
            c.m_wait = c.m_rng.range( 4.0f, 9.0f );
        }
        break;
    case DR_WALK:
        if ( walkTowards( c, w, c.m_target, dt, 0.35f, P.m_stride, 1.5f ) ) c.m_state = DR_GRAZE;
        headIdle( c, dt, 0.3f );
        break;
    case DR_ALERT:
        alert = 1.0f;
        hopRest( c, dt );
        c.m_gait = approach( c.m_gait, 0.0f, 6.0f, dt );
        if ( w.m_ballFlying ) watchPoint( c, headAt( c, 0.7f ), w.m_ball, dt, 1.3f, 1.0f );
        else headIdle( c, dt, 0.6f );
        if ( c.m_wait <= 0.0f && !w.m_ballFlying ) c.m_state = DR_GRAZE, c.m_wait = 3.0f;
        break;
    case DR_FLEE:
        // big bounds, the white tail up
        alert = 1.0f;
        if ( hopTowards( c, w, c.m_target, dt, 1.6f, 0.55f, 0.32f ) ) c.m_state = DR_ALERT, c.m_wait = 5.0f, c.m_aux[0] = 1.0f;
        break;
    case DR_BACK:
        if ( walkTowards( c, w, c.m_home, dt, 0.5f, P.m_stride, 2.0f ) ) c.m_state = DR_GRAZE;
        break;
    default: break;
    }
    if ( c.m_state == DR_GRAZE && c.m_aux[0] > 0.0f && dist2( c.m_pos, c.m_home ) > 2.0f ) c.m_state = DR_BACK, c.m_aux[0] = 0.0f;
    // the fawn keeps close to its mother
    if ( c.m_variant == 1 && w.m_all )
        for ( const CritterS &o : *w.m_all )
            if ( o.m_kind == CritterKindE::DEER && o.m_variant == 0 && c.m_state == DR_GRAZE && dist2( o.m_pos, c.m_pos ) > 4.0f ) c.m_target = o.m_pos, c.m_state = DR_WALK;
    settle( c, w );
    const bool hop = c.m_state == DR_FLEE || ( w.m_cheer > 0.0f && c.m_state != DR_WALK );
    if ( w.m_cheer > 0.0f && c.m_state == DR_GRAZE )
    {
        // a birdie: a little prance on the spot
        const float u = std::fmod( c.m_age * 1.3f, 1.0f );
        c.m_airK = u < 0.5f ? u / 0.5f : -1.0f;
        c.m_crouch = u >= 0.5f ? std::sin( Pi * ( u - 0.5f ) / 0.5f ) * 0.5f : 0.0f;
        c.m_pos.y += u < 0.5f ? 0.08f * c.m_scale * std::sin( Pi * u / 0.5f ) : 0.0f;
        graze = 0.0f;
    }
    poseQuad( c, P, hop ? GaitE::HOP : gait );
    followThrough( c, dt, 9.0f );
    NodeS *n = c.m_pose;
    if ( graze > 0.0f )
    {
        // head down to the grass, the jaw working
        c.m_headPitch = approach( c.m_headPitch, 0.0f, 3.0f, dt );
        n[Q_HEAD].m_rot.x += 1.5f;
        n[Q_HEAD].m_rot.y = 0.1f * std::sin( c.m_age * 0.8f );
        n[Q_HEAD].m_scale.y = 1.0f + 0.02f * std::sin( c.m_age * 9.0f );
        n[Q_BODY].m_rot.x += 0.12f;
    }
    const bool sad = w.m_sad > 0.0f;
    quadEars( c, P, sad ? 0.6f : 0.0f, alert );
    quadTail( c, P, alert > 0.0f ? 0.9f : 0.0f, 0.0f, 0.0f );
    if ( std::fmod( c.m_age + c.m_aux[3], 4.0f ) < 0.25f ) n[Q_TAIL].m_rot.y += 0.4f * std::sin( c.m_age * 30.0f );   // a flick
}

void eventDeerI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    const float d = dist2( e.m_pos, c.m_pos );
    if ( e.m_kind == DecorEventE::SHOT_STRUCK && d < 70.0f && c.m_state == DR_GRAZE ) c.m_state = DR_ALERT, c.m_wait = 4.0f;
    if ( e.m_kind == DecorEventE::BALL_LANDED && d < 16.0f && c.m_state != DR_FLEE )
    {
        const float dx = c.m_pos.x - e.m_pos.x, dz = c.m_pos.z - e.m_pos.z, l = std::max( std::hypot( dx, dz ), 0.1f );
        for ( float len : { 8.0f, 5.0f, 3.0f } )
        {
            const float x = c.m_pos.x + dx / l * len, z = c.m_pos.z + dz / l * len;
            if ( w.walkable( x, z ) )
            {
                c.m_target = { x, 0.0f, z };
                c.m_state = DR_FLEE;
                return;
            }
        }
    }
}

// ---- Fox ---------------------------------------------------------------------------------------------------------

const QuadP &foxP()
{
    static const QuadP p = []
    {
        QuadP q;
        q.m_body = { 0.05f, 0.054f, 0.11f };
        q.m_fur = { 240, 122, 48, 255 };
        q.m_belly = { 255, 248, 236, 255 };
        q.m_inner = { 255, 236, 220, 255 };
        q.m_nose = { 40, 30, 30, 255 };
        q.m_head = { 0.056f, 0.05f, 0.054f };
        q.m_neckY = 0.55f, q.m_neckZ = 0.9f;
        q.m_muzzle = 1.5f, q.m_muzzleW = 0.7f, q.m_cheek = 0.8f;
        q.m_ear = EarE::POINTED, q.m_earR = { 0.024f, 0.052f, 0.008f }, q.m_earX = 0.55f, q.m_earTilt = 0.3f;
        q.m_twoSeg = true, q.m_legUp = 0.05f, q.m_legLow = 0.05f, q.m_legR = 0.012f, q.m_pawR = 0.014f;
        q.m_paw = { 70, 46, 40, 255 };
        q.m_hipX = 0.55f, q.m_hipFore = 0.65f, q.m_hipHind = 0.66f;
        q.m_tail = TailE::BRUSH, q.m_tailLen = 0.26f, q.m_tailTip = { 255, 252, 246, 255 };
        q.m_eye = 0.25f, q.m_eyeX = 0.48f, q.m_eyeY = 0.18f, q.m_iris = { 70, 44, 20, 255 };
        q.m_stride = 0.2f, q.m_sitPitch = 0.65f, q.m_outline = 0.0034f;
        return q;
    }();
    return p;
}

/** @brief The fox's dark ear backs. */
void foxHead( Sculpt &s, const QuadP &p )
{
    const Vector3 hc = quadHeadCentre( p );
    for ( float sd : { 1.0f, -1.0f } ) s.paint( { sd * p.m_head.x * 0.5f, hc.y - p.m_head.y * 0.2f, hc.z + p.m_head.z * 0.6f }, { p.m_head.x * 0.4f, p.m_head.y * 0.4f, p.m_head.z * 0.4f }, p.m_belly, 0.45f );
}

enum FoxStateE : int { FX_TROT = 0, FX_SIT, FX_POUNCE, FX_RUN };

void buildFoxI( ModelS &m ) { buildQuad( m, foxP(), &foxHead ); }

void updateFoxI( CritterS &c, float dt, WorldS &w )
{
    const QuadP &P = foxP();
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 1.0f, 4.0f ), c.m_state = FX_SIT;
    poseRest( c, dt );
    c.m_wait -= dt;
    GaitE gait = GaitE::TROT;
    float sniff = 0.0f, alert = 0.0f;
    switch ( c.m_state )
    {
    case FX_TROT:
        c.m_sit = approach( c.m_sit, 0.0f, 8.0f, dt );
        sniff = 0.3f;
        if ( walkTowards( c, w, c.m_target, dt, 0.9f, P.m_stride * 1.4f, 3.0f ) || c.m_wait < -10.0f )
        {
            c.m_state = c.m_rng.below( 2 ) ? FX_POUNCE : FX_SIT;
            c.m_t = 0.0f;
            c.m_wait = c.m_rng.range( 3.0f, 7.0f );
        }
        break;
    case FX_RUN:
        c.m_sit = approach( c.m_sit, 0.0f, 8.0f, dt );
        alert = 1.0f;
        if ( walkTowards( c, w, c.m_target, dt, 2.6f, P.m_stride * 2.0f, 6.0f ) ) c.m_state = FX_SIT, c.m_wait = 4.0f;
        break;
    case FX_SIT:
        c.m_gait = approach( c.m_gait, 0.0f, 6.0f, dt );
        c.m_sit = approach( c.m_sit, 1.0f, 5.0f, dt );
        if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 70.0f ) watchPoint( c, headAt( c, 0.3f ), w.m_ball, dt, 1.2f, 1.5f ), alert = 1.0f;
        else headIdle( c, dt, 0.8f );
        if ( c.m_wait <= 0.0f && w.m_cheer <= 0.0f && w.m_sad <= 0.0f )
        {
            Vector3 t;
            if ( pickNear( c, w, 2.0f, 6.0f, t ) ) c.m_target = t, c.m_state = FX_TROT, c.m_wait = 0.0f;
            else c.m_wait = 2.0f;
        }
        break;
    case FX_POUNCE:
    {
        // the mouse jump: ears forward, a wiggle, up high and down nose first
        c.m_sit = approach( c.m_sit, 0.0f, 8.0f, dt );
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        const float t = c.m_t;
        alert = 1.0f;
        c.m_headPitch = approach( c.m_headPitch, 0.5f, 4.0f, dt );
        if ( t < 1.0f ) c.m_crouch = smooth01( t / 0.6f ), c.m_airK = -1.0f, c.m_pos.y += 0.0f;
        else if ( t < 1.6f )
        {
            const float k = ( t - 1.0f ) / 0.6f;
            c.m_crouch = 0.0f;
            c.m_airK = k;
            c.m_lift = 0.35f * std::sin( Pi * k );
            const float nx = c.m_pos.x + std::sin( c.m_yaw ) * 0.6f * dt / 0.6f, nz = c.m_pos.z + std::cos( c.m_yaw ) * 0.6f * dt / 0.6f;
            if ( w.walkable( nx, nz ) ) c.m_pos.x = nx, c.m_pos.z = nz;
        }
        else
        {
            c.m_airK = -1.0f;
            c.m_lift = 0.0f;
            c.m_crouch = std::max( 0.0f, 1.0f - ( t - 1.6f ) / 0.8f );
        }
        if ( t > 2.6f ) c.m_state = FX_SIT, c.m_wait = c.m_rng.range( 2.0f, 5.0f );
        break;
    }
    default: break;
    }
    if ( c.m_state != FX_POUNCE ) c.m_lift = 0.0f, c.m_airK = -1.0f;
    settle( c, w );
    if ( w.m_cheer > 0.0f && c.m_state == FX_SIT ) c.m_pos.y += 0.06f * c.m_scale * std::fabs( std::sin( c.m_age * 6.0f ) ), c.m_sit = approach( c.m_sit, 0.3f, 6.0f, dt );
    poseQuad( c, P, c.m_state == FX_POUNCE ? GaitE::HOP : gait );
    followThrough( c, dt, 10.0f );
    NodeS *n = c.m_pose;
    if ( c.m_state == FX_POUNCE && c.m_airK >= 0.0f )
    {
        n[Q_BODY].m_rot.x = -0.9f + 2.0f * c.m_airK;   // up, then nose down
        n[Q_FL].m_rot.x = n[Q_FR].m_rot.x = -1.4f * c.m_airK;
    }
    if ( sniff > 0.0f && c.m_gait > 0.5f ) n[Q_HEAD].m_rot.x += 0.25f + 0.1f * std::sin( c.m_age * 4.0f );
    const bool sad = w.m_sad > 0.0f && c.m_state == FX_SIT;
    if ( sad ) n[Q_HEAD].m_rot.x += 0.35f, n[Q_HEAD].m_rot.z = 0.2f;
    quadEars( c, P, sad ? 0.8f : 0.0f, alert );
    // the brush: wrapped round the feet when sitting, streaming level when trotting, swishing when glad
    const float glad = w.m_cheer > 0.0f ? 1.0f : 0.0f;
    quadTail( c, P, c.m_sit > 0.5f ? -0.5f : 0.05f + 0.2f * glad, 0.15f + 0.45f * glad, 3.0f + 8.0f * glad );
    if ( c.m_sit > 0.5f ) n[Q_TAIL].m_rot.y += 1.0f * c.m_sit, n[Q_TAIL2].m_rot.y += 0.9f * c.m_sit;
}

void eventFoxI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    const float d = dist2( e.m_pos, c.m_pos );
    if ( e.m_kind == DecorEventE::BALL_LANDED && d < 12.0f )
    {
        const float dx = c.m_pos.x - e.m_pos.x, dz = c.m_pos.z - e.m_pos.z, l = std::max( std::hypot( dx, dz ), 0.1f );
        for ( float len : { 9.0f, 5.0f, 3.0f } )
        {
            const float x = c.m_pos.x + dx / l * len, z = c.m_pos.z + dz / l * len;
            if ( w.walkable( x, z ) )
            {
                c.m_target = { x, 0.0f, z };
                c.m_state = FX_RUN;
                return;
            }
        }
    }
}

// ---- Sheep -------------------------------------------------------------------------------------------------------

QuadP sheepP( bool lamb )
{
    QuadP q;
    q.m_body = { 0.1f, 0.095f, 0.14f };
    q.m_chest = 1.0f;
    q.m_fur = lamb ? Color{ 255, 253, 248, 255 } : Color{ 250, 246, 236, 255 };
    q.m_belly = q.m_fur;
    q.m_inner = { 255, 196, 190, 255 };
    q.m_nose = { 120, 90, 90, 255 };
    q.m_blush = { 255, 150, 150, 140 };
    q.m_head = lamb ? Vector3{ 0.06f, 0.06f, 0.064f } : Vector3{ 0.052f, 0.056f, 0.064f };
    q.m_neckY = 0.45f, q.m_neckZ = 0.95f;
    q.m_muzzle = 1.0f, q.m_muzzleW = 1.0f, q.m_cheek = 0.4f;
    q.m_ear = EarE::SIDEWAYS, q.m_earR = { 0.016f, 0.042f, 0.008f };
    q.m_twoSeg = true, q.m_legUp = 0.055f, q.m_legLow = 0.055f, q.m_legR = 0.015f, q.m_pawR = 0.016f;
    q.m_paw = { 90, 78, 76, 255 };
    q.m_hipX = 0.5f, q.m_hipFore = 0.62f, q.m_hipHind = 0.6f;
    q.m_tail = TailE::PUFF, q.m_tailLen = 0.06f;
    q.m_eye = lamb ? 0.28f : 0.24f, q.m_eyeX = 0.5f, q.m_eyeY = 0.12f;
    q.m_stride = 0.2f, q.m_sitPitch = 0.3f, q.m_outline = 0.005f;
    return q;
}

const QuadP &sheepAdult()
{
    static const QuadP p = sheepP( false );
    return p;
}

const QuadP &sheepLamb()
{
    static const QuadP p = sheepP( true );
    return p;
}

/** @brief The fleece: a cloud of soft lumps over the body. */
void sheepBody( Sculpt &s, const QuadP &p )
{
    const Color wool = mixColor( p.m_fur, { 236, 226, 210, 255 }, 0.25f );
    Rng r( 5 );
    for ( int i = 0; i < 26; ++i )
    {
        const float y = 1.0f - 2.0f * ( i + 0.5f ) / 26.0f, rr = std::sqrt( std::max( 0.0f, 1.0f - y * y ) ), th = i * 2.399963f;
        const Vector3 d = { rr * std::cos( th ), y, rr * std::sin( th ) };
        if ( d.y < -0.6f ) continue;
        const float k = r.range( 0.032f, 0.045f );
        s.ellipsoid( { d.x * p.m_body.x, d.y * p.m_body.y, d.z * p.m_body.z }, { k, k, k }, i % 3 ? p.m_fur : wool, 0.018f );
    }
}

/** @brief A woolly topknot and the face's soft beige. */
void sheepHead( Sculpt &s, const QuadP &p )
{
    const Vector3 hc = quadHeadCentre( p );
    for ( int i = 0; i < 5; ++i )
    {
        const float a = i * 1.256f;
        s.ellipsoid( { std::sin( a ) * p.m_head.x * 0.35f, hc.y + p.m_head.y * 0.85f, hc.z - p.m_head.z * 0.1f + std::cos( a ) * p.m_head.z * 0.3f }, { 0.02f, 0.018f, 0.02f },
                     p.m_fur, 0.012f );
    }
    s.paint( hc + Vector3{ 0.0f, -p.m_head.y * 0.3f, p.m_head.z * 0.5f }, { p.m_head.x * 0.95f, p.m_head.y * 0.8f, p.m_head.z * 0.8f }, { 240, 216, 196, 255 }, 0.4f );
}

enum SheepStateE : int { SH_GRAZE = 0, SH_WALK, SH_LOOK, SH_SKIP };

void buildSheepI( ModelS &m ) { buildQuad( m, sheepAdult(), &sheepHead, &sheepBody ); }

void updateSheepI( CritterS &c, float dt, WorldS &w )
{
    const bool   lamb = c.m_variant == 1;
    const QuadP &P = lamb ? sheepLamb() : sheepAdult();
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 1.0f, 6.0f );
    poseRest( c, dt );
    c.m_wait -= dt;
    float graze = 0.0f;
    GaitE gait = GaitE::WALK;
    switch ( c.m_state )
    {
    case SH_GRAZE:
        hopRest( c, dt );
        c.m_gait = approach( c.m_gait, 0.0f, 4.0f, dt );
        graze = 1.0f;
        if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 50.0f ) c.m_state = SH_LOOK, c.m_wait = 3.0f;
        if ( c.m_wait <= 0.0f )
        {
            Vector3 t;
            if ( lamb && c.m_rng.below( 3 ) == 0 ) c.m_state = SH_SKIP, c.m_t = 0.0f;
            else if ( pickNear( c, w, 0.4f, 1.6f, t ) ) c.m_target = t, c.m_state = SH_WALK;
            c.m_wait = c.m_rng.range( 3.0f, 8.0f );
        }
        break;
    case SH_WALK:
        if ( walkTowards( c, w, c.m_target, dt, lamb ? 0.35f : 0.25f, P.m_stride, 1.6f ) ) c.m_state = SH_GRAZE;
        headIdle( c, dt, 0.3f );
        break;
    case SH_LOOK:
        hopRest( c, dt );
        c.m_gait = approach( c.m_gait, 0.0f, 6.0f, dt );
        if ( w.m_ballFlying ) watchPoint( c, headAt( c, 0.4f ), w.m_ball, dt, 1.1f, 0.8f );
        else headIdle( c, dt, 0.5f );
        if ( c.m_wait <= 0.0f ) c.m_state = SH_GRAZE, c.m_wait = c.m_rng.range( 2.0f, 5.0f );
        break;
    case SH_SKIP:
    {
        // a lamb's spring: all four feet off the ground at once
        const float u = std::fmod( c.m_t * 1.8f, 1.0f );
        c.m_airK = u < 0.55f ? u / 0.55f : -1.0f;
        c.m_lift = u < 0.55f ? 0.1f * std::sin( Pi * u / 0.55f ) : 0.0f;
        c.m_crouch = u >= 0.55f ? 0.6f * std::sin( Pi * ( u - 0.55f ) / 0.45f ) : 0.0f;
        gait = GaitE::HOP;
        if ( c.m_t > 2.2f ) c.m_state = SH_GRAZE, c.m_lift = 0.0f, c.m_airK = -1.0f;
        break;
    }
    default: break;
    }
    if ( w.m_cheer > 0.0f && c.m_state == SH_GRAZE )
    {
        const float u = std::fmod( c.m_age * 1.5f + c.m_aux[3], 1.0f );
        c.m_airK = u < 0.5f ? u / 0.5f : -1.0f;
        c.m_lift = u < 0.5f ? 0.06f * std::sin( Pi * u / 0.5f ) : 0.0f;
        gait = GaitE::HOP;
        graze = 0.0f;
    }
    settle( c, w );
    poseQuad( c, P, gait );
    followThrough( c, dt, 9.0f );
    NodeS *n = c.m_pose;
    if ( graze > 0.0f )
    {
        n[Q_HEAD].m_rot.x += 0.9f + 0.1f * std::sin( c.m_age * 0.6f );
        n[Q_HEAD].m_rot.y += 0.04f * std::sin( c.m_age * 8.0f );   // chewing
    }
    if ( w.m_sad > 0.0f ) n[Q_HEAD].m_rot.x += 0.25f;
    quadEars( c, P, w.m_sad > 0.0f ? 0.4f : 0.0f, c.m_state == SH_LOOK ? 1.0f : 0.0f );
    quadTail( c, P, 0.0f, 0.25f, 9.0f );
}

void eventSheepI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    const float d = dist2( e.m_pos, c.m_pos );
    if ( e.m_kind == DecorEventE::BALL_LANDED && d < 8.0f )
    {
        const float dx = c.m_pos.x - e.m_pos.x, dz = c.m_pos.z - e.m_pos.z, l = std::max( std::hypot( dx, dz ), 0.1f );
        const float x = c.m_pos.x + dx / l * 3.0f, z = c.m_pos.z + dz / l * 3.0f;
        if ( w.walkable( x, z ) ) c.m_target = { x, 0.0f, z }, c.m_state = SH_WALK;
    }
    if ( e.m_kind == DecorEventE::SHOT_STRUCK && d < 40.0f && c.m_state == SH_GRAZE ) c.m_state = SH_LOOK, c.m_wait = 3.0f;
}

// ---- Marmot ------------------------------------------------------------------------------------------------------

const QuadP &marmotP()
{
    static const QuadP p = []
    {
        QuadP q;
        q.m_body = { 0.06f, 0.066f, 0.08f };
        q.m_haunch = 0.055f;
        q.m_fur = { 178, 130, 88, 255 };
        q.m_belly = { 240, 214, 176, 255 };
        q.m_inner = { 200, 150, 120, 255 };
        q.m_nose = { 64, 46, 40, 255 };
        q.m_head = { 0.052f, 0.046f, 0.05f };
        q.m_neckY = 0.55f, q.m_neckZ = 0.85f;
        q.m_muzzle = 0.85f, q.m_muzzleW = 1.15f, q.m_cheek = 0.9f;
        q.m_ear = EarE::SMALL, q.m_earR = { 0.013f, 0.015f, 0.007f }, q.m_earX = 0.66f;
        q.m_twoSeg = false, q.m_legUp = 0.022f, q.m_legLow = 0.016f, q.m_legR = 0.013f, q.m_pawR = 0.014f;
        q.m_paw = { 96, 70, 54, 255 };
        q.m_hipX = 0.62f, q.m_hipFore = 0.62f, q.m_hipHind = 0.45f, q.m_hindFoot = 1.4f;
        q.m_tail = TailE::BRUSH, q.m_tailLen = 0.12f, q.m_tailC = { 120, 86, 60, 255 }, q.m_tailTip = { 70, 50, 40, 255 };
        q.m_eye = 0.27f, q.m_eyeX = 0.48f, q.m_eyeY = 0.2f;
        q.m_stride = 0.1f, q.m_sitPitch = 1.35f, q.m_upright = true, q.m_outline = 0.003f;
        return q;
    }();
    return p;
}

/** @brief The marmot's darker cap and light nose band. */
void marmotHead( Sculpt &s, const QuadP &p )
{
    const Vector3 hc = quadHeadCentre( p );
    s.paint( hc + Vector3{ 0.0f, p.m_head.y * 0.7f, p.m_head.z * 0.1f }, { p.m_head.x * 0.9f, p.m_head.y * 0.45f, p.m_head.z * 0.9f }, { 120, 86, 62, 255 }, 0.45f );
}

enum MarmotStateE : int { MM_WATCH = 0, MM_WHISTLE, MM_DOWN, MM_PEEK };

void buildMarmotI( ModelS &m ) { buildQuad( m, marmotP(), &marmotHead ); }

void updateMarmotI( CritterS &c, float dt, WorldS &w )
{
    const QuadP &P = marmotP();
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 2.0f, 5.0f ), c.m_sit = 1.0f;
    poseRest( c, dt );
    c.m_wait -= dt;
    float sink = 0.0f, whistle = 0.0f;
    switch ( c.m_state )
    {
    case MM_WATCH:
        // the sentinel: up tall, looking about in slow turns
        c.m_sit = approach( c.m_sit, std::sin( c.m_age * 0.15f + c.m_aux[3] ) > -0.5f ? 1.0f : 0.0f, 3.0f, dt );
        if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 90.0f ) watchPoint( c, headAt( c, 0.25f ), w.m_ball, dt, 1.2f, 1.5f );
        else headIdle( c, dt, 1.0f );
        break;
    case MM_WHISTLE:
        c.m_sit = approach( c.m_sit, 1.0f, 10.0f, dt );
        whistle = std::max( 0.0f, std::sin( c.m_t * 9.0f ) );
        if ( c.m_t > 1.1f ) c.m_state = MM_DOWN, c.m_t = 0.0f, c.m_wait = c.m_rng.range( 4.0f, 7.0f );
        break;
    case MM_DOWN:
        sink = smooth01( c.m_t / 0.3f );
        c.m_visible = sink < 0.98f;
        if ( c.m_wait <= 0.0f && !w.m_ballFlying && w.m_since > 2.0f ) c.m_state = MM_PEEK, c.m_t = 0.0f, c.m_visible = true;
        break;
    case MM_PEEK:
        sink = 1.0f - smooth01( c.m_t / 1.2f ) * 0.9f;
        c.m_sit = 1.0f;
        if ( c.m_t > 1.2f ) c.m_state = MM_WATCH, c.m_wait = 3.0f;
        break;
    default: break;
    }
    hopRest( c, dt );
    settle( c, w );
    if ( w.m_cheer > 0.0f && c.m_state == MM_WATCH ) c.m_pos.y += 0.05f * c.m_scale * std::fabs( std::sin( c.m_age * 7.0f ) );
    c.m_pos.y -= sink * 0.2f * c.m_scale;
    poseQuad( c, P, GaitE::HOP );
    followThrough( c, dt );
    NodeS *n = c.m_pose;
    if ( whistle > 0.0f || c.m_state == MM_WHISTLE )
    {
        // the whistle: the head thrown up, the paws pressed to the chest, the body jolts
        n[Q_HEAD].m_rot.x -= 0.5f * whistle;
        n[Q_BODY].m_scale.y *= 1.0f + 0.06f * whistle;
    }
    if ( w.m_cheer > 0.0f && c.m_state == MM_WATCH )
    {
        const float s = 0.5f + 0.5f * std::sin( c.m_age * 14.0f );
        n[Q_FL].m_rot.z = -0.05f - 0.45f * s;
        n[Q_FR].m_rot.z = 0.05f + 0.45f * s;
    }
    if ( w.m_sad > 0.0f && c.m_state == MM_WATCH ) n[Q_HEAD].m_rot.x += 0.4f, n[Q_FL].m_rot.x += 0.4f, n[Q_FR].m_rot.x += 0.4f;
    quadEars( c, P, w.m_sad > 0.0f ? 0.4f : 0.0f, 0.0f );
    quadTail( c, P, -0.2f + 0.4f * c.m_sit, 0.1f, 4.0f );
}

void eventMarmotI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    const float d = dist2( e.m_pos, c.m_pos );
    if ( c.m_state != MM_WATCH ) return;
    if ( ( e.m_kind == DecorEventE::SHOT_STRUCK && d < 50.0f ) || ( e.m_kind == DecorEventE::BALL_LANDED && d < 15.0f ) )
    {
        c.m_state = MM_WHISTLE;
        c.m_t = 0.0f;
        w.sound( SoundE::CHIRP, c.m_pos, 1.0f );
    }
}

// ---- Cat ---------------------------------------------------------------------------------------------------------

const QuadP &catP()
{
    static const QuadP p = []
    {
        QuadP q;
        q.m_body = { 0.05f, 0.056f, 0.1f };
        q.m_fur = { 244, 160, 76, 255 };
        q.m_belly = { 255, 246, 232, 255 };
        q.m_inner = { 255, 190, 186, 255 };
        q.m_nose = { 240, 130, 140, 255 };
        q.m_head = { 0.058f, 0.05f, 0.05f };
        q.m_neckY = 0.55f, q.m_neckZ = 0.9f;
        q.m_muzzle = 0.6f, q.m_muzzleW = 1.05f, q.m_cheek = 0.9f;
        q.m_ear = EarE::POINTED, q.m_earR = { 0.021f, 0.036f, 0.008f }, q.m_earX = 0.56f, q.m_earTilt = 0.22f;
        q.m_twoSeg = true, q.m_legUp = 0.042f, q.m_legLow = 0.042f, q.m_legR = 0.011f, q.m_pawR = 0.013f;
        q.m_paw = { 255, 248, 238, 255 };
        q.m_hipX = 0.55f, q.m_hipFore = 0.66f, q.m_hipHind = 0.66f;
        q.m_tail = TailE::THIN, q.m_tailLen = 0.2f;
        q.m_eye = 0.31f, q.m_eyeX = 0.5f, q.m_eyeY = 0.17f, q.m_iris = { 60, 120, 50, 255 };
        q.m_stride = 0.14f, q.m_sitPitch = 0.75f, q.m_outline = 0.0032f;
        return q;
    }();
    return p;
}

/** @brief The tabby stripes. */
void catBody( Sculpt &s, const QuadP &p )
{
    for ( int i = 0; i < 5; ++i )
        s.paint( { 0.0f, p.m_body.y * 0.7f, p.m_body.z * ( 0.6f - 0.3f * i ) }, { p.m_body.x * 1.2f, p.m_body.y * 0.45f, 0.008f }, { 214, 120, 52, 255 }, 0.35f,
                 { -0.3f, 0.0f, 0.0f } );
}

void catHead( Sculpt &s, const QuadP &p )
{
    const Vector3 hc = quadHeadCentre( p );
    for ( int i = -1; i <= 1; ++i ) s.paint( hc + Vector3{ i * p.m_head.x * 0.22f, p.m_head.y * 0.85f, p.m_head.z * 0.3f }, { 0.005f, p.m_head.y * 0.3f, 0.012f }, { 214, 120, 52, 255 }, 0.35f );
}

enum CatStateE : int { CT_SIT = 0, CT_LOAF, CT_WASH, CT_STRETCH };

void buildCatI( ModelS &m ) { buildQuad( m, catP(), &catHead, &catBody ); }

void updateCatI( CritterS &c, float dt, WorldS &w )
{
    const QuadP &P = catP();
    const bool   bench = c.m_variant == 1;
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 3.0f, 8.0f ), c.m_sit = 1.0f;
    poseRest( c, dt );
    c.m_wait -= dt;
    float wash = 0.0f, stretch = 0.0f;
    switch ( c.m_state )
    {
    case CT_SIT:
        c.m_sit = approach( c.m_sit, 1.0f, 4.0f, dt );
        c.m_crouch = approach( c.m_crouch, 0.0f, 4.0f, dt );
        break;
    case CT_LOAF:
        c.m_sit = approach( c.m_sit, 0.0f, 3.0f, dt );
        c.m_crouch = approach( c.m_crouch, 1.0f, 3.0f, dt );
        break;
    case CT_WASH:
        c.m_sit = approach( c.m_sit, 1.0f, 4.0f, dt );
        wash = smooth01( c.m_t / 0.4f ) * smooth01( ( 3.0f - c.m_t ) / 0.4f );
        if ( c.m_t > 3.0f ) c.m_state = CT_SIT;
        break;
    case CT_STRETCH:
        c.m_sit = approach( c.m_sit, 0.0f, 6.0f, dt );
        stretch = smooth01( c.m_t / 0.5f ) * smooth01( ( 2.0f - c.m_t ) / 0.5f );
        if ( c.m_t > 2.0f ) c.m_state = CT_SIT;
        break;
    default: break;
    }
    if ( c.m_wait <= 0.0f && w.m_cheer <= 0.0f )
    {
        const int r = c.m_rng.below( 4 );
        c.m_state = r == 0 ? CT_WASH : r == 1 ? CT_LOAF : r == 2 ? CT_STRETCH : CT_SIT;
        c.m_t = 0.0f;
        c.m_wait = c.m_rng.range( 5.0f, 10.0f );
    }
    if ( w.m_ballFlying && dist2( w.m_ball, c.m_pos ) < 70.0f ) watchPoint( c, headAt( c, 0.25f ), w.m_ball, dt, 1.3f, 0.0f );
    else headIdle( c, dt, 0.6f );
    if ( bench ) c.m_pos.y = c.m_home.y;
    else settle( c, w );
    if ( w.m_cheer > 0.0f ) c.m_pos.y += 0.04f * c.m_scale * std::fabs( std::sin( c.m_age * 6.0f ) ), c.m_sit = approach( c.m_sit, 0.0f, 6.0f, dt ), c.m_crouch = 0.0f;
    poseQuad( c, P, GaitE::WALK );
    followThrough( c, dt, 10.0f );
    NodeS *n = c.m_pose;
    // the slow, friendly cat blink
    const float blinkT = std::fmod( c.m_age * 0.18f + c.m_aux[3], 1.0f );
    const float shut = blinkT < 0.1f ? std::sin( Pi * blinkT / 0.1f ) : 0.0f;
    n[Q_EYEL].m_scale.y = n[Q_EYER].m_scale.y = std::min( n[Q_EYEL].m_scale.y, 1.0f - 0.9f * shut );
    if ( c.m_state == CT_LOAF ) n[Q_EYEL].m_scale.y = n[Q_EYER].m_scale.y = 0.35f;   // dozing
    if ( wash > 0.0f )
    {
        // a fore paw up to the face, the head dipping to lick it
        n[Q_FL].m_rot.x = lerpf( n[Q_FL].m_rot.x, -1.2f + P.m_sitPitch, wash );
        n[Q_FLL].m_rot.x = 1.6f * wash;
        n[Q_HEAD].m_rot.x += 0.35f * wash + 0.12f * wash * std::sin( c.m_age * 9.0f );
        n[Q_HEAD].m_rot.y = 0.3f * wash;
    }
    if ( stretch > 0.0f )
    {
        // the stretch: fore paws far forward, chest down, bottom up
        n[Q_BODY].m_rot.x += 0.35f * stretch;
        n[Q_FL].m_rot.x = n[Q_FR].m_rot.x = -1.0f * stretch;
        n[Q_BODY].m_pos.y -= 0.015f * stretch;
    }
    if ( c.m_state == CT_LOAF )
    {
        // the loaf: paws tucked under
        for ( int i = 0; i < 4; ++i ) n[Q_FL + i].m_scale = { 1.0f, 1.0f - 0.8f * c.m_crouch, 1.0f };
        n[Q_BODY].m_pos.y -= P.legLen() * 0.8f * c.m_crouch;
    }
    const bool sad = w.m_sad > 0.0f;
    quadEars( c, P, sad ? 0.7f : 0.0f, w.m_ballFlying ? 1.0f : 0.0f );
    // the tail: curled round when sitting, the tip flicking; straight up when glad
    const float glad = w.m_cheer > 0.0f ? 1.0f : 0.0f;
    const float flick = std::sin( c.m_age * 2.6f + c.m_aux[3] );
    quadTail( c, P, glad > 0.0f ? 1.4f : sad ? -0.5f : -0.3f * c.m_sit, 0.08f, 2.0f );
    if ( glad <= 0.0f ) n[Q_TAIL].m_rot.y += 0.9f * c.m_sit, n[Q_TAIL2].m_rot.y += 0.8f * c.m_sit + 0.35f * flick;
    else n[Q_TAIL2].m_rot.x -= 0.6f;   // the tip hooked over like a question mark
}

void eventCatI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    (void)w;
    if ( e.m_kind == DecorEventE::SHOT_STRUCK && dist2( e.m_pos, c.m_pos ) < 40.0f && c.m_state == CT_LOAF ) c.m_state = CT_SIT, c.m_t = 0.0f;
}

}   // namespace

void buildCritterVariant( ModelS &m, CritterKindE k, int v )
{
    if ( k == CritterKindE::SHEEP && v == 1 ) buildQuad( m, sheepLamb(), &sheepHead, &sheepBody );
    else if ( k == CritterKindE::DEER && v == 1 ) buildQuad( m, deerFawn(), nullptr, &fawnBody );
    else kindOps( k ).m_build( m );
}

#define EVERGREEN_WRAP( N )                                                                                    \
    void build##N( ModelS &m ) { build##N##I( m ); }                                                           \
    void update##N( CritterS &c, float dt, WorldS &w ) { update##N##I( c, dt, w ); }                           \
    void event##N( CritterS &c, const DecorEventS &e, WorldS &w ) { event##N##I( c, e, w ); }
EVERGREEN_WRAP( Deer )
EVERGREEN_WRAP( Fox )
EVERGREEN_WRAP( Sheep )
EVERGREEN_WRAP( Marmot )
EVERGREEN_WRAP( Cat )

const QuadP &foxQuad() { return foxP(); }
void foxFace( Sculpt &s, const QuadP &p ) { foxHead( s, p ); }
const QuadP &lambQuad() { return sheepLamb(); }
void sheepFleece( Sculpt &s, const QuadP &p ) { sheepBody( s, p ); }
void sheepFace( Sculpt &s, const QuadP &p ) { sheepHead( s, p ); }

}   // namespace evergreen
