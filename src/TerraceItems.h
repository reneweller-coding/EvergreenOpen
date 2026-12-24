/**
 * @file TerraceItems.h
 * @brief The shapes of the terrace's pieces (Terrace.h), each in a frame of its own: the floor is y = 0 (a hanging piece's
 *        hook, a wall piece's nail), the front looks along +z. By season: what grows changes, snow lies on it in winter.
 *        No GPU: TerraceDecor.h merges them into the terrace's meshes, Sim_Terrace.cpp measures them.
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <raylib.h>

#include <vector>

namespace evergreen
{

/** @brief How a moving part moves. */
enum class TerraceMoveE : int
{
    SPIN_Z = 0,   ///< turns about its own z (sails, pinwheels): m_speed rad/s
    SWING_X,      ///< swings to and fro about x (a swing seat): m_amount rad
    SWING_Z,      ///< swings sideways about z (a pendulum, a lantern)
    ROCK,         ///< rocks on its runners now and then (about x)
    FLAME,        ///< flickers in height, only in the evening
    NOTE          ///< rises from its place, sways and shrinks away, again and again
};

/** @brief A moving part. */
struct TerraceMoverS
{
    MeshBuilder  m_mesh;                          ///< its shape round the pivot
    int          m_look = 0;                      ///< 0 plain, 1 soft (outlined), 2 lamp
    Vector3      m_pivot{};                       ///< where it hangs or turns (the piece's frame)
    TerraceMoveE m_mode = TerraceMoveE::SPIN_Z;   ///< how
    float        m_amount = 0.0f;                 ///< rad (NOTE: metres up)
    float        m_speed = 1.0f;                  ///< rad/s
    float        m_phase = 0.0f;                  ///< rad
};

/** @brief A light's halo in the evening. */
struct TerraceGlowS
{
    Vector3 m_at{};                ///< where (the piece's frame)
    float   m_size = 0.2f;         ///< radius (m)
    Color   m_color = WHITE;       ///< colour and strength
    bool    m_wander = false;      ///< a firefly: drifts about its place and blinks
    bool    m_flicker = false;     ///< a flame's
};

/** @brief A piece's shapes. */
struct TerraceShapeS
{
    MeshBuilder                m_plain;                ///< hard-edged things, like the terrace's timber
    MeshBuilder                m_soft;                 ///< soft things, drawn as a toy with an outline
    MeshBuilder                m_lamp;                 ///< glass that glows at dusk
    std::vector<TerraceMoverS> m_movers;               ///< moving parts
    std::vector<TerraceGlowS>  m_glow;                 ///< halos
    Vector3                    m_bed{ 0, -1, 0 };      ///< a companion's bed: where it lies (y < 0: no bed)
    float                      m_front = 0.0f;         ///< turned this much more, so that its best side shows (rad)
};

/**
 * @brief Makes a piece.
 * @param[out] out     its shapes (empty for NONE)
 * @param[in]  item    TerraceItemE
 * @param[in]  season  SeasonE (0 spring .. 3 winter)
 */
void terraceShape( TerraceShapeS &out, int item, int season );

/**
 * @brief The grassy hump a piece on the lawn stands on (its top is the piece's floor).
 * @param[in,out] mb      plain triangles
 * @param[in]     season  SeasonE
 */
void terraceHump( MeshBuilder &mb, int season );

/** @brief How far a hanging or rolling part swings at most in one pose (for the checks and the drawing). */
Matrix terraceMoverPose( const TerraceMoverS &m, float time );

}   // namespace evergreen
