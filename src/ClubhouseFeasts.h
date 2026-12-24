/**
 * @file ClubhouseFeasts.h
 * @brief The clubhouse terrace at the feasts (Feasts.h, docs/PLAN_0.7.md B), beside ClubhouseXmas.h: at New Year's Eve the
 *        lucky pig and slow fireworks over the hills, at Easter the hare, a basket and painted eggs, at the lantern festival a
 *        string of paper lanterns, on the player's birthday a cake with candles, balloons, flags and a small flourish. Clubhouse
 *        calls update() and draw() from one place each; every feast's meshes are made on a worker when first needed.
 * @author Rene Weller
 */
#pragma once

#include "Feasts.h"
#include "Fireworks.h"

#include <raylib.h>

#include <future>
#include <vector>

namespace evergreen
{

class Audio;
class Renderer;

/** @brief The terrace's feast things, in the terrace's frame (Clubhouse.cpp: +z to the pin, +x left). */
class ClubhouseFeasts
{
public:
    /**
     * @brief Moves them on: the fireworks, the birthday's flourish (once a session) and its confetti.
     * @param[in]     dt     seconds
     * @param[in]     world  terrace frame to world
     * @param[in,out] audio  for the sounds (may be null)
     */
    void update( float dt, const Matrix &world, Audio *audio );

    /**
     * @brief Draws them (nothing without a feast). The shadow pass gets the solid ones only.
     * @param[in,out] r        the renderer
     * @param[in]     world    terrace frame to world
     * @param[in]     evening  the evening's light: lanterns and candles glow wider
     * @param[in]     time     seconds (swaying, flickering)
     */
    void draw( Renderer &r, const Matrix &world, bool evening, float time );

    /** @return the cat's party hat (its head's frame), or nullptr when no birthday is kept */
    const Mesh *catHat() const;

    /** @return something of a feast hangs where the album reward's bunting would */
    static bool hangsOver();

    /** @return the feast's things of the terrace's middle stand further in front just now: the birthday's cake has it */
    static bool makesRoom( FeastE feast );

    /**
     * @brief What the painted eggs lie in: the player may have put something else there (Terrace.h).
     * @param[in] bush  the round bush stands beside the notice board
     * @param[in] box   the flower box stands on the railing's middle
     */
    void hosts( bool bush, bool box ) { m_hosts = ( bush ? 1u : 0u ) | ( box ? 2u : 0u ); }

    /**
     * @param[in] feast  which
     * @param[in] aside  as on a birthday, when the cake has the middle (makesRoom())
     * @return every corner of a feast's things in the terrace's frame, what sways at both ends of its sway, without the eggs
     *         in their hosts (the checks: nothing may stick in the furniture)
     */
    static std::vector<Vector3> corners( FeastE feast, bool aside = false );

    /** @brief Starts making the meshes of the feasts that are on (at the game's start; else the first draw()). */
    void startBuild();

    /** @brief Frees the meshes (before the window closes). */
    void unload();

private:
    /** @brief How a part is drawn and moves. */
    enum class PartE : int
    {
        TOON = 0,   ///< toy shading with an outline
        PLAIN,      ///< thin things
        BALLOON,    ///< toy shading, sways about its string's end
        LANTERN,    ///< glows from inside, sways about its hook
        EAR,        ///< toy shading, twitches
        CAT_HAT     ///< drawn by the clubhouse on the cat's head
    };

    static constexpr int OnString = 2;   ///< PartS::m_host: hangs from the string over the terrace, while that is free

    /** @brief A mesh and its place. */
    struct PartS
    {
        PartE  m_kind = PartE::TOON;   ///< how
        int    m_mesh = 0;             ///< index into SetS::m_meshes
        Matrix m_at{};                 ///< its place in the terrace's frame
        float  m_phase = 0.0f;         ///< its own rhythm
        int    m_host = -1;            ///< it is there only with its host (hosts(): 0 the bush, 1 the flower box; OnString)
        bool   m_middle = false;       ///< it stands in the terrace's middle (makesRoom())
    };

    /** @brief A soft light. */
    struct GlowS
    {
        Vector3 m_at{};          ///< its place
        Color   m_colour{};      ///< its colour (alpha: how strong by evening)
        float   m_radius = 0;    ///< how wide
        float   m_flicker = 0;   ///< 0 calm .. 1 a candle
        bool    m_middle = false;   ///< moves with the middle's things
    };

    /** @brief A feast's things. */
    struct SetS
    {
        std::vector<Mesh>  m_meshes;          ///< the meshes
        std::vector<PartS> m_parts;           ///< what stands where
        std::vector<GlowS> m_glow;            ///< the lights
        std::future<void>  m_job;             ///< the worker
        bool               m_early = false;   ///< started with the game: the first picture waits for it
        bool               m_built = false;   ///< made and on the GPU
    };

    void start( int feast );
    static void build( int feast, SetS &s );

    SetS      m_set[static_cast<int>( FeastE::COUNT )];   ///< by FeastE
    unsigned  m_hosts = 3u;                               ///< hosts()
    Fireworks m_fireworks;                                ///< New Year's Eve over the hills
    float     m_party = -1.0f;                            ///< the flourish's clock (s; below 0: not yet)
};

}   // namespace evergreen
