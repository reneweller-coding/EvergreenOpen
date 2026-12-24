/**
 * @file Holes_Duenenkamm.cpp
 * @brief Duenenkamm: a coastal links of rolling dunes, heather, pot bunkers, burns and the sea; few trees, strong wind
 *        (the third course).
 *
 * Hole coordinates as in Course.h: +z from the tee towards the green, +x is the player's left. The dunes are laid out
 * by dunes() along the centre line; the sea is a water band beside it (Course.h: WaterBandS, surf on its beach).
 *
 * @author Rene Weller
 */
#include "Course.h"
#include "HoleBuild.h"

namespace evergreen
{

namespace
{

/** @brief A tiny deterministic random generator for the dunes. */
struct DuneRngS
{
    unsigned m_s;   ///< state

    /** @return 0 .. 1 */
    float next()
    {
        m_s = m_s * 1664525u + 1013904223u;
        return static_cast<float>( ( m_s >> 8 ) & 0xFFFF ) / 65535.0f;
    }
};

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
 * @brief Rolls dunes along the hole: tall dunes off the line, a low ridge of mounds at the rough's edge, hollows and
 *        swells on the line, and far dunes as a horizon.
 * @param[in,out] h     the hole
 * @param[in]     big   how high the big dunes are (m)
 * @param[in]     seaSide  +1 / -1: no dunes on that side (the sea lies there), 0 both
 */
void dunes( HoleSpecS &h, float big = 1.0f, float seaSide = 0.0f )
{
    DuneRngS                          rng{ h.m_seed * 7u + 3u };
    const std::vector<FairwayPointS> &f = h.m_fairway;
    float                             carry = 20.0f;
    int                               k = 0;
    for ( size_t i = 1; i < f.size(); ++i )
    {
        const Vector2 a = f[i - 1].m_pos, b = f[i].m_pos;
        const float   len = Vector2Distance( a, b );
        const Vector2 d = { ( b.x - a.x ) / len, ( b.y - a.y ) / len };
        const Vector2 left = { d.y, -d.x };
        for ( ; carry < len; carry += 30.0f, ++k )
        {
            const Vector2 p = { a.x + d.x * carry, a.y + d.y * carry };
            const float   toEnd = Vector2Distance( p, f.back().m_pos ), toTee = Vector2Distance( p, f.front().m_pos );
            const float   side = ( k % 2 == 0 ) ? 1.0f : -1.0f;
            const bool    open = toEnd > 36.0f && toTee > 24.0f;
            if ( side != seaSide && open )
            {
                const float off = 40.0f + rng.next() * 14.0f;
                addHill( h, p.x + left.x * side * off, p.y + left.y * side * off, 24.0f + rng.next() * 12.0f,
                         big * ( 2.4f + rng.next() * 3.0f ) );
            }
            if ( -side != seaSide && rng.next() < 0.6f && open )
            {
                const float off = 36.0f + rng.next() * 20.0f;
                addHill( h, p.x - left.x * side * off, p.y - left.y * side * off, 18.0f + rng.next() * 10.0f, big * ( 1.6f + rng.next() * 2.2f ) );
            }
            // the low ridge at the edge of the rough: the fairway runs in a corridor of dunes
            if ( open && rng.next() < 0.7f )
            {
                const float sd = rng.next() < 0.5f ? 1.0f : -1.0f;
                if ( sd != seaSide )
                {
                    const float off = 27.0f + rng.next() * 6.0f;
                    addHill( h, p.x + left.x * sd * off, p.y + left.y * sd * off, 9.0f + rng.next() * 5.0f, big * ( 0.8f + rng.next() * 1.0f ) );
                }
            }
            // far dunes: the horizon
            if ( open && ( k % 3 == 1 ) )
            {
                const float sd = ( k % 2 == 0 ) ? -1.0f : 1.0f;
                if ( sd != seaSide )
                {
                    const float off = 76.0f + rng.next() * 20.0f;
                    addHill( h, p.x + left.x * sd * off, p.y + left.y * sd * off, 30.0f + rng.next() * 12.0f, big * ( 3.5f + rng.next() * 3.0f ) );
                }
            }
            if ( toEnd > 55.0f && toTee > 50.0f )
            {
                const float off = ( rng.next() - 0.5f ) * 18.0f;
                const float sign = rng.next() < 0.35f ? -1.0f : 1.0f;
                addHill( h, p.x + left.x * off, p.y + left.y * off, 11.0f + rng.next() * 8.0f, sign * ( 0.5f + rng.next() * 0.8f ) );
            }
        }
        carry -= len;
    }
}

/**
 * @brief Frames the green with dunes: one behind it and a mound on each side (a side can stay open).
 * @param[in,out] h     the hole
 * @param[in]     open  +1 left stays open, -1 right, 0 none
 * @param[in]     big   how high (m)
 */
void frameGreen( HoleSpecS &h, float open = 0.0f, float big = 2.6f )
{
    const std::vector<FairwayPointS> &f = h.m_fairway;
    Vector2     a = f.back().m_pos - f[f.size() - 2].m_pos;
    const float l = std::sqrt( a.x * a.x + a.y * a.y );
    a = { a.x / l, a.y / l };
    const Vector2 left = { a.y, -a.x };
    const Vector2 c = h.m_green.m_centre;
    const float   rr = std::max( h.m_green.m_radii.x, h.m_green.m_radii.y );
    addHill( h, c.x + a.x * ( rr + 20.0f ), c.y + a.y * ( rr + 20.0f ), 17.0f, big );
    for ( float s : { 1.0f, -1.0f } )
        if ( s != open ) addHill( h, c.x + a.x * 2.0f + left.x * s * ( rr + 22.0f ), c.y + a.y * 2.0f + left.y * s * ( rr + 22.0f ), 12.0f, big * 0.75f );
}

/**
 * @brief The sea beside the hole: one band of water with one level and surf on one long, gently swaying beach.
 * @param[in,out] h     the hole
 * @param[in]     side  +1 left, -1 right
 * @param[in]     near  distance of the shore from the centre line (m)
 * @param[in]     z0    where the sea starts along the hole (m)
 * @param[in]     z1    where it ends (m)
 * @param[in]     near2 distance of the shore at z1 (the shore runs from near to near2)
 */
void sea( HoleSpecS &h, float side, float near, float z0, float z1, float near2 = -1.0f )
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
    band.m_sea = true;
    band.m_depth = 3.5f;
    band.m_sway = 2.5f;
    band.m_flow = 0.0f;
    band.m_bank = 8.0f;
    const float za = std::max( z0 - 72.0f, zlo ), zb = std::min( z1 + 72.0f, zhi );
    const int   n = std::max( 2, static_cast<int>( std::ceil( ( zb - za ) / 30.0f ) ) );
    for ( int i = 0; i <= n; ++i )
    {
        const float zc = za + ( zb - za ) * i / n;
        const float t = clampf( ( zc - z0 ) / std::max( 1.0f, z1 - z0 ), 0.0f, 1.0f );
        const float shore = near + ( near2 - near ) * t + 3.5f * std::sin( zc * 0.021f + ph );
        const float xin = lineX( h, zc ) + side * shore;
        const float xout = side > 0.0f ? xhi : xlo;
        const float rx = clampf( std::fabs( xout - xin ) * 0.5f, 20.0f, 60.0f );
        const float inset = i == 0 ? rx * 0.6f : i == n ? -rx * 0.6f : 0.0f;   // the band's ends are round
        band.m_path.push_back( { { xin + side * rx, zc + inset }, 2.0f * rx } );
    }
    h.m_bands.push_back( band );
}

/**
 * @brief The sea on the right with its shoreline given point by point (the master hole's beach).
 * @param[in,out] h     the hole
 * @param[in]     line  the shoreline (x, z) from the tee on
 */
void shore( HoleSpecS &h, const std::vector<Vector2> &line )
{
    float xlo = h.m_fairway.front().m_pos.x;
    for ( const FairwayPointS &p : h.m_fairway ) xlo = std::min( xlo, p.m_pos.x );
    const float xout = xlo - ( h.m_bounds + 45.0f - 22.0f );   // inside the terrain grid, as sea() keeps it
    WaterBandS  band;
    band.m_sea = true;
    band.m_depth = 3.5f;
    band.m_sway = 2.0f;
    band.m_flow = 0.0f;
    band.m_bank = 8.0f;
    for ( const Vector2 &p : line )
    {
        const float half = clampf( ( p.x - xout ) * 0.5f, 20.0f, 60.0f );
        band.m_path.push_back( { { p.x - half, p.y }, 2.0f * half } );
    }
    h.m_bands.push_back( band );
}

/** @brief A pot bunker: small and deep. */
void pot( HoleSpecS &h, float x, float z, float r = 3.2f, float depth = 1.4f )
{
    addBunker( h, x, z, r, r * 0.85f, x * 7.0f + z, depth );
}

/** @brief A few small windswept tree groups; the links have hardly any trees. */
void fewTrees( HoleSpecS &h, float x, float z, int n = 3 )
{
    addTrees( h, x, z, 6.0f, n, 0.5f, 9.0f );
}

/** @brief Common settings of a links hole: firm, wavy ground, steep dune banks (a sea hole: flatter, the sea needs a level shore). */
void links( HoleSpecS &h, float bounds, bool seaHole = false )
{
    h.m_bounds = seaHole ? 84.0f : std::min( bounds, 64.0f );
    h.m_banks = seaHole ? 0.03f : 0.07f;
    h.m_roughness = seaHole ? 0.8f : 1.35f;
}

/** @return hole 1: an opener through a gate of dunes, pot bunkers right and left */
HoleSpecS duenentor()
{
    HoleSpecS h = startHole( "Dünentor", "Dune Gate", 4, 501,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 85, 30, 3.8f }, { -5, 190, 32, 3.4f },
                               { -12, 290, 28, 3.3f }, { -14, 345, 24, 3.3f }, { -14, 382, 0, 3.3f } } );
    links( h, 90 );
    shapeGreen( h, 14, 10, -10, 0.22f, 40, { 2, 1 }, { 0.008f, -0.010f }, { { { 4, 3 }, 7, 0.16f }, { { -5, -2 }, 6, -0.12f } } );
    pot( h, 14, 240 );
    pot( h, -26, 262, 3.6f );
    flankBunker( h, -8, 14, 3.6f, 3.0f, 1.2f );
    flankBunker( h, 8, -13, 3.4f, 3.0f, 1.2f );
    dunes( h, 1.4f );
    frameGreen( h );
    addHill( h, 38, 78, 20.0f, 5.0f );   // the gate: two big dunes either side of the fairway
    addHill( h, -40, 84, 20.0f, 5.4f );
    addDecor( h, 40, 190, "fox", 200 );
    h.m_wind = { 40, 5.5f, 0.4f };
    return h;
}

/** @return hole 2: a dogleg right through heather; the pot bunker on the inside corner eats the cut */
HoleSpecS heidewind()
{
    HoleSpecS h = startHole( "Heidewind", "Heather Wind", 4, 511,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 85, 28, 3.8f }, { -5, 180, 30, 3.4f },
                               { -35, 260, 28, 3.0f }, { -72, 318, 26, 3.0f }, { -100, 352, 0, 3.2f } } );
    links( h, 90 );
    shapeGreen( h, 11, 14, -45, 0.16f, 90, { -2, 1 }, { -0.010f, -0.008f }, { { { 3, -3 }, 7, 0.15f } } );
    pot( h, -62, 255, 3.4f );
    pot( h, -52, 292, 3.0f );
    pot( h, 8, 200, 3.4f );
    flankBunker( h, -8, 13, 3.6f, 3.0f, 1.2f );
    flankBunker( h, 6, -12, 3.4f, 3.0f, 1.2f );
    dunes( h, 1.4f );
    frameGreen( h );
    addHill( h, -50, 214, 22.0f, 4.5f );   // a big dune on the inside of the bend
    addDecor( h, 30, 215, "fox", 250 );
    h.m_wind = { 120, 6.0f, 0.45f };
    return h;
}

/** @return hole 3: a par 3 along the shore, the sea on the right */
HoleSpecS moewenschrei()
{
    HoleSpecS h = startHole( "Möwenschrei", "Gull's Cry", 3, 521,
                             { { 0, 0, 0, 4.0f }, { 0, 60, 0, 3.8f }, { 0, 115, 14, 3.5f }, { 0, 168, 0, 3.4f } }, 74.0f );
    links( h, 100, true );
    shapeGreen( h, 12, 11, 0, 0.15f, 130, { 2, 0 }, { 0.010f, -0.012f }, { { { -4, 2 }, 6, 0.13f } } );
    sea( h, -1, 20, 30, 235, 16 );
    pot( h, 15, 150 );
    pot( h, 0, 186, 3.4f );
    pot( h, -14, 160, 3.0f );
    dunes( h, 1.4f, -1 );
    frameGreen( h, -1.0f );
    addDecor( h, -12, 90, "gulls", 0 );
    h.m_wind = { 270, 6.5f, 0.45f };
    return h;
}

/**
 * @return hole 4, the master hole: a par 5 from a high dune; a ridge splits the way: broad and long on the land side, or
 *         down into the narrow valley between the dunes and the beach, from where the green is in reach
 */
HoleSpecS brandungspfad()
{
    HoleSpecS h = startHole( "Leuchtturmtal", "Lighthouse Valley", 5, 531,
                             { { 0, 0, 0, 13.0f }, { 10, 40, 0, 10.0f }, { 32, 95, 30, 6.0f }, { 52, 175, 36, 5.0f }, { 58, 270, 36, 4.8f },
                               { 42, 360, 32, 4.4f }, { 16, 430, 28, 4.0f }, { 0, 490, 0, 4.0f } } );
    links( h, 100, true );
    h.m_altFairways = { { { { 0, 0 }, 0, 0 }, { { -9, 120 }, 0, 0 }, { { -15, 188 }, 22, 0 }, { { -20, 250 }, 26, 0 }, { { -16, 330 }, 26, 0 },
                          { { -4, 400 }, 26, 0 }, { { 10, 440 }, 26, 0 } } };
    shapeGreen( h, 13, 13, 0, 0.14f, 60, { 1, 1 }, { 0.008f, -0.010f }, { { { 4, -3 }, 7, 0.15f } } );
    shore( h, { { -46, -20 }, { -46, 60 }, { -43, 140 }, { -40, 210 }, { -41, 280 }, { -38, 350 }, { -30, 420 }, { -27, 480 }, { -40, 540 } } );
    // The ridge between the two ways, a low bank of dunes towards the beach.
    for ( const Vector3 &d : { Vector3{ 14, 7, 140 }, { 16, 9, 172 }, { 18, 10, 206 }, { 20, 10, 240 }, { 20, 9, 274 }, { 16, 7, 306 }, { 12, 4.5f, 336 } } )
        addHill( h, d.x, d.z, 27.0f, d.y );
    for ( const Vector3 &d : { Vector3{ -36, 2.4f, 190 }, { -38, 2.0f, 262 }, { -34, 2.2f, 372 } } ) addHill( h, d.x, d.z, 15.0f, d.y );
    pot( h, 34, 236, 3.4f );
    pot( h, 72, 214, 3.4f );
    pot( h, 26, 384, 3.4f );
    pot( h, 2, 372, 3.2f );
    flankBunker( h, -9, 14, 3.6f, 3.0f, 1.2f );
    flankBunker( h, 4, -16, 3.4f, 3.0f, 1.2f );
    addHill( h, 96, 160, 40, 7 );
    addHill( h, 104, 250, 44, 8 );
    addHill( h, 88, 350, 38, 6 );
    addHill( h, 44, 470, 26, 5 );
    addHill( h, 14, 526, 24, 4 );
    addHill( h, -24, -14, 26, 3 );
    addDecor( h, -30, 300, "gulls", 0 );
    addDecor( h, 62, 420, "bench", 90 );
    h.m_wind = { 200, 5.0f, 0.4f };
    makeMaster( h, { { 52, 210 }, { 28, 398 } }, { { -18, 236 }, { 0, 490 } }, { -44, 172 }, { 16, 172 },
                "Links hinter dem Dünenkamm ist viel Platz. Im Tal am Strand ist es eng, aber von dort ist das Grün in Reichweite.",
                "Plenty of room on the left behind the ridge. The valley by the beach is tight, but the green is in reach from there." );
    setMark( h, "lighthouse", -20, 528, 200, 14 );
    return h;
}

/** @return hole 5: a par 4 over a burn that curls across the fairway; a footbridge for walkers */
HoleSpecS salzwiese()
{
    HoleSpecS h = startHole( "Salzwiese", "Salt Meadow", 4, 541,
                             { { 0, 0, 0, 3.4f }, { 0, 40, 0, 3.4f }, { 0, 85, 30, 3.2f }, { 4, 185, 32, 3.0f },
                               { 10, 270, 30, 2.8f }, { 6, 330, 24, 2.8f }, { 4, 368, 0, 2.8f } } );
    links( h, 90 );
    shapeGreen( h, 13, 10, 20, 0.22f, 20, { -2, 1 }, { 0.006f, -0.010f }, { { { 3, 3 }, 7, 0.15f }, { { -5, -3 }, 6, -0.13f } } );
    h.m_streams = { { { { 70, 225 }, { 40, 238 }, { 10, 248 }, { -30, 256 }, { -75, 262 } }, 3.6f, 0.8f } };
    h.m_path = { { 24, 222 }, { 24, 244 }, { 24, 268 } };
    addDecor( h, 24, 241, "bridge", 90 );
    pot( h, -16, 292 );
    pot( h, 28, 300, 3.4f );
    flankBunker( h, -8, 13, 3.6f, 3.0f, 1.2f );
    flankBunker( h, 6, -12, 3.4f, 3.0f, 1.2f );
    dunes( h, 1.4f );
    frameGreen( h );
    fewTrees( h, -44, 150, 3 );
    h.m_wind = { 300, 5.5f, 0.4f };
    return h;
}

/** @return hole 6: a long par 4 up to a raised green; five pot bunkers litter the landing area */
HoleSpecS kesselrand()
{
    HoleSpecS h = startHole( "Kesselrand", "Cauldron Rim", 4, 551,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 90, 28, 4.2f }, { 6, 190, 28, 4.8f },
                               { 20, 290, 26, 5.2f }, { 26, 350, 24, 5.2f }, { 26, 395, 0, 5.3f } } );
    links( h, 90 );
    shapeGreen( h, 11, 13, 10, 0.15f, 50, { 0, 2 }, { 0.010f, -0.012f }, { { { -3, 3 }, 7, 0.16f } } );
    pot( h, 2, 240, 3.2f );
    pot( h, -14, 256, 3.4f );
    pot( h, 30, 262, 3.2f );
    pot( h, 14, 232, 2.8f );
    pot( h, -6, 278, 3.0f );
    flankBunker( h, -6, 13, 3.6f, 3.0f, 1.3f );
    flankBunker( h, 8, -12, 3.4f, 3.0f, 1.3f );
    addHill( h, 26, 412, 24, 2.0f );
    dunes( h, 1.4f );
    frameGreen( h );
    h.m_wind = { 200, 6.0f, 0.45f };
    return h;
}

/** @return hole 7: a short par 3 into a bowl of dunes */
HoleSpecS fuchsbau()
{
    HoleSpecS h = startHole( "Fuchsbau", "Fox Den", 3, 561,
                             { { 0, 0, 0, 5.0f }, { 0, 60, 0, 4.6f }, { 0, 110, 12, 4.0f }, { 0, 150, 0, 3.8f } }, 52.0f );
    links( h, 90 );
    shapeGreen( h, 12, 11, 0, 0.16f, 40, { 0, 1 }, { 0.004f, -0.006f }, { { { 4, -2 }, 6, 0.14f }, { { -4, 4 }, 6, -0.10f } } );
    addHill( h, -34, 150, 24, 3.5f );
    addHill( h, 34, 158, 24, 3.5f );
    addHill( h, 0, 192, 26, 4.0f );
    pot( h, -12, 140, 3.2f );
    pot( h, 14, 138, 3.2f );
    pot( h, 0, 166, 3.0f );
    dunes( h, 1.4f );
    addDecor( h, 38, 120, "fox", 250 );
    h.m_wind = { 90, 5.0f, 0.4f };
    return h;
}

/** @return hole 8: a narrow par 4 along an exposed ridge, the wind is the hazard */
HoleSpecS windfang()
{
    HoleSpecS h = startHole( "Windfang", "Wind Catcher", 4, 571,
                             { { 0, 0, 0, 6.0f }, { 0, 40, 0, 6.0f }, { 0, 90, 26, 5.8f }, { 8, 190, 26, 5.4f },
                               { 20, 290, 24, 5.0f }, { 16, 355, 22, 4.8f }, { 12, 390, 0, 4.8f } } );
    links( h, 90 );
    h.m_roughness = 1.6f;
    shapeGreen( h, 11, 12, -10, 0.15f, 70, { 1, 0 }, { 0.014f, -0.010f }, { { { -3, 3 }, 6, 0.15f } } );
    pot( h, -20, 250, 3.4f );
    pot( h, 36, 300, 3.4f );
    flankBunker( h, -6, 12, 3.4f, 3.0f, 1.3f );
    flankBunker( h, 6, -11, 3.4f, 3.0f, 1.3f );
    dunes( h, 1.6f );
    frameGreen( h );
    addDecor( h, 40, 200, "fox", 200 );
    h.m_wind = { 180, 8.0f, 0.55f };
    return h;
}

/** @return hole 9: a par 5 home along the sea on the left, a burn before the green */
HoleSpecS strandhafer()
{
    HoleSpecS h = startHole( "Strandhafer", "Marram Grass", 5, 581,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 3.0f }, { 0, 85, 30, 3.0f }, { -6, 190, 32, 3.2f },
                               { -14, 300, 30, 3.4f }, { -6, 410, 30, 3.2f }, { 4, 480, 26, 3.0f }, { 4, 530, 0, 3.0f } } );
    links( h, 100, true );
    shapeGreen( h, 13, 12, 10, 0.15f, 100, { 1, 1 }, { -0.006f, -0.010f }, { { { 4, 3 }, 7, 0.15f }, { { -4, -4 }, 6, -0.10f } } );
    sea( h, 1, 30, 100, 430, 24 );
    h.m_streams = { { { { 55, 436 }, { 25, 444 }, { -15, 450 }, { -55, 458 } }, 3.6f, 0.8f } };
    pot( h, -22, 250, 3.4f );
    pot( h, 22, 340, 3.4f );
    flankBunker( h, -8, 14, 3.6f, 3.0f, 1.3f );
    flankBunker( h, 6, -13, 3.4f, 3.0f, 1.3f );
    dunes( h, 1.4f, 1 );
    frameGreen( h, 1.0f );
    addDecor( h, 8, 210, "gulls", 0 );
    addDecor( h, -22, 538, "bench", 180 );
    h.m_wind = { 90, 6.5f, 0.5f };
    return h;
}

/** @return hole 10: a short par 4 on the sea shore to the left */
HoleSpecS muschelbank()
{
    HoleSpecS h = startHole( "Muschelbank", "Shell Bank", 4, 591,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 3.0f }, { 0, 85, 30, 3.0f }, { 3, 180, 30, 3.0f },
                               { 14, 260, 26, 3.0f }, { 22, 315, 22, 3.0f }, { 24, 350, 0, 3.0f } } );
    links( h, 100, true );
    shapeGreen( h, 11, 12, 20, 0.16f, 10, { 0, 1 }, { -0.008f, -0.010f }, { { { 3, 3 }, 6, 0.14f } } );
    sea( h, 1, 26, 50, 335, 20 );
    pot( h, 26, 214, 3.4f );
    pot( h, -22, 250, 3.4f );
    flankBunker( h, -6, 12, 3.4f, 3.0f, 1.3f );
    flankBunker( h, 6, -12, 3.4f, 3.0f, 1.3f );
    dunes( h, 1.4f, 1 );
    frameGreen( h, 1.0f );
    addDecor( h, 6, 240, "gulls", 0 );
    h.m_wind = { 80, 6.0f, 0.5f };
    return h;
}

/** @return hole 11: an uphill par 4, the green is blind over a crest */
HoleSpecS ginsterhang()
{
    HoleSpecS h = startHole( "Ginsterhang", "Gorse Slope", 4, 601,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 3.4f }, { 0, 90, 28, 4.2f }, { -4, 190, 30, 6.0f },
                               { -14, 280, 28, 8.0f }, { -22, 345, 24, 9.0f }, { -22, 380, 0, 9.2f } } );
    links( h, 90 );
    shapeGreen( h, 14, 10, -20, 0.2f, 60, { 0, 1 }, { 0.008f, 0.004f }, { { { 3, -3 }, 6, 0.14f }, { { -5, 3 }, 6, -0.12f } } );
    addHill( h, -6, 235, 26, 2.2f );
    pot( h, 14, 236, 3.4f );
    pot( h, -28, 300, 3.4f );
    flankBunker( h, -7, 12, 3.6f, 3.0f, 1.3f );
    flankBunker( h, 6, -12, 3.4f, 3.0f, 1.3f );
    dunes( h, 1.4f );
    frameGreen( h );
    addDecor( h, 20, 240, "fox", 180 );
    h.m_wind = { 200, 5.5f, 0.4f };
    return h;
}

/** @return hole 12: a long par 3 to a green in a saddle between two high dunes */
HoleSpecS duenensattel()
{
    HoleSpecS h = startHole( "Dünensattel", "Dune Saddle", 3, 611,
                             { { 0, 0, 0, 7.0f }, { 0, 60, 0, 6.0f }, { 0, 130, 14, 4.6f }, { 0, 185, 0, 4.6f } }, 52.0f );
    links( h, 90 );
    h.m_tees[0].m_raise = 0.8f;
    shapeGreen( h, 12, 12, 0, 0.15f, 120, { 0, 1 }, { 0.006f, -0.008f }, { { { -4, 3 }, 7, 0.14f } } );
    addHill( h, -38, 170, 26, 5.0f );
    addHill( h, 38, 178, 26, 5.0f );
    addHill( h, 0, 215, 30, 4.0f );
    pot( h, -14, 168, 3.4f );
    pot( h, 14, 170, 3.4f );
    pot( h, 0, 150, 3.0f );
    dunes( h, 1.4f );
    h.m_wind = { 280, 6.5f, 0.5f };
    return h;
}

/** @return hole 13: a par 5 that a winding tidal creek crosses twice */
HoleSpecS prielschlaengel()
{
    HoleSpecS h = startHole( "Prielschlängel", "Creek Winder", 5, 621,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 3.0f }, { 0, 85, 30, 3.0f }, { 8, 190, 32, 3.0f },
                               { 20, 300, 30, 3.0f }, { 10, 400, 28, 3.0f }, { -4, 465, 26, 3.0f }, { -4, 505, 0, 3.0f } } );
    links( h, 90 );
    shapeGreen( h, 14, 11, 25, 0.22f, 150, { 1, 0 }, { 0.006f, -0.010f }, { { { 3, 3 }, 6, 0.14f }, { { -4, -3 }, 6, -0.11f } } );
    h.m_streams = { { { { -60, 230 }, { -30, 245 }, { 0, 252 }, { 30, 262 }, { 65, 278 } }, 3.8f, 0.8f },
                    { { { 60, 410 }, { 30, 420 }, { -5, 428 }, { -40, 440 }, { -75, 455 } }, 3.8f, 0.8f } };
    h.m_path = { { 24, 244 }, { 26, 270 }, { 26, 300 } };
    addDecor( h, 26, 261, "bridge", 90 );
    pot( h, -22, 330, 3.4f );
    pot( h, 30, 370, 3.4f );
    flankBunker( h, -8, 13, 3.6f, 3.0f, 1.3f );
    flankBunker( h, 6, -12, 3.4f, 3.0f, 1.3f );
    dunes( h, 1.4f );
    frameGreen( h );
    fewTrees( h, 46, 150, 3 );
    h.m_wind = { 300, 5.5f, 0.45f };
    return h;
}

/** @return hole 14: a short par 4 in the rabbits' warren, bunkers everywhere */
HoleSpecS kaninchenwiese()
{
    HoleSpecS h = startHole( "Kaninchenwiese", "Rabbit Warren", 4, 631,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 80, 30, 4.2f }, { -3, 170, 30, 4.0f },
                               { -10, 255, 26, 4.0f }, { -12, 305, 22, 4.0f }, { -12, 335, 0, 4.2f } } );
    links( h, 90 );
    shapeGreen( h, 10, 15, 0, 0.2f, 20, { 0, 1 }, { 0.006f, -0.010f }, { { { 3, 2 }, 6, 0.14f }, { { -3, -4 }, 5, -0.10f } } );
    pot( h, 8, 190, 3.2f );
    pot( h, -22, 210, 3.2f );
    pot( h, 18, 240, 3.0f );
    pot( h, -24, 272, 3.2f );
    pot( h, 6, 286, 3.0f );
    flankBunker( h, -6, 12, 3.4f, 3.0f, 1.3f );
    flankBunker( h, 6, -11, 3.4f, 3.0f, 1.3f );
    dunes( h, 1.1f );
    frameGreen( h );
    addDecor( h, 30, 150, "fox", 200 );
    h.m_wind = { 150, 5.0f, 0.4f };
    return h;
}

/** @return hole 15: the hardest par 4, long and into the wind, up to a green on a dune top */
HoleSpecS sturmhaube()
{
    HoleSpecS h = startHole( "Sturmhaube", "Storm Cap", 4, 641,
                             { { 0, 0, 0, 5.0f }, { 0, 40, 0, 5.0f }, { 0, 90, 28, 5.2f }, { 6, 190, 28, 5.6f },
                               { 22, 285, 26, 6.2f }, { 30, 350, 24, 7.0f }, { 30, 395, 0, 7.4f } } );
    links( h, 90 );
    h.m_roughness = 1.5f;
    shapeGreen( h, 11, 13, 15, 0.16f, 80, { 1, 1 }, { 0.010f, -0.010f }, { { { -3, 3 }, 6, 0.15f }, { { 4, -3 }, 6, -0.10f } } );
    pot( h, -12, 238, 3.4f );
    pot( h, 30, 262, 3.4f );
    pot( h, 14, 318, 3.2f );
    flankBunker( h, -6, 12, 3.6f, 3.0f, 1.4f );
    flankBunker( h, 6, -12, 3.4f, 3.0f, 1.4f );
    addHill( h, 34, 412, 24, 2.5f );
    dunes( h, 1.5f );
    frameGreen( h );
    h.m_wind = { 185, 7.5f, 0.55f };
    return h;
}

/** @return hole 16: a par 3 down from a high tee to a green by the sea */
HoleSpecS leuchtfeuer()
{
    HoleSpecS h = startHole( "Leuchtfeuer", "Beacon Fire", 3, 651,
                             { { 0, 0, 0, 14.0f }, { 0, 50, 0, 11.0f }, { 0, 110, 12, 6.5f }, { 0, 155, 0, 5.0f } }, 74.0f );
    links( h, 100, true );
    h.m_tees[0].m_raise = 0.8f;
    shapeGreen( h, 13, 10, 70, 0.22f, 70, { -2, 0 }, { -0.006f, 0.004f }, { { { 4, 3 }, 6, 0.14f }, { { -4, -3 }, 5, -0.11f } } );
    sea( h, 1, 18, 55, 215, 28 );
    pot( h, -14, 168, 3.4f );
    pot( h, 14, 140, 3.0f );
    pot( h, 0, 180, 3.0f );
    dunes( h, 1.4f, 1 );
    frameGreen( h, 1.0f );
    addDecor( h, 6, 10, "bench", 270 );
    addDecor( h, -16, 120, "gulls", 0 );
    h.m_wind = { 90, 6.5f, 0.5f };
    return h;
}

/** @return hole 17: a par 5 along the ridge of the dunes, pot bunkers and a burn early on */
HoleSpecS duenenreiter()
{
    HoleSpecS h = startHole( "Dünenreiter", "Dune Rider", 5, 661,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 85, 28, 4.2f }, { 4, 190, 30, 5.0f },
                               { -10, 290, 28, 6.0f }, { -30, 380, 26, 6.4f }, { -24, 460, 24, 5.6f }, { -14, 520, 0, 5.0f } } );
    links( h, 90 );
    shapeGreen( h, 12, 13, -10, 0.15f, 30, { -1, 2 }, { 0.008f, -0.010f }, { { { 3, -3 }, 7, 0.15f } } );
    h.m_streams = { { { { 55, 130 }, { 25, 136 }, { -15, 140 }, { -55, 148 } }, 3.4f, 0.8f } };
    pot( h, 22, 250, 3.4f );
    pot( h, -22, 330, 3.4f );
    pot( h, 8, 360, 3.2f );
    pot( h, -42, 430, 3.2f );
    flankBunker( h, -8, 14, 3.6f, 3.0f, 1.3f );
    flankBunker( h, 6, -13, 3.4f, 3.0f, 1.3f );
    dunes( h, 1.6f );
    frameGreen( h );
    fewTrees( h, 46, 336, 3 );
    h.m_wind = { 240, 6.5f, 0.5f };
    return h;
}

/** @return hole 18: the finish, the sea on the right and the clubhouse behind the green */
HoleSpecS hafenlicht()
{
    HoleSpecS h = startHole( "Hafenlicht", "Harbour Light", 4, 671,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 3.0f }, { 0, 85, 30, 3.0f }, { -4, 185, 32, 3.0f },
                               { -14, 280, 30, 3.2f }, { -26, 350, 26, 3.2f }, { -30, 395, 0, 3.2f } } );
    links( h, 100, true );
    shapeGreen( h, 13, 12, -20, 0.15f, 110, { 2, 1 }, { 0.010f, -0.008f }, { { { -4, 3 }, 7, 0.15f } } );
    sea( h, -1, 27, 110, 445, 34 );
    pot( h, 22, 240, 3.4f );
    pot( h, -28, 296, 3.4f );
    flankBunker( h, -8, 14, 3.6f, 3.0f, 1.3f );
    flankBunker( h, 8, -13, 3.4f, 3.0f, 1.3f );
    dunes( h, 1.4f, -1 );
    frameGreen( h, -1.0f );
    addDecor( h, -4, 412, "bench", 180 );
    addDecor( h, -46, 300, "gulls", 0 );
    h.m_wind = { 70, 6.0f, 0.5f };
    return h;
}

/** @return the course */
CourseSpecS duenenkamm()
{
    CourseSpecS c;
    c.m_id = "duenenkamm";
    c.m_nameDe = "Dünenkamm";
    c.m_nameEn = "Dünenkamm";
    c.m_blurbDe = "Küsten-Links mit Dünen, Heide, tiefen Topfbunkern, Bächen und dem Meer; kaum Bäume, aber immer Wind";
    c.m_blurbEn = "A coastal links of dunes, heather, deep pot bunkers, burns and the sea; hardly any trees, but always wind";
    c.m_mood = MoodE::MIDDAY;
    c.m_look.m_theme = ThemeE::LINKS;
    c.m_look.m_grassTint = { 255, 240, 192, 255 };
    c.m_look.m_foliageTint = { 232, 236, 214, 255 };
    c.m_look.m_skyTint = { 228, 240, 255, 255 };
    c.m_look.m_waterTint = { 205, 232, 240, 255 };
    c.m_look.m_conifers = 0.1f;
    c.m_look.m_mist = 0.05f;
    c.m_order = 2;
    c.m_holes = { duenentor(),    heidewind(),     moewenschrei(), brandungspfad(),   salzwiese(),   kesselrand(),
                  fuchsbau(),     windfang(),      strandhafer(),  muschelbank(),     ginsterhang(), duenensattel(),
                  prielschlaengel(), kaninchenwiese(), sturmhaube(), leuchtfeuer(),  duenenreiter(), hafenlicht() };
    return c;
}

const CourseRegistrarS g_duenenkamm( &duenenkamm );   ///< registers the course

}   // namespace

}   // namespace evergreen
