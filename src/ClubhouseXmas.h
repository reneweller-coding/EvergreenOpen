/**
 * @file ClubhouseXmas.h
 * @brief The clubhouse terrace at Christmas (Xmas.h, docs/PLAN_0.6.md A): wreaths, a string of lights with red and green
 *        pennants over the terrace, fir garlands along the railing, presents, and in winter a snowman in the garden.
 *        Clubhouse::draw() calls it from one place; the meshes are made on a worker when they are first needed.
 * @author Rene Weller
 */
#pragma once

#include "raylib.h"

#include <future>
#include <vector>

namespace evergreen
{

class Renderer;

/** @brief The terrace's Christmas things, in the terrace's frame (Clubhouse.cpp: +z to the pin, +x left). */
class ClubhouseXmas
{
public:
    /**
     * @brief Draws them (nothing outside Christmas time). The shadow pass gets the solid ones only.
     * @param[in,out] r        the renderer
     * @param[in]     world    terrace frame to world
     * @param[in]     winter   snow lies: the snowman stands in the garden
     * @param[in]     evening  the evening's light: the bulbs glow wider
     * @param[in]     time     seconds (the twinkling)
     * @param[in]     over     the pennants and lights over the terrace too (a feast's lanterns or flags may hang there)
     */
    void draw( Renderer &r, const Matrix &world, bool winter, bool evening, float time, bool over );

    /** @brief Starts making the meshes on a worker (Clubhouse::startBuild() at the game's start; else the first draw()). */
    void startBuild();

    /**
     * @param[in] winter  with the snowman
     * @return every corner of its things in the terrace's frame (the checks: nothing may stick in the furniture)
     */
    static std::vector<Vector3> corners( bool winter );

    /** @brief Frees the meshes (before the window closes). */
    void unload();

private:
    void build();

    Mesh                 m_soft{};      ///< wreaths and presents
    Mesh                 m_thin{};      ///< garlands and their wires
    Mesh                 m_bulbs{};     ///< their lights
    Mesh                 m_over{};      ///< the pennants and the wire over the terrace
    Mesh                 m_overBulbs{};   ///< the wire's lights
    Mesh                 m_snowman{};   ///< the garden's snowman
    Mesh                 m_twigs{};     ///< his arms and putter
    std::vector<Vector3> m_glow;        ///< the lights' places, first those over the terrace
    size_t               m_glowOver = 0;   ///< how many those are
    std::future<void>    m_job;         ///< the worker
    bool                 m_early = false;   ///< started with the game: the first picture waits for it
    bool                 m_built = false;   ///< made and on the GPU
};

}   // namespace evergreen
