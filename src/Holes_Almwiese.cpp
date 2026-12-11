/**
 * @file Holes_Almwiese.cpp
 * @brief Almwiese: a mountain valley with flower meadows, spruce groups, a brook, a tarn and wooden huts (the fifth
 *        course). Big height changes, wide fairways, slopes that kick the ball sideways.
 *
 * Hole coordinates as in Course.h: +z from the tee towards the green, +x is the player's left. Heights are metres
 * above the valley floor; a hole's own heights only matter relative to each other.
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
 * @brief Dresses a hole for the alp: a few spruces far out on both sides, a mountain wall on each side.
 * @param[in,out] h      the hole
 * @param[in]     left   distance of the spruce band from the centre line on the left (m)
 * @param[in]     right  ... on the right (m)
 * @param[in]     wall   height of the valley walls beside the hole (m)
 */
void alp( HoleSpecS &h, float left, float right, float wall = 7.0f )
{
    const size_t last = h.m_fairway.size() - 1;
    forestAlong( h, 1, left, 0, last, 32.0f, 0.92f, 20.0f, 8.0f );
    forestAlong( h, -1, right, 0, last, 32.0f, 0.92f, 20.0f, 8.0f );
    const float z1 = h.m_fairway.back().m_pos.y;
    for ( float z = 40.0f; z < z1 + 60.0f; z += 130.0f )
    {
        addHill( h, 150.0f, z, 80.0f, wall * 1.6f );
        addHill( h, -150.0f, z + 60.0f, 80.0f, wall * 1.6f );
    }
    h.m_banks = 0.06f;
}

/** @return hole 1: a wide, gently falling opener past the first hut */
HoleSpecS sennerweg()
{
    HoleSpecS h = startHole( "Sennerweg", "Herdsman's Way", 4, 501,
                             { { 0, 0, 0, 12.0f }, { 0, 40, 0, 12.0f }, { 0, 75, 40, 11.6f }, { 6, 170, 42, 10.2f },
                               { 4, 260, 40, 8.4f }, { 0, 322, 32, 7.2f }, { 0, 354, 0, 6.8f } } );
    shapeGreen( h, 13, 14, 0, 0.1f, 30, { 2, 3 }, { 0.004f, -0.012f }, { { { 6, -4 }, 8, 0.16f } } );
    addBunker( h, -16, 340, 5, 3.6f, -15 );
    addBunker( h, 15, 346, 4.5f, 3.2f, 20 );
    addTrees( h, 46, 140, 10, 6, 0.9f, 18 );
    addTrees( h, -44, 215, 10, 5, 0.9f, 18 );
    addTrees( h, 40, 330, 9, 5, 0.9f, 17 );
    alp( h, 52, 52 );
    addHill( h, 36, 150, 30, 1.6f );
    pathAlong( h, -22, 0, 6 );
    addDecor( h, 56, 100, "hut", 250 );
    addDecor( h, 40, 20, "sheep", 0 );
    h.m_wind = { 40, 2.5f, 0.25f };
    return h;
}

/** @return hole 2: a long par 5 climbing to a green on a mountain shelf */
HoleSpecS gipfelstuermer()
{
    HoleSpecS h = startHole( "Gipfelstürmer", "Summit Storm", 5, 511,
                             { { 0, 0, 0, 0.0f }, { 0, 40, 0, 0.2f }, { 0, 80, 38, 1.0f }, { -4, 190, 40, 5.0f },
                               { -10, 290, 38, 10.5f }, { -6, 390, 34, 17.0f }, { 4, 465, 28, 22.5f }, { 6, 512, 0, 24.5f } } );
    shapeGreen( h, 12, 13, -10, 0.16f, 90, { -2, 3 }, { -0.004f, 0.012f }, { { { 5, 3 }, 7, 0.16f }, { { -5, -4 }, 6, -0.12f } } );
    addBunker( h, 14, 492, 5.5f, 3.4f, 20 );
    addBunker( h, -16, 494, 5, 3.2f, -20 );
    addBunker( h, 18, 300, 4.5f, 9, 5 );
    addTrees( h, -48, 150, 10, 6, 0.9f, 19 );
    addTrees( h, 48, 240, 11, 6, 0.9f, 19 );
    addTrees( h, -44, 380, 10, 6, 0.9f, 19 );
    alp( h, 54, 54, 9.0f );
    addHill( h, 52, 410, 36, 2.5f );
    addDecor( h, 36, 470, "bench", 240 );
    addDecor( h, -30, 120, "marmot", 90 );
    h.m_wind = { 200, 3.5f, 0.35f };
    return h;
}

/** @return hole 3: a par 3 that falls steeply from a high tee to a green in the valley */
HoleSpecS absturz()
{
    HoleSpecS h = startHole( "Absturz", "The Plunge", 3, 521,
                             { { 0, 0, 0, 36.0f }, { 0, 55, 0, 31.5f }, { 0, 100, 10, 23.0f }, { 0, 132, 22, 16.5f },
                               { 0, 168, 0, 14.5f } }, 56.0f );
    h.m_tees[0].m_raise = 0.9f;
    shapeGreen( h, 14, 12, 8, 0.14f, 150, { 2, 1 }, { 0.004f, -0.012f }, { { { -5, 3 }, 7, 0.16f }, { { 5, -3 }, 6, -0.1f } } );
    addBunker( h, -18, 166, 5, 3.5f, -25, 0.5f );
    addBunker( h, 17, 164, 4.5f, 3.2f, 25, 0.5f );
    addBunker( h, 2, 188, 7, 3.0f, 0, 0.5f );
    addTrees( h, -42, 90, 10, 7, 0.95f, 20 );
    addTrees( h, 40, 110, 10, 7, 0.95f, 20 );
    addTrees( h, 0, 215, 16, 12, 0.95f, 22 );
    alp( h, 44, 44, 8.0f );
    addDecor( h, 22, 150, "bench", 260 );
    h.m_wind = { 120, 3.0f, 0.4f };
    return h;
}

/** @return hole 4: the brook crosses the fairway on the diagonal; a footbridge for the walkers */
HoleSpecS bachquerung()
{
    HoleSpecS h = startHole( "Bachquerung", "Brook Crossing", 4, 531,
                             { { 0, 0, 0, 9.0f }, { 0, 40, 0, 9.0f }, { 2, 80, 38, 8.6f }, { -2, 180, 40, 7.4f },
                               { -8, 250, 34, 6.2f }, { -10, 288, 0, 5.8f }, { -8, 322, 26, 6.0f }, { -4, 360, 22, 6.6f },
                               { 0, 392, 0, 7.0f } } );
    shapeGreen( h, 12, 13, 5, 0.12f, 60, { -2, 2 }, { 0.006f, -0.010f }, { { { 4, 3 }, 7, 0.14f } } );
    h.m_streams = { { { { 75, 236 }, { 45, 254 }, { 12, 274 }, { -14, 287 }, { -45, 298 }, { -85, 312 } }, 5.0f, 0.9f } };
    addBunker( h, 16, 380, 5, 3.4f, 20 );
    addBunker( h, -16, 372, 4.5f, 3.2f, -20 );
    addTrees( h, 48, 130, 10, 6, 0.9f, 18 );
    addTrees( h, -46, 200, 10, 6, 0.9f, 18 );
    addTrees( h, 40, 340, 9, 5, 0.9f, 17 );
    alp( h, 54, 54 );
    h.m_path = { { 16, 252 }, { 12, 288 }, { 10, 325 } };
    addDecor( h, -10, 287, "bridge", 20 );
    addDecor( h, 38, 262, "heron", 110 );
    h.m_wind = { 150, 3.0f, 0.3f };
    h.m_banks = 0.015f;   // a brook in a shallow channel, not a gorge
    h.m_roughness = 0.6f;
    return h;
}

/** @return hole 5: a dogleg past a row of wooden huts */
HoleSpecS huettenzeile()
{
    HoleSpecS h = startHole( "Hüttenzeile", "Hut Row", 4, 541,
                             { { 0, 0, 0, 7.0f }, { 0, 40, 0, 7.0f }, { 0, 80, 36, 6.6f }, { 6, 160, 38, 5.6f },
                               { 24, 240, 34, 5.0f }, { 44, 300, 26, 5.0f }, { 52, 336, 0, 5.4f } } );
    shapeGreen( h, 12, 12, 40, 0.18f, 100, { 1, 2 }, { -0.008f, -0.010f }, { { { -4, 3 }, 7, 0.16f }, { { 4, -3 }, 6, -0.1f } } );
    addBunker( h, 40, 322, 5, 3.6f, 40 );
    addBunker( h, 68, 342, 4.5f, 3.2f, 50 );
    addBunker( h, 12, 232, 4.5f, 9, -15 );
    addTrees( h, -48, 120, 10, 6, 0.9f, 18 );
    addTrees( h, 64, 230, 10, 6, 0.9f, 18 );
    alp( h, 54, 54 );
    pathAlong( h, -22, 0, 6 );
    addDecor( h, -30, 110, "hut", 90 );
    addDecor( h, -36, 160, "hut", 80 );
    addDecor( h, -30, 205, "hut", 75 );
    addDecor( h, 70, 320, "picnic", 220 );
    h.m_wind = { 260, 3.0f, 0.3f };
    return h;
}

/** @return hole 6: a long dogleg along a slope: the fairway tilts away from the mountain and kicks the ball sideways */
HoleSpecS hangwaechter()
{
    HoleSpecS h = startHole( "Hangwächter", "Slope Warden", 4, 551,
                             { { 0, 0, 0, 14.0f }, { 0, 40, 0, 14.0f }, { 0, 80, 36, 13.4f }, { -4, 180, 36, 11.4f },
                               { 14, 270, 32, 10.0f }, { 44, 340, 28, 9.6f }, { 68, 388, 0, 9.4f } } );
    shapeGreen( h, 12, 14, 55, 0.16f, 130, { 2, 2 }, { -0.012f, -0.006f }, { { { -4, 4 }, 7, 0.16f } } );
    addBunker( h, 62, 408, 5, 4, 40 );
    addBunker( h, 88, 372, 4.5f, 3.4f, 50 );
    addBunker( h, -22, 240, 4, 8, -10 );
    addTrees( h, -50, 150, 10, 6, 0.9f, 19 );
    addTrees( h, -40, 330, 14, 9, 0.9f, 19 );
    addTrees( h, 58, 300, 10, 6, 0.9f, 18 );
    alp( h, 56, 54 );
    addHill( h, 70, 190, 52, 9.0f );    // the slope on the left: the fairway tilts to the right
    addHill( h, 96, 330, 48, 8.0f );
    addDecor( h, 20, 250, "squirrels" );
    h.m_wind = { 90, 3.5f, 0.35f };
    return h;
}

/** @return hole 7: a long par 3 over rolling burrows */
HoleSpecS murmeltierbau()
{
    HoleSpecS h = startHole( "Murmeltierbau", "Marmot Burrow", 3, 561,
                             { { 0, 0, 0, 5.0f }, { 0, 60, 0, 5.4f }, { 0, 125, 16, 7.0f }, { 0, 176, 0, 8.6f } }, 54.0f );
    h.m_tees[0].m_raise = 0.6f;
    shapeGreen( h, 13, 11, -15, 0.2f, 20, { -2, 1 }, { 0.004f, 0.006f }, { { { 4, 2 }, 7, 0.10f }, { { -5, -3 }, 6, -0.08f } } );
    addBunker( h, -16, 170, 5, 3.4f, -20, 0.5f );
    addBunker( h, 15, 166, 5, 3.2f, 20, 0.5f );
    addBunker( h, 0, 152, 5.5f, 2.8f, 0, 0.45f );
    addTrees( h, -40, 100, 10, 6, 0.9f, 18 );
    addTrees( h, 40, 140, 10, 6, 0.9f, 18 );
    addTrees( h, 0, 215, 16, 11, 0.9f, 20 );
    alp( h, 46, 46 );
    addHill( h, -24, 90, 14, 1.2f );
    addHill( h, 22, 60, 12, 1.0f );
    addHill( h, 14, 120, 12, 1.1f );
    addDecor( h, 30, 120, "marmot", 200 );
    addDecor( h, -26, 40, "marmot", 120 );
    h.m_wind = { 70, 2.5f, 0.25f };
    return h;
}

/** @return hole 8: a long par 5 down a sea of flowers, the brook crossing in front of the green */
HoleSpecS blumenmeer()
{
    HoleSpecS h = startHole( "Blumenmeer", "Sea of Flowers", 5, 571,
                             { { 0, 0, 0, 20.0f }, { 0, 40, 0, 20.0f }, { 0, 80, 40, 19.0f }, { -8, 190, 44, 14.0f },
                               { -18, 300, 42, 9.5f }, { -8, 385, 36, 6.6f }, { 8, 452, 30, 5.2f }, { 12, 494, 0, 4.6f },
                               { 14, 522, 22, 4.6f }, { 16, 540, 0, 4.8f } } );
    shapeGreen( h, 12, 12, 0, 0.2f, 160, { 0, 2 }, { 0.004f, -0.012f }, { { { -5, 3 }, 7, 0.16f }, { { 5, -3 }, 6, -0.1f } } );
    h.m_streams = { { { { 78, 270 }, { 62, 340 }, { 50, 410 }, { 40, 462 }, { 18, 488 }, { -20, 500 }, { -70, 510 } }, 5.0f, 0.9f } };
    addBunker( h, -14, 548, 5, 3.4f, -15 );
    addBunker( h, 28, 536, 4.5f, 3.2f, 20 );
    addBunker( h, -28, 330, 4.5f, 9, -5 );
    addTrees( h, 56, 150, 10, 6, 0.9f, 18 );
    addTrees( h, -58, 260, 11, 6, 0.9f, 19 );
    addTrees( h, 36, 590, 12, 8, 0.9f, 20 );
    alp( h, 56, 56 );
    h.m_path = { { -14, 420 }, { -4, 470 }, { 0, 505 } };
    addDecor( h, 14, 494, "bridge", 20 );
    addDecor( h, 56, 436, "heron", 270 );
    addDecor( h, 40, 30, "picnic", 200 );
    h.m_wind = { 170, 3.5f, 0.35f };
    h.m_banks = 0.015f;   // a brook in a shallow channel, not a gorge
    h.m_roughness = 0.6f;
    return h;
}

/** @return hole 9: the way back to the alpine hut, a gently climbing par 4 */
HoleSpecS almglocken()
{
    HoleSpecS h = startHole( "Almglocken", "Alpine Bells", 4, 581,
                             { { 0, 0, 0, 4.0f }, { 0, 40, 0, 4.0f }, { 0, 80, 38, 4.4f }, { -4, 170, 40, 5.4f },
                               { 0, 260, 36, 6.8f }, { 4, 330, 28, 7.8f }, { 4, 370, 0, 8.4f } } );
    shapeGreen( h, 14, 11, 90, 0.12f, 50, { 2, 1 }, { 0.004f, 0.006f }, { { { 5, 3 }, 7, 0.14f } } );
    addBunker( h, -19, 360, 5, 3.4f, -20 );
    addBunker( h, 22, 362, 5, 3.2f, 20 );
    addBunker( h, 14, 236, 4.5f, 9, 10 );
    addTrees( h, -46, 120, 10, 6, 0.9f, 18 );
    addTrees( h, 46, 190, 10, 6, 0.9f, 18 );
    addTrees( h, -40, 300, 10, 5, 0.9f, 18 );
    alp( h, 52, 52 );
    pathAlong( h, 24, 0, 6 );
    addDecor( h, 40, 392, "hut", 250 );
    addDecor( h, -34, 370, "bench", 100 );
    addDecor( h, 52, 372, "sheep", 0 );
    h.m_wind = { 20, 2.5f, 0.25f };
    return h;
}

/** @return hole 10: from the high pasture down a steep ramp, the ball runs a long way */
HoleSpecS hochalm()
{
    HoleSpecS h = startHole( "Hochalm", "High Pasture", 4, 591,
                             { { 0, 0, 0, 30.0f }, { 0, 40, 0, 29.5f }, { 0, 80, 38, 26.0f }, { 6, 170, 40, 19.0f },
                               { 8, 260, 38, 15.0f }, { 0, 330, 32, 13.5f }, { -6, 392, 0, 13.0f } } );
    h.m_tees[0].m_raise = 0.6f;
    shapeGreen( h, 13, 13, -8, 0.12f, 70, { 1, 2 }, { 0.004f, -0.010f }, { { { -5, -3 }, 7, 0.14f } } );
    addBunker( h, -20, 382, 5, 3.6f, -15 );
    addBunker( h, 17, 384, 4.5f, 3.4f, 15 );
    addBunker( h, 22, 252, 4.5f, 9, 5 );
    addTrees( h, 50, 130, 10, 6, 0.9f, 19 );
    addTrees( h, -48, 220, 10, 6, 0.9f, 19 );
    addTrees( h, 36, 400, 10, 7, 0.9f, 19 );
    alp( h, 54, 54, 8.0f );
    addDecor( h, 30, 330, "sheep", 0 );
    addDecor( h, 14, 405, "birdhouse", 180 );
    h.m_wind = { 250, 4.0f, 0.4f };
    return h;
}

/** @return hole 11: a par 3 over the tarn */
HoleSpecS bergseeauge()
{
    HoleSpecS h = startHole( "Bergseeauge", "Tarn's Eye", 3, 601,
                             { { 0, 0, 0, 13.0f }, { 0, 60, 0, 12.6f }, { 0, 115, 0, 12.2f }, { 0, 152, 0, 12.4f } }, 58.0f );
    h.m_tees[0].m_raise = 0.7f;
    shapeGreen( h, 13, 11, 0, 0.22f, 130, { -2, 1 }, { 0.0f, -0.010f }, { { { 5, 2 }, 7, 0.16f }, { { -5, -3 }, 6, -0.12f } } );
    addPond( h, -6, 84, 30, 24, 15, 1.8f );
    addBunker( h, -14, 160, 5, 3.4f, -20 );
    addBunker( h, 16, 164, 5, 3.2f, 20 );
    addBunker( h, 2, 176, 7, 2.8f, 0, 0.8f );
    addTrees( h, 48, 70, 10, 7, 0.95f, 20 );
    addTrees( h, -50, 110, 10, 7, 0.95f, 20 );
    addTrees( h, 0, 205, 16, 12, 0.95f, 22 );
    alp( h, 50, 50, 9.0f );
    addHill( h, 0, 215, 40, 5.0f );
    addDecor( h, 30, 76, "ducks" );
    addDecor( h, -34, 60, "bench", 90 );
    addDecor( h, -32, 100, "pond_bank", 90 );
    h.m_wind = { 80, 2.0f, 0.3f };
    return h;
}

/** @return hole 12: a narrower dogleg between spruce groups */
HoleSpecS fichtengasse()
{
    HoleSpecS h = startHole( "Fichtengasse", "Spruce Lane", 4, 611,
                             { { 0, 0, 0, 12.0f }, { 0, 40, 0, 12.0f }, { 0, 80, 30, 11.5f }, { 0, 160, 30, 10.5f },
                               { -14, 235, 28, 10.6f }, { -44, 288, 26, 10.9f }, { -72, 328, 0, 11.0f } } );
    shapeGreen( h, 11, 13, -50, 0.14f, 20, { -1, 2 }, { 0.010f, -0.008f }, { { { 4, 3 }, 7, 0.14f } } );
    addBunker( h, -56, 342, 5, 3.6f, -45, 0.55f );
    addBunker( h, -88, 322, 4.5f, 3.2f, -50, 0.55f );
    addBunker( h, 14, 170, 4, 8, 5 );
    addTrees( h, 34, 120, 8, 6, 0.95f, 19 );
    addTrees( h, -34, 190, 8, 6, 0.95f, 19 );
    addTrees( h, 14, 270, 10, 8, 0.95f, 20 );
    addTrees( h, -54, 372, 12, 8, 0.95f, 20 );
    alp( h, 38, 38, 8.0f );
    addDecor( h, 40, 230, "squirrels" );
    h.m_wind = { 300, 2.5f, 0.25f };
    return h;
}

/** @return hole 13: a long climb up the avalanche meadow */
HoleSpecS lawinenhang()
{
    HoleSpecS h = startHole( "Lawinenhang", "Avalanche Slope", 4, 621,
                             { { 0, 0, 0, 0.0f }, { 0, 40, 0, 0.0f }, { 0, 80, 36, 1.0f }, { 3, 190, 38, 5.0f },
                               { 10, 300, 34, 10.0f }, { 12, 376, 28, 14.5f }, { 10, 418, 0, 16.5f } } );
    shapeGreen( h, 12, 12, 10, 0.16f, 40, { -2, 2 }, { -0.006f, 0.012f }, { { { 4, 3 }, 7, 0.16f } } );
    addBunker( h, -17, 408, 5, 3.6f, -15, 0.55f );
    addBunker( h, 24, 410, 5, 3.4f, 20, 0.55f );
    addBunker( h, -26, 290, 4, 8, -5, 0.55f );
    addTrees( h, -50, 160, 10, 6, 0.9f, 19 );
    addTrees( h, 52, 270, 10, 6, 0.9f, 19 );
    addTrees( h, -46, 350, 9, 5, 0.9f, 18 );
    alp( h, 54, 54, 9.0f );
    addHill( h, 62, 360, 38, 3.0f );
    addDecor( h, 36, 426, "bench", 240 );
    h.m_wind = { 190, 4.0f, 0.4f };
    return h;
}

/** @return hole 14: a gentle par 5 curving round a knoll, edelweiss in the rough */
HoleSpecS edelweiss()
{
    HoleSpecS h = startHole( "Edelweiß", "Edelweiss", 5, 631,
                             { { 0, 0, 0, 16.0f }, { 0, 40, 0, 16.0f }, { 0, 85, 38, 15.6f }, { 10, 190, 40, 14.5f },
                               { 30, 290, 36, 13.6f }, { 34, 390, 32, 13.2f }, { 20, 455, 26, 13.0f }, { 14, 490, 0, 13.4f } } );
    shapeGreen( h, 14, 12, -20, 0.2f, 80, { 3, 1 }, { 0.008f, -0.010f }, { { { -5, 3 }, 7, 0.18f }, { { 6, -3 }, 6, -0.12f } } );
    addBunker( h, -6, 506, 6, 3.4f, 0 );
    addBunker( h, 28, 480, 5, 3.4f, 25 );
    addBunker( h, 8, 262, 4.5f, 9, -5 );
    addBunker( h, 52, 330, 4, 9, 15 );
    addTrees( h, -42, 150, 11, 6, 0.9f, 18 );
    addTrees( h, 62, 220, 10, 6, 0.9f, 18 );
    addTrees( h, -20, 360, 10, 7, 0.9f, 19 );
    addTrees( h, 56, 450, 9, 5, 0.9f, 18 );
    alp( h, 54, 54 );
    addHill( h, -14, 330, 26, 2.5f );
    addDecor( h, -22, 470, "picnic", 120 );
    addDecor( h, 46, 80, "marmot", 250 );
    h.m_wind = { 130, 3.0f, 0.3f };
    return h;
}

/** @return hole 15: a short par 4 that ends over a wild brook */
HoleSpecS wildbach()
{
    HoleSpecS h = startHole( "Wildbach", "Torrent", 4, 641,
                             { { 0, 0, 0, 9.0f }, { 0, 40, 0, 9.0f }, { 0, 80, 36, 8.6f }, { -4, 170, 38, 7.6f },
                               { -6, 236, 30, 6.4f }, { -4, 272, 0, 5.6f }, { -4, 298, 24, 5.8f }, { -2, 334, 0, 6.3f } } );
    shapeGreen( h, 11, 12, -5, 0.14f, 110, { 1, 1 }, { 0.006f, -0.012f }, { { { -4, 3 }, 6, 0.14f }, { { 4, -3 }, 6, -0.1f } } );
    h.m_streams = { { { { 78, 205 }, { 50, 232 }, { 20, 254 }, { -4, 268 }, { -35, 282 }, { -80, 296 } }, 6.0f, 1.0f } };
    addBunker( h, -14, 344, 4.5f, 3.4f, -20 );
    addBunker( h, 14, 340, 4.5f, 3.2f, 20 );
    addTrees( h, 46, 110, 10, 6, 0.9f, 18 );
    addTrees( h, -44, 190, 10, 6, 0.9f, 18 );
    addTrees( h, 38, 350, 9, 6, 0.9f, 17 );
    alp( h, 52, 52 );
    h.m_path = { { 14, 236 }, { 6, 270 }, { 4, 300 } };
    addDecor( h, -4, 270, "bridge", 20 );
    addDecor( h, 44, 242, "heron", 120 );
    h.m_wind = { 220, 3.5f, 0.35f };
    h.m_banks = 0.015f;   // a brook in a shallow channel, not a gorge
    h.m_roughness = 0.6f;
    return h;
}

/** @return hole 16: a long par 3 across a dip to a green on the far shoulder */
HoleSpecS gamsblick()
{
    HoleSpecS h = startHole( "Gamsblick", "Chamois View", 3, 651,
                             { { 0, 0, 0, 22.0f }, { 0, 60, 0, 20.0f }, { 0, 118, 0, 16.5f }, { 0, 156, 18, 19.0f },
                               { 0, 192, 0, 20.5f } }, 56.0f );
    h.m_tees[0].m_raise = 0.9f;
    shapeGreen( h, 12, 14, 20, 0.18f, 150, { 2, 3 }, { 0.008f, 0.010f }, { { { -5, 4 }, 7, 0.16f }, { { 5, -4 }, 6, -0.12f } } );
    addBunker( h, -15, 186, 5, 3.4f, -20 );
    addBunker( h, 16, 190, 5, 3.2f, 20 );
    addBunker( h, 0, 172, 7, 2.8f, 0, 0.8f );
    addTrees( h, -44, 90, 10, 6, 0.95f, 20 );
    addTrees( h, 44, 120, 10, 6, 0.95f, 20 );
    addTrees( h, 0, 240, 16, 12, 0.95f, 22 );
    alp( h, 46, 46, 9.0f );
    addHill( h, 0, 118, 30, -1.5f );
    addDecor( h, 28, 190, "bench", 270 );
    addDecor( h, -34, 150, "marmot", 90 );
    h.m_wind = { 280, 4.0f, 0.4f };
    return h;
}

/** @return hole 17: a long run downhill, the drive rolls and rolls */
HoleSpecS talabfahrt()
{
    HoleSpecS h = startHole( "Talabfahrt", "Valley Run", 4, 661,
                             { { 0, 0, 0, 28.0f }, { 0, 40, 0, 27.0f }, { 0, 80, 40, 24.0f }, { -6, 180, 42, 16.0f },
                               { -14, 280, 38, 9.0f }, { -10, 360, 30, 5.0f }, { -6, 420, 0, 4.0f } } );
    h.m_tees[0].m_raise = 0.6f;
    shapeGreen( h, 13, 12, 5, 0.14f, 60, { 0, 2 }, { 0.0f, 0.006f }, { { { 5, 3 }, 7, 0.14f }, { { -5, -3 }, 6, -0.1f } } );
    addBunker( h, -20, 432, 5, 3.6f, -15, 0.9f );
    addBunker( h, 18, 434, 5, 3.4f, 15, 0.9f );
    addBunker( h, -26, 330, 4, 9, 0 );
    addTrees( h, 54, 130, 10, 6, 0.9f, 19 );
    addTrees( h, -52, 240, 10, 6, 0.9f, 19 );
    addTrees( h, 40, 360, 10, 6, 0.9f, 19 );
    alp( h, 54, 54, 8.0f );
    addDecor( h, 36, 300, "sheep", 0 );
    h.m_wind = { 20, 3.5f, 0.35f };
    return h;
}

/** @return hole 18: the finish, a long par 5 over the brook and up to the alpine hut */
HoleSpecS abendalm()
{
    HoleSpecS h = startHole( "Abendalm", "Evening Pasture", 5, 671,
                             { { 0, 0, 0, 6.0f }, { 0, 40, 0, 6.0f }, { 0, 80, 40, 6.4f }, { 4, 150, 42, 7.0f },
                               { 6, 208, 0, 7.4f }, { 16, 262, 38, 8.4f }, { 34, 360, 36, 11.0f }, { 42, 450, 30, 13.0f },
                               { 36, 520, 24, 14.0f }, { 30, 550, 0, 14.4f } } );
    shapeGreen( h, 13, 13, -10, 0.2f, 120, { 1, 2 }, { 0.006f, 0.010f }, { { { -5, 3 }, 7, 0.16f }, { { 5, -4 }, 6, -0.12f } } );
    h.m_streams = { { { { 78, 190 }, { 44, 204 }, { 10, 214 }, { -25, 222 }, { -90, 236 } }, 5.0f, 0.9f } };
    addBunker( h, 12, 566, 5, 3.4f, 15 );
    addBunker( h, 48, 548, 5, 3.4f, -20 );
    addBunker( h, 44, 330, 4.5f, 9, 5 );
    addTrees( h, -48, 100, 10, 6, 0.9f, 18 );
    addTrees( h, 64, 300, 10, 6, 0.9f, 18 );
    addTrees( h, -22, 420, 10, 7, 0.9f, 19 );
    alp( h, 54, 54 );
    h.m_path = { { 24, 262 }, { 36, 360 }, { 50, 450 }, { 54, 540 } };
    addDecor( h, 6, 211, "bridge", 15 );
    addDecor( h, 66, 560, "hut", 250 );
    addDecor( h, 56, 590, "picnic", 200 );
    addDecor( h, 20, 586, "bench", 200 );
    h.m_wind = { 150, 3.0f, 0.3f };
    h.m_banks = 0.015f;   // a brook in a shallow channel, not a gorge
    h.m_roughness = 0.6f;
    return h;
}

/** @return the course */
CourseSpecS almwiese()
{
    CourseSpecS c;
    c.m_id = "almwiese";
    c.m_nameDe = "Almwiese";
    c.m_nameEn = "Almwiese";
    c.m_blurbDe = "Bergtal mit Blumenwiesen, Fichtengruppen, Bergbach, Bergsee und Holzhütten: weite Bahnen, steile Hänge";
    c.m_blurbEn = "A mountain valley of flower meadows, spruce groups, a brook, a tarn and wooden huts: wide fairways, steep slopes";
    c.m_mood = MoodE::MIDDAY;
    c.m_look.m_theme = ThemeE::ALPINE;
    c.m_look.m_grassTint = { 238, 255, 232, 255 };
    c.m_look.m_foliageTint = { 226, 250, 226, 255 };
    c.m_look.m_skyTint = { 236, 246, 255, 255 };
    c.m_look.m_waterTint = { 220, 240, 250, 255 };
    c.m_look.m_conifers = 0.9f;
    c.m_look.m_mist = 0.0f;
    c.m_order = 4;
    c.m_holes = { sennerweg(),   gipfelstuermer(), absturz(),   bachquerung(), huettenzeile(), hangwaechter(),
                  murmeltierbau(), blumenmeer(),   almglocken(), hochalm(),     bergseeauge(),  fichtengasse(),
                  lawinenhang(), edelweiss(),      wildbach(),   gamsblick(),   talabfahrt(),   abendalm() };
    return c;
}

const CourseRegistrarS g_almwiese( &almwiese );   ///< registers the course

}   // namespace

}   // namespace evergreen
