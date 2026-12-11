/**
 * @file Input.cpp
 * @brief Device reading.
 * @author Rene Weller
 */
#include "Input.h"

#include <cmath>

namespace evergreen
{

namespace
{

/** @return a stick axis without its dead zone, stretched back to -1..1 */
float axis( float raw )
{
    const float dead = 0.15f, a = std::fabs( raw );
    if ( a <= dead ) return 0.0f;
    return std::copysign( std::fmin( ( a - dead ) / ( 1.0f - dead ), 1.0f ), raw );
}

}   // namespace

InputS Input::read( float dt )
{
    InputS in;
    auto   set = [&]( ActionE a, bool pressed, bool down )
    {
        const int i = static_cast<int>( a );
        in.m_pressed[i] = in.m_pressed[i] || pressed;
        in.m_down[i] = in.m_down[i] || down;
    };
    const bool alt = IsKeyDown( KEY_LEFT_ALT ) || IsKeyDown( KEY_RIGHT_ALT );
    // With the touch layer the mouse is a finger (Touch.cpp reads it): it must not click through the controls.
    const bool mouse = !m_touch;
    set( ActionE::SWING, IsKeyPressed( KEY_SPACE ) || ( IsKeyPressed( KEY_ENTER ) && !alt ) || IsKeyPressed( KEY_KP_ENTER ) ||
                             ( mouse && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ),
         IsKeyDown( KEY_SPACE ) || ( mouse && IsMouseButtonDown( MOUSE_BUTTON_LEFT ) ) );
    set( ActionE::CLUB_UP, IsKeyPressed( KEY_UP ) || ( mouse && GetMouseWheelMove() > 0.0f ), IsKeyDown( KEY_UP ) );
    set( ActionE::CLUB_DOWN, IsKeyPressed( KEY_DOWN ) || ( mouse && GetMouseWheelMove() < 0.0f ), IsKeyDown( KEY_DOWN ) );
    set( ActionE::AIM_LEFT, IsKeyPressed( KEY_LEFT ), IsKeyDown( KEY_LEFT ) );
    set( ActionE::AIM_RIGHT, IsKeyPressed( KEY_RIGHT ), IsKeyDown( KEY_RIGHT ) );
    set( ActionE::SHOT_TYPE, IsKeyPressed( KEY_TAB ), IsKeyDown( KEY_TAB ) );
    set( ActionE::POWER_SHOT, IsKeyPressed( KEY_Q ), IsKeyDown( KEY_Q ) );
    set( ActionE::LOOK, IsKeyPressed( KEY_C ), IsKeyDown( KEY_C ) );
    set( ActionE::BACK, IsKeyPressed( KEY_ESCAPE ) || IsKeyPressed( KEY_BACKSPACE ) || IsKeyPressed( KEY_BACK ), false );   // KEY_BACK: Android's back button
    set( ActionE::PAUSE, IsKeyPressed( KEY_P ) || IsKeyPressed( KEY_ESCAPE ), false );
    set( ActionE::SKIP, IsKeyPressed( KEY_X ), IsKeyDown( KEY_X ) );
    set( ActionE::TAKE_BACK, IsKeyPressed( KEY_M ), IsKeyDown( KEY_M ) );
    in.m_aim = ( IsKeyDown( KEY_RIGHT ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_LEFT ) ? 1.0f : 0.0f );
    in.m_impact = { ( IsKeyDown( KEY_D ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_A ) ? 1.0f : 0.0f ),
                    ( IsKeyDown( KEY_W ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_S ) ? 1.0f : 0.0f ) };
    in.m_fullscreen = IsKeyPressed( KEY_F11 ) || ( alt && IsKeyPressed( KEY_ENTER ) );

    int pad = -1;
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) )
        {
            pad = i;
            break;
        }
    in.m_gamepad = pad >= 0;
    if ( pad < 0 ) return in;
    auto btn = [&]( ActionE a, int b ) { set( a, IsGamepadButtonPressed( pad, b ), IsGamepadButtonDown( pad, b ) ); };
    btn( ActionE::SWING, GAMEPAD_BUTTON_RIGHT_FACE_DOWN );
    btn( ActionE::SWING, GAMEPAD_BUTTON_RIGHT_TRIGGER_2 );
    btn( ActionE::CLUB_UP, GAMEPAD_BUTTON_LEFT_FACE_UP );
    btn( ActionE::CLUB_DOWN, GAMEPAD_BUTTON_LEFT_FACE_DOWN );
    btn( ActionE::AIM_LEFT, GAMEPAD_BUTTON_LEFT_FACE_LEFT );
    btn( ActionE::AIM_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT );
    btn( ActionE::SHOT_TYPE, GAMEPAD_BUTTON_RIGHT_FACE_LEFT );
    btn( ActionE::POWER_SHOT, GAMEPAD_BUTTON_RIGHT_TRIGGER_1 );
    btn( ActionE::LOOK, GAMEPAD_BUTTON_RIGHT_FACE_UP );
    btn( ActionE::BACK, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT );
    btn( ActionE::PAUSE, GAMEPAD_BUTTON_MIDDLE_RIGHT );
    btn( ActionE::SKIP, GAMEPAD_BUTTON_LEFT_TRIGGER_1 );
    btn( ActionE::TAKE_BACK, GAMEPAD_BUTTON_LEFT_THUMB );
    const float lx = axis( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_X ) );
    const float ly = axis( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_Y ) );
    if ( std::fabs( lx ) > std::fabs( in.m_aim ) ) in.m_aim = lx;
    if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT ) ) in.m_aim = -1.0f;
    if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) in.m_aim = 1.0f;
    const Vector2 r = { axis( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_X ) ),
                        -axis( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_Y ) ) };
    if ( std::fabs( r.x ) + std::fabs( r.y ) > 0.0f ) in.m_impact = r;

    // The stick moves through the menus too, with a repeat.
    int dir = 0;
    if ( ly < -0.6f ) dir = 1;
    else if ( ly > 0.6f ) dir = 2;
    else if ( lx < -0.6f ) dir = 3;
    else if ( lx > 0.6f ) dir = 4;
    m_repeat -= dt;
    if ( dir != 0 && ( dir != m_stickDir || m_repeat <= 0.0f ) )
    {
        m_repeat = dir != m_stickDir ? 0.4f : 0.15f;
        set( ActionE::CLUB_UP, dir == 1, false );
        set( ActionE::CLUB_DOWN, dir == 2, false );
        set( ActionE::AIM_LEFT, dir == 3, false );
        set( ActionE::AIM_RIGHT, dir == 4, false );
    }
    m_stickDir = dir;
    return in;
}

}   // namespace evergreen
