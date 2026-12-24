/**
 * @file Terrain.cpp
 * @brief Height grid, surface map, water and trees from the hole's data.
 *
 * The work is done in two resolutions: coarse fields every metre (distance to the fairway's centre line and its edge,
 * the line's height, the path, the streams, the forest bands: everything that needs a search along a line) and the fine
 * grid every half metre (heights, water levels, surfaces), which reads the coarse fields bilinearly and adds what is
 * cheap to compute directly (green, tees, bunkers, ponds, noise).
 *
 * @author Rene Weller
 */
#include "Terrain.h"

#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <thread>

namespace evergreen
{

namespace
{

constexpr float FineCell = 0.5f;     ///< the grid's spacing (m)
constexpr float CoarseCell = 1.0f;   ///< the coarse fields' spacing (m)
constexpr float Margin = 45.0f;      ///< the grid reaches this far beyond the out-of-bounds line (m)
constexpr float BucketSize = 8.0f;   ///< the trees' lookup cells (m)

/**
 * @brief A Catmull-Rom curve through points, sampled about every step metres.
 * @param[in] pts   the points
 * @param[in] step  metres between samples
 * @param[out] t    for each sample, the segment index plus the fraction along it
 * @return the samples
 */
std::vector<Vector2> densify( const std::vector<Vector2> &pts, float step, std::vector<float> *t = nullptr )
{
    std::vector<Vector2> out;
    if ( pts.empty() ) return out;
    if ( pts.size() == 1 )
    {
        out.push_back( pts[0] );
        if ( t ) t->push_back( 0.0f );
        return out;
    }
    const int n = static_cast<int>( pts.size() );
    for ( int i = 0; i + 1 < n; ++i )
    {
        const Vector2 p0 = pts[std::max( i - 1, 0 )], p1 = pts[i], p2 = pts[i + 1], p3 = pts[std::min( i + 2, n - 1 )];
        const int     k = std::max( 1, static_cast<int>( std::ceil( Vector2Distance( p1, p2 ) / step ) ) );
        for ( int s = 0; s < k; ++s )
        {
            const float u = static_cast<float>( s ) / k, u2 = u * u, u3 = u2 * u;
            const Vector2 q = ( p1 * 2.0f + ( p2 - p0 ) * u + ( p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3 ) * u2 +
                                ( p1 * 3.0f - p0 - p2 * 3.0f + p3 ) * u3 ) *
                              0.5f;
            out.push_back( q );
            if ( t ) t->push_back( static_cast<float>( i ) + u );
        }
    }
    out.push_back( pts.back() );
    if ( t ) t->push_back( static_cast<float>( n - 1 ) );
    return out;
}

/** @brief The nearest point of a polyline. */
struct NearestS
{
    int   m_seg = 0;        ///< segment index
    float m_t = 0.0f;       ///< 0..1 along it
    float m_dist = 1e6f;    ///< distance
    float m_side = 0.0f;    ///< +1 the point lies to the left of the line's direction (towards +x for a line along +z)
};

/**
 * @brief The nearest point of a dense polyline (a coarse pass over every fourth vertex, then the segments around the
 *        best one).
 * @param[in] poly  the polyline
 * @param[in] p     the point
 * @return where
 */
NearestS nearestOn( const std::vector<Vector2> &poly, Vector2 p )
{
    NearestS r;
    const int n = static_cast<int>( poly.size() );
    if ( n == 0 ) return r;
    if ( n == 1 )
    {
        r.m_dist = Vector2Distance( p, poly[0] );
        return r;
    }
    int   best = 0;
    float bestD = 1e30f;
    for ( int i = 0; i < n; i += 3 )
    {
        const float d = Vector2DistanceSqr( p, poly[i] );
        if ( d < bestD )
        {
            bestD = d;
            best = i;
        }
    }
    bestD = 1e30f;
    for ( int i = std::max( 0, best - 6 ); i < std::min( n - 1, best + 6 ); ++i )
    {
        const Vector2 a = poly[i], b = poly[i + 1], ab = b - a;
        const float   len2 = std::max( Vector2LengthSqr( ab ), 1e-8f );
        const float   t = clampf( Vector2DotProduct( p - a, ab ) / len2, 0.0f, 1.0f );
        const Vector2 q = a + ab * t;
        const float   d = Vector2DistanceSqr( p, q );
        if ( d < bestD )
        {
            bestD = d;
            r.m_seg = i;
            r.m_t = t;
            const Vector2 ap = p - a;
            // +x is left of +z: the cross product's sign flipped.
            r.m_side = ( ab.x * ap.y - ab.y * ap.x ) < 0.0f ? 1.0f : -1.0f;
        }
    }
    r.m_dist = std::sqrt( bestD );
    return r;
}

/** @return a hash of a position in [0, 1) (the scenery's hash2(): the same trees get the same forms) */
float hashPos( float x, float z )
{
    const float v = std::sin( x * 12.9898f + z * 78.233f ) * 43758.5453f;
    return v - std::floor( v );
}

/**
 * @brief A Gaussian bump.
 * @param[in] p  the point
 * @param[in] b  the bump
 * @return its height there
 */
float bump( Vector2 p, const BumpS &b )
{
    const float sigma = std::max( b.m_radius * 0.5f, 0.1f );
    return b.m_height * std::exp( -Vector2DistanceSqr( p, b.m_pos ) / ( 2.0f * sigma * sigma ) );
}

/**
 * @brief The ground on and beside a plateau.
 * @param[in] p  the point
 * @param[in] a  the plateau
 * @param[in] h  the ground's height without it
 * @return the height with it
 */
float plateau( Vector2 p, const PlateauS &a, float h )
{
    const float   turn = -a.m_angle * DegToRad, c = std::cos( turn ), s = std::sin( turn );
    const Vector2 d = p - a.m_centre;
    const float   r = std::min( a.m_corner, std::min( a.m_half.x, a.m_half.y ) );
    const Vector2 q = { std::fabs( d.x * c - d.y * s ) - a.m_half.x + r, std::fabs( d.x * s + d.y * c ) - a.m_half.y + r };
    const float   out = std::hypot( std::max( q.x, 0.0f ), std::max( q.y, 0.0f ) ) + std::min( std::max( q.x, q.y ), 0.0f ) - r;
    if ( out >= a.m_face ) return h;
    return lerpf( h, a.m_level + a.m_tilt.x * d.x + a.m_tilt.y * d.y, 1.0f - smooth01( out / a.m_face ) );
}

}   // namespace

float outlineMeasure( Vector2 p, Vector2 centre, Vector2 radii, float angle, float lobe, float phase )
{
    const float   a = -angle * DegToRad, c = std::cos( a ), s = std::sin( a );
    const Vector2 d = p - centre;
    const Vector2 l = { d.x * c - d.y * s, d.x * s + d.y * c };
    const float   q = std::sqrt( ( l.x * l.x ) / ( radii.x * radii.x ) + ( l.y * l.y ) / ( radii.y * radii.y ) );
    if ( lobe <= 0.0f ) return q;
    const float th = std::atan2( l.y / radii.y, l.x / radii.x );
    return q / ( 1.0f + lobe * std::cos( 2.0f * th + phase * DegToRad ) + 0.4f * lobe * std::sin( 3.0f * th ) );
}

float crownReach( const TreeS &t, float y )
{
    if ( y <= t.m_crownLo || y >= t.m_crownHi ) return 0.0f;
    const float span = std::max( t.m_crownHi - t.m_crownLo, 1e-3f );
    switch ( t.m_form )
    {
    case TreeFormE::CONIFER:
    {
        // A cone from its widest ring (a fifth of the height) to the tip. Below the ring the lowest tier's drooping rim
        // keeps that width down to crownLo (the tiers are drawn from there, the ball meets them there).
        const float ring = 0.18f * t.m_crownHi;
        return t.m_crown * ( t.m_crownHi - std::max( y, ring ) ) / std::max( t.m_crownHi - ring, 1e-3f );
    }
    case TreeFormE::POPLAR:
    case TreeFormE::JUNIPER:
    {
        // A column narrowing upwards, its top rounded off.
        const float f = ( y - t.m_crownLo ) / span;
        return lerpf( t.m_crown, t.m_crownTop, f ) * std::sqrt( std::min( 1.0f, ( 1.0f - f ) / 0.15f ) );
    }
    case TreeFormE::PINE:
    case TreeFormE::SEAPINE:
    case TreeFormE::WILLOW:
    {
        // A flat-bottomed crown of clumps (a willow's curtain of twigs): fuller towards its bottom and top.
        const float q = std::fabs( y - 0.5f * ( t.m_crownLo + t.m_crownHi ) ) / ( 0.5f * span );
        return t.m_crown * std::cbrt( std::max( 0.0f, 1.0f - q * q * q ) );
    }
    default:
    {
        const float q = ( y - 0.5f * ( t.m_crownLo + t.m_crownHi ) ) / ( 0.5f * span );
        return t.m_crown * std::sqrt( std::max( 0.0f, 1.0f - q * q ) );
    }
    }
}

float birchShare( ThemeE theme )
{
    switch ( theme )
    {
    case ThemeE::LAKES: return 0.32f;
    case ThemeE::LINKS: return 0.0f;
    case ThemeE::AUTUMN: return 0.08f;
    case ThemeE::ALPINE: return 0.04f;
    case ThemeE::ORCHARD: return 0.04f;
    case ThemeE::HEATH: return 0.55f;
    case ThemeE::VINEYARD: return 0.03f;
    default: return 0.14f;
    }
}

namespace
{
int g_buildThreads = 4;   ///< Terrain::buildThreads()

/**
 * @brief Shares rows among threads: each row only writes its own cells, so the result does not depend on their number.
 * @param[in] n   rows
 * @param[in] fn  fn( part, from, to ): the rows from .. to - 1 as one of g_buildThreads parts
 */
template <typename F>
void shareRows( int n, const F &fn )
{
    const int                parts = std::clamp( std::min( g_buildThreads, n / 16 ), 1, 16 );
    std::vector<std::thread> pool;
    for ( int k = 1; k < parts; ++k ) pool.emplace_back( [&fn, n, parts, k]() { fn( k, n * k / parts, n * ( k + 1 ) / parts ); } );
    fn( 0, 0, n / parts );
    for ( std::thread &t : pool ) t.join();
}

/**
 * @brief A cheap look before outlineMeasure(): no angle, no root.
 * @return the measure is surely above limit (with a margin well over the rounding); false says nothing
 */
bool outlineBeyond( Vector2 p, Vector2 centre, Vector2 radii, float lobe, float limit )
{
    const float r = std::max( radii.x, radii.y ) * ( 1.0f + 1.4f * std::max( lobe, 0.0f ) ) * limit * 1.02f;
    const float x = p.x - centre.x, z = p.y - centre.y;
    return x * x + z * z > r * r;
}
}   // namespace

void Terrain::buildThreads( int n )
{
    g_buildThreads = std::max( 1, n );
}

void Terrain::build( const HoleSpecS &hole )
{
    m_hole = hole;
    m_trees.clear();
    m_obstacles.clear();

    // The dense centre line with its widths and heights.
    std::vector<Vector2> ctrl;
    for ( const FairwayPointS &p : hole.m_fairway ) ctrl.push_back( p.m_pos );
    if ( ctrl.empty() )
    {
        ctrl.push_back( hole.m_tees.empty() ? Vector2{ 0, 0 } : hole.m_tees[0].m_pos );
        ctrl.push_back( hole.m_green.m_centre );
    }
    std::vector<float>   param;
    std::vector<Vector2> dense = densify( ctrl, 2.0f, &param );
    m_centre.clear();
    float along = 0.0f;
    for ( size_t i = 0; i < dense.size(); ++i )
    {
        if ( i > 0 ) along += Vector2Distance( dense[i - 1], dense[i] );
        CentreS c;
        c.m_pos = dense[i];
        c.m_along = along;
        const int   seg = std::min( static_cast<int>( param[i] ), static_cast<int>( hole.m_fairway.size() ) - 2 );
        const float f = param[i] - seg;
        if ( hole.m_fairway.size() >= 2 )
        {
            const FairwayPointS &a = hole.m_fairway[seg], &b = hole.m_fairway[seg + 1];
            c.m_width = lerpf( a.m_width, b.m_width, smooth01( f ) );
            c.m_height = lerpf( a.m_height, b.m_height, smooth01( f ) );
        }
        else
        {
            c.m_width = 0.0f;
            c.m_height = 0.0f;
        }
        m_centre.push_back( c );
    }

    // The grid's extent: the centre line and everything placed, plus the out-of-bounds distance and a margin.
    Vector2 lo = { 1e9f, 1e9f }, hi = { -1e9f, -1e9f };
    auto    grow = [&]( Vector2 p, float r )
    {
        lo.x = std::min( lo.x, p.x - r );
        lo.y = std::min( lo.y, p.y - r );
        hi.x = std::max( hi.x, p.x + r );
        hi.y = std::max( hi.y, p.y + r );
    };
    for ( const CentreS &c : m_centre ) grow( c.m_pos, hole.m_bounds + Margin );
    m_cell = FineCell;
    m_min = lo;
    m_nx = static_cast<int>( ( hi.x - lo.x ) / m_cell ) + 2;
    m_nz = static_cast<int>( ( hi.y - lo.y ) / m_cell ) + 2;

    // The coarse fields.
    m_cmin = lo;
    m_cnx = static_cast<int>( ( hi.x - lo.x ) / CoarseCell ) + 2;
    m_cnz = static_cast<int>( ( hi.y - lo.y ) / CoarseCell ) + 2;
    m_coarse.assign( static_cast<size_t>( m_cnx ) * m_cnz, CoarseS{} );
    std::vector<Vector2> line;
    for ( const CentreS &c : m_centre ) line.push_back( c.m_pos );
    const std::vector<Vector2> path = densify( hole.m_path, 2.0f );
    std::vector<std::vector<Vector2>> forests;
    std::vector<std::vector<Vector2>> altLines;   // split fairways: further strips (centre line, width)
    std::vector<std::vector<float>>   altWidths;
    for ( const std::vector<FairwayPointS> &alt : hole.m_altFairways )
    {
        std::vector<Vector2> ctl;
        for ( const FairwayPointS &q : alt ) ctl.push_back( q.m_pos );
        std::vector<float> par;
        altLines.push_back( densify( ctl, 2.0f, &par ) );
        std::vector<float> ws;
        for ( float f : par )
        {
            const int   seg = std::max( 0, std::min( static_cast<int>( f ), static_cast<int>( alt.size() ) - 2 ) );
            const float t = f - seg;
            ws.push_back( lerpf( alt[seg].m_width, alt[seg + 1].m_width, smooth01( t ) ) );
        }
        altWidths.push_back( ws );
    }
    for ( const ForestEdgeS &f : hole.m_forests ) forests.push_back( densify( f.m_path, 2.0f ) );
    shareRows( m_cnz, [&]( int, int from, int to )
    {
    for ( int j = from; j < to; ++j )
        for ( int i = 0; i < m_cnx; ++i )
        {
            const Vector2 p = { m_cmin.x + i * CoarseCell, m_cmin.y + j * CoarseCell };
            CoarseS      &c = m_coarse[static_cast<size_t>( j ) * m_cnx + i];
            const NearestS n = nearestOn( line, p );
            const CentreS &a = m_centre[n.m_seg], &b = m_centre[std::min( n.m_seg + 1, static_cast<int>( m_centre.size() ) - 1 )];
            c.m_dist = n.m_dist;
            c.m_along = lerpf( a.m_along, b.m_along, n.m_t );
            c.m_height = lerpf( a.m_height, b.m_height, n.m_t );
            const float w = lerpf( a.m_width, b.m_width, n.m_t );
            c.m_edge = w > 1.0f ? n.m_dist - w * 0.5f : n.m_dist + 30.0f;
            for ( size_t k = 0; k < altLines.size(); ++k )
            {
                const NearestS an = nearestOn( altLines[k], p );
                const float    aw = lerpf( altWidths[k][an.m_seg], altWidths[k][std::min( an.m_seg + 1, static_cast<int>( altLines[k].size() ) - 1 )], an.m_t );
                if ( an.m_dist < c.m_dist ) c.m_dist = an.m_dist;
                if ( aw > 1.0f ) c.m_edge = std::min( c.m_edge, an.m_dist - aw * 0.5f );
            }
            if ( !path.empty() ) c.m_path = nearestOn( path, p ).m_dist;
            for ( size_t f = 0; f < forests.size(); ++f )
            {
                const NearestS fn = nearestOn( forests[f], p );
                const ForestEdgeS &fe = hole.m_forests[f];
                if ( fn.m_side * fe.m_side > 0.0f && fn.m_dist < fe.m_depth )
                    c.m_forest = std::max( c.m_forest, 1.0f - smooth01( ( fn.m_dist - fe.m_depth + 4.0f ) / 4.0f ) );
            }
        }
    } );
    // The streams: their water levels along them from the terrain they run through, never rising downstream.
    for ( const StreamS &s : hole.m_streams )
    {
        const std::vector<Vector2> sp = densify( s.m_path, 2.0f );
        std::vector<float>         level( sp.size() );
        for ( size_t k = 0; k < sp.size(); ++k )
        {
            level[k] = baseHeight( sp[k].x, sp[k].y ) - 0.45f;
            if ( k > 0 ) level[k] = std::min( level[k], level[k - 1] );
        }
        for ( int j = 0; j < m_cnz; ++j )
            for ( int i = 0; i < m_cnx; ++i )
            {
                const Vector2  p = { m_cmin.x + i * CoarseCell, m_cmin.y + j * CoarseCell };
                CoarseS       &c = m_coarse[static_cast<size_t>( j ) * m_cnx + i];
                const NearestS n = nearestOn( sp, p );
                const float    d = n.m_dist - s.m_width * 0.5f;
                if ( d < c.m_stream )
                {
                    c.m_stream = d;
                    c.m_streamLevel = lerpf( level[n.m_seg], level[std::min( n.m_seg + 1, static_cast<int>( sp.size() ) - 1 )], n.m_t );
                    // A brook runs briskly down its line.
                    const Vector2 dir = Vector2Normalize( sp[std::min( n.m_seg + 1, static_cast<int>( sp.size() ) - 1 )] - sp[n.m_seg] );
                    c.m_flowX = dir.x * 0.8f;
                    c.m_flowZ = dir.y * 0.8f;
                }
            }
    }

    buildBands();

    // Levels of what is flattened: the green, the tees, the ponds.
    m_greenBase = baseHeight( hole.m_green.m_centre.x, hole.m_green.m_centre.y ) + 0.25f;
    m_teeLevel.clear();
    for ( const TeeS &t : hole.m_tees ) m_teeLevel.push_back( baseHeight( t.m_pos.x, t.m_pos.y ) + t.m_raise );
    m_pondLevel.clear();
    for ( const PondS &p : hole.m_ponds ) m_pondLevel.push_back( baseHeight( p.m_centre.x, p.m_centre.y ) - 0.35f );

    // The fine grid.
    const size_t count = static_cast<size_t>( m_nx ) * m_nz;
    m_height.assign( count, 0.0f );
    m_water.assign( count, NoWater );
    m_surface.assign( count, static_cast<unsigned char>( SurfaceE::ROUGH ) );
    Vector2 ranges[16];
    for ( Vector2 &r : ranges ) r = { 1e9f, -1e9f };
    shareRows( m_nz, [&]( int part, int from, int to )
    {
    Vector2 &range = ranges[part];
    for ( int j = from; j < to; ++j )
        for ( int i = 0; i < m_nx; ++i )
        {
            const float   x = m_min.x + i * m_cell, z = m_min.y + j * m_cell;
            const CoarseS c = coarseAt( x, z );
            const float   h = computeHeight( x, z, c );
            const size_t  k = idx( i, j );
            m_height[k] = h;
            range.x = std::min( range.x, h );
            range.y = std::max( range.y, h );
            const SurfaceE s = computeSurface( x, z, c );
            m_surface[k] = static_cast<unsigned char>( s );
            if ( s == SurfaceE::WATER )
            {
                float level = NoWater;
                for ( size_t p = 0; p < hole.m_ponds.size(); ++p )
                {
                    const PondS &pd = hole.m_ponds[p];
                    const float  pmm = outlineMeasure( { x, z }, pd.m_centre, pd.m_radii, pd.m_angle, pd.m_lobe );
                    if ( pmm < 1.0f && ( pd.m_inner <= 0.0f || pmm > pd.m_inner + 0.1f ) ) level = std::max( level, m_pondLevel[p] );
                }
                if ( c.m_stream < 0.0f ) level = std::max( level, c.m_streamLevel );
                if ( c.m_band < 0.0f ) level = std::max( level, c.m_bandLevel );
                m_water[k] = level;
            }
        }
    } );
    m_range = { 1e9f, -1e9f };
    for ( const Vector2 &r : ranges ) m_range = { std::min( m_range.x, r.x ), std::max( m_range.y, r.y ) };
    plantTrees();
}

unsigned long long Terrain::fingerprint() const
{
    unsigned long long f = 1469598103934665603ull;
    auto               eat = [&]( const void *d, size_t n )
    {
        const unsigned char *b = static_cast<const unsigned char *>( d );
        for ( size_t i = 0; i < n; ++i ) f = ( f ^ b[i] ) * 1099511628211ull;
    };
    eat( m_height.data(), m_height.size() * sizeof( float ) );
    eat( m_water.data(), m_water.size() * sizeof( float ) );
    eat( m_surface.data(), m_surface.size() );
    for ( const TreeS &t : m_trees )
    {
        const float v[] = { t.m_pos.x, t.m_pos.y, t.m_pos.z, t.m_height, t.m_crown, t.m_trunk, t.m_turn, t.m_scale.x, t.m_scale.y, t.m_crownLo, t.m_crownHi };
        eat( v, sizeof( v ) );
    }
    return f;
}

Terrain::CoarseS Terrain::coarseAt( float x, float z ) const
{
    const float fx = clampf( ( x - m_cmin.x ) / CoarseCell, 0.0f, m_cnx - 1.001f );
    const float fz = clampf( ( z - m_cmin.y ) / CoarseCell, 0.0f, m_cnz - 1.001f );
    const int   i = static_cast<int>( fx ), j = static_cast<int>( fz );
    const float u = fx - i, v = fz - j;
    const CoarseS &a = m_coarse[static_cast<size_t>( j ) * m_cnx + i], &b = m_coarse[static_cast<size_t>( j ) * m_cnx + i + 1];
    const CoarseS &c = m_coarse[static_cast<size_t>( j + 1 ) * m_cnx + i], &d = m_coarse[static_cast<size_t>( j + 1 ) * m_cnx + i + 1];
    auto mix4 = [&]( float CoarseS::*m ) { return lerpf( lerpf( a.*m, b.*m, u ), lerpf( c.*m, d.*m, u ), v ); };
    CoarseS r;
    r.m_edge = mix4( &CoarseS::m_edge );
    r.m_dist = mix4( &CoarseS::m_dist );
    r.m_along = mix4( &CoarseS::m_along );
    r.m_height = mix4( &CoarseS::m_height );
    r.m_path = mix4( &CoarseS::m_path );
    r.m_stream = mix4( &CoarseS::m_stream );
    r.m_streamLevel = mix4( &CoarseS::m_streamLevel );
    r.m_forest = mix4( &CoarseS::m_forest );
    if ( !m_hole.m_bands.empty() )
    {
        r.m_band = mix4( &CoarseS::m_band );
        r.m_bandLevel = mix4( &CoarseS::m_bandLevel );
        r.m_bandDepth = mix4( &CoarseS::m_bandDepth );
        r.m_bandBank = mix4( &CoarseS::m_bandBank );
        r.m_sea = mix4( &CoarseS::m_sea );
    }
    r.m_flowX = mix4( &CoarseS::m_flowX );
    r.m_flowZ = mix4( &CoarseS::m_flowZ );
    return r;
}

float Terrain::baseHeight( float x, float z ) const
{
    return baseHeight( x, z, coarseAt( x, z ) );
}

float Terrain::baseHeight( float x, float z, const CoarseS &c ) const
{
    const float   s = static_cast<float>( m_hole.m_seed % 97u ) * 13.7f;
    const float   edge = std::max( c.m_edge, 0.0f );
    float         h = c.m_height + m_hole.m_banks * std::min( edge, 45.0f );
    // Long, gentle swells everywhere (flatter on the fairway), finer lumps in the rough.
    const float swell = ( fbm( x * 0.016f + s, z * 0.016f - s ) - 0.5f ) * 2.0f;
    h += swell * m_hole.m_roughness * ( 0.45f + 1.9f * smooth01( edge / 30.0f ) );
    const float lumps = ( valueNoise( x * 0.11f + s, z * 0.11f ) - 0.5f ) * 0.45f;
    h += lumps * m_hole.m_roughness * smooth01( ( edge - 2.0f ) / 10.0f );
    for ( const BumpS &b : m_hole.m_hills ) h += bump( { x, z }, b );
    for ( const PlateauS &a : m_hole.m_plateaus ) h = plateau( { x, z }, a, h );
    return h;
}

float Terrain::computeHeight( float x, float z, const CoarseS &c ) const
{
    const Vector2 p = { x, z };
    float         h = baseHeight( x, z, c );

    // The green: a tilted plane with its own bumps, blended into the surroundings over a few metres.
    const GreenS &g = m_hole.m_green;
    const float   gr = 0.5f * ( g.m_radii.x + g.m_radii.y );
    const float   gm = outlineBeyond( p, g.m_centre, g.m_radii, g.m_lobe, 1.0f + 10.0f / gr ) ? 1e9f : greenMeasure( x, z );
    float         keep = 0.0f;   // how much the green and the tees hold their own ground (against a band's banks)
    if ( gm < 1.0f + 10.0f / gr )
    {
        float plane = m_greenBase + g.m_tilt.x * ( x - g.m_centre.x ) + g.m_tilt.y * ( z - g.m_centre.y );
        for ( const BumpS &b : g.m_bumps ) plane += bump( p, b );
        const float w = 1.0f - smooth01( ( gm - 1.0f ) * gr / 8.0f );
        h = lerpf( h, plane, w );
        keep = w;
    }
    // The tees: flat boxes, raised a little.
    for ( size_t t = 0; t < m_hole.m_tees.size(); ++t )
    {
        const TeeS   &tee = m_hole.m_tees[t];
        const Vector2 dir = m_centre.size() > 3 ? Vector2Normalize( m_centre[3].m_pos - m_centre[0].m_pos ) : Vector2{ 0, 1 };
        const Vector2 d = p - tee.m_pos;
        const float   v = Vector2DotProduct( d, dir ), u = d.x * dir.y - d.y * dir.x;
        const float   db = std::max( std::fabs( u ) - tee.m_size.x * 0.5f, std::fabs( v ) - tee.m_size.y * 0.5f );
        if ( db < 3.0f ) h = lerpf( h, m_teeLevel[t], 1.0f - smooth01( db / 3.0f ) );
        keep = std::max( keep, 1.0f - smooth01( ( db - 2.0f ) / 6.0f ) );
    }
    // A water band's banks: the ground near the shore lowered or raised to just above the band's one level, blended
    // into the terrain over a width that grows with the height made up (no steps along a river that runs downhill).
    if ( c.m_band >= 0.0f && c.m_band < 45.0f )
    {
        const float shore = c.m_bandLevel + 0.3f;
        const float reach = std::min( c.m_bandBank + 2.5f * std::fabs( h - shore ), 45.0f );
        const float k = ( 1.0f - smooth01( c.m_band / reach ) ) * ( 1.0f - keep );
        h = lerpf( h, shore, k );
    }
    // Bunkers: dug in, with a small lip.
    for ( const BunkerS &b : m_hole.m_bunkers )
    {
        if ( outlineBeyond( p, b.m_centre, b.m_radii, b.m_lobe, 1.4f ) ) continue;
        const float bm = outlineMeasure( p, b.m_centre, b.m_radii, b.m_angle, b.m_lobe, 30.0f );
        if ( bm > 1.4f ) continue;
        h -= b.m_depth * smooth01( ( 1.0f - bm ) / 0.3f );
        h += 0.22f * std::exp( -( ( bm - 1.07f ) / 0.09f ) * ( ( bm - 1.07f ) / 0.09f ) );
    }
    // Ponds: a hollow below the level, the banks above it.
    for ( size_t k = 0; k < m_hole.m_ponds.size(); ++k )
    {
        const PondS &pd = m_hole.m_ponds[k];
        if ( outlineBeyond( p, pd.m_centre, pd.m_radii, pd.m_lobe, 1.6f ) ) continue;
        const float  pm = outlineMeasure( p, pd.m_centre, pd.m_radii, pd.m_angle, pd.m_lobe );
        const float  level = m_pondLevel[k];
        if ( pm < 1.0f )
        {
            const float waterH = level - 0.15f - pd.m_depth * smooth01( ( 1.0f - pm ) / 0.5f );
            h = pd.m_inner > 0.0f ? lerpf( h, waterH, smooth01( ( pm - pd.m_inner ) / 0.15f ) ) : waterH;   // an island keeps its ground
        }
        else if ( pm < 1.6f )
            h = lerpf( std::max( h, level + 0.3f ), h, smooth01( ( pm - 1.0f ) / 0.6f ) );
    }
    // Streams: a channel, the banks above the water.
    if ( c.m_stream < 4.0f && !m_hole.m_streams.empty() )
    {
        const float level = c.m_streamLevel;
        if ( c.m_stream < 0.0f )
            h = level - 0.12f - m_hole.m_streams[0].m_depth * smooth01( -c.m_stream / 1.5f );
        else
            h = lerpf( std::max( h, level + 0.35f ), h, smooth01( c.m_stream / 4.0f ) );
    }
    // A water band's bed: shelving down from the shore to its depth over a few metres.
    if ( c.m_band < 0.0f ) h = c.m_bandLevel - 0.15f - c.m_bandDepth * smooth01( -c.m_band / 6.0f );
    return h;
}

SurfaceE Terrain::computeSurface( float x, float z, const CoarseS &c ) const
{
    const Vector2 p = { x, z };
    for ( const PondS &pd : m_hole.m_ponds )
    {
        if ( outlineBeyond( p, pd.m_centre, pd.m_radii, pd.m_lobe, 1.0f ) ) continue;
        const float pm = outlineMeasure( p, pd.m_centre, pd.m_radii, pd.m_angle, pd.m_lobe );
        if ( pm < 1.0f && ( pd.m_inner <= 0.0f || pm > pd.m_inner + 0.1f ) ) return SurfaceE::WATER;
    }
    if ( c.m_stream < 0.0f || c.m_band < 0.0f ) return SurfaceE::WATER;
    if ( c.m_dist > m_hole.m_bounds ) return SurfaceE::OB;
    for ( const BunkerS &b : m_hole.m_bunkers )
        if ( !outlineBeyond( p, b.m_centre, b.m_radii, b.m_lobe, 1.0f ) && outlineMeasure( p, b.m_centre, b.m_radii, b.m_angle, b.m_lobe, 30.0f ) < 1.0f )
            return SurfaceE::BUNKER;
    const GreenS &g = m_hole.m_green;
    const float   gr = 0.5f * ( g.m_radii.x + g.m_radii.y );
    const float   gm = outlineBeyond( p, g.m_centre, g.m_radii, g.m_lobe, 1.0f + 1.8f / gr ) ? 1e9f : greenMeasure( x, z );
    if ( gm < 1.0f ) return SurfaceE::PUTTING_GREEN;
    if ( gm < 1.0f + 1.8f / gr ) return SurfaceE::FRINGE;
    for ( const TeeS &tee : m_hole.m_tees )
    {
        const Vector2 dir = m_centre.size() > 3 ? Vector2Normalize( m_centre[3].m_pos - m_centre[0].m_pos ) : Vector2{ 0, 1 };
        const Vector2 d = p - tee.m_pos;
        const float   v = Vector2DotProduct( d, dir ), u = d.x * dir.y - d.y * dir.x;
        if ( std::fabs( u ) < tee.m_size.x * 0.5f && std::fabs( v ) < tee.m_size.y * 0.5f ) return SurfaceE::TEE;
    }
    if ( c.m_path < 1.25f ) return SurfaceE::PATH;
    if ( c.m_edge < 0.0f ) return SurfaceE::FAIRWAY;
    if ( c.m_edge < 2.2f ) return SurfaceE::SEMIROUGH;
    if ( c.m_forest > 0.5f ) return SurfaceE::FOREST;
    return SurfaceE::ROUGH;
}

float Terrain::greenMeasure( float x, float z ) const
{
    const GreenS &g = m_hole.m_green;
    return outlineMeasure( { x, z }, g.m_centre, g.m_radii, g.m_angle, g.m_lobe, g.m_lobePhase );
}

void Terrain::plantTrees()
{
    Rng                rng( m_hole.m_seed * 7919u + 17u );
    const float        gr = 0.5f * ( m_hole.m_green.m_radii.x + m_hole.m_green.m_radii.y );
    std::vector<int>   near;
    // Where a tree may stand: not on what is played, not in the water, not too close to the green, bunkers or tees.
    auto ok = [&]( Vector2 p, float fairwayGap, float spacing, float waterGap = 5.0f )
    {
        if ( p.x < m_min.x + 2.0f || p.y < m_min.y + 2.0f || p.x > gridMax().x - 2.0f || p.y > gridMax().y - 2.0f ) return false;
        const SurfaceE s = surfaceAt( p.x, p.y );
        if ( s != SurfaceE::ROUGH && s != SurfaceE::FOREST && s != SurfaceE::OB ) return false;
        const CoarseS c = coarseAt( p.x, p.y );
        if ( c.m_edge < fairwayGap || c.m_path < 3.0f || c.m_stream < 3.0f || c.m_band < waterGap ) return false;
        // Never on the line of play, and the tee shot's first metres stay open.
        if ( c.m_dist < 12.0f || ( c.m_along < 50.0f && c.m_dist < 22.0f ) ) return false;
        if ( greenMeasure( p.x, p.y ) < 1.0f + 7.0f / gr ) return false;
        for ( const BunkerS &b : m_hole.m_bunkers )
            if ( outlineMeasure( p, b.m_centre, b.m_radii, b.m_angle, b.m_lobe, 30.0f ) < 1.5f ) return false;
        for ( const PondS &pd : m_hole.m_ponds )
            if ( outlineMeasure( p, pd.m_centre, pd.m_radii, pd.m_angle, pd.m_lobe ) < 1.2f ) return false;
        for ( const TeeS &t : m_hole.m_tees )
            if ( Vector2Distance( p, t.m_pos ) < std::max( t.m_size.x, t.m_size.y ) * 0.5f + 6.0f ) return false;
        for ( const ClearingS &k : m_hole.m_master.m_clear )
            if ( Vector2Distance( p, k.m_centre ) < k.m_radius ) return false;
        for ( const TreeS &t : m_trees )
            if ( std::fabs( t.m_pos.x - p.x ) < spacing && std::fabs( t.m_pos.z - p.y ) < spacing &&
                 Vector2Distance( { t.m_pos.x, t.m_pos.z }, p ) < spacing )
                return false;
        return true;
    };
    auto plant = [&]( Vector2 p, float height, float conifers )
    {
        TreeS t;
        t.m_conifer = rng.uniform() < conifers;
        t.m_height = height * rng.range( 0.75f, 1.25f ) * ( t.m_conifer ? 1.1f : 1.0f );
        t.m_crown = t.m_height * ( t.m_conifer ? rng.range( 0.20f, 0.25f ) : rng.range( 0.28f, 0.36f ) );
        t.m_trunk = 0.16f + t.m_height * 0.012f;
        t.m_turn = rng.range( 0.0f, 2.0f * Pi );
        t.m_variant = t.m_conifer ? rng.below( 2 ) : rng.below( 3 );
        t.m_pos = { p.x, heightAt( p.x, p.y ) - 0.25f, p.y };
        m_trees.push_back( t );
    };
    // The forest edges: a jittered lattice through the band.
    for ( const ForestEdgeS &f : m_hole.m_forests )
    {
        const std::vector<Vector2> line = densify( f.m_path, 1.0f );
        float                      walked = 0.0f;
        for ( size_t k = 1; k < line.size(); ++k )
        {
            walked += Vector2Distance( line[k - 1], line[k] );
            if ( walked < f.m_spacing ) continue;
            walked = 0.0f;
            const Vector2 dir = Vector2Normalize( line[k] - line[k - 1] );
            const Vector2 left = { dir.y, -dir.x };   // +x is left of +z
            for ( float d = 0.0f; d < f.m_depth; d += f.m_spacing * 0.85f )
            {
                const Vector2 p = line[k] + left * ( f.m_side * ( d + rng.range( 0.0f, 0.8f ) * f.m_spacing * 0.5f ) ) +
                                  dir * rng.range( -0.45f, 0.45f ) * f.m_spacing;
                if ( ok( p, 4.0f, f.m_spacing * 0.55f ) ) plant( p, f.m_height, f.m_conifers );
            }
        }
    }
    // The groups.
    for ( const TreeGroupS &g : m_hole.m_treeGroups )
        for ( int n = 0, tries = 0; n < g.m_count && tries < g.m_count * 30; ++tries )
        {
            const float   a = rng.range( 0.0f, 2.0f * Pi ), r = g.m_radius * std::sqrt( rng.uniform() );
            const Vector2 p = g.m_centre + Vector2{ std::cos( a ), std::sin( a ) } * r;
            if ( !ok( p, 2.0f, 4.0f ) ) continue;
            plant( p, g.m_height, g.m_conifers );
            ++n;
        }
    // A few solitary trees in the wide rough, then the woods beyond the out-of-bounds line that close the hole in.
    for ( float z = m_min.y; z < gridMax().y; z += 22.0f )
        for ( float x = m_min.x; x < gridMax().x; x += 22.0f )
        {
            const Vector2 p = { x + rng.range( 0.0f, 22.0f ), z + rng.range( 0.0f, 22.0f ) };
            const CoarseS c = coarseAt( p.x, p.y );
            if ( c.m_edge > 14.0f && c.m_dist < m_hole.m_bounds - 4.0f && rng.uniform() < 0.25f && ok( p, 14.0f, 10.0f ) )
                plant( p, 15.0f, 0.15f );
        }
    for ( float z = m_min.y; z < gridMax().y; z += 6.5f )
        for ( float x = m_min.x; x < gridMax().x; x += 6.5f )
        {
            const Vector2 p = { x + rng.range( 0.0f, 6.0f ), z + rng.range( 0.0f, 6.0f ) };
            const CoarseS c = coarseAt( p.x, p.y );
            if ( c.m_dist > m_hole.m_bounds + 1.0f && rng.uniform() < 0.8f && ok( p, 10.0f, 3.5f ) )
                plant( p, 17.0f, 0.35f );
        }
    // The heath's junipers: dark columns alone or in little groups in the rough, out of play (the ball meets them).
    if ( m_hole.m_theme == ThemeE::HEATH )
        for ( float z = m_min.y; z < gridMax().y; z += 7.0f )
            for ( float x = m_min.x; x < gridMax().x; x += 7.0f )
            {
                const Vector2 p = { x + rng.range( 0.0f, 7.0f ), z + rng.range( 0.0f, 7.0f ) };
                const float   dense = 0.22f * smooth01( ( fbm( p.x * 0.04f + 17.0f, p.y * 0.04f ) - 0.45f ) / 0.15f );
                const float   h = rng.range( 1.3f, 3.4f ), wide = h * rng.range( 0.75f, 0.95f );
                if ( rng.uniform() > dense || waterLevelAt( p.x, p.y ) != NoWater || !ok( p, 7.0f, 2.5f ) ) continue;
                TreeS t;
                t.m_form = TreeFormE::JUNIPER;
                t.m_conifer = true;
                t.m_height = h;
                t.m_scale = { wide, h };
                t.m_trunk = 0.1f;
                t.m_turn = rng.range( 0.0f, 2.0f * Pi );
                t.m_variant = 0;
                t.m_pos = { p.x, heightAt( p.x, p.y ) - 0.05f, p.y };
                m_trees.push_back( t );
            }
    // The vineyard's willows on the river's banks, well away from play: obstacles like any tree.
    if ( m_hole.m_theme == ThemeE::VINEYARD && !m_hole.m_bands.empty() )
        for ( float z = m_min.y; z < gridMax().y; z += 3.0f )
            for ( float x = m_min.x; x < gridMax().x; x += 3.0f )
            {
                const Vector2 p = { x + rng.range( 0.0f, 3.0f ), z + rng.range( 0.0f, 3.0f ) };
                const CoarseS c = coarseAt( p.x, p.y );
                if ( c.m_band < 1.5f || c.m_band > 4.5f || c.m_sea > 0.5f || rng.uniform() > 0.06f ) continue;
                bool crowded = false;
                for ( const TreeS &o : m_trees ) crowded = crowded || ( o.m_form == TreeFormE::WILLOW && Vector2Distance( { o.m_pos.x, o.m_pos.z }, p ) < 14.0f );
                if ( crowded || !ok( p, 20.0f, 5.0f, 1.0f ) ) continue;
                const float h = rng.range( 7.0f, 10.0f );
                TreeS       t;
                t.m_form = TreeFormE::WILLOW;
                t.m_conifer = false;
                t.m_height = h;
                t.m_scale = { h, h };
                t.m_trunk = 0.16f + h * 0.02f;
                t.m_turn = rng.range( 0.0f, 2.0f * Pi );
                t.m_variant = 0;
                t.m_pos = { p.x, heightAt( p.x, p.y ) - 0.1f, p.y };
                m_trees.push_back( t );
            }
    dressTrees();
    thinSightLines();

    // The lookup cells.
    m_bnx = static_cast<int>( ( gridMax().x - m_min.x ) / BucketSize ) + 1;
    m_bnz = static_cast<int>( ( gridMax().y - m_min.y ) / BucketSize ) + 1;
    m_buckets.assign( static_cast<size_t>( m_bnx ) * m_bnz, {} );
    for ( size_t t = 0; t < m_trees.size(); ++t )
    {
        const int i = std::clamp( static_cast<int>( ( m_trees[t].m_pos.x - m_min.x ) / BucketSize ), 0, m_bnx - 1 );
        const int j = std::clamp( static_cast<int>( ( m_trees[t].m_pos.z - m_min.y ) / BucketSize ), 0, m_bnz - 1 );
        m_buckets[static_cast<size_t>( j ) * m_bnx + i].push_back( static_cast<int>( t ) );
    }
}

void Terrain::dressTrees()
{
    const ThemeE theme = m_hole.m_theme;
    const float  birch = birchShare( theme );
    std::vector<TreeS> kept;
    kept.reserve( m_trees.size() );
    for ( TreeS t : m_trees )
    {
        const float x = t.m_pos.x, z = t.m_pos.z;
        if ( t.m_form != TreeFormE::JUNIPER && t.m_form != TreeFormE::WILLOW )
        {
            if ( surfaceAt( x, z ) == SurfaceE::OB )
            {
                // The woods beyond out of bounds follow the landscape: none on the dunes but a few pines, spruce groups
                // in the mountains, pine and birch groves on the heath, trees here and there among the vines.
                const float u2 = hashPos( z + 3.1f, x - 7.7f );
                if ( theme == ThemeE::LINKS && u2 > 0.05f ) continue;
                if ( theme == ThemeE::ALPINE && ( fbm( x * 0.025f + 4.0f, z * 0.025f ) < 0.58f || u2 < 0.35f ) ) continue;
                if ( theme == ThemeE::HEATH && ( fbm( x * 0.018f + 9.0f, z * 0.018f ) < 0.6f || u2 < 0.6f ) ) continue;
                if ( theme == ThemeE::VINEYARD && ( fbm( x * 0.02f + 2.0f, z * 0.02f ) < 0.62f || u2 < 0.75f ) ) continue;
                t.m_conifer = u2 < m_hole.m_woodConifers;
                t.m_crown = t.m_height * ( t.m_conifer ? 0.22f : 0.32f );
            }
            const float u = hashPos( x, z );
            if ( t.m_conifer )
                t.m_form = theme == ThemeE::LINKS ? TreeFormE::SEAPINE
                         : theme == ThemeE::HEATH ? TreeFormE::PINE
                         : theme == ThemeE::VINEYARD && hashPos( x + 1.7f, z ) < 0.8f ? TreeFormE::POPLAR
                                                                                      : TreeFormE::CONIFER;
            else
            {
                t.m_form = u < birch ? TreeFormE::BIRCH : TreeFormE::BROAD;
                // The vineyard: willows among the broadleaves, and its tall trees are poplars.
                if ( theme == ThemeE::VINEYARD && u >= birch && u < birch + 0.05f ) t.m_form = TreeFormE::WILLOW;
                if ( theme == ThemeE::VINEYARD && t.m_height >= 19.0f ) t.m_form = TreeFormE::POPLAR;
            }
            // The scale the scenery draws the prototype at (they are 1 m tall, their crowns as wide as below).
            const float sx = t.m_crown / ( t.m_conifer ? 0.24f : t.m_form == TreeFormE::BIRCH ? 0.26f : 0.32f );
            t.m_scale = { t.m_form == TreeFormE::POPLAR && !t.m_conifer ? sx * 1.35f : sx, t.m_height };
        }
        // The crown the ball meets, measured off the prototype as drawn (offsets turn with the tree).
        const float h = t.m_height, sx = t.m_scale.x;
        const int   v = t.m_variant % 2;
        float       off = 0.0f;
        t.m_crownTop = 0.0f;
        switch ( t.m_form )
        {
        case TreeFormE::BROAD:
            // A round crown from a third of the height up (on the coast lower, flatter and pushed aside, wind-shorn).
            t.m_crownLo = ( theme == ThemeE::LINKS ? 0.3f : 0.34f ) * h, t.m_crownHi = ( theme == ThemeE::LINKS ? 0.82f : 1.0f ) * h;
            t.m_trunkTop = 0.42f * h;
            off = theme == ThemeE::LINKS ? 0.08f * sx : 0.0f;
            break;
        case TreeFormE::BIRCH:
            t.m_crown = 0.29f * sx;
            t.m_crownLo = 0.38f * h, t.m_crownHi = 0.98f * h, t.m_trunkTop = 0.5f * h;
            break;
        case TreeFormE::CONIFER: t.m_crownLo = 0.1f * h, t.m_crownHi = h, t.m_trunkTop = 0.3f * h; break;   // the lowest tier's rim droops to 0.09 h
        case TreeFormE::POPLAR:
            t.m_crown = 0.17f * sx, t.m_crownTop = 0.07f * sx;
            t.m_crownLo = 0.08f * h, t.m_crownHi = 0.97f * h, t.m_trunkTop = 0.4f * h;
            break;
        case TreeFormE::WILLOW:
            t.m_crown = 0.37f * sx;
            t.m_crownLo = 0.24f * h, t.m_crownHi = 0.88f * h, t.m_trunkTop = 0.46f * h;
            off = 0.04f * sx;
            break;
        case TreeFormE::PINE:
            t.m_crown = 0.27f * sx;
            t.m_crownLo = 0.57f * h, t.m_crownHi = 0.92f * h, t.m_trunkTop = 0.8f * h;
            off = ( 0.03f + 0.02f * v ) * sx;
            break;
        case TreeFormE::SEAPINE:
            t.m_crown = 0.28f * sx;
            t.m_crownLo = 0.31f * h, t.m_crownHi = 0.73f * h, t.m_trunkTop = 0.46f * h;
            off = ( 0.15f + 0.03f * v ) * sx;
            break;
        case TreeFormE::JUNIPER:
            t.m_crown = 0.25f * sx, t.m_crownTop = 0.1f * sx;
            t.m_crownLo = 0.0f, t.m_crownHi = 0.95f * h, t.m_trunkTop = 0.8f * h;
            t.m_trunk = 0.35f * t.m_crown;   // dense down to the ground: a rolling ball bounces off it
            break;
        }
        // The prototype's +x turned as the instance turns it (MatrixRotateY: x' = x cos a, z' = -x sin a).
        t.m_crownOff = { off * std::cos( t.m_turn ), -off * std::sin( t.m_turn ) };
        kept.push_back( t );
    }
    m_trees.swap( kept );
}

void Terrain::thinSightLines()
{
    if ( m_centre.size() < 4 ) return;
    // Where the aiming camera stands on the tee: a few metres behind and above the ball.
    const Vector3 teeAt = tee();
    const Vector2 dir = Vector2Normalize( m_centre[std::min<size_t>( 20, m_centre.size() - 1 )].m_pos - m_centre[0].m_pos );
    const Vector3 eye = teeAt - Vector3{ dir.x, 0.0f, dir.y } * 6.5f + Vector3{ 0.0f, 2.6f, 0.0f };
    std::vector<char> blocks( m_trees.size(), 0 );
    const int         step = 6;   // every 3 m
    for ( int j = 0; j < m_nz; j += step )
        for ( int i = 0; i < m_nx; i += step )
        {
            const float level = m_water[idx( i, j )];
            if ( level <= NoWater * 0.5f ) continue;
            const float x = m_min.x + i * m_cell, z = m_min.y + j * m_cell;
            if ( level < m_height[idx( i, j )] + 0.02f ) continue;
            const CoarseS c = coarseAt( x, z );
            if ( c.m_dist > 45.0f || c.m_along < 40.0f || c.m_along > m_centre.back().m_along ) continue;   // near the line of play
            const Vector3 w = { x, level + 0.15f, z };
            const Vector3 d = w - eye;
            const Vector2 dxz = { d.x, d.z };
            const float   l2 = std::max( Vector2LengthSqr( dxz ), 1e-4f );
            for ( size_t k = 0; k < m_trees.size(); ++k )
            {
                const TreeS  &t = m_trees[k];
                const Vector2 tc = { t.m_pos.x + t.m_crownOff.x, t.m_pos.z + t.m_crownOff.y };
                const float   u = Vector2DotProduct( tc - Vector2{ eye.x, eye.z }, dxz ) / l2;
                if ( u <= 0.02f || u >= 0.97f ) continue;
                const Vector3 q = eye + d * u;
                const float   dc = Vector2Distance( { q.x, q.z }, tc ), dt = Vector2Distance( { q.x, q.z }, { t.m_pos.x, t.m_pos.z } );
                const float   y = q.y - t.m_pos.y;
                if ( dc < crownReach( t, y ) * 0.9f || ( dt < t.m_trunk + 0.2f && y < t.m_trunkTop ) ) blocks[k] = 1;
            }
        }
    // Thinned, not cleared: about two of three trees in the sight lines go (the woods stay woods).
    std::vector<TreeS> kept;
    kept.reserve( m_trees.size() );
    for ( size_t k = 0; k < m_trees.size(); ++k )
        if ( !blocks[k] || hashPos( m_trees[k].m_pos.x * 1.3f + 5.0f, m_trees[k].m_pos.z ) > 0.65f ) kept.push_back( m_trees[k] );
    m_trees.swap( kept );
}

void Terrain::buildBands()
{
    m_bandLevel.clear();
    const std::vector<WaterBandS> &bands = m_hole.m_bands;
    const float                    s = static_cast<float>( m_hole.m_seed % 97u ) * 5.3f;
    for ( size_t bi = 0; bi < bands.size(); ++bi )
    {
        const WaterBandS &band = bands[bi];
        if ( band.m_path.empty() )
        {
            m_bandLevel.push_back( NoWater );
            continue;
        }
        // The dense centre line, its widths and the distance along it.
        std::vector<Vector2> ctl;
        for ( const BandPointS &q : band.m_path ) ctl.push_back( q.m_pos );
        std::vector<float>         par;
        const std::vector<Vector2> line = densify( ctl, 2.0f, &par );
        const int                  n = static_cast<int>( line.size() );
        const int                  last = std::max( 0, static_cast<int>( band.m_path.size() ) - 2 );
        std::vector<float>         width( n ), along( n, 0.0f );
        for ( int k = 0; k < n; ++k )
        {
            const int   seg = std::clamp( static_cast<int>( par[k] ), 0, last );
            const float f = par[k] - seg;
            width[k] = band.m_path.size() >= 2 ? lerpf( band.m_path[seg].m_width, band.m_path[seg + 1].m_width, smooth01( f ) ) : band.m_path[0].m_width;
            if ( k > 0 ) along[k] = along[k - 1] + Vector2Distance( line[k - 1], line[k] );
        }
        // The shoreline sways in and out a little, each side on its own.
        auto sway = [&]( float a, float side ) { return band.m_sway * ( fbm( a * 0.02f + s + bi * 3.1f, side * 4.7f + 1.3f ) - 0.5f ) * 2.0f; };
        // One level for the whole band: the low quarter of the ground along both shores, less 0.35 m.
        float level = band.m_level;
        if ( level <= WaterBandS::FromTerrain * 0.5f )
        {
            std::vector<float> ground;
            const Vector2      lo = m_min + Vector2{ 4.0f, 4.0f }, hi = gridMax() - Vector2{ 4.0f, 4.0f };
            for ( int k = 0; k < n; k += 2 )
            {
                const Vector2 d = Vector2Normalize( line[std::min( k + 1, n - 1 )] - line[std::max( k - 1, 0 )] );
                const Vector2 left = { d.y, -d.x };
                for ( float side : { 1.0f, -1.0f } )
                {
                    const Vector2 q = line[k] + left * ( side * ( width[k] * 0.5f + sway( along[k], side ) + 1.0f ) );
                    if ( q.x > lo.x && q.y > lo.y && q.x < hi.x && q.y < hi.y ) ground.push_back( baseHeight( q.x, q.y ) );
                }
            }
            if ( ground.empty() ) ground.push_back( baseHeight( line[n / 2].x, line[n / 2].y ) );
            std::sort( ground.begin(), ground.end() );
            level = ground[ground.size() / 4] - 0.35f;
        }
        m_bandLevel.push_back( level );
        // Only the cells the band, its banks and the trees on them can reach.
        Vector2 bmin = line[0], bmax = line[0];
        for ( int k = 0; k < n; ++k )
        {
            const float r = width[k] * 0.5f + band.m_sway + 60.0f;
            bmin = Vector2Min( bmin, line[k] - Vector2{ r, r } ), bmax = Vector2Max( bmax, line[k] + Vector2{ r, r } );
        }
        const int i0 = std::max( 0, static_cast<int>( ( bmin.x - m_cmin.x ) / CoarseCell ) ), i1 = std::min( m_cnx - 1, static_cast<int>( ( bmax.x - m_cmin.x ) / CoarseCell ) + 1 );
        const int j0 = std::max( 0, static_cast<int>( ( bmin.y - m_cmin.y ) / CoarseCell ) ), j1 = std::min( m_cnz - 1, static_cast<int>( ( bmax.y - m_cmin.y ) / CoarseCell ) + 1 );
        for ( int j = j0; j <= j1; ++j )
            for ( int i = i0; i <= i1; ++i )
            {
                const Vector2  p = { m_cmin.x + i * CoarseCell, m_cmin.y + j * CoarseCell };
                CoarseS       &c = m_coarse[static_cast<size_t>( j ) * m_cnx + i];
                const NearestS nn = nearestOn( line, p );
                const int      b = std::min( nn.m_seg + 1, n - 1 );
                const float    w = lerpf( width[nn.m_seg], width[b], nn.m_t ), a = lerpf( along[nn.m_seg], along[b], nn.m_t );
                const float    d = nn.m_dist - w * 0.5f - sway( a, nn.m_side );
                if ( d >= c.m_band ) continue;
                c.m_band = d;
                c.m_bandLevel = level;
                c.m_bandDepth = band.m_depth;
                c.m_bandBank = band.m_bank;
                c.m_sea = band.m_sea ? 1.0f : 0.0f;
                if ( d < c.m_stream )
                {
                    const Vector2 dir = b != nn.m_seg ? Vector2Normalize( line[b] - line[nn.m_seg] ) : Vector2{ 0.0f, 1.0f };
                    const float   f = band.m_sea ? 0.0f : band.m_flow;
                    c.m_flowX = dir.x * f;
                    c.m_flowZ = dir.y * f;
                }
            }
    }
}

Vector2 Terrain::flowAt( float x, float z ) const
{
    if ( m_coarse.empty() ) return { 0.0f, 0.0f };
    const CoarseS c = coarseAt( x, z );
    return { c.m_flowX, c.m_flowZ };
}

bool Terrain::seaAt( float x, float z ) const
{
    if ( m_coarse.empty() || m_hole.m_bands.empty() ) return false;
    const CoarseS c = coarseAt( x, z );
    return c.m_sea > 0.5f && c.m_band < 2.0f;
}

float Terrain::bandDistance( float x, float z ) const
{
    if ( m_coarse.empty() || m_hole.m_bands.empty() ) return 1e6f;
    return coarseAt( x, z ).m_band;
}

void Terrain::treesNear( float x, float z, float radius, std::vector<int> &out ) const
{
    out.clear();
    if ( m_buckets.empty() ) return;
    const int i0 = std::clamp( static_cast<int>( ( x - radius - m_min.x ) / BucketSize ), 0, m_bnx - 1 );
    const int i1 = std::clamp( static_cast<int>( ( x + radius - m_min.x ) / BucketSize ), 0, m_bnx - 1 );
    const int j0 = std::clamp( static_cast<int>( ( z - radius - m_min.y ) / BucketSize ), 0, m_bnz - 1 );
    const int j1 = std::clamp( static_cast<int>( ( z + radius - m_min.y ) / BucketSize ), 0, m_bnz - 1 );
    for ( int j = j0; j <= j1; ++j )
        for ( int i = i0; i <= i1; ++i )
            for ( int t : m_buckets[static_cast<size_t>( j ) * m_bnx + i] )
            {
                const float dx = m_trees[t].m_pos.x - x, dz = m_trees[t].m_pos.z - z;
                if ( dx * dx + dz * dz < radius * radius ) out.push_back( t );
            }
}

float Terrain::heightAt( float x, float z ) const
{
    if ( m_height.empty() ) return 0.0f;
    const float fx = clampf( ( x - m_min.x ) / m_cell, 0.0f, m_nx - 1.001f );
    const float fz = clampf( ( z - m_min.y ) / m_cell, 0.0f, m_nz - 1.001f );
    const int   i = static_cast<int>( fx ), j = static_cast<int>( fz );
    const float u = fx - i, v = fz - j;
    const float a = m_height[idx( i, j )], b = m_height[idx( i + 1, j )];
    const float c = m_height[idx( i, j + 1 )], d = m_height[idx( i + 1, j + 1 )];
    return lerpf( lerpf( a, b, u ), lerpf( c, d, u ), v );
}

Vector3 Terrain::normalAt( float x, float z ) const
{
    const float e = m_cell;
    const float hx = heightAt( x - e, z ) - heightAt( x + e, z );
    const float hz = heightAt( x, z - e ) - heightAt( x, z + e );
    return Vector3Normalize( { hx, 2.0f * e, hz } );
}

SurfaceE Terrain::surfaceAt( float x, float z ) const
{
    if ( m_surface.empty() ) return SurfaceE::OB;
    const int i = static_cast<int>( std::lround( ( x - m_min.x ) / m_cell ) );
    const int j = static_cast<int>( std::lround( ( z - m_min.y ) / m_cell ) );
    if ( i < 0 || j < 0 || i >= m_nx || j >= m_nz ) return SurfaceE::OB;
    return static_cast<SurfaceE>( m_surface[idx( i, j )] );
}

float Terrain::waterLevelAt( float x, float z ) const
{
    if ( m_water.empty() ) return NoWater;
    const int i = static_cast<int>( std::lround( ( x - m_min.x ) / m_cell ) );
    const int j = static_cast<int>( std::lround( ( z - m_min.y ) / m_cell ) );
    if ( i < 0 || j < 0 || i >= m_nx || j >= m_nz ) return NoWater;
    return m_water[idx( i, j )];
}

float Terrain::alongAt( float x, float z ) const
{
    return coarseAt( x, z ).m_along;
}

float Terrain::fairwayEdgeAt( float x, float z ) const
{
    return coarseAt( x, z ).m_edge;
}

Vector3 Terrain::tee() const
{
    const Vector2 t = m_hole.m_tees.empty() ? Vector2{ 0, 0 } : m_hole.m_tees[0].m_pos;
    return { t.x, heightAt( t.x, t.y ), t.y };
}

Vector3 Terrain::pin() const
{
    const Vector2 p = m_hole.m_green.m_pin;
    return { p.x, heightAt( p.x, p.y ), p.y };
}

Vector2 Terrain::centreAt( float along ) const
{
    if ( m_centre.empty() ) return { 0, 0 };
    if ( along <= 0.0f ) return m_centre.front().m_pos;
    for ( size_t i = 1; i < m_centre.size(); ++i )
        if ( m_centre[i].m_along >= along )
        {
            const float f = ( along - m_centre[i - 1].m_along ) / std::max( m_centre[i].m_along - m_centre[i - 1].m_along, 1e-4f );
            return Vector2Lerp( m_centre[i - 1].m_pos, m_centre[i].m_pos, f );
        }
    return m_centre.back().m_pos;
}

float Terrain::alongOf( Vector2 p ) const
{
    std::vector<Vector2> line;
    line.reserve( m_centre.size() );
    for ( const CentreS &c : m_centre ) line.push_back( c.m_pos );
    const NearestS n = nearestOn( line, p );
    if ( m_centre.empty() ) return 0.0f;
    const int b = std::min( n.m_seg + 1, static_cast<int>( m_centre.size() ) - 1 );
    return lerpf( m_centre[n.m_seg].m_along, m_centre[b].m_along, n.m_t );
}

}   // namespace evergreen
