/**
 * @file Holes_Heidekamp.cpp
 * @brief Heidekamp: open heathland in late summer. Rolling sandy ground, wide swathes of purple heather, sandy waste areas
 *        and wild natural bunkers, birch and pine groups, juniper bushes, peaty moor ponds, a farm track and a sheepfold
 *        (the seventh course, theme HEATH).
 *
 * Hole coordinates as in Course.h: +z from the tee towards the green, +x is the player's left. The fairways are wide;
 * what is not fairway is heather (rough), so a miss is punished by the ground, not by woods. Trees are few and stand in
 * groups, so the views are wide.
 *
 * @author Rene Weller
 */
#include "Course.h"
#include "HoleBuild.h"

namespace evergreen
{

namespace
{

/**
 * @brief Common settings of a heath hole: open, rolling ground with soft banks.
 * @param[in,out] h       the hole
 * @param[in]     bounds  out of bounds this far from the centre line (m)
 * @param[in]     banks   how much the ground rises away from the fairway (per m)
 * @param[in]     rough   how wavy the heath is
 */
void heath( HoleSpecS &h, float bounds = 80.0f, float banks = 0.05f, float rough = 1.2f )
{
    h.m_bounds = bounds;
    h.m_banks = banks;
    h.m_roughness = rough;
}

/**
 * @brief A natural sand scrape: irregular, with wild edges (a main patch and two satellites).
 * @param[in,out] h      the hole
 * @param[in]     x      middle x
 * @param[in]     z      middle z
 * @param[in]     rx     half extent across
 * @param[in]     rz     half extent along
 * @param[in]     angle  turned about y (deg)
 * @param[in]     depth  how deep (m)
 */
void sand( HoleSpecS &h, float x, float z, float rx, float rz, float angle = 0.0f, float depth = 0.6f )
{
    h.m_bunkers.push_back( { { x, z }, { rx, rz }, angle, 0.24f, depth } );
    if ( rx + rz > 14.0f )
    {
        h.m_bunkers.push_back( { { x + rx * 0.55f, z + rz * 0.45f }, { rx * 0.5f, rz * 0.55f }, angle + 35.0f, 0.22f, depth * 0.8f } );
        h.m_bunkers.push_back( { { x - rx * 0.5f, z - rz * 0.5f }, { rx * 0.45f, rz * 0.5f }, angle - 30.0f, 0.22f, depth * 0.8f } );
    }
}

/**
 * @brief A bunker beside the green, seen from the line of approach (like flankBunker() but ragged).
 * @param[in,out] h      the hole
 * @param[in]     back   metres from the green's middle towards the way on (negative: in front of the green)
 * @param[in]     side   metres to the left of the line of approach (negative: right)
 * @param[in]     rx     half extent across the approach
 * @param[in]     rz     half extent along it
 * @param[in]     depth  how deep (m)
 */
void flank( HoleSpecS &h, float back, float side, float rx, float rz, float depth = 0.8f )
{
    const std::vector<FairwayPointS> &f = h.m_fairway;
    Vector2     a = f.back().m_pos - f[f.size() - 2].m_pos;
    const float l = std::sqrt( a.x * a.x + a.y * a.y );
    a = { a.x / l, a.y / l };
    const Vector2 left = { a.y, -a.x };
    const Vector2 p = h.m_green.m_centre + a * back + left * side;
    h.m_bunkers.push_back( { p, { rx, rz }, std::atan2( -a.x, a.y ) * 57.29578f, 0.22f, depth } );
}

/** @brief Juniper bushes: a few small, dark conifers close together. */
void juniper( HoleSpecS &h, float x, float z, int n = 4 )
{
    addTrees( h, x, z, 4.5f, n, 1.0f, 3.6f );
}

/** @brief A copse of birches. */
void birches( HoleSpecS &h, float x, float z, float r = 8.0f, int n = 6, float height = 12.0f )
{
    addTrees( h, x, z, r, n, 0.0f, height );
}

/** @brief A copse of Scots pines. */
void pines( HoleSpecS &h, float x, float z, float r = 9.0f, int n = 7, float height = 15.0f )
{
    addTrees( h, x, z, r, n, 1.0f, height );
}

/**
 * @brief Heather knolls and hollows beside the line: a gentle swell on both sides every so often.
 * @param[in,out] h       the hole
 * @param[in]     height  how high the knolls are (m); hollows lie between them
 * @param[in]     step    waypoints between two of them
 */
void swells( HoleSpecS &h, float height = 1.6f, size_t step = 1 )
{
    const std::vector<FairwayPointS> &f = h.m_fairway;
    float                             sgn = 1.0f;
    for ( size_t i = 2; i + 1 < f.size(); i += step )
    {
        const Vector2 d = f[i + 1].m_pos - f[i - 1].m_pos;
        const float   l = std::sqrt( d.x * d.x + d.y * d.y );
        const Vector2 left = { d.y / l, -d.x / l };
        const float   off = 46.0f + 6.0f * sgn;
        addHill( h, f[i].m_pos.x + left.x * off * sgn, f[i].m_pos.y + left.y * off * sgn, 24.0f, height * ( sgn > 0.0f ? 1.0f : 1.3f ) );
        sgn = -sgn;
    }
}

/** @return hole 1: an opener, wide and straight, the farm track along the left, a sheepfold at the tee */
HoleSpecS schaeferpfad()
{
    HoleSpecS h = startHole( "Schäferpfad", "Shepherd's Track", 4, 1101,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 90, 34, 3.8f }, { -4, 190, 36, 3.4f },
                               { -10, 285, 32, 3.2f }, { -12, 325, 26, 3.0f }, { -12, 358, 0, 3.0f } } );
    heath( h );
    shapeGreen( h, 13, 11, -10, 0.2f, 40, { 2, 1 }, { 0.008f, -0.010f }, { { { 4, 3 }, 7, 0.15f }, { { -5, -2 }, 6, -0.11f } } );
    sand( h, 30, 225, 6, 4, 20, 0.5f );
    sand( h, -34, 262, 5, 3.5f, -30, 0.5f );
    flank( h, -9, 14, 4, 3.2f );
    flank( h, 6, -13, 3.6f, 3.0f );
    pathAlong( h, 27, 0, 6 );
    swells( h, 1.2f );
    juniper( h, 44, 120, 4 );
    pines( h, 52, 215, 6.0f, 4 );
    birches( h, -48, 330, 8.0f, 5 );
    addDecor( h, 52, 40, "hut", 250 );
    addDecor( h, 46, 54, "sheep", 0 );
    addDecor( h, 20, 372, "bench", 180 );
    h.m_wind = { 70, 3.5f, 0.3f };
    return h;
}

/** @return hole 2: a forced carry over a sandy waste that lies right across the fairway */
HoleSpecS sandflug()
{
    HoleSpecS h = startHole( "Sandflug", "Drifting Sand", 4, 1111,
                             { { 0, 0, 0, 4.4f }, { 0, 40, 0, 4.4f }, { 0, 90, 32, 4.0f }, { 2, 190, 32, 3.6f },
                               { 4, 262, 28, 3.4f }, { 6, 302, 24, 3.4f }, { 6, 332, 0, 3.4f } } );
    heath( h );
    shapeGreen( h, 12, 12, 10, 0.18f, 100, { -2, 1 }, { -0.008f, -0.010f }, { { { 3, 3 }, 7, 0.16f } } );
    // the waste: a long pit of sand and scrapes right across the line, ~65 m deep
    sand( h, -4, 130, 55, 22, 4, 0.5f );
    sand( h, 30, 150, 26, 14, -22, 0.6f );
    sand( h, -34, 112, 22, 12, 25, 0.5f );
    sand( h, 16, 116, 8, 6, 40, 0.4f );
    flank( h, -8, 13, 4, 3.4f );
    flank( h, 4, -13, 4, 3.2f );
    swells( h, 1.4f );
    juniper( h, 52, 240, 4 );
    pines( h, -52, 255, 7.0f, 5 );
    addDecor( h, 40, 20, "sheep", 0 );
    addDecor( h, -24, 345, "bench", 160 );
    h.m_wind = { 280, 4.5f, 0.35f };
    return h;
}

/** @return hole 3: a par 3 over a peaty moor pond with reeds, a heron on the bank */
HoleSpecS moorauge()
{
    HoleSpecS h = startHole( "Moorauge", "Moor Eye", 3, 1121,
                             { { 0, 0, 0, 4.6f }, { 0, 60, 0, 4.0f }, { 0, 118, 14, 3.4f }, { 0, 168, 0, 3.2f } }, 70.0f );
    heath( h, 70.0f, 0.04f, 1.0f );
    h.m_tees[0].m_raise = 0.6f;
    shapeGreen( h, 13, 11, 0, 0.16f, 20, { 1, 0 }, { 0.008f, -0.012f }, { { { -4, 2 }, 6, 0.13f } } );
    addPond( h, -2, 100, 30, 24, 8, 2.0f );
    addPond( h, -30, 70, 9, 7, 30, 1.2f );
    h.m_ponds[0].m_lobe = 0.2f;
    sand( h, 16, 176, 6, 4, 30, 0.6f );
    sand( h, -14, 182, 5, 3.5f, -20, 0.6f );
    sand( h, 2, 148, 7, 3, 0, 0.5f );
    juniper( h, 46, 90, 4 );
    birches( h, -52, 140, 8.0f, 6 );
    pines( h, 8, 215, 12.0f, 8 );
    addDecor( h, -34, 112, "heron", 90 );
    addDecor( h, 36, 8, "bench", 200 );
    h.m_wind = { 120, 3.0f, 0.3f };
    return h;
}

/** @return hole 4: a long dogleg to the right round a copse of pines */
HoleSpecS kiefernkoppel()
{
    HoleSpecS h = startHole( "Kiefernkoppel", "Pine Paddock", 4, 1131,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 90, 32, 3.8f }, { -4, 170, 32, 3.6f },
                               { -22, 245, 28, 3.2f }, { -58, 308, 26, 3.0f }, { -90, 346, 24, 3.0f }, { -104, 365, 0, 3.0f } } );
    heath( h );
    shapeGreen( h, 12, 13, -40, 0.18f, 60, { -2, 2 }, { 0.010f, -0.008f }, { { { 3, -3 }, 7, 0.15f }, { { -5, 4 }, 6, -0.11f } } );
    pines( h, -48, 244, 12.0f, 18, 16.0f );   // the copse on the inside of the bend
    sand( h, -8, 258, 7, 5, 20, 0.7f );
    sand( h, 20, 230, 6, 4, -10, 0.6f );
    flank( h, -9, 15, 4, 3.2f );
    flank( h, 7, -14, 4, 3.4f );
    swells( h, 1.4f );
    juniper( h, 40, 130, 4 );
    birches( h, 30, 330, 9.0f, 6 );
    addDecor( h, 30, 190, "sheep", 0 );
    h.m_wind = { 30, 4.0f, 0.35f };
    return h;
}

/** @return hole 5: a short par 4, a cross bunker right in front of the green */
HoleSpecS querbalken()
{
    HoleSpecS h = startHole( "Querbalken", "Crossbar", 4, 1141,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 85, 34, 3.8f }, { 4, 160, 34, 3.5f },
                               { 8, 238, 30, 3.3f }, { 8, 280, 24, 3.3f }, { 8, 306, 0, 3.4f } } );
    heath( h );
    shapeGreen( h, 11, 14, 5, 0.16f, 70, { 0, 2 }, { 0.004f, -0.010f }, { { { 3, -3 }, 7, 0.12f }, { { -3, 5 }, 6, -0.08f } } );
    // the cross bunker: a long, narrow strip over the whole fairway, a good wedge in front of the green
    h.m_bunkers.push_back( { { 6, 268 }, { 32, 5.0f }, 0, 0.14f, 1.1f } );
    sand( h, -26, 168, 5, 4, 15, 0.5f );
    sand( h, 34, 205, 6, 4, -25, 0.5f );
    flank( h, 6, 14, 4, 3.2f );
    flank( h, 8, -14, 4, 3.2f );
    swells( h, 1.2f );
    juniper( h, -50, 100, 4 );
    juniper( h, 52, 270, 4 );
    pines( h, -48, 290, 8.0f, 6 );
    addDecor( h, -40, 140, "sheep", 0 );
    h.m_wind = { 250, 4.0f, 0.35f };
    return h;
}

/** @return hole 6: a par 3 from a high tee on a heather knoll, down to a green among sand scrapes */
HoleSpecS huenenblick()
{
    HoleSpecS h = startHole( "Hünenblick", "Giants' Lookout", 3, 1151,
                             { { 0, 0, 0, 16.0f }, { 0, 60, 0, 12.0f }, { 0, 128, 14, 7.6f }, { 0, 188, 0, 6.2f } }, 66.0f );
    heath( h, 66.0f, 0.04f, 1.1f );
    h.m_tees[0].m_raise = 0.8f;
    shapeGreen( h, 13, 11, -5, 0.2f, 130, { 0, 1 }, { 0.010f, 0.006f }, { { { 4, -2 }, 7, 0.15f }, { { -4, 4 }, 6, -0.12f } } );
    sand( h, -17, 180, 7, 5, -20, 0.8f );
    sand( h, 16, 172, 6, 4, 20, 0.7f );
    sand( h, 0, 158, 9, 3.5f, 0, 0.6f );
    sand( h, 6, 206, 8, 4, 10, 0.7f );
    addHill( h, 0, -14, 18.0f, 2.5f );   // the knoll under the tee
    addHill( h, 40, 120, 26.0f, 2.2f );
    addHill( h, -42, 150, 24.0f, 2.0f );
    pines( h, -44, 110, 7.0f, 5 );
    juniper( h, 42, 190, 4 );
    birches( h, 4, 238, 14.0f, 9 );
    addDecor( h, 8, 6, "bench", 270 );
    addDecor( h, -50, 60, "sheep", 0 );
    h.m_wind = { 200, 4.5f, 0.4f };
    return h;
}

/** @return hole 7: an uphill par 4 through junipers to a green on the shoulder of the hill */
HoleSpecS wacholderhang()
{
    HoleSpecS h = startHole( "Wacholderhang", "Juniper Slope", 4, 1161,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 3.2f }, { 0, 90, 30, 4.4f }, { 6, 185, 30, 7.2f },
                               { 14, 278, 28, 10.2f }, { 16, 335, 24, 11.8f }, { 14, 370, 0, 12.2f } } );
    heath( h );
    shapeGreen( h, 12, 12, 10, 0.18f, 90, { 1, 1 }, { 0.006f, -0.014f }, { { { 3, 3 }, 7, 0.15f }, { { -4, -4 }, 6, -0.11f } } );
    juniper( h, 40, 110, 5 );
    juniper( h, -38, 150, 5 );
    juniper( h, 44, 205, 4 );
    juniper( h, -42, 240, 5 );
    juniper( h, 52, 300, 4 );
    sand( h, -28, 215, 6, 4, -25, 0.6f );
    sand( h, 36, 262, 6, 4, 20, 0.6f );
    sand( h, 22, 318, 6, 3.5f, 10, 0.6f );
    flank( h, -9, 14, 4, 3.4f );
    flank( h, 6, -13, 3.6f, 3.0f );
    swells( h, 1.4f );
    pines( h, 54, 52, 6.0f, 4 );
    birches( h, -50, 345, 9.0f, 6 );
    addDecor( h, 0, 392, "bench", 180 );
    h.m_wind = { 170, 4.0f, 0.35f };
    return h;
}

/** @return hole 8: a long par 5 along a heather ridge, the ground falls away on both sides */
HoleSpecS heideruecken()
{
    HoleSpecS h = startHole( "Heiderücken", "Heather Ridge", 5, 1171,
                             { { 0, 0, 0, 6.0f }, { 0, 40, 0, 6.0f }, { 0, 90, 30, 6.2f }, { -6, 190, 28, 7.2f },
                               { -14, 290, 26, 8.2f }, { 2, 390, 26, 8.4f }, { 20, 470, 24, 7.6f }, { 22, 520, 0, 6.8f } } );
    heath( h, 78.0f, 0.04f, 1.0f );
    shapeGreen( h, 12, 13, -10, 0.2f, 40, { 1, 2 }, { 0.010f, -0.012f }, { { { 4, 3 }, 7, 0.16f }, { { -4, -4 }, 6, -0.12f } } );
    // the ridge: hollows on both sides all the way along
    const std::vector<FairwayPointS> &f = h.m_fairway;
    for ( size_t i = 2; i + 1 < f.size(); ++i )
        for ( float s : { 1.0f, -1.0f } )
            addHill( h, f[i].m_pos.x + s * 50.0f, f[i].m_pos.y, 30.0f, -2.6f );
    sand( h, 30, 255, 7, 5, 20, 0.7f );
    sand( h, -36, 330, 8, 5, -30, 0.7f );
    sand( h, 34, 410, 7, 5, 25, 0.7f );
    sand( h, -20, 452, 6, 4, -10, 0.6f );
    flank( h, -9, 14, 4, 3.4f );
    flank( h, 7, -14, 4, 3.4f );
    pines( h, -52, 100, 7.0f, 5 );
    juniper( h, 46, 180, 5 );
    juniper( h, -48, 440, 4 );
    birches( h, 56, 500, 9.0f, 6 );
    addDecor( h, 26, 300, "bench", 90 );
    h.m_wind = { 235, 5.0f, 0.4f };
    return h;
}

/** @return hole 9: a par 4 home to the farm between two rows of birches */
HoleSpecS birkenzeile()
{
    HoleSpecS h = startHole( "Birkenzeile", "Birch Row", 4, 1181,
                             { { 0, 0, 0, 3.6f }, { 0, 40, 0, 3.6f }, { 0, 88, 30, 3.6f }, { -3, 178, 30, 3.4f },
                               { 6, 262, 28, 3.2f }, { 10, 318, 24, 3.2f }, { 10, 350, 0, 3.2f } } );
    heath( h );
    shapeGreen( h, 13, 12, 15, 0.16f, 20, { -1, 1 }, { 0.008f, -0.010f }, { { { 4, 3 }, 7, 0.15f }, { { -5, -3 }, 6, -0.11f } } );
    for ( float z : { 110.0f, 165.0f, 220.0f, 275.0f } )
    {
        birches( h, 34.0f + z * 0.06f, z, 6.0f, 4, 13.0f );
        birches( h, -36.0f + z * 0.05f, z + 18.0f, 6.0f, 4, 13.0f );
    }
    sand( h, 24, 230, 6, 4, 25, 0.6f );
    sand( h, -22, 285, 5, 3.5f, -20, 0.6f );
    flank( h, -8, 14, 4, 3.2f );
    flank( h, 5, -13, 4, 3.2f );
    swells( h, 1.0f );
    pines( h, 4, 392, 14.0f, 10 );
    addDecor( h, 36, 345, "picnic", 220 );
    addDecor( h, -48, 20, "sheep", 0 );
    h.m_wind = { 20, 3.5f, 0.3f };
    return h;
}

/** @return hole 10: a par 4 beside old peat cuttings, a moor pond on the right of the landing area */
HoleSpecS torfstich()
{
    HoleSpecS h = startHole( "Torfstich", "Peat Cutting", 4, 1191,
                             { { 0, 0, 0, 3.2f }, { 0, 40, 0, 3.2f }, { 0, 90, 30, 3.0f }, { 6, 180, 30, 2.8f },
                               { 12, 265, 26, 2.6f }, { 10, 328, 24, 2.8f }, { 10, 362, 0, 2.8f } } );
    heath( h, 76.0f, 0.04f, 1.0f );
    shapeGreen( h, 12, 12, -10, 0.2f, 120, { 1, 1 }, { 0.008f, -0.010f }, { { { 3, 3 }, 7, 0.15f } } );
    addPond( h, -40, 215, 19, 30, 10, 1.8f );
    addPond( h, -20, 345, 8, 6, 20, 1.2f );
    h.m_ponds[0].m_lobe = 0.22f;
    sand( h, 38, 250, 6, 5, 20, 0.6f );
    sand( h, 22, 160, 5, 4, -20, 0.5f );
    sand( h, 30, 330, 5, 3.5f, 15, 0.6f );
    flank( h, -8, 14, 4, 3.2f );
    flank( h, 6, -12, 3.6f, 3.0f );
    swells( h, 1.2f );
    birches( h, 56, 120, 8.0f, 5 );
    pines( h, 52, 380, 9.0f, 7 );
    juniper( h, -52, 70, 4 );
    addDecor( h, -44, 205, "heron", 90 );
    addDecor( h, 40, 6, "bench", 200 );
    h.m_wind = { 150, 3.5f, 0.35f };
    return h;
}

/** @return hole 11: the drovers' road, a long par 5 beside a sandy track, a sheep hut halfway */
HoleSpecS ochsenweg()
{
    HoleSpecS h = startHole( "Ochsenweg", "Drovers' Road", 5, 1201,
                             { { 0, 0, 0, 3.6f }, { 0, 40, 0, 3.6f }, { 0, 90, 32, 3.5f }, { 8, 190, 32, 3.2f },
                               { 24, 290, 30, 3.0f }, { 26, 385, 28, 3.0f }, { 12, 455, 24, 3.0f }, { 4, 500, 0, 3.2f } } );
    heath( h );
    shapeGreen( h, 13, 13, 12, 0.18f, 70, { -1, 2 }, { -0.008f, -0.012f }, { { { 4, 3 }, 7, 0.15f }, { { -4, -4 }, 6, -0.12f } } );
    pathAlong( h, -27, 0, 7 );
    sand( h, 36, 228, 7, 5, 25, 0.6f );
    sand( h, -18, 290, 8, 4, -20, 0.6f );
    sand( h, 54, 340, 7, 5, 10, 0.6f );
    sand( h, 2, 408, 6, 4, 30, 0.6f );
    sand( h, -6, 480, 5, 3.5f, -15, 0.6f );
    flank( h, -9, 14, 4, 3.4f );
    flank( h, 7, -13, 3.8f, 3.2f );
    swells( h, 1.3f );
    pines( h, 56, 120, 7.0f, 5 );
    birches( h, -54, 220, 8.0f, 5 );
    juniper( h, -50, 360, 5 );
    pines( h, 56, 470, 9.0f, 7 );
    addDecor( h, -50, 255, "hut", 90 );
    addDecor( h, -46, 270, "sheep", 0 );
    addDecor( h, -34, 104, "bench", 90 );
    h.m_wind = { 130, 4.0f, 0.35f };
    return h;
}

/** @return hole 12: a short par 3 into a hollow ringed by heather knolls */
HoleSpecS heidemulde()
{
    HoleSpecS h = startHole( "Heidemulde", "Heather Bowl", 3, 1211,
                             { { 0, 0, 0, 8.0f }, { 0, 50, 0, 7.0f }, { 0, 102, 14, 3.8f }, { 0, 148, 0, 2.8f } }, 62.0f );
    heath( h, 62.0f, 0.04f, 1.0f );
    h.m_tees[0].m_raise = 0.6f;
    shapeGreen( h, 13, 11, 0, 0.18f, 150, { 0, 1 }, { 0.004f, 0.004f }, { { { 4, -2 }, 6, 0.13f }, { { -4, 4 }, 6, -0.10f } } );
    addHill( h, -36, 148, 24.0f, 4.0f );
    addHill( h, 36, 152, 24.0f, 4.0f );
    addHill( h, 0, 196, 28.0f, 4.4f );
    addHill( h, 0, 60, 22.0f, 1.8f );
    sand( h, -12, 140, 5, 4, -20, 0.8f );
    sand( h, 15, 136, 5, 4, 20, 0.8f );
    sand( h, 2, 166, 7, 3.5f, 0, 0.8f );
    sand( h, 0, 108, 8, 3.5f, 0, 0.5f );
    pines( h, 54, 190, 8.0f, 6 );
    juniper( h, -52, 100, 4 );
    addDecor( h, 8, 8, "bench", 90 );
    addDecor( h, -46, 40, "sheep", 0 );
    h.m_wind = { 90, 3.0f, 0.3f };
    return h;
}

/**
 * @return hole 13, the master hole: a fairway split by a windmill's knoll; the right strip is broad and long, the left one lies
 *         narrow behind a moor pond and opens the green
 */
HoleSpecS zwiegabel()
{
    HoleSpecS h = startHole( "Mühlengabel", "Windmill Fork", 4, 1221,
                             { { 0, 0, 0, 14.0f }, { -4, 45, 0, 10.6f }, { -24, 100, 32, 7.2f }, { -57, 165, 66, 5.6f }, { -68, 216, 52, 5.0f },
                               { -56, 256, 34, 4.8f }, { -16, 294, 26, 4.6f }, { 30, 307, 0, 4.8f } }, 80.0f );
    h.m_altFairways = { { { { 0, 0 }, 0, 0 }, { { 16, 110 }, 0, 0 }, { { 28, 214 }, 34, 0 }, { { 30, 248 }, 44, 0 }, { { 32, 284 }, 28, 0 } } };
    heath( h );
    shapeGreen( h, 10.0f, 13.5f, 0, 0.16f, 100, { 1, -1 }, { 0.008f, -0.012f }, { { { -4, 3 }, 7, 0.15f }, { { 5, -4 }, 6, -0.11f } } );
    addPond( h, 20, 155, 26, 47, -8, 1.6f );
    addPond( h, 83.5f, 246, 22, 50, 0, 1.6f );
    addPond( h, -31, 218, 16, 25, 0, 1.5f );
    addHill( h, -15, 262, 18, 3.0f );
    sand( h, -48, 286, 8, 6, 30, 0.8f );
    sand( h, -92, 236, 7, 5, -20, 0.6f );
    sand( h, 12, 298, 5.0f, 10, -20, 1.1f );
    addBunker( h, 34, 330, 6, 3.6f, 0 );
    birches( h, 74, 316, 9.0f, 7 );
    birches( h, 28, 14, 5.0f, 4 );
    pines( h, -30, 12, 5.0f, 4 );
    pines( h, 66, 342, 10.0f, 7 );
    pines( h, -76, 316, 11.0f, 8 );
    juniper( h, -20, 338, 5 );
    swells( h, 1.2f );
    addDecor( h, -62, 292, "bench", 180 );
    addDecor( h, -100, 180, "sheep", 0 );
    h.m_wind = { 210, 3.0f, 0.3f };
    makeMaster( h, { { -58, 184 } }, { { 32, 250 } }, { -8, 184 }, { 62, 176 },
                "Rechts an der Mühle vorbei ist es breit und weit. Links über das Moorwasser ist es schmal, aber kurz.",
                "Right past the mill it is broad and long. Left over the moor water it is narrow but short." );
    setMark( h, "windmill", -15, 262, 175, 12 );
    return h;
}

/** @return hole 14: a long par 4 into the wind between birch groves */
HoleSpecS birkhahn()
{
    HoleSpecS h = startHole( "Birkhahn", "Black Grouse", 4, 1231,
                             { { 0, 0, 0, 5.0f }, { 0, 40, 0, 5.0f }, { 0, 90, 28, 5.2f }, { -6, 190, 28, 5.8f },
                               { 4, 290, 26, 6.4f }, { 16, 360, 24, 6.2f }, { 18, 400, 0, 6.0f } } );
    heath( h );
    shapeGreen( h, 11, 13, 10, 0.18f, 50, { 0, 2 }, { 0.010f, -0.012f }, { { { -3, 3 }, 7, 0.16f }, { { 4, -3 }, 6, -0.10f } } );
    sand( h, 24, 238, 6, 5, 20, 0.7f );
    sand( h, -26, 275, 6, 5, -20, 0.7f );
    sand( h, 34, 340, 5, 4, 10, 0.6f );
    flank( h, -9, 14, 4, 3.4f );
    flank( h, 6, -13, 4, 3.4f );
    swells( h, 1.4f );
    birches( h, 48, 150, 10.0f, 8 );
    birches( h, -48, 230, 10.0f, 8 );
    birches( h, 52, 330, 9.0f, 6 );
    juniper( h, -44, 340, 4 );
    pines( h, 18, 440, 12.0f, 8 );
    addDecor( h, -34, 120, "bench", 270 );
    h.m_wind = { 190, 5.0f, 0.4f };
    return h;
}

/** @return hole 15: a tight par 4 past old marl pits, deep and open */
HoleSpecS mergelgrube()
{
    HoleSpecS h = startHole( "Mergelgrube", "Marl Pit", 4, 1241,
                             { { 0, 0, 0, 3.4f }, { 0, 40, 0, 3.4f }, { 0, 85, 28, 3.4f }, { -3, 170, 26, 3.0f },
                               { -10, 248, 24, 2.8f }, { -12, 302, 22, 2.8f }, { -12, 334, 0, 2.8f } } );
    heath( h, 74.0f, 0.045f, 1.1f );
    shapeGreen( h, 11, 12, -5, 0.2f, 40, { 1, 1 }, { 0.006f, -0.008f }, { { { 3, -3 }, 7, 0.11f }, { { -4, 3 }, 6, -0.08f } } );
    sand( h, -38, 212, 14, 20, 15, 1.3f );   // the big marl pit right of the landing area
    sand( h, 34, 262, 9, 12, -20, 1.1f );
    sand( h, 10, 190, 5, 4, 0, 0.6f );
    flank( h, -8, 13, 4, 3.4f );
    flank( h, 6, -12, 3.6f, 3.0f );
    swells( h, 1.2f );
    pines( h, -2, 380, 14.0f, 10 );
    pines( h, 56, 120, 8.0f, 5 );
    juniper( h, 44, 330, 4 );
    addDecor( h, 40, 14, "bench", 200 );
    addDecor( h, -54, 70, "sheep", 0 );
    h.m_wind = { 260, 4.0f, 0.4f };
    return h;
}

/** @return hole 16: a par 3 to a green on a crest, deep scrapes on both sides, the ground falls away behind */
HoleSpecS hirtenstein()
{
    HoleSpecS h = startHole( "Hirtenstein", "Shepherd's Stone", 3, 1251,
                             { { 0, 0, 0, 3.2f }, { 0, 60, 0, 3.8f }, { 0, 128, 14, 6.2f }, { 0, 178, 0, 8.2f } }, 66.0f );
    heath( h, 66.0f, 0.04f, 1.0f );
    shapeGreen( h, 12, 11, 0, 0.18f, 80, { 1, 1 }, { 0.002f, -0.012f }, { { { -4, 3 }, 6, 0.14f }, { { 4, -3 }, 6, -0.11f } } );
    sand( h, -18, 172, 6, 5, -20, 1.0f );
    sand( h, 18, 168, 6, 5, 20, 1.0f );
    sand( h, 0, 146, 9, 3.5f, 0, 0.7f );
    addHill( h, 0, 222, 26.0f, -2.6f );
    addHill( h, -40, 120, 22.0f, 1.8f );
    addHill( h, 40, 90, 22.0f, 1.6f );
    juniper( h, 40, 160, 4 );
    pines( h, -48, 205, 7.0f, 5 );
    birches( h, 50, 40, 8.0f, 5 );
    addDecor( h, 8, 8, "bench", 270 );
    addDecor( h, 52, 110, "sheep", 0 );
    h.m_wind = { 280, 5.0f, 0.4f };
    return h;
}

/** @return hole 17: a long par 5 past a moor pond, a second pond guards the front of the green */
HoleSpecS wollgrasmoor()
{
    HoleSpecS h = startHole( "Wollgrasmoor", "Cotton-Grass Moor", 5, 1261,
                             { { 0, 0, 0, 3.2f }, { 0, 40, 0, 3.2f }, { 0, 90, 30, 3.0f }, { 4, 190, 32, 2.8f },
                               { 18, 290, 30, 2.6f }, { 24, 385, 28, 2.4f }, { 14, 465, 22, 2.2f }, { 4, 512, 0, 2.2f } } );
    heath( h, 78.0f, 0.04f, 1.0f );
    shapeGreen( h, 13, 12, 5, 0.18f, 130, { 1, 1 }, { 0.006f, -0.012f }, { { { -4, 3 }, 7, 0.15f }, { { 5, -4 }, 6, -0.11f } } );
    addPond( h, 50, 300, 16, 24, -10, 1.8f );
    addPond( h, -24, 462, 14, 9, 15, 1.6f );
    h.m_ponds[0].m_lobe = 0.2f;
    sand( h, -30, 238, 7, 5, -20, 0.7f );
    sand( h, 2, 358, 8, 5, 10, 0.7f );
    sand( h, 24, 490, 5, 4, 20, 0.7f );
    sand( h, -8, 530, 7, 3.5f, 0, 0.7f );
    flank( h, -8, 14, 4, 3.2f );
    swells( h, 1.0f );
    birches( h, -52, 130, 9.0f, 6 );
    juniper( h, -46, 330, 4 );
    pines( h, 56, 130, 7.0f, 5 );
    birches( h, 8, 560, 14.0f, 9 );
    addDecor( h, 36, 296, "heron", 270 );
    addDecor( h, 38, 20, "bench", 200 );
    h.m_wind = { 170, 4.0f, 0.35f };
    return h;
}

/** @return hole 18: the way home along the farm track to the sheepfold behind the green */
HoleSpecS heimweg()
{
    HoleSpecS h = startHole( "Heimweg", "The Way Home", 4, 1271,
                             { { 0, 0, 0, 3.8f }, { 0, 40, 0, 3.8f }, { 0, 90, 34, 3.6f }, { -4, 185, 34, 3.2f },
                               { -16, 278, 30, 3.0f }, { -30, 345, 26, 2.8f }, { -34, 383, 0, 2.8f } } );
    heath( h );
    shapeGreen( h, 13, 12, -20, 0.18f, 110, { 1, 1 }, { 0.008f, -0.010f }, { { { -4, 3 }, 7, 0.15f }, { { 5, -3 }, 6, -0.11f } } );
    pathAlong( h, 30, 0, 6 );
    sand( h, -6, 238, 7, 5, 10, 0.6f );
    sand( h, 30, 190, 6, 4, 20, 0.5f );
    sand( h, -44, 300, 6, 5, -25, 0.7f );
    flank( h, -9, 14, 4, 3.4f );
    flank( h, 7, -14, 4, 3.4f );
    swells( h, 1.2f );
    pines( h, -52, 420, 10.0f, 8 );
    birches( h, 46, 400, 8.0f, 6 );
    juniper( h, 52, 150, 4 );
    addDecor( h, -66, 404, "hut", 200 );
    addDecor( h, -58, 392, "sheep", 0 );
    addDecor( h, -10, 410, "bench", 180 );
    addDecor( h, 24, 30, "sheep", 0 );
    h.m_wind = { 60, 3.5f, 0.3f };
    return h;
}

/** @return the course */
CourseSpecS heidekamp()
{
    CourseSpecS c;
    c.m_id = "heidekamp";
    c.m_nameDe = "Heidekamp";
    c.m_nameEn = "Heidekamp";
    c.m_blurbDe = "Offene Heidelandschaft im Spätsommer: lila Heide, Sandflächen, wilde Bunker, Birken und Kiefern, Moorteiche und ein Schafspferch";
    c.m_blurbEn = "Open heathland in late summer: purple heather, sandy wastes, wild bunkers, birches and pines, moor ponds and a sheepfold";
    c.m_mood = MoodE::AFTERNOON;
    c.m_look.m_theme = ThemeE::HEATH;
    c.m_look.m_grassTint = { 255, 240, 205, 255 };
    c.m_look.m_foliageTint = { 236, 232, 206, 255 };
    c.m_look.m_skyTint = { 250, 242, 248, 255 };
    c.m_look.m_waterTint = { 190, 168, 138, 255 };
    c.m_look.m_conifers = 0.5f;
    c.m_look.m_mist = 0.04f;
    c.m_look.m_leafFall = 0.02f;
    c.m_look.m_sunHeight = 0.4f;
    c.m_order = 6;
    c.m_holes = { schaeferpfad(),  sandflug(),   moorauge(),     kiefernkoppel(), querbalken(),   huenenblick(),
                  wacholderhang(), heideruecken(), birkenzeile(), torfstich(),     ochsenweg(),    heidemulde(),
                  zwiegabel(),     birkhahn(),   mergelgrube(),  hirtenstein(),   wollgrasmoor(), heimweg() };
    return c;
}

const CourseRegistrarS g_heidekamp( &heidekamp );   ///< registers the course

}   // namespace

}   // namespace evergreen
