/**
 * @file Wind.h
 * @brief The hole's wind: a mean direction and speed with gusts that swell and turn a little, weaker near the ground.
 * @author Rene Weller
 */
#pragma once

#include "Course.h"
#include "MathUtil.h"

namespace evergreen
{

/** @brief The wind of a hole. */
class Wind
{
public:
    /**
     * @brief Sets the wind for a hole.
     * @param[in] spec  the hole's wind
     * @param[in] seed  the gusts' phases
     */
    void reset( const HoleWindS &spec, unsigned seed );

    /**
     * @brief The wind at a time and a height above the ground.
     * @param[in] time    seconds since the hole began
     * @param[in] height  metres above the ground (near the ground it is weaker)
     * @return the air's velocity (m/s, y = 0)
     */
    Vector3 at( float time, float height ) const;

    /**
     * @brief The wind at the height of a ball's flight, as the HUD shows it.
     * @param[in] time  seconds
     * @return velocity (m/s)
     */
    Vector3 shown( float time ) const { return at( time, 30.0f ); }

    /** @return the mean wind (m/s) at the height of a flight */
    Vector3 mean() const { return m_mean; }

    /**
     * @brief Calm air (the checks).
     */
    void calm() { m_mean = { 0, 0, 0 }, m_gusts = 0.0f; }

    /**
     * @brief A steady wind (the checks).
     * @param[in] v  velocity (m/s)
     */
    void steady( Vector3 v ) { m_mean = v, m_gusts = 0.0f; }

private:
    Vector3 m_mean{};          ///< mean velocity
    float   m_gusts = 0.0f;    ///< 0 steady .. 1 very gusty
    float   m_phase[4] = {};   ///< the gusts' phases
};

}   // namespace evergreen
