/**
 * @file MasterMarks.cpp
 * @brief What stands on a master hole (Master.h): the wooden board at the tee with a small relief of the hole and both
 *        ways on it, and the hole's landmark: a round temple, a boathouse, a beached cutter, a castle, a chapel, a
 *        garden bridge, a windmill whose sails turn, a tower in the vines. Built from coloured triangles, no textures; the windows light up
 *        at dusk. The landmarks stand out of play; what a stray ball could reach is solid (masterObstacles()).
 * @author Rene Weller
 */
#include "Critters.h"
#include "Decor.h"
#include "Master.h"
#include "MathUtil.h"
#include "MeshBuilder.h"
#include "Season.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace evergreen
{

namespace
{

const Color Snow = { 230, 236, 244, 255 };    ///< on the roofs in winter
const Color Lit = { 255, 204, 124, 250 };     ///< a window (LitModeE::LAMP: dark by day, warm at dusk)
const Color Beam = { 118, 82, 56, 255 };      ///< dark wood
const Color Plank = { 178, 128, 84, 255 };    ///< wood
const Color Stone = { 186, 178, 162, 255 };   ///< grey stone
const Color White = { 242, 238, 226, 255 };   ///< plaster

/** @brief The parts of a landmark in its own frame: x to the right, z out of its front, y up from the ground. */
struct KitS
{
    MeshBuilder m_mb;               ///< the solid parts
    MeshBuilder m_glass;            ///< the windows
    MeshBuilder m_sails;            ///< what turns (the windmill), about its hub
    Vector3     m_hub{};            ///< ... where that is
    Rng         m_rng{ 4711 };      ///< for the stones' shades
    bool        m_winter = false;   ///< snow on the roofs

    /** @brief A box along the axes: middle, half extents, turned about y. */
    void box( Vector3 c, Vector3 h, Color col, float yaw = 0.0f )
    {
        const float s = std::sin( yaw ), k = std::cos( yaw );
        m_mb.box( c, Vector3{ k, 0, -s } * h.x, { 0, h.y, 0 }, Vector3{ s, 0, k } * h.z, col );
    }

    /** @return the colour with a little shade of its own */
    Color shade( Color c, float by = 0.06f ) { return scaleColor( c, m_rng.range( 1.0f - by, 1.0f + by ) ); }

    /** @brief A wall of courses of stones (or planks): a quad from a to b, h high, seen from the right of a → b. */
    void courses( Vector3 a, Vector3 b, float h, int rows, int cols, Color col, float by = 0.06f )
    {
        const Vector3 up = { 0, h / static_cast<float>( rows ), 0 };
        for ( int j = 0; j < rows; ++j )
            for ( int i = 0; i < cols; ++i )
            {
                const float   n = static_cast<float>( cols ), o = j % 2 ? 0.5f : 0.0f;
                const Vector3 p = Vector3Lerp( a, b, std::max( 0.0f, ( static_cast<float>( i ) - o ) / n ) ) +
                                  up * static_cast<float>( j );
                const Vector3 q = Vector3Lerp( a, b, i == cols - 1 ? 1.0f : ( static_cast<float>( i + 1 ) - o ) / n ) +
                                  up * static_cast<float>( j );
                m_mb.quad( p, q, q + up, p + up, shade( col, by ) );
            }
    }

    /** @brief Four walls of courses round a middle, from y up. */
    void walls( Vector3 c, float hx, float hz, float h, int rows, int cols, Color col, float by = 0.06f )
    {
        const Vector3 p[4] = { { c.x - hx, c.y, c.z + hz },
                               { c.x + hx, c.y, c.z + hz },
                               { c.x + hx, c.y, c.z - hz },
                               { c.x - hx, c.y, c.z - hz } };
        for ( int k = 0; k < 4; ++k )
        {
            const float len = k % 2 ? hz : hx;
            courses( p[k], p[( k + 1 ) % 4], h, rows,
                     std::max( 1, static_cast<int>( cols * len / std::max( hx, hz ) + 0.5f ) ), col, by );
        }
    }

    /** @brief A shape turned on a lathe: radius and height from below up, a colour from each point to the next. */
    void turned( Vector3 c, const std::vector<Vector2> &line, const std::vector<Color> &cols, int sides,
                 float by = 0.0f )
    {
        for ( size_t k = 0; k + 1 < line.size(); ++k )
        {
            const Vector2 a = line[k], b = line[k + 1];
            const Vector2 n2 = Vector2Normalize( { b.y - a.y, a.x - b.x } );
            for ( int i = 0; i < sides; ++i )
            {
                const Color   col = by > 0.0f ? shade( cols[k % cols.size()], by ) : cols[k % cols.size()];
                const float   a0 = 2.0f * Pi * static_cast<float>( i ) / static_cast<float>( sides ),
                              a1 = 2.0f * Pi * static_cast<float>( i + 1 ) / static_cast<float>( sides );
                const Vector3 d0 = { std::sin( a0 ), 0, std::cos( a0 ) }, d1 = { std::sin( a1 ), 0, std::cos( a1 ) };
                const Vector3 n0 = Vector3Normalize( d0 * n2.x + Vector3{ 0, n2.y, 0 } ),
                              n1 = Vector3Normalize( d1 * n2.x + Vector3{ 0, n2.y, 0 } );
                const Vector3 p00 = c + d0 * a.x + Vector3{ 0, a.y, 0 }, p10 = c + d1 * a.x + Vector3{ 0, a.y, 0 };
                const Vector3 p01 = c + d0 * b.x + Vector3{ 0, b.y, 0 }, p11 = c + d1 * b.x + Vector3{ 0, b.y, 0 };
                m_mb.vertex( p00, n0, col ), m_mb.vertex( p10, n1, col ), m_mb.vertex( p11, n1, col );
                m_mb.vertex( p00, n0, col ), m_mb.vertex( p11, n1, col ), m_mb.vertex( p01, n0, col );
            }
        }
    }

    /** @brief A round, pointed roof with rows of tiles. */
    void spire( Vector3 c, float r, float h, int rows, int sides, Color a, Color b )
    {
        if ( m_winter ) a = mixColor( a, Snow, 0.86f ), b = mixColor( b, Snow, 0.80f );
        std::vector<Vector2> line;
        std::vector<Color>   cols;
        for ( int k = 0; k <= rows; ++k )
        {
            const float t = static_cast<float>( k ) / static_cast<float>( rows );
            line.push_back(
                { r * ( 1.0f - t ) * ( 1.0f + 0.12f * ( 1.0f - t ) ), h * t } );   // a little flare at the eaves
            cols.push_back( k % 2 ? a : b );
        }
        turned( c, line, cols, sides, 0.05f );
        turned( c, { { 0.0f, 0.02f }, { line[0].x, 0.0f } }, { scaleColor( Beam, 0.8f ) }, sides );   // its underside
    }

    /** @brief A saddle roof, its ridge along z: middle of the eaves' height, half extents, height, how far it hangs over. */
    void saddle( Vector3 c, float hx, float hz, float h, float over, Color a, Color b, int rows = 7 )
    {
        if ( m_winter ) a = mixColor( a, Snow, 0.86f ), b = mixColor( b, Snow, 0.78f );
        const float   t = over / hx, zb = c.z - hz - over * 0.8f, zf = c.z + hz + over * 0.8f;
        const Vector3 ridge = { c.x, c.y + h, 0 };
        for ( float sd : { -1.0f, 1.0f } )
        {
            const Vector3 eave = { c.x + sd * ( hx + over ), c.y - h * t, 0 };
            for ( int k = 0; k < rows; ++k )
                for ( int i = 0; i < 6; ++i )
                {
                    const float   u0 = static_cast<float>( k ) / static_cast<float>( rows ),
                                  u1 = static_cast<float>( k + 1 ) / static_cast<float>( rows );
                    const float   z0 = lerpf( zb, zf, static_cast<float>( i ) / 6.0f ),
                                  z1 = lerpf( zb, zf, static_cast<float>( i + 1 ) / 6.0f );
                    const Vector3 lo = Vector3Lerp( eave, ridge, u0 ) + Vector3{ 0, 0.10f, 0 },
                                  hi = Vector3Lerp( eave, ridge, u1 ) + Vector3{ 0, 0.06f, 0 };
                    const Vector3 p0 = { lo.x, lo.y, z0 }, p1 = { lo.x, lo.y, z1 }, q0 = { hi.x, hi.y, z0 },
                                  q1 = { hi.x, hi.y, z1 };
                    const Color   col = shade( k % 2 ? a : b, 0.04f );
                    if ( sd > 0.0f )
                        m_mb.quad( p1, p0, q0, q1, col );
                    else
                        m_mb.quad( p0, p1, q1, q0, col );
                    const Vector3 step = { 0, 0.09f, 0 };   // the row's edge over the one below
                    if ( sd > 0.0f )
                        m_mb.quad( p1 - step, p0 - step, p0, p1, scaleColor( col, 0.8f ) );
                    else
                        m_mb.quad( p0 - step, p1 - step, p1, p0, scaleColor( col, 0.8f ) );
                }
            // the underside and the edges
            const Vector3 e0 = { eave.x, eave.y, zb }, e1 = { eave.x, eave.y, zf }, r0 = { c.x, ridge.y, zb },
                          r1 = { c.x, ridge.y, zf };
            const Vector3 up = { 0, 0.12f, 0 };
            if ( sd > 0.0f )
                m_mb.quad( e0, e1, r1, r0, Beam ), m_mb.quad( e1, e1 + up, r1 + up, r1, Beam ),
                    m_mb.quad( e0 + up, e0, r0, r0 + up, Beam ), m_mb.quad( e1, e0, e0 + up, e1 + up, Beam );
            else
                m_mb.quad( e1, e0, r0, r1, Beam ), m_mb.quad( e1 + up, e1, r1, r1 + up, Beam ),
                    m_mb.quad( e0, e0 + up, r0 + up, r0, Beam ), m_mb.quad( e0, e1, e1 + up, e0 + up, Beam );
        }
    }

    /** @brief The walls' pointed ends under a saddle roof. */
    void gables( Vector3 c, float hx, float hz, float h, Color col )
    {
        m_mb.triangle( { c.x - hx, c.y, c.z + hz }, { c.x + hx, c.y, c.z + hz }, { c.x, c.y + h, c.z + hz }, col );
        m_mb.triangle( { c.x + hx, c.y, c.z - hz }, { c.x - hx, c.y, c.z - hz }, { c.x, c.y + h, c.z - hz }, col );
    }

    /** @brief A window with its frame on a wall facing `yaw` (0: the front). */
    void window( Vector3 c, float w, float h, float yaw, Color frame, bool bars = true )
    {
        const float   s = std::sin( yaw ), k = std::cos( yaw );
        const Vector3 side = { k, 0, -s }, out = { s, 0, k }, up = { 0, 1, 0 };
        m_mb.box( c, side * ( w * 0.5f + 0.09f ), up * ( h * 0.5f + 0.09f ), out * 0.05f, frame );
        m_glass.box( c + out * 0.03f, side * ( w * 0.5f ), up * ( h * 0.5f ), out * 0.05f, Lit );
        if ( !bars ) return;
        m_mb.box( c + out * 0.06f, side * 0.03f, up * ( h * 0.5f ), out * 0.04f, frame );
        m_mb.box( c + out * 0.06f, side * ( w * 0.5f ), up * 0.03f, out * 0.04f, frame );
    }
};

/** @brief A round temple by the water: three steps, eight columns, a soft green dome. */
void temple( KitS &k )
{
    const Color marble = { 246, 240, 226, 255 }, cool = { 222, 218, 208, 255 },
                dome = k.m_winter ? Snow : Color{ 122, 178, 160, 255 },
                domeHi = k.m_winter ? Color{ 244, 248, 252, 255 } : Color{ 156, 204, 184, 255 };
    k.turned( {},
              { { 5.0f, -1.6f },
                { 5.0f, 0.25f },
                { 4.5f, 0.25f },
                { 4.5f, 0.5f },
                { 4.0f, 0.5f },
                { 4.0f, 0.75f },
                { 0.0f, 0.75f } },
              { cool, marble, cool, marble, cool, marble }, 32 );
    for ( int i = 0; i < 8; ++i )
    {
        const float   a = ( static_cast<float>( i ) + 0.5f ) * Pi / 4.0f;
        const Vector3 p = { std::sin( a ) * 3.35f, 0.75f, std::cos( a ) * 3.35f };
        k.turned( p,
                  { { 0.42f, 0.0f },
                    { 0.42f, 0.18f },
                    { 0.31f, 0.26f },
                    { 0.30f, 1.6f },
                    { 0.25f, 4.1f },
                    { 0.36f, 4.25f },
                    { 0.42f, 4.45f } },
                  { marble }, 12 );
    }
    // the ring over them, the dome with its little lantern
    const float y = 5.2f;
    k.turned( {},
              { { 2.9f, y },
                { 3.95f, y },
                { 3.95f, y + 0.55f },
                { 4.25f, y + 0.6f },
                { 4.25f, y + 0.85f },
                { 3.6f, y + 0.95f } },
              { cool, marble, cool, marble, cool }, 32 );
    std::vector<Vector2> line;
    std::vector<Color>   cols;
    for ( int i = 0; i <= 9; ++i )
    {
        const float a = static_cast<float>( i ) / 9.0f * Pi * 0.5f;
        line.push_back( { 3.6f * std::cos( a ) + 0.02f, y + 0.95f + 2.9f * std::sin( a ) } );
        cols.push_back( mixColor( dome, domeHi, static_cast<float>( i ) / 9.0f ) );
    }
    k.turned( {}, line, cols, 32 );
    k.turned( {},
              { { 0.55f, y + 3.7f }, { 0.5f, y + 4.3f }, { 0.7f, y + 4.4f }, { 0.1f, y + 5.0f }, { 0.0f, y + 5.6f } },
              { marble, cool, dome, { 232, 190, 90, 255 } }, 12 );
    // a statue's plinth with a lamp in the middle
    k.turned( { 0, 0.75f, 0 },
              { { 0.7f, 0.0f }, { 0.7f, 0.2f }, { 0.45f, 0.3f }, { 0.42f, 1.2f }, { 0.6f, 1.35f }, { 0.0f, 1.4f } },
              { cool, marble }, 14 );
    for ( int i = 0; i < 2; ++i )
        k.m_glass.box( { 0, 2.45f, 0 }, i ? Vector3{ 0.2f, 0, 0.2f } : Vector3{ 0.28f, 0, 0 }, { 0, 0.34f, 0 },
                       i ? Vector3{ -0.2f, 0, 0.2f } : Vector3{ 0, 0, 0.28f }, Lit );
}

/** @brief A red boathouse on stilts at the shore, white corners, its gate open to the water, a jetty and a boat. */
void boathouse( KitS &k )
{
    const Color red = { 170, 52, 42, 255 }, white = { 244, 240, 230, 255 }, tar = { 74, 72, 76, 255 },
                tar2 = { 92, 88, 90, 255 };
    const float hx = 3.6f, hz = 5.2f, y0 = 0.9f, h = 3.3f;
    for ( float x : { -hx + 0.2f, 0.0f, hx - 0.2f } )
        for ( float z : { -hz + 0.3f, 0.0f, hz - 0.3f } ) k.box( { x, -1.2f, z }, { 0.16f, 2.1f, 0.16f }, Beam );
    k.box( { 0, y0 - 0.08f, 0 }, { hx + 0.25f, 0.1f, hz + 0.25f }, Plank );
    k.walls( { 0, y0, 0 }, hx, hz, h, 1, 22, red, 0.05f );   // upright boards
    k.gables( { 0, y0 + h, 0 }, hx, hz, 2.7f, red );
    k.saddle( { 0, y0 + h, 0 }, hx, hz, 2.7f, 0.6f, tar, tar2 );
    for ( float x : { -hx, hx } )
        for ( float z : { -hz, hz } ) k.box( { x, y0 + h * 0.5f, z }, { 0.12f, h * 0.5f, 0.12f }, white );
    // the gate, open to the water, its two wings folded back
    k.box( { 0, y0 + 1.25f, hz + 0.02f }, { 1.6f, 1.3f, 0.04f }, { 40, 34, 36, 255 } );
    for ( float s : { -1.0f, 1.0f } )
    {
        k.box( { s * 2.35f, y0 + 1.25f, hz + 0.35f }, { 0.72f, 1.25f, 0.05f }, red, s * 0.45f );
        k.box( { s * 1.66f, y0 + 1.3f, hz + 0.06f }, { 0.08f, 1.4f, 0.06f }, white );
    }
    k.box( { 0, y0 + 2.66f, hz + 0.06f }, { 1.74f, 0.09f, 0.06f }, white );
    k.window( { 0, y0 + h + 0.95f, hz + 0.03f }, 0.8f, 0.8f, 0.0f, white );
    for ( float z : { -2.6f, 0.4f, 3.2f } )
        for ( float s : { -1.0f, 1.0f } )
            k.window( { s * ( hx + 0.03f ), y0 + 1.9f, z }, 0.9f, 1.0f, s * Pi * 0.5f, white );
    k.window( { 1.4f, y0 + 1.9f, -hz - 0.03f }, 0.9f, 1.0f, Pi, white );
    // the jetty out over the water, a rowing boat at it
    for ( int i = 0; i < 18; ++i )
        k.box( { -2.7f, y0 - 0.05f, hz + 0.5f + 0.4f * static_cast<float>( i ) }, { 0.7f, 0.05f, 0.17f },
               k.shade( i % 2 ? Plank : Color{ 200, 156, 108, 255 } ) );
    for ( float z : { 1.6f, 4.4f, 7.2f } )
        for ( float x : { -3.35f, -2.05f } ) k.box( { x, -0.6f, hz + z }, { 0.1f, 1.7f, 0.1f }, Beam );
    const Vector3 b = { -0.7f, 0.12f, hz + 4.6f };
    for ( int i = 0; i < 8; ++i )
    {
        auto rim = [&]( int j, float s )
        {
            const float t = static_cast<float>( j ) / 4.0f - 1.0f;
            return b + Vector3{ s * 0.62f * std::sqrt( std::max( 0.0f, 1.0f - t * t * 0.96f ) ), 0.3f + 0.22f * t * t,
                                t * 1.9f };
        };
        auto keel = [&]( int j )
        {
            const float t = static_cast<float>( j ) / 4.0f - 1.0f;
            return b + Vector3{ 0, -0.25f + 0.25f * t * t, t * 1.7f };
        };
        for ( float s : { -1.0f, 1.0f } )
            for ( bool in : { false, true } )
            {
                const Color c = in ? Color{ 214, 170, 118, 255 } : Color{ 250, 246, 236, 255 };
                if ( ( s > 0.0f ) != in )
                    k.m_mb.quad( keel( i + 1 ), keel( i ), rim( i, s ), rim( i + 1, s ), c );
                else
                    k.m_mb.quad( keel( i ), keel( i + 1 ), rim( i + 1, s ), rim( i, s ), c );
            }
    }
    for ( float z : { -0.7f, 0.5f } ) k.box( b + Vector3{ 0, 0.18f, z }, { 0.56f, 0.03f, 0.13f }, Plank );
}

/** @brief An old fishing cutter high on the beach: blue hull, white wheelhouse, mast and rigging, props against its side. */
void cutter( KitS &k )
{
    const Color blue = { 46, 96, 148, 255 }, white = { 244, 240, 230, 255 }, red = { 178, 62, 48, 255 },
                deck = { 190, 150, 104, 255 }, dark = { 70, 58, 50, 255 };
    // The hull from ribs: half its width and the rail's height along the ship (the bow at +z).
    const int n = 14;
    auto      half = []( float t )
    {
        return 1.95f * std::pow( std::max( 0.0f, 1.0f - std::pow( std::fabs( t * 1.02f - 0.02f ), 2.6f ) ), 0.62f ) *
               ( t < 0.0f ? 1.0f - 0.12f * t * t : 1.0f );
    };
    auto rail = []( float t ) { return 2.35f + 0.95f * std::pow( std::max( t, 0.0f ), 2.0f ) + 0.35f * t * t; };
    auto at = [&]( int i, int j, float s )   // j: 0 keel, 1 bilge, 2 water line, 3 rail
    {
        const float t = 2.0f * static_cast<float>( i ) / static_cast<float>( n ) - 1.0f, w = half( t ), y = rail( t ),
                    rake = t > 0.0f ? 0.7f * t * t : 0.2f * t;
        switch ( j )
        {
        case 0: return Vector3{ 0.0f, 0.15f + 0.35f * std::max( t, 0.0f ) * t, t * 4.7f };
        case 1: return Vector3{ s * w * 0.72f, 0.65f + 0.3f * t * t, t * 4.9f + rake * 0.3f };
        case 2: return Vector3{ s * w * 0.95f, 1.35f + 0.25f * t * t, t * 5.1f + rake * 0.6f };
        default: return Vector3{ s * w, y, t * 5.3f + rake };
        }
    };
    const Color strake[3] = { red, mixColor( red, dark, 0.15f ), blue };
    for ( int i = 0; i < n; ++i )
        for ( float s : { -1.0f, 1.0f } )
        {
            for ( int j = 0; j < 3; ++j )
            {
                const Vector3 a = at( i, j, s ), b = at( i + 1, j, s ), c = at( i + 1, j + 1, s ),
                              d = at( i, j + 1, s );
                const Color   col = k.shade( strake[j], 0.05f );
                if ( s > 0.0f )
                    k.m_mb.quad( b, a, d, c, col );
                else
                    k.m_mb.quad( a, b, c, d, col );
            }
            // the white rail on top, the deck inside
            const Vector3 a = at( i, 3, s ), b = at( i + 1, 3, s );
            k.m_mb.tube( a, b, 0.09f, 6, white );
            const Vector3 da = { 0, a.y - 0.45f, a.z }, db = { 0, b.y - 0.45f, b.z },
                          ea = { a.x * 0.96f, a.y - 0.45f, a.z }, eb = { b.x * 0.96f, b.y - 0.45f, b.z };
            if ( s > 0.0f )
                k.m_mb.quad( ea, eb, db, da, k.shade( deck ) ), k.m_mb.quad( ea, a, b, eb, white );
            else
                k.m_mb.quad( eb, ea, da, db, k.shade( deck ) ), k.m_mb.quad( a, ea, eb, b, white );
        }
    // the wheelhouse aft, the hatch, the mast with its boom, stays and a pennant
    const float y = 1.95f;
    k.walls( { 0, y, -2.1f }, 1.05f, 1.15f, 2.0f, 1, 6, white, 0.03f );
    k.box( { 0, y + 2.08f, -2.1f }, { 1.3f, 0.09f, 1.42f }, k.m_winter ? Snow : red );
    for ( float x : { -0.52f, 0.52f } ) k.window( { x, y + 1.4f, -0.93f }, 0.6f, 0.62f, 0.0f, Beam, false );
    for ( float s : { -1.0f, 1.0f } )
        k.window( { s * 1.07f, y + 1.4f, -2.0f }, 0.9f, 0.62f, s * Pi * 0.5f, Beam, false );
    k.box( { 0, y + 0.25f, 1.3f }, { 0.75f, 0.28f, 0.95f }, Plank );
    const Vector3 foot = { 0, y, 0.05f }, top = { 0, 10.2f, 0.05f };
    k.m_mb.tube( foot, top, 0.11f, 8, Color{ 206, 160, 104, 255 } );
    k.m_mb.tube( foot + Vector3{ 0, 1.6f, 0 }, { 0, 6.4f, 3.8f }, 0.07f, 6, Color{ 206, 160, 104, 255 } );
    for ( const Vector3 &e : { at( n, 3, 1.0f ), at( 0, 3, 1.0f ), at( 6, 3, 1.0f ), at( 6, 3, -1.0f ) } )
        k.m_mb.tube( top - Vector3{ 0, 0.3f, 0 }, e, 0.022f, 4, dark );
    const Vector3 p = top - Vector3{ 0, 0.15f, 0 };
    k.m_mb.triangle( p, p + Vector3{ 0.1f, -0.3f, -1.3f }, p - Vector3{ 0, 0.55f, 0 }, red );
    k.m_mb.triangle( p, p - Vector3{ 0, 0.55f, 0 }, p + Vector3{ 0.1f, -0.3f, -1.3f }, red );
    // nets over the rail, props and an anchor in the sand
    for ( int i = 0; i < 5; ++i )
        k.box( { 1.9f, 2.25f, -0.6f + 0.42f * static_cast<float>( i ) },
               { 0.1f, 0.4f + 0.06f * static_cast<float>( i % 2 ), 0.2f }, k.shade( { 74, 128, 112, 255 }, 0.12f ) );
    for ( float s : { -1.0f, 1.0f } )
        for ( float z : { -2.4f, 1.6f } ) k.m_mb.tube( { s * 2.9f, -0.4f, z }, { s * 1.7f, 1.7f, z }, 0.09f, 6, Beam );
    k.m_mb.tube( { 1.7f, 0.05f, 5.9f }, { 0.9f, 0.9f, 6.6f }, 0.06f, 6, dark );
    k.m_mb.tube( { 1.3f, 0.02f, 5.5f }, { 2.1f, 0.12f, 6.2f }, 0.06f, 6, dark );
    k.m_glass.box( top - Vector3{ 0, 1.4f, -0.2f }, { 0.12f, 0, 0 }, { 0, 0.16f, 0 }, { 0, 0, 0.12f },
                   Lit );   // the riding light
}

/** @brief A castle on its hill: a keep, a hall with a steep roof, two round towers with pointed caps, walls with battlements. */
void castle( KitS &k )
{
    const Color stone = { 206, 194, 168, 255 }, stone2 = { 190, 178, 154, 255 }, roof = { 72, 92, 126, 255 },
                roof2 = { 90, 110, 144, 255 };
    auto        battlements = [&]( Vector3 c, float hx, float hz, Color col )
    {
        const float s = 0.8f;
        for ( float x = -hx; x <= hx + 0.01f; x += 2.0f * hx / std::max( 2.0f, std::round( hx / s ) ) )
            for ( float z : { -hz, hz } ) k.box( c + Vector3{ x, 0.55f, z }, { 0.42f, 0.55f, 0.32f }, k.shade( col ) );
        for ( float z = -hz; z <= hz + 0.01f; z += 2.0f * hz / std::max( 2.0f, std::round( hz / s ) ) )
            for ( float x : { -hx, hx } ) k.box( c + Vector3{ x, 0.55f, z }, { 0.32f, 0.55f, 0.42f }, k.shade( col ) );
    };
    // the wall round the yard, the gate in front
    const float wx = 17.0f, wz = 11.0f, wh = 6.0f;
    k.walls( { 0, -5.0f, 0 }, wx, wz, wh + 5.0f, 9, 16, stone2 );
    k.m_mb.quad( { -wx, wh, wz }, { wx, wh, wz }, { wx, wh, -wz }, { -wx, wh, -wz }, scaleColor( stone2, 0.9f ) );
    battlements( { 0, wh, 0 }, wx, wz, stone );
    k.walls( { -5.0f, -4.0f, wz + 0.6f }, 3.0f, 2.0f, 13.5f, 9, 6, stone );
    battlements( { -5.0f, 9.5f, wz + 0.6f }, 3.0f, 2.0f, stone );
    k.box( { -5.0f, 0.9f, wz + 2.62f }, { 1.45f, 2.2f, 0.06f }, { 66, 48, 38, 255 } );
    k.turned( { -5.0f, 3.1f, wz + 2.5f }, { { 1.45f, -0.05f }, { 1.45f, 0.05f } }, { { 66, 48, 38, 255 } }, 16 );
    k.window( { -5.0f, 7.0f, wz + 2.65f }, 0.9f, 1.4f, 0.0f, stone2, false );
    // the hall
    k.walls( { 5.5f, wh - 1.0f, -1.0f }, 5.0f, 8.0f, 8.0f, 6, 10, stone );
    k.gables( { 5.5f, wh + 7.0f, -1.0f }, 5.0f, 8.0f, 6.5f, stone );
    k.saddle( { 5.5f, wh + 7.0f, -1.0f }, 5.0f, 8.0f, 6.5f, 0.7f, roof, roof2, 9 );
    for ( float x : { 3.2f, 7.8f } ) k.window( { x, wh + 3.6f, 7.05f }, 1.0f, 2.2f, 0.0f, stone2 );
    k.window( { 5.5f, wh + 8.6f, 7.05f }, 1.1f, 1.8f, 0.0f, stone2 );
    for ( float z : { -6.0f, -1.0f, 4.0f } ) k.window( { 10.55f, wh + 3.8f, z }, 1.0f, 2.0f, Pi * 0.5f, stone2 );
    // the keep, highest of all, with a flag
    k.walls( { -7.0f, wh - 1.0f, -4.5f }, 4.2f, 4.2f, 18.0f, 13, 6, stone );
    k.box( { -7.0f, wh + 17.2f, -4.5f }, { 4.8f, 0.4f, 4.8f }, stone2 );
    battlements( { -7.0f, wh + 17.5f, -4.5f }, 4.5f, 4.5f, stone );
    for ( float y : { 4.5f, 9.5f, 14.0f } ) k.window( { -7.0f, wh + y, -0.25f }, 0.9f, 1.7f, 0.0f, stone2, false );
    const Vector3 staff = { -7.0f, wh + 17.5f, -4.5f };
    k.m_mb.tube( staff, staff + Vector3{ 0, 7.0f, 0 }, 0.12f, 6, Beam );
    for ( int i = 0; i < 2; ++i )
    {
        const Vector3 a = staff + Vector3{ 0, 6.9f, 0 }, d = { 3.4f, 0.1f, 0.3f }, u = { 0, -1.0f, 0 };
        k.m_mb.quad( i ? a + u : a, i ? a : a + u, i ? a + d : a + d + u, i ? a + d + u : a + d, { 196, 54, 48, 255 } );
        k.m_mb.quad( i ? a + u * 2.0f : a + u, i ? a + u : a + u * 2.0f, i ? a + d + u : a + d + u * 2.0f,
                     i ? a + d + u * 2.0f : a + d + u, { 246, 214, 110, 255 } );
    }
    // two round towers at the front corners
    for ( float s : { -1.0f, 1.0f } )
    {
        const Vector3        c = { s * wx, -5.0f, wz - 1.0f };
        const float          h = s < 0.0f ? 17.0f : 20.0f, r = 3.1f;
        std::vector<Vector2> line;
        for ( int i = 0; i <= 11; ++i )
            line.push_back( { r - 0.02f * static_cast<float>( i ), h * static_cast<float>( i ) / 11.0f } );
        line.push_back( { r + 0.45f, h + 0.6f } );
        line.push_back( { r + 0.45f, h + 1.8f } );
        k.turned( c, line, { stone }, 18, 0.05f );
        k.spire( c + Vector3{ 0, h + 1.8f, 0 }, r + 0.85f, 7.5f, 8, 18, roof, roof2 );
        k.window( c + Vector3{ 0, h - 2.6f, r - 0.1f }, 0.8f, 1.5f, 0.0f, stone2, false );
        k.window( c + Vector3{ 0, h - 7.6f, r + 0.05f }, 0.8f, 1.5f, 0.0f, stone2, false );
    }
}

/** @brief A small white chapel with a shingled roof and an onion top on its tower. */
void chapel( KitS &k )
{
    const Color roof = { 122, 84, 62, 255 }, roof2 = { 104, 70, 52, 255 },
                copper = k.m_winter ? Snow : Color{ 96, 154, 132, 255 }, gold = { 236, 190, 84, 255 };
    const float hx = 2.7f, hz = 4.2f, h = 3.6f;
    k.box( { 0, -0.6f, 0 }, { hx + 0.15f, 1.0f, hz + 0.15f }, Stone );
    k.walls( { 0, 0.3f, 0 }, hx, hz, h - 0.3f, 1, 1, White, 0.0f );
    k.gables( { 0, h, 0 }, hx, hz, 3.0f, White );
    k.saddle( { 0, h, 0 }, hx, hz, 3.0f, 0.55f, roof, roof2, 8 );
    // the tower over the front gable
    const Vector3 t = { 0, 0, hz - 0.4f };
    k.walls( { t.x, -0.8f, t.z }, 1.35f, 1.35f, 9.0f, 1, 1, White, 0.0f );
    k.box( { t.x, 8.25f, t.z }, { 1.5f, 0.1f, 1.5f }, Stone );
    for ( int i = 0; i < 4; ++i )
    {
        const float   a = static_cast<float>( i ) * Pi * 0.5f;
        const Vector3 o = { std::sin( a ), 0, std::cos( a ) };
        k.m_mb.box( Vector3{ t.x, 7.2f, t.z } + o * 1.36f, Vector3{ o.z, 0, -o.x } * 0.38f, { 0, 0.62f, 0 }, o * 0.03f,
                    { 70, 54, 46, 255 } );   // the bell's openings
    }
    std::vector<Vector2> line = { { 1.75f, 8.35f }, { 1.45f, 8.8f }, { 1.0f, 9.15f },  { 1.12f, 9.6f },
                                  { 1.3f, 10.1f },  { 1.2f, 10.6f }, { 0.75f, 11.1f }, { 0.28f, 11.5f },
                                  { 0.1f, 12.0f },  { 0.05f, 12.6f } };
    k.turned( t, line, { scaleColor( copper, 0.86f ), copper, scaleColor( copper, 0.94f ), copper }, 18 );
    k.box( { t.x, 13.0f, t.z }, { 0.05f, 0.55f, 0.05f }, gold );
    k.box( { t.x, 13.15f, t.z }, { 0.28f, 0.05f, 0.05f }, gold );
    // door, windows, a clock
    k.box( { 0, 1.3f, hz + 0.98f }, { 0.62f, 1.1f, 0.05f }, { 126, 78, 48, 255 } );
    k.box( { 0, 0.12f, hz + 1.4f }, { 1.0f, 0.12f, 0.5f }, Stone );
    k.window( { 0, 4.3f, hz + 0.97f }, 0.6f, 0.9f, 0.0f, { 212, 202, 184, 255 } );
    for ( float s : { -1.0f, 1.0f } )
        for ( float z : { -2.6f, 0.0f } )
            k.window( { s * ( hx + 0.02f ), 2.1f, z }, 0.75f, 1.6f, s * Pi * 0.5f, { 212, 202, 184, 255 } );
    k.window( { 0, 3.0f, -hz - 0.02f }, 0.9f, 1.3f, Pi, { 212, 202, 184, 255 } );
}

/** @brief A white arched bridge in a garden, wide enough to be seen from the tee, lanterns at its ends. */
void gardenBridge( KitS &k )
{
    const Color white = { 246, 244, 236, 255 }, rail = { 226, 92, 78, 255 }, deck = { 206, 164, 116, 255 };
    const float half = 8.0f, rise = 2.3f, w = 1.25f;
    auto        y = [&]( float x )
    {
        const float t = x / half;
        return rise * ( 1.0f - t * t ) + 0.25f;
    };
    const int n = 26;
    for ( int i = 0; i < n; ++i )
    {
        const float   x0 = lerpf( -half, half, static_cast<float>( i ) / n ),
                      x1 = lerpf( -half, half, static_cast<float>( i + 1 ) / n );
        const Vector3 a = { x0, y( x0 ), 0 }, b = { x1, y( x1 ), 0 }, u = Vector3Normalize( b - a ),
                      up = { -u.y, u.x, 0 };
        const Vector3 c = ( a + b ) * 0.5f;
        const Color   col = k.m_winter ? mixColor( deck, Snow, 0.7f ) : deck;
        k.m_mb.box( c, ( b - a ) * 0.47f, up * 0.06f, { 0, 0, w }, k.shade( col ) );
        for ( float s : { -1.0f, 1.0f } )
        {
            k.m_mb.box( c + Vector3{ 0, -0.22f, s * w }, ( b - a ) * 0.52f, up * 0.2f, { 0, 0, 0.1f },
                        white );   // the arched beam
            k.m_mb.box( c + Vector3{ 0, 1.05f, s * w }, ( b - a ) * 0.52f, up * 0.07f, { 0, 0, 0.08f },
                        rail );   // the handrail
            k.m_mb.box( c + Vector3{ 0, 0.55f, s * w }, ( b - a ) * 0.52f, up * 0.03f, { 0, 0, 0.035f }, white );
            if ( i % 2 == 0 ) k.box( a + Vector3{ 0, 0.55f, s * w }, { 0.06f, 0.52f, 0.06f }, white );
        }
    }
    for ( float x : { -half - 0.1f, half + 0.1f } )
        for ( float s : { -1.0f, 1.0f } )
        {
            const Vector3 p = { x, 0.0f, s * w };
            k.box( p + Vector3{ 0, 0.3f, 0 }, { 0.15f, 1.3f, 0.15f }, white );
            k.m_glass.box( p + Vector3{ 0, 1.85f, 0 }, { 0.15f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 0.15f }, Lit );
            k.turned( p + Vector3{ 0, 2.05f, 0 }, { { 0.3f, 0.0f }, { 0.0f, 0.24f } }, { k.m_winter ? Snow : rail },
                      8 );
        }
}

/** @brief A windmill on the heath: a brick foot, a thatched body with eight sides, a gallery, a cap; the sails turn. */
void windmill( KitS &k )
{
    const Color          brick = { 164, 84, 62, 255 }, thatch = { 148, 124, 88, 255 }, thatch2 = { 130, 108, 76, 255 },
                         white = { 244, 240, 230, 255 }, green = { 58, 98, 74, 255 };
    std::vector<Vector2> foot;
    for ( int i = 0; i <= 7; ++i )
        foot.push_back( { 4.1f - 0.06f * static_cast<float>( i ), -1.6f + 0.68f * static_cast<float>( i ) } );
    k.turned( {}, foot, { brick }, 24, 0.09f );
    // the gallery round it
    k.turned( {}, { { 3.4f, 3.05f }, { 5.1f, 3.15f }, { 5.1f, 3.3f }, { 3.4f, 3.32f } }, { Beam, white, Plank }, 24 );
    for ( int i = 0; i < 16; ++i )
    {
        const float   a = static_cast<float>( i ) * Pi / 8.0f, a1 = a + Pi / 8.0f;
        const Vector3 p = { std::sin( a ) * 5.0f, 3.3f, std::cos( a ) * 5.0f },
                      q = { std::sin( a1 ) * 5.0f, 3.3f, std::cos( a1 ) * 5.0f }, up = { 0, 0.95f, 0 };
        k.m_mb.tube( p, p + up, 0.055f, 5, white );
        k.m_mb.tube( p + up, q + up, 0.055f, 5, white );
        k.m_mb.tube( p + up * 0.5f, q + up * 0.5f, 0.03f, 4, white );
        if ( i % 2 == 0 ) k.m_mb.tube( p * 0.76f + Vector3{ 0, -1.0f, 0 }, p + Vector3{ 0, -0.1f, 0 }, 0.07f, 5, Beam );
    }
    std::vector<Vector2> body;
    for ( int i = 0; i <= 9; ++i )
    {
        const float t = static_cast<float>( i ) / 9.0f;
        body.push_back( { lerpf( 3.6f, 2.15f, t ) - 0.25f * std::sin( t * Pi ), lerpf( 3.3f, 11.4f, t ) } );
    }
    k.turned( {}, body, { thatch, thatch2 }, 8, 0.04f );
    for ( int i = 0; i < 8; ++i )   // the white corner boards
    {
        const float a = static_cast<float>( i ) * Pi / 4.0f;
        for ( int j = 0; j < 9; ++j )
        {
            const Vector2 p = body[static_cast<size_t>( j )], q = body[static_cast<size_t>( j ) + 1];
            k.m_mb.tube( { std::sin( a ) * p.x, p.y, std::cos( a ) * p.x },
                         { std::sin( a ) * q.x, q.y, std::cos( a ) * q.x }, 0.09f, 5, white );
        }
    }
    // the cap, boat-shaped, its tail beams
    k.turned( {}, { { 2.45f, 11.3f }, { 2.45f, 11.7f } }, { white }, 20 );
    for ( int j = 0; j < 5; ++j )
    {
        const float t0 = static_cast<float>( j ) / 5.0f, t1 = static_cast<float>( j + 1 ) / 5.0f;
        auto        rim = [&]( float t, float a )
        {
            return Vector3{ std::sin( a ) * 2.45f * std::sqrt( 1.0f - t * t ), 11.7f + 2.5f * t,
                            std::cos( a ) * 2.9f * std::sqrt( 1.0f - t * t * 0.8f ) };
        };
        for ( int i = 0; i < 20; ++i )
        {
            const float a0 = static_cast<float>( i ) * Pi / 10.0f, a1 = static_cast<float>( i + 1 ) * Pi / 10.0f;
            Color       c = k.shade( j % 2 ? thatch : thatch2, 0.05f );
            if ( k.m_winter ) c = mixColor( c, Snow, 0.4f + 0.5f * t1 );
            k.m_mb.quad( rim( t0, a0 ), rim( t0, a1 ), rim( t1, a1 ), rim( t1, a0 ), c );
        }
    }
    // door and windows
    k.box( { 0, 0.95f, 3.95f }, { 0.75f, 1.25f, 0.1f }, green );
    k.box( { 0, 2.28f, 3.92f }, { 0.95f, 0.1f, 0.12f }, white );
    for ( float a : { 0.0f, Pi * 0.5f, -Pi * 0.5f } )
    {
        const Vector3 o = { std::sin( a ), 0, std::cos( a ) };
        k.window( o * 2.82f + Vector3{ 0, 5.9f, 0 }, 0.7f, 0.95f, a, white );
        k.window( o * 2.23f + Vector3{ 0, 9.0f, 0 }, 0.55f, 0.7f, a, white );
        if ( a != 0.0f ) k.window( o * 3.9f + Vector3{ 0, 1.4f, 0 }, 0.8f, 0.95f, a, white );
    }
    // the sails about their hub
    k.m_hub = { 0, 12.4f, 3.5f };
    k.m_mb.tube( { 0, 12.4f, 1.0f }, { 0, 12.4f, 3.5f }, 0.28f, 8, Beam );
    MeshBuilder &s = k.m_sails;
    s.box( {}, { 0.4f, 0, 0 }, { 0, 0.4f, 0 }, { 0, 0, 0.3f }, Beam );
    const float len = 8.6f;
    for ( int i = 0; i < 4; ++i )
    {
        const float   a = static_cast<float>( i ) * Pi * 0.5f + 0.4f;
        const Vector3 u = { std::sin( a ), std::cos( a ), 0 }, v = { u.y, -u.x, 0 }, w = { 0, 0, 1 };
        s.box( u * ( len * 0.5f ), v * 0.12f, u * ( len * 0.5f ), w * 0.1f, Beam );
        for ( int j = 0; j < 9; ++j )
        {
            const float r = 1.5f + 0.85f * static_cast<float>( j );
            s.box( u * r + v * 0.75f, v * 0.85f, u * 0.045f, w * 0.05f, white );
        }
        s.box( u * ( 1.5f + 0.85f * 4.0f ) + v * 1.58f, v * 0.05f, u * 3.45f, w * 0.05f, white );
        s.box( u * ( 1.5f + 0.85f * 4.0f ) + v * 0.85f, v * 0.035f, u * 3.45f, w * 0.045f, white );
        // the canvas on it, a little behind the lattice
        const Vector3 p = u * 1.55f + v * 0.12f - w * 0.02f, e = u * 6.7f, q = v * 1.42f - w * 0.12f;
        s.quad( p, p + q, p + q + e, p + e, { 250, 238, 210, 255 } );
        s.quad( p + e, p + q + e, p + q, p, { 236, 222, 192, 255 } );
    }
}

/** @brief A round tower in the vines: warm stone, a pointed tile roof, a gallery of windows under it, a weathercock. */
void vineTower( KitS &k )
{
    const Color          stone = { 214, 192, 150, 255 }, roof = { 190, 92, 62, 255 }, roof2 = { 168, 76, 52, 255 },
                         gold = { 236, 190, 84, 255 };
    std::vector<Vector2> line;
    for ( int i = 0; i <= 11; ++i )
        line.push_back( { 2.75f - 0.04f * static_cast<float>( i ), -2.2f + 0.95f * static_cast<float>( i ) } );
    k.turned( {}, line, { stone }, 20, 0.07f );
    const float y = 8.25f;
    k.turned( {}, { { 2.3f, y }, { 2.85f, y + 0.35f }, { 2.85f, y + 0.6f }, { 2.6f, y + 0.65f }, { 2.6f, y + 2.0f } },
              { scaleColor( stone, 0.9f ), White, White, White }, 20 );
    for ( int i = 0; i < 8; ++i )
    {
        const float a = static_cast<float>( i ) * Pi / 4.0f;
        k.window( { std::sin( a ) * 2.58f, y + 1.32f, std::cos( a ) * 2.58f }, 0.9f, 0.85f, a, Beam );
    }
    k.spire( { 0, y + 1.95f, 0 }, 3.2f, 4.6f, 9, 20, roof, roof2 );
    k.m_mb.tube( { 0, y + 6.3f, 0 }, { 0, y + 7.6f, 0 }, 0.05f, 5, gold );
    k.m_mb.box( { 0.1f, y + 7.4f, 0 }, { 0.4f, 0, 0 }, { 0, 0.16f, 0 }, { 0, 0, 0.03f }, gold );
    k.box( { 0, 1.05f, 2.68f }, { 0.6f, 1.05f, 0.1f }, { 116, 74, 46, 255 } );
    k.window( { 0, 4.3f, 2.5f }, 0.5f, 0.9f, 0.0f, White, false );
    k.window( { 1.78f, 5.8f, 1.72f }, 0.45f, 0.8f, 0.8f, White, false );
    // a low wall beside it with a barrel
    k.walls( { 5.2f, -1.4f, 0.2f }, 2.6f, 0.4f, 2.4f, 5, 8, stone, 0.1f );
    k.box( { 5.2f, 1.06f, 0.2f }, { 2.75f, 0.08f, 0.55f }, k.m_winter ? Snow : scaleColor( stone, 0.94f ) );
}

/** @brief What a landmark's kind is built from. */
struct MarkKindS
{
    const char *m_kind;            ///< the name in the hole's data
    void ( *m_build )( KitS & );   ///< builds it
    float m_size;                  ///< how large (m; the close-up)
    float m_scale;                 ///< how much larger it stands on the course than it is built
};

const MarkKindS Marks[] = { { "temple", temple, 9, 1.3f },      { "boathouse", boathouse, 9, 1.0f },
                            { "cutter", cutter, 10, 1.4f },     { "castle", castle, 30, 1.0f },
                            { "chapel", chapel, 11, 1.7f },     { "gardenbridge", gardenBridge, 9, 1.3f },
                            { "windmill", windmill, 17, 1.4f }, { "vinetower", vineTower, 13, 1.35f } };

/** @return a landmark's scale on the course */
float markScale( const std::string &kind )
{
    for ( const MarkKindS &k : Marks )
        if ( kind == k.m_kind ) return k.m_scale;
    return 1.0f;
}

/** @return the ground a landmark stands on: the lowest under it for the ones with a foot, the water's level for the bridge */
Vector3 markFoot( const Terrain &t )
{
    const MasterS &m = t.hole().m_master;
    float          y = t.heightAt( m.m_markPos.x, m.m_markPos.y );
    const float    w = t.waterLevelAt( m.m_markPos.x, m.m_markPos.y );
    if ( w != Terrain::NoWater ) y = std::max( y, w );
    return { m.m_markPos.x, y, m.m_markPos.y };
}

/** @brief The layer: the board and the landmark. */
class MasterLayer final : public DecorLayer
{
public:
    void loadHole( const Terrain &t ) override
    {
        unloadHole();
        m_terrain = t.hole().m_master.m_on ? &t : nullptr;
    }

    void unloadHole() override
    {
        for ( Mesh *m : { &m_solid, &m_glass, &m_sails, &m_board, &m_relief } )
        {
            if ( m->vertexCount > 0 ) UnloadMesh( *m );
            *m = {};
        }
        m_terrain = nullptr;
        m_built = false;
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        if ( !m_terrain ) return;
        if ( !m_built ) build( *m_terrain, ctx.m_graphics );
        m_built = true;
        m_turn = std::fmod( m_turn + dt * ( 0.12f + 0.07f * m_terrain->hole().m_wind.m_speed ), 2.0f * Pi );
    }

    void draw( Renderer &r ) const override
    {
        if ( !m_terrain || !m_built ) return;
        if ( m_solid.vertexCount > 0 ) r.draw( m_solid, LitModeE::PLAIN, m_at );
        if ( m_sails.vertexCount > 0 )
            r.draw(
                m_sails, LitModeE::PLAIN,
                MatrixMultiply(
                    MatrixMultiply( MatrixRotateZ( -m_turn ), MatrixTranslate( m_hub.x, m_hub.y, m_hub.z ) ), m_at ) );
        if ( r.inShadowPass() )
        {
            if ( m_board.vertexCount > 0 ) r.draw( m_board, LitModeE::PLAIN );
            return;
        }
        if ( m_glass.vertexCount > 0 ) r.draw( m_glass, LitModeE::LAMP, m_at );
        if ( m_relief.vertexCount > 0 ) r.draw( m_relief, LitModeE::PLAIN );
        if ( m_board.vertexCount > 0 ) m_toon.add( m_board, MatrixIdentity(), 2, 0.008f );
        m_toon.flush( r );
    }

    bool cameraShot( Vector3 &pos, Vector3 &target ) const override
    {
        // --critter-closeup master:sign or master:mark (--angle turns the view)
        float              ang = 0.0f;
        const std::string &k = critterCloseupKind( &ang );
        if ( !m_terrain || !m_built || k.rfind( "master:", 0 ) != 0 ) return false;
        const bool  sign = k == "master:sign";
        const float a = ang * DegToRad + ( sign ? m_boardYaw : m_terrain->hole().m_master.m_markAngle * DegToRad ),
                    size = sign ? 1.5f : m_size;
        const float d = size * ( sign ? 1.6f : 1.9f );
        target = ( sign ? m_boardAt : markFoot( *m_terrain ) ) + Vector3{ 0.0f, size * ( sign ? 0.85f : 0.45f ), 0.0f };
        pos = target + Vector3{ std::sin( a ) * d, sign ? 0.15f : d * 0.22f, std::cos( a ) * d };
        return true;
    }

    ~MasterLayer() override { unloadHole(); }

private:
    const Terrain   *m_terrain = nullptr;               ///< the hole (none: not a master hole)
    bool             m_built = false;                   ///< the meshes are there
    Mesh             m_solid{}, m_glass{}, m_sails{};   ///< the landmark
    Mesh             m_board{}, m_relief{};             ///< the board at the tee, the small hole on it
    Matrix           m_at = MatrixIdentity();           ///< the landmark's place
    Vector3          m_hub{};                           ///< the sails' hub in its frame
    float            m_turn = 0.6f;                     ///< how far they have turned (rad)
    float            m_size = 10.0f;                    ///< the landmark's size (m)
    Vector3          m_boardAt{};                       ///< the board's foot
    float            m_boardYaw = 0.0f;                 ///< which way it looks
    mutable ToonList m_toon;                            ///< the board in the furniture's style

    void build( const Terrain &t, int graphics )
    {
        const MasterS &m = t.hole().m_master;
        for ( const MarkKindS &kind : Marks )
            if ( m.m_mark == kind.m_kind )
            {
                KitS k;
                k.m_winter = activeSeason() == SeasonE::WINTER;
                kind.m_build( k );
                m_solid = k.m_mb.build();
                if ( !k.m_glass.empty() ) m_glass = k.m_glass.build();
                if ( !k.m_sails.empty() ) m_sails = k.m_sails.build();
                m_hub = k.m_hub;
                m_size = kind.m_size * kind.m_scale;
                const Vector3 p = markFoot( t );
                const Matrix  size = MatrixScale( kind.m_scale, kind.m_scale, kind.m_scale );
                m_at = MatrixMultiply( MatrixMultiply( size, MatrixRotateY( m.m_markAngle * DegToRad ) ),
                                       MatrixTranslate( p.x, p.y, p.z ) );
            }
        board( t, graphics );
    }

    /** @brief The board on two posts under a little roof, the hole on it as a relief with both ways. */
    void board( const Terrain &t, int graphics )
    {
        if ( !masterBoardAt( t, m_boardAt ) ) return;
        const Vector3 tee = t.tee();
        m_boardYaw = std::atan2( tee.x - m_boardAt.x, tee.z - 4.0f - m_boardAt.z );
        const Matrix at =
            MatrixMultiply( MatrixRotateY( m_boardYaw ), MatrixTranslate( m_boardAt.x, m_boardAt.y, m_boardAt.z ) );
        // What the board shows: both ways and the green with some land round them.
        Vector2 lo = { 1e9f, 1e9f }, hi = { -1e9f, -1e9f };
        for ( bool bold : { false, true } )
            for ( const Vector2 &p : masterLine( t.hole(), bold ) )
                lo = { std::min( lo.x, p.x ), std::min( lo.y, p.y ) },
                hi = { std::max( hi.x, p.x ), std::max( hi.y, p.y ) };
        for ( const PondS &p : t.hole().m_ponds )
        {
            const float r = std::min( std::max( p.m_radii.x, p.m_radii.y ), 60.0f ) * 0.8f;
            lo = { std::min( lo.x, p.m_centre.x - r ), lo.y }, hi = { std::max( hi.x, p.m_centre.x + r ), hi.y };
        }
        lo = lo - Vector2{ 24.0f, 16.0f }, hi = hi + Vector2{ 24.0f, 26.0f };
        lo = { std::max( lo.x, t.gridMin().x + 1.0f ), std::max( lo.y, t.gridMin().y + 1.0f ) };
        hi = { std::min( hi.x, t.gridMax().x - 1.0f ), std::min( hi.y, t.gridMax().y - 1.0f ) };
        const float tall = 1.36f, scale = std::min( tall / ( hi.y - lo.y ), 1.5f / ( hi.x - lo.x ) );
        const float wide = std::max( ( hi.x - lo.x ) * scale, 0.72f ), hgt = ( hi.y - lo.y ) * scale, y0 = 0.62f;
        const float mx = ( lo.x + hi.x ) * 0.5f;
        lo.x = std::max( mx - wide * 0.5f / scale, t.gridMin().x + 1.0f ),
        hi.x = std::min( mx + wide * 0.5f / scale, t.gridMax().x - 1.0f );
        // The hole's place on the board: +x is the player's left, so it goes to the left there.
        auto place = [&]( float x, float z, float out )
        { return Vector3Transform( { -( x - mx ) * scale, y0 + ( z - lo.y ) * scale, out }, at ); };
        const int   nz = graphics > 0 ? 64 : 34,
                    nx = std::max( 8, static_cast<int>( static_cast<float>( nz ) * ( hi.x - lo.x ) / ( hi.y - lo.y ) ) );
        const float dx = ( hi.x - lo.x ) / static_cast<float>( nx ), dz = ( hi.y - lo.y ) / static_cast<float>( nz );
        float       low = 1e9f, high = -1e9f;
        for ( float z = lo.y; z <= hi.y; z += 8.0f )
            for ( float x = lo.x; x <= hi.x; x += 8.0f )
                low = std::min( low, t.heightAt( x, z ) ), high = std::max( high, t.heightAt( x, z ) );
        const float lift = std::min( 0.09f / std::max( high - low, 1.0f ), scale * 2.5f );
        auto        h = [&]( float x, float z )
        { return 0.045f + ( std::max( t.heightAt( x, z ), t.waterLevelAt( x, z ) ) - low ) * lift; };
        MeshBuilder relief;
        for ( int j = 0; j < nz; ++j )
            for ( int i = 0; i < nx; ++i )
            {
                const float x0 = lo.x + dx * static_cast<float>( i ), z0 = lo.y + dz * static_cast<float>( j ),
                            x1 = x0 + dx, z1 = z0 + dz;
                relief.quad( place( x1, z0, h( x1, z0 ) ), place( x0, z0, h( x0, z0 ) ), place( x0, z1, h( x0, z1 ) ),
                             place( x1, z1, h( x1, z1 ) ), mapColor( t, x0 + dx * 0.5f, z0 + dz * 0.5f ) );
            }
        // The trees as little knobs, both ways as beads, the flag.
        const float knob = graphics > 0 ? 7.0f : 13.0f;
        Vector2     last = { -1e9f, -1e9f };
        for ( const TreeS &tr : t.trees() )
        {
            if ( tr.m_pos.x < lo.x + 3.0f || tr.m_pos.x > hi.x - 3.0f || tr.m_pos.z < lo.y + 3.0f ||
                 tr.m_pos.z > hi.y - 3.0f )
                continue;
            if ( Vector2Distance( last, { tr.m_pos.x, tr.m_pos.z } ) < knob ) continue;
            last = { tr.m_pos.x, tr.m_pos.z };
            dot( relief, place( tr.m_pos.x, tr.m_pos.z, h( tr.m_pos.x, tr.m_pos.z ) ), std::max( 0.014f, scale * 3.6f ),
                 tr.m_conifer ? Color{ 40, 84, 58, 255 } : Color{ 64, 116, 52, 255 } );
        }
        for ( bool bold : { false, true } )
        {
            const std::vector<Vector2> way = masterLine( t.hole(), bold );
            for ( size_t k = 0; k + 1 < way.size(); ++k )
            {
                const float len = Vector2Distance( way[k], way[k + 1] ) * scale;
                const int   n = std::max( 2, static_cast<int>( len / ( bold ? 0.034f : 0.05f ) ) );
                for ( int i = k == 0 ? 1 : 0; i < n; ++i )
                {
                    const Vector2 p =
                        Vector2Lerp( way[k], way[k + 1], static_cast<float>( i ) / static_cast<float>( n ) );
                    dot( relief, place( p.x, p.y, h( p.x, p.y ) + 0.02f ), i == 0 ? 0.026f : 0.013f,
                         bold ? MasterBold : MasterSafe );
                }
            }
        }
        const Vector2 pin = t.hole().m_green.m_pin;
        const Vector3 foot = place( pin.x, pin.y, h( pin.x, pin.y ) ), up = { 0, 0.15f, 0 };
        relief.tube( foot, foot + up, 0.005f, 5, WHITE );
        const Vector3 side = Vector3{ std::cos( m_boardYaw ), 0, -std::sin( m_boardYaw ) } * 0.085f;
        relief.triangle( foot + up, foot + up * 0.55f, foot + up * 0.78f + side, { 224, 48, 44, 255 } );
        relief.triangle( foot + up, foot + up * 0.78f + side, foot + up * 0.55f, { 224, 48, 44, 255 } );
        dot( relief, place( t.tee().x, t.tee().z, h( t.tee().x, t.tee().z ) + 0.01f ), 0.022f, WHITE );
        m_relief = relief.build();
        // The wood: the back, a frame, two posts, a small roof with a golden ball on top.
        const Color wood = { 176, 124, 78, 255 }, dark = { 122, 84, 56, 255 }, gold = { 240, 196, 84, 255 };
        const float hw = wide * 0.5f, top = y0 + hgt;
        Sculpt      s;
        s.box( { 0, y0 + hgt * 0.5f, 0 }, { hw + 0.02f, hgt * 0.5f + 0.02f, 0.03f }, 0.01f, wood );
        for ( float sd : { -1.0f, 1.0f } )
        {
            s.box( { sd * ( hw + 0.05f ), top * 0.5f + 0.03f, 0 }, { 0.05f, top * 0.5f + 0.1f, 0.055f }, 0.025f, dark );
            s.box( { 0, sd > 0.0f ? top + 0.03f : y0 - 0.03f, 0.02f }, { hw + 0.03f, 0.035f, 0.055f }, 0.02f, dark );
            s.box( { sd * ( hw + 0.14f ) * 0.52f, top + 0.24f, 0.02f }, { ( hw + 0.14f ) * 0.56f, 0.025f, 0.15f },
                   0.018f, { 206, 88, 66, 255 }, 0.004f, { 0, 0, -sd * 0.3f } );
        }
        s.ellipsoid( { 0, top + 0.44f, 0.02f }, { 0.075f, 0.075f, 0.075f }, gold, 0.01f );
        s.cone( { 0, top + 0.33f, 0.02f }, { 0, top + 0.38f, 0.02f }, 0.045f, 0.03f, gold, 0.01f );
        MeshBuilder mb;
        s.build( mb, graphics > 0 ? 90 : 56, m_boardAt, m_boardYaw );
        m_board = mb.build();
    }

    /** @return the board's colour of a place on the hole */
    static Color mapColor( const Terrain &t, float x, float z )
    {
        const SurfaceE s = t.surfaceAt( x, z );
        if ( s == SurfaceE::WATER || t.waterLevelAt( x, z ) > t.heightAt( x, z ) ) return { 84, 156, 206, 255 };
        if ( s == SurfaceE::OB ) return { 72, 108, 56, 255 };
        return surfaceProps( s ).m_color;
    }

    /** @brief A small ball of few triangles. */
    static void dot( MeshBuilder &mb, Vector3 c, float r, Color col )
    {
        const Vector3 p[6] = { { 0, r, 0 }, { r, 0, 0 }, { 0, 0, r }, { -r, 0, 0 }, { 0, 0, -r }, { 0, -r, 0 } };
        for ( int i = 0; i < 4; ++i )
        {
            const Vector3 a = p[1 + i], b = p[1 + ( i + 1 ) % 4];
            for ( const Vector3 &e : { p[0], p[5] } )
            {
                const Vector3 q[3] = { e, e.y > 0.0f ? b : a, e.y > 0.0f ? a : b };
                for ( const Vector3 &v : q ) mb.vertex( c + v, Vector3Normalize( v ), col );
            }
        }
    }
};

const DecorRegistrarS g_masterLayer( []() -> std::unique_ptr<DecorLayer>
                                     { return std::make_unique<MasterLayer>(); } );   ///< registers it

}   // namespace

bool masterBoardAt( const Terrain &t, Vector3 &at )
{
    if ( !t.hole().m_master.m_on ) return false;
    // Right of every line of play, and far enough ahead to stand in the aiming camera's picture over the display's
    // pieces at its lower right (the keys, the bar), not behind them.
    const Vector3 tee = t.tee();
    for ( int k = 0; k < 55; ++k )
    {
        static constexpr float along[] = { 14.0f, 12.0f, 16.0f, 10.0f, 8.0f };
        if ( !decorNearTee( t, along[k / 11], 1.0f + static_cast<float>( k % 11 ), false, at ) ) continue;
        const Vector2 to = { at.x - tee.x, at.z - tee.z };
        auto          right = [&]( Vector2 p )   // metres right of the line from the tee to p
        {
            const Vector2 d = Vector2Normalize( { p.x - tee.x, p.y - tee.z } );
            return to.y * d.x - to.x * d.y;
        };
        if ( right( { t.pin().x, t.pin().z } ) > 7.4f && right( masterLine( t.hole(), false )[1] ) > 3.5f &&
             right( masterLine( t.hole(), true )[1] ) > 3.5f )
            return true;
    }
    return decorNearTee( t, 7.0f, 1.0f, false, at );
}

std::vector<ObstacleS> masterObstacles( const Terrain &t, std::vector<ObstacleS> list )
{
    const MasterS &m = t.hole().m_master;
    if ( !m.m_on ) return list;
    const Vector3 foot = markFoot( t );
    const float   yaw = m.m_markAngle * DegToRad, c = std::cos( yaw ), s = std::sin( yaw ), k = markScale( m.m_mark );
    auto          add = [&]( float x, float z, float halfX, float halfZ, float top, float round )
    {
        x *= k, z *= k, halfX *= k, halfZ *= k, top *= k, round *= k;
        ObstacleS o;
        o.m_kind = ObstacleKindE::WOOD;
        o.m_at = { foot.x + x * c + z * s, foot.y, foot.z - x * s + z * c };
        o.m_yaw = yaw;
        o.m_halfX = halfX, o.m_halfZ = halfZ, o.m_top = top, o.m_round = round;
        o.m_group = { foot.x, foot.z };
        o.m_thing = MasterThing;
        list.push_back( o );
    };
    if ( m.m_mark == "temple" )
    {
        add( 0, 0, 3.3f, 3.3f, 0.35f, 0.4f );
        for ( int i = 0; i < 8; ++i )
        {
            const float a = ( static_cast<float>( i ) + 0.5f ) * Pi / 4.0f;
            add( std::sin( a ) * 3.35f, std::cos( a ) * 3.35f, 0, 0, 5.0f, 0.34f );
        }
    }
    else if ( m.m_mark == "boathouse" )
        add( 0, 0, 3.5f, 5.1f, 4.6f, 0.2f );
    else if ( m.m_mark == "cutter" )
        add( 0, 0, 1.5f, 4.6f, 2.0f, 0.35f );
    else if ( m.m_mark == "castle" )
        add( 0, 0, 17.0f, 11.0f, 12.0f, 0.2f );
    else if ( m.m_mark == "chapel" )
        add( 0, 0.4f, 2.7f, 4.6f, 5.0f, 0.2f );
    else if ( m.m_mark == "windmill" )
        add( 0, 0, 0, 0, 8.0f, 3.6f );
    else if ( m.m_mark == "vinetower" )
        add( 0, 0, 0, 0, 8.0f, 2.7f );
    return list;
}

}   // namespace evergreen
