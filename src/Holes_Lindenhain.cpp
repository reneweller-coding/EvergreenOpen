/**
 * @file Holes_Lindenhain.cpp
 * @brief Lindenhain: a parkland course of old lime trees, meadows, ponds and a brook (the first course).
 *
 * Hole coordinates as in Course.h: +z from the tee towards the green, +x is the player's left.
 *
 * To add holes, append to m_holes below; to add a course, copy this file, change the id, the order and the holes,
 * and register it with its own CourseRegistrarS.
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
 * @brief A forest edge like forestAlong() but ragged: every stretch of the line has its own distance, so the wood has bays and
 *        headlands instead of a ruler-straight edge. Stretches from waypoint g0 to g1 are left open (a view, a pond).
 */
void edgeAlong( HoleSpecS &h, float side, float offset, size_t from, size_t to, float depth = 30.0f, float conifers = 0.3f,
                float height = 17.0f, int g0 = -1, int g1 = -1 )
{
    static const float wob[7] = { 0.0f, 11.0f, 3.0f, 17.0f, 7.0f, 13.0f, 1.0f };
    to = std::min( to, h.m_fairway.size() - 1 );
    const int phase = static_cast<int>( offset ) + ( side > 0.0f ? 0 : 3 );
    for ( size_t s = from; s < to; ++s )
    {
        if ( static_cast<int>( s ) >= g0 && static_cast<int>( s ) < g1 ) continue;
        forestAlong( h, side, offset - 4.0f + wob[( s * 3 + static_cast<size_t>( phase ) ) % 7], s, s + 1, depth, conifers, height, 6.5f );
    }
}

/** @return hole 1: a short par 3 from a raised tee over a pond to a green guarded by three bunkers */
HoleSpecS lindenteich()
{
    HoleSpecS h;
    h.m_nameDe = "Lindenteich";
    h.m_nameEn = "Linden Pond";
    h.m_par = 3;
    h.m_seed = 11;
    h.m_tees = { { { 0.0f, 0.0f }, 1.4f, { 7.0f, 9.0f } } };
    h.m_fairway = { { { 0, 0 }, 0, 5.0f },        { { 1, 60 }, 0, 3.4f },      { { 3, 112 }, 0, 2.2f },
                    { { 4, 124 }, 20, 1.7f },     { { 5, 140 }, 22, 1.5f },    { { 5, 150 }, 0, 1.5f } };
    h.m_green.m_centre = { 5, 150 };
    h.m_green.m_radii = { 13, 11 };
    h.m_green.m_angle = 10;
    h.m_green.m_lobe = 0.12f;
    h.m_green.m_lobePhase = 40;
    h.m_green.m_pin = { 2, 153 };
    h.m_green.m_tilt = { 0.006f, -0.011f };
    h.m_green.m_bumps = { { { 10, 146 }, 9, 0.22f }, { { -3, 157 }, 7, -0.14f } };
    h.m_green.m_stripeAngle = 10;
    h.m_ponds = { { { 2, 80 }, { 30, 33 }, 15, 0.15f, 1.6f } };
    h.m_bunkers = { { { 19, 142 }, { 6, 3.6f }, 35, 0.15f, 0.7f },
                    { { -10, 164 }, { 7, 3.5f }, -25, 0.12f, 0.7f },
                    { { -12, 140 }, { 3.8f, 3.0f }, 0, 0.1f, 0.6f } };
    h.m_treeGroups = { { { 6, 195 }, 24, 18, 0.15f, 16 },
                       { { 40, 105 }, 14, 7, 0.1f, 15 },
                       { { -38, 60 }, 16, 9, 0.5f, 15 },
                       { { 34, 10 }, 10, 5, 0.2f, 13 } };
    h.m_forests = { { { { 50, -20 }, { 44, 30 }, { 58, 70 }, { 66, 100 }, { 52, 140 }, { 60, 175 }, { 50, 205 } }, 30, 1, 6.5f, 0.25f, 17 },
                    { { { -48, -20 }, { -42, 40 }, { -54, 90 }, { -44, 140 }, { -56, 180 }, { -46, 205 } }, 30, -1, 6.5f, 0.35f, 17 } };
    h.m_hills = { { { -32, 118 }, 40, 2.5f }, { { 30, 28 }, 30, 1.8f }, { { 25, 175 }, 30, 2.0f } };
    h.m_path = { { -9, 6 }, { -24, 50 }, { -28, 110 }, { -22, 150 }, { -20, 190 } };
    h.m_decor = { { { -9, -6 }, "bench", 20 }, { { -20, 72 }, "pond_bank", 90 }, { { 24, 82 }, "ducks", 0 }, { { 24, 160 }, "birdhouse", 200 },
                { { -29, 92 }, "pond_bank", 90 } };
    h.m_wind = { 70, 2.5f, 0.3f };
    h.m_bounds = 55;
    h.m_banks = 0.04f;
    return h;
}

/** @return hole 2: a par 4 dogleg to the right, between two forests; a group of tall trees guards the corner */
HoleSpecS waldknick()
{
    HoleSpecS h;
    h.m_nameDe = "Waldknick";
    h.m_nameEn = "Forest Bend";
    h.m_par = 4;
    h.m_seed = 23;
    h.m_tees = { { { 0.0f, 0.0f }, 0.4f, { 7.0f, 10.0f } } };
    h.m_fairway = { { { 0, 0 }, 0, 2.0f },          { { 0, 40 }, 0, 2.2f },         { { 0, 62 }, 26, 2.5f },
                    { { -2, 150 }, 30, 3.4f },      { { -6, 195 }, 32, 3.8f },      { { -30, 250 }, 28, 4.3f },
                    { { -70, 288 }, 26, 4.8f },     { { -98, 309 }, 22, 5.0f },     { { -112, 322 }, 0, 5.1f } };
    h.m_green.m_centre = { -112, 322 };
    h.m_green.m_radii = { 12, 14 };
    h.m_green.m_angle = -50;
    h.m_green.m_lobe = 0.18f;
    h.m_green.m_lobePhase = 70;
    h.m_green.m_pin = { -115, 326 };
    h.m_green.m_tilt = { 0.010f, -0.008f };
    h.m_green.m_bumps = { { { -106, 316 }, 8, 0.25f }, { { -118, 330 }, 6, 0.12f } };
    h.m_green.m_stripeAngle = -50;
    h.m_bunkers = { { { 15, 224 }, { 5, 9 }, 20, 0.18f, 0.8f },
                    { { -98, 333 }, { 4, 6.5f }, -50, 0.15f, 0.7f },
                    { { -122, 307 }, { 6, 3.8f }, -40, 0.15f, 0.7f },
                    { { -128, 335 }, { 5, 3.5f }, -50, 0.1f, 0.7f } };
    h.m_treeGroups = { { { -36, 206 }, 13, 11, 0.5f, 20 }, { { 30, 60 }, 10, 5, 0.3f, 14 },
                       { { -138, 322 }, 18, 12, 0.3f, 18 }, { { -118, 350 }, 14, 8, 0.2f, 20 } };
    h.m_forests = { { { { 42, -20 }, { 36, 50 }, { 50, 100 }, { 40, 150 }, { 52, 190 }, { 38, 235 }, { 16, 290 }, { -40, 350 }, { -110, 372 } }, 34, 1, 6.0f, 0.4f, 18 },
                    { { { -38, -20 }, { -34, 60 }, { -46, 140 }, { -58, 205 }, { -105, 262 }, { -150, 290 } }, 34, -1, 6.0f, 0.4f, 18 } };
    h.m_hills = { { { 30, 120 }, 40, 3.0f }, { { -85, 160 }, 50, 2.5f }, { { -150, 330 }, 35, 2.5f } };
    h.m_path = { { -10, 6 }, { -20, 80 }, { -24, 160 }, { -46, 235 }, { -84, 268 }, { -128, 296 } };
    h.m_decor = { { { 9, -6 }, "bench", -20 }, { { 26, 140 }, "squirrels", 0 }, { { -95, 345 }, "picnic", 140 } };
    h.m_wind = { 200, 3.5f, 0.35f };
    h.m_bounds = 52;
    h.m_banks = 0.06f;
    return h;
}

/** @return hole 3: a par 5 down into a meadow valley, a brook along the left that crosses in front of the green */
HoleSpecS bachlauf()
{
    HoleSpecS h;
    h.m_nameDe = "Bachlauf";
    h.m_nameEn = "Brookside";
    h.m_par = 5;
    h.m_seed = 37;
    h.m_tees = { { { 0.0f, 0.0f }, 0.5f, { 7.0f, 10.0f } } };
    h.m_fairway = { { { 0, 0 }, 0, 6.0f },        { { 0, 40 }, 0, 5.6f },       { { 2, 75 }, 30, 5.0f },
                    { { 8, 160 }, 34, 3.6f },     { { 2, 250 }, 32, 2.2f },     { { -10, 318 }, 28, 1.4f },
                    { { -11, 352 }, 0, 1.0f },    { { -8, 385 }, 26, 1.5f },    { { -3, 425 }, 22, 2.0f },
                    { { 0, 455 }, 0, 2.4f } };
    h.m_green.m_centre = { 0, 455 };
    h.m_green.m_radii = { 11, 14 };
    h.m_green.m_angle = 5;
    h.m_green.m_lobe = 0.2f;
    h.m_green.m_lobePhase = 0;
    h.m_green.m_pin = { 3, 461 };
    h.m_green.m_tilt = { -0.008f, -0.012f };
    h.m_green.m_bumps = { { { -4, 450 }, 8, 0.2f }, { { 5, 463 }, 6, -0.12f } };
    h.m_green.m_stripeAngle = 5;
    h.m_streams = { { { { 46, -40 }, { 36, 60 }, { 33, 150 }, { 35, 240 }, { 26, 300 }, { 6, 342 }, { -24, 362 }, { -70, 372 } }, 6.0f, 0.9f } };
    h.m_bunkers = { { { -16, 232 }, { 5, 10 }, -5, 0.15f, 0.8f },
                    { { 15, 452 }, { 5, 6 }, 10, 0.15f, 0.7f },
                    { { -12, 440 }, { 5, 3.6f }, -20, 0.12f, 0.7f } };
    h.m_treeGroups = { { { 52, 120 }, 18, 9, 0.1f, 16 },
                       { { 50, 255 }, 18, 9, 0.1f, 16 },
                       { { -40, 150 }, 12, 6, 0.4f, 15 },
                       { { 5, 500 }, 25, 16, 0.2f, 16 } };
    h.m_forests = { { { { 75, -30 }, { 70, 70 }, { 80, 160 }, { 72, 240 }, { 78, 300 }, { 52, 380 }, { 46, 430 }, { 34, 520 } }, 30, 1, 6.5f, 0.3f, 18 },
                    { { { -42, -30 }, { -38, 60 }, { -50, 150 }, { -44, 250 }, { -58, 330 }, { -50, 400 }, { -40, 520 } }, 30, -1, 6.5f, 0.35f, 18 } };
    h.m_hills = { { { -36, 180 }, 40, 3.0f }, { { 30, 430 }, 30, 2.0f }, { { 20, 20 }, 30, 1.5f } };
    h.m_path = { { -10, 6 }, { -22, 100 }, { -25, 220 }, { -28, 330 }, { -22, 420 }, { -18, 470 } };
    h.m_decor = { { { -9, -6 }, "bench", 20 }, { { 44, 200 }, "heron", 270 }, { { -4, 352 }, "bridge", 90 }, { { 20, 470 }, "birdhouse", 180 } };
    h.m_wind = { 160, 4.0f, 0.4f };
    h.m_bounds = 60;
    h.m_banks = 0.05f;
    return h;
}

/** @return hole 1: a gentle opener, a wide straight meadow with a few bunkers */
HoleSpecS morgenwiese()
{
    HoleSpecS h = startHole( "Morgenwiese", "Morning Meadow", 4, 101,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 2.9f }, { 0, 72, 36, 2.7f }, { 4, 170, 40, 2.1f },
                               { 4, 260, 38, 1.6f }, { 2, 300, 24, 1.3f }, { 2, 330, 0, 1.2f } } );
    shapeGreen( h, 13, 14, 0, 0.06f, 20, { 2, 3 }, { 0.004f, -0.010f }, { { { 6, -4 }, 8, 0.14f } } );
    addBunker( h, -13, 314, 5, 3.5f, -15 );
    addBunker( h, 16, 322, 4.5f, 3.2f, 20 );
    addTrees( h, -34, 150, 12, 7, 0.1f, 16 );
    addTrees( h, 36, 225, 12, 6, 0.1f, 15 );
    edgeAlong( h, 1, 44, 0, 6, 28, 0.2f );
    edgeAlong( h, -1, 44, 0, 6, 28, 0.2f );
    addHill( h, -30, 90, 30, 1.2f );
    addHill( h, 34, 280, 30, 1.5f );
    addTrees( h, 30, 188, 2, 1, 0.0f, 25 );
    addTrees( h, 2, 372, 14, 12, 0.2f, 19 );
    addPond( h, -40, 248, 10, 7, 20 );
    addBunker( h, 14, 205, 4, 7, 5 );
    pathAlong( h, -17, 0, 6 );
    addDecor( h, -34, 240, "pond_bank", 270 );
    addDecor( h, -44, 258, "ducks" );
    addDecor( h, 40, 120, "squirrels" );
    addDecor( h, 14, 340, "birdhouse", 180 );
    h.m_wind = { 20, 2.0f, 0.2f };
    return h;
}

/** @return hole 5: an uphill par 4, the green on a rise behind bunkers */
HoleSpecS huegelblick()
{
    HoleSpecS h = startHole( "Hügelblick", "Hilltop View", 4, 131,
                             { { 0, 0, 0, 0.5f }, { 0, 35, 0, 1.5f }, { 0, 72, 34, 3.0f }, { -3, 170, 34, 6.0f },
                               { -6, 260, 32, 9.5f }, { -8, 320, 24, 13.0f }, { -8, 358, 0, 14.0f } } );
    shapeGreen( h, 14, 12, -10, 0.14f, 100, { -2, 2 }, { 0.006f, -0.014f },
                { { { 7, 3 }, 8, 0.16f }, { { -6, -5 }, 6, -0.10f } } );
    addBunker( h, -20, 342, 6, 3.6f, -20 );
    addBunker( h, 8, 340, 5.5f, 3.4f, 20 );
    addBunker( h, -8, 376, 7, 3.0f, 0 );
    addTrees( h, 32, 120, 14, 8, 0.2f, 16 );
    addTrees( h, -38, 200, 12, 7, 0.4f, 15 );
    edgeAlong( h, 1, 42, 0, 6, 28, 0.3f );
    edgeAlong( h, -1, 42, 0, 6, 28, 0.3f );
    addHill( h, -8, 410, 34, 3.0f );
    addTrees( h, -8, 396, 16, 14, 0.3f, 19 );
    pathAlong( h, 18, 0, 6 );
    addDecor( h, 24, 340, "bench", 270 );
    addDecor( h, -40, 250, "squirrels" );
    h.m_wind = { 160, 3.0f, 0.3f };
    return h;
}

/** @return hole 6: a left dogleg between old oaks, a dense group guards the inside corner */
HoleSpecS eichenallee()
{
    HoleSpecS h = startHole( "Eichenallee", "Oak Avenue", 4, 149,
                             { { 0, 0, 0, 2.5f }, { 0, 40, 0, 2.6f }, { 0, 75, 30, 2.8f }, { 4, 150, 32, 3.2f },
                               { 18, 225, 30, 3.6f }, { 50, 285, 28, 3.8f }, { 88, 330, 24, 4.0f }, { 112, 350, 0, 4.1f } } );
    shapeGreen( h, 12, 15, 50, 0.16f, 60, { 3, 2 }, { -0.008f, -0.010f }, { { { -4, 5 }, 7, 0.16f }, { { 5, -6 }, 6, -0.12f } } );
    addBunker( h, 94, 346, 6, 3.5f, 45 );
    addBunker( h, 120, 332, 4.5f, 3.2f, 60 );
    addBunker( h, 26, 262, 4.5f, 9, -20 );
    addTrees( h, 62, 318, 16, 14, 0.1f, 20 );
    addTrees( h, -22, 120, 10, 5, 0.2f, 18 );
    addTrees( h, 124, 366, 16, 12, 0.2f, 20 );
    addTrees( h, 36, 190, 2, 1, 0.0f, 25 );
    edgeAlong( h, 1, 40, 0, 7, 30, 0.2f, 20 );
    edgeAlong( h, -1, 38, 0, 7, 30, 0.2f, 20 );
    addHill( h, 20, 120, 30, 1.8f );
    pathAlong( h, -20, 0, 7 );
    addDecor( h, 28, 160, "squirrels" );
    h.m_wind = { 250, 3.0f, 0.3f };
    return h;
}

/** @return hole 7: a short par 3 into a clearing in the forest */
HoleSpecS lichtung()
{
    HoleSpecS h = startHole( "Kleine Lichtung", "Little Clearing", 3, 163,
                             { { 0, 0, 0, 6.0f }, { 0, 40, 0, 5.0f }, { 0, 90, 14, 4.0f }, { 0, 125, 0, 3.5f } }, 42.0f );
    h.m_tees[0].m_raise = 0.8f;
    shapeGreen( h, 12, 11, 0, 0.12f, 140, { -1, 2 }, { 0.010f, -0.010f }, { { { 4, 3 }, 7, 0.14f } } );
    addBunker( h, -13, 118, 4.5f, 3.2f, -20 );
    addBunker( h, 12, 134, 4.5f, 3.2f, 30 );
    addTrees( h, -30, 125, 11, 10, 0.2f, 20 );
    addTrees( h, 32, 128, 11, 10, 0.2f, 20 );
    addTrees( h, 0, 165, 16, 14, 0.2f, 20 );
    edgeAlong( h, 1, 22, 0, 3, 34, 0.25f, 19 );
    edgeAlong( h, -1, 22, 0, 3, 34, 0.25f, 19 );
    addHill( h, 28, 40, 24, 1.0f );
    addDecor( h, -22, 100, "birdhouse", 90 );
    addDecor( h, 20, 108, "picnic", 200 );
    h.m_wind = { 90, 1.5f, 0.2f };
    return h;
}

/** @return hole 8: a wide par 5 through a meadow valley with a small pond left */
HoleSpecS storchenwiese()
{
    HoleSpecS h = startHole( "Storchenwiese", "Stork Meadow", 5, 173,
                             { { 0, 0, 0, 2.0f }, { 0, 40, 0, 2.0f }, { 0, 75, 36, 2.2f }, { 10, 180, 40, 2.0f },
                               { 5, 290, 38, 1.8f }, { -8, 390, 34, 1.9f }, { -10, 450, 24, 2.0f }, { -10, 490, 0, 2.2f } } );
    shapeGreen( h, 13, 12, 8, 0.1f, 200, { 2, -2 }, { -0.006f, -0.012f }, { { { -5, 4 }, 7, 0.18f } } );
    addPond( h, 48, 285, 16, 10, 20 );
    addBunker( h, 30, 228, 4.5f, 9, 5 );
    addBunker( h, -24, 336, 4.5f, 8, -5 );
    addBunker( h, -26, 484, 6, 3.6f, -15 );
    addBunker( h, 8, 482, 5, 3.4f, 20 );
    addTrees( h, 40, 120, 14, 7, 0.1f, 15 );
    addTrees( h, -42, 200, 14, 7, 0.1f, 15 );
    edgeAlong( h, 1, 46, 0, 7, 28, 0.2f, 17.0f, 3, 5 );
    edgeAlong( h, -1, 46, 0, 7, 28, 0.2f );
    addTrees( h, 84, 285, 18, 12, 0.2f, 18 );
    addHill( h, -34, 120, 34, 1.6f );
    addDecor( h, 36, 290, "heron", 90 );
    addDecor( h, 42, 276, "ducks" );
    addDecor( h, 8, 502, "birdhouse", 180 );
    h.m_wind = { 200, 3.5f, 0.35f };
    return h;
}

/** @return hole 9: the way home, a gentle right dogleg, a pond on the green's left */
HoleSpecS heimkehr()
{
    HoleSpecS h = startHole( "Heimkehr", "Homecoming", 4, 187,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 3.0f }, { 0, 75, 30, 3.0f }, { -5, 170, 32, 3.5f },
                               { -25, 265, 30, 4.0f }, { -55, 335, 26, 4.4f }, { -72, 388, 0, 4.6f } } );
    shapeGreen( h, 12, 13, -35, 0.15f, 30, { -3, 1 }, { -0.010f, -0.010f }, { { { 4, 4 }, 7, 0.16f } } );
    addPond( h, -44, 392, 10, 7, -30 );
    addBunker( h, -88, 376, 5, 4, -30 );
    addBunker( h, -66, 360, 4, 3, 0 );
    addBunker( h, 8, 222, 4.5f, 9, 10 );
    addTrees( h, 34, 160, 12, 7, 0.2f, 16 );
    addTrees( h, -48, 230, 12, 7, 0.2f, 16 );
    edgeAlong( h, 1, 42, 0, 6, 30, 0.25f );
    edgeAlong( h, -1, 40, 0, 6, 30, 0.25f );
    addHill( h, 30, 300, 30, 2.0f );
    pathAlong( h, 20, 0, 6 );
    addDecor( h, -34, 378, "pond_bank", 90 );
    addDecor( h, -60, 410, "bench", 180 );
    h.m_wind = { 300, 3.0f, 0.3f };
    return h;
}

/** @return hole 10: from a high tee down into the valley */
HoleSpecS talwaerts()
{
    HoleSpecS h = startHole( "Talwärts", "Down the Valley", 4, 197,
                             { { 0, 0, 0, 18.0f }, { 0, 35, 0, 17.0f }, { 0, 80, 36, 13.0f }, { 3, 170, 36, 6.5f },
                               { 4, 260, 34, 3.5f }, { 2, 330, 28, 3.0f }, { 0, 375, 0, 2.8f } } );
    h.m_tees[0].m_raise = 0.6f;
    shapeGreen( h, 13, 13, 0, 0.1f, 80, { 1, 2 }, { 0.004f, 0.006f }, { { { -6, -3 }, 7, 0.14f } } );
    addBunker( h, -22, 215, 4.5f, 9, -5 );
    addBunker( h, -14, 366, 5, 3.4f, -20 );
    addBunker( h, 15, 364, 5, 3.4f, 25 );
    addTrees( h, 36, 150, 12, 7, 0.1f, 15 );
    addTrees( h, -40, 290, 12, 7, 0.1f, 15 );
    edgeAlong( h, 1, 42, 0, 6, 28, 0.2f );
    edgeAlong( h, -1, 42, 0, 6, 28, 0.2f );
    addHill( h, 0, -35, 34, 3.5f );
    addDecor( h, 40, 100, "squirrels" );
    addDecor( h, 20, 385, "birdhouse", 180 );
    h.m_wind = { 180, 3.5f, 0.3f };
    return h;
}

/**
 * @return hole 11, the master hole: a short par 4 whose green the longest drive reaches, straight over the temple pond; the
 *         fairway goes the long way round the water
 */
HoleSpecS teichhuepfer()
{
    HoleSpecS h = startHole( "Tempelteich", "Temple Pond", 4, 211,
                             { { 0, 0, 0, 13.0f }, { -4, 40, 0, 10.4f }, { -16, 90, 32, 6.4f }, { -28, 150, 56, 4.4f }, { -26, 205, 58, 3.8f },
                               { 6, 224, 28, 3.8f }, { 50, 240, 18, 4.2f }, { 78, 240, 0, 4.6f } }, 56.0f );
    h.m_altFairways = { { { { 0, 0 }, 0, 0 }, { { 39, 118 }, 0, 0 }, { { 72, 220 }, 0, 0 } } };   // the straight way: in bounds, no trees on it
    shapeGreen( h, 13, 11, -18, 0.14f, 60, { 1, 1 }, { -0.008f, -0.010f }, { { { 4, -3 }, 7, 0.14f }, { { -5, 4 }, 6, -0.10f } } );
    h.m_tees[0].m_raise = 1.6f;
    h.m_banks = 0.012f;   // level ground: the ponds lie no higher than the green between them
    addPond( h, 51, 142, 29, 66, -18.3f, 1.8f );
    addPond( h, 57, 206.5f, 39, 14.5f, -9, 1.8f );
    addPond( h, 112, 214, 20, 35, -4, 1.8f );
    addPond( h, 32, 221, 16, 11, 10, 1.8f );
    addHill( h, 114, 214, 32, -2.0f );   // the pond beside the green lies in a hollow
    addBunker( h, 58, 234, 5.0f, 3.4f, 25 );
    addBunker( h, 84, 258, 6.5f, 3.4f, -10 );
    edgeAlong( h, 1, 44, 5, 7, 24, 0.2f, 18.0f );
    edgeAlong( h, -1, 40, 0, 6, 28, 0.25f );
    addTrees( h, 26, 10, 5, 3, 0.0f, 17 );
    addTrees( h, -27, 14, 5, 3, 0.0f, 17 );
    addTrees( h, 112, 150, 10, 7, 0.1f, 18 );
    addTrees( h, 96, 118, 9, 5, 0.1f, 17 );
    addTrees( h, 110, 262, 14, 10, 0.2f, 19 );
    addTrees( h, 16, 252, 14, 14, 0.1f, 18 );
    addTrees( h, -12, 258, 14, 10, 0.1f, 18 );
    addTrees( h, 40, 270, 10, 6, 0.1f, 17 );
    addHill( h, -40, 70, 28, 1.6f );
    addDecor( h, 30, 100, "ducks" );
    addDecor( h, 18, 160, "pond_bank", 90 );
    h.m_wind = { 120, 2.5f, 0.3f };
    makeMaster( h, { { -24, 200 } }, { { 78, 240 } }, { 26, 206 }, { 104, 214 },
                "Meisterloch: außen herum oder gleich über den Teich?",
                "Master hole: round the meadow or straight over the pond?" );
    setMark( h, "temple", 108, 166, 215, 14 );
    addClearing( h, 40, 78, 14 );
    addClearing( h, 60, 108, 13 );
    addClearing( h, 82, 146, 12 );
    return h;
}

/** @return hole 12: a par 3 up to a green on a birch knoll */
HoleSpecS birkenkuppe()
{
    HoleSpecS h = startHole( "Birkenkuppe", "Birch Knoll", 3, 227,
                             { { 0, 0, 0, 3.0f }, { 0, 60, 0, 2.5f }, { 0, 118, 16, 3.0f }, { 0, 170, 0, 4.2f } }, 48.0f );
    shapeGreen( h, 12, 12, 15, 0.14f, 20, { 1, 2 }, { 0.004f, -0.004f }, { { { 4, -2 }, 7, 0.14f }, { { -5, 5 }, 6, -0.10f } } );
    addHill( h, 0, 172, 34, 1.8f );
    addBunker( h, -12, 154, 5, 3.4f, -20 );
    addBunker( h, 14, 156, 5, 3.4f, 20 );
    addBunker( h, 0, 190, 6, 3, 0 );
    addTrees( h, 36, 120, 12, 9, 0.0f, 14 );
    addTrees( h, -38, 150, 12, 9, 0.0f, 14 );
    edgeAlong( h, 1, 36, 0, 3, 28, 0.1f, 15 );
    edgeAlong( h, -1, 36, 0, 3, 28, 0.1f, 15 );
    addDecor( h, 24, 160, "bench", 250 );
    addDecor( h, -26, 80, "birdhouse", 90 );
    h.m_wind = { 60, 3.5f, 0.35f };
    return h;
}

/** @return hole 13: a left dogleg through hazel woods */
HoleSpecS haselknick()
{
    HoleSpecS h = startHole( "Haselknick", "Hazel Bend", 4, 239,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 80, 28, 4.2f }, { -3, 170, 30, 4.6f },
                               { 10, 240, 28, 5.0f }, { 45, 300, 26, 5.4f }, { 85, 335, 24, 5.5f }, { 118, 355, 0, 5.4f } } );
    shapeGreen( h, 12, 12, 55, 0.18f, 130, { 2, -1 }, { -0.012f, -0.008f }, { { { -5, 4 }, 7, 0.18f }, { { 5, 5 }, 6, -0.12f } } );
    addBunker( h, -14, 262, 4, 8, -20 );
    flankBunker( h, -10, -15, 5, 3.4f );
    flankBunker( h, -12, 15, 4.5f, 3.2f );
    flankBunker( h, 16, 2, 6, 3 );
    addTrees( h, 52, 330, 14, 10, 0.1f, 19 );
    edgeAlong( h, 1, 34, 0, 7, 30, 0.1f, 18 );
    edgeAlong( h, -1, 34, 0, 7, 30, 0.1f, 18 );
    addHill( h, 40, 150, 30, 2.2f );
    pathAlong( h, -22, 0, 7 );
    addDecor( h, 20, 120, "squirrels" );
    h.m_wind = { 220, 3.5f, 0.35f };
    return h;
}

/** @return hole 14: along a brook on the right that crosses in front of the green; a footbridge leads over */
HoleSpecS stegAmBach()
{
    HoleSpecS h = startHole( "Steg am Bach", "Footbridge Brook", 4, 251,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 80, 30, 3.6f }, { 5, 180, 32, 3.0f },
                               { 0, 280, 30, 2.4f }, { -2, 340, 26, 1.9f }, { -3, 396, 0, 2.0f } } );
    shapeGreen( h, 12, 13, 0, 0.12f, 50, { 2, 3 }, { 0.006f, -0.010f }, { { { 5, 0 }, 7, 0.15f } } );
    h.m_streams = { { { { -52, -20 }, { -34, 120 }, { -30, 200 }, { -32, 280 }, { -22, 330 }, { 10, 362 }, { 50, 372 }, { 100, 372 } }, 5.5f, 0.9f } };
    addBunker( h, 18, 240, 4.5f, 9, 5 );
    addBunker( h, -16, 390, 5, 3.6f, -20 );
    addBunker( h, 17, 384, 5, 3.4f, 20 );
    addTrees( h, 42, 120, 12, 6, 0.2f, 16 );
    addTrees( h, -48, 320, 10, 5, 0.1f, 16 );
    edgeAlong( h, 1, 42, 0, 6, 28, 0.3f );
    edgeAlong( h, -1, 56, 0, 6, 28, 0.3f );
    h.m_path = { { 14, 6 }, { 20, 100 }, { 22, 200 }, { 22, 300 }, { 28, 350 }, { 30, 368 }, { 30, 400 } };
    addHill( h, 34, 250, 30, 1.6f );
    addDecor( h, 30, 368, "bridge", 90 );
    addDecor( h, -36, 200, "heron", 270 );
    h.m_wind = { 90, 3.0f, 0.3f };
    return h;
}

/** @return hole 15: a long par 3 with a small pond front left and four bunkers */
HoleSpecS langerAtem()
{
    HoleSpecS h = startHole( "Langer Atem", "Long Breath", 3, 263,
                             { { 0, 0, 0, 6.0f }, { 0, 70, 0, 4.5f }, { 0, 150, 18, 3.0f }, { 0, 205, 0, 2.8f } }, 50.0f );
    h.m_tees[0].m_raise = 0.7f;
    shapeGreen( h, 15, 12, 0, 0.12f, 160, { 2, 2 }, { -0.006f, -0.012f }, { { { -6, 2 }, 8, 0.18f }, { { 7, -4 }, 6, -0.12f } } );
    addPond( h, 30, 170, 10, 14, 10 );
    addBunker( h, -18, 196, 6, 4, -20 );
    addBunker( h, 18, 214, 5, 3.4f, 20 );
    addBunker( h, -8, 226, 6, 3, 0 );
    addBunker( h, -26, 160, 4, 6, -10 );
    addTrees( h, -38, 120, 12, 9, 0.2f, 17 );
    addTrees( h, 40, 220, 12, 8, 0.2f, 17 );
    edgeAlong( h, 1, 36, 0, 3, 30, 0.3f, 17.0f, 1, 3 );
    edgeAlong( h, -1, 36, 0, 3, 30, 0.3f );
    addTrees( h, 66, 170, 14, 9, 0.2f, 17 );
    addHill( h, 0, 60, 30, 1.2f );
    addDecor( h, 36, 176, "ducks" );
    h.m_wind = { 20, 3.5f, 0.35f };
    return h;
}

/** @return hole 16: a long par 5 with a split fairway round a wood; the left strip is shorter, the right one safer */
HoleSpecS zweiWege()
{
    HoleSpecS h = startHole( "Zwei Wege", "Two Ways", 5, 271,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 3.0f }, { 0, 80, 30, 3.2f }, { -8, 150, 30, 3.6f },
                               { -34, 210, 24, 4.0f }, { -34, 280, 24, 4.2f }, { -8, 345, 30, 4.4f }, { 0, 410, 30, 4.4f },
                               { 0, 480, 24, 4.2f }, { 0, 530, 0, 4.0f } } );
    h.m_altFairways = { { { { -8, 150 }, 30, 3.6f }, { { 30, 205 }, 24, 3.8f }, { { 30, 280 }, 24, 4.2f }, { { -8, 345 }, 30, 4.4f } } };
    shapeGreen( h, 13, 13, -5, 0.1f, 90, { 1, -2 }, { 0.008f, -0.012f }, { { { -5, 3 }, 7, 0.16f } } );
    addTrees( h, -2, 245, 16, 22, 0.3f, 20 );
    addBunker( h, -1, 200, 3.5f, 8, 0 );
    addBunker( h, -2, 290, 3.5f, 8, 0 );
    addBunker( h, -16, 516, 6, 3.6f, -20 );
    addBunker( h, 16, 522, 5, 3.4f, 20 );
    addBunker( h, 22, 400, 4, 8, 5 );
    edgeAlong( h, 1, 56, 0, 9, 28, 0.3f );
    edgeAlong( h, -1, 56, 0, 9, 28, 0.3f );
    addHill( h, 50, 340, 30, 2.0f );
    addHill( h, -60, 120, 30, 1.6f );
    addDecor( h, -2, 250, "squirrels" );
    addDecor( h, 8, 545, "birdhouse", 180 );
    h.m_bounds = 70.0f;
    h.m_wind = { 150, 3.5f, 0.35f };
    return h;
}

/** @return hole 17: the longest par 4, between tall oaks, with a sloping green */
HoleSpecS eichgrund()
{
    HoleSpecS h = startHole( "Eichgrund", "Oak Hollow", 4, 281,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 3.0f }, { 0, 85, 28, 3.4f }, { -5, 190, 28, 3.8f },
                               { -14, 290, 26, 4.2f }, { -14, 370, 24, 4.5f }, { -8, 420, 0, 4.6f } }, 48.0f );
    shapeGreen( h, 11, 13, -15, 0.16f, 110, { -2, 2 }, { 0.010f, -0.012f }, { { { 4, 3 }, 7, 0.14f }, { { -5, -4 }, 6, -0.10f } } );
    addPond( h, 14, 400, 9, 7, 10 );
    addBunker( h, -26, 410, 5, 3.6f, -20 );
    addBunker( h, -2, 402, 4, 3, 0 );
    addBunker( h, 8, 232, 4, 8, 5 );
    addBunker( h, -32, 330, 4, 8, -5 );
    addTrees( h, 30, 150, 12, 8, 0.1f, 22 );
    addTrees( h, -42, 240, 10, 6, 0.1f, 22 );
    edgeAlong( h, 1, 32, 0, 6, 30, 0.1f, 21 );
    edgeAlong( h, -1, 32, 0, 6, 30, 0.1f, 21 );
    addHill( h, 30, 330, 30, 1.8f );
    pathAlong( h, 17, 0, 6 );
    addDecor( h, 20, 200, "squirrels" );
    h.m_wind = { 250, 3.5f, 0.4f };
    return h;
}

/** @return hole 18: the finale, a par 5 reachable in two over a pond that guards the green's left and front */
HoleSpecS schlussakkord()
{
    HoleSpecS h = startHole( "Schlussakkord", "Grand Finale", 5, 293,
                             { { 0, 0, 0, 3.0f }, { 0, 40, 0, 3.0f }, { 0, 80, 32, 3.0f }, { 0, 180, 34, 2.6f },
                               { 6, 280, 32, 2.3f }, { 10, 360, 28, 2.0f }, { 2, 420, 22, 2.0f }, { -4, 455, 14, 2.0f },
                               { 6, 484, 0, 2.2f } } );
    shapeGreen( h, 13, 12, 10, 0.14f, 150, { -2, 0 }, { -0.006f, -0.014f }, { { { 5, 4 }, 7, 0.16f }, { { -6, -3 }, 6, -0.10f } } );
    addPond( h, 27, 462, 21, 11, 10, 1.8f );
    addBunker( h, -14, 466, 5, 4, -20 );
    addBunker( h, -6, 502, 6, 3.4f, 0 );
    addBunker( h, 24, 494, 4.5f, 3.2f, 25 );
    addBunker( h, -22, 330, 4.5f, 9, -5 );
    addBunker( h, 28, 250, 4.5f, 9, 5 );
    addTrees( h, 40, 130, 14, 7, 0.1f, 17 );
    addTrees( h, -42, 200, 14, 7, 0.1f, 17 );
    edgeAlong( h, 1, 44, 0, 8, 30, 0.2f, 17.0f, 6, 8 );
    edgeAlong( h, -1, 44, 0, 8, 30, 0.2f );
    addTrees( h, 66, 462, 14, 10, 0.2f, 18 );
    addTrees( h, 6, 520, 18, 14, 0.2f, 18 );
    addHill( h, -40, 400, 30, 1.8f );
    addDecor( h, 40, 462, "ducks" );
    addDecor( h, 46, 440, "pond_bank", 90 );
    addDecor( h, -26, 490, "bench", 120 );
    h.m_wind = { 190, 4.0f, 0.4f };
    return h;
}

/** @return the course */
CourseSpecS lindenhain()
{
    CourseSpecS c;
    c.m_id = "lindenhain";
    c.m_nameDe = "Lindenhain";
    c.m_nameEn = "Lindenhain";
    c.m_blurbDe = "Parklandschaft mit alten Linden, Teichen und einem Bach";
    c.m_blurbEn = "Parkland with old lime trees, ponds and a brook";
    c.m_mood = MoodE::AFTERNOON;
    c.m_order = 0;
    c.m_holes = { morgenwiese(), lindenteich(), waldknick(), bachlauf(), huegelblick(), eichenallee(),
                  lichtung(),    storchenwiese(), heimkehr(),     talwaerts(), teichhuepfer(), birkenkuppe(),
                  haselknick(),  stegAmBach(),    langerAtem(),   zweiWege(),  eichgrund(),    schlussakkord() };
    return c;
}

const CourseRegistrarS g_lindenhain( &lindenhain );   ///< registers the course

}   // namespace

}   // namespace evergreen
