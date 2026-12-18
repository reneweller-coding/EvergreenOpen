/**
 * @file Decor.h
 * @brief The seam for decoration and critters (PLAN section 2b): layers that get a hole, the ball's state and the
 *        round's events (a shot struck, the ball landing, coming to rest, splashing, holed with a score) and draw
 *        themselves. Squirrels, ducks, a heron, moles that clap, a caddie dachshund ... each can be its own layer in
 *        its own file, registered with a static DecorRegistrarS. The hole data carries spots for them
 *        (HoleSpecS::m_decor).
 *
 * Rules for layers: harmless and fair (they never touch the ball's physics), cheap (a few draw calls), and they draw
 * only in the colour pass (Renderer::inShadowPass() tells; casting shadows is allowed).
 *
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Ball.h"
#include "Companion.h"
#include "Config.h"
#include "Renderer.h"
#include "Terrain.h"

#include <memory>
#include <vector>

namespace evergreen
{

/** @brief What happened. */
enum class DecorEventE : int
{
    HOLE_START,    ///< a hole begins (m_pos: the tee)
    SHOT_STRUCK,   ///< the ball was hit (m_pos: where from, m_strength: power 0..1)
    BALL_LANDED,   ///< it first touched the ground (m_pos)
    BALL_REST,     ///< it came to rest (m_pos)
    SPLASH,        ///< it went into the water (m_pos)
    HOLED          ///< it dropped (m_strokes, m_par: the score)
};

/** @brief An event for the layers. */
struct DecorEventS
{
    DecorEventE m_kind;              ///< what
    Vector3     m_pos{};             ///< where
    float       m_strength = 0.0f;   ///< how much
    int         m_strokes = 0;       ///< HOLED: strokes
    int         m_par = 0;           ///< HOLED: par
};

/** @brief What the layers see each frame. */
struct DecorContextS
{
    const Terrain *m_terrain = nullptr;   ///< the hole
    const BallS   *m_ball = nullptr;      ///< the ball
    Vector3        m_golfer{};            ///< the golfer's feet
    Vector3        m_camera{};            ///< the camera
    Vector3        m_cameraTarget{};      ///< what the camera looks at
    float          m_time = 0.0f;         ///< seconds
    SettingsS     *m_settings = nullptr;  ///< the settings (the critter album writes its discoveries here)
    Audio         *m_audio = nullptr;     ///< the sound (may be null)
    int            m_graphics = 2;        ///< 0 low, 1 medium, 2 high (fewer critters on low)
    bool           m_evening = false;     ///< the course's mood is evening (fireflies)
    ThemeE         m_theme = ThemeE::PARKLAND;   ///< the course's landscape (which animals and decor)
    CompanionFrameS m_companion;          ///< what the caddie companion should know (Companion.h)
};

/** @brief A layer of decoration or critters. */
class DecorLayer
{
public:
    virtual ~DecorLayer() = default;

    /**
     * @brief A new hole (build meshes here; the GPU is there).
     * @param[in] terrain  the hole (its data has the decor spots)
     */
    virtual void loadHole( const Terrain &terrain ) { (void)terrain; }

    /** @brief The hole is left (free what loadHole() made). */
    virtual void unloadHole() {}

    /**
     * @brief Moves on.
     * @param[in] dt   seconds
     * @param[in] ctx  what is going on
     */
    virtual void update( float dt, const DecorContextS &ctx ) { (void)dt, (void)ctx; }

    /**
     * @brief Something happened.
     * @param[in] e  the event
     */
    virtual void onEvent( const DecorEventS &e ) { (void)e; }

    /**
     * @brief Draws (also called in the shadow pass).
     * @param[in,out] r  the renderer
     */
    virtual void draw( Renderer &r ) const { (void)r; }

    /**
     * @brief A layer may take the camera (--critter-closeup).
     * @param[out] pos     where the camera stands
     * @param[out] target  what it looks at
     * @return the layer wants the camera
     */
    virtual bool cameraShot( Vector3 &pos, Vector3 &target ) const { (void)pos, (void)target; return false; }
};

/** @brief Registers a layer kind from a static object. */
struct DecorRegistrarS
{
    /**
     * @brief Registers.
     * @param[in] make  creates a layer
     */
    explicit DecorRegistrarS( std::unique_ptr<DecorLayer> ( *make )() );
};

/** @return one of each registered layer */
std::vector<std::unique_ptr<DecorLayer>> makeDecorLayers();

/**
 * @brief Where the orchard's bee hive stands on a hole (the decor puts it there, the bees fly round it).
 * @param[in]  terrain  the hole
 * @param[out] out      the place (on the ground)
 * @return there is one
 */
bool beehivePlace( const Terrain &terrain, Vector3 &out );

}   // namespace evergreen
