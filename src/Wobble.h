/**
 * @file Wobble.h
 * @brief A thing on the ground that was bumped by the ball: it rocks on its foot and comes to rest (snowmen, the lucky pig).
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

/** @brief A thing's rocking. */
struct WobbleS
{
    Vector2 m_dir{ 0.0f, 1.0f };   ///< the push (x, z; unit)
    float   m_amp = 0.0f;          ///< how far it leans at first (rad)
    float   m_age = 99.0f;         ///< seconds since the bump

    /**
     * @brief Bumped.
     * @param[in] foot      where it stands
     * @param[in] ball      where the ball touched it
     * @param[in] strength  0..1
     */
    void hit( Vector3 foot, Vector3 ball, float strength )
    {
        const Vector2 d = { foot.x - ball.x, foot.z - ball.z };
        const float   l = std::hypot( d.x, d.y );
        m_dir = l > 1e-3f ? Vector2{ d.x / l, d.y / l } : Vector2{ 0.0f, 1.0f };
        m_amp = 0.05f + 0.16f * std::clamp( strength, 0.0f, 1.0f );
        m_age = 0.0f;
    }

    /** @return it still moves */
    bool moving() const { return m_age < 2.6f; }

    /** @brief Moves on. */
    void update( float dt ) { m_age += dt; }

    /**
     * @param[in] foot  where it stands
     * @return the matrix to draw a mesh with that was made round the origin
     */
    Matrix at( Vector3 foot ) const
    {
        const Matrix place = MatrixTranslate( foot.x, foot.y, foot.z );
        if ( !moving() ) return place;
        const float swing = std::exp( -1.9f * m_age ), lean = m_amp * swing * std::sin( 9.5f * m_age );
        const float squash = 1.0f - 0.35f * m_amp * swing * std::cos( 14.0f * m_age );
        const float wide = 1.0f / std::sqrt( std::max( squash, 0.5f ) );
        return MatrixMultiply(
            MatrixMultiply( MatrixScale( wide, squash, wide ), MatrixRotate( { m_dir.y, 0.0f, -m_dir.x }, lean ) ),
            place );
    }
};

}   // namespace evergreen
