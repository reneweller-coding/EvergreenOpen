/**
 * @file MinigolfScene.h
 * @brief The clubhouse garden for minigolf: the garden as a hole (a lawn behind the first tee, the clubhouse behind it,
 *        trees round it), and the lanes' meshes (felt, timber rails, posts, the bridge and its moat, the snail's shell,
 *        the log tunnel, the ramp, the pond, the windmill and its sails, gravel paths, low hedges, flower beds).
 * @author Rene Weller
 */
#pragma once

#include "Course.h"
#include "Minigolf.h"
#include "Renderer.h"
#include "Season.h"
#include "Terrain.h"

#include <vector>

namespace evergreen
{

struct MiniSceneS;

/** @brief Where the clubhouse terrace stands at the garden's far end (looking back over the lanes, towards -z). */
constexpr Vector3 MiniTerraceAt = { 0.0f, 0.0f, 69.5f };

/**
 * @param[in] c  the course whose landscape the garden takes
 * @return the garden as a hole (no registry: only minigolf builds it)
 */
HoleSpecS miniGardenSpec( const CourseSpecS &c );

/**
 * @brief Stands the lanes on the garden's ground (their origins' heights) and builds their meshes (GPU, main thread).
 * @param[in,out] lanes  the lanes
 * @param[in]     t      the garden
 * @param[in]     season the season shown: the beds bloom with it (winter: fir sprigs, berries and snow)
 * @return the meshes
 */
MiniSceneS *miniSceneBuild( std::vector<MiniHoleS> &lanes, const Terrain &t, SeasonE season );

/**
 * @brief Frees the meshes.
 * @param[in] s  what miniSceneBuild() made
 */
void miniSceneFree( MiniSceneS *s );

/**
 * @brief Draws the lanes (also in the shadow pass).
 * @param[in]     s      the meshes
 * @param[in,out] r      the renderer
 * @param[in]     lanes  the lanes
 * @param[in]     clock  the garden's clock (the windmill's sails)
 */
void miniSceneDraw( const MiniSceneS &s, Renderer &r, const std::vector<MiniHoleS> &lanes, float clock );

}   // namespace evergreen
