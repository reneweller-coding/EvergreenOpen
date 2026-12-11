/**
 * @file Wind.cpp
 * @brief Gusts.
 * @author Rene Weller
 */
#include "Wind.h"

#include "Rng.h"
#include "Weather.h"

namespace evergreen
{

void Wind::reset( const HoleWindS &spec, unsigned seed )
{
    // The weather (Weather.h): a breezy round blows a little harder and in stronger gusts (1 and 1 otherwise).
    const ConditionsS &c = activeConditions();
    const float        a = spec.m_direction * DegToRad;
    m_mean = Vector3{ std::sin( a ), 0.0f, std::cos( a ) } * ( spec.m_speed * c.m_wind );
    m_gusts = clampf( spec.m_gusts * c.m_gusts + ( c.m_gusts > 1.0f ? 0.15f : 0.0f ), 0.0f, 1.0f );
    Rng rng( seed * 2654435761u + 5u );
    for ( float &p : m_phase ) p = rng.range( 0.0f, 2.0f * Pi );
}

Vector3 Wind::at( float time, float height ) const
{
    const float speed = Vector3Length( m_mean );
    if ( speed < 1e-4f ) return { 0, 0, 0 };
    // Gusts: three slow waves on the speed, one on the direction (a few degrees).
    const float swell = 0.32f * std::sin( 0.53f * time + m_phase[0] ) + 0.22f * std::sin( 1.37f * time + m_phase[1] ) +
                        0.12f * std::sin( 3.1f * time + m_phase[2] );
    const float turn = m_gusts * 10.0f * DegToRad * std::sin( 0.29f * time + m_phase[3] );
    const float c = std::cos( turn ), s = std::sin( turn );
    const Vector3 dir = { ( m_mean.x * c + m_mean.z * s ) / speed, 0.0f, ( -m_mean.x * s + m_mean.z * c ) / speed };
    // Near the ground the air is slower (the trees and the grass hold it back).
    const float profile = 0.55f + 0.45f * smooth01( height / 25.0f );
    return dir * ( speed * std::max( 0.0f, 1.0f + m_gusts * swell ) * profile );
}

}   // namespace evergreen
