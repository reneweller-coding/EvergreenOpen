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

namespace evergreen
{

namespace
{

/** @return hole 1: a short par 3 from a raised tee over a pond to a green guarded by three bunkers */
HoleSpecS lindenteich()
{
    HoleSpecS h;
    h.m_nameDe = "Lindenteich";
    h.m_nameEn = "Linden Pond";
    h.m_par = 3;
    h.m_seed = 11;
    h.m_tees = { { { 0.0f, 0.0f }, 0.5f, { 7.0f, 9.0f } } };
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
    h.m_forests = { { { { 50, -20 }, { 54, 80 }, { 50, 200 } }, 30, 1, 6.5f, 0.25f, 17 },
                    { { { -48, -20 }, { -50, 90 }, { -46, 200 } }, 30, -1, 6.5f, 0.35f, 17 } };
    h.m_hills = { { { -32, 118 }, 40, 2.5f }, { { 30, 28 }, 30, 1.8f }, { { 25, 175 }, 30, 2.0f } };
    h.m_path = { { -9, 6 }, { -24, 50 }, { -28, 110 }, { -22, 150 }, { -20, 190 } };
    h.m_decor = { { { -9, -6 }, "bench", 20 }, { { -20, 72 }, "pond_bank", 90 }, { { 24, 82 }, "ducks", 0 }, { { 24, 160 }, "birdhouse", 200 } };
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
    h.m_treeGroups = { { { -36, 206 }, 13, 11, 0.5f, 20 }, { { 30, 60 }, 10, 5, 0.3f, 14 } };
    h.m_forests = { { { { 42, -20 }, { 44, 120 }, { 40, 220 }, { 12, 290 }, { -40, 350 }, { -110, 372 } }, 34, 1, 6.0f, 0.4f, 18 },
                    { { { -38, -20 }, { -40, 140 }, { -55, 205 }, { -105, 262 }, { -150, 290 } }, 34, -1, 6.0f, 0.4f, 18 } };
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
    h.m_forests = { { { { 75, -30 }, { 76, 300 }, { 48, 420 }, { 34, 520 } }, 30, 1, 6.5f, 0.3f, 18 },
                    { { { -42, -30 }, { -46, 250 }, { -56, 400 }, { -40, 520 } }, 30, -1, 6.5f, 0.35f, 18 } };
    h.m_hills = { { { -36, 180 }, 40, 3.0f }, { { 30, 430 }, 30, 2.0f }, { { 20, 20 }, 30, 1.5f } };
    h.m_path = { { -10, 6 }, { -22, 100 }, { -25, 220 }, { -28, 330 }, { -22, 420 }, { -18, 470 } };
    h.m_decor = { { { -9, -6 }, "bench", 20 }, { { 44, 200 }, "heron", 270 }, { { -4, 352 }, "bridge", 90 }, { { 20, 470 }, "birdhouse", 180 } };
    h.m_wind = { 160, 4.0f, 0.4f };
    h.m_bounds = 60;
    h.m_banks = 0.05f;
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
    c.m_holes = { lindenteich(), waldknick(), bachlauf() };
    return c;
}

const CourseRegistrarS g_lindenhain( &lindenhain );   ///< registers the course

}   // namespace

}   // namespace evergreen
