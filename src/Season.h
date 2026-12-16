/**
 * @file Season.h
 * @brief The season a round is played in: spring, summer, autumn or winter. Every course keeps its character and
 *        changes with it (Scenery's palette and trees, the light in weatherLight(), the effects' leaves, petals and
 *        snow, the critters). "As the course" (-1) keeps the course's own look: an orchard in blossom is spring, the
 *        beech woods are autumn, the others summer.
 *
 * The wish lives in SettingsS::m_season (settings key `season`, -1 .. 3), `--season N` overrides it for a run.
 * Game::loadHole() resolves it with resolveSeason() and hands it to Scenery::setSeason() and weatherSetSeason();
 * activeSeason() is what is being shown (the effects and the critters read it). The physics only change in winter:
 * the fairways run a little firmer (ConditionsS::m_fairwayRoll, Weather.cpp); the sims never set a season.
 *
 * @author Rene Weller
 */
#pragma once

#include "Course.h"

namespace evergreen
{

/** @brief The seasons. */
enum class SeasonE : int
{
    SPRING = 0,   ///< fresh light green, blossom accents, petals on the breeze
    SUMMER = 1,   ///< the courses as they were made
    AUTUMN = 2,   ///< gold, orange and red woods, falling leaves
    WINTER = 3,   ///< light snow on the rough and the trees, cleared frosty fairways and greens, snowfall
    COUNT         ///< how many
};

/** @return how many seasons there are (menu rows: 0 .. seasonCount() - 1, plus "-1: as the course") */
int seasonCount();

/**
 * @param[in] s  a season (SeasonE as a number; -1: the course's own)
 * @return its name in the language in use ("Winter"; -1: "Wie der Platz" / "As the course")
 */
const char *seasonName( int s );

/**
 * @param[in] theme  a landscape
 * @return the season its look shows (ORCHARD: spring, AUTUMN and VINEYARD (the vintage): autumn, the others summer;
 *         HEATH's summer is the heather's late-summer bloom)
 */
SeasonE nativeSeason( ThemeE theme );

/**
 * @param[in] wish   the wish (-1: the course's own, else SeasonE)
 * @param[in] theme  the course's landscape
 * @return the season to show
 */
SeasonE resolveSeason( int wish, ThemeE theme );

/** @return the season being shown (Scenery::setSeason() sets it; summer before any hole) */
SeasonE activeSeason();

/**
 * @brief Sets the season being shown (Scenery::setSeason() calls it).
 * @param[in] s  the season
 */
void setActiveSeason( SeasonE s );

}   // namespace evergreen
