/**
 * @file MathUtil.h
 * @brief Small numeric helpers shared by the physics, the world and the drawing.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>
#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

constexpr float Pi = 3.14159265358979f;   ///< pi
constexpr float DegToRad = Pi / 180.0f;   ///< degrees to radians
constexpr float RadToDeg = 180.0f / Pi;   ///< radians to degrees

/**
 * @brief Clamps a value.
 * @param[in] v   the value
 * @param[in] lo  lower bound
 * @param[in] hi  upper bound
 * @return v within [lo, hi]
 */
inline float clampf( float v, float lo, float hi )
{
    return std::min( std::max( v, lo ), hi );
}

/**
 * @brief Linear interpolation.
 * @param[in] a  value at t = 0
 * @param[in] b  value at t = 1
 * @param[in] t  parameter
 * @return a + (b - a) t
 */
inline float lerpf( float a, float b, float t )
{
    return a + ( b - a ) * t;
}

/**
 * @brief Smoothstep of a parameter clamped to [0, 1].
 * @param[in] t  parameter
 * @return 0..1 with zero slope at both ends
 */
inline float smooth01( float t )
{
    t = clampf( t, 0.0f, 1.0f );
    return t * t * ( 3.0f - 2.0f * t );
}

/**
 * @brief Frame-rate independent approach of a value towards a target (exponential smoothing).
 * @param[in] current  the value now
 * @param[in] target   where it heads
 * @param[in] rate     1/s; larger is quicker
 * @param[in] dt       seconds
 * @return the new value
 */
inline float approach( float current, float target, float rate, float dt )
{
    return current + ( target - current ) * ( 1.0f - std::exp( -rate * dt ) );
}

/**
 * @brief Vector form of approach().
 * @param[in] current  the value now
 * @param[in] target   where it heads
 * @param[in] rate     1/s
 * @param[in] dt       seconds
 * @return the new value
 */
inline Vector3 approach3( Vector3 current, Vector3 target, float rate, float dt )
{
    const float k = 1.0f - std::exp( -rate * dt );
    return current + ( target - current ) * k;
}

/**
 * @brief A colour with its channels scaled.
 * @param[in] c  the colour
 * @param[in] f  factor for r, g and b
 * @return the scaled colour (alpha kept)
 */
inline Color scaleColor( Color c, float f )
{
    auto ch = []( unsigned char v, float k ) { return static_cast<unsigned char>( clampf( v * k, 0.0f, 255.0f ) ); };
    return Color{ ch( c.r, f ), ch( c.g, f ), ch( c.b, f ), c.a };
}

/**
 * @brief Mixes two colours.
 * @param[in] a  colour at t = 0
 * @param[in] b  colour at t = 1
 * @param[in] t  parameter
 * @return the mix
 */
inline Color mixColor( Color a, Color b, float t )
{
    auto ch = [t]( unsigned char x, unsigned char y )
    { return static_cast<unsigned char>( clampf( lerpf( x, y, t ), 0.0f, 255.0f ) ); };
    return Color{ ch( a.r, b.r ), ch( a.g, b.g ), ch( a.b, b.b ), ch( a.a, b.a ) };
}

/**
 * @brief Lattice hash noise in [0, 1] (smoothly interpolated value noise).
 * @param[in] x  coordinate
 * @param[in] y  coordinate
 * @return noise value
 */
inline float valueNoise( float x, float y )
{
    auto hash = []( int ix, int iy )
    {
        unsigned h = static_cast<unsigned>( ix ) * 374761393u + static_cast<unsigned>( iy ) * 668265263u;
        h = ( h ^ ( h >> 13 ) ) * 1274126177u;
        return static_cast<float>( ( h ^ ( h >> 16 ) ) & 0xffffu ) / 65535.0f;
    };
    const float fx = std::floor( x ), fy = std::floor( y );
    const int   ix = static_cast<int>( fx ), iy = static_cast<int>( fy );
    const float tx = smooth01( x - fx ), ty = smooth01( y - fy );
    const float a = lerpf( hash( ix, iy ), hash( ix + 1, iy ), tx );
    const float b = lerpf( hash( ix, iy + 1 ), hash( ix + 1, iy + 1 ), tx );
    return lerpf( a, b, ty );
}

/**
 * @brief Fractal value noise (four octaves) in roughly [0, 1].
 * @param[in] x  coordinate
 * @param[in] y  coordinate
 * @return noise value
 */
inline float fbm( float x, float y )
{
    float sum = 0.0f, amp = 0.5f;
    for ( int i = 0; i < 4; ++i )
    {
        sum += amp * valueNoise( x, y );
        x = x * 2.03f + 17.1f;
        y = y * 2.03f - 9.7f;
        amp *= 0.5f;
    }
    return sum / 0.9375f;
}

}   // namespace evergreen
