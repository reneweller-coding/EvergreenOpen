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
 *        Alpha carries how far out on the crown a point lies (the shader's ambient occlusion).
 * @param[in,out] mb      the builder
 * @param[in]     c       its centre
 * @param[in]     r       radius
 * @param[in]     squash  vertical scale
 * @param[in]     crown   the crown's middle
 * @param[in]     radius  the crown's radius (for the colour ramp and the occlusion)
 * @param[in]     lo      colour at the bottom
 * @param[in]     hi      colour at the top
 * @param[in]     rng     jitter
 * @param[in]     rings   rings
 * @param[in]     segs    segments
 */
void blob( MeshBuilder &mb, Vector3 c, float r, float squash, Vector3 crown, float radius, Color lo, Color hi, Rng &rng,
           int rings = 7, int segs = 10 )
{
    std::vector<Vector3> p( ( rings + 1 ) * ( segs + 1 ) );
    for ( int i = 0; i <= rings; ++i )
        for ( int j = 0; j <= segs; ++j )
        {
            const float th = Pi * i / rings, ph = 2.0f * Pi * ( j % segs ) / segs;
            const float k = ( i == 0 || i == rings ) ? 1.0f : 1.0f + rng.range( -0.07f, 0.07f );
            p[i * ( segs + 1 ) + j] = c + Vector3{ std::sin( th ) * std::cos( ph ) * r * k, std::cos( th ) * r * squash * k,
                                                   std::sin( th ) * std::sin( ph ) * r * k };
        }
    for ( int j = 0; j < segs; ++j ) p[0 * ( segs + 1 ) + j] = p[0], p[rings * ( segs + 1 ) + j] = p[rings * ( segs + 1 )];
    for ( int i = 0; i <= rings; ++i ) p[i * ( segs + 1 ) + segs] = p[i * ( segs + 1 )];
    auto vtx = [&]( Vector3 q )
    {
        const Vector3 n = Vector3Normalize( Vector3Normalize( q - c ) * 0.35f + Vector3Normalize( q - crown + Vector3{ 0, 0.02f, 0 } ) * 0.65f );
        const float   t = clampf( ( q.y - ( crown.y - radius * 0.8f ) ) / ( radius * 1.6f ), 0.0f, 1.0f );
        Color         col = mixColor( lo, hi, 0.15f + 0.7f * t );
        col.a = static_cast<unsigned char>( 255.0f * clampf( ( Vector3Distance( q, crown ) / radius - 0.35f ) / 0.65f, 0.0f, 1.0f ) );
        mb.vertex( q, n, col );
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

/** @brief A round broadleaf crown: a core, a ring of blobs, a few on top. */
void broadCrown( MeshBuilder &mb, Vector3 crown, float radius, float squash, int ring, Color lo, Color hi, Rng &rng, bool far )
{
    const int rings = far ? 4 : 7, segs = far ? 6 : 10;
    blob( mb, crown, radius * 0.72f, squash, crown, radius, lo, hi, rng, rings, segs );
    for ( int k = 0; k < ring; ++k )
    {
        const float   a = 2.0f * Pi * k / ring + rng.range( -0.25f, 0.25f );
        const float   r = radius * rng.range( 0.42f, 0.55f );
        const Vector3 c = crown + Vector3{ std::cos( a ) * radius * 0.55f, rng.range( -0.25f, 0.25f ) * radius * squash, std::sin( a ) * radius * 0.55f };
        blob( mb, c, r, squash, crown, radius, lo, hi, rng, rings, segs );
    }
    if ( far ) return;
    for ( int k = 0; k < 3; ++k )
    {
        const float   a = 2.0f * Pi * k / 3 + rng.range( 0.0f, 1.0f );
        const Vector3 c = crown + Vector3{ std::cos( a ) * radius * 0.25f, radius * squash * 0.5f, std::sin( a ) * radius * 0.25f };
        blob( mb, c, radius * rng.range( 0.38f, 0.48f ), squash, crown, radius, lo, hi, rng, rings, segs );
    }
}

/** @brief A conifer's tier: a cone with a jagged, drooping rim of branch tips. */
void conTier( MeshBuilder &mb, float y0, float height, float r, int sides, Color lo, Color hi, Color under )
{
    const Vector3 tip = { 0, y0 + height, 0 };
    auto rim = [&]( int i )
    {
        const float a = 2.0f * Pi * i / sides;
        const float k = i % 2 == 0 ? 1.0f : 0.76f;
        return Vector3{ std::cos( a ) * r * k, y0 - ( i % 2 == 0 ? 0.03f : 0.0f ) * r * 4.0f, std::sin( a ) * r * k };
    };
    for ( int i = 0; i < sides; ++i )
    {
        const Vector3 a = rim( i ), b = rim( i + 1 );
        auto          nrm = [&]( Vector3 q ) { return Vector3Normalize( Vector3{ q.x, r * 0.9f, q.z } ); };
        Color         l = lo, h = hi;
        l.a = 200, h.a = 255;
        mb.vertex( tip, Vector3Normalize( nrm( a ) + nrm( b ) ), h );
        mb.vertex( b, nrm( b ), l );
        mb.vertex( a, nrm( a ), l );
        Color u = under;
        u.a = 90;
        mb.vertex( a, { 0, -1, 0 }, u );
        mb.vertex( b, { 0, -1, 0 }, u );
        mb.vertex( { 0, y0 + height * 0.15f, 0 }, { 0, -1, 0 }, u );
    }
}

/** @brief A tuft of grass blades (or reeds) one unit tall, seen from both sides. */
void blades( MeshBuilder &mb, int count, float width, float lean, Color lo, Color hi, Rng &rng )
{
    for ( int k = 0; k < count; ++k )
    {
        const float   a = 2.0f * Pi * k / count + rng.range( -0.4f, 0.4f );
        const Vector2 d = { std::cos( a ), std::sin( a ) };
        const float   r0 = rng.range( 0.0f, 0.12f ), h = rng.range( 0.6f, 1.0f ), l = rng.range( 0.4f, 1.0f ) * lean;
        const Vector3 base = { d.x * r0, 0, d.y * r0 };
        const Vector3 side = { -d.y * width, 0, d.x * width };
        const Vector3 tip = base + Vector3{ d.x * l, h, d.y * l };
        const Vector3 n = { 0, 1, 0 };
        mb.vertex( base - side, n, lo ), mb.vertex( base + side, n, lo ), mb.vertex( tip, n, hi );
        mb.vertex( base + side, n, lo ), mb.vertex( base - side, n, lo ), mb.vertex( tip, n, hi );
    }
}

/** @return the rough family's colour under a surface (the masked surfaces lie over semirough) */
Color groundColor( SurfaceE s )
{
    switch ( s )
    {
    case SurfaceE::ROUGH: return { 70, 124, 44, 255 };
    case SurfaceE::OB: return { 66, 116, 42, 255 };
    case SurfaceE::FOREST: return { 80, 98, 46, 255 };
    case SurfaceE::WATER: return { 84, 100, 56, 255 };
    default: return { 84, 146, 52, 255 };
    }
}

/** @return how wild (long) the grass of a surface is */
float wildness( SurfaceE s )
{
    switch ( s )
    {
    case SurfaceE::ROUGH:
    case SurfaceE::OB: return 1.0f;
    case SurfaceE::FOREST: return 0.8f;
    case SurfaceE::SEMIROUGH: return 0.45f;
    case SurfaceE::WATER: return 0.7f;
    default: return 0.3f;
    }
}

/** @return a hash of a position in [0, 1) */
float hash2( float x, float z )
{
    const float v = std::sin( x * 12.9898f + z * 78.233f ) * 43758.5453f;
    return v - std::floor( v );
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
    m_quality = quality;
    buildTrees();
    buildGround( quality );
    buildWater();
    buildBackdrop( quality );

    // The trees of the hole: broadleaves, conifers, a few birches and the mood's accent trees.
    for ( const TreeS &t : terrain.trees() )
    {
        const float u = hash2( t.m_pos.x, t.m_pos.z );
        int         proto = t.m_conifer ? CONIFER_A + ( t.m_variant % 2 ) : BROAD_A + t.m_variant % 3;
        if ( !t.m_conifer && u < 0.14f ) proto = BIRCH;
        else if ( !t.m_conifer && u < 0.21f ) proto = ACCENT;
        const float  sxz = t.m_crown / ( t.m_conifer ? 0.24f : proto == BIRCH ? 0.26f : 0.32f );
        const Matrix m = MatrixMultiply( MatrixMultiply( MatrixScale( sxz, t.m_height, sxz ), MatrixRotateY( t.m_turn ) ),
                                         MatrixTranslate( t.m_pos.x, t.m_pos.y - 0.05f, t.m_pos.z ) );
        m_instances[proto].push_back( m );
    }
    buildPlants();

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

    // The masks at the terrain's grid, softened once.
    {
        const int                  nx = t.nx(), nz = t.nz();
        std::vector<unsigned char> raw( static_cast<size_t>( nx ) * nz * 4 ), px( raw.size() );
        for ( int j = 0; j < nz; ++j )
            for ( int i = 0; i < nx; ++i )
            {
                const SurfaceE s = t.surfaceSample( i, j );
                unsigned char *q = &raw[( static_cast<size_t>( j ) * nx + i ) * 4];
                q[0] = s == SurfaceE::FAIRWAY || s == SurfaceE::TEE ? 255 : 0;
                q[1] = s == SurfaceE::PUTTING_GREEN ? 255 : s == SurfaceE::FRINGE ? 128 : 0;
                q[2] = s == SurfaceE::BUNKER ? 255 : 0;
                q[3] = s == SurfaceE::PATH ? 255 : 0;
            }
        for ( int j = 0; j < nz; ++j )
            for ( int i = 0; i < nx; ++i )
                for ( int c = 0; c < 4; ++c )
                {
                    int sum = 0, w = 0;
                    for ( int dj = -1; dj <= 1; ++dj )
                        for ( int di = -1; di <= 1; ++di )
                        {
                            const int ii = std::clamp( i + di, 0, nx - 1 ), jj = std::clamp( j + dj, 0, nz - 1 );
                            const int k = ( di == 0 ? 2 : 1 ) * ( dj == 0 ? 2 : 1 );
                            sum += raw[( static_cast<size_t>( jj ) * nx + ii ) * 4 + c] * k;
                            w += k;
                        }
                    px[( static_cast<size_t>( j ) * nx + i ) * 4 + c] = static_cast<unsigned char>( sum / w );
                }
        Image img = { px.data(), nx, nz, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        m_mask = LoadTextureFromImage( img );
        SetTextureFilter( m_mask, TEXTURE_FILTER_BILINEAR );
        SetTextureWrap( m_mask, TEXTURE_WRAP_CLAMP );
    }

    // The trees' shade baked at 1 m: ambient occlusion round the trunks, the crowns' sun shadow (where the shadow
    // map does not reach).
    const Vector3 sun = Vector3Normalize( lightFor( m_mood ).m_sunDir );
    const int     bw = static_cast<int>( hi.x - lo.x ) + 2, bh = static_cast<int>( hi.y - lo.y ) + 2;
    std::vector<float> aoMap( static_cast<size_t>( bw ) * bh, 1.0f ), sunMap( aoMap.size(), 1.0f );
    {
        const Vector2 sh = Vector2Normalize( { sun.x, sun.z } );
        const float   along = 1.0f / std::max( sun.y, 0.2f );
        for ( const TreeS &tr : t.trees() )
        {
            const float   cr = tr.m_crown;
            const float   cy = tr.m_height * ( tr.m_conifer ? 0.5f : 0.62f );
            const Vector2 c = { tr.m_pos.x - sun.x / std::max( sun.y, 0.2f ) * cy, tr.m_pos.z - sun.z / std::max( sun.y, 0.2f ) * cy };
            const float   reach = cr * along + 2.0f;
            for ( int j = static_cast<int>( std::min( c.y, tr.m_pos.z ) - reach - lo.y ); j <= static_cast<int>( std::max( c.y, tr.m_pos.z ) + reach - lo.y ) + 1; ++j )
                for ( int i = static_cast<int>( std::min( c.x, tr.m_pos.x ) - reach - lo.x ); i <= static_cast<int>( std::max( c.x, tr.m_pos.x ) + reach - lo.x ) + 1; ++i )
                {
                    if ( i < 0 || j < 0 || i >= bw || j >= bh ) continue;
                    const Vector2 p = { lo.x + i, lo.y + j };
                    const size_t  k = static_cast<size_t>( j ) * bw + i;
                    // The shadow: an ellipse stretched along the sun.
                    const Vector2 d = p - c;
                    const float   a = Vector2DotProduct( d, sh ) / along, b = Vector2DotProduct( d, { -sh.y, sh.x } );
                    const float   e = std::sqrt( a * a + b * b ) / ( cr * ( tr.m_conifer ? 0.85f : 1.0f ) );
                    sunMap[k] *= 1.0f - 0.78f * ( 1.0f - smooth01( ( e - 0.55f ) / 0.5f ) );
                    const float r = Vector2Distance( p, { tr.m_pos.x, tr.m_pos.z } ) / cr;
                    aoMap[k] *= 1.0f - 0.32f * ( 1.0f - smooth01( ( r - 0.15f ) / 1.2f ) );
                }
        }
    }
    auto baked = [&]( const std::vector<float> &m, float x, float z )
    {
        const float fx = clampf( x - lo.x, 0.0f, bw - 1.001f ), fz = clampf( z - lo.y, 0.0f, bh - 1.001f );
        const int   i = static_cast<int>( fx ), j = static_cast<int>( fz );
        const float u = fx - i, v = fz - j;
        auto at = [&]( int a, int b ) { return m[static_cast<size_t>( std::min( b, bh - 1 ) ) * bw + std::min( a, bw - 1 )]; };
        return lerpf( lerpf( at( i, j ), at( i + 1, j ), u ), lerpf( at( i, j + 1 ), at( i + 1, j + 1 ), u ), v );
    };

    const std::vector<float> xs = axisSteps( lo.x, hi.x, g.m_centre.x - gr, g.m_centre.x + gr, coarse, 0.5f );
    const std::vector<float> zs = axisSteps( lo.y, hi.y, g.m_centre.y - gr, g.m_centre.y + gr, coarse, 0.5f );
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
                    // The rough family's colour and wildness round the point, averaged so edges are soft.
                    float r = 0, gg = 0, b = 0, wild = 0;
                    int   cnt = 0;
                    for ( float dz = -1.0f; dz <= 1.0f; dz += 1.0f )
                        for ( float dx = -1.0f; dx <= 1.0f; dx += 1.0f )
                        {
                            const SurfaceE s = t.surfaceAt( x + dx, z + dz );
                            const Color    c = groundColor( s );
                            r += c.r, gg += c.g, b += c.b;
                            wild += wildness( s );
                            ++cnt;
                        }
                    // Large, soft patches of a different green.
                    const float var = ( fbm( x * 0.03f, z * 0.03f ) - 0.5f ) * 0.3f * ( wild / cnt );
                    const float k = 1.0f / cnt;
                    m.m_pos.insert( m.m_pos.end(), { x, h, z } );
                    m.m_nrm.insert( m.m_nrm.end(), { n.x, n.y, n.z } );
                    auto ch = [&]( float v, float f ) { return static_cast<unsigned char>( clampf( v * k * f, 0.0f, 255.0f ) ); };
                    const float sunVis = baked( sunMap, x, z ), ao = baked( aoMap, x, z );
                    m.m_col.insert( m.m_col.end(), { ch( r, 1.0f + var * 0.7f ), ch( gg, 1.0f + var ), ch( b, 1.0f - var * 0.4f ),
                                                     static_cast<unsigned char>( 255.0f * clampf( sunVis, 0.0f, 1.0f ) ) } );
                    m.m_uv.insert( m.m_uv.end(), { t.alongAt( x, z ) / ( t.surfaceAt( x, z ) == SurfaceE::TEE ? 1.6f : 7.5f ), wild * k } );
                    m.m_uv2.insert( m.m_uv2.end(), { std::max( ao, 0.45f ), 0.0f } );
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
    Rng             rng( t.hole().m_seed * 31u + 9u );

    // Villages on the hills: a few clusters of houses, one with a church.
    std::vector<Vector3> villages;
    {
        const Vector2 fwd = Vector2Normalize( t.centreLine().size() > 2 ? t.centreLine().back().m_pos - t.centreLine().front().m_pos : Vector2{ 0, 1 } );
        const Vector2 side = { fwd.y, -fwd.x };
        const Vector2 sites[3] = { fwd * 1.0f + side * rng.range( -0.4f, 0.4f ), side * 1.0f + fwd * rng.range( -0.2f, 0.6f ),
                                   side * -1.0f + fwd * rng.range( -0.2f, 0.6f ) };
        MeshBuilder   vb;
        for ( int v = 0; v < 3; ++v )
        {
            const Vector2 dir = Vector2Normalize( sites[v] );
            const Vector2 far = ( v == 0 ? t.gridMax().y > 0 ? Vector2{ mid.x, t.gridMax().y } : mid : mid ) + dir * rng.range( 420.0f, 700.0f ) +
                                ( v == 0 ? Vector2{ 0, 0 } : dir * ( ( t.gridMax().x - t.gridMin().x ) * 0.5f ) );
            villages.push_back( { far.x, b.height( far.x, far.y ), far.y } );
            const int houses = 7 + rng.below( 6 );
            for ( int k = 0; k <= houses; ++k )
            {
                const bool    church = k == houses && v != 2;
                const float   ang = rng.range( 0.0f, 6.28f ), dist = church ? 0.0f : rng.range( 12.0f, 70.0f );
                const Vector2 p = far + Vector2{ std::cos( ang ), std::sin( ang ) } * dist;
                const float   yaw = rng.range( 0.0f, 6.28f ) * 0.0f + std::atan2( dir.x, dir.y ) + ( rng.uniform() < 0.5f ? 0.0f : Pi * 0.5f );
                const float   w = church ? 7.0f : rng.range( 6.0f, 9.0f ), d = church ? 16.0f : rng.range( 5.0f, 7.0f );
                const float   hw = church ? 8.0f : rng.range( 3.5f, 4.8f ), roof = church ? 6.0f : rng.range( 3.0f, 4.2f );
                const float   y0 = std::min( { b.height( p.x - 5, p.y - 5 ), b.height( p.x + 5, p.y - 5 ), b.height( p.x - 5, p.y + 5 ),
                                               b.height( p.x + 5, p.y + 5 ) } ) - 0.5f;
                const Vector3 ax = { std::cos( yaw ), 0, -std::sin( yaw ) }, az = { std::sin( yaw ), 0, std::cos( yaw ) };
                const Vector3 c = { p.x, y0, p.y };
                const Color   wall = rng.uniform() < 0.7f ? Color{ 238, 230, 214, 255 } : Color{ 236, 214, 176, 255 };
                const Color   tile = rng.uniform() < 0.75f ? Color{ 172, 74, 52, 255 } : Color{ 110, 84, 74, 255 };
                vb.box( c + Vector3{ 0, hw * 0.5f, 0 }, ax * ( w * 0.5f ), { 0, hw * 0.5f, 0 }, az * ( d * 0.5f ), wall );
                // A gable roof along az.
                const Vector3 e0 = c + Vector3{ 0, hw, 0 } - az * ( d * 0.5f + 0.4f ), e1 = c + Vector3{ 0, hw, 0 } + az * ( d * 0.5f + 0.4f );
                const Vector3 ridge = { 0, roof, 0 }, eave = ax * ( w * 0.5f + 0.5f );
                vb.quad( e0 + eave, e1 + eave, e1 + ridge, e0 + ridge, tile );
                vb.quad( e1 - eave, e0 - eave, e0 + ridge, e1 + ridge, tile );
                vb.triangle( e0 - eave, e0 + eave, e0 + ridge, wall );
                vb.triangle( e1 + eave, e1 - eave, e1 + ridge, wall );
                if ( church )
                {
                    const Vector3 tc = c + az * ( d * 0.5f + 2.2f );
                    vb.box( tc + Vector3{ 0, 9.0f, 0 }, ax * 2.2f, { 0, 9.0f, 0 }, az * 2.2f, wall );
                    vb.frustum( tc + Vector3{ 0, 18.0f, 0 }, 9.0f, 3.0f, 0.0f, 4, { 80, 92, 84, 255 }, { 80, 92, 84, 255 } );
                }
            }
        }
        m_village = vb.build();
    }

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
        // Patchwork fields: meadows, a lighter hay field, now and then ripe corn.
        const float u = x * 0.8f + z * 0.6f, v = -x * 0.6f + z * 0.8f;
        const float field = hash2( std::floor( u / 110.0f ), std::floor( v / 75.0f ) );
        const Color meadow = field < 0.45f ? Color{ 92, 148, 56, 255 } : field < 0.7f ? Color{ 118, 160, 66, 255 } : field < 0.85f ? Color{ 150, 160, 80, 255 } : Color{ 196, 176, 96, 255 };
        const Color wood = { 52, 86, 42, 255 };
        return mixColor( mixColor( meadow, wood, clampf( f * 1.6f - 0.3f, 0.0f, 1.0f ) ), wood, smooth01( d / 500.0f ) * 0.45f );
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

    // Woods on the near hills: thick at first, thinner further out; detailed trees near, simple ones far.
    const float far = quality >= 2 ? 420.0f : quality == 1 ? 300.0f : 180.0f;
    for ( float z = t.gridMin().y - far; z < t.gridMax().y + far; z += 9.0f )
        for ( float x = t.gridMin().x - far; x < t.gridMax().x + far; x += 9.0f )
        {
            const float px = x + rng.range( 0.0f, 9.0f ), pz = z + rng.range( 0.0f, 9.0f );
            const float d = b.outside( px, pz );
            if ( d < 3.0f || d > far ) continue;
            bool nearVillage = false;
            for ( const Vector3 &v : villages ) nearVillage = nearVillage || Vector2Distance( { px, pz }, { v.x, v.z } ) < 110.0f;
            if ( nearVillage ) continue;
            const float dens = fbm( px * 0.008f, pz * 0.008f );
            if ( rng.uniform() > 0.85f * smooth01( ( dens - 0.25f ) / 0.25f ) * ( 1.0f - 0.5f * d / far ) ) continue;
            const bool  conifer = rng.uniform() < 0.4f;
            const float h = rng.range( 13.0f, 22.0f ), crown = h * ( conifer ? 0.22f : 0.32f );
            const bool  close = d < 60.0f;
            const int   proto = conifer ? ( close ? CONIFER_A + rng.below( 2 ) : CONIFER_FAR ) : ( close ? BROAD_A + rng.below( 3 ) : BROAD_FAR );
            const float sxz = crown / ( conifer ? 0.24f : 0.32f );
            m_instances[proto].push_back(
                MatrixMultiply( MatrixMultiply( MatrixScale( sxz, h, sxz ), MatrixRotateY( rng.range( 0.0f, 6.28f ) ) ),
                                MatrixTranslate( px, b.height( px, pz ) - 0.3f, pz ) ) );
        }
}

void Scenery::buildTrees()
{
    Rng rng( 4242 );
    const Color bark = { 96, 74, 56, 255 }, barkTop = { 84, 66, 50, 255 };
    for ( int v = 0; v < 3; ++v )
    {
        // A broadleaf: a trunk with two limbs, a round crown of soft blobs (1 m tall; scaled per tree).
        MeshBuilder mb;
        mb.frustum( { 0, 0, 0 }, 0.55f, 0.04f, 0.022f, 8, bark, barkTop );
        mb.tube( { 0, 0.32f, 0 }, { 0.12f, 0.52f, 0.04f }, 0.012f, 5, barkTop );
        mb.tube( { 0, 0.36f, 0 }, { -0.10f, 0.55f, -0.05f }, 0.011f, 5, barkTop );
        const float   squash = v == 1 ? 1.25f : v == 2 ? 0.9f : 1.05f;
        const float   radius = v == 2 ? 0.33f : 0.3f;
        const Vector3 crown = { 0, v == 1 ? 0.66f : 0.62f, 0 };
        const Color   lo = v == 2 ? Color{ 60, 104, 40, 255 } : Color{ 50, 98, 42, 255 };
        const Color   hi = v == 1 ? Color{ 136, 182, 70, 255 } : Color{ 118, 170, 64, 255 };
        broadCrown( mb, crown, radius, squash, 7 + v, lo, hi, rng, false );
        m_trees[BROAD_A + v] = mb.build();
    }
    {
        MeshBuilder mb;
        mb.frustum( { 0, 0, 0 }, 0.5f, 0.04f, 0.024f, 6, bark, barkTop );
        broadCrown( mb, { 0, 0.62f, 0 }, 0.3f, 1.05f, 5, { 56, 100, 42, 255 }, { 116, 166, 62, 255 }, rng, true );
        m_trees[BROAD_FAR] = mb.build();
    }
    for ( int v = 0; v < 2; ++v )
    {
        // A conifer: a short trunk and stacked, drooping tiers with jagged rims.
        MeshBuilder mb;
        mb.frustum( { 0, 0, 0 }, 0.3f, 0.028f, 0.02f, 7, bark, barkTop );
        const int tiers = 5 + v;
        for ( int k = 0; k < tiers; ++k )
        {
            const float f = static_cast<float>( k ) / tiers;
            const float y0 = 0.14f + f * 0.68f, hgt = 0.30f - f * 0.1f;
            const float r = 0.25f * ( 1.0f - f * 0.8f );
            conTier( mb, y0, hgt, r, 18, Color{ 30, 74, 46, 255 }, Color{ 66, 118, 62, 255 }, Color{ 22, 46, 30, 255 } );
        }
        m_trees[CONIFER_A + v] = mb.build();
    }
    {
        MeshBuilder mb;
        mb.frustum( { 0, 0, 0 }, 0.3f, 0.028f, 0.02f, 5, bark, barkTop );
        for ( int k = 0; k < 3; ++k )
        {
            const float f = k / 3.0f;
            conTier( mb, 0.16f + f * 0.62f, 0.34f - f * 0.1f, 0.25f * ( 1.0f - f * 0.75f ), 8, Color{ 32, 76, 48, 255 }, Color{ 62, 112, 60, 255 },
                     Color{ 24, 48, 32, 255 } );
        }
        m_trees[CONIFER_FAR] = mb.build();
    }
    {
        // A birch: a slender white trunk with dark marks, an airy crown of small light blobs.
        MeshBuilder mb;
        for ( int k = 0; k < 12; ++k )
        {
            const float y = k * 0.055f, r0 = 0.03f - k * 0.0015f;
            mb.frustum( { 0, y, 0 }, 0.045f, r0, r0 - 0.0015f, 7, { 236, 232, 222, 255 }, { 232, 228, 218, 255 } );
            if ( k % 3 == 1 ) mb.frustum( { 0, y + 0.045f, 0 }, 0.01f, r0 + 0.001f, r0 - 0.001f, 7, { 50, 46, 42, 255 }, { 50, 46, 42, 255 } );
            else mb.frustum( { 0, y + 0.045f, 0 }, 0.01f, r0 - 0.0015f, r0 - 0.0015f, 7, { 236, 232, 222, 255 }, { 236, 232, 222, 255 } );
        }
        const Vector3 crown = { 0, 0.68f, 0 };
        const Color   lo = { 92, 140, 54, 255 }, hi = { 172, 204, 92, 255 };
        for ( int k = 0; k < 11; ++k )
        {
            const float   a = 2.0f * Pi * k / 11 + rng.range( -0.3f, 0.3f ), rr = k == 0 ? 0.0f : rng.range( 0.08f, 0.2f );
            const Vector3 c = crown + Vector3{ std::cos( a ) * rr, rng.range( -0.2f, 0.22f ), std::sin( a ) * rr };
            blob( mb, c, rng.range( 0.08f, 0.12f ), 1.35f, crown, 0.3f, lo, hi, rng, 6, 8 );
        }
        m_trees[BIRCH] = mb.build();
    }
    {
        // The mood's accent tree.
        Color lo = { 100, 44, 42, 255 }, hi = { 168, 84, 64, 255 };   // copper beech
        if ( m_mood == MoodE::MORNING ) lo = { 214, 150, 172, 255 }, hi = { 252, 228, 238, 255 };   // blossom
        if ( m_mood == MoodE::MIDDAY ) lo = { 130, 160, 48, 255 }, hi = { 214, 214, 92, 255 };     // golden robinia
        if ( m_mood == MoodE::EVENING ) lo = { 184, 84, 30, 255 }, hi = { 244, 176, 62, 255 };     // autumn
        MeshBuilder mb;
        mb.frustum( { 0, 0, 0 }, 0.55f, 0.04f, 0.022f, 8, bark, barkTop );
        broadCrown( mb, { 0, 0.62f, 0 }, 0.3f, 1.0f, 8, lo, hi, rng, false );
        m_trees[ACCENT] = mb.build();
    }
    {
        // A bush: a low heap of blobs (1 m tall, 1 m wide at scale 1).
        MeshBuilder   mb;
        const Vector3 c = { 0, 0.45f, 0 };
        blob( mb, c, 0.34f, 1.0f, c, 0.5f, { 44, 86, 38, 255 }, { 104, 152, 60, 255 }, rng, 6, 9 );
        for ( int k = 0; k < 5; ++k )
        {
            const float a = 2.0f * Pi * k / 5 + rng.range( -0.3f, 0.3f );
            blob( mb, c + Vector3{ std::cos( a ) * 0.26f, rng.range( -0.15f, 0.08f ), std::sin( a ) * 0.26f }, rng.range( 0.2f, 0.27f ), 1.0f, c, 0.5f,
                  { 44, 86, 38, 255 }, { 104, 152, 60, 255 }, rng, 5, 8 );
        }
        m_trees[BUSH] = mb.build();
    }
    {
        MeshBuilder mb;
        blades( mb, 18, 0.045f, 0.4f, { 46, 84, 34, 255 }, { 118, 162, 70, 255 }, rng );
        m_trees[TUFT] = mb.build();
    }
    {
        MeshBuilder mb;
        blades( mb, 16, 0.03f, 0.2f, { 54, 90, 42, 255 }, { 128, 156, 78, 255 }, rng );
        for ( int k = 0; k < 2; ++k )
        {
            const Vector3 b = { rng.range( -0.06f, 0.06f ), 0, rng.range( -0.06f, 0.06f ) };
            mb.tube( b, b + Vector3{ 0, 0.95f, 0 }, 0.006f, 4, { 96, 120, 60, 255 } );
            mb.frustum( b + Vector3{ 0, 0.78f, 0 }, 0.12f, 0.022f, 0.02f, 6, { 98, 66, 40, 255 }, { 110, 74, 44, 255 }, true );
        }
        m_trees[REED] = mb.build();
    }
}

void Scenery::buildPlants()
{
    const Terrain &t = *m_terrain;
    Rng            rng( t.hole().m_seed * 77u + 5u );
    auto place = [&]( int proto, float x, float z, float h, float wide, float y )
    {
        m_instances[proto].push_back( MatrixMultiply( MatrixMultiply( MatrixScale( wide, h, wide ), MatrixRotateY( rng.range( 0.0f, 6.28f ) ) ),
                                                      MatrixTranslate( x, y, z ) ) );
    };
    auto wildGround = [&]( float x, float z )
    {
        const SurfaceE s = t.surfaceAt( x, z );
        return s == SurfaceE::ROUGH || s == SurfaceE::FOREST || s == SurfaceE::OB;
    };
    // Bushes at the trees' feet and along the forest edge.
    for ( const TreeS &tr : t.trees() )
    {
        const int count = rng.uniform() < 0.55f ? 1 + rng.below( 2 ) : 0;
        for ( int k = 0; k < count; ++k )
        {
            const float a = rng.range( 0.0f, 6.28f ), d = tr.m_crown * rng.range( 0.5f, 1.2f );
            const float x = tr.m_pos.x + std::cos( a ) * d, z = tr.m_pos.z + std::sin( a ) * d;
            if ( !wildGround( x, z ) || t.fairwayEdgeAt( x, z ) < 4.0f ) continue;
            const float h = rng.range( 0.7f, 1.6f );
            place( BUSH, x, z, h, h * rng.range( 1.0f, 1.5f ), t.heightAt( x, z ) - 0.08f );
        }
        for ( int k = 0; k < 3 && m_quality > 0; ++k )
        {
            const float a = rng.range( 0.0f, 6.28f ), d = rng.range( 0.4f, 2.5f );
            const float x = tr.m_pos.x + std::cos( a ) * d, z = tr.m_pos.z + std::sin( a ) * d;
            if ( wildGround( x, z ) ) place( TUFT, x, z, rng.range( 0.3f, 0.5f ), rng.range( 0.3f, 0.45f ), t.heightAt( x, z ) - 0.02f );
        }
    }
    // Grass tufts in the rough (more on high), in cells of 16 m that are drawn only near the camera.
    if ( m_quality > 0 )
    {
        const float   step = m_quality >= 2 ? 0.75f : 1.2f;
        const Vector2 lo = t.gridMin(), hi = t.gridMax();
        for ( float z = lo.y; z < hi.y; z += step )
            for ( float x = lo.x; x < hi.x; x += step )
            {
                const float    px = x + rng.range( 0.0f, step ), pz = z + rng.range( 0.0f, step );
                const SurfaceE s = t.surfaceAt( px, pz );
                float          dens = s == SurfaceE::ROUGH ? 0.55f : s == SurfaceE::FOREST ? 0.3f : s == SurfaceE::OB ? 0.35f : s == SurfaceE::SEMIROUGH ? 0.05f : 0.0f;
                if ( dens <= 0.0f ) continue;
                dens *= 1.0f - 0.7f * smooth01( ( t.fairwayEdgeAt( px, pz ) - 20.0f ) / 30.0f );
                dens *= 0.4f + 0.9f * fbm( px * 0.15f, pz * 0.15f );
                if ( rng.uniform() > dens ) continue;
                const float h = rng.range( 0.22f, 0.42f ) * ( s == SurfaceE::SEMIROUGH ? 0.6f : 1.0f );
                place( TUFT, px, pz, h, h * rng.range( 0.9f, 1.3f ), t.heightAt( px, pz ) - 0.02f );
            }
    }
    // Sort the tufts into cells.
    {
        const float cell = 16.0f;
        const int   cx = static_cast<int>( ( t.gridMax().x - t.gridMin().x ) / cell ) + 1;
        const int   cz = static_cast<int>( ( t.gridMax().y - t.gridMin().y ) / cell ) + 1;
        m_tufts.assign( static_cast<size_t>( cx ) * cz, {} );
        for ( int j = 0; j < cz; ++j )
            for ( int i = 0; i < cx; ++i )
                m_tufts[static_cast<size_t>( j ) * cx + i].m_centre = t.gridMin() + Vector2{ ( i + 0.5f ) * cell, ( j + 0.5f ) * cell };
        for ( const Matrix &m : m_instances[TUFT] )
        {
            const int i = std::clamp( static_cast<int>( ( m.m12 - t.gridMin().x ) / cell ), 0, cx - 1 );
            const int j = std::clamp( static_cast<int>( ( m.m14 - t.gridMin().y ) / cell ), 0, cz - 1 );
            m_tufts[static_cast<size_t>( j ) * cx + i].m_at.push_back( m );
        }
        m_instances[TUFT].clear();
        std::erase_if( m_tufts, []( const TuftCellS &c ) { return c.m_at.empty(); } );
    }
    // Reeds along the banks, water lilies on the deeper water.
    MeshBuilder lil;
    int         pads = 0;
    for ( int j = 0; j < t.nz(); j += 2 )
        for ( int i = 0; i < t.nx(); i += 2 )
        {
            const float l = t.waterSample( i, j );
            if ( l <= Terrain::NoWater ) continue;
            const float x = t.gridMin().x + i * t.cell(), z = t.gridMin().y + j * t.cell();
            const float depth = l - t.heightSample( i, j );
            const float patch = fbm( x * 0.08f + 3.0f, z * 0.08f );
            if ( depth > -0.1f && depth < 0.25f && rng.uniform() < 0.45f * smooth01( ( patch - 0.35f ) / 0.2f ) )
            {
                const float h = rng.range( 0.9f, 1.6f );
                place( REED, x + rng.range( -0.5f, 0.5f ), z + rng.range( -0.5f, 0.5f ), h, h * rng.range( 0.4f, 0.6f ), t.heightSample( i, j ) - 0.05f );
            }
            if ( depth > 0.7f && pads < 140 && i % 4 == 0 && j % 4 == 0 && patch > 0.55f && rng.uniform() < 0.5f )
            {
                for ( int k = 0; k < 1 + rng.below( 3 ); ++k, ++pads )
                {
                    const Vector3 c = { x + rng.range( -1.0f, 1.0f ), l + 0.012f, z + rng.range( -1.0f, 1.0f ) };
                    const float   r = rng.range( 0.22f, 0.45f ), notch = rng.range( 0.0f, 6.28f );
                    const Color   pad = rng.uniform() < 0.5f ? Color{ 70, 124, 52, 255 } : Color{ 92, 140, 58, 255 };
                    for ( int s = 0; s < 12; ++s )
                    {
                        const float a0 = notch + 0.35f + ( 2.0f * Pi - 0.5f ) * s / 12, a1 = notch + 0.35f + ( 2.0f * Pi - 0.5f ) * ( s + 1 ) / 12;
                        lil.triangle( c, c + Vector3{ std::cos( a1 ) * r, 0, std::sin( a1 ) * r }, c + Vector3{ std::cos( a0 ) * r, 0, std::sin( a0 ) * r }, pad );
                    }
                    if ( rng.uniform() < 0.3f )
                    {
                        const Color petal = rng.uniform() < 0.5f ? Color{ 250, 246, 240, 255 } : Color{ 244, 186, 206, 255 };
                        lil.frustum( c, 0.07f, 0.05f, 0.1f, 7, petal, petal );
                        lil.frustum( c + Vector3{ 0, 0.02f, 0 }, 0.06f, 0.025f, 0.0f, 5, { 250, 210, 70, 255 }, { 250, 210, 70, 255 } );
                    }
                }
            }
        }
    m_lilies = lil.build();
}

void Scenery::unload()
{
    if ( !m_ready ) return;
    for ( ChunkS &c : m_chunks ) UnloadMesh( c.m_mesh );
    m_chunks.clear();
    m_tufts.clear();
    for ( Mesh *m : { &m_water, &m_backdrop, &m_pole, &m_flag, &m_cup, &m_marker, &m_village, &m_lilies } )
        if ( m->vertexCount > 0 ) UnloadMesh( *m );
    for ( int k = 0; k < PROTO_COUNT; ++k )
    {
        if ( m_trees[k].vertexCount > 0 ) UnloadMesh( m_trees[k] );
        m_trees[k] = {};
        m_instances[k].clear();
    }
    if ( m_mask.id > 0 ) UnloadTexture( m_mask );
    m_mask = {};
    m_water = m_backdrop = m_pole = m_flag = m_cup = m_marker = m_village = m_lilies = {};
    m_ready = false;
}

void Scenery::draw( Renderer &r, const Camera3D &camera ) const
{
    if ( !m_ready ) return;
    const Vector3 fwd = Vector3Normalize( camera.target - camera.position );
    if ( !r.inShadowPass() )
    {
        const GreenS &g = m_terrain->hole().m_green;
        const float   sa = g.m_stripeAngle * DegToRad;
        r.setGround( m_mask, m_terrain->gridMin(), m_terrain->cell(), g.m_centre, { std::sin( sa ), std::cos( sa ) }, m_terrain->heightRange().x );
        for ( const ChunkS &c : m_chunks )
        {
            // Skip a chunk wholly behind the camera.
            const Vector3 centre = ( c.m_box.min + c.m_box.max ) * 0.5f;
            const float   radius = Vector3Length( c.m_box.max - c.m_box.min ) * 0.5f;
            if ( Vector3DotProduct( centre - camera.position, fwd ) < -radius ) continue;
            r.draw( c.m_mesh, LitModeE::GROUND );
        }
        r.draw( m_backdrop, LitModeE::TERRAIN );
        r.draw( m_village, LitModeE::PLAIN );
        r.draw( m_cup, LitModeE::PLAIN, m_cupAt );
        for ( const Matrix &m : m_markers ) r.draw( m_marker, LitModeE::PLAIN, m );
        r.draw( m_lilies, LitModeE::PLAIN );
    }
    for ( int k = 0; k < PROTO_COUNT; ++k )
    {
        if ( r.inShadowPass() && ( k == TUFT || k == REED || k == BROAD_FAR || k == CONIFER_FAR ) ) continue;
        r.drawInstanced( m_trees[k], LitModeE::FOLIAGE, m_instances[k].data(), static_cast<int>( m_instances[k].size() ) );
    }
    if ( !r.inShadowPass() )
    {
        const float   reach = m_quality >= 2 ? 75.0f : 45.0f;
        const Vector2 eye = { camera.position.x, camera.position.z };
        for ( const TuftCellS &c : m_tufts )
        {
            if ( Vector2Distance( c.m_centre, eye ) > reach + 12.0f ) continue;
            const Vector2 to = c.m_centre - eye;
            if ( Vector2Length( to ) > 24.0f && Vector2DotProduct( Vector2Normalize( to ), Vector2Normalize( { fwd.x, fwd.z } ) ) < 0.2f ) continue;
            r.drawInstanced( m_trees[TUFT], LitModeE::FOLIAGE, c.m_at.data(), static_cast<int>( c.m_at.size() ) );
        }
    }
    r.draw( m_pole, LitModeE::PLAIN, m_flagAt );
    r.draw( m_flag, LitModeE::CLOTH,
            MatrixMultiply( MatrixMultiply( MatrixTranslate( 0.012f, FlagHeight - 0.02f, 0 ), MatrixRotateY( m_flagYaw ) ), m_flagAt ) );
}

void Scenery::drawWater( Renderer &r ) const
{
    if ( m_ready && !r.inShadowPass() ) r.draw( m_water, LitModeE::WATER );
}

}   // namespace evergreen
