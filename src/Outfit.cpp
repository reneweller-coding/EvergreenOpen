/**
 * @file Outfit.cpp
 * @brief Headwear and glasses for the round heads.
 * @author Rene Weller
 */
#include "Outfit.h"

#include <cmath>
#include <cstdlib>
#include <vector>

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

/** @brief A peak out from the edge: its length, its droop, how far round it reaches, round which direction (at). */
void peakOn( SkinMeshBuilder &sb, const HeadBallS &h, int bone, const std::function<float( float )> &edge, float scale, float length, float drop, float span,
             Color col, float at = 0.0f )
{
    const int         rows = 3, cols = 13;
    std::vector<VtxS> g;
    const float       R = h.m_radii.z;
    for ( int i = 0; i < rows; ++i )
        for ( int j = 0; j < cols; ++j )
        {
            const float   rel = -span + 2.0f * span * j / ( cols - 1 ), ph = at + rel;
            const float   k = std::pow( std::max( std::cos( rel * 0.5f * Pi / span ), 0.0f ), 0.6f );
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

/** @brief A brim all round from the edge (a bucket hat): its length at the front and elsewhere, its droop. */
void brimRound( SkinMeshBuilder &sb, const HeadBallS &h, int bone, const std::function<float( float )> &edge, float scale, float front, float rest, float drop,
                Color col )
{
    const int         rows = 3, cols = 32;
    std::vector<VtxS> g;
    const float       R = h.m_radii.z;
    for ( int i = 0; i < rows; ++i )
        for ( int j = 0; j < cols; ++j )
        {
            const float   ph = 2.0f * Pi * j / cols, t = static_cast<float>( i ) / ( rows - 1 );
            const float   len = lerpf( rest, front, std::pow( std::max( std::cos( ph ), 0.0f ), 2.0f ) );
            const Vector3 base = fromCrown( h, edge( ph ), ph, scale );
            const Vector3 out = Vector3Normalize( { std::sin( ph ), 0.0f, std::cos( ph ) } );
            VtxS          v;
            v.m_p = base + out * ( len * R * t ) + Vector3{ 0.0f, -drop * R * t * ( 0.6f + 0.4f * t ), 0.0f };
            v.m_w = w1( bone ), v.m_c = i == 0 ? scaleColor( col, 0.8f ) : col, v.m_kind = PLAIN, v.m_line = 0.8f;
            g.push_back( v );
        }
    sb.surface( g, rows, cols, true, true );
}

}   // namespace

bool addHeadwear( SkinMeshBuilder &sb, const HeadBallS &h, int bone, HeadwearE kind, Color main, Color second, int sway, Vector3 *swayRoot )
{
    const float hs = h.m_hair, R = h.m_radii.y;
    bool        swayed = false;
    switch ( kind )
    {
    case HeadwearE::CAP:
    {
        // Sits a little back on the head, the peak short and level: the face shows under it from above.
        auto        edge = []( float ph ) { return edgeAt( ph, 0.98f, 1.32f, 1.52f ); };
        const float sc = hs + 0.02f;
        shell( sb, h, edge, [&]( float th, float ) { return sc + 0.015f * std::cos( th ); }, w1( bone ), main, PLAIN );
        ellipsoid( sb, fromCrown( h, 0.0f, 0.0f, sc + 0.02f ), { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.07f * R, 0.035f * R, 0.07f * R, w1( bone ), second,
                   PLAIN, 0.6f, 4, 10 );
        peakOn( sb, h, bone, edge, sc + 0.01f, 0.48f, -0.02f, 1.1f, second );
        break;
    }
    case HeadwearE::CAPBACK:
    {
        // Backwards: the peak over the neck, tipped up; the front strap's arc shows the fringe.
        auto        edge = []( float ph ) { return edgeAt( ph, 0.86f, 1.30f, 1.50f ); };
        const float sc = hs + 0.02f;
        shell( sb, h, edge, [&]( float th, float ) { return sc + 0.015f * std::cos( th ); }, w1( bone ), main, PLAIN );
        ellipsoid( sb, fromCrown( h, 0.0f, 0.0f, sc + 0.02f ), { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.07f * R, 0.035f * R, 0.07f * R, w1( bone ), second,
                   PLAIN, 0.6f, 4, 10 );
        peakOn( sb, h, bone, edge, sc + 0.01f, 0.46f, -0.16f, 1.0f, second, Pi );
        // The adjuster's little arch over the forehead.
        zone( sb, h, bone, []( float ph ) { return edgeAt( ph, 0.80f, 1.26f, 1.42f ); }, edge, sc + 0.006f, scaleColor( second, 0.92f ) );
        break;
    }
    case HeadwearE::VISOR:
    {
        auto e1 = []( float ph ) { return edgeAt( ph, 1.05f, 1.30f, 1.40f ); };
        auto e0 = []( float ph ) { return edgeAt( ph, 0.78f, 1.02f, 1.12f ); };
        zone( sb, h, bone, e0, e1, hs + 0.03f, main );
        peakOn( sb, h, bone, e1, hs + 0.03f, 0.58f, 0.0f, 1.15f, second );
        break;
    }
    case HeadwearE::BOBBLE:
    {
        auto        edge = []( float ph ) { return edgeAt( ph, 1.08f, 1.42f, 1.55f ); };
        const float sc = hs + 0.05f;
        shell( sb, h, edge, [&]( float th, float ph ) { return sc + 0.06f * std::cos( th ) + 0.012f * std::cos( ph * 18.0f ) * std::sin( th ); }, w1( bone ),
               main, PLAIN );
        // The turned-up cuff and the bobble (on its own bone: it sways with the swing).
        zone( sb, h, bone, [&]( float ph ) { return edge( ph ) - 0.30f; }, [&]( float ph ) { return edge( ph ) + 0.04f; }, sc + 0.075f, second );
        const Vector3 root = fromCrown( h, 0.0f, 0.0f, sc + 0.06f );
        ellipsoid( sb, fromCrown( h, 0.0f, 0.0f, sc + 0.06f + 0.28f ), { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.35f * R, 0.32f * R, 0.35f * R,
                   w1( sway >= 0 ? sway : bone ), second, HAIR, 1.0f, 6, 10 );
        if ( swayRoot ) *swayRoot = root;
        swayed = sway >= 0;
        break;
    }
    case HeadwearE::FLATCAP:
    {
        auto        edge = []( float ph ) { return edgeAt( ph, 0.97f, 1.28f, 1.45f ); };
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
        peakOn( sb, h, bone, edge, sc + 0.02f, 0.30f, 0.06f, 1.0f, scaleColor( main, 0.9f ) );
        break;
    }
    case HeadwearE::BUCKET:
    {
        // A soft crown, a band, a brim all round that is short and turned up a little at the front.
        auto        edge = []( float ph ) { return edgeAt( ph, 1.0f, 1.36f, 1.50f ); };
        const float sc = hs + 0.04f;
        shell( sb, h, edge, [&]( float th, float ) { return sc + 0.04f * std::cos( th ) - 0.05f * std::pow( std::cos( th ), 6.0f ); }, w1( bone ), main, PLAIN );
        zone( sb, h, bone, [&]( float ph ) { return edge( ph ) - 0.16f; }, [&]( float ph ) { return edge( ph ) - 0.02f; }, sc + 0.012f, second );
        brimRound( sb, h, bone, edge, sc + 0.005f, 0.30f, 0.42f, 0.20f, scaleColor( main, 0.96f ) );
        break;
    }
    case HeadwearE::EARHAT:
    {
        // The bobble hat's knitted crown and cuff, no bobble: two squirrel ears with tufted tips instead.
        auto        edge = []( float ph ) { return edgeAt( ph, 1.08f, 1.42f, 1.55f ); };
        const float sc = hs + 0.05f;
        shell( sb, h, edge, [&]( float th, float ph ) { return sc + 0.05f * std::cos( th ) + 0.012f * std::cos( ph * 18.0f ) * std::sin( th ); }, w1( bone ),
               main, PLAIN );
        zone( sb, h, bone, [&]( float ph ) { return edge( ph ) - 0.30f; }, [&]( float ph ) { return edge( ph ) + 0.04f; }, sc + 0.075f, second );
        for ( int s = 0; s < 2; ++s )
        {
            const float   sx = s == 0 ? 1.0f : -1.0f;
            const Vector3 base = fromCrown( h, 0.62f, sx * 1.35f, sc + 0.02f );
            const Vector3 n = Vector3Normalize( base - h.m_centre );
            const Vector3 up = Vector3Normalize( n * 0.55f + Vector3{ 0.0f, 1.0f, 0.0f } );
            const Vector3 ax = Vector3Normalize( Vector3CrossProduct( up, { 0.0f, 0.0f, 1.0f } ) );
            Vector3       az = Vector3CrossProduct( ax, up );
            if ( az.z < 0.0f ) az = az * -1.0f;   // the ear's hollow faces the front
            ellipsoid( sb, base + up * ( 0.24f * R ), ax, up, az, 0.17f * R, 0.30f * R, 0.075f * R, w1( bone ), main, HAIR, 0.9f, 6, 10 );
            ellipsoid( sb, base + up * ( 0.24f * R ) + az * ( 0.05f * R ), ax, up, az, 0.10f * R, 0.20f * R, 0.035f * R, w1( bone ), second, PLAIN, 0.0f, 4, 8 );
            ellipsoid( sb, base + up * ( 0.55f * R ) - az * ( 0.01f * R ), ax, up, az, 0.07f * R, 0.15f * R, 0.05f * R, w1( bone ), scaleColor( main, 0.62f ),
                       HAIR, 0.7f, 4, 8 );
        }
        break;
    }
    case HeadwearE::SOUWESTER:
    {
        // A round oilskin crown, a band, a brim short at the front and long and drooping at the back.
        auto        edge = []( float ph ) { return edgeAt( ph, 1.0f, 1.38f, 1.52f ); };
        const float sc = hs + 0.045f;
        shell( sb, h, edge, [&]( float th, float ) { return sc + 0.05f * std::cos( th ) - 0.03f * std::pow( std::cos( th ), 6.0f ); }, w1( bone ), main, PLAIN );
        zone( sb, h, bone, [&]( float ph ) { return edge( ph ) - 0.14f; }, [&]( float ph ) { return edge( ph ) - 0.02f; }, sc + 0.012f, second );
        brimRound( sb, h, bone, edge, sc + 0.005f, 0.22f, 0.62f, 0.42f, scaleColor( main, 0.97f ) );
        break;
    }
    case HeadwearE::SKIPPER:
    {
        // A skipper's cap: a soft, flat crown wider than the head over a dark band, a short dark peak, a little gull.
        auto        edge = []( float ph ) { return edgeAt( ph, 1.0f, 1.34f, 1.48f ); };
        const float sc = hs + 0.04f;
        shell(
            sb, h, edge,
            [&]( float th, float )
            {
                const float crown = std::min( ( sc + 0.07f ) / std::max( std::cos( th ), 0.15f ), sc + 0.17f );
                return lerpf( crown, sc + 0.01f, sstep( 0.80f, 1.08f, th ) );
            },
            w1( bone ), main, PLAIN );
        zone( sb, h, bone, [&]( float ph ) { return edge( ph ) - 0.30f; }, [&]( float ph ) { return edge( ph ) - 0.01f; }, sc + 0.02f, second );
        peakOn( sb, h, bone, edge, sc + 0.03f, 0.50f, 0.06f, 1.05f, scaleColor( second, 0.8f ) );
        // The gull: two little wings in a flat "V" on the crown's front, in the band's colour.
        const Color   gull = scaleColor( second, 1.1f );
        const Vector3 mid = fromCrown( h, 0.70f, 0.0f, sc + 0.185f );
        for ( int s = 0; s < 2; ++s )
        {
            const float   sx = s == 0 ? 1.0f : -1.0f;
            const Vector3 wing = Vector3Normalize( { sx * 1.0f, 0.38f, 0.0f } );
            ellipsoid( sb, mid + wing * ( 0.09f * R ), wing, Vector3Normalize( Vector3CrossProduct( { 0, 0, 1 }, wing ) ), { 0, 0, 1 }, 0.10f * R, 0.028f * R,
                       0.02f * R, w1( bone ), gull, PLAIN, 0.0f, 3, 8 );
        }
        break;
    }
    case HeadwearE::WOOLHAT:
    {
        // A soft, slouchy beanie of undyed sheep's wool (a thick knit, rolled brim), a sprig of heather pinned on its side.
        auto        edge = []( float ph ) { return edgeAt( ph, 1.08f, 1.42f, 1.55f ); };
        const float sc = hs + 0.06f;
        shell( sb, h, edge,
               [&]( float th, float ph ) { return sc + 0.08f * std::cos( th ) + 0.03f * std::pow( std::cos( th ), 3.0f ) + 0.016f * std::cos( ph * 14.0f ) * std::sin( th ); },
               w1( bone ), main, HAIR );
        zone( sb, h, bone, [&]( float ph ) { return edge( ph ) - 0.22f; }, [&]( float ph ) { return edge( ph ) + 0.04f; }, sc + 0.085f, scaleColor( main, 0.9f ) );
        // The sprig over the left ear: a little stem, purple bells along it, two green leaves.
        const Vector3 base = fromCrown( h, 1.0f, 0.9f, sc + 0.09f );
        const Vector3 up = Vector3Normalize( Vector3Normalize( base - h.m_centre ) * 0.4f + Vector3{ 0.15f, 1.0f, 0.25f } );
        const Vector3 ax = Vector3Normalize( Vector3CrossProduct( up, { 0, 0, 1 } ) ), az = Vector3CrossProduct( ax, up );
        ellipsoid( sb, base + up * ( 0.24f * R ), ax, up, az, 0.035f * R, 0.3f * R, 0.035f * R, w1( bone ), { 90, 110, 60, 255 }, PLAIN, 0.0f, 3, 6 );
        for ( int k = 0; k < 6; ++k )
            ellipsoid( sb, base + up * ( ( 0.1f + 0.09f * k ) * R ) + ax * ( ( k % 2 ? 0.06f : -0.06f ) * R ), ax, up, az, 0.065f * R, 0.07f * R, 0.065f * R, w1( bone ),
                       k % 2 ? second : scaleColor( second, 1.15f ), PLAIN, 0.3f, 3, 6 );
        for ( float s : { -1.0f, 1.0f } )
            ellipsoid( sb, base + ax * ( s * 0.1f * R ) - up * ( 0.02f * R ), ax, up, az, 0.09f * R, 0.035f * R, 0.03f * R, w1( bone ), { 80, 120, 64, 255 }, PLAIN, 0.0f, 3, 6 );
        break;
    }
    case HeadwearE::STRAWHAT:
    {
        // A straw hat: a rounded crown, a band of vine leaves, a wide brim; a little bunch of grapes at the band.
        auto        edge = []( float ph ) { return edgeAt( ph, 0.9f, 1.25f, 1.4f ); };
        const float sc = hs + 0.04f;
        shell( sb, h, edge, [&]( float th, float ) { return sc + 0.09f * std::cos( th ) - 0.04f * std::pow( std::cos( th ), 6.0f ); }, w1( bone ), main, PLAIN );
        zone( sb, h, bone, [&]( float ph ) { return edge( ph ) - 0.2f; }, [&]( float ph ) { return edge( ph ) - 0.02f; }, sc + 0.014f, second );
        brimRound( sb, h, bone, edge, sc + 0.005f, 0.5f, 0.46f, 0.1f, scaleColor( main, 0.95f ) );
        for ( int k = 0; k < 3; ++k )
        {
            // Vine leaves on the band over the right temple.
            const Vector3 lp = fromCrown( h, 1.0f, -0.9f - 0.3f * k, sc + 0.04f );
            const Vector3 n = Vector3Normalize( lp - h.m_centre );
            const Vector3 ax = Vector3Normalize( Vector3CrossProduct( { 0, 1, 0 }, n ) );
            ellipsoid( sb, lp, ax, Vector3CrossProduct( n, ax ), n, 0.2f * R, 0.16f * R, 0.03f * R, w1( bone ), scaleColor( second, 0.9f + 0.1f * k ), PLAIN, 0.0f, 3, 8 );
        }
        const Vector3 g0 = fromCrown( h, 1.08f, -1.2f, sc + 0.08f );
        for ( int k = 0; k < 6; ++k )
            ellipsoid( sb, g0 + Vector3{ ( k % 3 - 1 ) * 0.045f * R, -( k / 3 ) * 0.05f * R - ( k == 5 ? 0.04f * R : 0.0f ), 0.0f }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 },
                       0.05f * R, 0.05f * R, 0.05f * R, w1( bone ), { 96, 54, 112, 255 }, PLAIN, 0.4f, 3, 6 );
        break;
    }
    case HeadwearE::EARMUFFS:
    {
        // A soft band over the crown from ear to ear (a little behind the top), a fluffy round muff on each ear with a
        // ring in the second colour; the hair shows.
        const float        sc = hs + 0.04f;
        std::vector<RingS> rs;
        const int          n = 14;
        for ( int i = 0; i <= n; ++i )
        {
            const float   a = -1.62f + 3.24f * i / n;
            const Vector3 out = { std::sin( a ), std::cos( a ), 0.0f };
            RingS         r;
            r.m_c = h.m_centre + Vector3{ out.x * h.m_radii.x * sc, out.y * h.m_radii.y * sc, -0.16f * h.m_radii.z };
            r.m_x = { 0, 0, 1 }, r.m_y = out;
            r.m_rx = 0.075f * R, r.m_ry = 0.04f * R;
            r.m_w = w1( bone ), r.m_col = scaleColor( main, 0.92f ), r.m_kind = PLAIN, r.m_line = 0.8f;
            rs.push_back( r );
        }
        loft( sb, rs, 8 );
        for ( int s = 0; s < 2; ++s )
        {
            const float   sx = s == 0 ? 1.0f : -1.0f;
            const Vector3 nrm = Vector3Normalize( { sx, -0.05f, -0.12f } );
            const Vector3 c = h.m_centre + Vector3{ sx * h.m_radii.x * ( sc + 0.1f ), -0.12f * h.m_radii.y, -0.1f * h.m_radii.z };
            const Vector3 ax = Vector3Normalize( Vector3CrossProduct( nrm, { 0, 1, 0 } ) ), ay = Vector3CrossProduct( ax, nrm );
            ellipsoid( sb, c, ax, ay, nrm, 0.36f * R, 0.38f * R, 0.22f * R, w1( bone ), main, HAIR, 1.0f, 6, 12 );
            ellipsoid( sb, c - nrm * ( 0.06f * R ), ax, ay, nrm, 0.40f * R, 0.42f * R, 0.12f * R, w1( bone ), second, PLAIN, 0.8f, 4, 12 );
        }
        break;
    }
    case HeadwearE::POINTED:
    {
        // A soft felt cap: a cone growing out of the crown, tipping over to the golfer's left, a fluffy cuff and bobble
        // (the tip hangs on its own bone: it sways with the swing).
        auto        edge = []( float ph ) { return edgeAt( ph, 1.06f, 1.40f, 1.54f ); };
        const float sc = hs + 0.05f;
        shell( sb, h, edge, [&]( float th, float ) { return sc + 0.05f * std::cos( th ); }, w1( bone ), main, PLAIN );
        zone( sb, h, bone, [&]( float ph ) { return edge( ph ) - 0.26f; }, [&]( float ph ) { return edge( ph ) + 0.05f; }, sc + 0.1f, second, HAIR );
        static const float  ts[6] = { 0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f };
        static const float  px[6] = { 0.0f, 0.02f, 0.16f, 0.48f, 0.84f, 1.02f };
        static const float  py[6] = { 0.62f, 1.18f, 1.60f, 1.80f, 1.66f, 1.32f };
        std::vector<Vector3> pts;
        for ( int i = 0; i <= 20; ++i )
        {
            const float t = i / 20.0f;
            pts.push_back( h.m_centre + Vector3{ curve( ts, px, 6, t ) * R, curve( ts, py, 6, t ) * R * ( 0.9f + 0.1f * sc ), -( 0.04f + 0.16f * t ) * R } );
        }
        const PathS path( pts );
        const float len = path.length(), base = h.m_radii.x * sc * 0.80f;
        const int   tip = sway >= 0 ? sway : bone;
        tube(
            sb, path, 0.0f, len, [&]( float s ) { const float t = s / len; return lerpf( base, 0.10f * R, std::pow( t, 0.8f ) ); },
            [&]( float s ) { return w2( bone, tip, sstep( 0.42f, 0.78f, s / len ) ); }, main, PLAIN, EndE::OPEN, EndE::CAP, 16 );
        const Vector3 end = pts.back();
        ellipsoid( sb, end + Vector3{ 0.03f * R, -0.14f * R, 0.0f }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.24f * R, 0.23f * R, 0.24f * R, w1( tip ), second, HAIR, 1.0f, 6, 10 );
        if ( swayRoot ) *swayRoot = path.at( len * 0.55f );
        swayed = sway >= 0;
        break;
    }
    case HeadwearE::PARTY:
    {
        // A paper cone on the crown, a little to one side and back; bands of the two colours, a frill at its foot, a bobble.
        const Vector3 up = Vector3Normalize( { 0.2f, 1.0f, -0.12f } ), ax = Vector3Normalize( Vector3CrossProduct( up, { 0, 0, 1 } ) ), ay = Vector3CrossProduct( ax, up );
        const Vector3 foot = h.m_centre + Vector3{ up.x * h.m_radii.x, up.y * h.m_radii.y, up.z * h.m_radii.z } * ( hs - 0.06f );
        const float   r0 = 0.46f * R, tall = 1.12f * R;
        std::vector<RingS> rs;
        constexpr int      Bands = 6;
        for ( int i = 0; i < Bands; ++i )
            for ( float e : { 0.0f, 1.0f } )   // two rings per band: the colours meet in a clean edge
            {
                const float t = ( i + e ) / Bands;
                RingS       r;
                r.m_c = foot + up * ( tall * t );
                r.m_x = ax, r.m_y = ay;
                r.m_rx = r.m_ry = r0 * ( 1.0f - 0.94f * t );
                r.m_w = w1( bone ), r.m_col = i % 2 ? second : main, r.m_kind = PLAIN, r.m_line = 0.8f;
                rs.push_back( r );
            }
        loft( sb, rs, 20 );
        for ( int i = 0; i < 12; ++i )
        {
            const float   a = 2.0f * Pi * i / 12.0f;
            const Vector3 c = foot + ax * ( std::cos( a ) * r0 ) + ay * ( std::sin( a ) * r0 );
            ellipsoid( sb, c, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.1f * R, 0.075f * R, 0.1f * R, w1( bone ), second, HAIR, 0.7f, 4, 7 );
        }
        ellipsoid( sb, foot + up * ( tall * 1.02f ), { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.16f * R, 0.16f * R, 0.16f * R, w1( bone ), { 255, 214, 92, 255 }, HAIR, 0.8f, 6, 10 );
        break;
    }
    case HeadwearE::ANGLER:
    {
        // An angler's hat: a soft crown with a dent, a leather band, a brim that droops all round; two bright flies and
        // a feather stuck in the band over the left temple.
        auto        edge = []( float ph ) { return edgeAt( ph, 0.98f, 1.33f, 1.47f ); };
        const float sc = hs + 0.045f;
        shell( sb, h, edge, [&]( float th, float ph ) { return sc + 0.10f * std::cos( th ) - 0.10f * std::pow( std::cos( th ), 8.0f ) + 0.012f * std::sin( ph * 3.0f + 1.0f ) * std::sin( th ); },
               w1( bone ), main, HAIR );
        zone( sb, h, bone, [&]( float ph ) { return edge( ph ) - 0.20f; }, [&]( float ph ) { return edge( ph ) - 0.02f; }, sc + 0.016f, second );
        brimRound( sb, h, bone, edge, sc + 0.005f, 0.36f, 0.44f, 0.26f, scaleColor( main, 0.92f ) );
        const Color fly[2][2] = { { { 226, 66, 52, 255 }, { 252, 214, 90, 255 } }, { { 70, 150, 200, 255 }, { 250, 246, 236, 255 } } };
        for ( int k = 0; k < 2; ++k )
        {
            // a fly: a round head, a tuft of two hackles
            const Vector3 at = fromCrown( h, 0.96f + 0.03f * k, 0.52f + 0.42f * k, sc + 0.05f );
            const Vector3 n = Vector3Normalize( at - h.m_centre ), ax = Vector3Normalize( Vector3CrossProduct( { 0, 1, 0 }, n ) ), up = Vector3CrossProduct( n, ax );
            ellipsoid( sb, at, ax, up, n, 0.075f * R, 0.065f * R, 0.055f * R, w1( bone ), fly[k][0], PLAIN, 0.6f, 4, 8 );
            for ( float s : { -1.0f, 1.0f } )
            {
                const Vector3 d = Vector3Normalize( ax * 0.75f + up * ( 0.55f * s ) + n * 0.25f );
                ellipsoid( sb, at + d * ( 0.13f * R ), Vector3Normalize( Vector3CrossProduct( d, n ) ), d, n, 0.040f * R, 0.11f * R, 0.030f * R, w1( bone ), fly[k][1], HAIR, 0.4f, 4, 8 );
            }
        }
        // The feather: long, leaning back, its tip dark.
        const Vector3 root = fromCrown( h, 1.02f, 1.35f, sc + 0.04f );
        const Vector3 n = Vector3Normalize( root - h.m_centre ), d = Vector3Normalize( Vector3{ n.x * 0.35f, 1.0f, -0.55f } ), wide = Vector3Normalize( Vector3CrossProduct( d, n ) );
        ellipsoid( sb, root + d * ( 0.34f * R ), wide, d, n, 0.085f * R, 0.40f * R, 0.022f * R, w1( bone ), { 232, 226, 210, 255 }, PLAIN, 0.7f, 6, 10 );
        ellipsoid( sb, root + d * ( 0.62f * R ), wide, d, n, 0.066f * R, 0.17f * R, 0.028f * R, w1( bone ), { 92, 74, 62, 255 }, PLAIN, 0.3f, 5, 8 );
        break;
    }
    default: break;
    }
    return swayed;
}

namespace
{

/** @return how far apart two colours are (the sum of the channels' differences) */
int colourGap( Color a, Color b )
{
    return std::abs( a.r - b.r ) + std::abs( a.g - b.g ) + std::abs( a.b - b.b );
}

}   // namespace

CharacterS seasonDressed( const CharacterS &c, int season )
{
    CharacterS d = c;
    FigureS   &f = d.m_figure;
    if ( season == 2 && f.m_top == TopE::POLO )
    {
        // Autumn: a light zipped jacket over the polo, in its colours.
        f.m_top = TopE::JACKET, f.m_pattern = 0;
        return d;
    }
    if ( season != 3 ) return d;
    // Winter: a knitted set over the chosen outfit, in the character's own colours. Its colour: the knitted hat's,
    // the scarf's, else the first of the hat, the towel, the bag, the second colour that stands apart from the top and
    // the hair (so it reads from afar); its stripes in the top's colour.
    const bool knitHat = f.m_headwear == HeadwearE::BOBBLE || f.m_headwear == HeadwearE::EARHAT || f.m_headwear == HeadwearE::WOOLHAT;
    Color      knit = f.m_top2;
    if ( knitHat ) knit = d.m_cap;
    else if ( f.m_accessories & ACC_SCARF ) knit = f.m_accessory;
    else
    {
        std::vector<Color> pick;
        if ( f.m_headwear != HeadwearE::NONE ) pick.push_back( d.m_cap );
        pick.push_back( f.m_towel ), pick.push_back( f.m_bag ), pick.push_back( f.m_top2 );
        for ( Color k : pick )
            if ( colourGap( k, d.m_shirt ) > 120 && colourGap( k, f.m_hairColor ) > 90 )
            {
                knit = k;
                break;
            }
    }
    Color stripe = colourGap( d.m_shirt, knit ) > 90 ? d.m_shirt : f.m_top2;
    if ( colourGap( stripe, knit ) < 90 ) stripe = { 246, 240, 226, 255 };
    // The head: the warm hats stay; ear muffs over buns, a visor's band or loose long hair; else a bobble hat.
    const HeadwearE hw = f.m_headwear;
    const bool      warm = knitHat || hw == HeadwearE::FLATCAP || hw == HeadwearE::BUCKET || hw == HeadwearE::SOUWESTER || hw == HeadwearE::EARMUFFS || hw == HeadwearE::ANGLER;
    if ( !warm )
    {
        const bool muffs = f.m_hair == HairE::BUNS || hw == HeadwearE::VISOR || ( hw == HeadwearE::NONE && f.m_hair == HairE::LONG );
        f.m_headwear = muffs ? HeadwearE::EARMUFFS : HeadwearE::BOBBLE;
        d.m_cap = knit, f.m_headwear2 = stripe;
        f.m_accessories &= ~ACC_SUNGLASSES;
    }
    // The neck: a scarf (a bow tie or a neckerchief go under it).
    if ( !( f.m_accessories & ACC_SCARF ) )
    {
        f.m_accessories = ( f.m_accessories & ~( ACC_BOWTIE | ACC_BANDANA ) ) | ACC_SCARF;
        f.m_accessory = knit, f.m_accessory2 = stripe;
    }
    // Mittens on both hands, long sleeves and tights under the summer things.
    f.m_mittens = knit;
    f.m_warm = true;
    return d;
}

CharacterS xmasDressed( const CharacterS &c )
{
    CharacterS  d = c;
    FigureS    &f = d.m_figure;
    const Color red = { 206, 44, 52, 255 }, fir = { 38, 116, 76, 255 };
    // Red, or fir green where red would drown in the top or the hair.
    const bool green = colourGap( d.m_shirt, red ) < 150 || colourGap( f.m_hairColor, red ) < 120;
    f.m_headwear = HeadwearE::POINTED;
    d.m_cap = green ? fir : red, f.m_headwear2 = { 250, 244, 230, 255 };
    f.m_accessories &= ~ACC_SUNGLASSES;
    return d;
}

CharacterS partyDressed( const CharacterS &c )
{
    CharacterS  d = c;
    FigureS    &f = d.m_figure;
    const Color pick[4] = { { 236, 78, 92, 255 }, { 72, 152, 222, 255 }, { 250, 186, 62, 255 }, { 148, 104, 210, 255 } };
    int         best = 0, gap = -1;
    for ( int i = 0; i < 4; ++i )
        if ( const int g = std::min( colourGap( d.m_shirt, pick[i] ), colourGap( f.m_hairColor, pick[i] ) ); g > gap ) gap = g, best = i;
    f.m_headwear = HeadwearE::PARTY;
    d.m_cap = pick[best], f.m_headwear2 = { 255, 248, 236, 255 };
    f.m_accessories &= ~ACC_SUNGLASSES;
    return d;
}

void addSunglasses( SkinMeshBuilder &sb, const HeadBallS &h, int bone, Color frame, HeadwearE kind )
{
    // Pushed up: two dark lenses resting on the hair above the forehead (on a cap, above the peak), the bridge between.
    const bool  capped = kind == HeadwearE::CAP || kind == HeadwearE::BUCKET || kind == HeadwearE::BOBBLE || kind == HeadwearE::FLATCAP ||
                        kind == HeadwearE::EARHAT || kind == HeadwearE::SOUWESTER || kind == HeadwearE::SKIPPER || kind == HeadwearE::WOOLHAT ||
                        kind == HeadwearE::STRAWHAT || kind == HeadwearE::POINTED || kind == HeadwearE::ANGLER;
    const float R = h.m_radii.y, v = capped ? 0.62f : 0.50f, sc = h.m_hair + ( capped ? 0.075f : 0.03f );
    const Color lens = { 34, 40, 52, 255 };
    Vector3     inner[2];
    for ( int s = 0; s < 2; ++s )
    {
        const float   sx = s == 0 ? 1.0f : -1.0f;
        const Vector3 c = onFace( h, sx * 0.30f, v, sc );
        const Vector3 n = Vector3Normalize( c - h.m_centre );
        Vector3       side = Vector3Normalize( Vector3CrossProduct( { 0, 1, 0 }, n ) );
        if ( side.x * sx < 0.0f ) side = side * -1.0f;
        const Vector3 up = Vector3Normalize( Vector3CrossProduct( n, side ) * sx );
        ellipsoid( sb, c, side, n, up, 0.25f * R, 0.04f * R, 0.19f * R, w1( bone ), lens, PLAIN, 0.6f, 4, 12 );
        // The lens's glint.
        ellipsoid( sb, c + n * ( 0.035f * R ) + up * ( 0.06f * R ) + side * ( 0.05f * R ), side, n, up, 0.07f * R, 0.01f * R, 0.04f * R, w1( bone ),
                   { 190, 210, 230, 255 }, PLAIN, 0.0f, 2, 6 );
        inner[s] = c - side * ( 0.24f * R );
        const PathS temple( { c + side * ( 0.24f * R ), onFace( h, sx * 1.1f, v - 0.12f, sc - 0.01f ), onFace( h, sx * 1.5f, v - 0.25f, sc - 0.03f ) } );
        tube( sb, temple, 0.0f, temple.length(), [&]( float ) { return 0.025f * R; }, [&]( float ) { return w1( bone ); }, frame, PLAIN, EndE::CAP, EndE::CAP, 5, 0.4f );
    }
    const PathS bridge( { inner[0], ( inner[0] + inner[1] ) * 0.5f + Vector3{ 0.0f, 0.03f * R, 0.02f * R }, inner[1] } );
    tube( sb, bridge, 0.0f, bridge.length(), [&]( float ) { return 0.03f * R; }, [&]( float ) { return w1( bone ); }, frame, PLAIN, EndE::CAP, EndE::CAP, 5, 0.4f );
}

void addGlasses( SkinMeshBuilder &sb, const HeadBallS &h, int bone )
{
    const Color frame = { 74, 52, 42, 255 };
    const float R = h.m_radii.y, rr = 0.205f * R, tr = 0.033f * R;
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
        const int          n0 = 16;
        for ( int i = 0; i <= n0; ++i )
        {
            const float   a = 2.0f * Pi * i / n0;
            const Vector3 p = c + side * ( rr * std::cos( a ) ) + up * ( rr * std::sin( a ) );
            RingS         r;
            r.m_c = p;
            r.m_x = Vector3Normalize( side * std::cos( a ) + up * std::sin( a ) ), r.m_y = n;
            r.m_rx = r.m_ry = tr, r.m_w = w1( bone ), r.m_col = frame, r.m_line = 0.5f;
            rs.push_back( r );
        }
        loft( sb, rs, 5 );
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

Mesh buildGolfBag( Color bag, Color trim, Color towel )
{
    SkinMeshBuilder sb;
    const WeightS   w = w1( 0 );
    const float     H = 0.74f, r = 0.105f;
    // The bag: a soft round tube, wider at the top, on a darker foot; a band at the top and one round the middle.
    {
        std::vector<RingS> rs;
        auto ring = [&]( float y, float rr, Color c )
        {
            RingS g;
            g.m_c = { 0.0f, y, 0.0f }, g.m_x = { 1, 0, 0 }, g.m_y = { 0, 0, 1 }, g.m_rx = rr, g.m_ry = rr * 0.92f, g.m_w = w, g.m_col = c;
            rs.push_back( g );
        };
        const Color foot = scaleColor( bag, 0.55f );
        ring( 0.0f, 0.0f, foot );
        ring( 0.0f, r * 0.85f, foot );
        ring( 0.025f, r * 0.98f, foot );
        ring( 0.06f, r * 1.0f, foot );
        ring( 0.062f, r * 1.0f, bag );
        ring( 0.36f, r * 1.0f, bag );
        ring( 0.362f, r * 1.04f, trim );
        ring( 0.42f, r * 1.04f, trim );
        ring( 0.422f, r * 1.0f, bag );
        ring( H - 0.07f, r * 1.07f, bag );
        ring( H - 0.068f, r * 1.13f, trim );
        ring( H, r * 1.13f, trim );
        ring( H + 0.004f, r * 1.0f, scaleColor( trim, 0.6f ) );
        ring( H - 0.03f, r * 0.9f, { 40, 34, 32, 255 } );
        loft( sb, rs, 20 );
    }
    // The pocket on the front (+z), the strap round the back.
    ellipsoid( sb, { 0.0f, 0.22f, r * 0.86f }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, r * 0.62f, 0.11f, r * 0.32f, w, trim, PLAIN, 0.8f, 6, 12 );
    ellipsoid( sb, { 0.0f, 0.30f, r * 1.14f }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, r * 0.5f, 0.008f, r * 0.04f, w, scaleColor( trim, 0.7f ), PLAIN, 0.3f, 2, 8 );
    {
        const PathS strap( { Vector3{ r * 0.95f, 0.30f, -r * 0.3f }, Vector3{ r * 1.35f, 0.52f, -r * 0.9f }, Vector3{ r * 0.9f, H - 0.12f, -r * 0.55f } } );
        tube( sb, strap, 0.0f, strap.length(), []( float ) { return 0.016f; }, [&]( float ) { return w; }, trim, PLAIN, EndE::CAP, EndE::CAP, 6, 0.6f );
    }
    // The clubs: three woods in knitted covers with bobbles, two irons' heads.
    const Vector3 at[3] = { { -0.04f, 0.0f, 0.03f }, { 0.035f, 0.0f, 0.045f }, { 0.0f, 0.0f, -0.045f } };
    const Color   cover[3] = { towel, trim, mixColor( bag, towel, 0.5f ) };
    for ( int i = 0; i < 3; ++i )
    {
        const Vector3 base = at[i] + Vector3{ 0.0f, H - 0.02f, 0.0f };
        const Vector3 lean = Vector3Normalize( { at[i].x * 2.0f, 1.0f, at[i].z * 2.0f } );
        const float   up = 0.14f + 0.03f * i;
        const PathS   sock( { base, base + lean * up } );
        tube( sb, sock, 0.0f, sock.length(), [&]( float d ) { return 0.034f + 0.012f * sstep( up * 0.5f, up, d ); }, [&]( float ) { return w; }, cover[i], HAIR,
              EndE::OPEN, EndE::OPEN, 10 );
        const Vector3 head = base + lean * ( up + 0.03f );
        ellipsoid( sb, head, { 1, 0, 0 }, lean, { 0, 0, 1 }, 0.05f, 0.04f, 0.05f, w, cover[i], HAIR, 1.0f, 5, 10 );
        // The bobble on top, in the other colour.
        ellipsoid( sb, head + lean * 0.05f, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.022f, 0.02f, 0.022f, w, i == 0 ? trim : towel, HAIR, 0.8f, 4, 8 );
    }
    for ( int i = 0; i < 2; ++i )
    {
        const Vector3 base = { i == 0 ? 0.06f : -0.065f, H - 0.02f, i == 0 ? -0.02f : -0.01f };
        const PathS   shaft( { base, base + Vector3{ base.x * 0.4f, 0.12f, 0.0f } } );
        tube( sb, shaft, 0.0f, shaft.length(), []( float ) { return 0.0065f; }, [&]( float ) { return w; }, { 200, 205, 212, 255 }, PLAIN, EndE::OPEN, EndE::CAP, 6, 0.5f );
        const Vector3 top = base + Vector3{ base.x * 0.4f, 0.13f, 0.0f };
        ellipsoid( sb, top + Vector3{ ( i == 0 ? 1.0f : -1.0f ) * 0.02f, 0.0f, 0.0f }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.035f, 0.022f, 0.008f, w,
                   { 196, 202, 210, 255 }, PLAIN, 0.6f, 3, 8 );
    }
    // The towel from a ring at the top band: a soft cloth hanging down the side, its fringe darker.
    {
        const Vector3 ring = { -r * 1.12f, H - 0.04f, r * 0.2f };
        ellipsoid( sb, ring, { 0, 0, 1 }, { 0, 1, 0 }, { 1, 0, 0 }, 0.02f, 0.02f, 0.006f, w, { 214, 190, 110, 255 }, PLAIN, 0.4f, 3, 8 );
        std::vector<VtxS> g;
        const int         rows = 6, cols = 5;
        for ( int i = 0; i < rows; ++i )
            for ( int j = 0; j < cols; ++j )
            {
                const float t = static_cast<float>( i ) / ( rows - 1 ), u = static_cast<float>( j ) / ( cols - 1 ) - 0.5f;
                VtxS        v;
                v.m_p = ring + Vector3{ -0.012f - 0.02f * t - 0.008f * std::sin( u * Pi ), -0.02f - 0.2f * t, u * ( 0.07f + 0.03f * t ) };
                v.m_w = w, v.m_c = i == rows - 1 ? scaleColor( towel, 0.82f ) : towel, v.m_kind = PLAIN, v.m_line = 0.6f;
                g.push_back( v );
            }
        sb.surface( g, rows, cols, false, true );
    }
    return sb.build();
}

Mesh buildTeePeg( Color c )
{
    SkinMeshBuilder sb;
    const WeightS   w = w1( 0 );
    std::vector<RingS> rs;
    auto ring = [&]( float y, float rr )
    {
        RingS g;
        g.m_c = { 0.0f, y, 0.0f }, g.m_x = { 1, 0, 0 }, g.m_y = { 0, 0, 1 }, g.m_rx = g.m_ry = rr, g.m_w = w, g.m_col = c, g.m_line = 0.5f;
        rs.push_back( g );
    };
    ring( -0.054f, 0.0f );
    ring( -0.05f, 0.0018f );
    ring( -0.012f, 0.0028f );
    ring( -0.004f, 0.0055f );
    ring( 0.0f, 0.0085f );
    ring( 0.0012f, 0.0075f );
    ring( -0.002f, 0.005f );
    loft( sb, rs, 10 );
    return sb.build();
}

}   // namespace evergreen
