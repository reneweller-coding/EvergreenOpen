/**
 * @file Input.h
 * @brief Keyboard, mouse and gamepad mapped onto abstract actions. The game only ever reads InputS; a touch layer
 *        (Android, later) fills the same struct.
 *
 * Keyboard: arrows aim (left/right) and choose the club (up/down); Space, Enter or the left mouse button is the swing
 * click; W A S D move the impact point; Tab changes the shot type; Q the power shot; C looks ahead; F turns the aim back to the pin; M takes the last shot back (a mulligan); H pets the companion; Esc back.
 * Gamepad: left stick aims, d-pad up/down the club, A the click, right stick the impact point, X the shot type, RB the
 * power shot, Y looks ahead, B back, Start pause, left stick press takes a shot back, right stick press aims at the pin,
 * LT pets the companion.
 *
 * @author Rene Weller
 */
#pragma once

#include "SwingStick.h"

#include <raylib.h>

#include <string>

namespace evergreen
{

/** @brief What the player can do. */
enum class ActionE : int
{
    SWING = 0,     ///< the meter's click (also accept in menus)
    CLUB_UP,       ///< a longer club / menu up
    CLUB_DOWN,     ///< a shorter club / menu down
    AIM_LEFT,      ///< menu left (aiming itself is the axis)
    AIM_RIGHT,     ///< menu right
    SHOT_TYPE,     ///< the next shot type
    POWER_SHOT,    ///< power shot on/off
    LOOK,          ///< look at the landing area / the green
    BACK,          ///< back, cancel
    PAUSE,         ///< pause
    SKIP,          ///< skip a flyover, a ball's roll
    TAKE_BACK,     ///< a mulligan: take the last shot back
    AIM_PIN,       ///< turn the aim back to the pin (or the assisted line)
    PET,           ///< pet the companion between shots (Companion.h; no effect on the play)
    FAVOURITE,     ///< the golfer's favourite shot on/off (Favourite.h; POWER_SHOT steps to it, too)
    COUNT          ///< how many
};

/** @brief Which key and which gamepad button (raylib codes, 0 = none) each action has. */
struct BindingsS
{
    int m_key[static_cast<int>( ActionE::COUNT )] = {};   ///< KeyboardKey per action
    int m_pad[static_cast<int>( ActionE::COUNT )] = {};   ///< GamepadButton per action
};

/** @return the factory bindings */
BindingsS defaultBindings();

/**
 * @brief Binds a key to an action. A key another action had swaps: that action gets this action's old key.
 * @return false when the key is reserved (Esc, Enter, F11, F12) and nothing changed
 */
bool bindKey( BindingsS &b, ActionE a, int key );

/** @brief Binds a gamepad button to an action (a conflict swaps, as with bindKey). */
bool bindPad( BindingsS &b, ActionE a, int button );

/** @return the key's name in the current language ("Leertaste"/"Space"), "-" for none */
std::string keyName( int key );

/** @return the gamepad button's name in the current language ("A", "RB", "Steuerkreuz hoch"/"D-pad up"), "-" for none */
std::string padName( int button );

/** @return the action's name (the bindings page) */
const char *actionName( ActionE a );

/** @brief This frame's input. */
struct InputS
{
    bool    m_pressed[static_cast<int>( ActionE::COUNT )] = {};   ///< went down this frame
    bool    m_down[static_cast<int>( ActionE::COUNT )] = {};      ///< held
    float   m_aim = 0.0f;              ///< aiming -1 (left) .. 1 (right), analog
    Vector2 m_impact = { 0, 0 };       ///< the impact point's movement -1..1 (x right, y up)
    bool    m_gamepad = false;         ///< a gamepad is in use
    bool    m_fullscreen = false;      ///< F11 / Alt+Enter
    StrokeInputS m_stroke;             ///< the club drawn by a stick, a finger or the mouse (Input::setStroke())

    /** @return the action went down this frame */
    bool pressed( ActionE a ) const { return m_pressed[static_cast<int>( a )]; }
    /** @return the action is held */
    bool down( ActionE a ) const { return m_down[static_cast<int>( a )]; }
};

/** @brief Reads the devices. */
class Input
{
public:
    /**
     * @brief Reads this frame.
     * @param[in] dt  seconds (the menus' stick repeat)
     * @return the actions
     */
    InputS read( float dt );

    /**
     * @brief The touch layer is on: the mouse (which an Android touch also acts as) no longer swings or scrolls.
     * @param[in] on  touch mode
     */
    void setTouchMode( bool on ) { m_touch = on; }

    /**
     * @brief The bindings in use (Esc, Enter and, unless bound elsewhere, the arrow keys, A, B, Start and the d-pad
     *        always work in the menus too, so nobody can lock themselves out).
     * @param[in] b  the bindings
     */
    void setBindings( const BindingsS &b ) { m_bind = b; }

    /**
     * @brief The drawn swing (SwingStick.h) for this frame. While it is on, the stick that swings does nothing else (the
     *        spin point takes it while SKIP is held), and the left mouse button draws the club instead of clicking the
     *        meter; every key and button stays as it is.
     * @param[in] on    the player may swing now
     * @param[in] left  with the left stick; the right one aims
     */
    void setStroke( bool on, bool left ) { m_stroke = on, m_strokeLeft = left; }

    /** @return pixels the mouse draws back for full power, from where its button went down */
    float strokeRange() const { return m_mouseRange; }

private:
    BindingsS m_bind = defaultBindings();   ///< see setBindings()
    bool  m_touch = false;    ///< see setTouchMode()
    bool  m_stroke = false, m_strokeLeft = false;   ///< see setStroke()
    bool  m_mouseHeld = false;                      ///< the mouse draws the club
    Vector2 m_mouseFrom = { 0, 0 };                 ///< ... from here
    float m_mouseRange = 1.0f;                      ///< ... pixels for a full swing
    int   m_stickDir = 0;     ///< menu direction of the stick last frame
    float m_repeat = 0.0f;    ///< menu repeat timer
};

}   // namespace evergreen
