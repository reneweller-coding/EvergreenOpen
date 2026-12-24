/**
 * @file FeastDecor.h
 * @brief Where the feasts stand on a hole (Feasts.h): the lucky pig, the Easter eggs with their hare, paper lanterns,
 *        the birthday's balloons. Worked out from the terrain alone, the same on every device and graphics level, so
 *        the sims can check that nothing stands in play and every device's ball meets the same things.
 *        FeastDecor.cpp draws it as a decor layer and gives New Year's fireworks.
 * @author Rene Weller
 */
#pragma once

#include "Decor.h"
#include "Feasts.h"
#include "Season.h"

#include <vector>

namespace evergreen
{

/** @brief What stands somewhere. */
enum class FeastThingE : int
{
    PIG = 0,    ///< the lucky pig in its clover (solid)
    HARE,       ///< the Easter hare (hops out of a ball's way)
    BASKET,     ///< its basket (solid)
    CROOK,      ///< a crook with a paper lantern (m_kind: which one; solid)
    POST,       ///< a post of the lantern line (two in a row belong together; solid)
    BALLOONS    ///< a bunch of balloons tied to a present (solid)
};

/** @brief A thing's place. */
struct FeastPlaceS
{
    FeastThingE m_what = FeastThingE::PIG;   ///< what
    Vector3     m_at{};                      ///< on the ground
    float       m_yaw = 0.0f;                ///< which way it faces (0: +z)
    float       m_size = 1.0f;               ///< its scale, a post's or crook's height
    int         m_kind = 0;                  ///< see FeastThingE
};

/** @brief A hole's feasts. */
struct FeastPlanS
{
    std::vector<FeastPlaceS> m_things;   ///< what stands on the ground
    std::vector<Vector3>     m_eggs;     ///< hidden Easter eggs (on the ground; no ball ever bounces off one)
};

constexpr int   EggsPerHole = 8;     ///< hidden on a hole (fewer where there is no room)
constexpr float EggSize = 0.25f;     ///< an egg's height (m): a big one, so it is found
constexpr float EggBall = 2.6f;      ///< a ball low over the ground finds an egg this near (m)
constexpr float EggStand = 4.6f;     ///< the golfer on the way from shot to shot (m)
constexpr float EggFoot = 1.7f;      ///< on foot in the walk (m)

/**
 * @brief Works a hole's feasts out (the same every time).
 * @param[in] t   the hole
 * @param[in] on  what is celebrated
 * @return what stands where
 */
FeastPlanS feastPlan( const Terrain &t, const FeastStateS &on );

/** @brief The bodies of what stands on the ground (Obstacles.h). */
void feastObstacles( const FeastPlanS &p, std::vector<ObstacleS> &out );

/**
 * @brief Everything solid that the feasts now celebrated put on a hole, Christmas included (Game::loadHole()).
 * @param[in] t       the hole
 * @param[in] season  its season (Christmas things stand in the snow only)
 * @return the bodies (none in the daily round, feastGround())
 */
std::vector<ObstacleS> feastGroundObstacles( const Terrain &t, SeasonE season );

/** @return the distance of a point from the way a to b (x, z) */
float offWay( Vector3 p, Vector3 a, Vector3 b );

}   // namespace evergreen
