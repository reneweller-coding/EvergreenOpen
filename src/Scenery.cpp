/**
 * @file Scenery.cpp
 * @brief Meshes of a hole.
 * @author Rene Weller
 */
#include "Scenery.h"

#include "Ball.h"
#include "MeshBuilder.h"
#include "Rng.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace evergreen
{

namespace
{

/** @brief Vertices and indices of an indexed mesh being built. */
struct IndexedS
{
    std::vector<float>          m_pos, m_nrm, m_uv, m_uv2;
    std::vector<unsigned char>  m_col;
    std::vector<unsigned short> m_idx;

    /** @return the mesh on the GPU */
    Mesh upload() const
    {
        Mesh m = {};
        m.vertexCount = static_cast<int>( m_pos.size() / 3 );
        m.triangleCount = static_cast<int>( m_idx.size() / 3 );
        if ( m.vertexCount == 0 ) return m;
        auto copy = []( const auto &v )
        {
            using T = typename std::decay_t<decltype( v )>::value_type;
            T *p = static_cast<T *>( MemAlloc( static_cast<unsigned>( v.size() * sizeof( T ) ) ) );
            std::memcpy( p, v.data(), v.size() * sizeof( T ) );
            return p;
        };
        m.vertices = copy( m_pos );
        m.normals = copy( m_nrm );
        m.texcoords = copy( m_uv );
        m.texcoords2 = copy( m_uv2 );
        m.colors = copy( m_col );
        m.indices = copy( m_idx );
        UploadMesh( &m, false );
        return m;
    }
};

/**
 * @brief Adds a rough sphere (a crown's blob) with normals bent towards the crown's middle (soft, round light).
 * @param[in,out] mb      the builder
 * @param[in]     c       its centre
 * @param[in]     r       radius
 * @param[in]     squash  vertical scale
 * @param[in]     crown   the crown's middle
 * @param[in]     lo      colour at the bottom
 * @param[in]     hi      colour at the top
 * @param[in]     rng     jitter
 */
void blob( MeshBuilder &mb, Vector3 c, float r, float squash, Vector3 crown, Color lo, Color hi, Rng &rng )
{
    const int rings = 6, segs = 9;
    std::vector<Vector3> p( ( rings + 1 ) * ( segs + 1 ) );
    for ( int i = 0; i <= rings; ++i )
        for ( int j = 0; j <= segs; ++j )
        {
            const float th = Pi * i / rings, ph = 2.0f * Pi * ( j % segs ) / segs;
            const float k = ( i == 0 || i == rings ) ? 1.0f : 1.0f + rng.range( -0.12f, 0.12f );
            p[i * ( segs + 1 ) + j] = c + Vector3{ std::sin( th ) * std::cos( ph ) * r * k, std::cos( th ) * r * squash * k,
                                                   std::sin( th ) * std::sin( ph ) * r * k };
        }
    for ( int j = 0; j < segs; ++j ) p[0 * ( segs + 1 ) + j] = p[0], p[rings * ( segs + 1 ) + j] = p[rings * ( segs + 1 )];
    for ( int i = 0; i <= rings; ++i ) p[i * ( segs + 1 ) + segs] = p[i * ( segs + 1 )];
    auto vtx = [&]( Vector3 q )
    {
        const Vector3 n = Vector3Normalize( Vector3Normalize( q - c ) * 0.45f + Vector3Normalize( q - crown ) * 0.55f );
        const float   t = clampf( ( q.y - ( crown.y - 0.25f ) ) / 0.5f, 0.0f, 1.0f );
        mb.vertex( q, n, mixColor( lo, hi, t ) );
    };
    for ( int i = 0; i < rings; ++i )
        for ( int j = 0; j < segs; ++j )
        {
            const Vector3 a = p[i * ( segs + 1 ) + j], b = p[i * ( segs + 1 ) + j + 1];
            const Vector3 d = p[( i + 1 ) * ( segs + 1 ) + j], e = p[( i + 1 ) * ( segs + 1 ) + j + 1];
            vtx( a ), vtx( b ), vtx( e );
            vtx( a ), vtx( e ), vtx( d );
        }
}

/** @return a surface's colour with a little variety */
Color groundColor( SurfaceE s )
{
    switch ( s )
    {
    case SurfaceE::TEE: return { 112, 180, 66, 255 };
    case SurfaceE::FAIRWAY: return { 108, 176, 62, 255 };
    case SurfaceE::SEMIROUGH: return { 94, 154, 54, 255 };
    case SurfaceE::ROUGH: return { 80, 134, 46, 255 };
    case SurfaceE::BUNKER: return { 236, 216, 172, 255 };
    case SurfaceE::FRINGE: return { 104, 178, 66, 255 };
    case SurfaceE::PUTTING_GREEN: return { 112, 190, 76, 255 };
    case SurfaceE::WATER: return { 92, 96, 62, 255 };
    case SurfaceE::PATH: return { 200, 184, 152, 255 };
    case SurfaceE::FOREST: return { 88, 102, 52, 255 };
    default: return { 76, 126, 46, 255 };
    }
}

/** @return the spacings of a tensor grid between lo and hi: fine inside [fineLo, fineHi], coarse elsewhere */
std::vector<float> axisSteps( float lo, float hi, float fineLo, float fineHi, float coarse, float fine )
{
    std::vector<float> v;
    float              x = lo;
    while ( x < hi )
    {
        v.push_back( x );
        const bool in = x >= fineLo - coarse && x < fineHi;
        x += in ? fine : coarse;
    }
    v.push_back( hi );
    return v;
}

}   // namespace

void Scenery::build( const Terrain &terrain, int quality )
{
    unload();
    m_terrain = &terrain;
    buildGround( quality );
    buildWater();
    buildTrees();
    buildBackdrop( quality );

    // The trees of the hole.
    for ( const TreeS &t : terrain.trees() )
    {
        const int    proto = t.m_conifer ? 3 + ( t.m_variant % 2 ) : t.m_variant % 3;
        const float  sxz = t.m_crown / ( t.m_conifer ? 0.24f : 0.32f );
        const Matrix m = MatrixMultiply( MatrixMultiply( MatrixScale( sxz, t.m_height, sxz ), MatrixRotateY( t.m_turn ) ),
                                         MatrixTranslate( t.m_pos.x, t.m_pos.y, t.m_pos.z ) );
        m_instances[proto].push_back( m );
    }

    // The flag, the cup, the tee markers.
    MeshBuilder pole;
    pole.tube( { 0, 0, 0 }, { 0, FlagHeight, 0 }, 0.0125f, 8, { 250, 250, 245, 255 } );
    for ( int k = 0; k < 6; ++k )
        pole.tube( { 0, 0.15f + k * 0.38f, 0 }, { 0, 0.15f + k * 0.38f + 0.19f, 0 }, 0.0135f, 8, { 230, 70, 60, 255 } );
    pole.frustum( { 0, FlagHeight, 0 }, 0.03f, 0.02f, 0.0f, 8, { 250, 200, 60, 255 }, { 250, 200, 60, 255 } );
    m_pole = pole.build();
    MeshBuilder cloth;
    const int   cu = 8, cv = 4;
    const float fw = 0.55f, fh = 0.36f;
    for ( int i = 0; i < cu; ++i )
        for ( int j = 0; j < cv; ++j )
        {
            const float   u0 = static_cast<float>( i ) / cu, u1 = static_cast<float>( i + 1 ) / cu;
            const float   v0 = static_cast<float>( j ) / cv, v1 = static_cast<float>( j + 1 ) / cv;
            const Color   c = { 236, 84, 70, 255 };
            const Vector3 a = { u0 * fw, -v0 * fh, 0 }, b = { u1 * fw, -v0 * fh, 0 }, d = { u0 * fw, -v1 * fh, 0 },
                          e = { u1 * fw, -v1 * fh, 0 };
            for ( float side : { 1.0f, -1.0f } )
            {
                const Vector3 n = { 0, 0, side };
                auto          v = [&]( Vector3 p, float uu, float vv ) { cloth.vertex( p, n, c, { uu, vv } ); };
                if ( side > 0 )
                {
                    v( a, u0, v0 ), v( d, u0, v1 ), v( e, u1, v1 );
                    v( a, u0, v0 ), v( e, u1, v1 ), v( b, u1, v0 );
                }
                else
                {
                    v( a, u0, v0 ), v( e, u1, v1 ), v( d, u0, v1 );
                    v( a, u0, v0 ), v( b, u1, v0 ), v( e, u1, v1 );
                }
            }
        }
    m_flag = cloth.build();
    const Vector3 pin = terrain.pin();
    m_flagAt = MatrixTranslate( pin.x, pin.y, pin.z );
    MeshBuilder cup;
    for ( int k = 0; k < 20; ++k )
    {
        const float a0 = 2.0f * Pi * k / 20, a1 = 2.0f * Pi * ( k + 1 ) / 20;
        const Vector3 p0 = { std::cos( a0 ), 0, std::sin( a0 ) }, p1 = { std::cos( a1 ), 0, std::sin( a1 ) };
        cup.triangle( { 0, 0.006f, 0 }, p1 * CupRadius + Vector3{ 0, 0.006f, 0 }, p0 * CupRadius + Vector3{ 0, 0.006f, 0 },
                      { 24, 26, 22, 255 } );
        cup.quad( p0 * CupRadius + Vector3{ 0, 0.007f, 0 }, p1 * CupRadius + Vector3{ 0, 0.007f, 0 },
                  p1 * ( CupRadius + 0.012f ) + Vector3{ 0, 0.007f, 0 }, p0 * ( CupRadius + 0.012f ) + Vector3{ 0, 0.007f, 0 },
                  { 245, 245, 240, 255 } );
    }
    m_cup = cup.build();
    m_cupAt = MatrixTranslate( pin.x, pin.y, pin.z );
    MeshBuilder marker;
    marker.frustum( { 0, 0, 0 }, 0.10f, 0.11f, 0.11f, 10, { 250, 240, 225, 255 }, { 250, 240, 225, 255 } );
    marker.frustum( { 0, 0.10f, 0 }, 0.08f, 0.11f, 0.0f, 10, { 236, 96, 70, 255 }, { 250, 140, 100, 255 } );
    m_marker = marker.build();
    const Vector3 tee = terrain.tee();
    const std::vector<CentreS> &line = terrain.centreLine();
    const Vector2 dir = line.size() > 4 ? Vector2Normalize( line[4].m_pos - line[0].m_pos ) : Vector2{ 0, 1 };
    const Vector2 left = { dir.y, -dir.x };
    for ( int k = 0; k < 2; ++k )
    {
        const Vector2 p = Vector2{ tee.x, tee.z } + left * ( k == 0 ? 2.6f : -2.6f ) + dir * 1.5f;
        m_markers[k] = MatrixTranslate( p.x, terrain.heightAt( p.x, p.y ) - 0.01f, p.y );
    }
    m_ready = true;
}

void Scenery::buildGround( int quality )
{
    const Terrain &t = *m_terrain;
    const GreenS  &g = t.hole().m_green;
    const float    gr = std::max( g.m_radii.x, g.m_radii.y ) + 14.0f;
    const float    coarse = quality >= 2 ? 1.0f : quality == 1 ? 1.5f : 2.0f;
    const Vector2  lo = t.gridMin(), hi = t.gridMax();
    const std::vector<float> xs = axisSteps( lo.x, hi.x, g.m_centre.x - gr, g.m_centre.x + gr, coarse, 0.5f );
    const std::vector<float> zs = axisSteps( lo.y, hi.y, g.m_centre.y - gr, g.m_centre.y + gr, coarse, 0.5f );
    const float sa = g.m_stripeAngle * DegToRad;
    const Vector2 stripeDir = { std::sin( sa ), std::cos( sa ) };
    const int   block = 120;
    for ( size_t z0 = 0; z0 + 1 < zs.size(); z0 += block )
        for ( size_t x0 = 0; x0 + 1 < xs.size(); x0 += block )
        {
            const size_t z1 = std::min( z0 + block, zs.size() - 1 ), x1 = std::min( x0 + block, xs.size() - 1 );
            IndexedS     m;
            const int    w = static_cast<int>( x1 - x0 + 1 );
            Vector3      bmin = { 1e9f, 1e9f, 1e9f }, bmax = { -1e9f, -1e9f, -1e9f };
            for ( size_t j = z0; j <= z1; ++j )
                for ( size_t i = x0; i <= x1; ++i )
                {
                    const float x = xs[i], z = zs[j];
                    const float h = t.heightAt( x, z );
                    const Vector3 n = t.normalAt( x, z );
                    // The colour: the surfaces round the point averaged, so edges are soft.
                    float r = 0, gg = 0, b = 0, sand = 0, fine = 0, stripe = 0;
                    int   cnt = 0;
                    for ( float dz = -0.5f; dz <= 0.5f; dz += 0.5f )
                        for ( float dx = -0.5f; dx <= 0.5f; dx += 0.5f )
                        {
                            const SurfaceE s = t.surfaceAt( x + dx, z + dz );
                            const Color    c = groundColor( s );
                            r += c.r, gg += c.g, b += c.b;
                            sand += s == SurfaceE::BUNKER ? 1.0f : 0.0f;
                            fine += s == SurfaceE::PUTTING_GREEN ? 1.0f : s == SurfaceE::FRINGE ? 0.5f : 0.0f;
                            stripe += s == SurfaceE::FAIRWAY || s == SurfaceE::PUTTING_GREEN ? 1.0f : s == SurfaceE::TEE ? 0.6f : 0.0f;
                            ++cnt;
                        }
                    const SurfaceE own = t.surfaceAt( x, z );
                    // Large, soft patches of a different green in the rough and the forest.
                    const float var = ( fbm( x * 0.03f, z * 0.03f ) - 0.5f ) * ( own == SurfaceE::ROUGH || own == SurfaceE::FOREST || own == SurfaceE::OB ? 0.35f : 0.08f );
                    const float k = 1.0f / cnt;
                    m.m_pos.insert( m.m_pos.end(), { x, h, z } );
                    m.m_nrm.insert( m.m_nrm.end(), { n.x, n.y, n.z } );
                    auto ch = [&]( float v, float f ) { return static_cast<unsigned char>( clampf( v * k * f, 0.0f, 255.0f ) ); };
                    m.m_col.insert( m.m_col.end(), { ch( r, 1.0f + var * 0.6f ), ch( gg, 1.0f + var ), ch( b, 1.0f - var * 0.5f ), 255 } );
                    float coord = 0.0f;
                    if ( own == SurfaceE::PUTTING_GREEN || own == SurfaceE::FRINGE )
                        coord = Vector2DotProduct( Vector2{ x, z } - g.m_centre, stripeDir ) / 2.4f;
                    else if ( own == SurfaceE::TEE )
                        coord = t.alongAt( x, z ) / 1.6f;
                    else
                        coord = t.alongAt( x, z ) / 7.5f;
                    m.m_uv.insert( m.m_uv.end(), { coord, stripe * k } );
                    m.m_uv2.insert( m.m_uv2.end(), { sand * k, fine * k } );
                    bmin = Vector3Min( bmin, { x, h, z } );
                    bmax = Vector3Max( bmax, { x, h, z } );
                }
            for ( int j = 0; j < static_cast<int>( z1 - z0 ); ++j )
                for ( int i = 0; i < w - 1; ++i )
                {
                    const unsigned short a = static_cast<unsigned short>( j * w + i ), b = static_cast<unsigned short>( a + 1 );
                    const unsigned short c = static_cast<unsigned short>( a + w ), d = static_cast<unsigned short>( c + 1 );
                    m.m_idx.insert( m.m_idx.end(), { a, c, d, a, d, b } );
                }
            ChunkS chunk;
            chunk.m_mesh = m.upload();
            chunk.m_box = { bmin, bmax };
            m_chunks.push_back( chunk );
        }
}

void Scenery::buildWater()
{
    const Terrain &t = *m_terrain;
    const int      step = 2;   // every metre
    const int      nx = t.nx() / step, nz = t.nz() / step;
    std::vector<float> level( static_cast<size_t>( nx ) * nz, Terrain::NoWater );
    for ( int j = 0; j < nz; ++j )
        for ( int i = 0; i < nx; ++i )
        {
            float l = Terrain::NoWater;
            for ( int dj = -3; dj <= 3; ++dj )
                for ( int di = -3; di <= 3; ++di )
                {
                    const int si = i * step + di, sj = j * step + dj;
                    if ( si < 0 || sj < 0 || si >= t.nx() || sj >= t.nz() ) continue;
                    l = std::max( l, t.waterSample( si, sj ) );
                }
            level[static_cast<size_t>( j ) * nx + i] = l;
        }
    MeshBuilder mb;
    const Vector2 lo = t.gridMin();
    const float   c = t.cell() * step;
    for ( int j = 0; j + 1 < nz; ++j )
        for ( int i = 0; i + 1 < nx; ++i )
        {
            const float l[4] = { level[static_cast<size_t>( j ) * nx + i], level[static_cast<size_t>( j ) * nx + i + 1],
                                 level[static_cast<size_t>( j + 1 ) * nx + i], level[static_cast<size_t>( j + 1 ) * nx + i + 1] };
            if ( l[0] <= Terrain::NoWater || l[1] <= Terrain::NoWater || l[2] <= Terrain::NoWater || l[3] <= Terrain::NoWater ) continue;
            auto v = [&]( int di, int dj, float lv )
            {
                const float x = lo.x + ( i + di ) * c, z = lo.y + ( j + dj ) * c;
                mb.vertex( { x, lv, z }, { 0, 1, 0 }, WHITE, { lv - t.heightAt( x, z ), 0.0f } );
            };
            v( 0, 0, l[0] ), v( 0, 1, l[2] ), v( 1, 1, l[3] );
            v( 0, 0, l[0] ), v( 1, 1, l[3] ), v( 1, 0, l[1] );
        }
    m_water = mb.build();
}

namespace
{

/** @brief The backdrop's shape: distance outside the hole's grid, the height there. */
struct BackdropS
{
    const Terrain *m_t;
    Vector2        m_lo, m_hi;

    float outside( float x, float z ) const
    {
        const float dx = std::max( { m_lo.x - x, 0.0f, x - m_hi.x } ), dz = std::max( { m_lo.y - z, 0.0f, z - m_hi.y } );
        return std::sqrt( dx * dx + dz * dz );
    }
    float height( float x, float z ) const
    {
        const float cx = clampf( x, m_lo.x, m_hi.x ), cz = clampf( z, m_lo.y, m_hi.y );
        const float edge = m_t->heightAt( cx, cz );
        const float d = outside( x, z );
        if ( d <= 0.0f ) return edge - 1.0f;
        const float hills = ( 0.5f + fbm( x * 0.0022f + 3.0f, z * 0.0022f ) ) * 140.0f;
        return edge - 1.0f + d * 0.035f + smooth01( ( d - 150.0f ) / 1100.0f ) * hills +
               ( fbm( x * 0.012f, z * 0.012f ) - 0.5f ) * 8.0f * smooth01( d / 60.0f );
    }
};

}   // namespace

float Scenery::backdropHeight( float x, float z ) const
{
    if ( !m_terrain ) return 0.0f;
    const BackdropS b{ m_terrain, m_terrain->gridMin(), m_terrain->gridMax() };
    return b.height( x, z );
}

void Scenery::buildBackdrop( int quality )
{
    const Terrain  &t = *m_terrain;
    const BackdropS b{ &t, t.gridMin(), t.gridMax() };
    const Vector2   mid = ( t.gridMin() + t.gridMax() ) * 0.5f;
    const float     reach = 2600.0f, cell = 40.0f;
    MeshBuilder     mb;
    const int       n = static_cast<int>( 2.0f * reach / cell );
    auto            nrm = [&]( float x, float z )
    {
        const float e = 6.0f;
        return Vector3Normalize( { b.height( x - e, z ) - b.height( x + e, z ), 2.0f * e, b.height( x, z - e ) - b.height( x, z + e ) } );
    };
    auto col = [&]( float x, float z )
    {
        const float d = b.outside( x, z );
        const float f = fbm( x * 0.01f, z * 0.01f );
        const Color meadow = { 96, 150, 56, 255 }, wood = { 58, 92, 44, 255 };
        return mixColor( mixColor( meadow, wood, clampf( f * 1.6f - 0.3f, 0.0f, 1.0f ) ), wood, smooth01( d / 500.0f ) * 0.6f );
    };
    for ( int j = 0; j < n; ++j )
        for ( int i = 0; i < n; ++i )
        {
            const float x0 = mid.x - reach + i * cell, z0 = mid.y - reach + j * cell, x1 = x0 + cell, z1 = z0 + cell;
            // Quads wholly inside the hole's grid are covered by it.
            if ( x0 > t.gridMin().x + 2.0f && x1 < t.gridMax().x - 2.0f && z0 > t.gridMin().y + 2.0f && z1 < t.gridMax().y - 2.0f )
                continue;
            auto v = [&]( float x, float z ) { mb.vertex( { x, b.height( x, z ), z }, nrm( x, z ), col( x, z ), { 0, 0 } ); };
            v( x0, z0 ), v( x0, z1 ), v( x1, z1 );
            v( x0, z0 ), v( x1, z1 ), v( x1, z0 );
        }
    m_backdrop = mb.build();

    // Woods on the near hills: thick at first, thinner further out.
    Rng         rng( t.hole().m_seed * 31u + 9u );
    const float far = quality >= 2 ? 420.0f : quality == 1 ? 300.0f : 180.0f;
    for ( float z = t.gridMin().y - far; z < t.gridMax().y + far; z += 9.0f )
        for ( float x = t.gridMin().x - far; x < t.gridMax().x + far; x += 9.0f )
        {
            const float px = x + rng.range( 0.0f, 9.0f ), pz = z + rng.range( 0.0f, 9.0f );
            const float d = b.outside( px, pz );
            if ( d < 3.0f || d > far ) continue;
            const float dens = fbm( px * 0.008f, pz * 0.008f );
            if ( rng.uniform() > 0.85f * smooth01( ( dens - 0.25f ) / 0.25f ) * ( 1.0f - 0.5f * d / far ) ) continue;
            const bool  conifer = rng.uniform() < 0.4f;
            const float h = rng.range( 13.0f, 22.0f ), crown = h * ( conifer ? 0.22f : 0.32f );
            const int   proto = conifer ? 3 + rng.below( 2 ) : rng.below( 3 );
            const float sxz = crown / ( conifer ? 0.24f : 0.32f );
            m_instances[proto].push_back(
                MatrixMultiply( MatrixMultiply( MatrixScale( sxz, h, sxz ), MatrixRotateY( rng.range( 0.0f, 6.28f ) ) ),
                                MatrixTranslate( px, b.height( px, pz ) - 0.3f, pz ) ) );
        }
}

void Scenery::buildTrees()
{
    Rng rng( 4242 );
    const Color bark = { 104, 78, 56, 255 }, barkTop = { 92, 70, 52, 255 };
    for ( int v = 0; v < 3; ++v )
    {
        // A broadleaf: a trunk with two limbs, a round crown of soft blobs (1 m tall; scaled per tree).
        MeshBuilder mb;
        mb.frustum( { 0, 0, 0 }, 0.5f, 0.035f, 0.022f, 7, bark, barkTop );
        mb.tube( { 0, 0.32f, 0 }, { 0.12f, 0.52f, 0.04f }, 0.012f, 5, barkTop );
        mb.tube( { 0, 0.36f, 0 }, { -0.10f, 0.55f, -0.05f }, 0.011f, 5, barkTop );
        const Vector3 crown = { 0, 0.62f, 0 };
        const Color   lo = v == 2 ? Color{ 74, 116, 44, 255 } : Color{ 62, 112, 44, 255 };
        const Color   hi = v == 1 ? Color{ 132, 176, 66, 255 } : Color{ 116, 166, 62, 255 };
        const int     blobs = 6 + v;
        blob( mb, crown + Vector3{ 0, 0.02f, 0 }, 0.21f, 1.15f, crown, lo, hi, rng );
        for ( int k = 0; k < blobs; ++k )
        {
            const float a = 2.0f * Pi * k / blobs + rng.range( -0.3f, 0.3f );
            const float r = rng.range( 0.13f, 0.17f );
            const Vector3 c = crown + Vector3{ std::cos( a ) * 0.16f, rng.range( -0.12f, 0.20f ), std::sin( a ) * 0.16f };
            blob( mb, c, r, 1.0f, crown, lo, hi, rng );
        }
        m_trees[v] = mb.build();
    }
    for ( int v = 0; v < 2; ++v )
    {
        // A conifer: a short trunk and stacked, drooping cones.
        MeshBuilder mb;
        mb.frustum( { 0, 0, 0 }, 0.3f, 0.028f, 0.02f, 7, bark, barkTop );
        const int tiers = 4 + v;
        for ( int k = 0; k < tiers; ++k )
        {
            const float f = static_cast<float>( k ) / tiers;
            const float y0 = 0.16f + f * 0.66f, hgt = 0.34f - f * 0.12f;
            const float r = 0.24f * ( 1.0f - f * 0.78f );
            mb.frustum( { 0, y0, 0 }, hgt, r, 0.0f, 10, Color{ 38, 84, 50, 255 }, Color{ 70, 122, 64, 255 } );
        }
        m_trees[3 + v] = mb.build();
    }
}

void Scenery::unload()
{
    if ( !m_ready ) return;
    for ( ChunkS &c : m_chunks ) UnloadMesh( c.m_mesh );
    m_chunks.clear();
    for ( Mesh *m : { &m_water, &m_backdrop, &m_pole, &m_flag, &m_cup, &m_marker } )
        if ( m->vertexCount > 0 ) UnloadMesh( *m );
    for ( int k = 0; k < 5; ++k )
    {
        if ( m_trees[k].vertexCount > 0 ) UnloadMesh( m_trees[k] );
        m_trees[k] = {};
        m_instances[k].clear();
    }
    m_water = m_backdrop = m_pole = m_flag = m_cup = m_marker = {};
    m_ready = false;
}

void Scenery::draw( Renderer &r, const Camera3D &camera ) const
{
    if ( !m_ready ) return;
    const Vector3 fwd = Vector3Normalize( camera.target - camera.position );
    if ( !r.inShadowPass() )
    {
        for ( const ChunkS &c : m_chunks )
        {
            // Skip a chunk wholly behind the camera.
            const Vector3 centre = ( c.m_box.min + c.m_box.max ) * 0.5f;
            const float   radius = Vector3Length( c.m_box.max - c.m_box.min ) * 0.5f;
            if ( Vector3DotProduct( centre - camera.position, fwd ) < -radius ) continue;
            r.draw( c.m_mesh, LitModeE::TERRAIN );
        }
        r.draw( m_backdrop, LitModeE::TERRAIN );
        r.draw( m_cup, LitModeE::PLAIN, m_cupAt );
        for ( const Matrix &m : m_markers ) r.draw( m_marker, LitModeE::PLAIN, m );
    }
    for ( int k = 0; k < 5; ++k )
        r.drawInstanced( m_trees[k], LitModeE::FOLIAGE, m_instances[k].data(), static_cast<int>( m_instances[k].size() ) );
    r.draw( m_pole, LitModeE::PLAIN, m_flagAt );
    r.draw( m_flag, LitModeE::CLOTH,
            MatrixMultiply( MatrixMultiply( MatrixTranslate( 0.012f, FlagHeight - 0.02f, 0 ), MatrixRotateY( m_flagYaw ) ), m_flagAt ) );
}

void Scenery::drawWater( Renderer &r ) const
{
    if ( m_ready && !r.inShadowPass() ) r.draw( m_water, LitModeE::WATER );
}

}   // namespace evergreen
