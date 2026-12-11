/**
 * @file Outfit.cpp
 * @brief The golfers' extra meshes (eyes, brows, headwear, glasses, ponytail, skirt).
 * @author Rene Weller
 */
#include "Outfit.h"

#include "MathUtil.h"
#include "MeshBuilder.h"

#include <cmath>
#include <utility>

namespace evergreen
{

namespace
{

/** @brief A triangle wound so that its front faces the way its normals point. */
void tri( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Vector3 na, Vector3 nb, Vector3 nc, Color col )
{
    const Vector3 fn = Vector3CrossProduct( b - a, c - a );
    if ( Vector3DotProduct( fn, na + nb + nc ) < 0.0f )
    {
        std::swap( b, c );
        std::swap( nb, nc );
    }
    mb.vertex( a, na, col ), mb.vertex( b, nb, col ), mb.vertex( c, nc, col );
}

/**
 * @brief A part of an ellipsoid with orthogonal semi-axes: from its pole (+ay, theta 0) down to thetaMax.
 * @param[in,out] mb        the builder
 * @param[in]     c         the middle
 * @param[in]     ax        a semi-axis
 * @param[in]     ay        the polar semi-axis
 * @param[in]     az        the third
 * @param[in]     col       the colour (a function of the ring for stripes: col2 on odd rings when given)
 * @param[in]     thetaMax  how far down from the pole (pi: all of it)
 * @param[in]     rings     rings
 * @param[in]     segs      segments round
 * @param[in]     inside    the normals point in (an inner lining)
 * @param[in]     col2      the odd rings' colour (alpha 0: none)
 */
void ellipsoid( MeshBuilder &mb, Vector3 c, Vector3 ax, Vector3 ay, Vector3 az, Color col, float thetaMax = Pi,
                int rings = 8, int segs = 18, bool inside = false, Color col2 = { 0, 0, 0, 0 } )
{
    const float lx = Vector3DotProduct( ax, ax ), ly = Vector3DotProduct( ay, ay ), lz = Vector3DotProduct( az, az );
    auto pt = [&]( float th, float ph ) { return c + ax * ( std::sin( th ) * std::cos( ph ) ) + ay * std::cos( th ) + az * ( std::sin( th ) * std::sin( ph ) ); };
    auto nm = [&]( float th, float ph )
    {
        const Vector3 n = ax * ( std::sin( th ) * std::cos( ph ) / lx ) + ay * ( std::cos( th ) / ly ) + az * ( std::sin( th ) * std::sin( ph ) / lz );
        return Vector3Normalize( n ) * ( inside ? -1.0f : 1.0f );
    };
    for ( int i = 0; i < rings; ++i )
    {
        const float t0 = thetaMax * i / rings, t1 = thetaMax * ( i + 1 ) / rings;
        const Color cc = ( col2.a > 0 && ( i % 2 ) ) ? col2 : col;
        for ( int j = 0; j < segs; ++j )
        {
            const float p0 = 2.0f * Pi * j / segs, p1 = 2.0f * Pi * ( j + 1 ) / segs;
            const Vector3 a = pt( t0, p0 ), b = pt( t0, p1 ), d = pt( t1, p0 ), e = pt( t1, p1 );
            if ( i > 0 ) tri( mb, a, b, e, nm( t0, p0 ), nm( t0, p1 ), nm( t1, p1 ), cc );
            tri( mb, a, e, d, nm( t0, p0 ), nm( t1, p1 ), nm( t1, p0 ), cc );
        }
    }
}

/** @brief An open band round the head (both sides), from y0 to y1, elliptic radii rx, rz about z = cz. */
void band( MeshBuilder &mb, float y0, float y1, float rx, float rz, float cz, Color col, int segs = 24 )
{
    for ( int j = 0; j < segs; ++j )
    {
        const float   p0 = 2.0f * Pi * j / segs, p1 = 2.0f * Pi * ( j + 1 ) / segs;
        const Vector3 a = { rx * std::sin( p0 ), y0, cz + rz * std::cos( p0 ) }, b = { rx * std::sin( p1 ), y0, cz + rz * std::cos( p1 ) };
        const Vector3 n0 = Vector3Normalize( { std::sin( p0 ) / rx, 0, std::cos( p0 ) / rz } ), n1 = Vector3Normalize( { std::sin( p1 ) / rx, 0, std::cos( p1 ) / rz } );
        const Vector3 a1 = { a.x, y1, a.z }, b1 = { b.x, y1, b.z };
        tri( mb, a, b, b1, n0, n1, n1, col );
        tri( mb, a, b1, a1, n0, n1, n0, col );
        const Color in = scaleColor( col, 0.8f );
        tri( mb, a, b1, b, n0 * -1.0f, n1 * -1.0f, n1 * -1.0f, in );
        tri( mb, a, a1, b1, n0 * -1.0f, n0 * -1.0f, n1 * -1.0f, in );
    }
}

/** @brief A peak in front of the head: from the brim's arc out and a little down, with a thickness. */
void peak( MeshBuilder &mb, const HeadShapeS &h, float rx, float rz, float cz, float out, float drop, Color col, float span = 1.35f )
{
    const int segs = 14;
    for ( int j = 0; j < segs; ++j )
    {
        const float   p0 = -span + 2.0f * span * j / segs, p1 = -span + 2.0f * span * ( j + 1 ) / segs;
        auto inner = [&]( float p ) { return Vector3{ rx * std::sin( p ), h.m_brim, cz + rz * std::cos( p ) }; };
        auto outer = [&]( float p )
        {
            const float k = std::pow( std::max( std::cos( p * 0.5f * Pi / span ), 0.0f ), 0.7f );
            return Vector3{ rx * 0.97f * std::sin( p ), h.m_brim - drop * k, cz + ( rz + out * k ) * std::cos( p ) };
        };
        const Vector3 a = inner( p0 ), b = inner( p1 ), c = outer( p0 ), d = outer( p1 );
        const Vector3 up = { 0, 1, 0.25f }, dn = { 0, -1, 0 }, th = { 0, -0.006f, 0 };
        tri( mb, a, b, d, up, up, up, col );
        tri( mb, a, d, c, up, up, up, col );
        const Color under = scaleColor( col, 0.75f );
        tri( mb, a + th, d + th, b + th, dn, dn, dn, under );
        tri( mb, a + th, c + th, d + th, dn, dn, dn, under );
        // The edge.
        const Vector3 en = Vector3Normalize( { std::sin( p0 ), 0, std::cos( p0 ) } );
        tri( mb, c, d, d + th, en, en, en, col );
        tri( mb, c, d + th, c + th, en, en, en, col );
    }
}

/** @brief The eye's frame: outward normal, sideways, up. */
void eyeFrame( Vector3 eye, Vector3 &n, Vector3 &side, Vector3 &up )
{
    n = Vector3Normalize( { eye.x * 4.0f, 0.06f, 1.0f } );
    side = Vector3Normalize( Vector3CrossProduct( { 0, 1, 0 }, n ) );
    up = Vector3CrossProduct( n, side );
}

}   // namespace

Mesh buildEyes( const HeadShapeS &h, Color iris )
{
    MeshBuilder mb;
    const float rw = 0.0175f, rh = 0.0215f, depth = 0.0072f;
    for ( int s = 0; s < 2; ++s )
    {
        const Vector3 e = { s == 0 ? h.m_eye.x : -h.m_eye.x, h.m_eye.y, h.m_eye.z };
        Vector3       n, side, up;
        eyeFrame( e, n, side, up );
        const Vector3 c = e - n * 0.0015f;
        const Vector3 ax = side * rw, ay = n * depth, az = up * rh;
        ellipsoid( mb, c, ax, ay, az, { 252, 250, 244, 255 }, Pi * 0.5f, 6, 22 );
        ellipsoid( mb, c - up * 0.0012f, ax * 1.02f, ay * 1.08f, az * 1.02f, iris, std::asin( 0.62f ), 4, 22 );
        ellipsoid( mb, c - up * 0.0014f, ax * 1.03f, ay * 1.12f, az * 1.03f, { 28, 22, 20, 255 }, std::asin( 0.34f ), 3, 18 );
        // Two highlights, up and to the side the light comes from.
        const Vector3 hl = c + side * ( -rw * 0.28f ) + up * ( rh * 0.32f ) + n * ( depth * 1.05f );
        ellipsoid( mb, hl, side * 0.0036f, n * 0.0016f, up * 0.0036f, { 255, 255, 255, 255 }, Pi * 0.5f, 3, 10 );
        const Vector3 hl2 = c + side * ( rw * 0.22f ) + up * ( -rh * 0.25f ) + n * ( depth * 1.06f );
        ellipsoid( mb, hl2, side * 0.0017f, n * 0.0012f, up * 0.0017f, { 255, 255, 255, 255 }, Pi * 0.5f, 2, 8 );
    }
    return mb.build();
}

Mesh buildBrow( const HeadShapeS &h, int side, Color hair, Vector3 &centre )
{
    MeshBuilder   mb;
    const float   sx = side == 0 ? 1.0f : -1.0f;
    const Vector3 e = { sx * h.m_eye.x, h.m_eye.y, h.m_eye.z };
    Vector3       n, sd, up;
    eyeFrame( e, n, sd, up );
    centre = e + up * 0.030f + n * 0.004f;
    const int   segs = 5;
    Vector3     prev{};
    for ( int i = 0; i <= segs; ++i )
    {
        const float   s = -1.0f + 2.0f * i / segs;
        const Vector3 p = centre + sd * ( s * 0.016f ) + up * ( 0.0045f * ( 1.0f - s * s ) ) - n * ( 0.004f * s * s );
        if ( i > 0 ) mb.tube( prev, p, 0.0034f * ( 1.0f - 0.25f * std::fabs( s ) ), 6, hair );
        prev = p;
    }
    return mb.build();
}

Mesh buildHeadwear( const HeadShapeS &h, HeadwearE kind, Color main, Color second )
{
    MeshBuilder mb;
    const float cz = ( h.m_front + h.m_back ) * 0.5f, rz = ( h.m_front - h.m_back ) * 0.5f + 0.007f, rx = h.m_halfWidth + 0.007f;
    const float tall = h.m_top - h.m_brim + 0.008f;
    const Vector3 c = { 0.0f, h.m_brim, cz };
    switch ( kind )
    {
    case HeadwearE::CAP:
        ellipsoid( mb, c, { rx, 0, 0 }, { 0, tall, 0 }, { 0, 0, rz }, main, Pi * 0.5f, 7, 24 );
        ellipsoid( mb, c, { rx * 0.985f, 0, 0 }, { 0, tall * 0.985f, 0 }, { 0, 0, rz * 0.985f }, scaleColor( main, 0.6f ), Pi * 0.5f, 3, 24, true );
        ellipsoid( mb, { 0, h.m_brim + tall, cz }, { 0.011f, 0, 0 }, { 0, 0.006f, 0 }, { 0, 0, 0.011f }, second, Pi * 0.5f, 3, 10 );
        peak( mb, h, rx, rz, cz, 0.078f, 0.014f, second );
        break;
    case HeadwearE::VISOR:
        band( mb, h.m_brim - 0.004f, h.m_brim + 0.03f, rx, rz, cz, main );
        peak( mb, h, rx, rz, cz, 0.08f, 0.012f, second );
        break;
    case HeadwearE::BOBBLE:
    {
        const Color knit = scaleColor( main, 0.88f );
        ellipsoid( mb, c, { rx + 0.004f, 0, 0 }, { 0, tall + 0.035f, 0 }, { 0, 0, rz + 0.004f }, main, Pi * 0.5f, 10, 24, false, knit );
        ellipsoid( mb, c, { rx, 0, 0 }, { 0, tall + 0.03f, 0 }, { 0, 0, rz }, scaleColor( main, 0.55f ), Pi * 0.5f, 3, 24, true );
        band( mb, h.m_brim - 0.014f, h.m_brim + 0.032f, rx + 0.013f, rz + 0.013f, cz, second );
        ellipsoid( mb, { 0, h.m_brim + tall + 0.058f, cz }, { 0.034f, 0, 0 }, { 0, 0.032f, 0 }, { 0, 0, 0.034f }, second, Pi, 8, 14 );
        break;
    }
    case HeadwearE::FLATCAP:
        ellipsoid( mb, { 0, h.m_brim, cz + 0.012f }, { rx + 0.006f, 0, 0 }, { 0, tall * 0.78f, 0 }, { 0, 0, rz + 0.018f }, main, Pi * 0.5f, 6, 24 );
        ellipsoid( mb, { 0, h.m_brim, cz + 0.012f }, { rx, 0, 0 }, { 0, tall * 0.76f, 0 }, { 0, 0, rz + 0.012f }, scaleColor( main, 0.6f ), Pi * 0.5f, 3, 24, true );
        peak( mb, h, rx + 0.006f, rz + 0.018f, cz + 0.012f, 0.04f, 0.016f, scaleColor( main, 0.9f ), 1.1f );
        break;
    default: break;
    }
    return mb.build();
}

Mesh buildGlasses( const HeadShapeS &h )
{
    MeshBuilder mb;
    const Color frame = { 70, 50, 40, 255 };
    Vector3     inner[2], outer[2];
    for ( int s = 0; s < 2; ++s )
    {
        const float   sx = s == 0 ? 1.0f : -1.0f;
        const Vector3 e = { sx * h.m_eye.x, h.m_eye.y, h.m_eye.z };
        Vector3       n, side, up;
        eyeFrame( e, n, side, up );
        const Vector3 c = e + n * 0.012f;
        const int     segs = 20;
        const float   r = 0.0235f;
        for ( int i = 0; i < segs; ++i )
        {
            const float a0 = 2.0f * Pi * i / segs, a1 = 2.0f * Pi * ( i + 1 ) / segs;
            mb.tube( c + side * ( r * std::cos( a0 ) ) + up * ( r * std::sin( a0 ) ), c + side * ( r * std::cos( a1 ) ) + up * ( r * std::sin( a1 ) ), 0.0022f, 5, frame );
        }
        // side points away from the face's middle for the left eye (+x): its cross product with up and n.
        const Vector3 away = Vector3Normalize( { sx, 0, 0 } );
        const float   k = Vector3DotProduct( side, away ) > 0.0f ? 1.0f : -1.0f;
        inner[s] = c - side * ( r * k );
        outer[s] = c + side * ( r * k );
        mb.tube( outer[s], { sx * ( h.m_halfWidth - 0.004f ), h.m_eye.y + 0.004f, ( h.m_front + h.m_back ) * 0.5f }, 0.0018f, 5, frame );
    }
    mb.tube( inner[0], inner[1] + Vector3{ 0, 0.002f, 0 }, 0.002f, 5, frame );
    return mb.build();
}

Mesh buildPonytail( const HeadShapeS &h, Color hair, Color tie )
{
    MeshBuilder   mb;
    const Vector3 root = { 0.0f, h.m_eye.y + 0.035f, h.m_back - 0.006f };
    const Vector3 d = Vector3Normalize( { 0, -0.8f, -0.6f } ), o = Vector3Normalize( { 0, 0.6f, -0.8f } );
    ellipsoid( mb, root + d * 0.062f + o * -0.01f, { 0.03f, 0, 0 }, d * 0.075f, o * 0.028f, hair, Pi, 9, 14 );
    ellipsoid( mb, root + d * 0.004f, { 0.017f, 0, 0 }, d * 0.011f, o * 0.017f, tie, Pi, 5, 12 );
    return mb.build();
}

Mesh buildSkirt( float legs, float build, Color c )
{
    MeshBuilder mb;
    const int   segs = 28;
    const float yw = 0.995f, yh = 0.971f - 0.70f * 0.429f * legs;
    const float wx = 0.158f * build, wz = 0.128f * build, hx = 0.235f * build, hz = 0.215f * build;
    auto at = [&]( int j, float t )
    {
        const float a = 2.0f * Pi * j / segs;
        const float pleat = 1.0f + 0.035f * t * ( ( j % 2 ) ? 1.0f : -1.0f );
        return Vector3{ lerpf( wx, hx, t ) * pleat * std::sin( a ), lerpf( yw, yh, t ), lerpf( -0.035f, -0.005f, t ) + lerpf( wz, hz, t ) * pleat * std::cos( a ) };
    };
    for ( int r = 0; r < 3; ++r )
        for ( int j = 0; j < segs; ++j )
        {
            const float   t0 = r / 3.0f, t1 = ( r + 1 ) / 3.0f;
            const Vector3 a = at( j, t0 ), b = at( j + 1, t0 ), d = at( j, t1 ), e = at( j + 1, t1 );
            const float   a0 = 2.0f * Pi * j / segs, a1 = 2.0f * Pi * ( j + 1 ) / segs;
            const Vector3 n0 = Vector3Normalize( { std::sin( a0 ), 0.25f, std::cos( a0 ) } ), n1 = Vector3Normalize( { std::sin( a1 ), 0.25f, std::cos( a1 ) } );
            tri( mb, a, b, e, n0, n1, n1, c );
            tri( mb, a, e, d, n0, n1, n0, c );
            const Color in = scaleColor( c, 0.6f );
            tri( mb, a, e, b, n0 * -1.0f, n1 * -1.0f, n1 * -1.0f, in );
            tri( mb, a, d, e, n0 * -1.0f, n0 * -1.0f, n1 * -1.0f, in );
        }
    return mb.build();
}

}   // namespace evergreen
