/**
 * @file Grass.cpp
 * @brief The grass: distance fields and tones of a hole, the tile of blades, which tiles are drawn.
 * @author Rene Weller
 */
#include "Grass.h"

#include "GrassShaders.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace evergreen
{

namespace
{

constexpr float TileSize = 4.0f;      ///< a tile of blades (m)
constexpr int   TileBlades = 2200;    ///< blades of a full tile
constexpr int   Buckets = 6;          ///< steps of how much of a tile is drawn
constexpr float Fractions[Buckets] = { 1.0f, 0.6f, 0.35f, 0.2f, 0.115f, 0.065f };   ///< ... the share of its blades
constexpr float BentTo = 13.0f;       ///< blades of two joints up to here, plain ones beyond (m)
constexpr float FairwayStripe = 5.0f, TeeStripe = 1.4f;   ///< the stripes' widths (m)

/** @brief A place pressed down. */
struct PressS
{
    Vector4 m_line{};     ///< from (x, z) to (x, z)
    Vector4 m_how{};      ///< radius, the height that stays, how far the blades lean out, unused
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
 * @return metres, one per cell
 */
std::vector<float> signedDistance( const std::vector<unsigned char> &in, int nx, int nz, float cell )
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
            if ( ( in[i] != 0 ) == ( side == 0 ) ) out[i] = ( side == 0 ? 1.0f : -1.0f ) * ( std::sqrt( d[i] ) - 0.5f ) * cell;
    }
    // Two passes of 1 4 6 4 1 each way.
    std::vector<float> tmp( count );
    for ( int pass = 0; pass < 2; ++pass )
    {
        for ( int j = 0; j < nz; ++j )
            for ( int i = 0; i < nx; ++i )
            {
                const float *row = &out[static_cast<size_t>( j ) * nx];
                auto         at = [&]( int k ) { return row[std::clamp( k, 0, nx - 1 )]; };
                tmp[static_cast<size_t>( j ) * nx + i] = ( at( i - 2 ) + at( i + 2 ) + 4.0f * ( at( i - 1 ) + at( i + 1 ) ) + 6.0f * at( i ) ) / 16.0f;
            }
        for ( int j = 0; j < nz; ++j )
            for ( int i = 0; i < nx; ++i )
            {
                auto at = [&]( int k ) { return tmp[static_cast<size_t>( std::clamp( k, 0, nz - 1 ) ) * nx + i]; };
                out[static_cast<size_t>( j ) * nx + i] = ( at( j - 2 ) + at( j + 2 ) + 4.0f * ( at( j - 1 ) + at( j + 1 ) ) + 6.0f * at( j ) ) / 16.0f;
            }
    }
    return out;
}

/** @return a signed distance as a byte of the field */
unsigned char fieldByte( float metres )
{
    return static_cast<unsigned char>( clampf( ( metres / ( 2.0f * GrassFieldReach ) + 0.5f ) * 255.0f + 0.5f, 0.0f, 255.0f ) );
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
            clumps.push_back( { { ( i + rng.uniform() ) * TileSize / cells, ( j + rng.uniform() ) * TileSize / cells }, rng.uniform(), rng.range( 0.72f, 1.22f ) } );
    Mesh      m = {};
    const int per = bent ? 5 : 3, tris = bent ? 3 : 1;
    m.vertexCount = TileBlades * per;
    m.triangleCount = TileBlades * tris;
    m.vertices = static_cast<float *>( MemAlloc( static_cast<unsigned>( m.vertexCount * 3 * sizeof( float ) ) ) );
    m.texcoords = static_cast<float *>( MemAlloc( static_cast<unsigned>( m.vertexCount * 2 * sizeof( float ) ) ) );
    m.texcoords2 = static_cast<float *>( MemAlloc( static_cast<unsigned>( m.vertexCount * 2 * sizeof( float ) ) ) );
    m.indices = static_cast<unsigned short *>( MemAlloc( static_cast<unsigned>( m.triangleCount * 3 * sizeof( unsigned short ) ) ) );
    for ( int k = 0; k < TileBlades; ++k )
    {
        // Every rank's place by a low-discrepancy sequence, then drawn half of the way to its nearest clump.
        const float u = static_cast<float>( std::fmod( 0.5 + k * 0.7548776662466927, 1.0 ) ), w = static_cast<float>( std::fmod( 0.5 + k * 0.5698402909980532, 1.0 ) );
        Vector2     at = { u * TileSize, w * TileSize };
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
        const float ts[5] = { 0.0f, 0.0f, bent ? 0.52f : 1.0f, 0.52f, 1.0f }, ss[5] = { -1.0f, 1.0f, bent ? -0.86f : 0.0f, 0.86f, 0.0f };
        for ( int v = 0; v < per; ++v )
        {
            const int i = k * per + v;
            m.vertices[i * 3] = at.x, m.vertices[i * 3 + 1] = ts[v], m.vertices[i * 3 + 2] = at.y;
            m.texcoords[i * 2] = ss[v], m.texcoords[i * 2 + 1] = rank;
            m.texcoords2[i * 2] = turn, m.texcoords2[i * 2 + 1] = size;
        }
        const unsigned short a = static_cast<unsigned short>( k * per );
        const int            bentIdx[9] = { 0, 1, 2, 2, 1, 3, 2, 3, 4 };
        for ( int i = 0; i < tris * 3; ++i ) m.indices[k * tris * 3 + i] = static_cast<unsigned short>( a + bentIdx[i] );
    }
    UploadMesh( &m, false );
    return m;
}

}   // namespace

GrassLookS grassLook( ThemeE theme, SeasonE season )
{
    GrassLookS g;
    if ( season != nativeSeason( theme ) ) return g;   // stage 1: the courses as they were made
    switch ( theme )
    {
    case ThemeE::PARKLAND:
        g.m_on = true;
        g.m_fairway = { 100, 160, 56, 255 }, g.m_green = { 116, 184, 80, 255 };
        g.m_semi = { 72, 122, 46, 255 }, g.m_rough = { 60, 100, 42, 255 }, g.m_forest = { 72, 90, 44, 255 };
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
        g.m_bloom = { 0.80f, 0.50f, 0.76f }, g.m_bloomShare = 0.62f;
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
        grassPress( ball, ball, 0.10f + 0.10f * s, 0.12f, 0.35f );
        grassPress( ball, ball + to * ( 0.45f * s ), 0.14f + 0.14f * s, 0.34f, 0.0f );
    }
    if ( golfer ) grassPress( *golfer, *golfer, 0.75f, 0.22f, 0.2f );
    if ( putting ) grassPress( ball, terrain.pin(), 0.4f, 0.0f, 0.0f );
}

float grassStripeAt( const Terrain &terrain, float x, float z )
{
    const float   along = terrain.alongAt( x, z );
    const Vector2 a = terrain.centreAt( along - 1.5f ), b = terrain.centreAt( along + 1.5f ), c = terrain.centreAt( along );
    const Vector2 d = Vector2Normalize( b - a );
    const float   across = ( x - c.x ) * d.y - ( z - c.y ) * d.x;
    bool          tee = false;
    for ( float dz = -1.5f; dz <= 1.5f && !tee; dz += 1.5f )
        for ( float dx = -1.5f; dx <= 1.5f && !tee; dx += 1.5f ) tee = terrain.surfaceAt( x + dx, z + dz ) == SurfaceE::TEE;
    return across / ( tee ? TeeStripe : FairwayStripe );
}

void Grass::build( const Terrain &terrain, const GrassLookS &look, int quality, const std::function<Vector2( float, float )> &shade )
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
            // Under short grass and sand the height of the grass beside them: it is cut off at the edge itself.
            tall[k] = s == SurfaceE::ROUGH || s == SurfaceE::OB ? look.m_roughTall
                      : s == SurfaceE::FOREST                   ? look.m_forestTall
                      : s == SurfaceE::WATER || s == SurfaceE::PATH ? 0.0f
                                                                    : look.m_semiTall;
        }
    const std::vector<float> dm = signedDistance( mown, nx, nz, cell ), dg = signedDistance( green, nx, nz, cell ), ds = signedDistance( sand, nx, nz, cell );
    std::vector<unsigned char> px( count * 4 );
    for ( int j = 0; j < nz; ++j )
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
            px[k * 4 + 2] = static_cast<unsigned char>( clampf( sum / n / GrassFieldTall, 0.0f, 1.0f ) * 255.0f );
            px[k * 4 + 3] = fieldByte( ds[k] );
        }
    Image img = { px.data(), nx, nz, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    m_field = LoadTextureFromImage( img );
    SetTextureFilter( m_field, TEXTURE_FILTER_BILINEAR );
    SetTextureWrap( m_field, TEXTURE_WRAP_CLAMP );
    if ( quality <= 0 ) return;   // low: the ground alone

    // At every metre the ground's height, the stripes, the shade, the wild ground's colour. The texels stand where the
    // field's uv puts them: ( p - lo + cell / 2 ) / ( cell n ).
    const int                  gx = ( nx + 1 ) / 2, gz = ( nz + 1 ) / 2;
    const float                sx = cell * nx / gx, sz = cell * nz / gz;
    std::vector<float>         grid( static_cast<size_t>( gx ) * gz * 4 );
    std::vector<unsigned char> tone( grid.size() );
    for ( int j = 0; j < gz; ++j )
        for ( int i = 0; i < gx; ++i )
        {
            const float    x = lo.x - cell * 0.5f + ( i + 0.5f ) * sx, z = lo.y - cell * 0.5f + ( j + 0.5f ) * sz;
            const size_t   k = ( static_cast<size_t>( j ) * gx + i ) * 4;
            const Vector2  sh = shade( x, z );
            grid[k] = terrain.heightAt( x, z ), grid[k + 1] = grassStripeAt( terrain, x, z ), grid[k + 2] = sh.x, grid[k + 3] = sh.y;
            Vector3 sum{};
            float   wild = 0.0f;
            for ( float dz = -1.0f; dz <= 1.0f; dz += 1.0f )
                for ( float dx = -1.0f; dx <= 1.0f; dx += 1.0f )
                {
                    const SurfaceE s = terrain.surfaceAt( x + dx, z + dz );
                    const bool     r = s == SurfaceE::ROUGH || s == SurfaceE::OB;
                    sum = sum + rgb( r ? look.m_rough : s == SurfaceE::FOREST ? look.m_forest : look.m_semi );
                    wild += r ? 1.0f : s == SurfaceE::FOREST ? 0.5f : 0.12f;
                }
            const float var = 1.0f + ( fbm( x * 0.03f, z * 0.03f ) - 0.5f ) * 0.3f;
            const float heather = look.m_heather * wild / 9.0f * smooth01( ( fbm( x * 0.12f + 8.0f, z * 0.12f ) - 0.22f ) / 0.2f );
            tone[k] = static_cast<unsigned char>( clampf( sum.x / 9.0f * var, 0.0f, 1.0f ) * 255.0f );
            tone[k + 1] = static_cast<unsigned char>( clampf( sum.y / 9.0f * var, 0.0f, 1.0f ) * 255.0f );
            tone[k + 2] = static_cast<unsigned char>( clampf( sum.z / 9.0f * var, 0.0f, 1.0f ) * 255.0f );
            tone[k + 3] = static_cast<unsigned char>( clampf( heather, 0.0f, 1.0f ) * 255.0f );
        }
    m_grid = LoadTextureFromImage( { grid.data(), gx, gz, 1, PIXELFORMAT_UNCOMPRESSED_R32G32B32A32 } );
    SetTextureFilter( m_grid, TEXTURE_FILTER_POINT );
    SetTextureWrap( m_grid, TEXTURE_WRAP_CLAMP );
    m_tone = LoadTextureFromImage( { tone.data(), gx, gz, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 } );
    SetTextureFilter( m_tone, TEXTURE_FILTER_BILINEAR );
    SetTextureWrap( m_tone, TEXTURE_WRAP_CLAMP );
    m_near = bladeTile( true );
    m_far = bladeTile( false );

    // The tiles where nothing grows (the green, the sand, open water).
    m_tilesX = static_cast<int>( ( hi.x - lo.x ) / TileSize ) + 1, m_tilesZ = static_cast<int>( ( hi.y - lo.y ) / TileSize ) + 1;
    m_bare.assign( static_cast<size_t>( m_tilesX ) * m_tilesZ, 1 );
    for ( int j = 0; j < nz; ++j )
        for ( int i = 0; i < nx; ++i )
        {
            const size_t k = static_cast<size_t>( j ) * nx + i;
            if ( green[k] || sand[k] || px[k * 4 + 2] == 0 ) continue;
            const int ti = std::min( static_cast<int>( i * cell / TileSize ), m_tilesX - 1 ), tj = std::min( static_cast<int>( j * cell / TileSize ), m_tilesZ - 1 );
            m_bare[static_cast<size_t>( tj ) * m_tilesX + ti] = 0;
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
    m_bare.clear();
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
        f.m_full = 8.0f;
        f.m_reach = ( m_quality >= 2 ? 70.0f : 45.0f ) * rp.m_grassReach;
        f.m_density = m_quality >= 2 ? rp.m_grass : 0.5f * rp.m_grass;
        f.m_tall = { 0.032f, 0.026f, 1.0f, ( m_quality >= 2 ? 95.0f : 50.0f ) * rp.m_tuftReach };
        for ( int k = 0; k < GrassPresses; ++k ) f.m_pressA[k] = g_press[k].m_line, f.m_pressB[k] = g_press[k].m_how;
    }
    r.setGrass( f );
}

void Grass::draw( Renderer &r, const Camera3D &camera ) const
{
    const RenderProfileS &rp = renderProfile();
    if ( !m_on || m_near.vertexCount == 0 || rp.m_grass <= 0.0f ) return;
    const float   full = 8.0f, reach = ( m_quality >= 2 ? 70.0f : 45.0f ) * rp.m_grassReach, density = m_quality >= 2 ? rp.m_grass : 0.5f * rp.m_grass;
    const Vector2 lo = m_terrain->gridMin();
    const Vector3 eye = camera.position;
    for ( std::vector<Matrix> &d : m_draw ) d.clear();
    const int i0 = std::max( 0, static_cast<int>( ( eye.x - reach - lo.x ) / TileSize ) ), i1 = std::min( m_tilesX - 1, static_cast<int>( ( eye.x + reach - lo.x ) / TileSize ) );
    const int j0 = std::max( 0, static_cast<int>( ( eye.z - reach - lo.y ) / TileSize ) ), j1 = std::min( m_tilesZ - 1, static_cast<int>( ( eye.z + reach - lo.y ) / TileSize ) );
    for ( int j = j0; j <= j1; ++j )
        for ( int i = i0; i <= i1; ++i )
        {
            if ( m_bare[static_cast<size_t>( j ) * m_tilesX + i] ) continue;
            const float   x = lo.x + ( i + 0.5f ) * TileSize, z = lo.y + ( j + 0.5f ) * TileSize;
            const Vector3 c = { x, m_terrain->heightAt( x, z ), z };
            const float   half = TileSize * 0.7072f, d = Vector3Distance( eye, c );
            if ( d - half > reach || !r.inView( c, half + 0.5f ) ) continue;
            const float share = shareAt( d - half, full, density );
            int         step = 0;
            while ( step + 1 < Buckets && Fractions[step + 1] >= share ) ++step;
            // Turned by quarters, so the same tile never lies twice the same way side by side.
            const int    q = static_cast<int>( ( static_cast<unsigned>( i ) * 73856093u ^ static_cast<unsigned>( j ) * 19349663u ) >> 3 ) & 3;
            const float  cs[4] = { 1.0f, 0.0f, -1.0f, 0.0f }, sn[4] = { 0.0f, 1.0f, 0.0f, -1.0f };
            const float  o = -TileSize * 0.5f;
            Matrix       m = MatrixIdentity();
            m.m0 = cs[q], m.m2 = -sn[q], m.m8 = sn[q], m.m10 = cs[q];
            m.m12 = x + m.m0 * o + m.m8 * o, m.m14 = z + m.m2 * o + m.m10 * o;
            m_draw[( d - half > BentTo ? Buckets : 0 ) + step].push_back( m );
        }
    for ( int k = 0; k < Buckets * 2; ++k )
    {
        if ( m_draw[k].empty() ) continue;
        Mesh mesh = k < Buckets ? m_near : m_far;
        mesh.triangleCount = static_cast<int>( TileBlades * Fractions[k % Buckets] ) * ( k < Buckets ? 3 : 1 );
        r.drawGrass( mesh, GrassProgramE::BLADES, m_draw[k].data(), static_cast<int>( m_draw[k].size() ) );
    }
}

}   // namespace evergreen
