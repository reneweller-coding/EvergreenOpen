/**
 * @file Holes_Kirschgarten.cpp
 * @brief Kirschgarten: an orchard in spring, rows of blossoming cherry trees, garden ponds with jetties, a stream with
 *        little bridges (the sixth course, the hardest by precision: small greens, water near many of them).
 *
 * Hole coordinates as in Course.h: +z from the tee towards the green, +x is the player's left. The holes are written
 * with the helpers of HoleBuild.h.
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
 * @brief Plants the orchard: loose rows of cherry trees along both sides, with gaps (sight lines to ponds, greens and
 *        bridges) in which small groves stand instead.
 * @param[in,out] h      the hole
 * @param[in]     left   distance of the left row from the centre line (m)
 * @param[in]     right  distance of the right row from the centre line (m)
 * @param[in]     depth  how deep the planting is (m)
 * @param[in]     skipL  bit i set: no row on the left beside segment i (waypoint i to i + 1)
 * @param[in]     skipR  ... on the right
 * @param[in]     autoGaps  also leave a gap here and there; false: unbroken rows (an avenue)
 */
void orchard( HoleSpecS &h, float left, float right, float depth = 11.0f, unsigned skipL = 0, unsigned skipR = 0, bool autoGaps = true )
{
    const size_t n = h.m_fairway.size();
    for ( size_t i = 0; i + 1 < n; ++i )
        for ( int side = 1; side >= -1; side -= 2 )
        {
            const bool   leftSide = side > 0;
            unsigned     skip = leftSide ? skipL : skipR;
            const bool   keep = i == 0 || i + 2 == n;   // the tee's and the green's own stretch stay planted
            if ( autoGaps && !keep && ( ( i + h.m_seed / 10 + ( leftSide ? 0 : 1 ) ) % 3 ) == 1 ) skip |= 1u << i;
            const float off = leftSide ? left : right;
            if ( skip & ( 1u << i ) )
            {
                // A grove in the gap instead of the row.
                const Vector2 a = h.m_fairway[i].m_pos, b = h.m_fairway[i + 1].m_pos;
                Vector2       d = { b.x - a.x, b.y - a.y };
                const float   l = std::sqrt( d.x * d.x + d.y * d.y );
                d = { d.x / l, d.y / l };
                const Vector2 m = { ( a.x + b.x ) * 0.5f + d.y * side * ( off + 9.0f ), ( a.y + b.y ) * 0.5f - d.x * side * ( off + 9.0f ) };
                if ( !( skipL & skipR & ( 1u << i ) ) ) addTrees( h, m.x, m.y, 7.0f, 4, 0.0f, 9.0f );
                continue;
            }
            forestAlong( h, static_cast<float>( side ), off, i, i + 1, depth, 0.04f, 8.5f, 8.5f );
        }
}

/** @brief A clipped tree line like a hedge along part of one side. */
void hedge( HoleSpecS &h, float side, float offset, size_t from, size_t to )
{
    forestAlong( h, side, offset, from, to, 5.0f, 0.0f, 5.0f, 3.2f );
}

/** @brief Frames the green with blossom: a grove each side and a loose one behind, the front stays open. */
void bloomGreen( HoleSpecS &h, float spread = 15.0f, float behind = 14.0f )
{
    const std::vector<FairwayPointS> &f = h.m_fairway;
    Vector2     a = f.back().m_pos - f[f.size() - 2].m_pos;
    const float l = std::sqrt( a.x * a.x + a.y * a.y );
    a = { a.x / l, a.y / l };
    const Vector2 left = { a.y, -a.x };
    const Vector2 c = h.m_green.m_centre;
    const Vector2 p1 = c + a * ( behind * 0.3f ) + left * spread, p2 = c + a * ( behind * 0.6f ) - left * ( spread + 1.0f ),
                  p3 = c + a * ( behind + 6.0f ) + left * 2.0f;
    addTrees( h, p1.x, p1.y, 4.0f, 3, 0.0f, 9.0f );
    addTrees( h, p2.x, p2.y, 4.0f, 3, 0.0f, 9.0f );
    addTrees( h, p3.x, p3.y, 6.0f, 4, 0.0f, 10.0f );
}

/** @return hole 1: a wide straight opener between two rows of blossom */
HoleSpecS bluetenauftakt()
{
    HoleSpecS h = startHole( "Blütenauftakt", "Blossom Opening", 4, 501,
                             { { 0, 0, 0, 6.0f }, { 0, 40, 0, 6.0f }, { 0, 75, 32, 5.8f }, { 3, 170, 34, 5.4f },
                               { 4, 260, 30, 5.2f }, { 3, 310, 22, 5.0f }, { 3, 338, 0, 5.0f } } );
    shapeGreen( h, 10, 11, 5, 0.1f, 30, { 1, 2 }, { 0.004f, -0.010f }, { { { 4, -3 }, 7, 0.14f } } );
    addBunker( h, -14, 322, 4.5f, 3.4f, -15 );
    addBunker( h, 18, 330, 4.2f, 3.2f, 20 );
    addBunker( h, -22, 215, 4, 9, -5 );
    orchard( h, 26, 26 );
    addTrees( h, 38, 120, 9, 8, 0.0f, 9 );
    addHill( h, 34, 60, 28, 1.2f );
    addHill( h, -36, 190, 30, 1.4f );
    addDecor( h, 30, 330, "birdhouse", 200 );
    h.m_wind = { 70, 2.0f, 0.2f };
    bloomGreen( h );
    hedge( h, 1, 20, 3, 5 );
    addDecor( h, -30, 130, "picnic", 90 );
    addTrees( h, -34, 250, 7, 4, 0.0f, 9 );
    return h;
}

/** @return hole 2: a par 3 over the corner of a garden pond, the pond's jetty beside the tee shot */
HoleSpecS spiegelteich()
{
    HoleSpecS h = startHole( "Spiegelteich", "Mirror Pond", 3, 511,
                             { { 0, 0, 0, 7.0f }, { 0, 60, 0, 6.2f }, { 0, 128, 18, 5.4f }, { 2, 150, 0, 5.2f } }, 50.0f );
    shapeGreen( h, 9, 10, -10, 0.14f, 150, { -1, 1 }, { 0.006f, -0.010f }, { { { -3, 3 }, 6, 0.14f } } );
    addPond( h, 24, 118, 13, 22, 10 );
    addBunker( h, -13, 152, 4.4f, 3.4f, -20 );
    addBunker( h, 0, 168, 5, 3.2f, 0 );
    orchard( h, 24, 24, 11, 0b110 );
    addDecor( h, 30, 150, "pond_bank", 90 );
    addDecor( h, 28, 100, "ducks" );
    addDecor( h, -22, 140, "bench", 100 );
    h.m_wind = { 250, 2.0f, 0.2f };
    bloomGreen( h );
    return h;
}

/** @return hole 3: a dogleg right, the corner guarded by a grove and a bunker on the outside */
HoleSpecS bienensumm()
{
    HoleSpecS h = startHole( "Bienensumm", "Bee Hum", 4, 521,
                             { { 0, 0, 0, 6.5f }, { 0, 40, 0, 6.5f }, { 0, 75, 30, 6.3f }, { -4, 170, 32, 6.0f },
                               { -24, 255, 28, 5.6f }, { -44, 305, 22, 5.4f }, { -52, 338, 0, 5.4f } } );
    shapeGreen( h, 9.5f, 11, -30, 0.16f, 80, { 1, 2 }, { -0.006f, -0.010f }, { { { 3, 3 }, 6, 0.15f }, { { -4, -3 }, 5, -0.10f } } );
    addBunker( h, 4, 265, 4, 9, 20 );
    flankBunker( h, -9, -13, 4.5f, 3.2f );
    flankBunker( h, 8, 12, 4.5f, 3.2f );
    orchard( h, 25, 25 );
    addTrees( h, -52, 232, 11, 10, 0.0f, 9 );
    addHill( h, 40, 130, 30, 1.5f );
    addHill( h, -70, 320, 30, 1.2f );
    addDecor( h, -60, 280, "squirrels" );
    addDecor( h, 20, 4, "birdhouse", 90 );
    h.m_wind = { 160, 2.5f, 0.25f };
    bloomGreen( h );
    addTrees( h, 26, 230, 6, 4, 0.0f, 9 );
    return h;
}

/** @return hole 4: a par 5 down a narrow avenue of cherry trees */
HoleSpecS kirschallee()
{
    HoleSpecS h = startHole( "Kirschallee", "Cherry Avenue", 5, 531,
                             { { 0, 0, 0, 6.0f }, { 0, 40, 0, 6.0f }, { 0, 75, 28, 5.8f }, { 0, 170, 28, 5.6f },
                               { 2, 280, 26, 6.0f }, { 0, 380, 26, 6.6f }, { -2, 455, 22, 6.8f }, { -2, 515, 0, 6.8f } }, 46.0f );
    shapeGreen( h, 9, 12, 0, 0.1f, 100, { 0, 2 }, { 0.006f, -0.012f }, { { { 3, 4 }, 6, 0.15f } } );
    orchard( h, 22, 22, 7, 0, 0, false );
    addBunker( h, -14, 300, 3.6f, 8, -5 );
    addBunker( h, 15, 312, 3.6f, 8, 5 );
    addBunker( h, -12, 480, 4.5f, 4, -15 );
    addBunker( h, 11, 484, 4.5f, 4, 15 );
    addBunker( h, -2, 536, 6, 3.4f, 0 );
    addHill( h, 40, 220, 30, 1.4f );
    addHill( h, -42, 400, 30, 1.6f );
    addDecor( h, 24, 220, "bench", 90 );
    addDecor( h, -26, 520, "birdhouse", 150 );
    h.m_wind = { 20, 3.0f, 0.3f };
    bloomGreen( h );
    addDecor( h, -24, 320, "picnic", 90 );
    addTrees( h, 36, 150, 5, 3, 0.0f, 9 );
    return h;
}

/** @return hole 5: a short par 4 with a stream and a little bridge in front of the green */
HoleSpecS brueckenbach()
{
    HoleSpecS h = startHole( "Brückenbach", "Bridge Brook", 4, 541,
                             { { 0, 0, 0, 5.0f }, { 0, 40, 0, 5.0f }, { 0, 75, 30, 5.0f }, { 6, 160, 32, 4.8f },
                               { 8, 238, 28, 4.4f }, { 6, 264, 22, 4.2f }, { 4, 296, 0, 4.0f }, { 3, 314, 18, 4.2f },
                               { 2, 336, 0, 4.2f } } );
    shapeGreen( h, 9, 10, 0, 0.12f, 60, { 0, 2 }, { 0.004f, -0.010f }, { { { 3, -3 }, 6, 0.14f } } );
    h.m_streams = { { { { 70, 282 }, { 36, 289 }, { 5, 294 }, { -35, 297 }, { -72, 306 } }, 4.5f, 0.8f } };
    addBunker( h, -13, 332, 4.2f, 3.2f, -20 );
    addBunker( h, 14, 338, 4.2f, 3.2f, 20 );
    addBunker( h, 22, 200, 4, 9, 5 );
    orchard( h, 26, 26, 11, 0b1100000, 0b1100000 );
    h.m_path = { { 14, 270 }, { 10, 294 }, { 12, 320 } };
    addDecor( h, 5, 294, "bridge", 90 );
    addDecor( h, 40, 292, "heron", 90 );
    addHill( h, -40, 100, 30, 1.2f );
    h.m_wind = { 200, 2.5f, 0.25f };
    bloomGreen( h );
    hedge( h, 1, 15, 4, 6 );
    hedge( h, -1, 15, 4, 6 );
    return h;
}

/** @return hole 6: a long par 3 to a green framed by blossom, a pond on the right */
HoleSpecS rosaWolke()
{
    HoleSpecS h = startHole( "Rosa Wolke", "Pink Cloud", 3, 551,
                             { { 0, 0, 0, 8.0f }, { 0, 70, 0, 7.0f }, { 0, 150, 12, 6.4f }, { 3, 175, 0, 6.2f } }, 50.0f );
    shapeGreen( h, 9, 10.5f, 20, 0.18f, 40, { -1, 2 }, { 0.006f, -0.012f }, { { { 3, 2 }, 6, 0.16f }, { { -4, -3 }, 5, -0.10f } } );
    addPond( h, -30, 150, 11, 16, -10 );
    addBunker( h, 14, 168, 4.5f, 3.4f, 20 );
    addBunker( h, -6, 190, 5, 3.2f, -10 );
    addBunker( h, 8, 148, 3.4f, 3, 0 );
    orchard( h, 24, 24, 11, 0, 0b110 );
    addTrees( h, 30, 190, 10, 9, 0.0f, 9 );
    addTrees( h, -12, 210, 12, 10, 0.0f, 9 );
    addDecor( h, -38, 170, "pond_bank", 270 );
    addDecor( h, 22, 95, "picnic", 20 );
    h.m_wind = { 90, 3.0f, 0.3f };
    bloomGreen( h );
    return h;
}

/** @return hole 7: a left dogleg round a clipped hedge, a bunker on the elbow */
HoleSpecS heckenwinkel()
{
    HoleSpecS h = startHole( "Heckenwinkel", "Hedge Corner", 4, 561,
                             { { 0, 0, 0, 5.5f }, { 0, 40, 0, 5.5f }, { 0, 75, 30, 5.4f }, { 6, 170, 32, 5.2f },
                               { 32, 258, 28, 5.4f }, { 62, 310, 22, 5.8f }, { 74, 350, 0, 6.0f } } );
    shapeGreen( h, 9.5f, 10.5f, 45, 0.14f, 120, { -1, 1 }, { -0.008f, -0.010f }, { { { 3, 3 }, 6, 0.15f } } );
    hedge( h, 1, 17, 3, 5 );
    addBunker( h, 8, 262, 4.2f, 9, 35 );
    addBunker( h, 50, 296, 4.5f, 3.4f, 40 );
    flankBunker( h, -9, 13, 4.4f, 3.2f );
    flankBunker( h, 6, -12, 4.2f, 3.2f );
    orchard( h, 26, 26 );
    addTrees( h, 42, 218, 10, 10, 0.0f, 9 );
    addHill( h, -34, 220, 30, 1.8f );
    addDecor( h, 72, 320, "bench", 200 );
    addDecor( h, 28, 150, "squirrels" );
    h.m_wind = { 280, 3.0f, 0.3f };
    bloomGreen( h );
    hedge( h, -1, 17, 3, 5 );
    return h;
}

/** @return hole 8: a long par 4 climbing a gentle slope to a raised green */
HoleSpecS pfirsichhang()
{
    HoleSpecS h = startHole( "Pfirsichhang", "Peach Slope", 4, 571,
                             { { 0, 0, 0, 5.0f }, { 0, 40, 0, 5.0f }, { 0, 75, 30, 5.2f }, { -3, 170, 32, 6.4f },
                               { -4, 270, 30, 8.2f }, { 0, 350, 26, 9.8f }, { 2, 400, 0, 10.6f } } );
    shapeGreen( h, 9.5f, 10.5f, 0, 0.12f, 70, { 1, 2 }, { 0.0f, 0.012f }, { { { 3, 3 }, 6, 0.14f }, { { -4, -3 }, 5, -0.10f } } );
    flankBunker( h, -4, 12, 4.6f, 3.4f, 0.9f );
    flankBunker( h, -4, -12, 4.6f, 3.4f, 0.9f );
    addBunker( h, 22, 230, 4, 9, 5 );
    addBunker( h, -22, 300, 4, 8, -5 );
    orchard( h, 25, 25 );
    addHill( h, -42, 330, 30, 1.2f );
    addDecor( h, -24, 330, "bench", 200 );
    addDecor( h, 30, 410, "birdhouse", 180 );
    h.m_wind = { 120, 3.5f, 0.35f };
    bloomGreen( h );
    addDecor( h, 28, 130, "picnic", 270 );
    addTrees( h, 34, 300, 7, 4, 0.0f, 9 );
    addTrees( h, -30, 180, 6, 4, 0.0f, 9 );
    return h;
}

/** @return hole 9: a par 5 round a swan pond; the green sits behind another pond's lip */
HoleSpecS schwanenschleife()
{
    HoleSpecS h = startHole( "Schwanenschleife", "Swan Bend", 5, 581,
                             { { 0, 0, 0, 5.0f }, { 0, 40, 0, 5.0f }, { 0, 75, 30, 4.8f }, { -6, 190, 32, 4.4f },
                               { -18, 300, 30, 4.2f }, { -4, 400, 28, 4.4f }, { 24, 465, 24, 4.8f }, { 32, 495, 16, 5.0f },
                               { 36, 520, 0, 5.0f } } );
    shapeGreen( h, 9, 10.5f, -20, 0.14f, 20, { 2, 2 }, { 0.006f, -0.012f }, { { { -3, 3 }, 6, 0.14f } } );
    addPond( h, 24, 300, 14, 40, -5 );
    addPond( h, 8, 508, 10, 11, 0 );
    addBunker( h, -38, 300, 4, 9, -5 );
    addBunker( h, 22, 410, 4.5f, 8, 20 );
    addBunker( h, 24, 530, 4.4f, 3.4f, 20 );
    addBunker( h, 48, 508, 4, 3.4f, -30 );
    orchard( h, 26, 26, 11, 0b11000, 0 );
    addHill( h, -50, 130, 30, 1.4f );
    addHill( h, 60, 440, 30, 1.2f );
    addDecor( h, 30, 270, "ducks" );
    addDecor( h, 14, 330, "pond_bank", 90 );
    addDecor( h, 2, 504, "heron", 270 );
    h.m_wind = { 220, 3.0f, 0.3f };
    bloomGreen( h );
    return h;
}

/** @return hole 10: a straight par 4 with two bunkers in the landing zone */
HoleSpecS apfelbluete()
{
    HoleSpecS h = startHole( "Apfelblüte", "Apple Blossom", 4, 591,
                             { { 0, 0, 0, 7.0f }, { 0, 40, 0, 7.0f }, { 0, 75, 34, 6.8f }, { -3, 170, 36, 6.4f },
                               { -6, 260, 32, 6.2f }, { -6, 325, 22, 6.0f }, { -6, 354, 0, 6.0f } } );
    shapeGreen( h, 10, 10, -8, 0.12f, 130, { 2, 1 }, { 0.008f, -0.010f }, { { { -3, 3 }, 6, 0.15f }, { { 4, -3 }, 6, -0.10f } } );
    addBunker( h, -24, 226, 4, 9, -5 );
    addBunker( h, 18, 240, 4, 9, 5 );
    flankBunker( h, -9, -13, 4.4f, 3.2f );
    flankBunker( h, 6, 14, 4.4f, 3.2f );
    orchard( h, 27, 27 );
    addTrees( h, 40, 300, 9, 8, 0.0f, 9 );
    addHill( h, 38, 110, 30, 1.4f );
    addHill( h, -44, 300, 30, 1.2f );
    addDecor( h, 24, 340, "picnic", 70 );
    h.m_wind = { 30, 2.5f, 0.25f };
    bloomGreen( h );
    addTrees( h, -38, 130, 7, 4, 0.0f, 9 );
    hedge( h, 1, 17, 3, 5 );
    return h;
}

/** @return hole 11: a gentle S-bend along a gravel path, a pond to the right of the green */
HoleSpecS gaertnerpfad()
{
    HoleSpecS h = startHole( "Gärtnerpfad", "Gardener's Path", 4, 601,
                             { { 0, 0, 0, 6.0f }, { 0, 40, 0, 6.0f }, { 0, 75, 30, 6.0f }, { 10, 170, 30, 5.8f },
                               { 14, 260, 28, 5.6f }, { 0, 340, 24, 5.4f }, { -6, 392, 0, 5.2f } } );
    shapeGreen( h, 9.5f, 10, 10, 0.16f, 100, { 2, 1 }, { 0.006f, -0.010f }, { { { -3, -2 }, 6, 0.15f } } );
    addPond( h, -33, 372, 9, 14, -10 );
    addBunker( h, -20, 276, 4, 8, -10 );
    addBunker( h, 28, 240, 4, 8, 10 );
    addBunker( h, 12, 400, 4.6f, 3.4f, 20 );
    flankBunker( h, -10, 10, 4.2f, 3.2f );
    orchard( h, 25, 25, 11, 0, 0b100000 );
    pathAlong( h, 21, 0, 6 );
    addHill( h, -40, 150, 30, 1.4f );
    addDecor( h, -42, 395, "pond_bank", 270 );
    addDecor( h, 22, 100, "bench", 90 );
    h.m_wind = { 250, 3.0f, 0.3f };
    bloomGreen( h );
    hedge( h, -1, 17, 1, 3 );
    return h;
}

/** @return hole 12: a par 3 straight over a pond with a jetty */
HoleSpecS stegtuempel()
{
    HoleSpecS h = startHole( "Stegtümpel", "Jetty Pool", 3, 611,
                             { { 0, 0, 0, 6.0f }, { 0, 60, 0, 5.6f }, { 0, 140, 12, 5.2f }, { 0, 165, 0, 5.2f } }, 54.0f );
    shapeGreen( h, 9.5f, 9, 0, 0.14f, 110, { 0, 2 }, { 0.004f, -0.010f }, { { { 4, -3 }, 6, 0.12f }, { { -5, 4 }, 5, -0.07f } } );
    addPond( h, 0, 100, 26, 24, 0 );
    addBunker( h, -14, 164, 4.4f, 3.4f, -20 );
    addBunker( h, 14, 168, 4.4f, 3.4f, 20 );
    addBunker( h, 0, 184, 5.5f, 3, 0 );
    orchard( h, 30, 30, 11, 0b110, 0b110 );
    addDecor( h, 20, 88, "pond_bank", 90 );
    addDecor( h, -18, 110, "ducks" );
    addDecor( h, -24, 20, "bench", 80 );
    h.m_wind = { 200, 2.5f, 0.25f };
    bloomGreen( h );
    return h;
}

/** @return hole 13: the long par 5 with a stream and a bridge across the second shot */
HoleSpecS honigweg()
{
    HoleSpecS h = startHole( "Honigweg", "Honey Lane", 5, 621,
                             { { 0, 0, 0, 6.0f }, { 0, 40, 0, 6.0f }, { 0, 75, 32, 5.9f }, { 4, 190, 34, 5.6f },
                               { 8, 290, 30, 5.2f }, { 8, 322, 24, 4.8f }, { 6, 342, 0, 4.6f }, { 4, 366, 24, 4.8f },
                               { -2, 440, 26, 5.0f }, { -6, 508, 20, 5.2f }, { -6, 534, 0, 5.2f } } );
    shapeGreen( h, 9, 11, -5, 0.14f, 50, { 1, 2 }, { 0.006f, -0.012f }, { { { -3, 3 }, 6, 0.15f } } );
    h.m_streams = { { { { 74, 332 }, { 34, 339 }, { 6, 343 }, { -40, 347 }, { -80, 354 } }, 4.5f, 0.8f } };
    addBunker( h, -24, 230, 4, 9, -5 );
    addBunker( h, 22, 280, 4, 8, 5 );
    addBunker( h, 20, 450, 4, 8, 10 );
    flankBunker( h, -10, -13, 4.4f, 3.3f );
    flankBunker( h, -6, 13, 4.4f, 3.3f );
    orchard( h, 26, 26, 11, 0b1100000, 0b1100000 );
    addHill( h, 48, 150, 30, 1.4f );
    addHill( h, -50, 420, 30, 1.2f );
    addDecor( h, 6, 343, "bridge", 90 );
    addDecor( h, 44, 340, "heron", 90 );
    addDecor( h, 30, 470, "picnic", 150 );
    h.m_wind = { 150, 3.5f, 0.35f };
    bloomGreen( h );
    hedge( h, 1, 17, 4, 6 );
    hedge( h, -1, 17, 4, 6 );
    return h;
}

/** @return hole 14: a short, narrow par 4 to a small green with a pond behind it */
HoleSpecS windspiel()
{
    HoleSpecS h = startHole( "Windspiel", "Wind Chime", 4, 631,
                             { { 0, 0, 0, 8.0f }, { 0, 40, 0, 8.0f }, { 0, 75, 26, 7.8f }, { -4, 170, 26, 7.2f },
                               { -6, 260, 22, 6.8f }, { -6, 296, 14, 6.6f }, { -6, 322, 0, 6.6f } }, 46.0f );
    shapeGreen( h, 8, 9, 0, 0.12f, 20, { 0, 0 }, { 0.004f, -0.010f }, { { { 2, 2 }, 5, 0.14f } } );
    addPond( h, -6, 353, 16, 8, 0 );
    addBunker( h, -17, 316, 4, 3.4f, -20 );
    addBunker( h, 5, 304, 3.6f, 2.8f, 10 );
    addBunker( h, -2, 224, 4, 8, 0 );
    orchard( h, 22, 22, 11 );
    hedge( h, 1, 14, 2, 4 );
    addDecor( h, 12, 352, "pond_bank", 90 );
    addDecor( h, 26, 300, "birdhouse", 180 );
    h.m_wind = { 300, 4.0f, 0.4f };
    bloomGreen( h );
    addTrees( h, 26, 200, 6, 4, 0.0f, 9 );
    return h;
}

/** @return hole 15: a right dogleg; a pond on the inside of the bend tempts the brave */
HoleSpecS taubenschlag()
{
    HoleSpecS h = startHole( "Taubenschlag", "Dovecote", 4, 641,
                             { { 0, 0, 0, 6.0f }, { 0, 40, 0, 6.0f }, { 0, 75, 30, 6.0f }, { -2, 180, 32, 5.8f },
                               { -30, 265, 28, 5.4f }, { -64, 320, 24, 5.2f }, { -84, 360, 0, 5.2f } } );
    shapeGreen( h, 9.5f, 10, -40, 0.15f, 90, { 1, 1 }, { -0.010f, -0.008f }, { { { 3, 2 }, 6, 0.15f }, { { -4, -3 }, 5, -0.10f } } );
    addPond( h, -58, 250, 13, 20, -20 );
    addBunker( h, 12, 270, 4, 9, 25 );
    flankBunker( h, -9, 13, 4.4f, 3.2f );
    flankBunker( h, 8, -12, 4.4f, 3.2f );
    orchard( h, 25, 25, 11, 0, 0b11000 );
    addHill( h, 40, 120, 30, 1.3f );
    addHill( h, -30, 380, 30, 1.2f );
    addDecor( h, -48, 280, "pond_bank", 180 );
    addDecor( h, -62, 222, "ducks" );
    addDecor( h, -100, 340, "birdhouse", 90 );
    h.m_wind = { 100, 3.0f, 0.3f };
    bloomGreen( h );
    hedge( h, 1, 17, 3, 5 );
    return h;
}

/**
 * @return hole 16, the master hole: a par 3 to a green on a peninsula in the swan pond; a lawn on the right leads round the
 *         water to its neck
 */
HoleSpecS lilienteich()
{
    HoleSpecS h = startHole( "Schwanenhals", "Swan's Neck", 3, 651,
                             { { 0, 0, 0, 13.0f }, { 0, 50, 0, 9.0f }, { 2, 110, 0, 5.6f }, { 4, 148, 18, 5.4f }, { 5, 164, 0, 5.4f } }, 56.0f );
    h.m_altFairways = { { { { -32, 116 }, 20, 0 }, { { -37, 145 }, 26, 0 }, { { -31, 166 }, 24, 0 }, { { -12, 170 }, 14, 0 } } };
    shapeGreen( h, 11.0f, 12.5f, 0, 0.12f, 160, { 0, 1 }, { 0.0f, -0.012f }, { { { 3, 2 }, 5, 0.14f } } );
    addPond( h, 14, 108, 34, 41, 0 );
    addPond( h, 28, 160, 9.5f, 34, 0 );
    addPond( h, 14, 192, 26, 12, -4 );
    addPond( h, -11, 140, 10.8f, 10.2f, 0 );
    addBunker( h, -13, 178, 4.4f, 3.6f, -20 );
    orchard( h, 34, 48, 11, 0b1110, 0b1100 );
    addDecor( h, -22, 96, "pond_bank", 90 );
    addDecor( h, 24, 96, "ducks" );
    addDecor( h, -24, 20, "bench", 80 );
    h.m_wind = { 70, 2.0f, 0.2f };
    addTrees( h, 26, 4, 4, 3, 0.0f, 9 );
    addTrees( h, -30, 186, 7, 5, 0.0f, 10 );
    addTrees( h, 10, 222, 12, 8, 0.0f, 10 );
    makeMaster( h, { { -38, 146 } }, { { 5, 164 } }, { -14, 128 }, { 60, 128 },
                "Meisterloch: rechts über den Rasen oder über den Schwanenteich?",
                "Master hole: by the lawn on the right or over the swan pond?" );
    setMark( h, "gardenbridge", 28, 158, 8, 11 );
    addClearing( h, 12, 46, 15 );
    addClearing( h, 26, 66, 13 );
    return h;
}

/** @return hole 17: the longest par 4, a stream cuts across before the green */
HoleSpecS mostmuehle()
{
    HoleSpecS h = startHole( "Mostmühle", "Cider Mill", 4, 661,
                             { { 0, 0, 0, 5.0f }, { 0, 40, 0, 5.0f }, { 0, 75, 30, 5.0f }, { -3, 175, 32, 4.8f },
                               { -8, 275, 30, 4.4f }, { -2, 332, 24, 4.2f }, { 0, 358, 0, 4.2f }, { 0, 378, 20, 4.2f },
                               { 0, 404, 0, 4.2f } } );
    shapeGreen( h, 9.5f, 10, 0, 0.14f, 70, { 0, 2 }, { 0.004f, -0.010f }, { { { -3, 3 }, 6, 0.15f }, { { 4, -3 }, 5, -0.10f } } );
    h.m_streams = { { { { 70, 352 }, { 34, 357 }, { 4, 359 }, { -34, 357 }, { -70, 349 } }, 4.5f, 0.8f } };
    addBunker( h, -14, 402, 4.4f, 3.4f, -20 );
    addBunker( h, 15, 408, 4.4f, 3.4f, 20 );
    addBunker( h, 22, 236, 4, 9, 5 );
    addBunker( h, -28, 300, 4, 8, -5 );
    orchard( h, 25, 25, 11, 0b1100000, 0b1100000 );
    addHill( h, 40, 150, 30, 1.3f );
    addHill( h, -42, 60, 30, 1.2f );
    addDecor( h, 0, 358, "bridge", 90 );
    addDecor( h, 40, 366, "heron", 90 );
    addDecor( h, -30, 410, "bench", 160 );
    h.m_wind = { 210, 3.5f, 0.35f };
    bloomGreen( h );
    hedge( h, 1, 16, 4, 6 );
    hedge( h, -1, 16, 4, 6 );
    return h;
}

/** @return hole 18: the finale, a par 4 whose green lies by a pond on the right under falling petals */
HoleSpecS bluetenregen()
{
    HoleSpecS h = startHole( "Blütenregen", "Petal Shower", 4, 671,
                             { { 0, 0, 0, 6.0f }, { 0, 40, 0, 6.0f }, { 0, 75, 32, 5.8f }, { 4, 170, 34, 5.6f },
                               { 10, 260, 30, 5.2f }, { 4, 340, 24, 5.0f }, { -6, 395, 0, 5.0f } } );
    shapeGreen( h, 9.5f, 10.5f, 10, 0.16f, 140, { 2, 1 }, { -0.008f, -0.010f }, { { { 3, 3 }, 6, 0.15f }, { { -4, -3 }, 5, -0.10f } } );
    addPond( h, -35, 388, 13, 16, -10 );
    addBunker( h, 12, 392, 4.4f, 3.6f, 20 );
    addBunker( h, -6, 418, 5.4f, 3, 0 );
    addBunker( h, 24, 238, 4, 9, 5 );
    addBunker( h, -22, 330, 4, 8, -5 );
    orchard( h, 26, 26, 11, 0, 0b100000 );
    addHill( h, -44, 160, 30, 1.4f );
    addHill( h, 50, 360, 30, 1.2f );
    addDecor( h, -48, 410, "pond_bank", 270 );
    addDecor( h, 28, 420, "bench", 200 );
    addDecor( h, 34, 360, "picnic", 120 );
    h.m_wind = { 180, 3.5f, 0.35f };
    bloomGreen( h );
    return h;
}

/** @return the course */
CourseSpecS kirschgarten()
{
    CourseSpecS c;
    c.m_id = "kirschgarten";
    c.m_nameDe = "Kirschgarten";
    c.m_nameEn = "Kirschgarten";
    c.m_blurbDe = "Ein Obstgarten im Frühling: blühende Kirschbäume, Gartenteiche mit Stegen und kleine Brücken. Kleine Grüns, viel Wasser - der Platz für Präzision.";
    c.m_blurbEn = "An orchard in spring: blossoming cherry trees, garden ponds with jetties and little bridges. Small greens, much water - the course for precision.";
    c.m_mood = MoodE::MORNING;
    c.m_look.m_theme = ThemeE::ORCHARD;
    c.m_look.m_grassTint = { 244, 255, 238, 255 };
    c.m_look.m_foliageTint = { 255, 226, 238, 255 };
    c.m_look.m_skyTint = { 246, 244, 255, 255 };
    c.m_look.m_conifers = 0.05f;
    c.m_look.m_mist = 0.12f;
    c.m_look.m_leafFall = 0.85f;
    c.m_order = 5;
    c.m_holes = { bluetenauftakt(), spiegelteich(), bienensumm(),  kirschallee(),    brueckenbach(), rosaWolke(),
                  heckenwinkel(),   pfirsichhang(), schwanenschleife(), apfelbluete(), gaertnerpfad(), stegtuempel(),
                  honigweg(),       windspiel(),    taubenschlag(), lilienteich(),   mostmuehle(),   bluetenregen() };
    // Ponds and brooks in shallow hollows with low banks: the water shows from the tee and the approach, not only from above.
    for ( HoleSpecS &h : c.m_holes )
        if ( !h.m_ponds.empty() || !h.m_streams.empty() )
        {
            h.m_banks = 0.02f;
            if ( h.m_par == 3 ) h.m_tees[0].m_raise = 1.2f;   // a little height over the water
            for ( PondS &p : h.m_ponds ) p.m_depth = std::min( p.m_depth, 1.4f );
        }
    return c;
}

const CourseRegistrarS g_kirschgarten( &kirschgarten );   ///< registers the course

}   // namespace

}   // namespace evergreen
