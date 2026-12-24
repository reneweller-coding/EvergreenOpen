/**
 * @file Holes_Rebenhang.cpp
 * @brief Rebenhang: a sunny river valley with vineyards (the seventh course). Holes climb and fall along the terraced
 *        valley side and run along the calm river on the valley floor; a side creek, walnut and fruit trees, poplars
 *        on the bank, dry-stone walls and a wine-press hut. Big height changes, slopes that kick the ball.
 *
 * Hole coordinates as in Course.h: +z from the tee towards the green, +x is the player's left. Heights are metres above
 * the river; a hole's own heights only matter relative to each other. The vine terraces are decor spots tagged "vines"
 * (m_angle along the row, i.e. along the slope's contour) in the rough beside the fairways, the dry-stone walls spots
 * tagged "wall"; the river is a water band (Course.h: WaterBandS) with one level and a gentle current.
 *
 * @author Rene Weller
 */
#include "Course.h"
#include "HoleBuild.h"

namespace evergreen
{

namespace
{

/** @brief A point on a hole's centre line, with its direction. */
struct LinePtS
{
    Vector2 m_pos;   ///< x, z
    Vector2 m_dir;   ///< unit direction
};

/** @return the length of the centre line (m) */
float lineLength( const HoleSpecS &h )
{
    float s = 0.0f;
    for ( size_t i = 1; i < h.m_fairway.size(); ++i ) s += Vector2Distance( h.m_fairway[i - 1].m_pos, h.m_fairway[i].m_pos );
    return s;
}

/** @return the point at arc length s (m) along the centre line from the tee, clamped */
LinePtS lineAt( const HoleSpecS &h, float s )
{
    const std::vector<FairwayPointS> &f = h.m_fairway;
    for ( size_t i = 1; i < f.size(); ++i )
    {
        const float l = Vector2Distance( f[i - 1].m_pos, f[i].m_pos );
        if ( s <= l || i + 1 == f.size() )
        {
            const Vector2 d = { ( f[i].m_pos.x - f[i - 1].m_pos.x ) / l, ( f[i].m_pos.y - f[i - 1].m_pos.y ) / l };
            const float   t = std::min( s, l );
            return { { f[i - 1].m_pos.x + d.x * t, f[i - 1].m_pos.y + d.y * t }, d };
        }
        s -= l;
    }
    return { f.back().m_pos, { 0.0f, 1.0f } };
}

/** @return the point at arc length s, offset sideways (+ to the left) */
Vector2 offsetAt( const HoleSpecS &h, float s, float off )
{
    const LinePtS p = lineAt( h, s );
    return { p.m_pos.x + p.m_dir.y * off, p.m_pos.y - p.m_dir.x * off };
}

/** @return the direction angle (deg about y, 0 towards +z) of a direction */
float angleOf( Vector2 d )
{
    return std::atan2( d.x, d.y ) * 57.29578f;
}

/** @return the centre line's x at z (linear between the waypoints) */
float lineX( const HoleSpecS &h, float z )
{
    const std::vector<FairwayPointS> &f = h.m_fairway;
    for ( size_t i = 1; i < f.size(); ++i )
        if ( z <= f[i].m_pos.y )
        {
            const float t = ( z - f[i - 1].m_pos.y ) / std::max( 1.0f, f[i].m_pos.y - f[i - 1].m_pos.y );
            return f[i - 1].m_pos.x + t * ( f[i].m_pos.x - f[i - 1].m_pos.x );
        }
    return f.back().m_pos.x;
}

/**
 * @brief The calm river beside the hole: one band of water with one level and a gentle current, its near bank swaying
 *        gently, its far bank out towards the edge of the hole's ground.
 * @param[in,out] h       the hole
 * @param[in]     side    +1 left, -1 right
 * @param[in]     near    distance of the near bank from the centre line (m)
 * @param[in]     width   the river's width (m)
 * @param[in]     z0      where it starts along the hole (m)
 * @param[in]     z1      where it ends (m)
 * @param[in]     wander  how far the bank sways (m)
 * @param[in]     near2   distance of the bank at z1 (< 0: as near)
 */
void river( HoleSpecS &h, float side, float near, float width, float z0, float z1, float wander = 5.0f, float near2 = -1.0f )
{
    if ( near2 < 0.0f ) near2 = near;
    const std::vector<FairwayPointS> &f = h.m_fairway;
    // The water stays inside the terrain grid (it reaches bounds + 45 m beyond the line) with 22 m to spare.
    float xlo = f[0].m_pos.x, xhi = xlo;
    for ( const FairwayPointS &p : f ) xlo = std::min( xlo, p.m_pos.x ), xhi = std::max( xhi, p.m_pos.x );
    const float reach = h.m_bounds + 45.0f - 22.0f;
    xlo -= reach;
    xhi += reach;
    const float zlo = f.front().m_pos.y - reach, zhi = f.back().m_pos.y + reach;
    const float ph = static_cast<float>( h.m_seed % 13u );
    WaterBandS  band;
    band.m_depth = 2.6f;
    band.m_sway = 1.5f;
    band.m_flow = 0.55f;
    const float za = std::max( z0 - 50.0f, zlo ), zb = std::min( z1 + 50.0f, zhi );
    const int   n = std::max( 2, static_cast<int>( std::ceil( ( zb - za ) / 26.0f ) ) );
    for ( int i = 0; i <= n; ++i )
    {
        const float zc = za + ( zb - za ) * i / n;
        const float t = clampf( ( zc - z0 ) / std::max( 1.0f, z1 - z0 ), 0.0f, 1.0f );
        const float shore = near + ( near2 - near ) * t + wander * std::sin( zc * 0.017f + ph );
        const float xin = lineX( h, zc ) + side * shore;
        const float xout = side > 0.0f ? xhi : xlo;
        const float rx = clampf( std::min( width * 0.5f, std::fabs( xout - xin ) * 0.5f ), 10.0f, 60.0f );
        // The ends come in a little (the band's ends are round).
        const float inset = i == 0 ? rx * 0.7f : i == n ? -rx * 0.7f : 0.0f;
        band.m_path.push_back( { { xin + side * rx, zc + inset }, 2.0f * rx } );
    }
    // The current flows down the valley: one way or the other.
    if ( h.m_seed % 4 >= 2 ) std::reverse( band.m_path.begin(), band.m_path.end() );
    h.m_bands.push_back( band );
}

/** @brief A row of decor spots along a straight run (absolute coordinates), each turned along the run. */
void run( HoleSpecS &h, const char *kind, float x0, float z0, float x1, float z1, float space )
{
    const Vector2 d = { x1 - x0, z1 - z0 };
    const float   l = std::sqrt( d.x * d.x + d.y * d.y );
    const float   a = angleOf( { d.x / l, d.y / l } );
    const int     n = std::max( 1, static_cast<int>( l / space ) );
    for ( int i = 0; i <= n; ++i ) addDecor( h, x0 + d.x * i / n, z0 + d.y * i / n, kind, a );
}

/** @brief A wall across the hole at arc length s, from offset a to offset b (left +). */
void wallAcross( HoleSpecS &h, float s, float a, float b )
{
    const Vector2 p = offsetAt( h, s, a ), q = offsetAt( h, s, b );
    run( h, "wall", p.x, p.y, q.x, q.y, 12.0f );
}

/**
 * @brief Vine terraces beside the fairway: strips of "vines" spots along the contour (parallel to the centre line), a
 *        dry-stone wall at the strip's inner edge.
 * @param[in,out] h     the hole
 * @param[in]     side  +1 left, -1 right
 * @param[in]     off   distance of the first vine row from the centre line (m)
 * @param[in]     s0    where the strip starts (m along the line)
 * @param[in]     s1    where it ends
 * @param[in]     rows  how many rows
 * @param[in]     gap   distance between rows (m)
 * @param[in]     wall  a wall at the inner edge
 */
void vines( HoleSpecS &h, float side, float off, float s0, float s1, int rows = 2, float gap = 9.0f, bool wall = true )
{
    const float space = 16.0f;
    s1 = std::min( s1, lineLength( h ) - 30.0f );
    for ( float s = s0; s <= s1; s += space )
    {
        const LinePtS p = lineAt( h, s );
        for ( int r = 0; r < rows; ++r )
        {
            const Vector2 q = offsetAt( h, s, side * ( off + r * gap ) );
            addDecor( h, q.x, q.y, "vines", angleOf( p.m_dir ) );
        }
    }
    if ( wall )
        for ( float s = s0; s <= s1; s += 12.0f )
        {
            const Vector2 q = offsetAt( h, s, side * ( off - 4.0f ) );
            addDecor( h, q.x, q.y, "wall", angleOf( lineAt( h, s ).m_dir ) );
        }
}

/** @brief A block of vine rows (absolute coordinates): `rows` rows along (x0,z0)-(x1,z1), `gap` apart towards +x. */
void vineBlock( HoleSpecS &h, float x0, float z0, float x1, float z1, int rows, float gap )
{
    for ( int r = 0; r < rows; ++r ) run( h, "vines", x0 + gap * r, z0, x1 + gap * r, z1, 16.0f );
}

/** @brief A fairway bunker at arc length s, offset to the left, its long side along the line. */
void fwBunker( HoleSpecS &h, float s, float off, float rx, float rz, float depth = 0.7f )
{
    const LinePtS p = lineAt( h, s );
    const Vector2 q = offsetAt( h, s, off );
    h.m_bunkers.push_back( { q, { rx, rz }, std::atan2( -p.m_dir.x, p.m_dir.y ) * 57.29578f, 0.12f, depth } );
}

/** @brief A walnut group: big, round crowns. */
void walnut( HoleSpecS &h, float x, float z, int n = 3 )
{
    addTrees( h, x, z, 6.0f, n, 0.05f, 14.0f );
}

/** @brief A fruit tree group (apple, plum, cherry): small crowns. */
void fruit( HoleSpecS &h, float x, float z, int n = 4 )
{
    addTrees( h, x, z, 7.0f, n, 0.0f, 8.0f );
}

/** @brief Poplars along a line at an offset: small tall groups. */
void poplars( HoleSpecS &h, float side, float off, float s0, float s1, float space = 38.0f )
{
    s1 = std::min( s1, lineLength( h ) - 20.0f );
    int i = 0;
    for ( float s = s0; s <= s1; s += space, ++i )
    {
        const Vector2 q = offsetAt( h, s + ( i % 2 ) * 9.0f, side * ( off + ( i % 3 ) * 3.0f ) );
        addTrees( h, q.x, q.y, 3.0f, 3, 0.15f, 24.0f );
    }
}

/**
 * @brief The valley side: a row of broad hills beside the line. They tilt the ground across the fairway (the ball is
 *        kicked downhill) and give the terraces their slope.
 * @param[in,out] h     the hole
 * @param[in]     side  +1 left, -1 right: the side the hill rises on
 * @param[in]     rise  how high (m)
 * @param[in]     s0    from
 * @param[in]     s1    to
 * @param[in]     off   distance of the hill's middle from the centre line
 */
void slope( HoleSpecS &h, float side, float rise, float s0, float s1, float off = 56.0f )
{
    for ( float s = s0; s <= s1; s += 45.0f )
    {
        const Vector2 q = offsetAt( h, s, side * off );
        addHill( h, q.x, q.y, 58.0f, rise );
    }
}

/** @brief Common settings and thin tree bands far out: the valley stays open and sunny. */
void valley( HoleSpecS &h, float bounds = 62.0f )
{
    h.m_bounds = bounds;
    h.m_banks = 0.025f;
    h.m_roughness = 0.7f;
    const size_t last = h.m_fairway.size() - 1;
    forestAlong( h, 1, bounds + 8.0f, 0, last, 14.0f, 0.1f, 14.0f, 11.0f );
    forestAlong( h, -1, bounds + 8.0f, 0, last, 14.0f, 0.1f, 14.0f, 11.0f );
    h.m_wind = { 70.0f, 2.2f, 0.2f };
}

/** @brief Frames the green with a walnut group at a side and a fruit group behind. */
void frameGreen( HoleSpecS &h, float spread = 20.0f, float behind = 18.0f )
{
    const std::vector<FairwayPointS> &f = h.m_fairway;
    Vector2     a = f.back().m_pos - f[f.size() - 2].m_pos;
    const float l = std::sqrt( a.x * a.x + a.y * a.y );
    a = { a.x / l, a.y / l };
    const Vector2 left = { a.y, -a.x };
    const Vector2 c = h.m_green.m_centre;
    const Vector2 p1 = c + a * ( behind * 0.5f ) + left * spread, p3 = c + a * ( behind + 8.0f ) - left * 4.0f;
    walnut( h, p1.x, p1.y, 3 );
    fruit( h, p3.x, p3.y, 4 );
}

/** @return hole 1: an opener from the village edge between the first vine terraces */
HoleSpecS dorfausgang()
{
    HoleSpecS h = startHole( "Dorfausgang", "Village Edge", 4, 701,
                             { { 0, 0, 0, 18.0f }, { 0, 40, 0, 18.0f }, { 0, 85, 36, 17.6f }, { -3, 180, 38, 16.4f },
                               { -8, 270, 34, 15.2f }, { -10, 322, 28, 14.7f }, { -10, 352, 0, 14.4f } } );
    valley( h );
    shapeGreen( h, 14, 11, -8, 0.16f, 40, { 2, 2 }, { 0.006f, -0.010f }, { { { 5, 3 }, 7, 0.14f }, { { -5, -3 }, 6, -0.10f } } );
    fwBunker( h, 215, 22, 4.5f, 8 );
    fwBunker( h, 245, -21, 4.0f, 7 );
    flankBunker( h, -10, 16, 5, 3.4f );
    flankBunker( h, -6, -16, 4.5f, 3.2f );
    slope( h, -1, 4.0f, 40, 330 );
    vines( h, -1, 34, 60, 300, 2 );
    vines( h, 1, 36, 110, 270, 1 );
    walnut( h, 40, 130 );
    walnut( h, 44, 230, 4 );
    fruit( h, -50, 30 );
    addDecor( h, 52, 40, "hut", 270 );
    addDecor( h, 20, 372, "bench", 180 );
    frameGreen( h );
    return h;
}

/** @return hole 2: a par 4 climbing from terrace to terrace */
HoleSpecS ersteTerrasse()
{
    HoleSpecS h = startHole( "Erste Terrasse", "First Terrace", 4, 711,
                             { { 0, 0, 0, 14.0f }, { 0, 40, 0, 14.4f }, { 0, 80, 36, 15.6f }, { 8, 180, 38, 20.0f },
                               { 14, 280, 34, 26.5f }, { 10, 350, 28, 30.0f }, { 6, 385, 0, 31.5f } } );
    valley( h );
    shapeGreen( h, 13, 12, 14, 0.18f, 100, { -2, 1 }, { 0.004f, 0.010f }, { { { 4, 3 }, 7, 0.14f }, { { -4, -3 }, 6, -0.10f } } );
    fwBunker( h, 240, -22, 4.5f, 9 );
    fwBunker( h, 285, 21, 4.0f, 7 );
    flankBunker( h, -12, -15, 5, 3.4f, 0.9f );
    flankBunker( h, -2, 17, 4.5f, 3.2f );
    slope( h, 1, 6.0f, 40, 380 );
    vines( h, 1, 34, 70, 330, 3 );
    vines( h, -1, 36, 90, 300, 2 );
    wallAcross( h, 150, -45, -24 );
    wallAcross( h, 260, -45, -24 );
    walnut( h, -46, 120 );
    fruit( h, -50, 250, 5 );
    addDecor( h, 40, 330, "bench", 250 );
    frameGreen( h );
    return h;
}

/** @return hole 3: a par 3 from a high terrace down to a green by the river */
HoleSpecS flusswaerts()
{
    HoleSpecS h = startHole( "Flusswärts", "Down to the River", 3, 721,
                             { { 0, 0, 0, 27.0f }, { 0, 50, 0, 22.0f }, { 0, 100, 10, 16.0f }, { 0, 150, 22, 11.5f },
                               { 0, 186, 0, 10.5f } }, 56.0f );
    valley( h, 56.0f );
    h.m_tees[0].m_raise = 0.9f;
    shapeGreen( h, 14, 12, 8, 0.14f, 150, { 2, 1 }, { 0.004f, 0.010f }, { { { -5, 3 }, 7, 0.14f }, { { 5, -3 }, 6, -0.10f } } );
    river( h, -1, 26.0f, 50.0f, 120, 240, 3.0f );
    h.m_banks = 0.02f;
    addBunker( h, 19, 182, 4.5f, 3.4f, 25, 0.5f );
    addBunker( h, -2, 206, 7, 3.0f, 0, 0.5f );
    addBunker( h, -16, 174, 4, 3.0f, -20, 0.5f );
    slope( h, 1, 5.0f, 30, 150 );
    vines( h, 1, 32, 40, 130, 2 );
    walnut( h, -34, 60 );
    poplars( h, -1, 22, 130, 200, 30 );
    addDecor( h, 34, 120, "picnic", 100 );
    addDecor( h, -18, 5, "bench", 160 );
    addHill( h, 0, 204, 16, 2.4f );
    addDecor( h, 34, 214, "hut", 90 );
    return h;
}

/** @return hole 4: a par 4 along the river, water on the left */
HoleSpecS uferweg()
{
    HoleSpecS h = startHole( "Uferweg", "Riverside Path", 4, 731,
                             { { 0, 0, 0, 5.0f }, { 0, 40, 0, 5.0f }, { 0, 85, 38, 4.6f }, { 6, 190, 40, 4.2f },
                               { 14, 290, 36, 3.8f }, { 10, 370, 30, 3.8f }, { 6, 406, 0, 3.8f } } );
    valley( h );
    shapeGreen( h, 13, 12, 10, 0.16f, 70, { -1, 2 }, { -0.008f, -0.010f }, { { { 4, -3 }, 7, 0.14f }, { { -4, 4 }, 6, -0.10f } } );
    river( h, 1, 32.0f, 56.0f, 60, 430, 6.0f );
    fwBunker( h, 255, -22, 4.5f, 8 );
    flankBunker( h, -10, -16, 5, 3.4f );
    flankBunker( h, 4, 17, 4, 3.0f );
    slope( h, -1, 6.0f, 40, 390 );
    vines( h, -1, 34, 70, 360, 2 );
    poplars( h, 1, 24, 120, 380, 42 );
    walnut( h, -48, 150 );
    addDecor( h, 36, 300, "pond_bank", 90 );
    addDecor( h, -20, 420, "bench", 90 );
    return h;
}

/** @return hole 5: a long uphill par 5 through the terraces, steps and risers */
HoleSpecS derLangeAufstieg()
{
    HoleSpecS h = startHole( "Der lange Aufstieg", "The Long Climb", 5, 741,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 3.2f }, { 0, 85, 38, 4.5f }, { -2, 140, 40, 7.0f },
                               { -8, 190, 40, 12.5f }, { -12, 240, 38, 13.5f }, { -10, 290, 38, 19.5f },
                               { -2, 350, 36, 21.0f }, { 6, 400, 34, 27.5f }, { 10, 450, 30, 29.0f },
                               { 12, 500, 24, 34.0f }, { 12, 530, 0, 35.5f } }, 64.0f );
    valley( h, 64.0f );
    shapeGreen( h, 13, 13, -10, 0.2f, 120, { 1, 2 }, { 0.004f, 0.010f }, { { { -5, 3 }, 7, 0.16f }, { { 5, -4 }, 6, -0.12f } } );
    fwBunker( h, 180, 23, 4.5f, 9 );
    fwBunker( h, 350, -23, 4.5f, 8 );
    fwBunker( h, 470, 22, 4.0f, 8 );
    flankBunker( h, 14, -17, 5, 3.4f );
    flankBunker( h, -4, 18, 4.5f, 3.2f );
    slope( h, 1, 8.0f, 60, 540, 60.0f );
    vines( h, 1, 34, 70, 500, 3 );
    vines( h, -1, 36, 120, 430, 2 );
    for ( float s : { 150.0f, 215.0f, 320.0f, 425.0f } ) wallAcross( h, s, -48, -26 );
    walnut( h, -46, 90 );
    fruit( h, 50, 20 );
    walnut( h, -50, 370, 4 );
    addDecor( h, -52, 410, "picnic", 70 );
    addDecor( h, 44, 520, "hut", 250 );
    frameGreen( h );
    return h;
}

/** @return hole 6: a dogleg right around a walnut grove */
HoleSpecS nussbaumhain()
{
    HoleSpecS h = startHole( "Nussbaumhain", "Walnut Grove", 4, 751,
                             { { 0, 0, 0, 30.0f }, { 0, 40, 0, 30.0f }, { 0, 80, 36, 29.5f }, { -6, 160, 38, 28.6f },
                               { -30, 230, 34, 28.0f }, { -62, 282, 28, 27.6f }, { -76, 316, 0, 27.4f } } );
    valley( h );
    shapeGreen( h, 12, 13, -35, 0.2f, 60, { 1, 2 }, { 0.006f, -0.008f }, { { { -4, 4 }, 7, 0.15f }, { { 4, -3 }, 6, -0.10f } } );
    walnut( h, -62, 228, 6 );
    walnut( h, -70, 200, 5 );
    walnut( h, 40, 250, 5 );
    fruit( h, -100, 330, 5 );
    fwBunker( h, 140, 22, 4.5f, 8 );
    fwBunker( h, 255, 21, 4.5f, 8 );
    flankBunker( h, -8, 15, 5, 3.4f );
    flankBunker( h, -6, -16, 4.5f, 3.2f );
    slope( h, 1, 5.0f, 90, 280, 58.0f );
    vines( h, 1, 36, 70, 250, 2 );
    addDecor( h, -52, 336, "bench", 220 );
    addDecor( h, 56, 100, "hut", 250 );
    return h;
}

/** @return hole 7: a par 3 over a dip to a green behind a terrace wall */
HoleSpecS mauerblick()
{
    HoleSpecS h = startHole( "Mauerblick", "Wall View", 3, 761,
                             { { 0, 0, 0, 27.0f }, { 0, 60, 0, 26.0f }, { 0, 130, 16, 28.5f }, { 0, 186, 0, 31.0f } }, 56.0f );
    valley( h, 56.0f );
    h.m_tees[0].m_raise = 0.6f;
    shapeGreen( h, 13, 10, 0, 0.18f, 20, { -1, 1 }, { 0.004f, 0.010f }, { { { 4, 2 }, 6, 0.12f }, { { -5, -2 }, 6, -0.10f } } );
    addBunker( h, -17, 180, 5, 3.4f, -20, 0.8f );
    addBunker( h, 17, 178, 4.5f, 3.2f, 20, 0.8f );
    addBunker( h, 0, 162, 6, 2.8f, 0, 1.1f );
    slope( h, -1, 4.0f, 20, 190 );
    wallAcross( h, 150, -40, -24 );
    wallAcross( h, 150, 24, 40 );
    vines( h, -1, 32, 20, 170, 2 );
    vines( h, 1, 34, 20, 170, 1 );
    walnut( h, 42, 90 );
    fruit( h, -44, 100, 5 );
    addDecor( h, 32, 205, "bench", 200 );
    return h;
}

/** @return hole 8: a par 4 over the side creek and its little bridge */
HoleSpecS bachsteg()
{
    HoleSpecS h = startHole( "Bachsteg", "Creek Bridge", 4, 771,
                             { { 0, 0, 0, 26.0f }, { 0, 40, 0, 26.0f }, { 2, 85, 38, 25.2f }, { -2, 175, 40, 23.0f },
                               { -8, 240, 34, 21.2f }, { -10, 280, 0, 20.4f }, { -8, 312, 26, 20.0f }, { -4, 345, 22, 19.4f },
                               { 0, 372, 0, 19.0f } } );
    valley( h );
    shapeGreen( h, 11, 14, 5, 0.16f, 60, { -2, 2 }, { 0.006f, -0.010f }, { { { 3, 5 }, 7, 0.14f }, { { -3, -6 }, 6, -0.10f } } );
    h.m_streams = { { { { 75, 228 }, { 45, 246 }, { 12, 266 }, { -14, 279 }, { -45, 290 }, { -85, 304 } }, 5.0f, 0.9f } };
    h.m_banks = 0.015f;
    h.m_path = { { 16, 246 }, { 8, 280 }, { 6, 318 } };
    addDecor( h, -10, 279, "bridge", 20 );
    addDecor( h, 38, 254, "heron", 110 );
    fwBunker( h, 150, 22, 4.5f, 8 );
    flankBunker( h, -8, 16, 5, 3.4f );
    flankBunker( h, -4, -16, 4.5f, 3.2f );
    slope( h, -1, 5.0f, 40, 350 );
    vines( h, -1, 34, 60, 230, 2 );
    vines( h, 1, 36, 60, 200, 1 );
    walnut( h, 44, 330 );
    fruit( h, -46, 330, 5 );
    addDecor( h, 30, 150, "bench", 250 );
    return h;
}

/**
 * @return hole 9, the master hole: a short par 4 up three terraces; the lowest is broad, the middle one small and high, with a
 *         clear look at the green on the third
 */
HoleSpecS kelterbalkon()
{
    HoleSpecS h = startHole( "Drei Terrassen", "Three Terraces", 4, 781,
                             { { 0, 0, 0, 27.0f }, { -4, 40, 0, 21.0f }, { -18, 90, 34, 12.6f }, { -38, 150, 58, 12.4f }, { -36, 205, 50, 13.6f },
                               { 6, 252, 26, 23.0f }, { 16, 290, 0, 27.4f } } );
    valley( h, 66.0f );
    h.m_altFairways = { { { { 0, 0 }, 0, 0 }, { { 14, 120 }, 0, 0 }, { { 23, 185 }, 0, 0 }, { { 23, 190 }, 24, 0 }, { { 23, 236 }, 26, 0 }, { { 18, 262 }, 20, 0 } } };
    addPlateau( h, -36, 144, 30, 70, 12.2f, 3, 7 );
    addPlateau( h, 7, 124, 50, 52, 12.2f, 0, 15 );
    addPlateau( h, 24, 212, 15, 27, 19.5f, 0, 11 );
    addPlateau( h, 18, 294, 27, 21, 26.5f, 0, 10 );
    // The terraces' faces: dry-stone walls with vines between them, the old cistern pond at their foot.
    for ( float x : { 14.0f, 26.0f, 38.0f } )
    {
        addDecor( h, x, 184.5f, "wall", 90 );
        addDecor( h, x, 180.5f, "vines", 90 );
        addDecor( h, x, 176.5f, "wall", 90 );
    }
    for ( float x : { -6.0f, 6.0f, 18.0f, 30.0f, 42.0f } )
    {
        addDecor( h, x, 272.5f, "wall", 90 );
        addDecor( h, x, 268.5f, "wall", 90 );
    }
    addPond( h, 24, 155, 20, 12, 0, 1.2f );
    addPond( h, 44, 165, 11, 9.5f, 0, 1.2f );
    addClearing( h, 44, 172, 13 );
    shapeGreen( h, 13, 11, 10, 0.2f, 150, { 0, 1 }, { 0.0f, 0.008f }, { { { 4, 2 }, 6, 0.14f }, { { -4, -2 }, 5, -0.10f } } );
    addBunker( h, -6, 262, 6, 3.4f, 20, 1.0f );
    addBunker( h, 36, 290, 3.6f, 6, 0, 0.9f );
    fwBunker( h, 150, -26, 4.5f, 8 );
    addTrees( h, 50, 200, 7, 6, 0.0f, 9 );
    addTrees( h, 51, 218, 7, 6, 0.0f, 9 );
    addTrees( h, 0, 194, 5, 4, 0.0f, 8 );
    addTrees( h, 0, 210, 5, 4, 0.0f, 8 );
    addTrees( h, 2, 226, 5, 4, 0.0f, 8 );
    slope( h, 1, 7.0f, 60, 290, 70.0f );
    vineBlock( h, 56, 190, 60, 250, 2, 8.0f );
    vineBlock( h, 52, 66, 58, 130, 3, 7.0f );
    vines( h, -1, 40, 60, 250, 3 );
    addDecor( h, -34, 312, "bench", 120 );
    walnut( h, -46, 40 );
    fruit( h, 40, 60 );
    makeMaster( h, { { -36, 194 } }, { { 23, 214 } }, { 6, 183 }, { 44, 183 },
                "Meisterloch: unten breit oder hinauf auf die mittlere Terrasse?",
                "Master hole: broad below or up to the middle terrace?" );
    setMark( h, "vinetower", 46, 306, 200, 14 );
    return h;
}

/** @return hole 10: a long par 5 downhill into the valley, the river waiting at the end */
HoleSpecS abstieg()
{
    HoleSpecS h = startHole( "Abstieg", "The Descent", 5, 791,
                             { { 0, 0, 0, 34.0f }, { 0, 40, 0, 34.0f }, { 0, 85, 38, 32.0f }, { -6, 170, 40, 26.0f },
                               { -12, 260, 38, 17.0f }, { -4, 350, 34, 10.0f }, { 6, 430, 28, 6.0f }, { 8, 475, 22, 4.5f },
                               { 8, 505, 0, 4.0f } }, 64.0f );
    valley( h, 64.0f );
    h.m_tees[0].m_raise = 0.6f;
    shapeGreen( h, 13, 13, 10, 0.2f, 100, { 1, 2 }, { -0.008f, -0.010f }, { { { 4, 3 }, 7, 0.15f }, { { -5, -3 }, 6, -0.12f } } );
    river( h, 1, 36.0f, 56.0f, 330, 540, 5.0f );
    fwBunker( h, 230, -22, 4.5f, 9 );
    fwBunker( h, 400, -22, 4.5f, 8 );
    flankBunker( h, -2, -17, 5, 3.4f );
    flankBunker( h, 8, 18, 4.5f, 3.2f );
    slope( h, -1, 7.0f, 60, 400 );
    vines( h, -1, 34, 70, 380, 3 );
    vines( h, 1, 36, 80, 280, 2 );
    wallAcross( h, 300, -48, -26 );
    poplars( h, 1, 28, 340, 500, 40 );
    walnut( h, 50, 140 );
    fruit( h, -52, 330, 5 );
    addDecor( h, 40, 40, "picnic", 70 );
    addDecor( h, 42, 480, "pond_bank", 90 );
    return h;
}

/** @return hole 11: a straight par 4 along an avenue of poplars, the river on the right */
HoleSpecS pappelallee()
{
    HoleSpecS h = startHole( "Pappelallee", "Poplar Avenue", 4, 801,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 85, 40, 3.8f }, { -2, 200, 42, 3.4f },
                               { -6, 310, 38, 3.2f }, { -6, 380, 30, 3.0f }, { -6, 414, 0, 3.0f } } );
    valley( h );
    shapeGreen( h, 13, 11, -5, 0.14f, 20, { 0, 1 }, { -0.006f, -0.008f }, { { { 4, 2 }, 7, 0.12f }, { { -4, -3 }, 6, -0.10f } } );
    river( h, -1, 30.0f, 56.0f, 40, 440, 5.0f );
    poplars( h, -1, 21, 110, 400, 26 );
    poplars( h, 1, 24, 120, 400, 34 );
    fwBunker( h, 280, 22, 4.5f, 8 );
    fwBunker( h, 195, -20, 4.0f, 7 );
    flankBunker( h, -10, 16, 5, 3.4f );
    flankBunker( h, -6, -16, 4.5f, 3.2f );
    slope( h, 1, 5.0f, 40, 400 );
    vines( h, 1, 38, 60, 360, 2 );
    addDecor( h, -36, 200, "pond_bank", 270 );
    addDecor( h, 18, 60, "bench", 200 );
    return h;
}

/** @return hole 12: a dogleg left that follows the river's bend; cutting the corner means a carry over the water */
HoleSpecS flussschleife()
{
    HoleSpecS h = startHole( "Flussschleife", "River Loop", 4, 811,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 85, 36, 3.8f }, { 0, 160, 38, 3.5f },
                               { 24, 250, 34, 3.2f }, { 66, 318, 30, 3.0f }, { 96, 350, 0, 3.0f } } );
    valley( h );
    shapeGreen( h, 12, 13, 50, 0.2f, 100, { 1, 2 }, { -0.008f, -0.006f }, { { { -4, 4 }, 7, 0.15f }, { { 4, -3 }, 6, -0.10f } } );
    river( h, 1, 34.0f, 54.0f, 140, 330, 4.0f, 28.0f );
    fwBunker( h, 135, -21, 4.5f, 8 );
    fwBunker( h, 250, -20, 4.0f, 8 );
    flankBunker( h, -6, -17, 5, 3.4f );
    flankBunker( h, 0, 17, 4.5f, 3.2f );
    slope( h, -1, 5.0f, 40, 340 );
    vines( h, -1, 34, 70, 320, 2 );
    poplars( h, 1, 26, 150, 330, 40 );
    walnut( h, -46, 90 );
    fruit( h, 60, 40 );
    addDecor( h, 118, 310, "pond_bank", 200 );
    addDecor( h, -20, 4, "bench", 160 );
    return h;
}

/** @return hole 13: a dogleg right around a vineyard block */
HoleSpecS rebenkehre()
{
    HoleSpecS h = startHole( "Rebenkehre", "Vine Turn", 4, 821,
                             { { 0, 0, 0, 16.0f }, { 0, 40, 0, 16.0f }, { 0, 85, 34, 15.0f }, { -4, 170, 36, 13.0f },
                               { -34, 245, 32, 11.4f }, { -70, 295, 28, 10.3f }, { -92, 325, 0, 10.0f } } );
    valley( h );
    shapeGreen( h, 12, 12, -35, 0.18f, 80, { 1, 1 }, { 0.006f, -0.008f }, { { { -4, 3 }, 7, 0.14f }, { { 4, -3 }, 6, -0.10f } } );
    vineBlock( h, -40, 95, -42, 170, 3, 9.0f );
    run( h, "wall", -35, 85, -35, 178, 12 );
    run( h, "wall", -35, 178, -64, 178, 12 );
    fwBunker( h, 150, 21, 4.5f, 8 );
    fwBunker( h, 240, 22, 4.0f, 8 );
    flankBunker( h, -6, 16, 5, 3.4f );
    flankBunker( h, 0, -16, 4.5f, 3.2f );
    slope( h, 1, 4.0f, 40, 300 );
    vines( h, 1, 36, 70, 160, 2 );
    walnut( h, 44, 100 );
    fruit( h, -20, 330, 5 );
    addDecor( h, -30, 170, "bench", 270 );
    addDecor( h, -70, 358, "hut", 20 );
    return h;
}

/** @return hole 14: a par 3 across a bend of the river */
HoleSpecS faehrmannsfurt()
{
    HoleSpecS h = startHole( "Fährmannsfurt", "Ferryman's Ford", 3, 831,
                             { { 0, 0, 0, 8.0f }, { 0, 50, 0, 7.0f }, { 0, 110, 14, 6.0f }, { 0, 176, 0, 6.0f } }, 58.0f );
    valley( h, 58.0f );
    h.m_tees[0].m_raise = 0.7f;
    shapeGreen( h, 13, 11, 0, 0.16f, 110, { 1, 2 }, { 0.006f, -0.010f }, { { { 4, 2 }, 7, 0.12f }, { { -4, -3 }, 6, -0.10f } } );
    {
        // The river's bend across the hole: one band, its current running across.
        WaterBandS band;
        band.m_depth = 2.4f;
        band.m_sway = 1.5f;
        band.m_flow = 0.55f;
        for ( int i = 0; i < 5; ++i )
            band.m_path.push_back( { { -52.0f + 26.0f * i + ( i == 0 ? -8.0f : i == 4 ? 8.0f : 0.0f ), 94.0f + 5.0f * std::sin( i * 1.3f ) }, 44.0f } );
        h.m_bands.push_back( band );
    }
    addBunker( h, -15, 170, 5, 3.4f, -20, 0.8f );
    addBunker( h, 16, 176, 4.5f, 3.2f, 20, 0.8f );
    addBunker( h, 0, 192, 7, 3.0f, 0, 0.7f );
    poplars( h, 1, 24, 100, 170, 30 );
    walnut( h, 40, 190 );
    fruit( h, -40, 200, 5 );
    addDecor( h, 28, 70, "pond_bank", 90 );
    addDecor( h, -30, 30, "bench", 200 );
    addDecor( h, -34, 150, "hut", 90 );
    return h;
}

/** @return hole 15: a long par 5 along a steep slope, everything runs down to the left */
HoleSpecS hangschlaeger()
{
    HoleSpecS h = startHole( "Hangschläger", "Slope Slicer", 5, 841,
                             { { 0, 0, 0, 22.0f }, { 0, 40, 0, 22.0f }, { 0, 85, 38, 21.5f }, { 4, 190, 40, 19.5f },
                               { 14, 300, 38, 18.0f }, { 10, 400, 36, 16.5f }, { -4, 480, 30, 15.0f }, { -8, 520, 24, 14.5f },
                               { -8, 542, 0, 14.4f } }, 64.0f );
    valley( h, 64.0f );
    shapeGreen( h, 13, 13, -10, 0.2f, 130, { 1, 1 }, { 0.010f, -0.006f }, { { { -5, 3 }, 7, 0.14f }, { { 5, -3 }, 6, -0.12f } } );
    slope( h, -1, 12.0f, 20, 540, 50.0f );
    fwBunker( h, 250, 22, 4.5f, 9 );
    fwBunker( h, 400, -22, 4.5f, 8 );
    fwBunker( h, 470, 21, 4.0f, 8 );
    flankBunker( h, 6, 18, 4.5f, 3.4f );
    flankBunker( h, -4, -17, 5, 3.4f );
    vines( h, -1, 32, 50, 500, 3 );
    vines( h, 1, 38, 110, 440, 1 );
    for ( float s : { 120.0f, 260.0f, 380.0f } ) wallAcross( h, s, -52, -28 );
    walnut( h, 50, 200 );
    fruit( h, 52, 380, 5 );
    addDecor( h, -48, 60, "bench", 90 );
    addDecor( h, 30, 560, "picnic", 160 );
    frameGreen( h );
    return h;
}

/** @return hole 16: a downhill par 4 through the orchard, fruit trees in small groups */
HoleSpecS pfirsichgarten()
{
    HoleSpecS h = startHole( "Pfirsichgarten", "Peach Orchard", 4, 851,
                             { { 0, 0, 0, 26.0f }, { 0, 40, 0, 26.0f }, { 0, 85, 36, 24.4f }, { 6, 180, 38, 19.0f },
                               { 12, 270, 34, 13.0f }, { 10, 330, 28, 9.4f }, { 8, 364, 0, 8.6f } } );
    valley( h );
    h.m_tees[0].m_raise = 0.6f;
    shapeGreen( h, 13, 11, 8, 0.16f, 40, { 1, 1 }, { 0.004f, -0.012f }, { { { 4, 3 }, 7, 0.14f }, { { -5, -3 }, 6, -0.10f } } );
    for ( int i = 0; i < 7; ++i )
    {
        const float z = 60.0f + i * 48.0f;
        fruit( h, 42.0f + ( i % 2 ) * 8.0f, z, 4 );
        fruit( h, -44.0f - ( i % 3 ) * 6.0f, z + 20.0f, 4 );
    }
    fwBunker( h, 235, 21, 4.5f, 8 );
    fwBunker( h, 140, -22, 4.0f, 7 );
    flankBunker( h, -8, 16, 5, 3.4f );
    flankBunker( h, -2, -16, 4.5f, 3.2f );
    slope( h, 1, 5.0f, 40, 340 );
    vines( h, 1, 56, 60, 300, 1, 9.0f, true );
    river( h, -1, 40.0f, 50.0f, 300, 420, 3.0f );
    poplars( h, -1, 32, 300, 360, 30 );
    addDecor( h, -20, 280, "picnic", 70 );
    addDecor( h, -18, 8, "bench", 160 );
    return h;
}

/** @return hole 17: a short par 3 to a green held by dry-stone walls */
HoleSpecS steinmauer()
{
    HoleSpecS h = startHole( "Steinmauer", "Stone Wall", 3, 861,
                             { { 0, 0, 0, 10.0f }, { 0, 45, 0, 10.6f }, { 0, 105, 14, 13.5f }, { 0, 152, 0, 15.5f } }, 54.0f );
    valley( h, 54.0f );
    shapeGreen( h, 12, 10, 0, 0.18f, 60, { 1, 1 }, { 0.004f, 0.012f }, { { { 4, 2 }, 6, 0.12f }, { { -4, -2 }, 6, -0.10f } } );
    addBunker( h, -15, 150, 5, 3.4f, -20, 1.0f );
    addBunker( h, 15, 148, 4.5f, 3.2f, 20, 1.0f );
    addBunker( h, 0, 133, 6, 2.8f, 0, 1.2f );
    slope( h, 1, 5.0f, 20, 150 );
    wallAcross( h, 124, -34, -22 );
    wallAcross( h, 124, 22, 34 );
    wallAcross( h, 176, -34, 34 );
    vines( h, 1, 32, 30, 140, 2 );
    vines( h, -1, 34, 30, 140, 1, 9.0f, false );
    walnut( h, -44, 70 );
    fruit( h, 44, 170, 4 );
    addDecor( h, -24, 170, "bench", 100 );
    addDecor( h, -34, 6, "bench", 200 );
    return h;
}

/** @return hole 18: home to the village, the river on the right and a creek before the green */
HoleSpecS heimweg()
{
    HoleSpecS h = startHole( "Heimweg", "The Way Home", 4, 871,
                             { { 0, 0, 0, 12.0f }, { 0, 40, 0, 12.0f }, { 0, 85, 38, 11.4f }, { -4, 180, 40, 9.2f },
                               { -8, 270, 36, 7.2f }, { -8, 330, 0, 6.2f }, { -6, 360, 26, 6.0f }, { -4, 395, 22, 5.6f },
                               { -4, 422, 0, 5.4f } } );
    valley( h );
    shapeGreen( h, 13, 12, -5, 0.16f, 40, { 0, 2 }, { -0.004f, -0.010f }, { { { 4, 3 }, 7, 0.14f }, { { -4, -3 }, 6, -0.10f } } );
    h.m_streams = { { { { 70, 316 }, { 40, 322 }, { 8, 329 }, { -22, 335 }, { -60, 342 }, { -100, 350 } }, 5.0f, 0.9f } };
    river( h, -1, 34.0f, 50.0f, 60, 300, 5.0f );
    h.m_banks = 0.015f;
    h.m_path = { { 14, 320 }, { 2, 336 }, { -4, 370 } };
    addDecor( h, -8, 330, "bridge", 15 );
    poplars( h, -1, 25, 120, 280, 40 );
    fwBunker( h, 215, 22, 4.5f, 8 );
    fwBunker( h, 270, -20, 4.0f, 7 );
    flankBunker( h, -10, 16, 5, 3.4f );
    flankBunker( h, -6, -16, 4.5f, 3.2f );
    slope( h, 1, 5.0f, 40, 380 );
    vines( h, 1, 36, 70, 300, 2 );
    walnut( h, 46, 360 );
    fruit( h, -48, 395, 5 );
    addDecor( h, 28, 440, "picnic", 200 );
    addDecor( h, -26, 446, "bench", 180 );
    return h;
}

/** @return the course */
CourseSpecS rebenhang()
{
    CourseSpecS c;
    c.m_id = "rebenhang";
    c.m_nameDe = "Rebenhang";
    c.m_nameEn = "Rebenhang";
    c.m_blurbDe = "Sonniges Flusstal mit Weinbergen: Terrassen, Trockenmauern, Walnussbäume und ein ruhiger Fluss; große Höhenunterschiede";
    c.m_blurbEn = "A sunny river valley of vineyards: terraces, dry-stone walls, walnut trees and a calm river; big height changes";
    c.m_mood = MoodE::AFTERNOON;
    c.m_look.m_theme = ThemeE::VINEYARD;
    c.m_look.m_grassTint = { 255, 246, 214, 255 };
    c.m_look.m_foliageTint = { 255, 240, 205, 255 };
    c.m_look.m_skyTint = { 255, 244, 226, 255 };
    c.m_look.m_waterTint = { 232, 240, 232, 255 };
    c.m_look.m_conifers = 0.1f;
    c.m_look.m_mist = 0.0f;
    c.m_look.m_sunHeight = 0.35f;
    c.m_order = 7;
    c.m_holes = { dorfausgang(),      ersteTerrasse(), flusswaerts(),   uferweg(),         derLangeAufstieg(), nussbaumhain(),
                  mauerblick(),       bachsteg(),      kelterbalkon(),  abstieg(),         pappelallee(),      flussschleife(),
                  rebenkehre(),       faehrmannsfurt(), hangschlaeger(), pfirsichgarten(), steinmauer(),       heimweg() };
    return c;
}

const CourseRegistrarS g_rebenhang( &rebenhang );   ///< registers the course

}   // namespace

}   // namespace evergreen
