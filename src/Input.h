/**
 * @file Input.h
 * @brief Keyboard, mouse and gamepad mapped onto abstract actions. The game only ever reads InputS; a touch layer
 *        (Android, later) fills the same struct.
 *
 * Keyboard: arrows aim (left/right) and choose the club (up/down); Space, Enter or the left mouse button is the swing
 * click; W A S D move the impact point; Tab changes the shot type; Q the power shot; C looks ahead; M takes the last shot back (a mulligan); Esc back.
 * Gamepad: left stick aims, d-pad up/down the club, A the click, right stick the impact point, X the shot type, RB the
 * power shot, Y looks ahead, B back, Start pause, left stick press takes a shot back.
 *
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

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
    COUNT          ///< how many
};

/** @brief This frame's input. */
struct InputS
{
    bool    m_pressed[static_cast<int>( ActionE::COUNT )] = {};   ///< went down this frame
    bool    m_down[static_cast<int>( ActionE::COUNT )] = {};      ///< held
    float   m_aim = 0.0f;              ///< aiming -1 (left) .. 1 (right), analog
    Vector2 m_impact = { 0, 0 };       ///< the impact point's movement -1..1 (x right, y up)
    bool    m_gamepad = false;         ///< a gamepad is in use
    bool    m_fullscreen = false;      ///< F11 / Alt+Enter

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

private:
    bool  m_touch = false;    ///< see setTouchMode()
    int   m_stickDir = 0;     ///< menu direction of the stick last frame
    float m_repeat = 0.0f;    ///< menu repeat timer
};

}   // namespace evergreen
