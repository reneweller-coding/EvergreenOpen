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
#include "Config.h"
#include "Course.h"
#include "Obstacles.h"
#include "Round.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace evergreen
{

class Renderer;
class Terrain;

constexpr Color MasterSafe = { 116, 200, 255, 255 };   ///< the safe way's colour (map, flyover, sign, legend)
constexpr Color MasterBold = { 255, 140, 40, 255 };    ///< the bold way's
constexpr int   MasterThing = 200;                     ///< ObstacleS::m_thing of a landmark's bodies (the feasts' are below)
constexpr float MasterReach = 45.0f;   ///< a bold stroke ends this near its landing spot or the green (m)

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

/**
 * @brief Only a stroke from far off is the bold one: from the last safe landing spot on everybody may fly over the trouble.
 * @param[in] hole  a master hole
 * @param[in] from  where the stroke starts (x, z)
 * @return it starts clearly farther from the green than the last safe spot
 */
bool masterFromAfar( const HoleSpecS &hole, Vector2 from );

/**
 * @brief Where the board with both ways stands beside the tee (the spectators keep clear of it).
 * @param[in]  t   the hole
 * @param[out] at  its foot
 * @return there is one; false: no master hole
 */
bool masterBoardAt( const Terrain &t, Vector3 &at );

/**
 * @brief Adds the landmark's bodies to what the ball bounces off (Obstacles.h).
 * @param[in] t     the hole
 * @param[in] list  the other things on it (Christmas's and the feasts')
 * @return all of them
 */
std::vector<ObstacleS> masterObstacles( const Terrain &t, std::vector<ObstacleS> list );

// ---- In the game (MasterPlay.cpp): short hooks, all of them nothing on the other holes ----

/**
 * @brief Draws both ways into the hole's map, the bold one a full line, the safe one dashed.
 * @param[in,out] img  the map (minimapImage(): the whole grid, the hole running upwards)
 * @param[in]     t    the hole
 */
void masterMapLines( Image &img, const Terrain &t );

/**
 * @param[in] t     the hole
 * @param[in] time  how long the flyover takes (s)
 * @return ... on this hole: longer on a master hole, there is more to see
 */
float masterFlyover( const Terrain &t, float time );

/**
 * @brief The flyover's camera on a master hole: from the flag backwards and up until both ways lie below, down behind
 *        the tee. Looks towards the green all the time.
 * @param[in]     t       the hole
 * @param[in]     s       how far the flight has come, 0..1 (more: at its end)
 * @param[in,out] pos     the camera; untouched on the other holes
 * @param[in,out] target  what it looks at
 */
void masterCamera( const Terrain &t, float s, Vector3 &pos, Vector3 &target );

/**
 * @brief Draws both ways through the air during the flyover, a ball travelling along each stroke.
 * @param[in,out] r        the renderer (inside begin()/end())
 * @param[in]     t        the hole
 * @param[in]     flyover  its progress 0..1
 * @param[in]     time     seconds
 */
void masterWaysDraw( Renderer &r, const Terrain &t, float flyover, float time );

/**
 * @brief The choice in a sentence, the first time the hole is played (kept in the stats: "master_hint:<course id>").
 * @param[in]     t         the hole
 * @param[in]     courseId  the course
 * @param[in,out] s         the settings
 * @return the hint, or ""
 */
std::string masterHint( const Terrain &t, const std::string &courseId, SettingsS &s );

/**
 * @param[in] hole     a master hole
 * @param[in] rest     where a stroke that crossed the gate ended (x, z)
 * @param[in] outcome  how it ended
 * @return the bold way is done: in play, near its landing spot or the green
 */
bool masterBoldDone( const HoleSpecS &hole, Vector2 rest, OutcomeE outcome );

/**
 * @brief Watches a stroke (each frame of its flight): the bold way done finds the sticker "master_<course id>".
 * @param[in] t         the hole
 * @param[in] courseId  the course
 * @param[in] ball      the ball
 * @param[in] outcome   how the stroke ended (NONE: under way)
 * @param[in] counts    a player's own stroke that is kept
 */
void masterFlight( const Terrain &t, const std::string &courseId, Vector3 ball, OutcomeE outcome, bool counts );

}   // namespace evergreen
