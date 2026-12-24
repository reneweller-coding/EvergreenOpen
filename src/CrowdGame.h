/**
 * @file CrowdGame.h
 * @brief The game's short hooks for the spectators: who comes to the hole that is loaded next (Crowd.h, Events.h).
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Round.h"

namespace evergreen
{

/**
 * @brief loadHole(): says who comes to the hole.
 * @param[in] round  the round
 * @param[in] s      the settings
 * @param[in] hole   the hole's index on its course
 * @param[in] stay   the title, the tutorial, a cosy mode: nobody
 * @return the loaded hole must be built again
 */
bool crowdHole( const RoundS &round, const SettingsS &s, int hole, bool stay );

/** @return the rival nearest to the player on the leaderboard (a match: a friend of its rival's), or -1 */
int crowdClosestRival();

}   // namespace evergreen
