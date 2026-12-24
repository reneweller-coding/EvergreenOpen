/**
 * @file GroundSpots.cpp
 * @brief Where a feast's things may stand (GroundSpots.h).
 * @author Rene Weller
 */
#include "GroundSpots.h"

#include "Night.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

GroundSpots::GroundSpots( const Terrain &t ) : m_t( t ), m_lanterns( nightLanternSpots( t ) ) {}

bool GroundSpots::fits( float x, float z, float r ) const
{
    for ( int k = 0; k < 5; ++k )
    {
        const float    px = x + ( k == 1 ? r : k == 2 ? -r : 0.0f ), pz = z + ( k == 3 ? r : k == 4 ? -r : 0.0f );
        const SurfaceE s = m_t.surfaceAt( px, pz );
        if ( s != SurfaceE::ROUGH && s != SurfaceE::SEMIROUGH && s != SurfaceE::FOREST ) return false;
        if ( m_t.waterLevelAt( px, pz ) != Terrain::NoWater ) return false;
    }
    if ( m_t.fairwayEdgeAt( x, z ) < 0.8f + r ) return false;
    std::vector<int> near;
    m_t.treesNear( x, z, r + 1.0f, near );
    for ( int i : near )
    {
        const TreeS &tr = m_t.trees()[static_cast<size_t>( i )];
        if ( std::hypot( tr.m_pos.x - x, tr.m_pos.z - z ) < tr.m_trunk + r + 0.15f ) return false;
    }
    return true;
}

float GroundSpots::offLine( float x, float z ) const
{
    const Vector3 tee = m_t.tee(), pin = m_t.pin();
    const Vector2 d = { pin.x - tee.x, pin.z - tee.z }, v = { x - tee.x, z - tee.z };
    const float   k = clampf( Vector2DotProduct( v, d ) / std::max( Vector2DotProduct( d, d ), 1.0f ), 0.0f, 1.0f );
    return Vector2Distance( v, d * k );
}

bool GroundSpots::clear( float x, float z, float r, float off ) const
{
    for ( const Vector3 &l : m_lanterns )
        if ( std::hypot( l.x - x, l.z - z ) < r + 0.7f ) return false;
    return offLine( x, z ) > off && fits( x, z, r );
}

}   // namespace evergreen
