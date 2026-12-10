/**
 * @file Autopilot.h
 * @brief The computer golfer: plans a shot by flying candidate shots through the real physics (clubs, aim, power,
 *        types), values where they end, picks the best, and swings it with skill-dependent errors. Used by --demo,
 *        the sim checks, and later by the rivals.
 * @author Rene Weller
 */
#pragma once

#include "Round.h"

namespace evergreen
{

/** @brief A planned shot. */
struct ShotPlanS
{
    ShotSetupS m_setup;            ///< club, type, aim, putt range
    float      m_power = 1.0f;     ///< meter power to aim for
    float      m_value = 99.0f;    ///< expected strokes to hole out after it
    Vector3    m_rest{};           ///< where it was seen to end without errors
    SurfaceE   m_restLie = SurfaceE::ROUGH;   ///< ... on what
};

/**
 * @brief How many strokes it takes, on average, to hole out from a point (the planner's yardstick).
 * @param[in] terrain  the hole
 * @param[in] pos      the ball
 * @return strokes
 */
float positionValue( const Terrain &terrain, Vector3 pos );

/** @brief The computer golfer. */
class Autopilot
{
public:
    /**
     * @brief Creates one.
     * @param[in] skill  0 a beginner .. 1 a master (errors shrink, the wind is read better)
     * @param[in] seed   its errors
     */
    explicit Autopilot( float skill = 0.65f, unsigned seed = 1 );

    /**
     * @brief Plans the next shot.
     * @param[in] play    the hole as it stands
     * @param[in] golfer  the character
     * @return the plan
     */
    ShotPlanS plan( const HolePlay &play, const CharacterS &golfer );

    /**
     * @brief Swings a plan: the power and the timing with this golfer's errors.
     * @param[in] plan    the plan
     * @param[in] window  the meter's half window
     * @return the swing
     */
    SwingResultS swing( const ShotPlanS &plan, float window );

    /** @return the skill */
    float skill() const { return m_skill; }

private:
    float m_skill;   ///< 0..1
    Rng   m_rng;     ///< errors

    /** @brief Flies a candidate and values its end. */
    float evaluate( const HolePlay &play, const CharacterS &golfer, const ShotSetupS &s, float power, ShotPlanS *out ) const;
};

}   // namespace evergreen
