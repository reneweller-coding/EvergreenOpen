/**
 * @file XmasDecor.h
 * @brief Where Christmas stands on a hole (Xmas.h, docs/PLAN_0.6.md A): a snowman with presents beside the tee, a line
 *        of pennants and lights on the other side, lights along the footbridges, a few decorated firs near the tee and
 *        the green (or lights round the trunks where no fir grows). Worked out from the terrain alone, so the sims can
 *        check that nothing ever stands in play or in front of the flag. XmasDecor.cpp draws it as a decor layer.
 *
 * The things on the ground are solid (xmasObstacles(), Obstacles.h): the same ones on every graphics level, so a ball
 * finds the same hole on every device. In the daily round they are left away (Feasts.h). The decorated trees are the
 * hole's own, with their own trunks and crowns.
 *
 * @author Rene Weller
 */
#pragma once

#include "Decor.h"

#include <vector>

namespace evergreen
{

/** @brief What stands somewhere. */
enum class XmasThingE : int
{
    SNOWMAN = 0,   ///< a snowman (m_kind as xmasSnowman(), m_size its scale)
    GIFT,          ///< a present (m_kind its paper, m_size its width)
    SLED,          ///< a sled with presents
    POLE           ///< a post of the pennant line (two in a row belong together)
};

/** @brief A thing's place. */
struct XmasPlaceS
{
    XmasThingE m_what = XmasThingE::GIFT;   ///< what
    Vector3    m_at{};                      ///< on the ground
    float      m_yaw = 0.0f;                ///< which way it faces (0: +z)
    float      m_size = 1.0f;               ///< see XmasThingE
    int        m_kind = 0;                  ///< see XmasThingE
};

/** @brief A hole's Christmas. */
struct XmasPlanS
{
    std::vector<XmasPlaceS> m_things;    ///< what stands on the ground
    std::vector<BridgeS>    m_bridges;   ///< the bridges with lights
    std::vector<int>        m_firs;      ///< decorated conifers (indices into Terrain::trees())
    std::vector<int>        m_trunks;    ///< trees with lights round the trunk
};

/** @brief How tall the pennant line's posts are (m). */
constexpr float XmasPoleHeight = 2.3f;

/**
 * @brief Works a hole's Christmas out (the same every time for a hole and a level).
 * @param[in] t      the hole
 * @param[in] level  0 little (low graphics), 1 some (medium, phones), 2 everything
 * @return what stands where
 */
XmasPlanS xmasPlan( const Terrain &t, int level );

/**
 * @brief The bodies of what stands on the ground.
 * @param[in]     p    the plan
 * @param[in,out] out  the bodies are added (m_thing: the index into m_things)
 */
void xmasObstacles( const XmasPlanS &p, std::vector<ObstacleS> &out );

}   // namespace evergreen
