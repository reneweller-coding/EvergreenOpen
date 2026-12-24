/**
 * @file Input.cpp
 * @brief Device reading.
 * @author Rene Weller
 */
#include "Input.h"

#include "Lang.h"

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

/** @return the key cannot be bound (the menus and the shortcuts rely on it) */
bool reservedKey( int k )
{
    return k == KEY_NULL || k == KEY_ESCAPE || k == KEY_ENTER || k == KEY_KP_ENTER || k == KEY_F11 || k == KEY_F12 || k == KEY_BACK ||
           k == KEY_LEFT_ALT || k == KEY_RIGHT_ALT || k == KEY_MENU;
}

constexpr int N = static_cast<int>( ActionE::COUNT );

}   // namespace

BindingsS defaultBindings()
{
    BindingsS b;
    auto      k = [&]( ActionE a, int key, int pad )
    {
        b.m_key[static_cast<int>( a )] = key;
        b.m_pad[static_cast<int>( a )] = pad;
    };
    k( ActionE::SWING, KEY_SPACE, GAMEPAD_BUTTON_RIGHT_FACE_DOWN );
    k( ActionE::CLUB_UP, KEY_UP, GAMEPAD_BUTTON_LEFT_FACE_UP );
    k( ActionE::CLUB_DOWN, KEY_DOWN, GAMEPAD_BUTTON_LEFT_FACE_DOWN );
    k( ActionE::AIM_LEFT, KEY_LEFT, GAMEPAD_BUTTON_LEFT_FACE_LEFT );
    k( ActionE::AIM_RIGHT, KEY_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT );
    k( ActionE::SHOT_TYPE, KEY_TAB, GAMEPAD_BUTTON_RIGHT_FACE_LEFT );
    k( ActionE::POWER_SHOT, KEY_Q, GAMEPAD_BUTTON_RIGHT_TRIGGER_1 );
    k( ActionE::LOOK, KEY_C, GAMEPAD_BUTTON_RIGHT_FACE_UP );
    k( ActionE::BACK, KEY_BACKSPACE, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT );
    k( ActionE::PAUSE, KEY_P, GAMEPAD_BUTTON_MIDDLE_RIGHT );
    k( ActionE::SKIP, KEY_X, GAMEPAD_BUTTON_LEFT_TRIGGER_1 );
    k( ActionE::TAKE_BACK, KEY_M, GAMEPAD_BUTTON_LEFT_THUMB );
    k( ActionE::AIM_PIN, KEY_F, GAMEPAD_BUTTON_RIGHT_THUMB );
    k( ActionE::PET, KEY_H, GAMEPAD_BUTTON_LEFT_TRIGGER_2 );   // P is the pause, Y looks ahead: LT is free
    k( ActionE::FAVOURITE, KEY_E, GAMEPAD_BUTTON_UNKNOWN );    // the pad's buttons are all taken: RB steps to it
    return b;
}

bool bindKey( BindingsS &b, ActionE a, int key )
{
    if ( reservedKey( key ) ) return false;
    const int ai = static_cast<int>( a );
    for ( int i = 0; i < N; ++i )
        if ( i != ai && b.m_key[i] == key ) b.m_key[i] = b.m_key[ai];
    b.m_key[ai] = key;
    return true;
}

bool bindPad( BindingsS &b, ActionE a, int button )
{
    if ( button <= 0 || button > GAMEPAD_BUTTON_RIGHT_THUMB ) return false;
    const int ai = static_cast<int>( a );
    for ( int i = 0; i < N; ++i )
        if ( i != ai && b.m_pad[i] == button ) b.m_pad[i] = b.m_pad[ai];
    b.m_pad[ai] = button;
    return true;
}

std::string keyName( int key )
{
    if ( key == KEY_NULL ) return "-";
    if ( key >= KEY_A && key <= KEY_Z ) return std::string( 1, static_cast<char>( 'A' + key - KEY_A ) );
    if ( key >= KEY_ZERO && key <= KEY_NINE ) return std::string( 1, static_cast<char>( '0' + key - KEY_ZERO ) );
    if ( key >= KEY_F1 && key <= KEY_F12 ) return "F" + std::to_string( key - KEY_F1 + 1 );
    if ( key >= KEY_KP_0 && key <= KEY_KP_9 ) return std::string( L( "Ziffernblock ", "Numpad " ) ) + std::to_string( key - KEY_KP_0 );
    switch ( key )
    {
    case KEY_SPACE: return L( "Leertaste", "Space" );
    case KEY_ENTER: return L( "Eingabe", "Enter" );
    case KEY_TAB: return L( "Tab", "Tab" );
    case KEY_BACKSPACE: return L( "Rücktaste", "Backspace" );
    case KEY_ESCAPE: return "Esc";
    case KEY_UP: return L( "Pfeil hoch", "Up arrow" );
    case KEY_DOWN: return L( "Pfeil runter", "Down arrow" );
    case KEY_LEFT: return L( "Pfeil links", "Left arrow" );
    case KEY_RIGHT: return L( "Pfeil rechts", "Right arrow" );
    case KEY_LEFT_SHIFT: return L( "Shift links", "Left Shift" );
    case KEY_RIGHT_SHIFT: return L( "Shift rechts", "Right Shift" );
    case KEY_LEFT_CONTROL: return L( "Strg links", "Left Ctrl" );
    case KEY_RIGHT_CONTROL: return L( "Strg rechts", "Right Ctrl" );
    case KEY_INSERT: return L( "Einfg", "Insert" );
    case KEY_DELETE: return L( "Entf", "Delete" );
    case KEY_HOME: return L( "Pos1", "Home" );
    case KEY_END: return L( "Ende", "End" );
    case KEY_PAGE_UP: return L( "Bild hoch", "Page up" );
    case KEY_PAGE_DOWN: return L( "Bild runter", "Page down" );
    case KEY_COMMA: return L( "Komma", "Comma" );
    case KEY_PERIOD: return L( "Punkt", "Period" );
    case KEY_MINUS: return L( "Minus", "Minus" );
    case KEY_EQUAL: return L( "Gleich", "Equals" );
    case KEY_SLASH: return L( "Schrägstrich", "Slash" );
    case KEY_SEMICOLON: return L( "Semikolon", "Semicolon" );
    case KEY_APOSTROPHE: return L( "Apostroph", "Apostrophe" );
    case KEY_LEFT_BRACKET: return L( "Klammer auf", "Left bracket" );
    case KEY_RIGHT_BRACKET: return L( "Klammer zu", "Right bracket" );
    case KEY_BACKSLASH: return L( "Rückstrich", "Backslash" );
    case KEY_GRAVE: return L( "Akzent", "Grave" );
    case KEY_KP_ADD: return L( "Ziffernblock +", "Numpad +" );
    case KEY_KP_SUBTRACT: return L( "Ziffernblock -", "Numpad -" );
    default: return L( "Taste ", "Key " ) + std::to_string( key );
    }
}

std::string padName( int button )
{
    switch ( button )
    {
    case GAMEPAD_BUTTON_LEFT_FACE_UP: return L( "Steuerkreuz hoch", "D-pad up" );
    case GAMEPAD_BUTTON_LEFT_FACE_RIGHT: return L( "Steuerkreuz rechts", "D-pad right" );
    case GAMEPAD_BUTTON_LEFT_FACE_DOWN: return L( "Steuerkreuz runter", "D-pad down" );
    case GAMEPAD_BUTTON_LEFT_FACE_LEFT: return L( "Steuerkreuz links", "D-pad left" );
    case GAMEPAD_BUTTON_RIGHT_FACE_UP: return "Y";
    case GAMEPAD_BUTTON_RIGHT_FACE_RIGHT: return "B";
    case GAMEPAD_BUTTON_RIGHT_FACE_DOWN: return "A";
    case GAMEPAD_BUTTON_RIGHT_FACE_LEFT: return "X";
    case GAMEPAD_BUTTON_LEFT_TRIGGER_1: return "LB";
    case GAMEPAD_BUTTON_LEFT_TRIGGER_2: return "LT";
    case GAMEPAD_BUTTON_RIGHT_TRIGGER_1: return "RB";
    case GAMEPAD_BUTTON_RIGHT_TRIGGER_2: return "RT";
    case GAMEPAD_BUTTON_MIDDLE_LEFT: return "Select";
    case GAMEPAD_BUTTON_MIDDLE: return L( "Mitte", "Guide" );
    case GAMEPAD_BUTTON_MIDDLE_RIGHT: return "Start";
    case GAMEPAD_BUTTON_LEFT_THUMB: return L( "linker Stick drücken", "left stick click" );
    case GAMEPAD_BUTTON_RIGHT_THUMB: return L( "rechter Stick drücken", "right stick click" );
    default: return "-";
    }
}

const char *actionName( ActionE a )
{
    switch ( a )
    {
    case ActionE::SWING: return L( "Schwung-Klick / bestätigen", "Swing click / confirm" );
    case ActionE::CLUB_UP: return L( "Längerer Schläger / Menü auf", "Longer club / menu up" );
    case ActionE::CLUB_DOWN: return L( "Kürzerer Schläger / Menü ab", "Shorter club / menu down" );
    case ActionE::AIM_LEFT: return L( "Links zielen / Menü links", "Aim left / menu left" );
    case ActionE::AIM_RIGHT: return L( "Rechts zielen / Menü rechts", "Aim right / menu right" );
    case ActionE::SHOT_TYPE: return L( "Schlagart", "Shot type" );
    case ActionE::POWER_SHOT: return L( "Power- / Lieblingsschlag", "Power / favourite shot" );
    case ActionE::LOOK: return L( "Blick zum Ziel / Wiederholung", "Look ahead / replay" );
    case ActionE::BACK: return L( "Zurück", "Back" );
    case ActionE::PAUSE: return L( "Pause", "Pause" );
    case ActionE::SKIP: return L( "Überspringen / schneller", "Skip / faster" );
    case ActionE::TAKE_BACK: return L( "Schlag zurücknehmen", "Take the shot back" );
    case ActionE::AIM_PIN: return L( "Auf die Fahne zielen", "Aim at the pin" );
    case ActionE::PET: return L( "Begleiter streicheln", "Pet your companion" );
    case ActionE::FAVOURITE: return L( "Lieblingsschlag", "Favourite shot" );
    default: return "";
    }
}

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
    // The bound keys; Esc and Enter always work, and the arrow keys when no action took them (nobody locks themselves out).
    auto taken = [&]( int key )
    {
        for ( int i = 0; i < N; ++i )
            if ( m_bind.m_key[i] == key ) return true;
        return false;
    };
    for ( int i = 0; i < N; ++i )
    {
        const int k = m_bind.m_key[i];
        if ( k != KEY_NULL ) set( static_cast<ActionE>( i ), IsKeyPressed( k ), IsKeyDown( k ) );
    }
    struct FixedS
    {
        int     m_key;
        ActionE m_action;
        bool    m_always;
    };
    static const FixedS fixed[] = { { KEY_ENTER, ActionE::SWING, true },       { KEY_KP_ENTER, ActionE::SWING, true },   { KEY_ESCAPE, ActionE::BACK, true },
                                    { KEY_ESCAPE, ActionE::PAUSE, true },      { KEY_BACK, ActionE::BACK, true },        { KEY_UP, ActionE::CLUB_UP, false },
                                    { KEY_DOWN, ActionE::CLUB_DOWN, false },   { KEY_LEFT, ActionE::AIM_LEFT, false },   { KEY_RIGHT, ActionE::AIM_RIGHT, false },
                                    { KEY_SPACE, ActionE::SWING, false },      { KEY_BACKSPACE, ActionE::BACK, false } };
    for ( const FixedS &f : fixed )
        if ( ( f.m_always || !taken( f.m_key ) ) && !( f.m_key == KEY_ENTER && alt ) )
            set( f.m_action, IsKeyPressed( f.m_key ), f.m_action == ActionE::BACK || f.m_action == ActionE::PAUSE ? false : IsKeyDown( f.m_key ) );
    if ( mouse && m_stroke )
    {
        // The mouse draws the club: down from where the button went down, over a quarter of the screen (less where less is left).
        const Vector2 at = GetMousePosition();
        const float   high = static_cast<float>( GetScreenHeight() );
        if ( IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) )
        {
            m_mouseHeld = true;
            m_mouseFrom = at;
            m_mouseRange = std::fmax( std::fmin( 0.26f * high, high - 6.0f - at.y ), 0.06f * high );
        }
        if ( m_mouseHeld )
        {
            in.m_stroke.m_device = StrokeDeviceE::MOUSE;
            in.m_stroke.m_held = IsMouseButtonDown( MOUSE_BUTTON_LEFT );
            in.m_stroke.m_pos = { ( at.x - m_mouseFrom.x ) / m_mouseRange, ( at.y - m_mouseFrom.y ) / m_mouseRange };
            m_mouseHeld = in.m_stroke.m_held;
        }
    }
    else
    {
        m_mouseHeld = false;
        if ( mouse && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) set( ActionE::SWING, true, false );
        if ( mouse && IsMouseButtonDown( MOUSE_BUTTON_LEFT ) ) set( ActionE::SWING, false, true );
    }
    if ( mouse && GetMouseWheelMove() > 0.0f ) set( ActionE::CLUB_UP, true, false );
    if ( mouse && GetMouseWheelMove() < 0.0f ) set( ActionE::CLUB_DOWN, true, false );
    in.m_aim = ( in.down( ActionE::AIM_RIGHT ) ? 1.0f : 0.0f ) - ( in.down( ActionE::AIM_LEFT ) ? 1.0f : 0.0f );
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
    auto padTaken = [&]( int button )
    {
        for ( int i = 0; i < N; ++i )
            if ( m_bind.m_pad[i] == button ) return true;
        return false;
    };
    for ( int i = 0; i < N; ++i )
        if ( m_bind.m_pad[i] > 0 ) btn( static_cast<ActionE>( i ), m_bind.m_pad[i] );
    // Menu defaults stay when no action took the button.
    const struct
    {
        int     m_button;
        ActionE m_action;
    } padFixed[] = { { GAMEPAD_BUTTON_RIGHT_FACE_DOWN, ActionE::SWING },   { GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, ActionE::BACK },
                     { GAMEPAD_BUTTON_MIDDLE_RIGHT, ActionE::PAUSE },      { GAMEPAD_BUTTON_LEFT_FACE_UP, ActionE::CLUB_UP },
                     { GAMEPAD_BUTTON_LEFT_FACE_DOWN, ActionE::CLUB_DOWN }, { GAMEPAD_BUTTON_LEFT_FACE_LEFT, ActionE::AIM_LEFT },
                     { GAMEPAD_BUTTON_LEFT_FACE_RIGHT, ActionE::AIM_RIGHT }, { GAMEPAD_BUTTON_RIGHT_TRIGGER_2, ActionE::SWING } };
    for ( const auto &f : padFixed )
        if ( !padTaken( f.m_button ) ) btn( f.m_action, f.m_button );
    float lx = axis( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_X ) );
    float ly = axis( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_Y ) );
    Vector2 r = { axis( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_X ) ), -axis( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_Y ) ) };
    if ( m_stroke )
    {
        // One stick swings; with SKIP held the right one moves the spin point instead.
        const bool spin = in.down( ActionE::SKIP );
        if ( in.m_stroke.m_device == StrokeDeviceE::NONE )
        {
            in.m_stroke.m_device = StrokeDeviceE::STICK;
            in.m_stroke.m_held = true;
            if ( !spin || m_strokeLeft )
                in.m_stroke.m_pos = { GetGamepadAxisMovement( pad, m_strokeLeft ? GAMEPAD_AXIS_LEFT_X : GAMEPAD_AXIS_RIGHT_X ) / 0.95f,
                                      GetGamepadAxisMovement( pad, m_strokeLeft ? GAMEPAD_AXIS_LEFT_Y : GAMEPAD_AXIS_RIGHT_Y ) / 0.95f };
        }
        if ( m_strokeLeft ) lx = spin ? 0.0f : r.x, ly = 0.0f;   // the right one aims
        if ( !spin ) r = { 0.0f, 0.0f };
    }
    if ( std::fabs( lx ) > std::fabs( in.m_aim ) ) in.m_aim = lx;
    if ( IsGamepadButtonDown( pad, m_bind.m_pad[static_cast<int>( ActionE::AIM_LEFT )] ) ) in.m_aim = -1.0f;
    if ( IsGamepadButtonDown( pad, m_bind.m_pad[static_cast<int>( ActionE::AIM_RIGHT )] ) ) in.m_aim = 1.0f;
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
