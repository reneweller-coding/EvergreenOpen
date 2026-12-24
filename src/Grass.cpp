/**
 * @file Grass.cpp
 * @brief The grass: distance fields and tones of a hole, the tile of blades, which tiles are drawn.
 * @author Rene Weller
 */
#include "Grass.h"

#include "GrassShaders.h"
#include "MathUtil.h"
#include "Rng.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <future>

namespace evergreen
{

namespace
{

constexpr float TileSize = 4.0f;     ///< a tile of blades (m)
constexpr int   TileBlades = 2800;   ///< blades of a full tile
constexpr int   MostTiles = 2048;    ///< tiles drawn in a frame at most
constexpr int   Buckets = 6;         ///< steps of how much of a tile is drawn
constexpr float Fractions[Buckets] = { 1.0f, 0.6f, 0.35f, 0.2f, 0.115f, 0.065f };   ///< ... the share of its blades
constexpr float FullTo = 7.0f;                                                      ///< the full density up to here (m)
constexpr float BentTo = 13.0f;   ///< blades of two joints up to here, plain ones beyond (m)
constexpr float MownTo = 15.0f;   ///< the last blades on mown grass (m; GrassBladeVs has it too)
enum BareE : char
{
    WILD = 0,
    BARE,
    MOWN
};   ///< a tile of the hole: wild grass on it, nothing at all, mown grass only
constexpr float FairwayStripe = 5.0f, TeeStripe = 1.4f;   ///< the stripes' widths (m)

/** @brief A place pressed down. */
struct PressS
{
    Vector4 m_line{};   ///< from (x, z) to (x, z)
    Vector4 m_how{};    ///< radius, the height that stays, how far the blades lean out, unused
};

PressS g_press[GrassPresses];   ///< this frame's places
int    g_presses = 0;           ///< how many

/**
 * @brief The squared distance to the nearest set cell along one line (Felzenszwalb and Huttenlocher's lower envelope).
 * @param[in,out] f     the line's values, overwritten with the result
 * @param[in]     n     its length
 * @param[in]     step  from one value to the next
 * @param[in,out] work  room for 4 n + 4 floats
 */
void distanceLine( float *f, int n, int step, std::vector<float> &work )
{
    float *g = work.data(), *z = g + n, *v = z + n + 1;
    for ( int i = 0; i < n; ++i ) g[i] = f[static_cast<size_t>( i ) * step];
    int k = 0;
    v[0] = 0.0f;
    z[0] = -1e12f, z[1] = 1e12f;
    for ( int q = 1; q < n; ++q )
    {
        const float fq = static_cast<float>( q );
        float       s = 0.0f;
        for ( ;; )
        {
            const float p = v[k];
            s = ( ( g[q] + fq * fq ) - ( g[static_cast<int>( p )] + p * p ) ) / ( 2.0f * ( fq - p ) );
            if ( s > z[k] || k == 0 ) break;
            --k;
        }
        if ( s <= z[k] ) s = z[k];
        ++k;
        v[k] = fq;
        z[k] = s;
        z[k + 1] = 1e12f;
    }
    k = 0;
    for ( int q = 0; q < n; ++q )
    {
        while ( z[k + 1] < static_cast<float>( q ) ) ++k;
        const float d = static_cast<float>( q ) - v[k];
        f[static_cast<size_t>( q ) * step] = d * d + g[static_cast<int>( v[k] )];
    }
}

/**
 * @brief Signed distances from the edge of a set of cells (inside positive), smoothed so the edge runs clean over the
 *        grid's steps.
 * @param[in] in    1 inside, 0 outside
 * @param[in] nx    columns
 * @param[in] nz    rows
 * @param[in] cell  metres a cell
 * @param[in] passes  how often it is smoothed
 * @return metres, one per cell
 */
std::vector<float> signedDistance( const std::vector<unsigned char> &in, int nx, int nz, float cell, int passes )
{
    const size_t       count = in.size();
    const float        Far = 1e6f;
    std::vector<float> out( count ), work( static_cast<size_t>( std::max( nx, nz ) ) * 4 + 4 );
    for ( int side = 0; side < 2; ++side )
    {
        // The distance from every cell of this side to the nearest one of the other.
        std::vector<float> d( count );
        for ( size_t i = 0; i < count; ++i ) d[i] = ( in[i] != 0 ) == ( side == 0 ) ? Far : 0.0f;
        for ( int j = 0; j < nz; ++j ) distanceLine( &d[static_cast<size_t>( j ) * nx], nx, 1, work );
        for ( int i = 0; i < nx; ++i ) distanceLine( &d[static_cast<size_t>( i )], nz, nx, work );
        for ( size_t i = 0; i < count; ++i )
            if ( ( in[i] != 0 ) == ( side == 0 ) )
                out[i] = ( side == 0 ? 1.0f : -1.0f ) * ( std::sqrt( d[i] ) - 0.5f ) * cell;
    }
    // Passes of 1 4 6 4 1 each way.
    std::vector<float> tmp( count );
    for ( int pass = 0; pass < passes; ++pass )
    {
        for ( int j = 0; j < nz; ++j )
            for ( int i = 0; i < nx; ++i )
            {
                const float *row = &out[static_cast<size_t>( j ) * nx];
                auto         at = [&]( int k ) { return row[std::clamp( k, 0, nx - 1 )]; };
                tmp[static_cast<size_t>( j ) * nx + i] =
                    ( at( i - 2 ) + at( i + 2 ) + 4.0f * ( at( i - 1 ) + at( i + 1 ) ) + 6.0f * at( i ) ) / 16.0f;
            }
        for ( int j = 0; j < nz; ++j )
            for ( int i = 0; i < nx; ++i )
            {
                auto at = [&]( int k ) { return tmp[static_cast<size_t>( std::clamp( k, 0, nz - 1 ) ) * nx + i]; };
                out[static_cast<size_t>( j ) * nx + i] =
                    ( at( j - 2 ) + at( j + 2 ) + 4.0f * ( at( j - 1 ) + at( j + 1 ) ) + 6.0f * at( j ) ) / 16.0f;
            }
    }
    return out;
}

/**
 * @brief Runs over rows on a few threads (rows must not depend on each other).
 * @param[in] rows  how many
 * @param[in] row   does one
 */
void overRows( int rows, const std::function<void( int )> &row )
{
    constexpr int                  Slices = 4;
    std::vector<std::future<void>> parts;
    for ( int k = 0; k < Slices; ++k )
        parts.push_back( std::async( std::launch::async,
                                     [&row, k, rows]()
                                     {
                                         for ( int j = rows * k / Slices; j < rows * ( k + 1 ) / Slices; ++j ) row( j );
                                     } ) );
    for ( std::future<void> &p : parts ) p.get();
}

/** @return a signed distance as a byte of the field */
unsigned char fieldByte( float metres )
{
    return static_cast<unsigned char>(
        clampf( ( metres / ( 2.0f * GrassFieldReach ) + 0.5f ) * 255.0f + 0.5f, 0.0f, 255.0f ) );
}

/** @return a colour as 0..1 */
Vector3 rgb( Color c )
{
    return { c.r / 255.0f, c.g / 255.0f, c.b / 255.0f };
}

/** @brief The share of the blades alive at a distance (GrassBladeVs has the same rule). */
float shareAt( float d, float full, float density )
{
    return density * std::min( 1.0f, std::pow( full / std::max( d, 0.1f ), 1.5f ) );
}

/**
 * @brief The tile of blades: in small clumps that lean together, sorted so that the first ones of the mesh are spread
 *        evenly over the tile (a tile far away draws only those).
 * @param[in] bent  blades of two joints (five vertices), else plain triangles
 * @return the mesh
 */
Mesh bladeTile( bool bent )
{
    Rng rng( 90210 );
    // The clumps.
    struct ClumpS
    {
        Vector2 m_at;
        float   m_turn, m_size;
    };
    std::vector<ClumpS> clumps;
    const int           cells = 10;
    for ( int j = 0; j < cells; ++j )
        for ( int i = 0; i < cells; ++i )
            clumps.push_back( { { ( i + rng.uniform() ) * TileSize / cells, ( j + rng.uniform() ) * TileSize / cells },
                                rng.uniform(),
                                rng.range( 0.72f, 1.22f ) } );
    Mesh      m = {};
    const int per = bent ? 5 : 3, tris = bent ? 3 : 1;
    m.vertexCount = TileBlades * per;
    m.triangleCount = TileBlades * tris;
    m.vertices = static_cast<float *>( MemAlloc( static_cast<unsigned>( m.vertexCount * 3 * sizeof( float ) ) ) );
    m.texcoords = static_cast<float *>( MemAlloc( static_cast<unsigned>( m.vertexCount * 2 * sizeof( float ) ) ) );
    m.texcoords2 = static_cast<float *>( MemAlloc( static_cast<unsigned>( m.vertexCount * 2 * sizeof( float ) ) ) );
    m.indices = static_cast<unsigned short *>(
        MemAlloc( static_cast<unsigned>( m.triangleCount * 3 * sizeof( unsigned short ) ) ) );
    for ( int k = 0; k < TileBlades; ++k )
    {
        // Every rank's place by a low-discrepancy sequence, then drawn half of the way to its nearest clump.
        const float   u = static_cast<float>( std::fmod( 0.5 + k * 0.7548776662466927, 1.0 ) ),
                      w = static_cast<float>( std::fmod( 0.5 + k * 0.5698402909980532, 1.0 ) );
        Vector2       at = { u * TileSize, w * TileSize };
        const ClumpS *best = &clumps[0];
        float         bd = 1e9f;
        for ( const ClumpS &c : clumps )
        {
            const float d = Vector2Distance( at, c.m_at );
            if ( d < bd ) bd = d, best = &c;
        }
        at = Vector2Lerp( at, best->m_at, rng.range( 0.05f, 0.5f ) );
        float turn = best->m_turn + rng.range( -0.16f, 0.16f );
        turn -= std::floor( turn );
        const float size = best->m_size * rng.range( 0.72f, 1.18f ), rank = ( k + 0.5f ) / TileBlades;
        const float ts[5] = { 0.0f, 0.0f, bent ? 0.52f : 1.0f, 0.52f, 1.0f },
                    ss[5] = { -1.0f, 1.0f, bent ? -0.86f : 0.0f, 0.86f, 0.0f };
        for ( int v = 0; v < per; ++v )
        {
            const int i = k * per + v;
            m.vertices[i * 3] = at.x, m.vertices[i * 3 + 1] = ts[v], m.vertices[i * 3 + 2] = at.y;
            m.texcoords[i * 2] = ss[v], m.texcoords[i * 2 + 1] = rank;
            m.texcoords2[i * 2] = turn, m.texcoords2[i * 2 + 1] = size;
        }
        const unsigned short a = static_cast<unsigned short>( k * per );
        const int            bentIdx[9] = { 0, 1, 2, 2, 1, 3, 2, 3, 4 };
        for ( int i = 0; i < tris * 3; ++i )
            m.indices[k * tris * 3 + i] = static_cast<unsigned short>( a + bentIdx[i] );
    }
    UploadMesh( &m, false );
    return m;
}

}   // namespace

void grassTuft( MeshBuilder &mb, Color lo, Color hi, Rng &rng )
{
    const int count = 9;
    for ( int k = 0; k < count; ++k )
    {
        const float   a = 2.0f * Pi * k / count + rng.range( -0.3f, 0.3f ), h = rng.range( 0.62f, 1.0f ),
                      out = rng.range( 0.28f, 0.62f ), w = rng.range( 0.055f, 0.08f );
        const Vector3 d = { std::cos( a ), 0.0f, std::sin( a ) }, side = { -d.z * w, 0.0f, d.x * w },
                      base = d * rng.range( 0.02f, 0.14f ), up = { 0, 1, 0 };
        const Vector3 mid = base + d * ( out * 0.3f ) + Vector3{ 0, h * 0.58f, 0 },
                      tip = base + d * out + Vector3{ 0, h, 0 };
        const Color   c = ColorLerp( lo, hi, 0.55f );
        mb.vertex( base - side * 0.8f, up, lo ), mb.vertex( base + side * 0.8f, up, lo ),
            mb.vertex( mid - side, up, c );
        mb.vertex( mid - side, up, c ), mb.vertex( base + side * 0.8f, up, lo ), mb.vertex( mid + side, up, c );
        mb.vertex( mid - side, up, c ), mb.vertex( mid + side, up, c ), mb.vertex( tip, up, hi );
    }
}

GrassLookS grassLook( ThemeE theme, SeasonE season )
{
    GrassLookS g;
    if ( season != nativeSeason( theme ) ) return g;   // stage 1: the courses as they were made
    switch ( theme )
    {
    case ThemeE::PARKLAND:
        g.m_on = true;
        g.m_fairway = { 100, 160, 56, 255 }, g.m_green = { 116, 184, 80, 255 };
        g.m_semi = { 86, 144, 52, 255 }, g.m_rough = { 72, 116, 46, 255 }, g.m_forest = { 76, 94, 46, 255 };
        g.m_stripes = 1.0f;
        g.m_tip = { 1.62f, 1.46f, 1.12f };
        g.m_strawShare = 0.05f;
        break;
    case ThemeE::HEATH:
        g.m_on = true;
        g.m_fairway = { 102, 152, 58, 255 }, g.m_green = { 114, 176, 80, 255 };
        g.m_semi = { 112, 118, 62, 255 }, g.m_rough = { 98, 82, 74, 255 }, g.m_forest = { 92, 86, 58, 255 };
        g.m_semiTall = 0.08f, g.m_roughTall = 0.18f;
        g.m_tip = { 1.42f, 1.34f, 1.08f };
        g.m_straw = { 0.78f, 0.70f, 0.44f }, g.m_strawShare = 0.16f;
        g.m_bloom = { 0.75f, 0.49f, 0.72f }, g.m_bloomShare = 0.62f;
        g.m_heather = 0.8f;
        break;
    default: break;
    }
    return g;
}

void grassRelease()
{
    for ( PressS &p : g_press ) p = {};
    g_presses = 0;
}

void grassPress( Vector3 from, Vector3 to, float radius, float keep, float lean )
{
    if ( g_presses >= GrassPresses ) return;
    g_press[g_presses++] = { { from.x, from.z, to.x, to.z }, { radius, keep, lean, 0.0f } };
}

void grassRound( const Terrain &terrain, Vector3 eye, Vector3 ball, const Vector3 *golfer, bool putting )
{
    grassRelease();
    // The ball's nest: the blades beside it lean out of the way, towards the eye they stay low, so it can be seen. It
    // is drawn larger with the distance (Game::drawScene()), the nest with it.
    const float   s = clampf( Vector3Distance( eye, ball ) / 9.0f, 1.0f, 7.0f );
    const Vector3 to = Vector3Normalize( { eye.x - ball.x, 0.0f, eye.z - ball.z } );
    if ( ball.y - terrain.heightAt( ball.x, ball.z ) < 0.5f )
    {
        grassPress( ball, ball, 0.07f + 0.09f * s, 0.10f, 0.35f );
        grassPress( ball, ball + to * ( 0.35f * s ), 0.10f + 0.10f * s, 0.32f, 0.0f );
    }
    if ( golfer ) grassPress( *golfer, *golfer, 0.55f, 0.3f, 0.2f );
    if ( putting ) grassPress( ball, terrain.pin(), 0.4f, 0.0f, 0.0f );
}

float Grass::stripeAt( float x, float z ) const
{
    if ( m_line.size() < 4 ) return 0.0f;
    // The hole's direction there out of the points a metre apart (a little to either side, so bends stay round).
    const int     last = static_cast<int>( m_line.size() ) - 1;
    const float   along = clampf( m_terrain->alongAt( x, z ), 0.0f, static_cast<float>( last ) );
    const int     i = std::min( static_cast<int>( along ), last - 1 );
    const Vector2 c = Vector2Lerp( m_line[i], m_line[i + 1], along - static_cast<float>( i ) );
    const Vector2 d = Vector2Normalize( m_line[std::min( i + 2, last )] - m_line[std::max( i - 1, 0 )] );
    const float   across = ( x - c.x ) * d.y - ( z - c.y ) * d.x;
    bool          tee = false;
    if ( along < m_teeTo )
        for ( float dz = -1.5f; dz <= 1.5f && !tee; dz += 1.5f )
            for ( float dx = -1.5f; dx <= 1.5f && !tee; dx += 1.5f )
                tee = m_terrain->surfaceAt( x + dx, z + dz ) == SurfaceE::TEE;
    return across / ( tee ? TeeStripe : FairwayStripe );
}

void Grass::build( const Terrain &terrain, const GrassLookS &look, int quality,
                   const std::function<GrassSpotS( float, float )> &spot )
{
    unload();
    m_terrain = &terrain;
    m_look = look;
    m_quality = quality;
    m_on = look.m_on;
    if ( !m_on ) return;
    const int     nx = terrain.nx(), nz = terrain.nz();
    const float   cell = terrain.cell();
    const Vector2 lo = terrain.gridMin(), hi = terrain.gridMax();
    const size_t  count = static_cast<size_t>( nx ) * nz;

    // The centre line, a point every metre.
    if ( !terrain.centreLine().empty() )
        for ( float a = 0.0f; a < terrain.centreLine().back().m_along + 1.0f; a += 1.0f )
            m_line.push_back( terrain.centreAt( a ) );

    // The edges as signed distances, the wild grass's height, at the terrain's own grid.
    std::vector<unsigned char> mown( count ), green( count ), sand( count );
    std::vector<float>         tall( count );
    for ( int j = 0; j < nz; ++j )
        for ( int i = 0; i < nx; ++i )
        {
            const size_t   k = static_cast<size_t>( j ) * nx + i;
            const SurfaceE s = terrain.surfaceSample( i, j );
            green[k] = s == SurfaceE::PUTTING_GREEN;
            mown[k] = green[k] || s == SurfaceE::FAIRWAY || s == SurfaceE::TEE || s == SurfaceE::FRINGE;
            sand[k] = s == SurfaceE::BUNKER;
            if ( s == SurfaceE::TEE )
                m_teeTo = std::max( m_teeTo, terrain.alongAt( lo.x + i * cell, lo.y + j * cell ) + 3.0f );
            // Under short grass and sand the height of the grass beside them: it is cut off at the edge itself.
            tall[k] = s == SurfaceE::ROUGH || s == SurfaceE::OB     ? look.m_roughTall
                      : s == SurfaceE::FOREST                       ? look.m_forestTall
                      : s == SurfaceE::WATER || s == SurfaceE::PATH ? 0.0f
                                                                    : look.m_semiTall;
        }
    // (One thread each: they are the longest part of a hole's grass.)
    const auto edge = [&]( const std::vector<unsigned char> &in, int passes )
    {
        return std::async( std::launch::async,
                           [&in, nx, nz, cell, passes]() { return signedDistance( in, nx, nz, cell, passes ); } );
    };
    std::future<std::vector<float>> mownEdge = edge( mown, 4 ), greenEdge = edge( green, 2 );
    const std::vector<float>   ds = signedDistance( sand, nx, nz, cell, 2 ), dm = mownEdge.get(), dg = greenEdge.get();
    std::vector<unsigned char> px( count * 4 );
    const auto                 fieldRow = [&]( int j )
    {
        for ( int i = 0; i < nx; ++i )
        {
            const size_t k = static_cast<size_t>( j ) * nx + i;
            float        sum = 0.0f;
            int          n = 0;
            for ( int dj = -1; dj <= 1; ++dj )
                for ( int di = -1; di <= 1; ++di )
                {
                    const int ii = std::clamp( i + di, 0, nx - 1 ), jj = std::clamp( j + dj, 0, nz - 1 );
                    sum += tall[static_cast<size_t>( jj ) * nx + ii], ++n;
                }
            px[k * 4] = fieldByte( dm[k] ), px[k * 4 + 1] = fieldByte( dg[k] );
            if ( sum > 0.0f ) sum *= 1.0f - spot( lo.x + i * cell, lo.y + j * cell ).m_shore;
            px[k * 4 + 2] = static_cast<unsigned char>( clampf( sum / n / GrassFieldTall, 0.0f, 1.0f ) * 255.0f );
            px[k * 4 + 3] = fieldByte( ds[k] );
        }
    };
    overRows( nz, fieldRow );
    Image img = { px.data(), nx, nz, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    m_field = LoadTextureFromImage( img );
    SetTextureFilter( m_field, TEXTURE_FILTER_BILINEAR );
    SetTextureWrap( m_field, TEXTURE_WRAP_CLAMP );
    // At every metre the ground's height, the stripes, the shade, the wild ground's colour. The texels stand where the
    // field's uv puts them: ( p - lo + cell / 2 ) / ( cell n ).
    const int                  gx = ( nx + 1 ) / 2, gz = ( nz + 1 ) / 2;
    const float                sx = cell * nx / gx, sz = cell * nz / gz;
    std::vector<float>         grid( static_cast<size_t>( gx ) * gz * 4 );
    std::vector<unsigned char> tone( grid.size() );
    const auto                 toneRow = [&]( int j )
    {
        for ( int i = 0; i < gx; ++i )
        {
            const float      x = lo.x - cell * 0.5f + ( i + 0.5f ) * sx, z = lo.y - cell * 0.5f + ( j + 0.5f ) * sz;
            const size_t     k = ( static_cast<size_t>( j ) * gx + i ) * 4;
            const GrassSpotS at = spot( x, z );
            grid[k] = terrain.heightAt( x, z ), grid[k + 1] = stripeAt( x, z );
            grid[k + 2] = at.m_foot, grid[k + 3] = at.m_sun;
            Vector3 sum{};
            float   wild = 0.0f;
            for ( float dz = -1.0f; dz <= 1.0f; dz += 1.0f )
                for ( float dx = -1.0f; dx <= 1.0f; dx += 1.0f )
                {
                    const SurfaceE s = terrain.surfaceAt( x + dx, z + dz );
                    const bool     r = s == SurfaceE::ROUGH || s == SurfaceE::OB;
                    sum = sum + rgb( r                       ? look.m_rough
                                     : s == SurfaceE::FOREST ? look.m_forest
                                     : s == SurfaceE::WATER  ? look.m_bank
                                                             : look.m_semi );
                    wild += r ? 1.0f : s == SurfaceE::FOREST ? 0.5f : 0.12f;
                }
            // Big soft patches: lusher and darker here, drier and yellower there.
            const float var = 1.0f + ( fbm( x * 0.03f, z * 0.03f ) - 0.5f ) * 0.36f,
                        dry = smooth01( ( fbm( x * 0.045f + 40.0f, z * 0.045f ) - 0.46f ) / 0.2f );
            sum = Vector3Multiply( sum, Vector3Lerp( { 1, 1, 1 }, { 1.20f, 1.08f, 0.86f }, dry ) );
            // The pale strip of gravel and dried mud along the water.
            sum = Vector3Lerp( sum, rgb( look.m_shore ) * ( 9.0f / var ), 0.8f * at.m_shore );
            const float heather = look.m_heather * ( 1.0f - at.m_shore ) * wild / 9.0f *
                                  smooth01( ( fbm( x * 0.12f + 8.0f, z * 0.12f ) - 0.22f ) / 0.2f );
            tone[k] = static_cast<unsigned char>( clampf( sum.x / 9.0f * var, 0.0f, 1.0f ) * 255.0f );
            tone[k + 1] = static_cast<unsigned char>( clampf( sum.y / 9.0f * var, 0.0f, 1.0f ) * 255.0f );
            tone[k + 2] = static_cast<unsigned char>( clampf( sum.z / 9.0f * var, 0.0f, 1.0f ) * 255.0f );
            tone[k + 3] = static_cast<unsigned char>( clampf( heather, 0.0f, 1.0f ) * 255.0f );
        }
    };
    overRows( gz, toneRow );
    m_tone = LoadTextureFromImage( { tone.data(), gx, gz, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 } );
    SetTextureFilter( m_tone, TEXTURE_FILTER_BILINEAR );
    SetTextureWrap( m_tone, TEXTURE_WRAP_CLAMP );
    if ( quality <= 0 ) return;   // low: the ground alone
    m_grid = LoadTextureFromImage( { grid.data(), gx, gz, 1, PIXELFORMAT_UNCOMPRESSED_R32G32B32A32 } );
    SetTextureFilter( m_grid, TEXTURE_FILTER_POINT );
    SetTextureWrap( m_grid, TEXTURE_WRAP_CLAMP );
    m_near = bladeTile( true );
    m_far = bladeTile( false );
    for ( unsigned &b : m_tileBuf )
        b = rlLoadVertexBuffer( nullptr, MostTiles * static_cast<int>( sizeof( Vector4 ) ), true );

    // The tiles where nothing grows (the green, the sand, open water).
    m_tilesX = static_cast<int>( ( hi.x - lo.x ) / TileSize ) + 1,
    m_tilesZ = static_cast<int>( ( hi.y - lo.y ) / TileSize ) + 1;
    m_bare.assign( static_cast<size_t>( m_tilesX ) * m_tilesZ, BARE );
    for ( int j = 0; j < nz; ++j )
        for ( int i = 0; i < nx; ++i )
        {
            const size_t k = static_cast<size_t>( j ) * nx + i;
            if ( green[k] || sand[k] || px[k * 4 + 2] == 0 ) continue;
            const int ti = std::min( static_cast<int>( i * cell / TileSize ), m_tilesX - 1 ),
                      tj = std::min( static_cast<int>( j * cell / TileSize ), m_tilesZ - 1 );
            char     &tile = m_bare[static_cast<size_t>( tj ) * m_tilesX + ti];
            tile = !mown[k] || tile == WILD ? WILD : MOWN;
        }
}

void Grass::unload()
{
    for ( Texture2D *t : { &m_grid, &m_tone, &m_field } )
    {
        if ( t->id > 0 ) UnloadTexture( *t );
        *t = {};
    }
    for ( Mesh *m : { &m_near, &m_far } )
    {
        if ( m->vertexCount > 0 ) UnloadMesh( *m );
        *m = {};
    }
    for ( unsigned *b : { &m_tileBuf[0], &m_tileBuf[1], &m_tileBuf[2], &m_plants[0], &m_plants[1], &m_plants[2] } )
    {
        if ( *b > 0 ) rlUnloadVertexBuffer( *b );
        *b = 0;
    }
    m_bare.clear();
    m_line.clear();
    m_teeTo = 0.0f;
    m_on = false;
}

void Grass::bind( Renderer &r ) const
{
    GrassFrameS f;
    f.m_on = m_on;
    if ( m_on )
    {
        const RenderProfileS &rp = renderProfile();
        f.m_grid = m_grid, f.m_tone = m_tone, f.m_field = m_field;
        const Vector3 fair = rgb( m_look.m_fairway );
        f.m_fair = { fair.x, fair.y, fair.z, m_look.m_stripes };
        f.m_tip = { m_look.m_tip.x, m_look.m_tip.y, m_look.m_tip.z, m_look.m_tousled };
        f.m_straw = { m_look.m_straw.x, m_look.m_straw.y, m_look.m_straw.z, m_look.m_strawShare };
        f.m_bloom = { m_look.m_bloom.x, m_look.m_bloom.y, m_look.m_bloom.z, m_look.m_bloomShare };
        f.m_full = FullTo;
        f.m_reach = ( m_quality >= 2 ? 70.0f : 45.0f ) * rp.m_grassReach;
        f.m_density = m_quality >= 2 ? rp.m_grass : 0.5f * rp.m_grass;
        f.m_tall = { 0.032f, 0.026f, 1.0f, ( m_quality >= 2 ? 85.0f : 50.0f ) * rp.m_tuftReach };
        for ( int k = 0; k < GrassPresses; ++k ) f.m_pressA[k] = g_press[k].m_line, f.m_pressB[k] = g_press[k].m_how;
    }
    r.setGrass( f );
}

void Grass::draw( Renderer &r, const Camera3D &camera ) const
{
    const RenderProfileS &rp = renderProfile();
    if ( !m_on || m_near.vertexCount == 0 || rp.m_grass <= 0.0f ) return;
    const float   reach = ( m_quality >= 2 ? 70.0f : 45.0f ) * rp.m_grassReach,
                  density = m_quality >= 2 ? rp.m_grass : 0.5f * rp.m_grass;
    const Vector2 lo = m_terrain->gridMin();
    const Vector3 eye = camera.position;
    for ( std::vector<Vector4> &d : m_draw ) d.clear();
    const int i0 = std::max( 0, static_cast<int>( ( eye.x - reach - lo.x ) / TileSize ) ),
              i1 = std::min( m_tilesX - 1, static_cast<int>( ( eye.x + reach - lo.x ) / TileSize ) );
    const int j0 = std::max( 0, static_cast<int>( ( eye.z - reach - lo.y ) / TileSize ) ),
              j1 = std::min( m_tilesZ - 1, static_cast<int>( ( eye.z + reach - lo.y ) / TileSize ) );
    for ( int j = j0; j <= j1; ++j )
        for ( int i = i0; i <= i1; ++i )
        {
            const char tile = m_bare[static_cast<size_t>( j ) * m_tilesX + i];
            if ( tile == BARE ) continue;
            const float   x = lo.x + ( i + 0.5f ) * TileSize, z = lo.y + ( j + 0.5f ) * TileSize;
            const Vector3 c = { x, m_terrain->heightAt( x, z ), z };
            const float   half = TileSize * 0.7072f, d = Vector3Distance( eye, c );
            if ( d - half > ( tile == MOWN ? MownTo : reach ) || !r.inView( c, half + 0.5f ) ) continue;
            const float share = shareAt( d - half, FullTo, density );
            int         step = 0;
            while ( step + 1 < Buckets && Fractions[step + 1] >= share ) ++step;
            // Turned by quarters, so the same tile never lies twice the same way side by side.
            const int q =
                static_cast<int>( ( static_cast<unsigned>( i ) * 73856093u ^ static_cast<unsigned>( j ) * 19349663u ) >>
                                  3 ) &
                3;
            const float cs[4] = { 1.0f, 0.0f, -1.0f, 0.0f }, sn[4] = { 0.0f, 1.0f, 0.0f, -1.0f };
            const float o = -TileSize * 0.5f;
            m_draw[( d - half > BentTo ? Buckets : 0 ) + step].push_back(
                { x + ( cs[q] + sn[q] ) * o, z + ( cs[q] - sn[q] ) * o, cs[q], sn[q] } );
        }
    // One buffer for all of them, a draw for each step.
    m_tiles.clear();
    GrassRunS runs[2][Buckets];
    int       count[2] = {};
    for ( int k = 0; k < Buckets * 2; ++k )
    {
        if ( m_draw[k].empty() || m_tiles.size() + m_draw[k].size() > static_cast<size_t>( MostTiles ) ) continue;
        const int far1 = k / Buckets;
        runs[far1][count[far1]++] = { static_cast<int>( m_tiles.size() ), static_cast<int>( m_draw[k].size() ),
                                      static_cast<int>( TileBlades * Fractions[k % Buckets] ) * ( far1 ? 1 : 3 ) };
        m_tiles.insert( m_tiles.end(), m_draw[k].begin(), m_draw[k].end() );
    }
    if ( m_tiles.empty() ) return;
    m_frame = ( m_frame + 1 ) % 3;
    rlUpdateVertexBuffer( m_tileBuf[m_frame], m_tiles.data(), static_cast<int>( m_tiles.size() * sizeof( Vector4 ) ),
                          0 );
    r.drawGrass( m_near, GrassProgramE::BLADES, m_tileBuf[m_frame], runs[0], count[0] );
    r.drawGrass( m_far, GrassProgramE::BLADES, m_tileBuf[m_frame], runs[1], count[1] );
}

void Grass::setPlants( int kind, const std::vector<Matrix> &plants )
{
    if ( m_plants[kind] > 0 ) rlUnloadVertexBuffer( m_plants[kind] );
    m_plants[kind] = 0;
    if ( plants.empty() ) return;
    std::vector<float16> columns( plants.size() );
    for ( size_t k = 0; k < plants.size(); ++k ) columns[k] = MatrixToFloatV( plants[k] );
    m_plants[kind] =
        rlLoadVertexBuffer( columns.data(), static_cast<int>( columns.size() * sizeof( float16 ) ), false );
}

void Grass::drawPlants( Renderer &r, int kind, const Mesh &mesh, const std::vector<GrassRunS> &runs ) const
{
    r.drawGrass( mesh, GrassProgramE::PLANTS, m_plants[kind], runs.data(), static_cast<int>( runs.size() ) );
}

}   // namespace evergreen
