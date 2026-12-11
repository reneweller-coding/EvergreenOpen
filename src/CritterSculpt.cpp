/**
 * @file CritterSculpt.cpp
 * @brief The distance fields of the sculpt's primitives, their smooth union and paints, and the surface-nets mesher.
 * @author Rene Weller
 */
#include "CritterSculpt.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return the smooth minimum (polynomial, k the blend width) */
float smin( float a, float b, float k )
{
    if ( k <= 0.0f ) return std::min( a, b );
    const float h = std::max( k - std::fabs( a - b ), 0.0f ) / k;
    return std::min( a, b ) - h * h * k * 0.25f;
}

/** @return the smooth maximum */
float smax( float a, float b, float k )
{
    return -smin( -a, -b, k );
}

/** @return the rotation of a primitive (x, then y, then z) */
Matrix rotOf( Vector3 rot )
{
    return MatrixMultiply( MatrixMultiply( MatrixRotateX( rot.x ), MatrixRotateY( rot.y ) ), MatrixRotateZ( rot.z ) );
}

/** @return the distance from a point to an axis-aligned box (0 inside) */
float boxGap( Vector3 p, Vector3 lo, Vector3 hi )
{
    const float dx = std::max( { lo.x - p.x, 0.0f, p.x - hi.x } ), dy = std::max( { lo.y - p.y, 0.0f, p.y - hi.y } ),
                dz = std::max( { lo.z - p.z, 0.0f, p.z - hi.z } );
    return std::sqrt( dx * dx + dy * dy + dz * dz );
}

}   // namespace

// ---- Building up -----------------------------------------------------------------------------------------------

void Sculpt::ellipsoid( Vector3 c, Vector3 r, Color col, float blend, Vector3 rot )
{
    PrimS q{};
    q.m_type = 0;
    q.m_a = c;
    q.m_r = r;
    q.m_rot = rot.x != 0.0f || rot.y != 0.0f || rot.z != 0.0f;
    q.m_inv = MatrixInvert( rotOf( rot ) );
    q.m_blend = blend;
    q.m_col = col;
    const float m = std::max( { r.x, r.y, r.z } );
    q.m_lo = c - Vector3{ m, m, m };
    q.m_hi = c + Vector3{ m, m, m };
    m_prims.push_back( q );
}

void Sculpt::cone( Vector3 a, Vector3 b, float ra, float rb, Color col, float blend )
{
    PrimS q{};
    q.m_type = 1;
    q.m_a = a;
    q.m_b = b;
    q.m_r = { ra, rb, 0.0f };
    q.m_rot = false;
    q.m_inv = MatrixIdentity();
    q.m_blend = blend;
    q.m_col = col;
    const float m = std::max( ra, rb );
    q.m_lo = Vector3Min( a, b ) - Vector3{ m, m, m };
    q.m_hi = Vector3Max( a, b ) + Vector3{ m, m, m };
    m_prims.push_back( q );
}

void Sculpt::tube( Vector3 p0, Vector3 p1, Vector3 p2, float r0, float r1, float bulge, Color col, Color col2, int steps, float blend )
{
    auto at = [&]( float t ) { return p0 * ( ( 1 - t ) * ( 1 - t ) ) + p1 * ( 2 * ( 1 - t ) * t ) + p2 * ( t * t ); };
    auto rad = [&]( float t ) { return lerpf( r0, r1, t ) + bulge * std::sin( Pi * t ); };
    for ( int i = 0; i < steps; ++i )
    {
        const float t0 = static_cast<float>( i ) / steps, t1 = static_cast<float>( i + 1 ) / steps;
        // the segments melt into each other by a share of their radius: one smooth curve, no creases
        const float inner = std::max( 0.003f, 0.45f * std::min( rad( t0 ), rad( t1 ) ) );
        cone( at( t0 ), at( t1 ), rad( t0 ), rad( t1 ), mixColor( col, col2, ( t0 + t1 ) * 0.5f ), i == 0 ? blend : inner );
    }
}

void Sculpt::box( Vector3 c, Vector3 half, float round, Color col, float blend, Vector3 rot )
{
    PrimS q{};
    q.m_type = 2;
    q.m_a = c;
    q.m_r = half;
    q.m_b = { 0.0f, 0.0f, round };
    q.m_rot = rot.x != 0.0f || rot.y != 0.0f || rot.z != 0.0f;
    q.m_inv = MatrixInvert( rotOf( rot ) );
    q.m_blend = blend;
    q.m_col = col;
    const float m = Vector3Length( half );
    q.m_lo = c - Vector3{ m, m, m };
    q.m_hi = c + Vector3{ m, m, m };
    m_prims.push_back( q );
}

void Sculpt::carve( Vector3 c, Vector3 r, float blend, Vector3 rot )
{
    ellipsoid( c, r, BLANK, blend, rot );
    m_prims.back().m_type = 3;
}

void Sculpt::carveBox( Vector3 c, Vector3 half, float blend, Vector3 rot )
{
    box( c, half, 0.0f, BLANK, blend, rot );
    m_prims.back().m_type = 4;
}

void Sculpt::paint( Vector3 c, Vector3 r, Color col, float soft, Vector3 rot )
{
    PaintS p{};
    p.m_type = 0;
    p.m_c = c;
    p.m_r = r;
    p.m_inv = MatrixInvert( rotOf( rot ) );
    p.m_soft = std::max( soft, 0.01f );
    p.m_col = col;
    m_paints.push_back( p );
}

void Sculpt::paintBelow( float y, float soft, Color col, float zMin, float zMax )
{
    PaintS p{};
    p.m_type = 1;
    p.m_c = { 0.0f, y, 0.0f };
    p.m_soft = std::max( soft, 1e-4f );
    p.m_col = col;
    p.m_zMin = zMin;
    p.m_zMax = zMax;
    m_paints.push_back( p );
}

// ---- The field -------------------------------------------------------------------------------------------------

float Sculpt::primDist( const PrimS &q, Vector3 p )
{
    switch ( q.m_type )
    {
    case 0:
    case 3:
    {
        Vector3 l = p - q.m_a;
        if ( q.m_rot ) l = Vector3Transform( l, q.m_inv );
        const Vector3 r = q.m_r;
        const float   k0 = std::sqrt( ( l.x / r.x ) * ( l.x / r.x ) + ( l.y / r.y ) * ( l.y / r.y ) + ( l.z / r.z ) * ( l.z / r.z ) );
        const float   k1 = std::sqrt( ( l.x / ( r.x * r.x ) ) * ( l.x / ( r.x * r.x ) ) + ( l.y / ( r.y * r.y ) ) * ( l.y / ( r.y * r.y ) ) +
                                      ( l.z / ( r.z * r.z ) ) * ( l.z / ( r.z * r.z ) ) );
        if ( k1 < 1e-9f ) return -std::min( { r.x, r.y, r.z } );
        return k0 * ( k0 - 1.0f ) / k1;
    }
    case 1:
    {
        // The round cone (after Inigo Quilez).
        const Vector3 ba = q.m_b - q.m_a, pa = p - q.m_a;
        const float   r1 = q.m_r.x, r2 = q.m_r.y;
        const float   l2 = Vector3DotProduct( ba, ba );
        if ( l2 < 1e-12f ) return Vector3Length( pa ) - std::max( r1, r2 );
        const float   rr = r1 - r2, a2 = l2 - rr * rr, il2 = 1.0f / l2;
        const float   y = Vector3DotProduct( pa, ba ), z = y - l2;
        const Vector3 xv = pa * l2 - ba * y;
        const float   x2 = Vector3DotProduct( xv, xv ), y2 = y * y * l2, z2 = z * z * l2;
        const float   k = ( rr > 0.0f ? 1.0f : rr < 0.0f ? -1.0f : 0.0f ) * rr * rr * x2;
        if ( ( z > 0.0f ? 1.0f : -1.0f ) * a2 * z2 > k ) return std::sqrt( x2 + z2 ) * il2 - r2;
        if ( ( y > 0.0f ? 1.0f : -1.0f ) * a2 * y2 < k ) return std::sqrt( x2 + y2 ) * il2 - r1;
        return ( std::sqrt( std::max( x2 * a2 * il2, 0.0f ) ) + y * rr ) * il2 - r1;
    }
    case 2:
    case 4:
    {
        Vector3 l = p - q.m_a;
        if ( q.m_rot ) l = Vector3Transform( l, q.m_inv );
        const float   rd = q.m_b.z;
        const Vector3 d = { std::fabs( l.x ) - q.m_r.x + rd, std::fabs( l.y ) - q.m_r.y + rd, std::fabs( l.z ) - q.m_r.z + rd };
        const Vector3 o = { std::max( d.x, 0.0f ), std::max( d.y, 0.0f ), std::max( d.z, 0.0f ) };
        return Vector3Length( o ) + std::min( std::max( d.x, std::max( d.y, d.z ) ), 0.0f ) - rd;
    }
    default: return 1e9f;
    }
}

float Sculpt::field( Vector3 p, Color *col ) const
{
    float d = 1e9f;
    // colour weights: the nearer primitives win, softly
    float   wsum = 0.0f;
    Vector3 csum = {};
    float   dist[64];
    int     n = 0;
    for ( const PrimS &q : m_prims )
    {
        const float gap = boxGap( p, q.m_lo, q.m_hi );
        float       di;
        if ( q.m_type < 3 && gap > d + q.m_blend + 1e-4f && !col ) di = gap;   // too far to matter
        else di = primDist( q, p );
        if ( n < 64 ) dist[n++] = di;
        if ( ( q.m_type == 3 || q.m_type == 4 ) ) d = smax( d, -di, q.m_blend );
        else d = smin( d, di, q.m_blend );
    }
    if ( col )
    {
        for ( int i = 0; i < n; ++i )
        {
            const PrimS &q = m_prims[static_cast<size_t>( i )];
            if ( ( q.m_type == 3 || q.m_type == 4 ) ) continue;
            const float s = std::max( q.m_blend, 0.0015f ) * 0.45f;
            const float w = std::exp( -std::max( dist[i] - d, 0.0f ) / s );
            wsum += w;
            csum = csum + Vector3{ static_cast<float>( q.m_col.r ), static_cast<float>( q.m_col.g ), static_cast<float>( q.m_col.b ) } * w;
        }
        Vector3 c = wsum > 0.0f ? csum / wsum : Vector3{ 200, 200, 200 };
        for ( const PaintS &pt : m_paints )
        {
            float t = 0.0f;
            if ( pt.m_type == 0 )
            {
                const Vector3 l = Vector3Transform( p - pt.m_c, pt.m_inv );
                const float   e = std::sqrt( ( l.x / pt.m_r.x ) * ( l.x / pt.m_r.x ) + ( l.y / pt.m_r.y ) * ( l.y / pt.m_r.y ) + ( l.z / pt.m_r.z ) * ( l.z / pt.m_r.z ) );
                t = 1.0f - smooth01( ( e - ( 1.0f - pt.m_soft ) ) / ( 2.0f * pt.m_soft ) );
            }
            else
            {
                t = 1.0f - smooth01( ( p.y - pt.m_c.y + pt.m_soft ) / ( 2.0f * pt.m_soft ) );
                if ( p.z < pt.m_zMin || p.z > pt.m_zMax ) t = 0.0f;
            }
            const Vector3 pc = { static_cast<float>( pt.m_col.r ), static_cast<float>( pt.m_col.g ), static_cast<float>( pt.m_col.b ) };
            const float   a = t * pt.m_col.a / 255.0f;
            c = c + ( pc - c ) * a;
        }
        *col = { static_cast<unsigned char>( clampf( c.x, 0, 255 ) ), static_cast<unsigned char>( clampf( c.y, 0, 255 ) ),
                 static_cast<unsigned char>( clampf( c.z, 0, 255 ) ), 255 };
    }
    return d;
}

// ---- Surface nets ------------------------------------------------------------------------------------------------

void Sculpt::build( MeshBuilder &mb, int cells, Vector3 at, float yaw ) const
{
    if ( m_prims.empty() ) return;
    Vector3 lo = { 1e9f, 1e9f, 1e9f }, hi = { -1e9f, -1e9f, -1e9f };
    float   thin = 1e9f;
    for ( const PrimS &q : m_prims )
    {
        if ( ( q.m_type == 3 || q.m_type == 4 ) ) continue;
        lo = Vector3Min( lo, q.m_lo - Vector3{ q.m_blend, q.m_blend, q.m_blend } * 0.5f );
        hi = Vector3Max( hi, q.m_hi + Vector3{ q.m_blend, q.m_blend, q.m_blend } * 0.5f );
        const float t = q.m_type == 1 ? std::min( q.m_r.x, q.m_r.y ) : q.m_type == 2 ? std::min( { q.m_r.x, q.m_r.y, q.m_r.z } ) : std::min( { q.m_r.x, q.m_r.y, q.m_r.z } );
        thin = std::min( thin, t );
    }
    const Vector3 size = hi - lo;
    const float   longest = std::max( { size.x, size.y, size.z } );
    float         h = longest / static_cast<float>( std::max( cells, 6 ) );
    h = std::min( h, std::max( thin * 0.75f, longest / ( static_cast<float>( std::max( cells, 6 ) ) * 1.5f ) ) );   // thin things get finer cells (within reason)
    lo = lo - Vector3{ h * 1.5f, h * 1.5f, h * 1.5f };
    hi = hi + Vector3{ h * 1.5f, h * 1.5f, h * 1.5f };
    const int nx = std::min( 96, static_cast<int>( std::ceil( ( hi.x - lo.x ) / h ) ) + 1 );
    const int ny = std::min( 96, static_cast<int>( std::ceil( ( hi.y - lo.y ) / h ) ) + 1 );
    const int nz = std::min( 96, static_cast<int>( std::ceil( ( hi.z - lo.z ) / h ) ) + 1 );
    auto      idx = [&]( int i, int j, int k ) { return ( static_cast<size_t>( k ) * ny + j ) * nx + i; };
    auto      gp = [&]( int i, int j, int k ) { return Vector3{ lo.x + i * h, lo.y + j * h, lo.z + k * h }; };
    std::vector<float> v( static_cast<size_t>( nx ) * ny * nz );
    for ( int k = 0; k < nz; ++k )
        for ( int j = 0; j < ny; ++j )
            for ( int i = 0; i < nx; ++i ) v[idx( i, j, k )] = field( gp( i, j, k ) );

    // One vertex per cell the surface passes through.
    const int           cx = nx - 1, cy = ny - 1, cz = nz - 1;
    std::vector<int>    cellV( static_cast<size_t>( cx ) * cy * cz, -1 );
    std::vector<Vector3> pos, nrm;
    std::vector<Color>   col;
    auto                 cidx = [&]( int i, int j, int k ) { return ( static_cast<size_t>( k ) * cy + j ) * cx + i; };
    auto grad = [&]( Vector3 p )
    {
        const float e = h * 0.3f;
        const Vector3 g = { field( { p.x + e, p.y, p.z } ) - field( { p.x - e, p.y, p.z } ), field( { p.x, p.y + e, p.z } ) - field( { p.x, p.y - e, p.z } ),
                            field( { p.x, p.y, p.z + e } ) - field( { p.x, p.y, p.z - e } ) };
        return g;
    };
    static const int E[12][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
    for ( int k = 0; k < cz; ++k )
        for ( int j = 0; j < cy; ++j )
            for ( int i = 0; i < cx; ++i )
            {
                float c[8];
                int   inside = 0;
                for ( int q = 0; q < 8; ++q )
                {
                    c[q] = v[idx( i + ( q & 1 ), j + ( ( q >> 1 ) & 1 ), k + ( ( q >> 2 ) & 1 ) )];
                    inside += c[q] < 0.0f ? 1 : 0;
                }
                if ( inside == 0 || inside == 8 ) continue;
                Vector3 sum = {};
                int     cnt = 0;
                for ( const auto &e : E )
                {
                    const float a = c[e[0]], b = c[e[1]];
                    if ( ( a < 0.0f ) == ( b < 0.0f ) ) continue;
                    const float t = a / ( a - b );
                    const Vector3 pa = { static_cast<float>( e[0] & 1 ), static_cast<float>( ( e[0] >> 1 ) & 1 ), static_cast<float>( ( e[0] >> 2 ) & 1 ) };
                    const Vector3 pb = { static_cast<float>( e[1] & 1 ), static_cast<float>( ( e[1] >> 1 ) & 1 ), static_cast<float>( ( e[1] >> 2 ) & 1 ) };
                    sum = sum + Vector3Lerp( pa, pb, t );
                    ++cnt;
                }
                Vector3 p = gp( i, j, k ) + ( sum / static_cast<float>( cnt ) ) * h;
                // one step onto the surface, kept inside its cell's neighbourhood
                const Vector3 g = grad( p );
                const float   gl = Vector3DotProduct( g, g );
                if ( gl > 1e-14f )
                {
                    const float   f = field( p );
                    Vector3       step = g * ( -f * ( 2.0f * h * 0.3f ) / gl );
                    const float   sl = Vector3Length( step );
                    if ( sl > h * 0.5f ) step = step * ( h * 0.5f / sl );
                    p = p + step;
                }
                Vector3 n = grad( p );
                n = Vector3Length( n ) > 1e-9f ? Vector3Normalize( n ) : Vector3{ 0, 1, 0 };
                Color cc;
                field( p, &cc );
                cellV[cidx( i, j, k )] = static_cast<int>( pos.size() );
                pos.push_back( p );
                nrm.push_back( n );
                col.push_back( cc );
            }

    auto emit = [&]( int a, int b, int c, int d, Vector3 out )
    {
        if ( a < 0 || b < 0 || c < 0 || d < 0 ) return;
        // the quad's winding faces out
        const Vector3 cr = Vector3CrossProduct( pos[b] - pos[a], pos[c] - pos[a] );
        if ( Vector3DotProduct( cr, out ) < 0.0f ) std::swap( b, d );
        const float cs = std::cos( yaw ), sn = std::sin( yaw );
        auto        turn = [&]( Vector3 v ) { return Vector3{ v.x * cs + v.z * sn, v.y, -v.x * sn + v.z * cs }; };
        for ( int t : { a, b, c, a, c, d } ) mb.vertex( turn( pos[static_cast<size_t>( t )] ) + at, turn( nrm[static_cast<size_t>( t )] ), col[static_cast<size_t>( t )] );
    };
    for ( int k = 0; k < nz; ++k )
        for ( int j = 0; j < ny; ++j )
            for ( int i = 0; i < nx; ++i )
            {
                const float a = v[idx( i, j, k )];
                if ( i < cx && j >= 1 && j < cy && k >= 1 && k < cz )
                {
                    const float b = v[idx( i + 1, j, k )];
                    if ( ( a < 0.0f ) != ( b < 0.0f ) )
                        emit( cellV[cidx( i, j - 1, k - 1 )], cellV[cidx( i, j, k - 1 )], cellV[cidx( i, j, k )], cellV[cidx( i, j - 1, k )], { a < 0.0f ? 1.0f : -1.0f, 0, 0 } );
                }
                if ( j + 1 < ny && i >= 1 && k >= 1 && i < cx && k < cz && j < cy )
                {
                    const float b = v[idx( i, j + 1, k )];
                    if ( ( a < 0.0f ) != ( b < 0.0f ) )
                        emit( cellV[cidx( i - 1, j, k - 1 )], cellV[cidx( i, j, k - 1 )], cellV[cidx( i, j, k )], cellV[cidx( i - 1, j, k )], { 0, a < 0.0f ? 1.0f : -1.0f, 0 } );
                }
                if ( k + 1 < nz && i >= 1 && j >= 1 && i < cx && j < cy && k < cz )
                {
                    const float b = v[idx( i, j, k + 1 )];
                    if ( ( a < 0.0f ) != ( b < 0.0f ) )
                        emit( cellV[cidx( i - 1, j - 1, k )], cellV[cidx( i, j - 1, k )], cellV[cidx( i, j, k )], cellV[cidx( i - 1, j, k )], { 0, 0, a < 0.0f ? 1.0f : -1.0f } );
                }
            }
}

Mesh makeShadowDisc()
{
    MeshBuilder   mb;
    const Vector3 a = { -1, 0, -1 }, b = { 1, 0, -1 }, c = { 1, 0, 1 }, d = { -1, 0, 1 }, up = { 0, 1, 0 };
    const Color   w = WHITE;
    mb.vertex( a, up, w, { 0, 0 } ), mb.vertex( c, up, w, { 1, 1 } ), mb.vertex( b, up, w, { 1, 0 } );
    mb.vertex( a, up, w, { 0, 0 } ), mb.vertex( d, up, w, { 0, 1 } ), mb.vertex( c, up, w, { 1, 1 } );
    return mb.build();
}

}   // namespace evergreen
