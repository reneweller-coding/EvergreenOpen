/**
 * @file HoleBuild.h
 * @brief Small helpers that keep the hole data of the courses short: a hole from its waypoints, a green, forest edges
 *        that follow the fairway at a distance, a path beside it. Header only, data in, data out; no window.
 * @author Rene Weller
 */
#pragma once

#include "Course.h"

#include "MathUtil.h"

#include <cmath>

namespace evergreen
{

/** @brief A waypoint of a hole's centre line: x, z, the fairway's width there (0 none), the ground's height. */
struct WpS
{
    float m_x;   ///< x (m)
    float m_z;   ///< z (m)
    float m_w;   ///< fairway width (m)
    float m_y;   ///< ground height (m)
};

/**
 * @brief Starts a hole from its waypoints: the first is the tee, the last the green's middle.
 * @param[in] de     name (German)
 * @param[in] en     name (English)
 * @param[in] par    par
 * @param[in] seed   terrain seed
 * @param[in] line   the waypoints
 * @param[in] bounds out of bounds this far from the centre line (m)
 * @return the hole with a tee, fairway, a bench at the tee and default wind
 */
inline HoleSpecS startHole( const char *de, const char *en, int par, unsigned seed, const std::vector<WpS> &line, float bounds = 55.0f )
{
    HoleSpecS h;
    h.m_nameDe = de;
    h.m_nameEn = en;
    h.m_par = par;
    h.m_seed = seed;
    h.m_bounds = bounds;
    h.m_tees = { { { line.front().m_x, line.front().m_z }, 0.45f, { 7.0f, 9.0f } } };
    for ( const WpS &w : line ) h.m_fairway.push_back( { { w.m_x, w.m_z }, w.m_w, w.m_y } );
    h.m_green.m_centre = { line.back().m_x, line.back().m_z };
    h.m_green.m_pin = h.m_green.m_centre;
    h.m_decor.push_back( { { line.front().m_x - 9.0f, line.front().m_z - 6.0f }, "bench", 20.0f } );
    return h;
}

/**
 * @brief Shapes the green.
 * @param[in,out] h      the hole
 * @param[in]     rx     half width (m)
 * @param[in]     rz     half length (m)
 * @param[in]     angle  turned about y (deg; also the mowing stripes)
 * @param[in]     lobe   outline wobble 0 .. 0.25
 * @param[in]     phase  where the lobes sit (deg)
 * @param[in]     pin    the pin's offset from the middle (m)
 * @param[in]     tilt   the green's slope (rise per metre in x, z)
 * @param[in]     bumps  undulations, positions relative to the middle
 */
inline void shapeGreen( HoleSpecS &h, float rx, float rz, float angle, float lobe, float phase, Vector2 pin, Vector2 tilt,
                        const std::vector<BumpS> &bumps = {} )
{
    GreenS &g = h.m_green;
    g.m_radii = { rx, rz };
    g.m_angle = angle;
    g.m_lobe = lobe;
    g.m_lobePhase = phase;
    g.m_pin = g.m_centre + pin;
    g.m_tilt = tilt;
    g.m_stripeAngle = angle;
    g.m_bumps.clear();
    for ( BumpS b : bumps )
    {
        b.m_pos = g.m_centre + b.m_pos;
        g.m_bumps.push_back( b );
    }
}

/**
 * @brief A forest edge that follows the centre line at a distance.
 * @param[in,out] h        the hole
 * @param[in]     side     +1 left of the line, -1 right
 * @param[in]     offset   distance of the forest's inner edge from the centre line (m)
 * @param[in]     from     first waypoint
 * @param[in]     to       last waypoint (clamped)
 * @param[in]     depth    band depth (m)
 * @param[in]     conifers share of conifers
 * @param[in]     height   typical tree height (m)
 * @param[in]     spacing  distance between trees (m)
 */
inline void forestAlong( HoleSpecS &h, float side, float offset, size_t from, size_t to, float depth = 30.0f, float conifers = 0.3f,
                         float height = 17.0f, float spacing = 6.5f )
{
    const std::vector<FairwayPointS> &f = h.m_fairway;
    to = std::min( to, f.size() - 1 );
    ForestEdgeS e;
    e.m_side = side;
    e.m_depth = depth;
    e.m_conifers = conifers;
    e.m_height = height;
    e.m_spacing = spacing;
    for ( size_t i = from; i <= to; ++i )
    {
        Vector2 a = i > 0 ? f[i].m_pos - f[i - 1].m_pos : f[i + 1].m_pos - f[i].m_pos;
        Vector2 b = i + 1 < f.size() ? f[i + 1].m_pos - f[i].m_pos : a;
        const float la = std::sqrt( a.x * a.x + a.y * a.y ), lb = std::sqrt( b.x * b.x + b.y * b.y );
        a = { a.x / la, a.y / la };
        b = { b.x / lb, b.y / lb };
        Vector2     d = { a.x + b.x, a.y + b.y };
        const float ld = std::sqrt( d.x * d.x + d.y * d.y );
        d = { d.x / ld, d.y / ld };
        const float k = std::min( 1.0f / std::max( 0.55f, d.x * a.x + d.y * a.y ), 1.8f );
        const Vector2 left = { d.y, -d.x };
        e.m_path.push_back( f[i].m_pos + left * ( side * offset * k ) );
        if ( i == 0 ) e.m_path.insert( e.m_path.begin(), f[i].m_pos + left * ( side * offset ) - Vector2{ 0.0f, 25.0f } );
    }
    h.m_forests.push_back( e );
}

/**
 * @brief A gravel path beside the centre line.
 * @param[in,out] h       the hole
 * @param[in]     offset  distance, + to the left (m)
 * @param[in]     from    first waypoint
 * @param[in]     to      last waypoint
 */
inline void pathAlong( HoleSpecS &h, float offset, size_t from, size_t to )
{
    const std::vector<FairwayPointS> &f = h.m_fairway;
    to = std::min( to, f.size() - 1 );
    for ( size_t i = from; i <= to; ++i )
    {
        const Vector2 a = i > 0 ? f[i].m_pos - f[i - 1].m_pos : f[i + 1].m_pos - f[i].m_pos;
        const float   l = std::sqrt( a.x * a.x + a.y * a.y );
        const Vector2 left = { a.y / l, -a.x / l };
        h.m_path.push_back( f[i].m_pos + left * offset );
    }
}

/** @brief Adds a bunker (x, z, half extents, angle, depth). */
inline void addBunker( HoleSpecS &h, float x, float z, float rx, float rz, float angle = 0.0f, float depth = 0.7f )
{
    h.m_bunkers.push_back( { { x, z }, { rx, rz }, angle, 0.12f, depth } );
}

/**
 * @brief Adds a bunker placed from the green's own point of view: along the last stretch of the fairway.
 * @param[in,out] h     the hole
 * @param[in]     back  metres from the green's middle towards the way on (negative: in front of the green)
 * @param[in]     side  metres to the left of the line of approach (negative: right)
 * @param[in]     rx    half extent across the approach
 * @param[in]     rz    half extent along it
 * @param[in]     depth how deep
 */
inline void flankBunker( HoleSpecS &h, float back, float side, float rx, float rz, float depth = 0.7f )
{
    const std::vector<FairwayPointS> &f = h.m_fairway;
    Vector2     a = f.back().m_pos - f[f.size() - 2].m_pos;
    const float l = std::sqrt( a.x * a.x + a.y * a.y );
    a = { a.x / l, a.y / l };
    const Vector2 left = { a.y, -a.x };
    const Vector2 p = h.m_green.m_centre + a * back + left * side;
    h.m_bunkers.push_back( { p, { rx, rz }, std::atan2( -a.x, a.y ) * 57.29578f, 0.12f, depth } );
}

/** @brief Adds a pond (x, z, half extents, angle, depth). */
inline void addPond( HoleSpecS &h, float x, float z, float rx, float rz, float angle = 0.0f, float depth = 1.6f )
{
    h.m_ponds.push_back( { { x, z }, { rx, rz }, angle, 0.14f, depth } );
}

/** @brief Adds a tree group (x, z, reach, count, conifer share, height). */
inline void addTrees( HoleSpecS &h, float x, float z, float r, int n, float conifers = 0.2f, float height = 16.0f )
{
    h.m_treeGroups.push_back( { { x, z }, r, n, conifers, height } );
}

/** @brief Adds a hill or hollow (x, z, reach, height). */
inline void addHill( HoleSpecS &h, float x, float z, float r, float height )
{
    h.m_hills.push_back( { { x, z }, r, height } );
}

/** @brief Adds a decor spot. */
inline void addDecor( HoleSpecS &h, float x, float z, const char *kind, float angle = 0.0f )
{
    h.m_decor.push_back( { { x, z }, kind, angle } );
}

/** @brief Adds level ground with steep faces (x, z, half extents, level; see PlateauS). */
inline void addPlateau( HoleSpecS &h, float x, float z, float hx, float hz, float level, float angle = 0.0f, float face = 4.0f, float corner = 8.0f )
{
    h.m_plateaus.push_back( { { x, z }, { hx, hz }, angle, level, {}, face, corner } );
}

/** @brief Keeps a round place free of trees (a view; master holes only). */
inline void addClearing( HoleSpecS &h, float x, float z, float r )
{
    h.m_master.m_clear.push_back( { { x, z }, r } );
}

/**
 * @brief Makes a hole the course's master hole (Master.h).
 * @param[in,out] h      the hole
 * @param[in]     safe   the safe way's landing spots
 * @param[in]     bold   the bold way's
 * @param[in]     gateA  the bold stroke flies over the line from here ...
 * @param[in]     gateB  ... to here
 * @param[in]     de     the choice in a sentence (German)
 * @param[in]     en     ... (English)
 */
inline void makeMaster( HoleSpecS &h, const std::vector<Vector2> &safe, const std::vector<Vector2> &bold, Vector2 gateA, Vector2 gateB, const char *de,
                        const char *en )
{
    h.m_master.m_on = true;
    h.m_master.m_safe = safe;
    h.m_master.m_bold = bold;
    h.m_master.m_gateA = gateA;
    h.m_master.m_gateB = gateB;
    h.m_master.m_hintDe = de;
    h.m_master.m_hintEn = en;
}

/** @brief The master hole's landmark (MasterMarks.cpp), its ground kept free of trees. */
inline void setMark( HoleSpecS &h, const char *kind, float x, float z, float angle, float clear = 12.0f )
{
    h.m_master.m_mark = kind;
    h.m_master.m_markPos = { x, z };
    h.m_master.m_markAngle = angle;
    addClearing( h, x, z, clear );
}

}   // namespace evergreen
