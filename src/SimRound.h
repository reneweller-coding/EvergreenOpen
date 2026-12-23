/**
 * @file SimRound.h
 * @brief A computer's round for the suites that look at recorded shots (the ghosts, sending them, the best shots).
 * @author Rene Weller
 */
#pragma once

#include "Ghost.h"
#include "Terrain.h"

namespace evergreen
{

/**
 * @brief The computer plays a hole into a recorder; compares the sampled paths with the flown ones.
 * @param[in,out] rec    the recorder
 * @param[in]     t      the hole
 * @param[in]     hole   its number on the course (0-based)
 * @param[in]     seed   the computer's dice
 * @param[in,out] worst  the largest distance between the two paths (m)
 */
void simRecordHole( GhostRecorder &rec, const Terrain &t, int hole, unsigned seed, float &worst );

/**
 * @param[in]     a      a round
 * @param[in]     b      another
 * @param[in,out] worst  the largest distance between two points (m)
 * @return they are the same but for that
 */
bool simSameRun( const GhostRunS &a, const GhostRunS &b, float &worst );

}   // namespace evergreen
