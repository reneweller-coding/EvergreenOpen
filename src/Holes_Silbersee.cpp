/**
 * @file Holes_Silbersee.cpp
 * @brief Silbersee: lakes in a conifer forest, much water, an island green, morning mist (the second course); 18 holes.
 *
 * Hole coordinates as in Course.h: +z from the tee towards the green, +x is the player's left. The holes are written
 * with the helpers of HoleBuild.h. Only the holes that pass the checks of the holes suite are listed.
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
 * @brief Dresses a hole for the lake country: conifers on both sides in a ragged band (every stretch at its own distance),
 *        with openings where a lake lies, so the water is seen from the tee and the approach.
 * @param[in] left, right  distance of the forest from the centre line (m)
 * @param[in] depth        band depth (m)
 * @param[in] lg0, lg1     the left side is open from waypoint lg0 to lg1 (-1: closed)
 * @param[in] rg0, rg1     ... the right side
 */
void conifers( HoleSpecS &h, float left, float right, float depth = 28.0f, int lg0 = -1, int lg1 = -1, int rg0 = -1, int rg1 = -1 )
{
    static const float wob[7] = { 0.0f, 9.0f, 16.0f, 5.0f, 12.0f, 2.0f, 19.0f };
    const int          n = static_cast<int>( h.m_fairway.size() );
    for ( int side = 1; side >= -1; side -= 2 )
        for ( int s = 0; s + 1 < n; ++s )
        {
            const int g0 = side > 0 ? lg0 : rg0, g1 = side > 0 ? lg1 : rg1;
            if ( s >= g0 && s < g1 ) continue;
            const float off = ( side > 0 ? left : right ) + wob[( s * 3 + ( side > 0 ? 0 : 4 ) ) % 7];
            forestAlong( h, static_cast<float>( side ), off, static_cast<size_t>( s ), static_cast<size_t>( s + 1 ), depth, 0.85f, 21.0f, 6.0f );
        }
}

/** @brief The lake country's ground: nearly level, so the lakes lie at the fairway's height and are seen from the tee. */
void level( HoleSpecS &h, float raise = 0.0f )
{
    h.m_banks = 0.015f;
    if ( raise > 0.0f ) h.m_tees[0].m_raise = raise;
}

/** @return hole 1: a straight opener with a small lake to the left */
HoleSpecS nebelsteg()
{
    HoleSpecS h = startHole( "Nebelsteg", "Mist Pier", 4, 301,
                             { { 0, 0, 0, 10.0f }, { 0, 40, 0, 10.0f }, { 0, 72, 34, 9.6f }, { -3, 170, 36, 9.3f },
                               { -6, 260, 34, 9.0f }, { -4, 310, 24, 9.0f }, { -4, 345, 0, 9.0f } } );
    shapeGreen( h, 12, 13, 0, 0.1f, 40, { 2, 2 }, { 0.004f, -0.010f }, { { { 5, 3 }, 7, 0.14f } } );
    addPond( h, 46, 205, 26, 44, 10 );
    addBunker( h, -16, 332, 5, 3.5f, -15 );
    addBunker( h, 10, 330, 4.5f, 3.2f, 20 );
    level( h, 0.9f );
    conifers( h, 44, 44, 28, 3, 5 );
    addTrees( h, -36, 150, 12, 8, 0.9f, 20 );
    addTrees( h, 92, 205, 20, 16, 0.9f, 22 );
    addTrees( h, 32, 142, 6, 3, 0.5f, 15 );
    addTrees( h, 30, 268, 6, 3, 0.3f, 14 );
    addDecor( h, 52, 226, "ducks" );
    addDecor( h, 28, 205, "pond_bank", 90 );
    h.m_wind = { 30, 2.0f, 0.2f };
    return h;
}

/** @return hole 2: a par 3 to a green on an island in the lake */
HoleSpecS inselgruen()
{
    HoleSpecS h = startHole( "Inselgrün", "Island Green", 3, 311,
                             { { 0, 0, 0, 9.0f }, { 0, 70, 0, 9.0f }, { 0, 140, 0, 9.0f } }, 70.0f );
    shapeGreen( h, 14, 12, 0, 0.14f, 30, { 1, 2 }, { 0.004f, -0.008f }, { { { 4, 2 }, 6, 0.12f } } );
    h.m_ponds = { { { 0, 140 }, { 38, 34 }, 0, 0.06f, 1.8f, 0.5f } };
    addBunker( h, -9, 150, 4, 3, -20 );
    level( h, 1.2f );
    conifers( h, 60, 60 );
    addTrees( h, 0, 192, 22, 18, 0.85f, 22 );
    addTrees( h, -46, 60, 12, 8, 0.9f, 20 );
    addTrees( h, 46, 40, 12, 8, 0.9f, 20 );
    addDecor( h, 24, 112, "ducks" );
    addDecor( h, -30, 120, "pond_bank", 270 );
    h.m_wind = { 90, 2.5f, 0.25f };
    return h;
}

/** @return hole 3: a left dogleg round a bay; the brave cut over the water */
HoleSpecS birkenbucht()
{
    HoleSpecS h = startHole( "Birkenbucht", "Birch Bay", 4, 321,
                             { { 0, 0, 0, 9.0f }, { 0, 40, 0, 9.0f }, { 0, 80, 32, 8.8f }, { 2, 170, 32, 8.5f },
                               { 26, 250, 30, 8.4f }, { 60, 300, 28, 8.4f }, { 92, 325, 0, 8.4f } } );
    shapeGreen( h, 12, 13, 50, 0.16f, 60, { 2, 0 }, { -0.008f, -0.008f }, { { { -4, 4 }, 7, 0.16f } } );
    addPond( h, 56, 196, 26, 38, -20 );
    flankBunker( h, -9, -14, 5, 3.4f );
    flankBunker( h, 12, 8, 5, 3 );
    level( h, 0.8f );
    conifers( h, 40, 40, 28, 2, 5 );
    addTrees( h, 100, 270, 12, 8, 0.9f, 20 );
    addTrees( h, 104, 196, 20, 14, 0.8f, 21 );
    addTrees( h, 34, 110, 9, 6, 0.0f, 17 );
    addDecor( h, 52, 160, "heron", 200 );
    addDecor( h, 41, 200, "pond_bank", 90 );
    h.m_wind = { 250, 3.0f, 0.3f };
    return h;
}

/** @return hole 4: a par 5 between two lakes that pinch the fairway in the middle */
HoleSpecS engpass()
{
    HoleSpecS h = startHole( "Seenenge", "Lake Narrows", 5, 331,
                             { { 0, 0, 0, 9.0f }, { 0, 40, 0, 9.0f }, { 0, 80, 34, 9.0f }, { 4, 180, 34, 8.6f },
                               { 0, 270, 30, 8.4f }, { -4, 380, 34, 8.4f }, { 0, 475, 26, 8.6f }, { 0, 535, 0, 8.8f } } );
    shapeGreen( h, 13, 12, 0, 0.1f, 120, { 0, 2 }, { 0.006f, -0.010f }, { { { 5, -3 }, 7, 0.14f } } );
    addPond( h, 48, 250, 18, 40, 5 );
    addPond( h, -50, 300, 18, 38, -5 );
    addBunker( h, 24, 400, 4.5f, 9, 5 );
    flankBunker( h, -10, -14, 5, 3.4f );
    flankBunker( h, -10, 14, 5, 3.4f );
    level( h, 0.8f );
    conifers( h, 44, 44, 28, 3, 5, 3, 5 );
    addTrees( h, 86, 250, 16, 12, 0.9f, 22 );
    addTrees( h, -90, 300, 16, 12, 0.9f, 22 );
    addDecor( h, 38, 290, "ducks" );
    addDecor( h, -40, 236, "pond_bank", 270 );
    addDecor( h, -40, 304, "pond_bank", 270 );
    h.m_wind = { 200, 3.5f, 0.35f };
    return h;
}

/** @return hole 5: a long par 4 along a lake on the right */
HoleSpecS steinufer()
{
    HoleSpecS h = startHole( "Steinufer", "Stony Shore", 4, 341,
                             { { 0, 0, 0, 9.0f }, { 0, 40, 0, 9.0f }, { 0, 80, 32, 9.0f }, { 6, 180, 34, 8.8f },
                               { 4, 280, 32, 8.5f }, { -6, 350, 28, 8.4f }, { -14, 400, 0, 8.4f } } );
    shapeGreen( h, 12, 13, -10, 0.14f, 100, { 2, 2 }, { 0.010f, -0.010f }, { { { -5, 2 }, 7, 0.16f } } );
    addPond( h, -48, 250, 20, 120, -3 );
    addBunker( h, 24, 220, 4.5f, 9, 5 );
    addBunker( h, 12, 392, 5, 3.5f, 20 );
    level( h );
    conifers( h, 42, 62, 28, -1, -1, 2, 5 );
    addTrees( h, -94, 250, 20, 16, 0.9f, 22 );
    addTrees( h, -40, 140, 5, 3, 0.7f, 15 );
    addDecor( h, -34, 232, "pond_bank", 270 );
    addDecor( h, -36, 160, "pond_bank", 270 );
    addDecor( h, -44, 320, "heron", 270 );
    h.m_wind = { 280, 3.5f, 0.35f };
    return h;
}

/** @return hole 6: a par 3 over a bay to a green on a promontory */
HoleSpecS seeblick()
{
    HoleSpecS h = startHole( "Seeblick", "Lake View", 3, 351,
                             { { 0, 0, 0, 12.0f }, { 0, 60, 0, 10.0f }, { 0, 140, 14, 8.6f }, { 0, 170, 0, 8.6f } }, 56.0f );
    h.m_tees[0].m_raise = 0.8f;
    shapeGreen( h, 13, 12, 5, 0.14f, 150, { 1, 1 }, { 0.006f, -0.012f }, { { { -5, 3 }, 7, 0.16f }, { { 5, -4 }, 6, -0.10f } } );
    addPond( h, 30, 100, 36, 28, 20 );
    addPond( h, -18, 90, 24, 18, -20 );
    addBunker( h, -14, 172, 5, 3.4f, -20 );
    addBunker( h, 14, 184, 5, 3.2f, 20 );
    level( h, 1.6f );
    conifers( h, 40, 40, 28, 1, 3, 1, 3 );
    addTrees( h, 0, 205, 24, 18, 0.85f, 22 );
    addTrees( h, 38, 178, 8, 5, 0.7f, 18 );
    addTrees( h, -36, 170, 8, 5, 0.7f, 18 );
    addDecor( h, 26, 150, "bench", 250 );
    h.m_wind = { 60, 3.0f, 0.3f };
    return h;
}

/** @return hole 7: a corridor between tall firs, no water, a sloping green */
HoleSpecS tannenkorridor()
{
    HoleSpecS h = startHole( "Tannenkorridor", "Fir Corridor", 4, 361,
                             { { 0, 0, 0, 9.0f }, { 0, 40, 0, 9.0f }, { 0, 85, 28, 9.2f }, { -4, 190, 28, 9.8f },
                               { -2, 290, 26, 10.2f }, { 4, 370, 24, 10.4f }, { 4, 410, 0, 10.5f } }, 46.0f );
    shapeGreen( h, 11, 13, 5, 0.14f, 20, { -1, 2 }, { 0.010f, -0.010f }, { { { 4, 3 }, 7, 0.14f } } );
    addBunker( h, -14, 400, 5, 3.5f, -15 );
    addBunker( h, 18, 404, 4.5f, 3.2f, 20 );
    addBunker( h, -22, 250, 4, 8, -5 );
    conifers( h, 30, 30, 34, 3, 4 );
    addTrees( h, 40, 240, 3, 2, 1.0f, 27 );
    addTrees( h, 4, 440, 18, 18, 0.9f, 23 );
    addHill( h, 0, 150, 36, -1.2f );
    addHill( h, 6, 330, 30, 1.2f );
    addDecor( h, -26, 300, "birdhouse", 90 );
    addDecor( h, 18, 220, "squirrels" );
    h.m_wind = { 150, 2.5f, 0.25f };
    return h;
}

/** @return hole 8: a par 5 with a brook and a footbridge, a lake guarding the green's right */
HoleSpecS muehlbach()
{
    HoleSpecS h = startHole( "Mühlbach", "Millstream", 5, 371,
                             { { 0, 0, 0, 9.0f }, { 0, 40, 0, 9.0f }, { 0, 80, 34, 9.0f }, { 8, 190, 36, 8.6f },
                               { 4, 300, 34, 8.2f }, { -6, 400, 30, 8.0f }, { -4, 470, 24, 8.0f }, { 0, 520, 0, 8.2f } } );
    shapeGreen( h, 13, 12, 0, 0.12f, 70, { 2, 1 }, { 0.008f, -0.010f }, { { { -5, 4 }, 7, 0.16f } } );
    h.m_streams = { { { { 60, 250 }, { 30, 262 }, { 0, 272 }, { -30, 278 }, { -70, 290 } }, 5.0f, 0.9f } };
    addPond( h, -48, 490, 18, 14, -10 );
    addBunker( h, 26, 340, 4.5f, 9, 5 );
    flankBunker( h, -10, 14, 5, 3.4f );
    flankBunker( h, 12, -10, 5, 3 );
    level( h );
    conifers( h, 44, 44, 28, 3, 5, 6, 7 );
    addTrees( h, -92, 490, 18, 12, 0.9f, 22 );
    addTrees( h, 0, 556, 20, 14, 0.85f, 22 );
    h.m_path = { { 20, 240 }, { 18, 270 }, { 14, 300 } };
    addDecor( h, 8, 272, "bridge", 90 );
    addDecor( h, 40, 276, "heron", 90 );
    h.m_wind = { 120, 3.5f, 0.35f };
    return h;
}

/** @return hole 9: the finish, a par 4 whose green sits behind a lake with a safe way round on the left */
HoleSpecS morgenrot()
{
    HoleSpecS h = startHole( "Morgenrot", "Dawn Glow", 4, 381,
                             { { 0, 0, 0, 9.0f }, { 0, 40, 0, 9.0f }, { 0, 80, 32, 9.0f }, { 0, 180, 34, 8.6f },
                               { 8, 270, 30, 8.4f }, { 24, 330, 24, 8.2f }, { 22, 390, 0, 8.4f } } );
    shapeGreen( h, 13, 12, -5, 0.14f, 140, { 1, 2 }, { -0.006f, -0.012f }, { { { 4, 3 }, 7, 0.16f } } );
    addPond( h, -10, 352, 26, 14, 10 );
    flankBunker( h, -8, 15, 5, 3.4f );
    flankBunker( h, 12, -12, 5, 3 );
    addBunker( h, 22, 240, 4.5f, 9, 5 );
    level( h, 0.8f );
    conifers( h, 44, 44, 28, -1, -1, 4, 6 );
    addTrees( h, -64, 352, 16, 12, 0.9f, 22 );
    addTrees( h, 24, 428, 18, 14, 0.85f, 22 );
    addDecor( h, -24, 330, "ducks" );
    addDecor( h, -34, 366, "pond_bank", 270 );
    addDecor( h, 40, 398, "bench", 180 );
    h.m_wind = { 20, 3.0f, 0.3f };
    return h;
}

/** @return hole 10, the master hole: a cape hole; the lake lies in the bend, cut off as much as you dare */
HoleSpecS uferschneide()
{
    HoleSpecS h = startHole( "Silberkap", "Silver Cape", 4, 391,
                             { { 0, 0, 0, 10.4f }, { 10, 40, 0, 9.8f }, { 22, 90, 30, 9.0f }, { 26, 150, 36, 8.6f }, { 14, 212, 36, 8.4f },
                               { -22, 262, 32, 8.3f }, { -70, 300, 28, 8.2f }, { -106, 322, 0, 8.4f } }, 66.0f );
    h.m_altFairways = { { { { 0, 0 }, 0, 0 }, { { -7, 120 }, 0, 0 }, { { -14, 232 }, 26, 0 }, { { -22, 262 }, 30, 0 } } };
    shapeGreen( h, 13, 13, -60, 0.15f, 80, { -2, 1 }, { 0.008f, -0.010f }, { { { 3, 3 }, 7, 0.15f } } );
    addPond( h, -58, 150, 62, 82, 0, 2.0f );
    addBunker( h, 22, 246, 4.5f, 8, 30 );
    flankBunker( h, -9, 15, 5, 3.4f );
    flankBunker( h, 8, -14, 4.5f, 3 );
    level( h, 1.0f );
    conifers( h, 42, 42, 28, -1, -1, 0, 6 );
    addTrees( h, 25, 12, 5, 3, 0.9f, 20 );
    addTrees( h, -150, 214, 20, 14, 0.9f, 22 );
    addTrees( h, -136, 344, 16, 12, 0.8f, 21 );
    addDecor( h, 10, 128, "pond_bank", 270 );
    addDecor( h, -40, 210, "ducks" );
    h.m_wind = { 80, 2.5f, 0.3f };
    makeMaster( h, { { 25, 172 } }, { { -14, 238 } }, { -2, 196 }, { -90, 196 },
                "Links am Ufer entlang, oder den See abkürzen: je mehr, desto kürzer wird der nächste Schlag.",
                "Left along the shore, or cut across the lake: the more you dare, the shorter the next stroke." );
    setMark( h, "boathouse", -52, 150, 60, 12 );
    return h;
}

/** @return hole 11: a par 3 to a green on a spit of land, water on three sides */
HoleSpecS landzunge()
{
    HoleSpecS h = startHole( "Landzunge", "The Spit", 3, 401,
                             { { 0, 0, 0, 9.0f }, { 0, 60, 0, 8.6f }, { 0, 110, 12, 8.4f }, { 0, 150, 0, 8.4f } }, 60.0f );
    h.m_tees[0].m_raise = 0.7f;
    shapeGreen( h, 11, 15, 0, 0.14f, 100, { 0, 2 }, { 0.006f, -0.010f }, { { { 3, -4 }, 7, 0.14f } } );
    addPond( h, 38, 130, 24, 50, 0 );
    addPond( h, -38, 130, 24, 50, 0 );
    addPond( h, 0, 78, 30, 20, 0 );
    addBunker( h, 0, 172, 6, 3, 0 );
    level( h, 1.4f );
    conifers( h, 56, 56, 28, 1, 3, 1, 3 );
    addTrees( h, 90, 130, 18, 12, 0.9f, 22 );
    addTrees( h, -90, 130, 18, 12, 0.9f, 22 );
    addTrees( h, 0, 190, 20, 16, 0.85f, 22 );
    addDecor( h, 22, 40, "bench", 90 );
    addDecor( h, 40, 100, "ducks" );
    h.m_wind = { 270, 3.0f, 0.3f };
    return h;
}

/** @return hole 12: a par 5 with a long carry over a bay, and a way round on the left */
HoleSpecS weiteBucht()
{
    HoleSpecS h = startHole( "Weite Bucht", "Broad Bay", 5, 411,
                             { { 0, 0, 0, 8.5f }, { 0, 40, 0, 8.5f }, { 0, 90, 34, 8.4f }, { 5, 190, 34, 8.2f },
                               { 38, 280, 28, 8.0f }, { 44, 360, 28, 8.0f }, { 14, 450, 28, 8.2f }, { 4, 510, 0, 8.4f } }, 64.0f );
    shapeGreen( h, 13, 12, 5, 0.12f, 30, { 0, 1 }, { 0.006f, -0.010f }, { { { -4, 3 }, 7, 0.15f } } );
    addPond( h, -30, 340, 52, 44, 10 );
    addBunker( h, 20, 230, 4.5f, 8, -10 );
    addBunker( h, 62, 370, 4, 7, 5 );
    flankBunker( h, -9, 14, 5, 3.4f );
    flankBunker( h, 8, -13, 5, 3 );
    level( h, 0.8f );
    conifers( h, 44, 44, 28, -1, -1, 3, 6 );
    addTrees( h, -94, 340, 20, 16, 0.9f, 22 );
    addTrees( h, 4, 540, 18, 14, 0.85f, 22 );
    addDecor( h, 10, 300, "heron", 270 );
    addDecor( h, -20, 290, "pond_bank", 180 );
    h.m_wind = { 300, 3.5f, 0.35f };
    return h;
}

/** @return hole 13: a narrow par 4 through the firs, the needle's eye */
HoleSpecS nadelpforte()
{
    HoleSpecS h = startHole( "Nadelpforte", "Needle Gate", 4, 421,
                             { { 0, 0, 0, 9.0f }, { 0, 40, 0, 9.0f }, { 0, 85, 22, 9.2f }, { 6, 180, 22, 9.6f },
                               { 20, 260, 22, 10.0f }, { 22, 330, 20, 10.2f }, { 18, 372, 0, 10.4f } }, 38.0f );
    shapeGreen( h, 11, 12, 10, 0.14f, 70, { 1, 0 }, { 0.010f, -0.008f }, { { { -3, -3 }, 6, 0.14f } } );
    addBunker( h, 30, 250, 4, 7, 10 );
    flankBunker( h, -8, 14, 4.5f, 3.2f );
    flankBunker( h, 8, -12, 4.5f, 3 );
    conifers( h, 26, 26, 36, 4, 5 );
    addTrees( h, 30, 295, 3, 2, 1.0f, 27 );
    addTrees( h, 18, 396, 16, 14, 0.9f, 23 );
    addHill( h, 14, 120, 30, -1.0f );
    addDecor( h, 14, 200, "squirrels" );
    h.m_wind = { 200, 2.5f, 0.2f };
    return h;
}

/** @return hole 14: from a high tee down to a fairway pinched by two lakes */
HoleSpecS hochsitz()
{
    HoleSpecS h = startHole( "Hochsitz", "High Seat", 4, 431,
                             { { 0, 0, 0, 22.0f }, { 0, 35, 0, 20.0f }, { 0, 90, 34, 14.0f }, { 2, 190, 32, 9.0f },
                               { 0, 270, 30, 8.0f }, { -4, 340, 26, 7.8f }, { -4, 375, 0, 7.8f } } );
    h.m_tees[0].m_raise = 0.6f;
    shapeGreen( h, 12, 12, 0, 0.12f, 60, { 0, 2 }, { 0.004f, 0.004f }, { { { 4, -2 }, 6, 0.14f } } );
    addPond( h, 48, 215, 22, 38, 8 );
    addPond( h, -46, 275, 22, 38, -8 );
    addBunker( h, -22, 150, 4.5f, 8, -5 );
    flankBunker( h, -8, 14, 5, 3.4f );
    flankBunker( h, 6, -13, 4.5f, 3 );
    level( h );
    conifers( h, 44, 44, 28, 2, 5, 3, 5 );
    addTrees( h, 88, 215, 16, 12, 0.9f, 22 );
    addTrees( h, -90, 275, 16, 12, 0.9f, 22 );
    addTrees( h, -4, 400, 18, 14, 0.85f, 22 );
    addHill( h, 0, -30, 34, 4.0f );
    addDecor( h, 30, 220, "pond_bank", 90 );
    addDecor( h, 14, 10, "bench", 270 );
    h.m_wind = { 150, 3.5f, 0.35f };
    return h;
}

/** @return hole 15: a long par 3 over a reed bed */
HoleSpecS schilfguertel()
{
    HoleSpecS h = startHole( "Schilfgürtel", "Reed Belt", 3, 441,
                             { { 0, 0, 0, 8.4f }, { 0, 60, 0, 8.0f }, { 0, 120, 20, 7.8f }, { 0, 175, 0, 7.8f } }, 56.0f );
    shapeGreen( h, 10, 17, -12, 0.15f, 120, { 1, -2 }, { 0.008f, -0.008f }, { { { -3, 4 }, 7, 0.14f } } );
    addPond( h, 14, 100, 32, 20, 10 );
    addPond( h, -34, 150, 14, 26, 0 );
    addBunker( h, 15, 172, 4.5f, 6, -10 );
    addBunker( h, -2, 198, 6, 3, 0 );
    level( h, 0.8f );
    conifers( h, 44, 44, 28, 1, 3, 1, 3 );
    addTrees( h, 66, 100, 14, 10, 0.9f, 21 );
    addTrees( h, -68, 150, 14, 10, 0.9f, 21 );
    addTrees( h, -2, 220, 20, 16, 0.85f, 22 );
    addDecor( h, 38, 120, "heron", 90 );
    h.m_wind = { 110, 3.5f, 0.35f };
    return h;
}

/** @return hole 16: a par 5 with a brook, a footbridge and a bend to the left */
HoleSpecS fischerpfad()
{
    HoleSpecS h = startHole( "Fischerpfad", "Angler's Path", 5, 451,
                             { { 0, 0, 0, 8.0f }, { 0, 40, 0, 8.0f }, { 0, 85, 34, 8.2f }, { 6, 180, 34, 8.6f },
                               { 20, 280, 32, 9.0f }, { 20, 380, 30, 9.0f }, { -14, 450, 26, 8.6f }, { -50, 485, 0, 8.4f } } );
    shapeGreen( h, 12, 13, -40, 0.15f, 20, { -2, 1 }, { -0.008f, -0.010f }, { { { 4, 2 }, 7, 0.15f } } );
    h.m_streams = { { { { 70, 335 }, { 40, 340 }, { 10, 348 }, { -30, 352 }, { -75, 362 } }, 5.0f, 0.9f } };
    addPond( h, -34, 456, 16, 12, 10 );
    addBunker( h, 40, 230, 4.5f, 8, 5 );
    addBunker( h, 6, 410, 4.5f, 8, -10 );
    flankBunker( h, -8, -14, 5, 3.4f );
    level( h );
    conifers( h, 44, 44, 28, -1, -1, 6, 7 );
    addTrees( h, -80, 456, 16, 12, 0.9f, 22 );
    addTrees( h, -62, 525, 18, 14, 0.85f, 22 );
    h.m_path = { { 38, 322 }, { 36, 345 }, { 32, 370 } };
    addDecor( h, 24, 344, "bridge", 90 );
    addDecor( h, 60, 330, "heron", 90 );
    h.m_wind = { 250, 3.0f, 0.3f };
    return h;
}

/** @return hole 17: a short par 3 straight across a lake */
HoleSpecS silberspiegel()
{
    HoleSpecS h = startHole( "Silberspiegel", "Silver Mirror", 3, 461,
                             { { 0, 0, 0, 8.0f }, { 0, 50, 0, 8.0f }, { 0, 110, 0, 8.0f }, { 0, 140, 0, 8.0f } }, 56.0f );
    shapeGreen( h, 14, 11, 0, 0.14f, 150, { 0, 1 }, { 0.004f, -0.012f }, { { { 4, 2 }, 6, 0.12f }, { { -5, -3 }, 6, -0.10f } } );
    addPond( h, 0, 78, 44, 46, 0 );
    addBunker( h, -14, 150, 5, 3.2f, -20 );
    addBunker( h, 14, 152, 5, 3.2f, 20 );
    level( h, 1.0f );
    conifers( h, 44, 44, 28, 1, 3, 1, 3 );
    addTrees( h, 0, 176, 24, 18, 0.85f, 22 );
    addTrees( h, 66, 80, 14, 10, 0.9f, 21 );
    addTrees( h, -66, 80, 14, 10, 0.9f, 21 );
    addDecor( h, -26, 40, "bench", 90 );
    addDecor( h, 30, 80, "ducks" );
    h.m_wind = { 330, 2.5f, 0.25f };
    return h;
}

/** @return hole 18: the finish along the lake shore, the green on the water's edge */
HoleSpecS silberufer()
{
    HoleSpecS h = startHole( "Silberufer", "Silver Shore", 4, 471,
                             { { 0, 0, 0, 8.0f }, { 0, 40, 0, 8.0f }, { 0, 85, 32, 8.0f }, { -4, 180, 34, 8.2f },
                               { 2, 270, 32, 8.4f }, { 10, 340, 28, 8.4f }, { 12, 390, 0, 8.4f } }, 62.0f );
    shapeGreen( h, 12, 13, 8, 0.15f, 110, { 2, 1 }, { 0.010f, -0.008f }, { { { -4, 3 }, 7, 0.15f } } );
    addPond( h, 58, 262, 30, 104, -4 );
    addBunker( h, -26, 228, 4.5f, 9, -5 );
    flankBunker( h, -6, -15, 5, 3.4f );
    flankBunker( h, 10, 14, 5, 3 );
    level( h );
    conifers( h, 44, 44, 28, 2, 6 );
    addTrees( h, 104, 262, 20, 16, 0.9f, 22 );
    addTrees( h, 20, 430, 18, 14, 0.85f, 22 );
    addDecor( h, 36, 200, "ducks" );
    addDecor( h, 30, 330, "pond_bank", 90 );
    addDecor( h, -12, 408, "bench", 180 );
    h.m_wind = { 70, 3.0f, 0.3f };
    return h;
}

/** @return the course */
CourseSpecS silbersee()
{
    CourseSpecS c;
    c.m_id = "silbersee";
    c.m_nameDe = "Silbersee";
    c.m_nameEn = "Silbersee";
    c.m_blurbDe = "Seen im Nadelwald, viel Wasser, ein Inselgrün und Morgennebel";
    c.m_blurbEn = "Lakes in a conifer forest, much water, an island green and morning mist";
    c.m_mood = MoodE::MORNING;
    c.m_look.m_theme = ThemeE::LAKES;
    c.m_look.m_grassTint = { 232, 244, 238, 255 };
    c.m_look.m_foliageTint = { 214, 238, 232, 255 };
    c.m_look.m_skyTint = { 226, 238, 250, 255 };
    c.m_look.m_waterTint = { 215, 235, 245, 255 };
    c.m_look.m_conifers = 0.85f;
    c.m_look.m_mist = 0.6f;
    c.m_order = 1;
    c.m_holes = { nebelsteg(), inselgruen(), birkenbucht(), engpass(), steinufer(), seeblick(), tannenkorridor(), muehlbach(), morgenrot(),
                 uferschneide(), landzunge(), weiteBucht(), nadelpforte(), hochsitz(), schilfguertel(), fischerpfad(), silberspiegel(),
                 silberufer() };
    return c;
}

const CourseRegistrarS g_silbersee( &silbersee );   ///< registers the course

}   // namespace

}   // namespace evergreen
