/**
 * @file Holes_Silbersee.cpp
 * @brief Silbersee: lakes in a conifer forest, much water, an island green, morning mist (the second course).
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

/** @brief Dresses a hole for the lake country: conifers all round, both sides. */
void conifers( HoleSpecS &h, float left, float right, float depth = 30.0f )
{
    forestAlong( h, 1, left, 0, h.m_fairway.size() - 1, depth, 0.85f, 21.0f, 6.0f );
    forestAlong( h, -1, right, 0, h.m_fairway.size() - 1, depth, 0.85f, 21.0f, 6.0f );
}

/** @return hole 1: a straight opener with a small lake to the left */
HoleSpecS nebelsteg()
{
    HoleSpecS h = startHole( "Nebelsteg", "Mist Pier", 4, 301,
                             { { 0, 0, 0, 10.0f }, { 0, 40, 0, 10.0f }, { 0, 72, 34, 9.6f }, { -3, 170, 36, 9.3f },
                               { -6, 260, 34, 9.0f }, { -4, 310, 24, 9.0f }, { -4, 345, 0, 9.0f } } );
    shapeGreen( h, 12, 13, 0, 0.1f, 40, { 2, 2 }, { 0.004f, -0.010f }, { { { 5, 3 }, 7, 0.14f } } );
    addPond( h, 52, 205, 20, 36, 10 );
    addBunker( h, -16, 332, 5, 3.5f, -15 );
    addBunker( h, 10, 330, 4.5f, 3.2f, 20 );
    conifers( h, 44, 44 );
    addTrees( h, -36, 150, 12, 8, 0.9f, 20 );
    addDecor( h, 40, 245, "ducks" );
    addDecor( h, 30, 170, "pond_bank", 90 );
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
    conifers( h, 60, 60 );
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
    addPond( h, 62, 196, 22, 34, -20 );
    flankBunker( h, -9, -14, 5, 3.4f );
    flankBunker( h, 12, 8, 5, 3 );
    conifers( h, 40, 40 );
    addTrees( h, 100, 270, 12, 8, 0.9f, 20 );
    addDecor( h, 52, 160, "heron", 200 );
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
    addPond( h, 52, 250, 14, 36, 5 );
    addPond( h, -54, 300, 14, 32, -5 );
    addBunker( h, 24, 400, 4.5f, 9, 5 );
    flankBunker( h, -10, -14, 5, 3.4f );
    flankBunker( h, -10, 14, 5, 3.4f );
    conifers( h, 44, 44 );
    addDecor( h, 38, 290, "ducks" );
    addDecor( h, -40, 236, "pond_bank", 270 );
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
    addPond( h, -50, 250, 16, 120, -3 );
    addBunker( h, 24, 220, 4.5f, 9, 5 );
    addBunker( h, 12, 392, 5, 3.5f, 20 );
    conifers( h, 42, 62 );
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
    conifers( h, 40, 40 );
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
    conifers( h, 30, 30, 34 );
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
    conifers( h, 44, 44 );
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
    conifers( h, 44, 44 );
    addDecor( h, -24, 330, "ducks" );
    addDecor( h, -34, 366, "pond_bank", 270 );
    addDecor( h, 40, 398, "bench", 180 );
    h.m_wind = { 20, 3.0f, 0.3f };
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
    c.m_holes = { nebelsteg(), inselgruen(), birkenbucht(), engpass(), steinufer(), seeblick(), tannenkorridor(), muehlbach(), morgenrot() };
    return c;
}

const CourseRegistrarS g_silbersee( &silbersee );   ///< registers the course

}   // namespace

}   // namespace evergreen
