/**
 * @file GameHud.h
 * @brief The HUD: a snapshot of what the game shows (HudContextS) and a registry of HUD elements that draw from it.
 *
 * Adding a HUD element: in any .cpp, write a function `void draw( const HudContextS &h )` and register it with a static
 * HudRegistrarS( "id", order, &draw ). Elements draw in their order (lower first). The built-in ones are in
 * GameHud.cpp: pin beacon (8), hole panel (10), wind (20), aim offset (26), edge arrow (28), shot panel (30), impact
 * point (40), swing meter (50), minimap (60), banner (80), hints (90).
 *
 * Two displays (SettingsS::m_hudStyle): the slim one (HudSlim.cpp, ids "slim:...") and the detailed panels. drawHud()
 * leaves out the other one's elements; whatever is in neither list shows in both.
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Round.h"
#include "Ui.h"

#include <string>
#include <vector>

namespace evergreen
{

struct TouchControlS;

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
    PinPowerS         m_pinPower;              ///< where the pin is on the power meter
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
    bool              m_leftHanded = false;    ///< the golfer whose turn it is swings left-handed
    bool              m_mirror = false;        ///< the touch controls are mirrored (swing button left): the HUD makes room
    const std::vector<TouchControlS> *m_touchControls = nullptr;   ///< the touch buttons on the screen now (the HUD keeps clear)
    bool              m_puttAimOn = false;     ///< a putt's aim point is shown (assist)
    float             m_puttAim = 0.0f;        ///< its line (rad)
    Vector3           m_puttAimPoint{};        ///< the point on the green
    std::string       m_banner;                ///< a big friendly message ("Birdie!")
    std::string       m_subBanner;             ///< a line under it
    float             m_bannerAge = 99.0f;     ///< seconds since it came
    Color             m_bannerColor = WHITE;   ///< its colour
    int               m_player = 0;            ///< whose turn it is (0-based)
    int               m_playerCount = 1;       ///< hot-seat players
    std::string       m_note;                  ///< a standing explanation (a penalty: "Wasser: 1 Strafschlag, Drop hier")
    int               m_mulligansLeft = 0;     ///< the player's take-backs left
    bool              m_watching = false;      ///< a team's computer partner strikes: the keys are for watching
    bool              m_canTakeBack = false;   ///< the last shot can be taken back now
    int               m_ballCount = 0;         ///< the other players' balls (see m_others)
    struct OtherS
    {
        Vector3 m_pos{};          ///< where the ball lies
        Color   m_color = WHITE;  ///< the player's colour
        bool    m_finished = false;
    };
    OtherS            m_others[3];             ///< the waiting players' balls (minimap)
    const struct SwingStageS *m_swing = nullptr;   ///< the favourite shot's charge, the drawn swing (SwingHud.cpp)
    const class Showcase *m_show = nullptr;    ///< the presentation (banners, tags, read-outs, confetti, markers)
    float             m_intro = -1.0f;         ///< the flyover's progress 0..1 (< 0: none)
    bool              m_result = false;        ///< the result screen shows (the ball is still)
    bool              m_canReplay = false;     ///< a replay can be started now
    float             m_toastY = 0.0f;         ///< where toasts in the round go (pixels from the top; drawHud sets it)
    float             m_toastX = -1.0f;        ///< their left edge (pixels; < 0: centred; drawHud sets it while aiming)
    bool              m_photo = false;         ///< the photo mode is on (no HUD)
    bool              m_paused = false;        ///< the pause menu lies over the round
    float             m_left = 20.0f;          ///< the hole panel's left edge (design pixels; paused on a phone: right of the Back circle)
    std::string       m_turnText;              ///< whose turn it is, in other words than "... ist dran" (a team chooses its ball)
    float             m_underHole = 0.0f;      ///< a line shows under the hole panel (the ghost, the daily round): its height (design pixels), toasts go below
    Vector2           m_pinScreen{};           ///< where the pin's foot shows (HUD pixels; valid when m_pinInView)
    bool              m_pinInView = false;     ///< the pin is in front of the camera and inside the picture
    Vector2           m_pinDir{ 1.0f, 0.0f };  ///< the screen direction from the picture's middle towards the pin (unit)
    float             m_pinCamDist = 0.0f;     ///< camera to pin (m)
    bool              m_slim = false;          ///< the slim display (HudSlim.cpp) instead of the detailed panels (slimHud())
    bool              m_lookAhead = false;     ///< looking ahead: the map is large
    float             m_aimTime = 0.0f;        ///< seconds since this shot is set up
    float             m_idle = 0.0f;           ///< ... since the player last did something about it
    bool              m_between = false;       ///< between two holes: the scorecard or a leaderboard may lie over the picture
    Vector2           m_thumbs{};              ///< touch: how far the thumbs' zones reach in from the left and the right (HUD pixels, Touch::thumbs())
    float             m_ballLift = 0.0f;       ///< the ball lies this high on its peg (m; on a tee, until the strike)
    Color             m_ballColor = WHITE;     ///< the ball's main colour (BallLook.h)
    Camera3D          m_camera{};              ///< what the picture was taken with (the ring round the ball)
    Rectangle         m_figure{};              ///< where the golfer stands in the picture (HUD pixels; width 0: not shown): kept free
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
 * @param[in] h       the snapshot
 * @param[in] r       a rectangle (HUD pixels)
 * @param[in] margin  the gap to keep (pixels)
 * @return the rectangle keeps the margin from every touch button on the screen (without touch buttons: true)
 */
bool clearOfTouch( const HudContextS &h, Rectangle r, float margin );

/**
 * @brief A player's mark: a dot in the shirt's colour, with the colour-blind palettes a shape of its own.
 * @param[in] p       its middle (HUD pixels)
 * @param[in] player  0-based
 * @param[in] shirt   the shirt's colour
 * @param[in] scale   1 = as on the minimap
 */
void drawPlayerMark( Vector2 p, int player, Color shirt, float scale = 1.0f );

/**
 * @brief The place of the line that belongs to the hole's panel (the ghost, the daily round, a match): under it, or with
 *        the touch layer, whose club buttons are there, beside it (always, so that it does not jump when they go).
 * @param[in] h       the HUD
 * @param[in] top     the line's top under the panel (pixels)
 * @param[in] width   its width (pixels)
 * @param[in] height  its height (pixels)
 * @param[in] least   the width its content needs (pixels): beside the panel it may be narrower than width, up to the wind
 * @return the rectangle (pixels)
 */
Rectangle holeLineRect( const HudContextS &h, float top, float width, float height, float least );

/**
 * @param[in] settings  the display's choice
 * @return the slim display shows
 */
bool slimHud( const SettingsS &settings );

/**
 * @brief How large the round's display is drawn (Ui::setTextScale()): the player's text size; on a phone the slim display
 *        grows until its smallest text (hud::LeastText) is two millimetres high, as far as its pieces have room.
 * @param[in] settings  the display's choice and the text size
 * @param[in] touch     the touch layer is on
 * @param[in] cap       the most the detailed panels have room for beside the touch buttons
 * @return the factor
 */
float hudTextScale( const SettingsS &settings, bool touch, float cap );

/**
 * @brief The slim display's share of that on a phone: its smallest text two millimetres high, as long as the picture
 *        stays 900 x 480 design pixels large.
 * @param[in] width   the safe area (pixels)
 * @param[in] height  ... and its height
 * @param[in] one     a design pixel without the factor (pixels)
 * @param[in] dpi     pixels per inch
 * @param[in] text    the player's text size (Ui::textSizeFactor())
 * @return the factor, 1 at least
 */
float slimTouchScale( float width, float height, float one, float dpi, float text );

/**
 * @brief The line over the HUD's lower panels: the aiming cameras put the golfer's shoes on it (CamInputS::m_footLine).
 * @param[in] settings  the display's choice
 * @return 0 the picture's middle .. 1 its lower edge
 */
float hudFootLine( const SettingsS &settings );

/**
 * @param[in] ui    text
 * @param[in] map   the hole's map
 * @param[in] slim  the slim display's (its weather shows only for a moment and is not counted)
 * @return how far the map and the weather's name under it reach in from the right edge (pixels): the mirrored club buttons
 *         stand left of that (Touch::mirror())
 */
float mapColumnWidth( const Ui &ui, const Texture2D &map, bool slim );

/**
 * @brief Makes the minimap's picture of a hole.
 * @param[in] t  the hole
 * @return the texture (the hole runs upwards)
 */
Texture2D makeMinimap( const Terrain &t );

/**
 * @brief The same as an image (needs no window: a thread may make it).
 * @param[in] t  the hole
 * @return the image (the caller unloads it)
 */
Image minimapImage( const Terrain &t );

}   // namespace evergreen
