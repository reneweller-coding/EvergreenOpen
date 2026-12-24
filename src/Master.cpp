/**
 * @file Master.cpp
 * @brief The master holes' ways: which hole, the lines, the gate.
 * @author Rene Weller
 */
#include "Master.h"

#include "MathUtil.h"

namespace evergreen
{

int masterHoleOf( int c )
{
    if ( c < 0 || c >= courseCount() ) return -1;
    const std::vector<HoleSpecS> &h = course( c ).m_holes;
    for ( size_t i = 0; i < h.size(); ++i )
        if ( h[i].m_master.m_on ) return static_cast<int>( i );
    return -1;
}

std::vector<Vector2> masterLine( const HoleSpecS &h, bool bold )
{
    std::vector<Vector2> v;
    if ( !h.m_master.m_on || h.m_tees.empty() ) return v;
    v.push_back( h.m_tees[0].m_pos );
    for ( const Vector2 &s : bold ? h.m_master.m_bold : h.m_master.m_safe ) v.push_back( s );
    if ( Vector2Distance( v.back(), h.m_green.m_centre ) > 1.0f ) v.push_back( h.m_green.m_centre );
    return v;
}

RouteS masterRoute( const HoleSpecS &h, bool bold )
{
    return { bold ? h.m_master.m_bold : h.m_master.m_safe, bold };
}

bool masterGateCrossed( const HoleSpecS &h, Vector2 a, Vector2 b )
{
    if ( !h.m_master.m_on ) return false;
    const Vector2 g = h.m_master.m_gateB - h.m_master.m_gateA, d = b - a, o = h.m_master.m_gateA - a;
    const float   det = d.x * g.y - d.y * g.x;
    if ( std::fabs( det ) < 1e-6f ) return false;
    const float t = ( o.x * g.y - o.y * g.x ) / det, u = ( o.x * d.y - o.y * d.x ) / det;
    if ( t < 0.0f || t > 1.0f || u < 0.0f || u > 1.0f ) return false;
    // Towards the green: the far end lies nearer to it.
    return Vector2DistanceSqr( b, h.m_green.m_centre ) < Vector2DistanceSqr( a, h.m_green.m_centre );
}

bool masterFromAfar( const HoleSpecS &h, Vector2 from )
{
    const MasterS &m = h.m_master;
    if ( !m.m_on || m.m_safe.empty() ) return false;
    const Vector2 pin = h.m_green.m_centre;
    return Vector2Distance( from, pin ) > Vector2Distance( m.m_safe.back(), pin ) + 25.0f;
}

}   // namespace evergreen
