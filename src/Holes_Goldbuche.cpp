/**
 * @file Holes_Goldbuche.cpp
 * @brief Goldbuche: a hilly autumn beech wood with a mill pond, a brook in a ravine and greens on ledges (the fourth
 *        course; upper-medium difficulty).
 *
 * Hole coordinates as in Course.h: +z from the tee towards the green, +x is the player's left.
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
 * @brief One side's wood along the line, with an optional gap (a meadow, a view) between two waypoints.
 * @param[in,out] h     the hole
 * @param[in]     side  +1 left, -1 right
 * @param[in]     off   distance of the wood's edge from the centre line (m)
 * @param[in]     g0    first waypoint of the gap (99: no gap)
 * @param[in]     g1    last waypoint of the gap
 */
void woodSide( HoleSpecS &h, float side, float off, size_t g0, size_t g1 )
{
    const size_t n = h.m_fairway.size();
    if ( g0 >= n )
    {
        forestAlong( h, side, off, 0, 99, 26.0f, 0.06f, 21.0f, 6.0f );
        return;
    }
    if ( g0 >= 1 ) forestAlong( h, side, off, 0, g0, 26.0f, 0.06f, 21.0f, 6.0f );
    if ( g1 + 2 <= n ) forestAlong( h, side, off, g1, 99, 26.0f, 0.06f, 21.0f, 6.0f );
}

/**
 * @brief Beech woods on both sides of the line (few conifers, tall trees). The evening sun stands low ahead and to the
 *        right, so a gap in the right wood (rg0..rg1) lets the light onto the fairway; a gap on the left opens a view.
 * @param[in,out] h     the hole
 * @param[in]     offL  distance of the left wood's edge from the centre line (m)
 * @param[in]     offR  ... of the right wood's
 * @param[in]     rg0   first waypoint of the gap in the right wood
 * @param[in]     rg1   last waypoint of the gap
 * @param[in]     lg0   first waypoint of a gap in the left wood
 * @param[in]     lg1   last waypoint of it
 */
void woods( HoleSpecS &h, float offL, float offR, size_t rg0 = 99, size_t rg1 = 99, size_t lg0 = 99, size_t lg1 = 99 )
{
    woodSide( h, 1.0f, offL, lg0, lg1 );
    woodSide( h, -1.0f, offR, rg0, rg1 );
}

/**
 * @brief Frames the green: a knoll behind it and a mound to each side, so it does not sit on a bare lawn.
 * @param[in,out] h    the hole
 * @param[in]     big  how high the knoll behind is (m)
 */
void knolls( HoleSpecS &h, float big = 2.2f )
{
    const std::vector<FairwayPointS> &f = h.m_fairway;
    Vector2     a = f.back().m_pos - f[f.size() - 2].m_pos;
    const float l = std::sqrt( a.x * a.x + a.y * a.y );
    a = { a.x / l, a.y / l };
    const Vector2 left = { a.y, -a.x }, c = h.m_green.m_centre;
    const float   rr = std::max( h.m_green.m_radii.x, h.m_green.m_radii.y );
    addHill( h, c.x + a.x * ( rr + 22.0f ), c.y + a.y * ( rr + 22.0f ), 16.0f, big );
    addHill( h, c.x + a.x * 4.0f + left.x * ( rr + 22.0f ), c.y + a.y * 4.0f + left.y * ( rr + 22.0f ), 11.0f, big * 0.7f );
    addHill( h, c.x + a.x * 4.0f - left.x * ( rr + 22.0f ), c.y + a.y * 4.0f - left.y * ( rr + 22.0f ), 11.0f, big * 0.7f );
}

/** @return hole 1: a downhill opener through beech woods */
HoleSpecS buchenauftakt()
{
    HoleSpecS h = startHole( "Buchenauftakt", "Beech Opener", 4, 3101,
                             { { 0, 0, 0, 12 }, { 0, 40, 0, 11 }, { 0, 75, 30, 9.5f }, { 2, 170, 30, 6 }, { 4, 260, 28, 4 },
                               { 4, 312, 22, 3.5f }, { 4, 340, 0, 3.5f } } );
    shapeGreen( h, 12, 13, 5, 0.1f, 30, { 2, 3 }, { 0.004f, -0.010f }, { { { 5, -3 }, 7, 0.14f } } );
    addBunker( h, -9, 328, 4.5f, 3.4f, -15 );
    addBunker( h, 18, 332, 4.5f, 3.2f, 20 );
    addBunker( h, -17, 232, 4, 8, -5 );
    knolls( h );
    woods( h, 30, 30, 0, 4, 0, 1 );
    addHill( h, 30, 120, 26, 2.0f );
    addHill( h, -30, 280, 26, 1.6f );
    addTrees( h, 26, 190, 3, 1, 0.0f, 27 );   // one old copper beech standing alone
    addDecor( h, -36, 110, "picnic", 70 );
    addDecor( h, 16, 346, "birdhouse", 180 );
    h.m_wind = { 20, 2.0f, 0.2f };
    return h;
}

/** @return hole 2: a par 3 from a high tee over a wooded valley to a ledge green */
HoleSpecS tiefesTal()
{
    HoleSpecS h = startHole( "Tiefes Tal", "Deep Valley", 3, 3113,
                             { { 0, 0, 0, 24 }, { 0, 45, 0, 15 }, { 0, 95, 0, 6 }, { 0, 128, 16, 9 }, { 2, 148, 20, 13 },
                               { 2, 165, 0, 14 } } );
    shapeGreen( h, 11, 9, 0, 0.12f, 90, { 0, 2 }, { 0.006f, -0.014f }, { { { 4, -3 }, 6, 0.14f } } );
    h.m_streams = { { { { -70, 98 }, { -20, 96 }, { 20, 97 }, { 70, 100 } }, 4.0f, 0.9f } };
    addHill( h, 0, 96, 30, -2.5f );
    addBunker( h, -9, 156, 4.5f, 3, -10 );
    addBunker( h, 12, 160, 4, 3.2f, 15 );
    addBunker( h, 0, 180, 6, 2.6f, 0 );
    knolls( h );
    woods( h, 30, 30, 0, 3 );
    addDecor( h, 0, 98, "bridge", 90 );
    addDecor( h, 26, 20, "squirrels" );
    h.m_wind = { 90, 3.0f, 0.3f };
    return h;
}

/** @return hole 3: a left dogleg around the mill pond */
HoleSpecS muehlteich()
{
    HoleSpecS h = startHole( "Mühlteich", "Mill Pond", 4, 3127,
                             { { 0, 0, 0, 8 }, { 0, 40, 0, 7.5f }, { 0, 72, 28, 7 }, { 4, 150, 28, 5.5f }, { 22, 225, 26, 4.5f },
                               { 58, 285, 24, 4 }, { 96, 320, 20, 4 }, { 114, 340, 0, 4.2f } } );
    shapeGreen( h, 12, 14, 40, 0.16f, 60, { 2, 3 }, { -0.008f, -0.010f }, { { { -4, 4 }, 7, 0.16f }, { { 5, -6 }, 6, -0.12f } } );
    addPond( h, 64, 198, 22, 32, 20, 1.8f );
    addBunker( h, 96, 342, 5.5f, 3.4f, 40 );
    addBunker( h, 124, 330, 4.5f, 3.2f, 60 );
    addBunker( h, -14, 215, 4, 8, -10 );
    knolls( h );
    woods( h, 30, 30, 0, 4, 3, 5 );
    addTrees( h, 100, 250, 14, 10, 0.05f, 20 );
    addDecor( h, 40, 168, "pond_bank", 90 );
    addDecor( h, 78, 220, "ducks" );
    addDecor( h, -34, 90, "bench", 90 );
    h.m_wind = { 250, 3.0f, 0.3f };
    return h;
}

/** @return hole 4: a long par 5 up the beech ridge, bending right */
HoleSpecS rotbuchenkamm()
{
    HoleSpecS h = startHole( "Rotbuchenkamm", "Copper Ridge", 5, 3139,
                             { { 0, 0, 0, 3 }, { 0, 40, 0, 4 }, { 0, 75, 28, 5.5f }, { -4, 170, 28, 10 }, { -24, 265, 26, 15 },
                               { -56, 345, 24, 19 }, { -70, 420, 24, 22 }, { -66, 480, 20, 23.5f }, { -64, 510, 0, 24 } } );
    shapeGreen( h, 13, 12, -10, 0.14f, 120, { -2, 2 }, { 0.006f, -0.010f }, { { { 5, 3 }, 7, 0.16f }, { { -6, -4 }, 6, -0.10f } } );
    addBunker( h, 14, 190, 4.5f, 9, 0 );
    addBunker( h, -44, 484, 5, 3.6f, -10 );
    addBunker( h, -86, 492, 4.5f, 3.2f, 10 );
    addBunker( h, -64, 532, 6, 2.8f, 0 );
    addBunker( h, -40, 340, 4, 8, 20 );
    knolls( h );
    woods( h, 30, 30, 0, 5, 6, 7 );
    addHill( h, -90, 360, 30, 3.0f );
    addDecor( h, -86, 470, "bench", 270 );
    addDecor( h, 36, 250, "squirrels" );
    h.m_wind = { 200, 3.5f, 0.35f };
    return h;
}

/** @return hole 5: a brook in a ravine cuts the hole; carry it or lay up */
HoleSpecS schluchtbach()
{
    HoleSpecS h = startHole( "Schluchtbach", "Ravine Brook", 4, 3151,
                             { { 0, 0, 0, 18 }, { 0, 45, 0, 15 }, { 0, 85, 26, 10 }, { 2, 170, 26, 7 }, { 3, 235, 0, 2.5f },
                               { 4, 268, 20, 7 }, { 4, 305, 18, 10 }, { 4, 325, 0, 10.5f } } );
    shapeGreen( h, 12, 11, 0, 0.12f, 20, { 0, 2 }, { 0.004f, -0.012f }, { { { 4, 3 }, 6, 0.14f } } );
    h.m_streams = { { { { -60, 236 }, { -10, 234 }, { 10, 235 }, { 60, 239 } }, 5.0f, 1.2f } };
    addHill( h, 3, 235, 26, -3.0f );
    addBunker( h, -9, 316, 4.5f, 3.2f, -10 );
    addBunker( h, 14, 322, 4.2f, 3, 15 );
    addBunker( h, -14, 195, 4, 7, 0 );
    knolls( h );
    woods( h, 28, 28, 0, 4 );
    addDecor( h, -1, 236, "bridge", 90 );
    addDecor( h, 30, 130, "squirrels" );
    h.m_wind = { 120, 3.0f, 0.3f };
    return h;
}

/** @return hole 6: a short par 3 in a clearing, ringed by beeches */
HoleSpecS eichhoernchenlichtung()
{
    HoleSpecS h = startHole( "Eichhörnchenlichtung", "Squirrel Clearing", 3, 3163,
                             { { 0, 0, 0, 10 }, { 0, 60, 0, 9 }, { 1, 125, 18, 8 }, { 1, 150, 0, 8 } } );
    shapeGreen( h, 13, 10, 20, 0.2f, 45, { -3, 2 }, { -0.010f, -0.012f }, { { { 5, 3 }, 7, 0.18f }, { { -5, -3 }, 5, -0.12f } } );
    addBunker( h, -14, 146, 5, 3.4f, -20 );
    addBunker( h, 15, 150, 4.5f, 3.4f, 20 );
    addBunker( h, 0, 130 - 28, 4, 3, 0 );
    knolls( h );
    woods( h, 24, 24, 0, 2 );
    addTrees( h, 30, 90, 8, 6, 0.05f, 20 );
    addTrees( h, -32, 120, 8, 6, 0.05f, 20 );
    addHill( h, 0, 70, 30, 1.2f );
    addDecor( h, 22, 40, "squirrels" );
    addDecor( h, -20, 160, "picnic", 200 );
    h.m_wind = { 300, 2.5f, 0.25f };
    return h;
}

/** @return hole 7: a long uphill par 4 between tight woods */
HoleSpecS pilzsucher()
{
    HoleSpecS h = startHole( "Pilzsucher", "Mushroom Hunter", 4, 3167,
                             { { 0, 0, 0, 5 }, { 0, 40, 0, 6 }, { 0, 80, 26, 8 }, { -4, 180, 26, 13 }, { -10, 280, 24, 19 },
                               { -8, 345, 20, 23 }, { -8, 380, 0, 24.5f } } );
    shapeGreen( h, 13, 12, -5, 0.14f, 70, { 0, 3 }, { 0.004f, -0.016f }, { { { -5, 4 }, 7, 0.16f } } );
    addBunker( h, -22, 362, 5.5f, 3.6f, -20 );
    addBunker( h, 8, 366, 5, 3.4f, 20 );
    addBunker( h, 6, 398, 7, 2.8f, 0 );
    addBunker( h, 14, 215, 4.5f, 8, 0 );
    knolls( h );
    woods( h, 26, 26, 0, 4 );
    addHill( h, -30, 200, 30, 2.0f );
    addDecor( h, 28, 150, "squirrels" );
    addDecor( h, -34, 290, "picnic", 80 );
    h.m_wind = { 170, 3.0f, 0.3f };
    return h;
}

/** @return hole 8: a downhill par 5 that swings left through the old wood */
HoleSpecS wildwechsel()
{
    HoleSpecS h = startHole( "Wildwechsel", "Deer Crossing", 5, 3181,
                             { { 0, 0, 0, 26 }, { 0, 40, 0, 25 }, { 0, 80, 28, 23 }, { 6, 180, 28, 17 }, { 26, 275, 26, 12 },
                               { 60, 355, 26, 8 }, { 102, 420, 24, 6 }, { 130, 475, 20, 5 }, { 140, 505, 0, 5 } } );
    shapeGreen( h, 12, 14, 50, 0.16f, 100, { 2, 2 }, { -0.008f, -0.010f }, { { { 4, 5 }, 7, 0.16f }, { { -4, -5 }, 6, -0.10f } } );
    addBunker( h, -14, 215, 4.5f, 9, -10 );
    addBunker( h, 100, 396, 4.5f, 8, 50 );
    addBunker( h, 126, 500, 5.5f, 3.4f, 40 );
    addBunker( h, 156, 492, 4.5f, 3.2f, 60 );
    knolls( h );
    woods( h, 30, 30, 0, 4, 5, 7 );
    addTrees( h, 70, 410, 12, 9, 0.05f, 20 );
    addHill( h, 60, 250, 26, 2.0f );
    addDecor( h, -34, 120, "squirrels" );
    addDecor( h, 160, 470, "bench", 90 );
    h.m_wind = { 230, 3.5f, 0.35f };
    return h;
}

/** @return hole 9: a par 4 back up to a terraced green behind the clubhouse bench */
HoleSpecS moosbank()
{
    HoleSpecS h = startHole( "Moosbank", "Mossy Bench", 4, 3191,
                             { { 0, 0, 0, 5 }, { 0, 40, 0, 5 }, { 0, 75, 28, 6 }, { -3, 160, 26, 9 }, { -5, 245, 24, 11 },
                               { -3, 300, 20, 16 }, { -3, 335, 0, 16.5f } } );
    shapeGreen( h, 13, 11, 0, 0.14f, 0, { 2, 2 }, { 0.002f, -0.014f }, { { { 5, 3 }, 7, 0.16f }, { { -5, -3 }, 5, -0.10f } } );
    addBunker( h, -12, 308, 5, 3.4f, -10 );
    addBunker( h, 14, 312, 4.5f, 3.2f, 10 );
    addBunker( h, 6, 358, 7, 2.6f, 0 );
    addBunker( h, 15, 230, 4, 8, 5 );
    woods( h, 29, 29, 0, 3 );
    addHill( h, 0, 380, 36, 4.0f );
    addDecor( h, 24, 330, "bench", 270 );
    addDecor( h, -34, 250, "picnic", 90 );
    h.m_wind = { 150, 3.0f, 0.3f };
    return h;
}

/**
 * @return hole 10, the master hole: a tee high above the valley, the castle on the far side; the fairway swings round a wood,
 *         the long drive flies over its golden tops into the meadow before the green
 */
HoleSpecS fallhoehe()
{
    HoleSpecS h = startHole( "Burgblick", "Castle View", 4, 3203,
                             { { 0, 0, 0, 34 }, { 8, 50, 0, 22 }, { 32, 110, 34, 11 }, { 60, 180, 72, 7.6f }, { 65, 230, 66, 7.0f },
                               { 36, 276, 34, 7.4f }, { -5, 307, 24, 8.0f }, { -29, 319, 0, 8.8f } }, 75.0f );
    h.m_altFairways = { { { { -20, 232 }, 26, 0 }, { { -26, 270 }, 30, 0 }, { { -28, 298 }, 24, 0 } } };
    shapeGreen( h, 12, 12.5f, -10, 0.14f, 150, { 0, 2 }, { -0.004f, -0.012f }, { { { 4, 4 }, 7, 0.16f }, { { -5, -4 }, 6, -0.10f } } );

    addPond( h, -72, 246, 23, 52, 5, 1.6f );   // the castle's ponds round the meadow
    addPond( h, 44, 262, 25, 9, 6, 1.4f );
    addBunker( h, -44, 298, 4.0f, 5.0f, 5 );
    addBunker( h, -47, 313, 4.5f, 5.5f, 5 );
    addBunker( h, -27, 341, 7, 3.4f, 5 );
    // The wood in the bend: thick, golden, right below the tee.
    h.m_forests.push_back( { { { 0, 112 }, { -2, 135 }, { 2, 170 }, { 8, 200 }, { 26, 230 }, { 4, 229 }, { -20, 229 } }, 58.0f, -1.0f, 6.0f, 0.04f, 18.0f } );
    forestAlong( h, 1, 46, 1, 5, 26.0f, 0.06f, 21.0f, 6.0f );
    addTrees( h, 26, 12, 5, 3, 0.0f, 16 );
    addTrees( h, -28, 16, 6, 4, 0.0f, 16 );
    addHill( h, -12, 418, 60, 16 );
    addDecor( h, 34, 24, "picnic", 250 );
    addDecor( h, -54, 337, "birdhouse", 180 );
    h.m_wind = { 80, 2.5f, 0.3f };
    makeMaster( h, { { 63, 210 } }, { { -24, 258 } }, { -64, 196 }, { 20, 196 },
                "Links um den Buchenwald herum, oder vom hohen Abschlag über die Wipfel auf die Wiese vor dem Grün.",
                "Left round the beech wood, or from the high tee over the treetops to the meadow before the green." );
    setMark( h, "castle", -12, 408, 180, 24 );
    return h;
}

/** @return hole 11: a short, narrow par 4 down an avenue of maples */
HoleSpecS ahornallee()
{
    HoleSpecS h = startHole( "Ahornallee", "Maple Avenue", 4, 3217,
                             { { 0, 0, 0, 10 }, { 0, 40, 0, 10 }, { 0, 75, 22, 10.5f }, { 6, 160, 22, 11 }, { 20, 240, 20, 11.5f },
                               { 34, 290, 16, 12 }, { 40, 312, 0, 12 } } );
    shapeGreen( h, 11, 12, 30, 0.12f, 80, { 1, 2 }, { -0.006f, -0.010f }, { { { 4, 3 }, 6, 0.14f } } );
    addBunker( h, 28, 330, 4.5f, 3.2f, 30 );
    addBunker( h, 52, 304, 4.2f, 3, 50 );
    addBunker( h, 18, 270, 4, 5, 25 );
    knolls( h );
    woods( h, 22, 22, 4, 5 );
    addDecor( h, -30, 120, "bench", 90 );
    addDecor( h, 58, 336, "birdhouse", 200 );
    h.m_wind = { 240, 2.5f, 0.25f };
    return h;
}

/** @return hole 12: a long par 3 over a brook in its ravine */
HoleSpecS pfifferling()
{
    HoleSpecS h = startHole( "Pfifferling", "Chanterelle", 3, 3229,
                             { { 0, 0, 0, 16 }, { 0, 50, 0, 9 }, { 0, 100, 0, 5 }, { 0, 125, 0, 5 }, { 3, 155, 20, 9 },
                               { 3, 180, 24, 12 }, { 3, 195, 0, 12.5f } } );
    shapeGreen( h, 12, 11, 5, 0.16f, 110, { 0, 2 }, { 0.006f, -0.016f }, { { { 5, 3 }, 7, 0.16f }, { { -4, -3 }, 5, -0.10f } } );
    h.m_streams = { { { { -60, 112 }, { 0, 108 }, { 60, 114 } }, 5.0f, 1.2f } };
    addHill( h, 0, 110, 26, -2.5f );
    addBunker( h, -13, 190, 5, 3.4f, -10 );
    addBunker( h, 14, 192, 4.5f, 3.2f, 10 );
    addBunker( h, 0, 212, 6, 2.6f, 0 );
    knolls( h );
    woods( h, 30, 30, 0, 3 );
    addDecor( h, 0, 110, "bridge", 90 );
    addDecor( h, 22, 30, "squirrels" );
    h.m_wind = { 70, 3.5f, 0.35f };
    return h;
}

/** @return hole 13: a par 5 in an S that crosses the brook twice's worth of valley once */
HoleSpecS hirschsprung()
{
    HoleSpecS h = startHole( "Hirschsprung", "Stag Leap", 5, 3241,
                             { { 0, 0, 0, 10 }, { 0, 40, 0, 10 }, { 0, 75, 28, 9 }, { 8, 150, 28, 7 }, { 30, 230, 26, 5 },
                               { 32, 275, 24, 4 }, { 34, 300, 0, 3 }, { 30, 328, 24, 4 }, { 8, 390, 24, 7 }, { -10, 440, 20, 10 },
                               { -14, 470, 0, 11 } } );
    shapeGreen( h, 12, 13, -20, 0.16f, 140, { 1, 2 }, { 0.008f, -0.012f }, { { { -4, 4 }, 7, 0.16f }, { { 5, -5 }, 6, -0.12f } } );
    h.m_streams = { { { { -40, 298 }, { 34, 301 }, { 110, 297 } }, 5.0f, 1.1f } };
    addHill( h, 34, 300, 24, -2.0f );
    addBunker( h, -24, 462, 5, 3.4f, -20 );
    addBunker( h, 2, 486, 6, 2.8f, 0 );
    addBunker( h, 8, 462, 4.2f, 3, 10 );
    addBunker( h, -12, 185, 4.5f, 9, -10 );
    knolls( h );
    woods( h, 30, 30, 0, 4, 7, 9 );
    addDecor( h, 34, 300, "bridge", 90 );
    addDecor( h, -34, 400, "squirrels" );
    h.m_wind = { 180, 3.5f, 0.35f };
    return h;
}

/** @return hole 14: an uphill dogleg right to a green on a ledge */
HoleSpecS nebelkante()
{
    HoleSpecS h = startHole( "Nebelkante", "Misty Edge", 4, 3253,
                             { { 0, 0, 0, 4 }, { 0, 40, 0, 5 }, { 0, 75, 26, 7 }, { -6, 160, 26, 11 }, { -30, 240, 24, 15 },
                               { -62, 300, 22, 19 }, { -80, 350, 18, 22 }, { -84, 375, 0, 23 } } );
    shapeGreen( h, 12, 12, -25, 0.16f, 20, { 0, 2 }, { 0.004f, -0.016f }, { { { 4, 4 }, 7, 0.16f }, { { -5, -3 }, 6, -0.10f } } );
    addBunker( h, -66, 348, 5.5f, 3.4f, -30 );
    addBunker( h, -96, 366, 4.5f, 3.2f, -50 );
    addBunker( h, -78, 396, 7, 2.6f, 0 );
    addBunker( h, 8, 210, 4.2f, 8, -20 );
    knolls( h );
    woods( h, 28, 28, 0, 4, 5, 6 );
    addTrees( h, -18, 300, 12, 9, 0.05f, 21 );
    addHill( h, -120, 300, 34, 3.0f );
    addDecor( h, -100, 340, "bench", 270 );
    h.m_wind = { 200, 3.0f, 0.3f };
    return h;
}

/** @return hole 15: a short par 4 with the mill pond tight on the right of the green */
HoleSpecS muehlrad()
{
    HoleSpecS h = startHole( "Mühlrad", "Mill Wheel", 4, 3263,
                             { { 0, 0, 0, 12 }, { 0, 40, 0, 11 }, { 0, 80, 26, 10 }, { 0, 170, 26, 8 }, { -4, 260, 22, 6.5f },
                               { -4, 310, 16, 6 }, { -2, 335, 0, 6 } } );
    shapeGreen( h, 11, 12, 0, 0.14f, 40, { 2, 2 }, { 0.006f, -0.010f }, { { { 4, 3 }, 6, 0.14f } } );
    addPond( h, -33, 308, 21, 28, 5, 1.8f );
    addBunker( h, 16, 328, 4.5f, 3.4f, 10 );
    addBunker( h, 8, 352, 6, 2.6f, 0 );
    addBunker( h, 14, 235, 4, 8, 0 );
    knolls( h );
    woods( h, 28, 28, 0, 6 );
    addDecor( h, -23, 296, "pond_bank", 270 );
    addDecor( h, -33, 312, "ducks" );
    addDecor( h, -28, 336, "bench", 90 );
    h.m_wind = { 280, 3.0f, 0.3f };
    return h;
}

/** @return hole 16: a short par 3 downhill to a green on the slope, with chestnuts around */
HoleSpecS kastanienhang()
{
    HoleSpecS h = startHole( "Kastanienhang", "Chestnut Slope", 3, 3271,
                             { { 0, 0, 0, 18 }, { 0, 50, 0, 12 }, { 0, 100, 18, 9 }, { -4, 150, 20, 8 }, { -4, 172, 0, 8 } } );
    shapeGreen( h, 12, 10, -10, 0.2f, 60, { 2, 2 }, { 0.006f, -0.012f }, { { { 4, 2 }, 6, 0.16f }, { { -5, -3 }, 5, -0.12f } } );
    addBunker( h, -18, 164, 5, 3.4f, -20 );
    addBunker( h, 12, 168, 4.5f, 3.2f, 20 );
    addBunker( h, -4, 148 - 24, 4, 3, 0 );
    knolls( h );
    woods( h, 26, 26, 0, 3 );
    addHill( h, 30, 120, 26, 2.5f );
    addTrees( h, 22, 112, 7, 4, 0.0f, 23 );   // the chestnuts
    addTrees( h, -24, 138, 7, 4, 0.0f, 23 );
    addDecor( h, 30, 60, "squirrels" );
    addDecor( h, -30, 40, "picnic", 120 );
    h.m_wind = { 130, 3.0f, 0.3f };
    return h;
}

/** @return hole 17: the long climb, a par 5 to a green high on the hill */
HoleSpecS herbstglut()
{
    HoleSpecS h = startHole( "Herbstglut", "Autumn Blaze", 5, 3283,
                             { { 0, 0, 0, 6 }, { 0, 40, 0, 6 }, { 0, 80, 28, 7 }, { 4, 180, 28, 9 }, { 14, 280, 26, 12 },
                               { 10, 370, 24, 16 }, { -8, 440, 22, 20 }, { -14, 485, 16, 22 }, { -14, 512, 0, 23 } } );
    shapeGreen( h, 13, 12, -5, 0.14f, 100, { 0, 2 }, { 0.004f, -0.016f }, { { { 5, 3 }, 7, 0.16f }, { { -5, -4 }, 6, -0.10f } } );
    addBunker( h, -28, 496, 5, 3.6f, -15 );
    addBunker( h, 2, 500, 4.5f, 3.2f, 10 );
    addBunker( h, -14, 536, 7, 2.8f, 0 );
    addBunker( h, 18, 220, 4.5f, 9, 0 );
    addBunker( h, 36, 360, 4, 8, 10 );
    knolls( h );
    woods( h, 30, 30, 0, 5, 6, 7 );
    addHill( h, -50, 250, 30, 2.5f );
    addDecor( h, 40, 140, "squirrels" );
    addDecor( h, 20, 520, "bench", 180 );
    h.m_wind = { 190, 4.0f, 0.4f };
    return h;
}

/** @return hole 18: the finale, down from a high tee to a green with the pond on its left */
HoleSpecS abendrot()
{
    HoleSpecS h = startHole( "Abendrot", "Evening Glow", 4, 3299,
                             { { 0, 0, 0, 22 }, { 0, 40, 0, 19 }, { 0, 80, 28, 15 }, { -4, 170, 28, 10 }, { -6, 260, 26, 7 },
                               { 2, 330, 22, 5 }, { 6, 388, 0, 5 } } );
    shapeGreen( h, 12, 12, 10, 0.14f, 150, { -2, 0 }, { -0.008f, -0.014f }, { { { 5, 4 }, 7, 0.16f }, { { -6, -3 }, 6, -0.10f } } );
    addPond( h, 34, 352, 19, 24, 10, 1.8f );
    addBunker( h, -16, 384, 5, 3.6f, -10 );
    addBunker( h, 8, 410, 6, 2.8f, 0 );
    addBunker( h, -26, 250, 4.5f, 9, -5 );
    addBunker( h, 24, 220, 4.5f, 9, 5 );
    knolls( h );
    woods( h, 29, 29, 0, 2, 4, 6 );
    addHill( h, -40, 400, 30, 2.0f );
    addDecor( h, 20, 352, "pond_bank", 90 );
    addDecor( h, 36, 360, "ducks" );
    addDecor( h, -30, 420, "bench", 120 );
    h.m_wind = { 190, 4.0f, 0.4f };
    return h;
}

/** @return the course */
CourseSpecS goldbuche()
{
    CourseSpecS c;
    c.m_id = "goldbuche";
    c.m_nameDe = "Goldbuche";
    c.m_nameEn = "Goldbuche";
    c.m_blurbDe = "Herbstwald im Hügelland: buntes Laub, tiefe Sonne, Schluchten, ein Mühlteich und Grüns auf Absätzen";
    c.m_blurbEn = "Autumn beech woods in rolling hills: golden leaves, a low sun, ravines, a mill pond and greens on ledges";
    c.m_mood = MoodE::EVENING;
    c.m_look.m_theme = ThemeE::AUTUMN;
    c.m_look.m_grassTint = { 236, 232, 190, 255 };
    c.m_look.m_foliageTint = { 255, 196, 120, 255 };
    c.m_look.m_skyTint = { 255, 226, 200, 255 };
    c.m_look.m_waterTint = { 232, 222, 200, 255 };
    c.m_look.m_conifers = 0.08f;
    c.m_look.m_mist = 0.12f;
    c.m_look.m_leafFall = 0.85f;
    c.m_look.m_sunHeight = 0.22f;
    c.m_order = 3;
    c.m_holes = { buchenauftakt(), tiefesTal(),   muehlteich(), rotbuchenkamm(), schluchtbach(),         eichhoernchenlichtung(),
                  pilzsucher(),    wildwechsel(), moosbank(),   fallhoehe(),     ahornallee(),           pfifferling(),
                  hirschsprung(),  nebelkante(),  muehlrad(),   kastanienhang(), herbstglut(),           abendrot() };
    return c;
}

const CourseRegistrarS g_goldbuche( &goldbuche );   ///< registers the course

}   // namespace

}   // namespace evergreen
