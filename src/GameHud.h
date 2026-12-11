/**
 * @file GameHud.h
 * @brief The HUD: a snapshot of what the game shows (HudContextS) and a registry of HUD elements that draw from it.
 *
 * Adding a HUD element: in any .cpp, write a function `void draw( const HudContextS &h )` and register it with a static
 * HudRegistrarS( "id", order, &draw ). Elements draw in their order (lower first). The built-in ones are in
 * GameHud.cpp: hole panel (10), wind (20), shot panel (30), impact point (40), swing meter (50), minimap (60),
 * banner (80), hints (90).
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Round.h"
#include "Ui.h"

#include <string>

namespace evergreen
{

/** @brief What the HUD shows this frame. */
struct HudContextS
{
    const Ui         *m_ui = nullptr;          ///< text and panels
    const SettingsS  *m_settings = nullptr;    ///< settings (assists, colours)
    const CharacterS *m_golfer = nullptr;      ///< the character
    const HoleSpecS  *m_hole = nullptr;        ///< the hole
    const Terrain    *m_terrain = nullptr;     ///< the hole made solid
    const ShotSetupS *m_setup = nullptr;       ///< the shot being set up
    const SwingMeter *m_meter = nullptr;       ///< the meter
    const RoundS     *m_round = nullptr;       ///< the round
    const Texture2D  *m_minimap = nullptr;     ///< the hole from above (may be empty)
    int               m_holeNumber = 1;        ///< 1-based
    int               m_holeCount = 1;         ///< holes in the round
    int               m_strokes = 0;           ///< strokes on this hole
    float             m_distance = 0.0f;       ///< ball to pin (m)
    float             m_carry = 0.0f;          ///< the setup's full carry (m)
    SurfaceE          m_lie = SurfaceE::TEE;   ///< where the ball lies
    Vector3           m_wind{};                ///< the wind (m/s, world)
    float             m_aim = 0.0f;            ///< the aim (rad)
    float             m_cameraYaw = 0.0f;      ///< the camera's heading (rad; the wind arrow turns with it)
    Vector3           m_ball{};                ///< the ball
    Vector3           m_pin{};                 ///< the pin
    int               m_powerShots = 0;        ///< power shots left
    bool              m_aiming = false;        ///< the player sets up a shot
    bool              m_swinging = false;      ///< the meter runs
    bool              m_flying = false;        ///< the ball moves
    bool              m_demo = false;          ///< the computer plays
    bool              m_gamepad = false;       ///< a gamepad is in use
    bool              m_touch = false;         ///< the touch layer is on (Touch.h): no key hints
    std::string       m_banner;                ///< a big friendly message ("Birdie!")
    std::string       m_subBanner;             ///< a line under it
    float             m_bannerAge = 99.0f;     ///< seconds since it came
    Color             m_bannerColor = WHITE;   ///< its colour
};

/** @brief A HUD element. */
using HudDrawFn = void ( * )( const HudContextS &h );

/** @brief Registers a HUD element from a static object. */
struct HudRegistrarS
{
    /**
     * @brief Registers.
     * @param[in] id     a name
     * @param[in] order  drawing order (lower first)
     * @param[in] fn     draws it
     */
    HudRegistrarS( const char *id, int order, HudDrawFn fn );
};

/**
 * @brief Draws every registered HUD element.
 * @param[in] h  the snapshot
 */
void drawHud( const HudContextS &h );

/**
 * @brief The round's scorecard (a screen of its own).
 * @param[in] ui     text
 * @param[in] round  the round
 * @param[in] title  heading
 */
void drawScorecard( const Ui &ui, const RoundS &round, const std::string &title );

/**
 * @brief Makes the minimap's picture of a hole.
 * @param[in] t  the hole
 * @return the texture (the hole runs upwards)
 */
Texture2D makeMinimap( const Terrain &t );

}   // namespace evergreen
