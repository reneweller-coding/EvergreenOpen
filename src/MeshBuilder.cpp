/**
 * @file MeshBuilder.cpp
 * @brief Triangle collection and upload.
 * @author Rene Weller
 */
#include "MeshBuilder.h"

#include <cstring>

namespace evergreen
{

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

Mesh MeshBuilder::build() const
{
    Mesh mesh = {};
    mesh.vertexCount = static_cast<int>( size() );
    mesh.triangleCount = mesh.vertexCount / 3;
    if ( mesh.vertexCount == 0 ) return mesh;
    auto copy = []( const auto &v )
    {
        using T = typename std::decay_t<decltype( v )>::value_type;
        T *p = static_cast<T *>( MemAlloc( static_cast<unsigned>( v.size() * sizeof( T ) ) ) );
        std::memcpy( p, v.data(), v.size() * sizeof( T ) );
        return p;
    };
    mesh.vertices = copy( m_pos );
    mesh.normals = copy( m_nrm );
    mesh.texcoords = copy( m_uv );
    mesh.colors = copy( m_col );
    if ( m_anyPivot ) mesh.texcoords2 = copy( m_uv2 );
    UploadMesh( &mesh, false );
    return mesh;
}

}   // namespace evergreen
