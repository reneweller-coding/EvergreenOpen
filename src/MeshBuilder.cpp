/**
 * @file MeshBuilder.cpp
 * @brief Triangle collection and upload.
 * @author Rene Weller
 */
#include "MeshBuilder.h"

#include "Platform.h"

#include <cstring>
#include <type_traits>
#include <vector>

namespace evergreen
{

namespace
{
thread_local bool g_deferUploads = false;   ///< MeshBuilder::deferUploads() of this thread
}

void MeshBuilder::deferUploads( bool on )
{
    g_deferUploads = on;
}

void uploadPending( Mesh &mesh )
{
    if ( mesh.vertexCount > 0 && mesh.vaoId == 0 && mesh.vboId == nullptr ) UploadMesh( &mesh, false );
}

void MeshBuilder::vertex( Vector3 p, Vector3 n, Color color, Vector2 uv )
{
    m_pos.insert( m_pos.end(), { p.x, p.y, p.z } );
    m_nrm.insert( m_nrm.end(), { n.x, n.y, n.z } );
    m_uv.insert( m_uv.end(), { uv.x, uv.y } );
    m_col.insert( m_col.end(), { color.r, color.g, color.b, color.a } );
    if ( m_hasPivot )
    {
        m_uv2.insert( m_uv2.end(), { p.x - m_pivot.x, p.y - m_pivot.y } );
        m_anyPivot = true;
    }
    else
        m_uv2.insert( m_uv2.end(), { 0.0f, 0.0f } );
}

void MeshBuilder::vertex2( Vector3 p, Vector3 n, Color color, Vector2 uv, Vector2 uv2 )
{
    m_pos.insert( m_pos.end(), { p.x, p.y, p.z } );
    m_nrm.insert( m_nrm.end(), { n.x, n.y, n.z } );
    m_uv.insert( m_uv.end(), { uv.x, uv.y } );
    m_col.insert( m_col.end(), { color.r, color.g, color.b, color.a } );
    m_uv2.insert( m_uv2.end(), { uv2.x, uv2.y } );
    m_anyPivot = true;
}

void MeshBuilder::triangle( Vector3 a, Vector3 b, Vector3 c, Color color, Vector2 uv )
{
    Vector3     n = Vector3CrossProduct( b - a, c - a );
    const float len = Vector3Length( n );
    n = len > 1e-9f ? n * ( 1.0f / len ) : Vector3{ 0.0f, 1.0f, 0.0f };
    vertex( a, n, color, uv );
    vertex( b, n, color, uv );
    vertex( c, n, color, uv );
}

void MeshBuilder::quad( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color, Vector2 uv )
{
    triangle( a, b, c, color, uv );
    triangle( a, c, d, color, uv );
}

void MeshBuilder::box( Vector3 c, Vector3 x, Vector3 y, Vector3 z, Color color, Vector2 uv )
{
    auto p = [&]( float sx, float sy, float sz ) { return c + x * sx + y * sy + z * sz; };
    // Six faces, each counter-clockwise seen from outside (for a right-handed x, y, z).
    quad( p( 1, -1, -1 ), p( 1, 1, -1 ), p( 1, 1, 1 ), p( 1, -1, 1 ), color, uv );
    quad( p( -1, -1, 1 ), p( -1, 1, 1 ), p( -1, 1, -1 ), p( -1, -1, -1 ), color, uv );
    quad( p( -1, 1, -1 ), p( -1, 1, 1 ), p( 1, 1, 1 ), p( 1, 1, -1 ), color, uv );
    quad( p( -1, -1, 1 ), p( -1, -1, -1 ), p( 1, -1, -1 ), p( 1, -1, 1 ), color, uv );
    quad( p( -1, -1, 1 ), p( 1, -1, 1 ), p( 1, 1, 1 ), p( -1, 1, 1 ), color, uv );
    quad( p( 1, -1, -1 ), p( -1, -1, -1 ), p( -1, 1, -1 ), p( 1, 1, -1 ), color, uv );
}

void MeshBuilder::cube( Vector3 centre, Vector3 size, Color color )
{
    box( centre, { size.x * 0.5f, 0, 0 }, { 0, size.y * 0.5f, 0 }, { 0, 0, size.z * 0.5f }, color );
}

void MeshBuilder::frustum( Vector3 base, float height, float r0, float r1, int sides, Color color, Color colorTop,
                           bool capped )
{
    const Vector3 top = base + Vector3{ 0.0f, height, 0.0f };
    const float   slope = ( r0 - r1 ) / std::max( height, 1e-4f );
    for ( int i = 0; i < sides; ++i )
    {
        const float   a0 = 2.0f * Pi * i / sides, a1 = 2.0f * Pi * ( i + 1 ) / sides;
        const Vector3 d0 = { std::cos( a0 ), 0.0f, std::sin( a0 ) };
        const Vector3 d1 = { std::cos( a1 ), 0.0f, std::sin( a1 ) };
        const Vector3 n0 = Vector3Normalize( Vector3{ d0.x, slope, d0.z } );
        const Vector3 n1 = Vector3Normalize( Vector3{ d1.x, slope, d1.z } );
        const Vector3 b0 = base + d0 * r0, b1 = base + d1 * r0;
        const Vector3 t0 = top + d0 * r1, t1 = top + d1 * r1;
        vertex( b0, n0, color );
        vertex( t1, n1, colorTop );
        vertex( b1, n1, color );
        if ( r1 > 1e-4f )
        {
            vertex( b0, n0, color );
            vertex( t0, n0, colorTop );
            vertex( t1, n1, colorTop );
            if ( capped ) triangle( top, t1, t0, colorTop );
        }
    }
}

void MeshBuilder::tube( Vector3 a, Vector3 b, float radius, int sides, Color color )
{
    const Vector3 axis = Vector3Normalize( b - a );
    const Vector3 helper = std::fabs( axis.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 1, 0, 0 };
    const Vector3 u = Vector3Normalize( Vector3CrossProduct( axis, helper ) );
    const Vector3 v = Vector3CrossProduct( axis, u );
    for ( int i = 0; i < sides; ++i )
    {
        const float   a0 = 2.0f * Pi * i / sides, a1 = 2.0f * Pi * ( i + 1 ) / sides;
        const Vector3 n0 = u * std::cos( a0 ) + v * std::sin( a0 );
        const Vector3 n1 = u * std::cos( a1 ) + v * std::sin( a1 );
        vertex( a + n0 * radius, n0, color );
        vertex( a + n1 * radius, n1, color );
        vertex( b + n1 * radius, n1, color );
        vertex( a + n0 * radius, n0, color );
        vertex( b + n1 * radius, n1, color );
        vertex( b + n0 * radius, n0, color );
    }
}

void MeshBuilder::append( const MeshBuilder &o, const Matrix &at )
{
    const size_t n = o.size();
    const bool   pivot = m_anyPivot || o.m_anyPivot;   // vertex2() below would claim one
    m_pos.reserve( m_pos.size() + n * 3 ), m_nrm.reserve( m_nrm.size() + n * 3 );
    for ( size_t i = 0; i < n; ++i )
    {
        const Vector3 p = Vector3Transform( { o.m_pos[i * 3], o.m_pos[i * 3 + 1], o.m_pos[i * 3 + 2] }, at );
        const Vector3 q = { o.m_nrm[i * 3], o.m_nrm[i * 3 + 1], o.m_nrm[i * 3 + 2] };
        const Vector3 m = Vector3Normalize( { at.m0 * q.x + at.m4 * q.y + at.m8 * q.z, at.m1 * q.x + at.m5 * q.y + at.m9 * q.z, at.m2 * q.x + at.m6 * q.y + at.m10 * q.z } );
        vertex2( p, m, { o.m_col[i * 4], o.m_col[i * 4 + 1], o.m_col[i * 4 + 2], o.m_col[i * 4 + 3] }, { o.m_uv[i * 2], o.m_uv[i * 2 + 1] },
                 { o.m_uv2[i * 2], o.m_uv2[i * 2 + 1] } );
    }
    m_anyPivot = pivot;
}

Mesh MeshBuilder::build() const
{
    Mesh mesh = {};
    const size_t n = size();
    mesh.vertexCount = static_cast<int>( n );
    mesh.triangleCount = mesh.vertexCount / 3;
    if ( mesh.vertexCount == 0 ) return mesh;
    // Smooth shapes (blobs, sculpts) repeat each corner in up to six triangles: the vertices are merged where every
    // attribute is the same and drawn through an index list, so the GPU runs the vertex stage about once a corner
    // instead of once a triangle's corner (16-bit indices: only meshes that end up below 65536 vertices).
    std::vector<unsigned short> idx;
    std::vector<unsigned>       keep;   // the kept vertices' old numbers
    // EVERGREEN_NOIDX=1 (Android: `adb shell setprop debug.ev.noidx 1`) draws plain triangle lists as 0.4 did: a test lever for the
    // Android emulator's host crash (docs/PLATFORMS.md: with the merge off it lived 7 minutes, with it about one).
    static const bool merge = debugSwitch( "noidx" ).empty();
    if ( n <= 600000 && n % 3 == 0 && merge )
    {
        size_t cap = 1;
        while ( cap < n * 2 ) cap <<= 1;
        std::vector<int> table( cap, -1 );   // open addressing: the new number of a vertex
        auto             same = [&]( size_t a, size_t b )
        {
            return std::memcmp( &m_pos[a * 3], &m_pos[b * 3], 12 ) == 0 && std::memcmp( &m_nrm[a * 3], &m_nrm[b * 3], 12 ) == 0 &&
                   std::memcmp( &m_uv[a * 2], &m_uv[b * 2], 8 ) == 0 && std::memcmp( &m_uv2[a * 2], &m_uv2[b * 2], 8 ) == 0 &&
                   std::memcmp( &m_col[a * 4], &m_col[b * 4], 4 ) == 0;
        };
        auto hash = [&]( size_t a )
        {
            unsigned long long h = 1469598103934665603ull;
            auto               mix = [&]( const void *p, size_t bytes )
            {
                const unsigned char *c = static_cast<const unsigned char *>( p );
                for ( size_t i = 0; i < bytes; ++i ) h = ( h ^ c[i] ) * 1099511628211ull;
            };
            mix( &m_pos[a * 3], 12 ), mix( &m_nrm[a * 3], 12 ), mix( &m_col[a * 4], 4 ), mix( &m_uv[a * 2], 8 );
            return static_cast<size_t>( h ^ ( h >> 29 ) );
        };
        idx.reserve( n );
        bool ok = true;
        for ( size_t v = 0; v < n && ok; ++v )
        {
            size_t slot = hash( v ) & ( cap - 1 );
            while ( table[slot] >= 0 && !same( keep[static_cast<size_t>( table[slot] )], v ) ) slot = ( slot + 1 ) & ( cap - 1 );
            if ( table[slot] < 0 )
            {
                if ( keep.size() >= 65535 )
                {
                    ok = false;
                    break;
                }
                table[slot] = static_cast<int>( keep.size() );
                keep.push_back( static_cast<unsigned>( v ) );
            }
            idx.push_back( static_cast<unsigned short>( table[slot] ) );
        }
        if ( !ok || keep.size() * 10 > n * 9 ) idx.clear(), keep.clear();   // too many vertices, or hardly any shared
    }
    auto copy = [&]( const auto &v, size_t per )
    {
        using T = typename std::decay_t<decltype( v )>::value_type;
        const size_t count = keep.empty() ? n : keep.size();
        T           *p = static_cast<T *>( MemAlloc( static_cast<unsigned>( count * per * sizeof( T ) ) ) );
        if ( keep.empty() )
            std::memcpy( p, v.data(), n * per * sizeof( T ) );
        else
            for ( size_t i = 0; i < keep.size(); ++i ) std::memcpy( p + i * per, v.data() + keep[i] * per, per * sizeof( T ) );
        return p;
    };
    mesh.vertices = copy( m_pos, 3 );
    mesh.normals = copy( m_nrm, 3 );
    mesh.texcoords = copy( m_uv, 2 );
    mesh.colors = copy( m_col, 4 );
    if ( m_anyPivot ) mesh.texcoords2 = copy( m_uv2, 2 );
    if ( !keep.empty() )
    {
        mesh.vertexCount = static_cast<int>( keep.size() );
        mesh.triangleCount = static_cast<int>( idx.size() / 3 );
        mesh.indices = static_cast<unsigned short *>( MemAlloc( static_cast<unsigned>( idx.size() * sizeof( unsigned short ) ) ) );
        std::memcpy( mesh.indices, idx.data(), idx.size() * sizeof( unsigned short ) );
    }
    if ( !g_deferUploads ) UploadMesh( &mesh, false );
    return mesh;
}

}   // namespace evergreen
