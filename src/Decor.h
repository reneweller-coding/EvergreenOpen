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

#include <cmath>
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
    HOLED,         ///< it dropped (m_strokes, m_par: the score)
    BUMP           ///< it bounced off a thing on the ground (m_pos: the ball, m_strength; Obstacles.h)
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
    CompanionFrameS m_partner;            ///< the same for a team partner's companion (m_on only while one stands by; GameTeam.cpp)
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

/**
 * @brief A free open place near the tee, outside the fairway (where the signpost stands: 6 m ahead, 1.5 m outside).
 * @param[in]  terrain  the hole
 * @param[in]  along    metres ahead of the tee
 * @param[in]  outside  metres beyond the fairway's half width; the sign: + left, - right (as the player sees it)
 * @param[in]  left     on the player's left
 * @param[out] out      the place (on the ground)
 * @return there is one
 */
bool decorNearTee( const Terrain &terrain, float along, float outside, bool left, Vector3 &out );

/** @brief A footbridge as it is built (decor spot "bridge"): straight across its brook, arched. */
struct BridgeS
{
    Vector2 m_centre{};         ///< its middle
    Vector2 m_dir{};            ///< along it
    float   m_len = 5.0f;       ///< its length (m)
    float   m_e0 = 0.0f;        ///< the ground's height at its start
    float   m_e1 = 0.0f;        ///< ... and its end

    /** @return the deck's height at k metres from the middle */
    float deck( float k ) const { return lerpf( m_e0, m_e1, k / m_len + 0.5f ) + 0.12f + 0.45f * std::cos( k / m_len * Pi ); }

    /** @return a rail's top k metres from the middle, on the side sd (-1 or +1) */
    Vector3 rail( float k, float sd ) const
    {
        return { m_centre.x + m_dir.x * k + m_dir.y * 0.72f * sd, deck( k ) + 0.88f, m_centre.y + m_dir.y * k - m_dir.x * 0.72f * sd };
    }
};

/**
 * @param[in] terrain  the hole
 * @param[in] s        a decor spot "bridge"
 * @return the bridge there
 */
BridgeS bridgeAt( const Terrain &terrain, const DecorSpotS &s );

/** @brief A jetty as it is built (decor spots "jetty" and "pond_bank"): planks from the bank straight out over the water. */
struct JettyS
{
    bool    m_ok = false;       ///< there is water in front of the spot
    Vector2 m_bank{};           ///< its start on the bank
    Vector2 m_dir{};            ///< along it, out over the water
    float   m_deck = 0.0f;      ///< the planks' height
    float   m_level = 0.0f;     ///< the water's level
    float   m_len = 5.0f;       ///< its length (m)
    float   m_half = 0.6f;      ///< half its width (m)
};

/**
 * @param[in] terrain  the hole
 * @param[in] s        a decor spot "jetty" or "pond_bank"
 * @return the jetty there (fishing sits at its end)
 */
JettyS jettyAt( const Terrain &terrain, const DecorSpotS &s );

}   // namespace evergreen
