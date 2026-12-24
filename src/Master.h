/**
 * @file Master.h
 * @brief The master holes: one a course, with a real choice, safe round the trouble or bold straight over it. The hole's
 *        data (HoleSpecS::m_master, Course.h) says where the two ways go; this file knows them: which hole it is, the
 *        lines for the map and the flyover, whether a stroke took the bold way.
 *
 * MasterPlay.cpp shows them (the lines in the flyover, the HUD's legend, the hint of the first time, the stickers);
 * MasterMarks.cpp builds the sign at the tee and the landmarks; Sim_Master.cpp measures that both ways are worth it.
 *
 * @author Rene Weller
 */
#pragma once

#include "Autopilot.h"
#include "Course.h"

#include <raylib.h>

#include <vector>

namespace evergreen
{

/**
 * @param[in] course  a course's index
 * @return its master hole's index (0 ..), or -1
 */
int masterHoleOf( int course );

/**
 * @param[in] hole  a hole
 * @param[in] bold  the bold way, else the safe one
 * @return the way from the tee over its landing spots to the pin (x, z); empty: no master hole
 */
std::vector<Vector2> masterLine( const HoleSpecS &hole, bool bold );

/**
 * @param[in] hole  a hole
 * @param[in] bold  the bold way, else the safe one
 * @return the way for a computer golfer (Autopilot::setRoute())
 */
RouteS masterRoute( const HoleSpecS &hole, bool bold );

/**
 * @brief A stretch of a ball's flight against the bold way's line (the gate over the trouble).
 * @param[in] hole  a hole
 * @param[in] a     from (x, z)
 * @param[in] b     to
 * @return it crosses the gate towards the green
 */
bool masterGateCrossed( const HoleSpecS &hole, Vector2 a, Vector2 b );

}   // namespace evergreen
