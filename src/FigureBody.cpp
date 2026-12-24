/**
 * @file FigureBody.cpp
 * @brief The golfers' stylised bodies, built procedurally as one skinned mesh (see FigureBody.h).
 * @author Rene Weller
 */
#include "FigureBody.h"

#include "FigureMesh.h"
#include "Outfit.h"

namespace evergreen
{

using namespace fig;

namespace
{

/** @brief The skeleton's bones the body hangs on. */
struct BonesS
{
    int m_pelvis, m_s1, m_s2, m_s3, m_neck, m_head;
    int m_up[2], m_lo[2], m_hand[2], m_thumb[2], m_thigh[2], m_calf[2], m_foot[2], m_ball[2];
    int m_mid[2], m_index[2], m_pinky[2], m_thumb3[2];

    explicit BonesS( const SkinModel &m )
    {
        m_pelvis = m.bone( "pelvis" ), m_s1 = m.bone( "spine_01" ), m_s2 = m.bone( "spine_02" ), m_s3 = m.bone( "spine_03" );
        m_neck = m.bone( "neck_01" ), m_head = m.head();
        for ( int s = 0; s < 2; ++s )
        {
            const std::string x = s == 0 ? "_l" : "_r";
            m_up[s] = m.bone( "upperarm" + x ), m_lo[s] = m.bone( "lowerarm" + x ), m_hand[s] = m.bone( "hand" + x );
            m_thumb[s] = m.bone( "thumb_01" + x ), m_thumb3[s] = m.bone( "thumb_03" + x );
            m_mid[s] = m.bone( "middle_01" + x ), m_index[s] = m.bone( "index_01" + x ), m_pinky[s] = m.bone( "pinky_01" + x );
            m_thigh[s] = m.bone( "thigh" + x ), m_calf[s] = m.bone( "calf" + x ), m_foot[s] = m.bone( "foot" + x ), m_ball[s] = m.bone( "ball" + x );
        }
    }
};

}   // namespace

Vector3 onFace( const HeadBallS &h, float u, float v, float scale )
{
    const Vector3 d = { std::cos( v ) * std::sin( u ), std::sin( v ), std::cos( v ) * std::cos( u ) };
    return h.m_centre + Vector3{ d.x * h.m_radii.x, d.y * h.m_radii.y, d.z * h.m_radii.z } * scale;
}

FigureBodyS buildFigureBody( const SkinModel &m, const std::vector<Transform> &rest, const CharacterS &g )
{
    const FigureS  &f = g.m_figure;
    const BonesS    B( m );
    auto            J = [&]( int b ) { return rest[b].translation; };
    SkinMeshBuilder sb;
    FigureBodyS     out;
    const float     bw = f.m_build;
    const Color     skin = g.m_skin, top = g.m_shirt, top2 = f.m_top2, legs = g.m_trousers, shoes = g.m_shoes;
    const Color     socks = f.m_socks, glove = f.m_glove, hairC = f.m_hairColor;
    const bool      polo = f.m_top == TopE::POLO, jacket = f.m_top == TopE::JACKET, sweater = f.m_top == TopE::SWEATER || jacket, vest = f.m_top == TopE::VEST;
    const FaceS    &fc = f.m_face;
    const LegwearE  lw = f.m_legwear;

    // ---- The torso: a soft bean from the seat to the neck, its rings weighted along the spine. ----
    const float yThigh = J( B.m_thigh[0] ).y;
    const float y0 = yThigh - 0.035f, y1 = J( B.m_neck ).y + 0.005f, H = y1 - y0;
    const float zSpine = J( B.m_s2 ).z;
    const float tWaist = 0.27f;
    const float yWaist = y0 + tWaist * H;
    const float ts[] = { 0.00f, 0.10f, 0.25f, 0.48f, 0.70f, 0.84f, 0.93f, 1.00f };
    const float rxs[] = { 0.120f, 0.158f, 0.170f, 0.165f, 0.155f, 0.140f, 0.112f, 0.060f };
    const float rzs[] = { 0.100f, 0.124f, 0.132f, 0.134f, 0.124f, 0.108f, 0.086f, 0.052f };
    const float zcs[] = { -0.020f, -0.020f, -0.016f, -0.006f, -0.004f, -0.012f, -0.020f, -0.024f };
    auto bump = [&]( float t ) { return std::exp( -( t - 0.42f ) * ( t - 0.42f ) / ( 2.0f * 0.16f * 0.16f ) ); };
    auto beanX = [&]( float t ) { return ( curve( ts, rxs, 8, t ) + f.m_belly * 0.022f * bump( t ) ) * bw; };
    auto beanZ = [&]( float t ) { return ( curve( ts, rzs, 8, t ) + f.m_belly * 0.055f * bump( t ) ) * bw; };
    auto beanC = [&]( float t ) { return zSpine + curve( ts, zcs, 8, t ) + f.m_belly * 0.035f * bump( t ); };
    // Along the spine: each bone's share by height (hat functions between the bones' middles).
    const float hP = J( B.m_pelvis ).y, h1 = J( B.m_s1 ).y, h2 = J( B.m_s2 ).y, h3 = J( B.m_s3 ).y, hN = J( B.m_neck ).y;
    auto        spineW = [&]( float y ) -> WeightS
    {
        const float mP = ( hP + h1 ) * 0.5f, m1 = ( h1 + h2 ) * 0.5f, m2 = ( h2 + h3 ) * 0.5f, m3 = ( h3 + hN ) * 0.5f;
        if ( y <= mP ) return w1( B.m_pelvis );
        if ( y <= m1 ) return w2( B.m_pelvis, B.m_s1, ( y - mP ) / ( m1 - mP ) );
        if ( y <= m2 ) return w2( B.m_s1, B.m_s2, ( y - m1 ) / ( m2 - m1 ) );
        if ( y <= m3 ) return w2( B.m_s2, B.m_s3, ( y - m2 ) / ( m3 - m2 ) );
        return w2( B.m_s3, B.m_neck, ( y - ( hN - 0.01f ) ) / 0.05f );
    };
    const bool  skirt = lw == LegwearE::SKIRT;
    const Color below = legs;
    {
        std::vector<RingS> rs;
        auto ring = [&]( float t, float k, float dy, Color c, float kind )
        {
            RingS r;
            const float y = y0 + t * H + dy;
            r.m_c = { 0.0f, y, beanC( t ) };
            r.m_x = { 1, 0, 0 }, r.m_y = { 0, 0, 1 };
            r.m_rx = beanX( t ) * k, r.m_ry = beanZ( t ) * k;
            r.m_w = spineW( y ), r.m_col = c, r.m_kind = kind;
            rs.push_back( r );
        };
        // The seat: a round bottom.
        for ( int k = 0; k < 5; ++k )
        {
            const float a = 0.5f * Pi * k / 5;
            ring( 0.0f, std::sin( a ), -0.055f * std::cos( a ), below, PLAIN );
        }
        const int n = 14;
        for ( int i = 0; i <= n; ++i )
        {
            const float t = static_cast<float>( i ) / n;
            if ( t < tWaist && ( i + 1.0f ) / n > tWaist )
            {
                ring( t, 1.0f, 0.0f, below, PLAIN );
                ring( tWaist - 0.002f, 1.0f, 0.0f, below, PLAIN );
                ring( tWaist + 0.002f, 1.0f, 0.0f, top, TOP );
                continue;
            }
            ring( t, 1.0f, 0.0f, t < tWaist ? below : top, t < tWaist ? PLAIN : TOP );
        }
        // Closed over the neck's root.
        ring( 1.0f, 0.75f, 0.006f, top, TOP );
        loft( sb, rs, 20 );
    }
    out.m_bellyY = y0 + 0.45f * H, out.m_chestY = y0 + 0.72f * H;
    out.m_belly = beanZ( 0.45f ), out.m_chest = beanZ( 0.72f ), out.m_bellyZ = beanC( 0.45f );
    out.m_bellyX = beanX( 0.45f ) * 0.9f, out.m_chestX = beanX( 0.72f ) * 0.8f;
    out.m_bellyH = 0.24f * H, out.m_chestH = 0.18f * H;
    out.m_stripes = 4.5f / ( H * ( 1.0f - tWaist ) );
    out.m_vee = { y0 + 0.60f * H, 0.55f, zSpine - 0.01f };

    // A ring round the torso at a height: a belt, a rib, a hem (r: out from the bean, th: its half height).
    auto band = [&]( float t, float outScale, float halfH, Color c, float kind, bool lip )
    {
        std::vector<RingS> rs;
        auto ring = [&]( float tt, float k, float dy, Color cc )
        {
            RingS r;
            const float y = y0 + tt * H + dy;
            r.m_c = { 0.0f, y, beanC( tt ) };
            r.m_y = { 0, 0, 1 };
            r.m_rx = beanX( tt ) * k, r.m_ry = beanZ( tt ) * k;
            r.m_w = spineW( y ), r.m_col = cc, r.m_kind = kind;
            rs.push_back( r );
        };
        const float dt = halfH / H;
        ring( t + dt * 1.6f, 0.99f, 0.0f, c );
        ring( t + dt, outScale, 0.0f, c );
        ring( t, outScale + 0.012f, 0.0f, c );
        ring( t - dt, outScale + ( lip ? 0.02f : 0.0f ), 0.0f, c );
        ring( t - dt * 1.3f, outScale - 0.01f, 0.0f, scaleColor( c, 0.7f ) );
        ring( t - dt * 0.2f, 0.98f, 0.0f, scaleColor( c, 0.6f ) );
        loft( sb, rs, 18 );
    };
    if ( polo && !skirt )
    {
        // Tucked in: a belt with a buckle.
        band( tWaist, 1.045f, 0.016f, { 92, 62, 44, 255 }, PLAIN, false );
        const float   t = tWaist;
        const Vector3 c = { 0.0f, y0 + t * H, beanC( t ) + beanZ( t ) * 1.06f };
        ellipsoid( sb, c, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.022f, 0.017f, 0.008f, spineW( c.y ), { 222, 184, 96, 255 }, PLAIN, 0.6f, 4, 10 );
    }
    else if ( skirt )
        band( tWaist, 1.04f, 0.014f, scaleColor( legs, 0.85f ), PLAIN, false );
    else
        band( tWaist - 0.02f, 1.05f, 0.022f, scaleColor( vest ? top : top, 0.86f ), PLAIN, true );

    // The collar: a polo's turned-down collar (open at the front), a sweater's rib.
    {
        const Vector3 nc = { 0.0f, y1, beanC( 1.0f ) + 0.004f };
        const float   rn = beanX( 1.0f ) * 1.02f;
        if ( polo || vest )
        {
            const Color        cc = polo ? top2 : top2;
            const int          cols = 18, rows = 5;
            std::vector<VtxS>  gv;
            const float        gap = 0.34f;
            for ( int i = 0; i < rows; ++i )
                for ( int j = 0; j < cols; ++j )
                {
                    const float ph = gap + ( 2.0f * Pi - 2.0f * gap ) * j / ( cols - 1 );
                    const float front = std::pow( std::max( std::cos( ph ), 0.0f ), 3.0f );
                    // Up the stand, over the fold, down and out to the points.
                    const float rr[rows] = { 0.96f, 1.02f, 1.07f, 1.20f, 1.30f + 0.12f * front };
                    const float yy[rows] = { -0.012f, 0.020f, 0.028f, 0.006f, -0.012f - 0.026f * front };
                    VtxS v;
                    v.m_p = nc + Vector3{ std::sin( ph ) * rn * rr[i], yy[i], std::cos( ph ) * beanZ( 1.0f ) * 1.05f * rr[i] };
                    v.m_w = spineW( v.m_p.y ), v.m_c = i == 0 ? scaleColor( cc, 0.8f ) : cc, v.m_kind = PLAIN, v.m_line = 0.8f;
                    gv.push_back( v );
                }
            sb.surface( gv, rows, cols, false, true );
        }
        else
        {
            std::vector<RingS> rs;
            const float        th = jacket ? 0.022f : 0.012f;   // a jacket's collar stands up higher
            for ( int i = 0; i <= 6; ++i )
            {
                const float a = 2.0f * Pi * i / 6;
                RingS       r;
                r.m_c = nc + Vector3{ 0, th + th * std::sin( a ), 0 };
                r.m_y = { 0, 0, 1 };
                r.m_rx = rn * 1.02f + 0.012f * std::cos( a ), r.m_ry = beanZ( 1.0f ) * 1.06f + 0.012f * std::cos( a );
                r.m_w = spineW( r.m_c.y ), r.m_col = scaleColor( top, 0.86f ), r.m_kind = PLAIN;
                rs.push_back( r );
            }
            loft( sb, rs, 24 );
            if ( jacket )
            {
                // The hood rolled up in the collar at the back.
                const Vector3 hc = nc + Vector3{ 0.0f, 0.02f, -beanZ( 1.0f ) * 0.95f };
                ellipsoid( sb, hc, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, rn * 1.05f, 0.045f, 0.05f, spineW( hc.y - 0.02f ), scaleColor( top, 0.95f ), PLAIN, 1.0f,
                           6, 16 );
            }
        }
    }

    // ---- The head: a big, slightly wide ball on a short neck. ----
    HeadBallS &hb = out.m_head;
    const float R = 0.20f * f.m_head;
    hb.m_radii = { R * 1.04f, R * 0.96f, R * 0.99f };
    hb.m_centre = J( B.m_head ) + Vector3{ 0.0f, 0.80f * R, 0.06f * R };
    {
        PathS neck( { Vector3{ 0.0f, y1 - 0.04f, beanC( 1.0f ) }, hb.m_centre } );
        const int nk = B.m_neck, hd = B.m_head;
        tube( sb, neck, 0.0f, neck.length() * 0.7f, [&]( float ) { return 0.05f * bw; },
              [&]( float s ) { return w2( nk, hd, ( s - 0.03f ) / 0.05f ); }, skin, PLAIN, EndE::OPEN, EndE::OPEN, 12 );
        ellipsoid( sb, hb.m_centre, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, hb.m_radii.x, hb.m_radii.y, hb.m_radii.z, w1( hd ), skin, FACE, 1.0f, 18,
                   30 );
        // Small round ears, a button nose.
        for ( int s = 0; s < 2; ++s )
        {
            const float   sx = s == 0 ? 1.0f : -1.0f;
            const Vector3 c = onFace( hb, sx * 1.52f, -0.08f, 0.97f );
            const Vector3 nrm = Vector3Normalize( { sx, 0.0f, -0.12f } );
            const float   ek = fc.m_ears;
            ellipsoid( sb, c, Vector3Normalize( Vector3CrossProduct( nrm, { 0, 1, 0 } ) ), { 0, 1, 0 }, nrm, 0.11f * R * ek, 0.17f * R * ek, 0.11f * R * std::sqrt( ek ), w1( hd ),
                       tint( skin, 0.97f ), PLAIN, 0.7f, 5, 8 );
        }
        const float   nsz = fc.m_nose, nl = fc.m_noseLong;
        const float   rosy = 0.13f * clampf( ( nsz - 1.0f ) / 0.5f, 0.0f, 1.0f ) * clampf( ( skin.g - 80.0f ) / 100.0f, 0.0f, 1.0f );   // a big nose is a little rosy
        const Vector3 nose = onFace( hb, 0.0f, FaceNoseV, 0.975f + 0.03f * ( nl - 1.0f ) * nsz );
        const Vector3 nn = Vector3Normalize( nose - hb.m_centre );
        ellipsoid( sb, nose, { 1, 0, 0 }, Vector3Normalize( Vector3CrossProduct( nn, { 1, 0, 0 } ) ), nn, 0.085f * R * nsz, 0.068f * R * nsz, 0.075f * R * nsz * nl, w1( hd ),
                   Color{ static_cast<unsigned char>( std::min( 255.0f, skin.r * 1.02f ) ), static_cast<unsigned char>( skin.g * ( 0.90f - rosy ) ),
                          static_cast<unsigned char>( skin.b * ( 0.88f - rosy ) ), 255 },
                   PLAIN, 0.5f, 6, 12 );
    }

    // ---- Hair and beard: soft shells over the ball. ----
    {
        const int hd = B.m_head;
        HairE     style = f.m_hair;
        const bool cap = f.m_headwear == HeadwearE::CAP || f.m_headwear == HeadwearE::FLATCAP || f.m_headwear == HeadwearE::BOBBLE ||
                         f.m_headwear == HeadwearE::EARHAT || f.m_headwear == HeadwearE::SKIPPER || f.m_headwear == HeadwearE::WOOLHAT ||
                         f.m_headwear == HeadwearE::POINTED;
        auto front = [&]( float ph, float f0, float s0, float b0 )
        {
            // The edge's angle from the crown: f0 over the face, s0 at the sides, b0 at the back.
            const float c = std::cos( ph );
            return c >= 0.0f ? lerpf( s0, f0, std::pow( c, 1.4f ) ) : lerpf( s0, b0, std::pow( -c, 1.2f ) );
        };
        auto fwd = [&]( float ph ) { return std::pow( std::max( std::cos( ph ), 0.0f ), 2.0f ); };
        switch ( style )
        {
        case HairE::BUZZED:
            hb.m_hair = 1.035f;
            shell( sb, hb, [&]( float ph ) { return front( ph, 0.92f, 1.50f, 2.05f ); }, []( float, float ) { return 1.035f; }, w1( hd ), hairC, HAIR );
            break;
        case HairE::PARTED:
        {
            hb.m_hair = 1.08f;
            const float side = 1.0f;
            shell(
                sb, hb,
                [&]( float ph )
                {
                    // A fringe swept to one side, falling lower there.
                    const float sweep = sstep( -0.4f, 0.9f, ph * side ) * fwd( ph );
                    return front( ph, 0.96f, 1.52f, 2.12f ) + 0.26f * sweep + 0.04f * std::sin( ph * 9.0f ) * fwd( ph );
                },
                [&]( float th, float ) { return 1.065f + 0.025f * std::cos( th ) * std::cos( th ); }, w1( hd ), hairC, HAIR );
            if ( !cap )
            {
                // A cowlick at the crown.
                const Vector3 c = fromCrown( hb, 0.35f, Pi, 1.09f );
                ellipsoid( sb, c, { 1, 0, 0 }, Vector3Normalize( { 0, 0.8f, 0.6f } ), Vector3Normalize( { 0, -0.6f, 0.8f } ), 0.07f * R, 0.16f * R, 0.06f * R,
                           w1( hd ), hairC, HAIR, 0.8f, 6, 10 );
            }
            break;
        }
        case HairE::LONG:
            hb.m_hair = 1.10f;
            shell(
                sb, hb,
                [&]( float ph )
                {
                    // Bangs with soft points, a bob round the cheeks and the neck.
                    const float tips = 0.07f * std::pow( std::fabs( std::cos( ph * 5.0f ) ), 3.0f ) * fwd( ph );
                    return front( ph, 1.02f, 2.30f, 2.55f ) + tips;
                },
                [&]( float th, float ph ) { return 1.075f + 0.11f * sstep( 1.3f, 2.4f, th ) * ( 1.0f - 0.6f * fwd( ph ) ); }, w1( hd ), hairC, HAIR );
            break;
        case HairE::BUNS:
        {
            hb.m_hair = 1.05f;
            hb.m_top = 1.4f;
            shell( sb, hb, [&]( float ph ) { return front( ph, 0.86f, 1.50f, 2.10f ); },
                   [&]( float th, float ph ) { return 1.05f + 0.015f * std::sin( ph * 14.0f ) * std::sin( th ); }, w1( hd ), hairC, HAIR );
            const Vector3 c = fromCrown( hb, 0.45f, Pi, 1.18f );
            ellipsoid( sb, c, { 1, 0, 0 }, Vector3Normalize( { 0, 0.9f, -0.4f } ), Vector3Normalize( { 0, 0.4f, 0.9f } ), 0.36f * R, 0.30f * R, 0.34f * R,
                       w1( hd ), hairC, HAIR, 1.0f, 8, 16 );
            break;
        }
        case HairE::PONYTAIL:
        {
            hb.m_hair = 1.06f;
            shell(
                sb, hb,
                [&]( float ph )
                {
                    const float tips = 0.06f * std::pow( std::fabs( std::cos( ph * 4.0f ) ), 3.0f ) * fwd( ph );
                    return front( ph, 1.0f, 1.62f, 2.0f ) + tips;
                },
                []( float, float ) { return 1.06f; }, w1( hd ), hairC, HAIR );
            const Vector3 root = fromCrown( hb, 1.35f, Pi, 1.04f );
            const Vector3 d = Vector3Normalize( { 0, -0.72f, -0.70f } ), o = Vector3Normalize( { 0, 0.70f, -0.72f } );
            // The tail hangs on a free bone of its own: it sways with the swing (Golfer).
            const int tail = m.bone( "index_04_leaf_l" );
            out.m_sway[0] = tail, out.m_swayRoot[0] = root;
            ellipsoid( sb, root + d * ( 0.42f * R ) + o * ( 0.02f * R ), { 1, 0, 0 }, d, o, 0.24f * R, 0.46f * R, 0.20f * R, w1( tail >= 0 ? tail : hd ), hairC, HAIR, 1.0f,
                       10, 14 );
            ellipsoid( sb, root + d * ( 0.02f * R ), { 1, 0, 0 }, d, o, 0.12f * R, 0.06f * R, 0.12f * R, w1( hd ), top2, PLAIN, 0.6f, 4, 8 );
            break;
        }
        default: hb.m_hair = 1.0f; break;
        }
        if ( f.m_beard > 0.0f )
        {
            const float k = clampf( f.m_beard, 0.0f, 1.0f );
            // A round, soft beard from ear to ear, below the mouth; a little moustache over it.
            shell(
                sb, hb,
                [&]( float ph )
                {
                    const float c = std::cos( ph );
                    if ( c < 0.0f ) return lerpf( lerpf( 0.9f, 1.28f, k ), 0.6f, -c );
                    // open round the mouth: the smile shows in it
                    const float a = std::atan2( std::sin( ph ), c ) / 0.30f;
                    return lerpf( lerpf( 0.9f, 1.28f, k ), lerpf( 0.82f, 1.06f, k ), std::pow( c, 0.8f ) ) - ( 0.05f + 0.10f * k ) * std::exp( -a * a );
                },
                [&]( float th, float ph ) { return 1.04f + ( 0.06f + 0.10f * k ) * fwd( ph ) * ( 1.0f - sstep( 0.2f, 1.05f, th ) ) + 0.02f * fwd( ph ); }, w1( hd ), hairC,
                HAIR, true );
            for ( int s = 0; s < 2; ++s )
            {
                const float   sx = s == 0 ? 1.0f : -1.0f;
                const Vector3 c = onFace( hb, sx * 0.105f, -0.318f, 1.005f );
                const Vector3 nrm = Vector3Normalize( c - hb.m_centre );
                const Vector3 along = Vector3Normalize( { sx, -0.30f, 0.0f } );
                ellipsoid( sb, c, along, Vector3Normalize( Vector3CrossProduct( nrm, along ) ), nrm, 0.13f * R, 0.048f * R, 0.05f * R, w1( hd ), hairC, HAIR,
                           0.6f, 5, 10 );
            }
        }
    }

    {
        const int bob = m.bone( "middle_04_leaf_l" );
        if ( addHeadwear( sb, hb, B.m_head, f.m_headwear, g.m_cap, f.m_headwear2, bob, &out.m_swayRoot[1] ) ) out.m_sway[1] = bob;
    }
    if ( f.m_glasses ) addGlasses( sb, hb, B.m_head );
    if ( f.m_accessories & ACC_SUNGLASSES ) addSunglasses( sb, hb, B.m_head, f.m_accessory, f.m_headwear );
    if ( f.m_accessories & ACC_BLOSSOM )
    {
        // A cherry blossom clipped in the hair over the left ear: five pink petals round a yellow heart.
        const int     hd = B.m_head;
        const float   Rh = hb.m_radii.y;
        const Vector3 c = onFace( hb, 1.05f, 0.42f, hb.m_hair + 0.015f );
        const Vector3 n = Vector3Normalize( c - hb.m_centre );
        Vector3       tx, ty;
        across( n, tx, ty );
        for ( int k = 0; k < 5; ++k )
        {
            const float   a = 2.0f * Pi * k / 5.0f + 0.3f;
            const Vector3 d = tx * std::cos( a ) + ty * std::sin( a );
            ellipsoid( sb, c + d * ( 0.13f * Rh ) + n * ( 0.015f * Rh ), d, Vector3CrossProduct( n, d ), n, 0.12f * Rh, 0.09f * Rh, 0.03f * Rh, w1( hd ),
                       { 248, 182, 202, 255 }, PLAIN, 0.5f, 3, 8 );
        }
        ellipsoid( sb, c + n * ( 0.045f * Rh ), tx, ty, n, 0.055f * Rh, 0.055f * Rh, 0.03f * Rh, w1( hd ), { 250, 214, 96, 255 }, PLAIN, 0.3f, 3, 8 );
    }

    // ---- Things at the neck: a scarf, a bow tie, a neckerchief. ----
    {
        const Vector3 nc = { 0.0f, y1, beanC( 1.0f ) + 0.004f };
        const float   rnx = beanX( 1.0f ) * 1.02f, rnz = beanZ( 1.0f ) * 1.05f;
        const Color   a1 = f.m_accessory, a2 = f.m_accessory2;
        if ( f.m_accessories & ACC_SCARF )
        {
            // A fat knitted roll round the neck in stripes, two ends hanging down the front, one longer.
            std::vector<RingS> rs;
            const int          n = 28;
            for ( int i = 0; i <= n; ++i )
            {
                const float   a = 2.0f * Pi * i / n;
                const Vector3 c = nc + Vector3{ std::sin( a ) * ( rnx + 0.012f ), 0.022f - 0.012f * std::cos( a ), std::cos( a ) * ( rnz + 0.012f ) };
                RingS         r;
                r.m_c = c;
                r.m_x = Vector3Normalize( { std::sin( a ), 0.0f, std::cos( a ) } ), r.m_y = { 0, 1, 0 };
                r.m_rx = 0.030f, r.m_ry = 0.026f;
                r.m_w = spineW( c.y - 0.03f ), r.m_col = ( i / 2 ) % 2 ? a2 : a1, r.m_kind = HAIR, r.m_line = 0.9f;
                rs.push_back( r );
            }
            loft( sb, rs, 10 );
            for ( int e = 0; e < 2; ++e )
            {
                const float   sx = e == 0 ? 1.0f : -1.0f;
                const float   len = e == 0 ? 0.20f : 0.14f;
                const Vector3 p0 = nc + Vector3{ sx * rnx * 0.45f, 0.0f, rnz + 0.02f };
                std::vector<RingS> es;
                for ( int i = 0; i <= 6; ++i )
                {
                    const float t = i / 6.0f;
                    const float z = beanC( clampf( 1.0f - t * len / H, 0.0f, 1.0f ) ) + beanZ( clampf( 1.0f - t * len / H, 0.0f, 1.0f ) ) + 0.02f;
                    RingS       r;
                    r.m_c = { p0.x + sx * 0.01f * t, p0.y - len * t, std::max( z, p0.z * ( 1.0f - t ) + z * t ) };
                    r.m_x = { 1, 0, 0 }, r.m_y = { 0, 0, 1 };
                    r.m_rx = 0.034f, r.m_ry = 0.010f;
                    r.m_w = spineW( r.m_c.y ), r.m_col = i % 2 ? a2 : a1, r.m_kind = HAIR;
                    if ( i == 6 ) r.m_rx = 0.032f, r.m_ry = 0.004f;
                    es.push_back( r );
                }
                loft( sb, es, 10 );
            }
        }
        if ( f.m_accessories & ACC_BOWTIE )
        {
            const Vector3 c = nc + Vector3{ 0.0f, -0.012f, rnz + 0.012f };
            const WeightS w = spineW( c.y );
            for ( int s = 0; s < 2; ++s )
            {
                const float sx = s == 0 ? 1.0f : -1.0f;
                ellipsoid( sb, c + Vector3{ sx * 0.030f, 0.0f, -0.002f }, Vector3Normalize( { sx, 0.0f, -0.25f * sx } ), { 0, 1, 0 }, { 0, 0, 1 }, 0.030f, 0.022f, 0.010f,
                           w, a1, PLAIN, 0.7f, 5, 10 );
            }
            ellipsoid( sb, c + Vector3{ 0.0f, 0.0f, 0.006f }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.011f, 0.013f, 0.008f, w, scaleColor( a1, 0.8f ), PLAIN, 0.6f,
                       4, 8 );
        }
        if ( f.m_accessories & ACC_BANDANA )
        {
            // Knotted at the throat, a triangle hanging on the chest.
            const Vector3 k = nc + Vector3{ 0.0f, -0.01f, rnz + 0.008f };
            const WeightS w = spineW( k.y - 0.02f );
            std::vector<RingS> rs;
            for ( int i = 0; i <= 10; ++i )
            {
                const float   a = 2.0f * Pi * i / 10;
                RingS         r;
                r.m_c = nc + Vector3{ std::sin( a ) * ( rnx + 0.004f ), 0.004f - 0.006f * std::cos( a ), std::cos( a ) * ( rnz + 0.004f ) };
                r.m_x = Vector3Normalize( { std::sin( a ), 0.0f, std::cos( a ) } ), r.m_y = { 0, 1, 0 };
                r.m_rx = 0.012f, r.m_ry = 0.014f, r.m_w = spineW( r.m_c.y - 0.03f ), r.m_col = a1;
                rs.push_back( r );
            }
            loft( sb, rs, 8 );
            std::vector<VtxS> gv;
            const int         rows = 5, cols = 7;
            for ( int i = 0; i < rows; ++i )
                for ( int j = 0; j < cols; ++j )
                {
                    const float t = static_cast<float>( i ) / ( rows - 1 ), u = static_cast<float>( j ) / ( cols - 1 ) - 0.5f;
                    const float y = k.y - 0.11f * t;
                    const float tt = clampf( ( y - y0 ) / H, 0.0f, 1.0f );
                    VtxS        v;
                    v.m_p = { u * 0.11f * ( 1.0f - t ), y, beanC( tt ) + beanZ( tt ) * std::sqrt( std::max( 1.0f - 4.0f * u * u * ( 1.0f - t ) * 0.5f, 0.2f ) ) + 0.008f };
                    v.m_w = spineW( y ), v.m_c = ( ( i + j ) % 3 == 0 && i > 0 && i < rows - 1 ) ? a2 : a1, v.m_kind = PLAIN, v.m_line = 0.7f;
                    gv.push_back( v );
                }
            sb.surface( gv, rows, cols, false, true );
            ellipsoid( sb, k, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.017f, 0.014f, 0.012f, w, scaleColor( a1, 0.85f ), PLAIN, 0.6f, 4, 8 );
        }
    }

    if ( f.m_accessories & ACC_EDELWEISS )
    {
        // An edelweiss pin on the left of the chest: a star of woolly white petals round a cluster of yellow dots.
        const float   t = 0.80f;
        const float   y = y0 + t * H;
        const Vector3 c = { 0.48f * beanX( t ), y, beanC( t ) + beanZ( t ) * 0.90f + 0.008f };
        const Vector3 n = Vector3Normalize( { 0.35f, 0.15f, 1.0f } );
        Vector3       tx, ty;
        across( n, tx, ty );
        const WeightS w = spineW( y );
        for ( int k = 0; k < 7; ++k )
        {
            const float   a = 2.0f * Pi * k / 7.0f;
            const Vector3 d = tx * std::cos( a ) + ty * std::sin( a );
            ellipsoid( sb, c + d * 0.024f, d, Vector3CrossProduct( n, d ), n, 0.022f, 0.009f, 0.005f, w, { 246, 246, 236, 255 }, PLAIN, 0.4f, 3, 8 );
        }
        ellipsoid( sb, c + n * 0.004f, tx, ty, n, 0.010f, 0.010f, 0.006f, w, { 226, 206, 96, 255 }, PLAIN, 0.2f, 3, 8 );
    }

    // ---- Arms: soft tubes, sleeves over them, mitten hands (the lead one in its glove). ----
    float armR = 0.05f * bw;
    for ( int s = 0; s < 2; ++s )
    {
        const int   up = B.m_up[s], lo = B.m_lo[s], hand = B.m_hand[s];
        const PathS arm( { J( up ), J( lo ), J( hand ) } );
        const float L1 = arm.m_s[1], L = arm.length();
        auto        r = [&]( float d )
        {
            const float rs = 0.050f * bw, re = 0.042f * bw, rw = 0.034f * bw;
            return d < L1 ? lerpf( rs, re, smooth01( d / L1 ) ) : lerpf( re, rw, ( d - L1 ) / ( L - L1 ) );
        };
        auto w = [&]( float d ) { return d < L1 - 0.03f ? w1( up ) : d < L1 + 0.03f ? w2( up, lo, ( d - L1 + 0.03f ) / 0.06f ) : w2( lo, hand, ( d - L + 0.015f ) / 0.015f ); };
        const bool under = f.m_warm && ( polo || vest );   // dressed for the cold: a long-sleeved layer under the short sleeves
        tube( sb, arm, sweater || under ? L - 0.07f : 0.0f, L, r, w, skin, PLAIN, sweater || under ? EndE::OPEN : EndE::CAP, EndE::CAP, 8 );
        // The sleeve.
        const Color sc = vest ? top2 : top;
        const float kind = vest ? PLAIN : ( f.m_pattern == 1 || f.m_pattern >= 3 || jacket ? SLEEVE : PLAIN );
        if ( under )
        {
            const float e = L - 0.012f;
            const Color uc = scaleColor( top2, 0.94f );
            tube( sb, arm, 0.0f, e, [&]( float d ) { return r( d ) + 0.008f + 0.003f * sstep( L1, e, d ); }, w, uc, PLAIN, EndE::CAP, EndE::HEM, 10 );
            tube( sb, arm, e - 0.04f, e - 0.004f, [&]( float d ) { return r( d ) + 0.011f; }, w, scaleColor( uc, 0.86f ), PLAIN, EndE::OPEN, EndE::OPEN, 10 );
        }
        if ( polo || vest )
        {
            const float e = 0.56f * L1;
            tube( sb, arm, 0.0f, e, [&]( float d ) { return r( d ) + 0.014f + 0.012f * sstep( 0.3f * e, e, d ); }, w, sc, kind, EndE::CAP, EndE::HEM, 10 );
            armR = std::max( armR, r( 0.0f ) + 0.02f );
        }
        else
        {
            const float e = L - 0.012f;
            tube( sb, arm, 0.0f, e, [&]( float d ) { return r( d ) + 0.013f + 0.004f * sstep( L1, e, d ) - 0.006f * sstep( e - 0.05f, e - 0.03f, d ); }, w,
                  sc, kind, EndE::CAP, EndE::HEM, 10 );
            // The cuff's rib.
            tube( sb, arm, e - 0.045f, e - 0.004f, [&]( float d ) { return r( d ) + 0.012f; }, w, scaleColor( sc, 0.86f ), PLAIN, EndE::OPEN, EndE::OPEN,
                  10 );
            armR = std::max( armR, r( 0.0f ) + 0.015f );
        }
        // The mitten: a soft paddle with a thumb.
        const float   hs = f.m_hands;
        const Vector3 hp = J( hand );
        const Vector3 fd = Vector3Normalize( J( B.m_mid[s] ) - hp );
        Vector3       zd = Vector3Normalize( J( B.m_index[s] ) - J( B.m_pinky[s] ) );
        zd = Vector3Normalize( zd - fd * Vector3DotProduct( zd, fd ) );
        Vector3 nd = Vector3CrossProduct( fd, zd );
        if ( nd.y > 0.0f ) nd = nd * -1.0f;
        // In winter both hands in knitted mittens (a little fuller, a ribbed cuff, no glove's tab).
        const bool  mitt = f.m_mittens.a > 0;
        const Color mc = mitt ? f.m_mittens : s == 0 ? glove : skin;
        const float mk = mitt ? 1.08f : 1.0f;
        ellipsoid( sb, hp + fd * ( 0.058f * hs ) + nd * ( 0.004f * hs ), zd, fd, nd, 0.047f * hs * mk, 0.066f * hs * mk, 0.033f * hs * mk, w1( hand ), mc,
                   mitt ? HAIR : PLAIN, 0.9f, 8, 12 );
        const Vector3 t1 = J( B.m_thumb[s] ), td = Vector3Normalize( J( B.m_thumb3[s] ) - t1 + fd * 0.01f );
        Vector3       tx, ty;
        across( td, tx, ty );
        ellipsoid( sb, t1 + td * ( 0.020f * hs ), tx, td, ty, 0.019f * hs * mk, 0.034f * hs * mk, 0.019f * hs * mk, w1( B.m_thumb[s] ), mc, PLAIN, 0.8f, 5, 8 );
        if ( mitt )
            tube( sb, arm, L - 0.035f, L + 0.012f, [&]( float ) { return 0.042f * bw; }, [&]( float ) { return w1( hand ); }, scaleColor( mc, 0.88f ), HAIR,
                  EndE::HEM, EndE::CAP, 12, 0.8f );
        else if ( s == 0 )
        {
            // The glove's cuff.
            tube( sb, arm, L - 0.03f, L + 0.012f, [&]( float ) { return 0.040f * bw; }, [&]( float ) { return w1( hand ); }, scaleColor( glove, 0.92f ), PLAIN,
                  EndE::HEM, EndE::CAP, 12, 0.8f );
            // On the back of the glove: the strap's tab and a ball marker clipped to it.
            const Vector3 back = nd * -1.0f;
            const Vector3 tab = hp + fd * ( 0.022f * hs ) + back * ( 0.036f * hs );
            ellipsoid( sb, tab, zd, fd, back, 0.030f * hs, 0.020f * hs, 0.008f * hs, w1( hand ), scaleColor( glove, 0.86f ), PLAIN, 0.5f, 3, 10 );
            ellipsoid( sb, tab + back * ( 0.007f * hs ) + zd * ( 0.004f * hs ), zd, fd, back, 0.0125f * hs, 0.0125f * hs, 0.003f * hs, w1( hand ), Color{ 232, 194, 92, 255 }, PLAIN,
                       0.4f, 2, 12 );
        }
    }
    out.m_arm = armR;

    // ---- Legs, trousers or shorts or a skirt, socks, shoes. ----
    for ( int s = 0; s < 2; ++s )
    {
        const int   th = B.m_thigh[s], ca = B.m_calf[s], ft = B.m_foot[s];
        const PathS leg( { J( th ), J( ca ), J( ft ) } );
        const float L1 = leg.m_s[1], L = leg.length();
        auto        r = [&]( float d )
        {
            const float rt = 0.074f * bw, rk = 0.054f * bw, ra = 0.042f * bw;
            return d < L1 ? lerpf( rt, rk, smooth01( d / L1 ) ) : lerpf( rk, ra, smooth01( ( d - L1 ) / ( L - L1 ) ) );
        };
        auto w = [&]( float d ) { return d < L1 - 0.035f ? w1( th ) : d < L1 + 0.035f ? w2( th, ca, ( d - L1 + 0.035f ) / 0.07f ) : w1( ca ); };
        if ( lw != LegwearE::TROUSERS )
        {
            const float s0 = lw == LegwearE::SHORTS ? 0.55f * L1 : lw == LegwearE::PLUSFOURS ? L1 : 0.0f;
            // Dressed for the cold: thick tights in the socks' colour, a shade deeper, instead of bare legs.
            tube( sb, leg, s0, L, [&]( float d ) { return r( d ) + ( f.m_warm ? 0.004f : 0.0f ); }, w, f.m_warm ? scaleColor( socks, 0.86f ) : skin, PLAIN,
                  s0 > 0.0f ? EndE::OPEN : EndE::CAP, EndE::CAP, 8 );
        }
        switch ( lw )
        {
        case LegwearE::TROUSERS:
            tube( sb, leg, 0.0f, L + 0.008f, [&]( float d ) { return r( d ) + 0.016f + 0.010f * sstep( L - 0.08f, L, d ); }, w, legs, PLAIN, EndE::CAP, EndE::HEM, 10 );
            break;
        case LegwearE::SHORTS:
        {
            const float e = 0.80f * L1;
            tube( sb, leg, 0.0f, e, [&]( float d ) { return r( d ) + 0.020f + 0.020f * sstep( 0.3f * e, e, d ); }, w, legs, PLAIN, EndE::CAP, EndE::HEM, 10 );
            break;
        }
        case LegwearE::PLUSFOURS:
        {
            const float e = L1 + 0.32f * ( L - L1 );
            tube( sb, leg, 0.0f, e, [&]( float d ) { return r( d ) + 0.018f + 0.030f * std::sin( Pi * clampf( ( d - 0.4f * L1 ) / ( e - 0.4f * L1 ), 0.0f, 1.0f ) ) * sstep( 0.3f * L1, 0.6f * L1, d ) - 0.006f * sstep( e - 0.03f, e, d ); }, w, legs, PLAIN, EndE::CAP, EndE::HEM, 10 );
            break;
        }
        default: break;
        }
        // Socks: to the calf (to below the knee under plus fours), a ribbed top.
        if ( lw != LegwearE::TROUSERS )
        {
            const float s0 = lw == LegwearE::PLUSFOURS ? L1 + 0.15f * ( L - L1 ) : L1 + 0.5f * ( L - L1 );
            tube( sb, leg, s0, L + 0.01f, [&]( float d ) { return r( d ) + 0.006f + 0.004f * sstep( s0 + 0.03f, s0, d ); }, w, socks,
                  lw == LegwearE::PLUSFOURS ? SOCK : PLAIN, EndE::HEM, EndE::OPEN, 12 );
        }
        // The shoe: a rounded golf shoe on a light sole, a fringed tongue over the laces.
        const float   fs = f.m_feet;
        const Vector3 fp = J( ft ), bp = J( B.m_ball[s] );
        const float   yG = fp.y - 0.086f * fs;
        const float   zHeel = fp.z - 0.072f * fs, zToe = bp.z + 0.118f * fs, sole = 0.022f * fs;
        const int     ball = B.m_ball[s];
        auto          shoeW = [&]( Vector3 p ) { return w2( ft, ball, ( p.z - ( bp.z - 0.03f * fs ) ) / ( 0.05f * fs ) ); };
        auto          env = [&]( float a ) { return std::pow( std::max( 1.0f - std::pow( std::fabs( 2.0f * a - 1.0f ), 2.4f ), 0.0f ), 1.0f / 2.4f ); };
        {
            std::vector<RingS> rs;
            const int          n = 10;
            for ( int i = 0; i <= n; ++i )
            {
                const float a = static_cast<float>( i ) / n, e = env( a );
                const float z = zHeel + ( zToe - zHeel ) * a;
                const float hw = ( 0.050f + 0.010f * std::sin( Pi * std::min( a * 1.3f, 1.0f ) ) ) * fs;
                const float ht = lerpf( 0.118f, 0.080f, sstep( 0.30f, 0.80f, a ) ) * fs;
                const float rb = 0.016f * fs;
                RingS       rg;
                rg.m_c = { fp.x, yG + sole + rb, z };
                rg.m_x = { 1, 0, 0 }, rg.m_y = { 0, 1, 0 };
                rg.m_rx = hw * e, rg.m_ry = ( ht - sole - rb ) * e, rg.m_ryLow = rb * e;
                rg.m_col = shoes, rg.m_kind = PLAIN;
                rs.push_back( rg );
            }
            loft( sb, rs, 10, shoeW );
            // The sole.
            rs.clear();
            for ( int i = 0; i <= n; ++i )
            {
                const float a = static_cast<float>( i ) / n, e = env( a );
                const float z = zHeel - 0.006f + ( zToe - zHeel + 0.012f ) * a;
                const float hw = ( 0.054f + 0.010f * std::sin( Pi * std::min( a * 1.3f, 1.0f ) ) ) * fs;
                RingS       rg;
                rg.m_c = { fp.x, yG + sole * 0.5f, z };
                rg.m_rx = hw * std::sqrt( e ), rg.m_ry = sole * 0.5f * std::sqrt( e );
                rg.m_col = { 244, 238, 222, 255 }, rg.m_kind = PLAIN, rg.m_line = 0.8f;
                rs.push_back( rg );
            }
            loft( sb, rs, 10, shoeW );
            // The tongue's fringe (a kiltie) over the instep.
            const float   a = 0.52f;
            const Vector3 c = { fp.x, yG + lerpf( 0.118f, 0.080f, sstep( 0.30f, 0.80f, a ) ) * fs * 0.93f, zHeel + ( zToe - zHeel ) * a };
            const Vector3 tilt = Vector3Normalize( { 0, 1, 0.55f } );
            ellipsoid( sb, c, { 1, 0, 0 }, tilt, Vector3Normalize( Vector3CrossProduct( { 1, 0, 0 }, tilt ) ), 0.040f * fs, 0.010f * fs, 0.034f * fs,
                       shoeW( c ), shoes.r + shoes.g + shoes.b > 600 ? Color{ 96, 70, 52, 255 } : Color{ 246, 242, 230, 255 }, PLAIN, 0.6f, 4, 8 );
        }
    }

    // ---- A skirt: flared, pleated, swinging with the thighs a little. ----
    if ( skirt )
    {
        const float yTop = yWaist + 0.01f;
        const float thighLen = Vector3Distance( J( B.m_thigh[0] ), J( B.m_calf[0] ) );
        const float yHem = yThigh - 0.52f * thighLen;
        const float tw = ( yTop - y0 ) / H;
        const int   n = 6, segs = 48;
        std::vector<RingS> rs;
        for ( int i = 0; i <= n + 2; ++i )
        {
            const float t = std::min( static_cast<float>( i ) / n, 1.0f );
            RingS       r;
            const float y = lerpf( yTop, yHem, t ) + ( i > n ? 0.006f * ( i - n ) : 0.0f );
            const float k = i > n ? 1.0f - 0.04f * ( i - n ) : 1.0f;
            r.m_c = { 0.0f, y, beanC( tw ) + 0.01f * t };
            r.m_rx = ( beanX( tw ) * 1.05f + 0.11f * bw * t * t + 0.03f * t ) * k;
            r.m_ry = ( beanZ( tw ) * 1.05f + 0.09f * bw * t * t + 0.03f * t ) * k;
            r.m_col = i > n ? scaleColor( legs, 0.7f ) : legs, r.m_kind = PLAIN;
            rs.push_back( r );
        }
        // Pleats: every other column out a little further down.
        std::vector<VtxS> gv;
        for ( size_t i = 0; i < rs.size(); ++i )
        {
            const float t = std::min( static_cast<float>( i ) / n, 1.0f );
            for ( int j = 0; j < segs; ++j )
            {
                const float a = 2.0f * Pi * j / segs, pleat = 1.0f + 0.04f * t * std::sin( a * 12.0f );
                VtxS        v;
                v.m_p = rs[i].m_c + Vector3{ rs[i].m_rx * pleat * std::sin( a ), 0.0f, rs[i].m_ry * pleat * std::cos( a ) };
                // The front goes with the thighs (sitting: over the lap), the back hangs from the hips.
                const float k = lerpf( 0.12f, 0.46f, sstep( -0.5f, 0.5f, std::cos( a ) ) ) * t;
                const float l = k * sstep( -0.75f, 0.75f, std::sin( a ) ), rr = k - l;
                v.m_w = w3( B.m_pelvis, B.m_thigh[0], B.m_thigh[1], 1.0f - l - rr, l, rr );
                v.m_c = rs[i].m_col, v.m_kind = PLAIN;
                gv.push_back( v );
            }
        }
        sb.surface( gv, static_cast<int>( rs.size() ), segs, true );
    }
    out.m_mesh = sb.build();
    out.m_triangles = sb.triangles();
    return out;
}

}   // namespace evergreen
