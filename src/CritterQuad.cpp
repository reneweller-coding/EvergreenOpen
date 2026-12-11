/**
 * @file CritterQuad.cpp
 * @brief The quadrupeds' sculpted toy body and their shared posing (see CritterQuad.h).
 * @author Rene Weller
 */
#include "CritterQuad.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return the colour, or the fallback when its alpha is 0 */
Color orElse( Color c, Color fallback )
{
    return c.a == 0 ? fallback : c;
}

/** @return where the head's joint sits on the body */
Vector3 headJoint( const QuadP &p )
{
    const Vector3 nj = { 0.0f, p.m_body.y * p.m_neckY, p.m_body.z * p.m_neckZ };
    return p.m_neckLen > 0.0f ? nj + Vector3{ 0.0f, p.m_neckLen * 0.88f, p.m_neckLen * 0.42f } : nj;
}

}   // namespace

Vector3 quadHeadCentre( const QuadP &p )
{
    return { 0.0f, p.m_head.y * 0.25f, p.m_head.z * 0.5f };
}

void buildQuad( ModelS &m, const QuadP &p, void ( *headCb )( Sculpt &, const QuadP & ), void ( *bodyCb )( Sculpt &, const QuadP & ) )
{
    const Color   fur = p.m_fur, belly = p.m_belly, paw = orElse( p.m_paw, mixColor( fur, belly, 0.15f ) );
    const Vector3 B = p.m_body, H = p.m_head;
    m.m_outline = p.m_outline;
    m.m_shadow = std::max( B.x * 1.6f, B.z * 1.15f );
    // ---- the body: one soft shape, a chest, haunches, a neck, a light belly and bib
    {
        Sculpt s;
        s.ellipsoid( {}, B, fur, 0.0f );
        s.ellipsoid( { 0.0f, B.y * 0.12f, B.z * 0.48f }, B * ( 0.8f * p.m_chest ), fur, B.y * 0.6f );
        if ( p.m_haunch > 0.0f )
            for ( float sd : { 1.0f, -1.0f } )
                s.ellipsoid( { sd * B.x * 0.5f, -B.y * 0.05f, -B.z * 0.5f }, { p.m_haunch * 0.8f, p.m_haunch, p.m_haunch * 1.1f }, fur, B.y * 0.5f );
        const Vector3 hj = headJoint( p );
        if ( p.m_neckLen > 0.0f ) s.cone( { 0.0f, B.y * 0.35f, B.z * 0.62f }, hj, H.x * 0.8f, H.x * 0.52f, fur, B.y * 0.5f );
        else s.cone( { 0.0f, B.y * 0.15f, B.z * 0.55f }, hj, std::min( B.x, B.y ) * 0.75f, H.x * 0.55f, fur, B.y * 0.4f );
        s.paint( { 0.0f, -B.y * 0.8f, B.z * 0.15f }, { B.x * 0.7f, B.y * 0.65f, B.z * 0.9f }, belly, 0.45f );
        s.paint( { 0.0f, -B.y * 0.05f, B.z * 0.95f }, { B.x * 0.55f, B.y * 0.65f, B.z * 0.35f }, belly, 0.5f );
        if ( p.m_neckLen > 0.0f ) s.paint( hj - Vector3{ 0.0f, p.m_neckLen * 0.4f, -H.x * 0.35f }, { H.x * 0.45f, p.m_neckLen * 0.5f, H.x * 0.4f }, belly, 0.5f );
        if ( bodyCb ) bodyCb( s, p );
        m.add( -1, s, { 0.0f, p.bodyY(), 0.0f }, {}, 36 );
    }
    // ---- the head: big and round, a muzzle, cheeks, a nose, blush and a little mouth
    const Vector3 hc = quadHeadCentre( p );
    {
        Sculpt s;
        s.ellipsoid( hc, H, fur, 0.0f );
        if ( p.m_cheek > 0.0f )
            for ( float sd : { 1.0f, -1.0f } )
                s.ellipsoid( { sd * H.x * 0.48f, hc.y - H.y * 0.32f, hc.z + H.z * 0.28f }, H * ( 0.5f * p.m_cheek + 0.05f ), mixColor( fur, belly, 0.35f ), H.x * 0.4f );
        const Vector3 mc = { 0.0f, hc.y - H.y * 0.34f, hc.z + H.z * ( 0.55f + 0.22f * p.m_muzzle ) };
        const Vector3 mr = { H.x * 0.4f * p.m_muzzleW, H.y * 0.34f, H.z * 0.4f * p.m_muzzle };
        s.ellipsoid( mc, mr, mixColor( belly, fur, 0.1f ), H.x * 0.35f );
        const Vector3 nose = { 0.0f, mc.y + mr.y * 0.5f, mc.z + mr.z * 0.92f };
        s.ellipsoid( nose, { H.x * 0.15f, H.x * 0.105f, H.x * 0.1f }, p.m_nose, 0.002f );
        s.paint( mc, mr * 1.25f, belly, 0.4f );
        s.paint( nose, { H.x * 0.17f, H.x * 0.12f, H.x * 0.14f }, p.m_nose, 0.25f );
        s.paint( nose + Vector3{ -H.x * 0.05f, H.x * 0.05f, H.x * 0.05f }, { H.x * 0.05f, H.x * 0.035f, H.x * 0.05f }, mixColor( p.m_nose, WHITE, 0.6f ), 0.3f );
        if ( p.m_blush.a > 0 )
            for ( float sd : { 1.0f, -1.0f } )
            {
                Color b = p.m_blush;
                s.paint( { sd * H.x * 0.64f, hc.y - H.y * 0.22f, hc.z + H.z * 0.55f }, { H.x * 0.2f, H.y * 0.14f, H.z * 0.3f }, b, 0.55f );
            }
        // the mouth: a small soft line under the nose
        s.paint( { 0.0f, mc.y - mr.y * 0.35f, mc.z + mr.z * 0.8f }, { mr.x * 0.3f, mr.y * 0.07f, mr.z * 0.3f }, mixColor( p.m_nose, belly, 0.3f ), 0.35f );
        if ( headCb ) headCb( s, p );
        m.add( Q_BODY, s, headJoint( p ), {}, 36 );
    }
    // ---- ears
    for ( float sd : { 1.0f, -1.0f } )
    {
        Sculpt      s;
        const Vector3 e = p.m_earR;
        Vector3     pos = hc + Vector3{ sd * H.x * p.m_earX, H.y * 0.75f, -H.z * 0.12f };
        Vector3     rot = { 0.0f, 0.0f, -sd * p.m_earTilt };
        Vector3     scl = { 1, 1, 1 };
        const Color in = p.m_inner;
        switch ( p.m_ear )
        {
        case EarE::POINTED:
            s.cone( { 0.0f, e.x * 0.3f, 0.0f }, { 0.0f, e.y, 0.0f }, e.x, e.x * 0.16f, fur, 0.0f );
            s.paint( { 0.0f, e.y * 0.45f, e.x * 0.7f }, { e.x * 0.6f, e.y * 0.42f, e.x * 0.5f }, in, 0.4f );
            scl.z = e.z / e.x;
            break;
        case EarE::LONG:
            s.ellipsoid( { 0.0f, e.y * 0.5f, 0.0f }, { e.x, e.y * 0.55f, e.x }, fur, 0.0f );
            s.paint( { 0.0f, e.y * 0.5f, e.x * 0.8f }, { e.x * 0.62f, e.y * 0.48f, e.x * 0.5f }, in, 0.4f );
            scl.z = e.z / e.x;
            break;
        case EarE::FLOPPY:
            pos = hc + Vector3{ sd * H.x * 0.82f, H.y * 0.42f, -H.z * 0.1f };
            s.ellipsoid( { 0.0f, -e.y * 0.42f, 0.0f }, { e.z, e.y * 0.55f, e.x }, scaleColor( fur, 0.86f ), 0.0f );
            rot = { 0.0f, 0.0f, sd * p.m_earTilt };
            break;
        case EarE::SIDEWAYS:
            pos = hc + Vector3{ sd * H.x * 0.82f, H.y * 0.25f, -H.z * 0.15f };
            s.ellipsoid( { 0.0f, e.y * 0.5f, 0.0f }, { e.x, e.y * 0.55f, e.z }, fur, 0.0f );
            s.paint( { 0.0f, e.y * 0.5f, e.z * 0.8f }, { e.x * 0.6f, e.y * 0.45f, e.z * 0.7f }, in, 0.4f );
            rot = { 0.2f, 0.0f, -sd * 1.25f };
            break;
        case EarE::SMALL:
            pos = hc + Vector3{ sd * H.x * p.m_earX, H.y * 0.62f, -H.z * 0.1f };
            s.ellipsoid( { 0.0f, e.y * 0.35f, 0.0f }, { e.x, e.y * 0.55f, e.z }, fur, 0.0f );
            s.paint( { 0.0f, e.y * 0.35f, e.z * 0.9f }, { e.x * 0.6f, e.y * 0.4f, e.z * 0.6f }, in, 0.4f );
            break;
        default:
            s.ellipsoid( { 0.0f, e.y * 0.55f, 0.0f }, { e.x, e.y * 0.62f, e.z }, fur, 0.0f );
            s.paint( { 0.0f, e.y * 0.55f, e.z * 0.9f }, { e.x * 0.62f, e.y * 0.45f, e.z * 0.6f }, in, 0.4f );
            break;
        }
        const int i = m.add( Q_HEAD, s, pos, rot, 18 );
        m.m_nodes[static_cast<size_t>( i )].m_scale = scl;
    }
    // ---- the tail (two joints, for follow-through)
    {
        const float L = p.m_tailLen;
        const Color tc = orElse( p.m_tailC, fur ), tip = orElse( p.m_tailTip, tc );
        Sculpt      s, s2;
        Vector3     j2 = { 0.0f, 0.0f, -L * 0.5f };
        switch ( p.m_tail )
        {
        case TailE::PUFF: s.ellipsoid( { 0.0f, L * 0.05f, -L * 0.3f }, { L * 0.5f, L * 0.48f, L * 0.45f }, tc, 0.0f ); break;
        case TailE::BUSHY:
            j2 = { 0.0f, L * 0.72f, -L * 0.4f };
            s.tube( {}, { 0.0f, L * 0.08f, -L * 0.5f }, j2, L * 0.07f, L * 0.16f, L * 0.08f, tc, mixColor( tc, tip, 0.4f ), 8, 0.0f );
            s2.tube( {}, { 0.0f, L * 0.24f, -L * 0.02f }, { 0.0f, L * 0.26f, L * 0.2f }, L * 0.16f, L * 0.07f, L * 0.05f, mixColor( tc, tip, 0.4f ), tip, 6, 0.0f );
            break;
        case TailE::THIN:
            j2 = { 0.0f, L * 0.08f, -L * 0.48f };
            s.cone( {}, j2, L * 0.075f, L * 0.06f, tc, 0.0f );
            s2.cone( {}, { 0.0f, L * 0.05f, -L * 0.5f }, L * 0.06f, L * 0.03f, tip, 0.0f );
            break;
        case TailE::BRUSH:
            j2 = { 0.0f, -L * 0.14f, -L * 0.5f };
            s.tube( {}, { 0.0f, -L * 0.04f, -L * 0.28f }, j2, L * 0.06f, L * 0.13f, L * 0.04f, tc, tc, 6, 0.0f );
            s2.tube( {}, { 0.0f, -L * 0.02f, -L * 0.28f }, { 0.0f, -L * 0.02f, -L * 0.5f }, L * 0.13f, L * 0.035f, L * 0.03f, tc, tc, 6, 0.0f );
            s2.paint( { 0.0f, -L * 0.02f, -L * 0.48f }, { L * 0.2f, L * 0.2f, L * 0.14f }, tip, 0.3f );
            break;
        case TailE::FLAT:
            s.ellipsoid( { 0.0f, -L * 0.1f, -L * 0.25f }, { L * 0.32f, L * 0.48f, L * 0.16f }, tc, 0.0f, { 0.5f, 0.0f, 0.0f } );
            s.paint( { 0.0f, -L * 0.25f, -L * 0.36f }, { L * 0.3f, L * 0.4f, L * 0.12f }, tip, 0.3f );
            break;
        default: break;
        }
        const int t = s.empty() ? m.joint( Q_BODY, { 0.0f, B.y * 0.3f, -B.z * 0.92f } ) : m.add( Q_BODY, s, { 0.0f, B.y * 0.3f, -B.z * 0.9f }, {}, 26 );
        if ( s2.empty() ) m.joint( t, j2 );
        else m.add( t, s2, j2, {}, 22 );
    }
    // ---- legs: tapered, with real paws (and pads)
    const Color padC = mixColor( p.m_nose, { 250, 170, 170, 255 }, 0.5f );
    int         lower[4];
    for ( int i = 0; i < 4; ++i )
    {
        const bool  fore = i < 2;
        const float sd = ( i & 1 ) ? -1.0f : 1.0f;
        const float foot = fore ? 1.0f : p.m_hindFoot;
        Sculpt      up;
        const Vector3 hip = { sd * B.x * p.m_hipX, -B.y * 0.35f, fore ? B.z * p.m_hipFore : -B.z * p.m_hipHind };
        auto paws = [&]( Sculpt &s, float y )
        {
            s.ellipsoid( { 0.0f, y + p.m_pawR * 0.05f, p.m_pawR * 0.45f * foot }, { p.m_pawR, p.m_pawR * 0.62f, p.m_pawR * 1.2f * foot }, paw, p.m_legR * 0.7f );
            s.paint( { 0.0f, y - p.m_pawR * 0.55f, p.m_pawR * 0.45f * foot }, { p.m_pawR * 0.8f, p.m_pawR * 0.25f, p.m_pawR * foot }, padC, 0.4f );
        };
        if ( p.m_twoSeg )
        {
            up.cone( {}, { 0.0f, -p.m_legUp, 0.0f }, p.m_legR * 1.35f, p.m_legR, fur, 0.0f );
            if ( !fore && p.m_haunch <= 0.0f ) up.ellipsoid( { 0.0f, -p.m_legUp * 0.2f, -p.m_legR * 0.2f }, { p.m_legR * 1.5f, p.m_legR * 2.0f, p.m_legR * 1.7f }, fur, p.m_legR );
            m.add( Q_BODY, up, hip, {}, 18 );
            lower[i] = i;   // the lower leg is added below, in the node order
        }
        else
        {
            const float L = p.m_legUp + p.m_legLow;
            up.cone( {}, { 0.0f, -L, 0.0f }, p.m_legR * 1.3f, p.m_legR * 0.85f, fur, 0.0f );
            if ( !fore && p.m_haunch <= 0.0f ) up.ellipsoid( { 0.0f, -L * 0.2f, -p.m_legR * 0.2f }, { p.m_legR * 1.5f, p.m_legR * 2.0f, p.m_legR * 1.7f }, fur, p.m_legR );
            paws( up, -L );
            m.add( Q_BODY, up, hip, {}, 18 );
            lower[i] = -1;
        }
    }
    for ( int i = 0; i < 4; ++i )
    {
        const bool  fore = i < 2;
        const float foot = fore ? 1.0f : p.m_hindFoot;
        if ( lower[i] < 0 )
        {
            m.joint( Q_FL + i, { 0.0f, -( p.m_legUp + p.m_legLow ), 0.0f } );
            continue;
        }
        Sculpt lo;
        lo.cone( {}, { 0.0f, -p.m_legLow, 0.0f }, p.m_legR * 0.95f, p.m_legR * 0.78f, mixColor( fur, paw, 0.4f ), 0.0f );
        lo.ellipsoid( { 0.0f, -p.m_legLow + p.m_pawR * 0.05f, p.m_pawR * 0.45f * foot }, { p.m_pawR, p.m_pawR * 0.62f, p.m_pawR * 1.2f * foot }, paw, p.m_legR * 0.7f );
        lo.paint( { 0.0f, -p.m_legLow - p.m_pawR * 0.55f, p.m_pawR * 0.45f * foot }, { p.m_pawR * 0.8f, p.m_pawR * 0.25f, p.m_pawR * foot }, padC, 0.4f );
        m.add( Q_FL + i, lo, { 0.0f, -p.m_legUp, 0.0f }, {}, 18 );
    }
    // ---- big eyes, sitting on the head's surface
    const float ex = p.m_eyeX, ey = p.m_eyeY;
    const float er = std::min( H.x, H.y ) * p.m_eye;
    const float ez = H.z * std::sqrt( std::max( 0.08f, 1.0f - ex * ex - ey * ey ) );
    m.eyes( Q_HEAD, { H.x * ex, hc.y + H.y * ey, hc.z + ez - er * 0.42f }, er, std::asin( clampf( ex, 0.0f, 0.95f ) ) * 0.85f, p.m_iris );
}

void poseQuad( CritterS &c, const QuadP &p, GaitE gait )
{
    NodeS      *n = c.m_pose;
    const float sit = c.m_sit, phi = sit * p.m_sitPitch;
    const float L = p.legLen();
    float       bodyY = p.bodyY(), pitch = 0.0f, roll = 0.0f;
    float       th[4] = {}, kn[4] = {};
    // breathing: the chest swells a little (faster for the small ones)
    const float br = std::sin( c.m_breath * ( 2.0f * Pi ) * ( p.m_body.z < 0.08f ? 0.9f : 0.45f ) );
    n[Q_BODY].m_scale = { 1.0f + 0.03f * br, 1.0f + 0.035f * br, 1.0f };
    if ( gait == GaitE::HOP )
    {
        const float k = c.m_airK, air = k >= 0.0f ? std::sin( Pi * k ) : 0.0f;
        pitch = k >= 0.0f ? -0.38f * std::cos( Pi * k ) : 0.14f * c.m_crouch;
        bodyY -= c.m_crouch * L * 0.3f;
        bodyY += 0.0f;
        th[0] = th[1] = -1.0f * air + 0.35f * c.m_crouch;
        th[2] = th[3] = 0.95f * air - 0.45f * c.m_crouch;
        kn[0] = kn[1] = 0.35f * c.m_crouch + 0.3f * air;
        kn[2] = kn[3] = 0.6f * c.m_crouch;
    }
    else
    {
        const float amp = std::asin( clampf( 0.3f * p.m_stride / std::max( L, 0.01f ), 0.0f, 0.7f ) );
        // walk: a four-beat (FL, BR, FR, BL); trot: the diagonals together
        const float off[4] = { 0.0f, 0.5f, gait == GaitE::TROT ? 0.5f : 0.75f, gait == GaitE::TROT ? 0.0f : 0.25f };
        for ( int i = 0; i < 4; ++i )
        {
            float lift = 0.0f;
            th[i] = legCycle( c.m_phase + off[i], amp, lift ) * c.m_gait - 0.25f * lift * c.m_gait;
            kn[i] = ( i < 2 ? 0.9f : 1.0f ) * lift * c.m_gait;
        }
        const float s = std::sin( 2.0f * Pi * c.m_phase * 2.0f );
        bodyY += c.m_gait * L * ( gait == GaitE::TROT ? 0.07f * std::fabs( s ) : 0.035f * s * 0.5f );
        roll = 0.05f * c.m_gait * std::sin( 2.0f * Pi * c.m_phase );
        pitch = 0.03f * c.m_gait * std::sin( 2.0f * Pi * c.m_phase * 2.0f + 1.0f );
        bodyY -= c.m_crouch * L * 0.25f;
    }
    // sitting: on the haunches (dogs, cats, deer) or up on them (squirrels, rabbits, marmots)
    if ( sit > 0.001f )
    {
        const Vector3 h = { 0.0f, -p.m_body.y * 0.35f, -p.m_body.z * p.m_hipHind };
        const float   hipY = p.m_upright ? p.m_body.y * 0.25f + L * 0.1f : L * 0.42f;
        const float   sitY = hipY - ( h.y * std::cos( phi ) + h.z * std::sin( phi ) );
        bodyY = lerpf( bodyY, sitY, sit );
        pitch = lerpf( pitch, -phi, sit );
        const float thighW = p.m_upright ? -1.35f : -1.3f;   // the thighs forward along the ground
        for ( int i = 2; i < 4; ++i )
        {
            th[i] = lerpf( th[i], thighW + phi, sit );
            kn[i] = lerpf( kn[i], p.m_twoSeg ? 2.5f : 0.0f, sit );
        }
        for ( int i = 0; i < 2; ++i )
        {
            th[i] = lerpf( th[i], p.m_upright ? -0.75f + phi : phi, sit );
            kn[i] = lerpf( kn[i], p.m_upright ? 1.1f : 0.0f, sit );
        }
    }
    n[Q_BODY].m_pos.y = bodyY;
    n[Q_BODY].m_rot.x = pitch;
    n[Q_BODY].m_rot.z = roll;
    n[Q_HEAD].m_rot = { c.m_headPitch + phi * 0.9f - pitch * ( 1.0f - sit ) * 0.6f, c.m_headYaw, -roll * 0.6f };
    for ( int i = 0; i < 4; ++i )
    {
        n[Q_FL + i].m_rot.x = th[i];
        n[Q_FLL + i].m_rot.x = kn[i];
    }
    if ( p.m_upright && sit > 0.001f )
    {
        // fore paws together at the chest
        n[Q_FL].m_rot.z = -0.25f * sit;
        n[Q_FR].m_rot.z = 0.25f * sit;
    }
    const float bl = c.m_blink < 0.0f ? 0.1f : 1.0f;
    n[Q_EYEL].m_scale.y = n[Q_EYER].m_scale.y = bl;
}

void quadEars( CritterS &c, const QuadP &p, float droop, float alert )
{
    NodeS      *n = c.m_pose;
    const float tw = std::max( 0.0f, std::sin( c.m_age * 2.3f + c.m_aux[3] ) - 0.9f ) * 8.0f;   // a twitch now and then
    const bool  hang = p.m_ear == EarE::FLOPPY;
    for ( int s = 0; s < 2; ++s )
    {
        NodeS      &e = n[Q_EARL + s];
        const float sd = s == 0 ? 1.0f : -1.0f;
        if ( hang )
        {
            // floppy ears swing with the body and flap a little
            e.m_rot.x += c.m_spring * 1.4f - 0.3f * alert + 0.25f * droop;
            e.m_rot.z += sd * ( 0.15f * c.m_spring + 0.2f * droop ) + c.m_swing * 1.2f;
            continue;
        }
        e.m_rot.x += c.m_spring * 0.9f - 0.15f * alert + ( s == 0 ? tw * 0.25f : 0.0f ) + 0.5f * droop;
        e.m_rot.z += -sd * ( droop * 0.9f - alert * p.m_earTilt * 0.5f ) + c.m_swing * 0.8f + ( s == 1 ? -tw * 0.12f : 0.0f );
    }
}

void quadTail( CritterS &c, const QuadP &p, float up, float wag, float rate )
{
    NodeS      *n = c.m_pose;
    const float w = std::sin( c.m_age * rate );
    n[Q_TAIL].m_rot.x += up + c.m_spring * 0.7f + c.m_sit * p.m_sitPitch * 0.85f;   // up is meant in the world: sitting tips the body
    n[Q_TAIL].m_rot.y += wag * w + c.m_swing * 1.6f;
    n[Q_TAIL2].m_rot.x += c.m_spring * 0.6f + 0.05f * std::sin( c.m_age * 1.7f );
    n[Q_TAIL2].m_rot.y += wag * 0.7f * std::sin( c.m_age * rate - 0.9f ) + c.m_swing * 1.0f;
}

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

}   // namespace evergreen
