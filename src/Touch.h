/**
 * @file Touch.h
 * @brief The touch layer: on-screen controls drawn over the HUD that fill the same InputS as the keyboard and the
 *        gamepad. It is on for Android and, to test on Windows, with `--touch` (the mouse acts as one finger).
 *
 * What the player gets, by mode (TouchModeE):
 *  - AIM:   drag left/right on the scene to aim; a big round swing button (a tap is the meter's click); club longer /
 *           shorter; shot type; power shot; look ahead; pause; the spin pad (drag the dot on the ball).
 *  - SWING: the meter runs: a tap anywhere is the click (the swing button too).
 *  - TAP:   flyovers, results, hole done: a tap anywhere is "go on", a finger held is "skip" (fast forward).
 *  - WATCH: the rival's turn in match play: a finger held is "faster"; pause; on the green a button concedes the putt.
 *  - MENU:  title, options, scorecard, pause: a d-pad, OK and Back (the menus draw their own lines; Ui exposes no
 *           hit rectangles, so these are the fallback).
 * Every control is a circle of at least 9 mm (the screen's density from Platform.h), kept inside the safe area.
 *
 * With the slim display (HudStyle.h) the play controls stand otherwise (TouchSlim.cpp): one column under the thumb that
 * picks (club +, club -, the ball for the spin), the swing button under the other one with power and the kind of shot in
 * an arc round it, pause and "to the pin" beside the hole's map, and the map itself is "look ahead". Where the thumbs lie
 * nothing else is drawn (thumbs()); club and power bar stand between them.
 *
 * @author Rene Weller
 */
#pragma once

#include "Input.h"
#include "Ui.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace evergreen
{

/** @brief What the screen is doing, as far as the touch layer cares. */
enum class TouchModeE
{
    OFF,     ///< no controls (the computer plays, a gamepad is in use)
    MENU,    ///< a menu: d-pad, OK, Back
    AIM,     ///< setting up a shot
    SWING,   ///< the meter runs
    TAP,     ///< anything that waits for a tap (flyover, flight, result, hole done)
    MENU_ROWS,  ///< a menu page whose rows take taps themselves: only Back (no d-pad over the rows)
    WATCH       ///< the computer's turn: a finger held is "faster", pause, conceding its putt in a match
};

/** @brief The game's state that the layer needs. */
struct TouchViewS
{
    TouchModeE m_mode = TouchModeE::OFF;   ///< what the screen is doing
    bool       m_putt = false;             ///< putting: no shot type, no spin, no power shot, a finer aim
    bool       m_powerOn = false;          ///< the power shot is switched on
    bool       m_powerAvail = true;        ///< there is a power shot to switch on (or it is on)
    bool       m_clubs = true;             ///< the club buttons (+/-) are shown; minigolf has only the putter
    bool       m_mirror = false;           ///< the play controls on the other side (swing button left; settings touch_mirror)
    Vector2    m_impact = { 0, 0 };        ///< the impact point now (-1..1, x right, y up): the spin pad's dot
    bool       m_concede = false;          ///< watching: the rival's putt can be conceded now
    float      m_hud = 0.0f;               ///< the HUD's scale (Ui::scale()), 0 = a phone's usual one
    float      m_map = 0.0f;               ///< how far the hole's map and the weather reach in from the right (pixels)
    bool       m_stroke = false;           ///< the drawn swing (SwingStick.h): a finger on the swing button draws the club
    bool       m_fav = false;              ///< the favourite shot can be chosen: its button is shown
    bool       m_favOn = false;            ///< ... and it is
    int        m_favHave = 0;              ///< clean strikes towards it (0 .. 3; slim display)
    int        m_powerCount = 0;           ///< power shots left (slim display)
    int        m_type = 0;                 ///< the kind of shot now (ShotTypeE; slim display)
    std::string m_typeName;                ///< ... and its name
    bool       m_slim = false;             ///< the slim display is on: its own arrangement
    bool       m_look = false;             ///< looking ahead: the map is large
    bool       m_golferRight = false;      ///< the golfer stands in the right half of the picture (a left-hander)
    Rectangle  m_mapBox{};                 ///< the hole's map as it is drawn (screen pixels; width 0: none)
};

/** @brief One finger. */
struct PointerS
{
    int     m_id = 0;           ///< the system's id (stays while the finger is down)
    Vector2 m_pos = { 0, 0 };   ///< screen pixels
};

/** @brief The controls. */
enum class ControlE : int
{
    SWING = 0,   ///< the big swing button
    CLUB_LONGER,
    CLUB_SHORTER,
    SHOT_TYPE,
    POWER,
    LOOK,
    PAUSE,
    SPIN,        ///< the spin pad
    PIN,         ///< aim at the pin
    UP,          ///< menu d-pad
    DOWN,
    LEFT,
    RIGHT,
    OK,
    BACK,
    CONCEDE,     ///< gives the rival's putt (match play)
    FAVOURITE,   ///< the golfer's favourite shot (only while it can be chosen)
    COUNT
};

/** @brief The fingers on the screen now (Android; elsewhere the mouse with its left button down is one). */
std::vector<PointerS> touchFingers();

/** @brief A round control on the screen. */
struct TouchControlS
{
    ControlE m_id = ControlE::SWING;
    Vector2  m_centre = { 0, 0 };   ///< pixels
    float    m_radius = 0.0f;       ///< pixels
    Vector2  m_half = { 0, 0 };     ///< half its sides when it is a rectangle and no circle (the map; pixels)

    /**
     * @param[in] p      a finger (pixels)
     * @param[in] slack  how far a circle counts, in radii
     * @return it is on the control
     */
    bool holds( Vector2 p, float slack = 1.0f ) const
    {
        const float dx = p.x - m_centre.x, dy = p.y - m_centre.y;
        if ( m_half.x > 0.0f ) return dx > -m_half.x && dx < m_half.x && dy > -m_half.y && dy < m_half.y;
        return dx * dx + dy * dy <= m_radius * m_radius * slack * slack;
    }
};

/** @brief The touch layer. */
class Touch
{
public:
    /**
     * @brief Decides whether the layer is on.
     * @param[in] forced  --touch
     */
    void init( bool forced );

    /** @return the layer is on (Android, or --touch): the mouse must not click through it */
    bool enabled() const { return m_enabled; }

    /**
     * @brief Reads the fingers (the touch screen; with --touch the mouse) and fills the input.
     * @param[in,out] in    the input of this frame (the keyboard's and the gamepad's already in it)
     * @param[in]     dt    seconds
     * @param[in]     view  the game's state
     */
    void update( InputS &in, float dt, const TouchViewS &view );

    /**
     * @brief The same on given fingers and a given screen (the checks without a window).
     * @param[in,out] in       the input
     * @param[in]     dt       seconds
     * @param[in]     view     the game's state
     * @param[in]     fingers  the fingers down now
     * @param[in]     width    screen width in pixels
     * @param[in]     height   screen height in pixels
     * @param[in]     dpi      pixels per inch
     * @param[in]     safe     the safe area's margins in pixels (left, top, right, bottom)
     */
    void process( InputS &in, float dt, const TouchViewS &view, const std::vector<PointerS> &fingers, float width, float height,
                  float dpi, Vector4 safe );

    /** @brief Draws the controls (call after the HUD). */
    void draw( const Ui &ui ) const;

    /** @return pixels a finger draws back for full power, from where it went down */
    float strokeRange() const { return m_strokeRange; }

    /** @return the controls of the last update (for the checks) */
    const std::vector<TouchControlS> &controls() const { return m_controls; }

    /**
     * @brief The controls of a mode on a screen.
     * @param[in] mode    the mode
     * @param[in] putt    putting
     * @param[in] width   screen width in pixels
     * @param[in] height  screen height in pixels
     * @param[in] dpi     pixels per inch
     * @param[in] safe    the safe area's margins in pixels (left, top, right, bottom)
     * @param[in] clubs   the club +/- buttons are shown (aiming only)
     * @param[in] hud     the HUD's scale (0: a phone's usual one): where the panels at the left leave room for the clubs
     * @param[in] concede watching: the button for conceding the putt is shown
     * @param[in] map     how far the hole's map and the weather reach in from the right (0: not in the way)
     * @param[in] stroke  the drawn swing: the swing button stands higher, with room to draw back below it
     * @param[in] fav     the favourite shot can be chosen (on the green it has a button; a full swing's is on the power button)
     * @return the controls
     */
    static std::vector<TouchControlS> layout( TouchModeE mode, bool putt, float width, float height, float dpi, Vector4 safe,
                                              bool clubs = true, float hud = 0.0f, bool concede = false, float map = 0.0f,
                                              bool stroke = false, bool fav = false );

    /**
     * @brief Swaps the thumbs' sides of the play controls (not the small buttons at the top, not the menus'): the swing
     *        button with the two buttons round it to the left (the golfer stands beside them), the clubs and the spin pad
     *        to the right, the clubs clear of the map.
     * @param[in,out] c       the controls of layout()
     * @param[in]     width   screen width in pixels
     * @param[in]     safe    the safe area's margins (left, top, right, bottom)
     * @param[in]     map     how far the map and the weather reach in from the right (0: a narrow map)
     * @param[in]     meter   the meter panel's upper edge (0: not known): the ball for the spin stays over it
     */
    static void mirror( std::vector<TouchControlS> &c, float width, Vector4 safe, float map = 0.0f, float meter = 0.0f );

    /**
     * @brief The play controls of the slim display (AIM, SWING, WATCH), mirrored or not (view.m_mirror).
     * @param[in] view    the game's state
     * @param[in] width   screen width in pixels
     * @param[in] height  screen height in pixels
     * @param[in] dpi     pixels per inch
     * @param[in] safe    the safe area's margins in pixels (left, top, right, bottom)
     * @return the controls
     */
    static std::vector<TouchControlS> slimLayout( const TouchViewS &view, float width, float height, float dpi, Vector4 safe );

    /**
     * @brief How far the thumbs' zones of slimLayout() reach in from the safe area's sides: no panel stands in them.
     * @param[in] dpi     pixels per inch
     * @param[in] mirror  the swing button is at the left
     * @return pixels from the left and from the right
     */
    static Vector2 thumbs( float dpi, bool mirror );

    /**
     * @brief Where the golfer's middle has to stand to be clear of the buttons (CamInputS::m_corner).
     * @param[in] dpi      pixels per inch
     * @param[in] width    the screen's width in pixels
     * @param[in] swings   the swing button is on the golfer's side
     * @param[in] putting  only the swing button is there
     * @return 0 the picture's middle .. 1 its edge
     */
    static float golferCorner( float dpi, float width, bool swings, bool putting );

    /**
     * @brief The same for the detailed panels' controls (layout()): beside the large ball for the spin, or, with the bag,
     *        beside the swing button.
     * @param[in] dpi      pixels per inch
     * @param[in] width    the screen's width in pixels
     * @param[in] swings   the swing button is on the golfer's side
     * @param[in] putting  only the swing button or the clubs are there
     * @param[in] mirror   the controls are mirrored (mirror())
     * @return 0 the picture's middle .. 1 its edge
     */
    static float golferCornerDetailed( float dpi, float width, bool swings, bool putting, bool mirror );

    /**
     * @brief How far from the safe area's left edge the Back circle of the menu pages reaches (with a gap): the menus
     *        keep their content right of it.
     * @param[in] dpi  pixels per inch
     * @return pixels
     */
    static float menuGutter( float dpi );

private:
    /** @brief Draws the slim display's play controls (TouchSlim.cpp). @param[in] ui text */
    void drawSlim( const Ui &ui ) const;

    /**
     * @brief The slim display's spin: held, the small ball opens a large one beside the finger and the finger's way moves
     *        the point; a short tap puts it back in the middle.
     * @param[in,out] in       the input
     * @param[in]     dt       seconds
     * @param[in]     fingers  the fingers down now
     */
    void slimSpin( InputS &in, float dt, const std::vector<PointerS> &fingers );

    /** @brief A finger the layer follows. */
    struct TrackS
    {
        int     m_id = 0;
        int     m_owner = -1;               ///< the control it grabbed, -1 the scene
        Vector2 m_last = { 0, 0 };          ///< its position last frame
        float   m_age = 0.0f;               ///< seconds down
    };

    bool                       m_enabled = false;
    bool                       m_forced = false;
    std::vector<TrackS>        m_tracks;
    std::vector<TouchControlS> m_controls;
    TouchViewS                 m_view;
    bool                       m_down[static_cast<int>( ControlE::COUNT )] = {};   ///< a finger holds it
    float                      m_repeat[static_cast<int>( ControlE::COUNT )] = {}; ///< menu repeat timers
    Vector2                    m_spinDot = { 0, 0 };                                ///< where the finger holds the spin pad (-1..1)
    bool                       m_spinHeld = false;
    float                      m_modeTime = 0.0f;                                  ///< seconds in this mode
    TouchModeE                 m_lastMode = TouchModeE::OFF;
    int                        m_hintShown = 0;                                    ///< how often the aim hint was shown
    float                      m_width = 0.0f, m_height = 0.0f;                     ///< the screen of the last update
    int                        m_strokeId = -1;                                    ///< the finger that draws the club (-1: none)
    Vector2                    m_strokeFrom = { 0, 0 };                             ///< ... from here
    Vector2                    m_strokeAt = { 0, 0 };                               ///< ... it is there (StrokeInputS::m_pos)
    float                      m_strokeRange = 1.0f;                                ///< ... pixels for a full swing
    int                        m_spinId = -1;                                      ///< slim: the finger on the small ball (-1: none)
    Vector2                    m_spinFrom = { 0, 0 };                               ///< ... went down here
    Vector2                    m_spinStart = { 0, 0 };                              ///< ... with the point there
    float                      m_spinAge = 0.0f;                                   ///< ... so long ago (s)
    bool                       m_spinMoved = false;                                ///< ... and has moved: it sets, it does not tap
    float                      m_dpi = 160.0f;                                     ///< the screen of the last update
    Vector4                    m_safe = { 0, 0, 0, 0 };                             ///< ... and its safe area
    bool                       m_visible = false;                                  ///< drawn
};

}   // namespace evergreen
