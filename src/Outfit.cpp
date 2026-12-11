/**
 * @file Outfit.cpp
 * @brief Headwear and glasses for the round heads.
 * @author Rene Weller
 */
#include "Outfit.h"

#include <cmath>

namespace evergreen
{

using namespace fig;

namespace
{

/** @return the edge's angle from the crown: f0 over the face, s0 at the sides, b0 at the back */
float edgeAt( float ph, float f0, float s0, float b0 )
{
    const float c = std::cos( ph );
    return c >= 0.0f ? lerpf( s0, f0, std::pow( c, 1.3f ) ) : lerpf( s0, b0, std::pow( -c, 1.2f ) );
}

/** @brief A band of the head's ball between two edges (both sides: a thin cloth). */
void zone( SkinMeshBuilder &sb, const HeadBallS &h, int bone, const std::function<float( float )> &e0, const std::function<float( float )> &e1, float scale,
           Color col, float kind = PLAIN )
{
    const int         rows = 3, cols = 24;
    std::vector<VtxS> g;
    for ( int i = 0; i <= rows; ++i )
        for ( int j = 0; j < cols; ++j )
        {
            const float ph = 2.0f * Pi * j / cols, t = static_cast<float>( i ) / rows;
            VtxS        v;
            v.m_p = fromCrown( h, lerpf( e0( ph ), e1( ph ), t ), ph, scale + 0.012f * std::sin( Pi * t ) );
            v.m_w = w1( bone ), v.m_c = col, v.m_kind = kind, v.m_line = 0.9f;
            g.push_back( v );
        }
    sb.surface( g, rows + 1, cols, true, true );
}

/** @brief A peak out in front from the edge: its length, its droop, how far round it reaches. */
void peakOn( SkinMeshBuilder &sb, const HeadBallS &h, int bone, const std::function<float( float )> &edge, float scale, float length, float drop, float span,
             Color col )
{
    const int         rows = 3, cols = 13;
    std::vector<VtxS> g;
    const float       R = h.m_radii.z;
    for ( int i = 0; i < rows; ++i )
        for ( int j = 0; j < cols; ++j )
        {
            const float   ph = -span + 2.0f * span * j / ( cols - 1 );
            const float   k = std::pow( std::max( std::cos( ph * 0.5f * Pi / span ), 0.0f ), 0.6f );
            const float   t = static_cast<float>( i ) / ( rows - 1 );
            const Vector3 base = fromCrown( h, edge( ph ), ph, scale );
            const Vector3 out = Vector3Normalize( { std::sin( ph ), 0.0f, std::cos( ph ) } );
            VtxS          v;
            v.m_p = base + out * ( length * R * k * t ) + Vector3{ 0.0f, -drop * R * k * t * t, 0.0f };
            v.m_w = w1( bone ), v.m_c = i == 0 ? scaleColor( col, 0.85f ) : col, v.m_kind = PLAIN, v.m_line = 0.8f;
            g.push_back( v );
        }
    sb.surface( g, rows, cols, false, true );
}

}   // namespace

void addHeadwear( SkinMeshBuilder &sb, const HeadBallS &h, int bone, HeadwearE kind, Color main, Color second )
{
    const float hs = h.m_hair, R = h.m_radii.y;
    switch ( kind )
    {
    case HeadwearE::CAP:
    {
        auto        edge = []( float ph ) { return edgeAt( ph, 1.02f, 1.32f, 1.52f ); };
        const float sc = hs + 0.02f;
        shell( sb, h, edge, [&]( float th, float ) { return sc + 0.015f * std::cos( th ); }, w1( bone ), main, PLAIN );
        ellipsoid( sb, fromCrown( h, 0.0f, 0.0f, sc + 0.02f ), { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.07f * R, 0.035f * R, 0.07f * R, w1( bone ), second,
                   PLAIN, 0.6f, 4, 10 );
        peakOn( sb, h, bone, edge, sc + 0.01f, 0.52f, 0.10f, 1.1f, second );
        break;
    }
    case HeadwearE::VISOR:
    {
        auto e1 = []( float ph ) { return edgeAt( ph, 1.05f, 1.30f, 1.40f ); };
        auto e0 = []( float ph ) { return edgeAt( ph, 0.78f, 1.02f, 1.12f ); };
        zone( sb, h, bone, e0, e1, hs + 0.03f, main );
        peakOn( sb, h, bone, e1, hs + 0.03f, 0.62f, 0.08f, 1.15f, second );
        break;
    }
    case HeadwearE::BOBBLE:
    {
        auto        edge = []( float ph ) { return edgeAt( ph, 1.12f, 1.42f, 1.55f ); };
        const float sc = hs + 0.05f;
        shell( sb, h, edge, [&]( float th, float ph ) { return sc + 0.06f * std::cos( th ) + 0.012f * std::cos( ph * 18.0f ) * std::sin( th ); }, w1( bone ),
               main, PLAIN );
        // The turned-up cuff and the bobble.
        zone( sb, h, bone, [&]( float ph ) { return edge( ph ) - 0.30f; }, [&]( float ph ) { return edge( ph ) + 0.04f; }, sc + 0.075f, second );
        ellipsoid( sb, fromCrown( h, 0.0f, 0.0f, sc + 0.06f + 0.24f ), { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.30f * R, 0.27f * R, 0.30f * R, w1( bone ),
                   second, HAIR, 1.0f, 6, 10 );
        break;
    }
    case HeadwearE::FLATCAP:
    {
        auto        edge = []( float ph ) { return edgeAt( ph, 1.0f, 1.28f, 1.45f ); };
        const float sc = hs + 0.03f;
        // Flat on top and pulled forward over the brow.
        shell(
            sb, h, edge,
            [&]( float th, float ph )
            {
                const float fwd = std::max( std::cos( ph ), 0.0f );
                return sc + 0.10f * std::sin( th ) * fwd * std::cos( th ) - 0.08f * std::cos( th ) * std::cos( th ) + 0.05f;
            },
            w1( bone ), main, PLAIN );
        peakOn( sb, h, bone, edge, sc + 0.02f, 0.32f, 0.12f, 1.0f, scaleColor( main, 0.9f ) );
        break;
    }
    default: break;
    }
}

void addGlasses( SkinMeshBuilder &sb, const HeadBallS &h, int bone )
{
    const Color frame = { 74, 52, 42, 255 };
    const float R = h.m_radii.y, rr = 0.20f * R, tr = 0.028f * R;
    Vector3     inner[2], outer[2];
    for ( int s = 0; s < 2; ++s )
    {
        const float   sx = s == 0 ? 1.0f : -1.0f;
        const Vector3 e = onFace( h, sx * FaceEyeU, FaceEyeV, 1.0f );
        const Vector3 n = Vector3Normalize( e - h.m_centre );
        const Vector3 c = e + n * ( 0.07f * R );
        Vector3       side = Vector3Normalize( Vector3CrossProduct( { 0, 1, 0 }, n ) );
        if ( side.x * sx < 0.0f ) side = side * -1.0f;   // away from the face's middle
        const Vector3 up = Vector3Normalize( Vector3CrossProduct( n, side ) * sx );
        // The rim: a ring of small rings.
        std::vector<RingS> rs;
        const int          n0 = 20;
        for ( int i = 0; i <= n0; ++i )
        {
            const float   a = 2.0f * Pi * i / n0;
            const Vector3 p = c + side * ( rr * std::cos( a ) ) + up * ( rr * std::sin( a ) );
            RingS         r;
            r.m_c = p;
            r.m_x = Vector3Normalize( side * std::cos( a ) + up * std::sin( a ) ), r.m_y = n;
            r.m_rx = r.m_ry = tr, r.m_w = w1( bone ), r.m_col = frame, r.m_line = 0.4f;
            rs.push_back( r );
        }
        loft( sb, rs, 6 );
        inner[s] = c - side * rr;
        outer[s] = c + side * rr;
        const PathS temple( { outer[s], onFace( h, sx * 1.30f, FaceEyeV + 0.04f, 1.01f ), onFace( h, sx * 1.62f, FaceEyeV + 0.02f, 0.98f ) } );
        tube( sb, temple, 0.0f, temple.length(), [&]( float ) { return tr * 0.9f; }, [&]( float ) { return w1( bone ); }, frame, PLAIN, EndE::CAP, EndE::CAP, 6,
              0.4f );
    }
    const Vector3 mid = ( inner[0] + inner[1] ) * 0.5f + Vector3{ 0.0f, 0.03f * R, 0.0f };
    const PathS   bridge( { inner[0], mid, inner[1] } );
    tube( sb, bridge, 0.0f, bridge.length(), [&]( float ) { return tr * 0.9f; }, [&]( float ) { return w1( bone ); }, frame, PLAIN, EndE::CAP, EndE::CAP, 6, 0.4f );
}

}   // namespace evergreen
