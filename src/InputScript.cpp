/**
 * @file InputScript.cpp
 * @brief The test runs' player (InputScript.h).
 * @author Rene Weller
 */
#include "InputScript.h"

#include "Feasts.h"
#include "Game.h"

#include <raylib.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace evergreen
{

namespace
{

const char *const Screens[] = { "TITLE", "INTRO", "AIM", "SWING", "FLIGHT", "RESULT", "HOLE_DONE", "SCORECARD", "PAUSE", "CHOICE" };   ///< ScreenE's names

/** @return the raylib key of a name, or 0 */
int keyOf( const std::string &name )
{
    static const struct
    {
        const char *m_name;
        int         m_key;
    } names[] = { { "up", KEY_UP },       { "down", KEY_DOWN },       { "left", KEY_LEFT },     { "right", KEY_RIGHT },         { "enter", KEY_ENTER },
                  { "esc", KEY_ESCAPE },  { "space", KEY_SPACE },     { "tab", KEY_TAB },       { "backspace", KEY_BACKSPACE }, { "f12", KEY_F12 },
                  { "shift", KEY_LEFT_SHIFT } };
    for ( const auto &n : names )
        if ( name == n.m_name ) return n.m_key;
    if ( name.size() == 1 && std::isalnum( static_cast<unsigned char>( name[0] ) ) ) return std::toupper( static_cast<unsigned char>( name[0] ) );
    return 0;
}

/** @brief Hands raylib an input event as if from a device. */
void feed( int type, int a = 0, int b = 0, int c = 0 )
{
    AutomationEvent e{};
    e.type = static_cast<unsigned>( type );
    e.params[0] = a, e.params[1] = b, e.params[2] = c;
    PlayAutomationEvent( e );
}

// raylib's AutomationEventType (rcore.c keeps it to itself).
constexpr int KeyUp = 1, KeyDown = 2, MouseUp = 5, MouseDown = 6, MousePosition = 7, PadConnect = 9, PadUp = 11, PadDown = 12, PadAxis = 13;

/** @return an axis' value in full ranges of the drawn swing (Input.cpp) as the event wants it */
int padValue( float v )
{
    return static_cast<int>( std::clamp( v * 0.95f, -1.0f, 1.0f ) * 32767.0f );
}

}   // namespace

bool InputScript::load( const std::string &spec, const std::string &out )
{
    m_out = out.empty() ? dataDir() : out;
    std::string   text = spec;
    std::ifstream in( spec );
    if ( in )
    {
        std::ostringstream o;
        o << in.rdbuf();
        text = o.str();
    }
    static const char *const known[] = { "key", "hold", "goto", "choose", "page", "expect", "rows", "wait", "until", "swing", "draw", "pad", "stick", "play", "tap", "drag", "set", "shot", "dump", "quit" };
    std::istringstream lines( text );
    std::string        line;
    int                number = 0;
    while ( std::getline( lines, line ) )
    {
        ++number;
        line = line.substr( 0, line.find( '#' ) );
        std::istringstream parts( line );
        std::string        part;
        while ( std::getline( parts, part, ';' ) )
        {
            std::istringstream words( part );
            StepS              s;
            s.m_line = number;
            if ( !( words >> s.m_name ) ) continue;
            std::getline( words >> std::ws, s.m_text );
            while ( !s.m_text.empty() && std::isspace( static_cast<unsigned char>( s.m_text.back() ) ) ) s.m_text.pop_back();
            if ( std::find( std::begin( known ), std::end( known ), s.m_name ) == std::end( known ) )
            {
                std::fprintf( stderr, "script line %d: unknown command \"%s\"\n", number, s.m_name.c_str() );
                return false;
            }
            m_steps.push_back( s );
        }
    }
    return !m_steps.empty();
}

void InputScript::press( int key, int frames )
{
    feed( KeyDown, key );
    m_downKey = key;
    m_downFor = frames;
}

void InputScript::fail( const std::string &why )
{
    const StepS &s = m_steps[std::min( m_at, m_steps.size() - 1 )];
    std::printf( "SCRIPT FAIL line %d \"%s %s\": %s\n", s.m_line, s.m_name.c_str(), s.m_text.c_str(), why.c_str() );
    std::fflush( stdout );
    m_failed = m_done = true;
}

void InputScript::next( int idle )
{
    ++m_at;
    m_phase = 0;
    m_idle = idle;
}

void InputScript::letGo()
{
    if ( !m_pad ) return feed( MouseUp, MOUSE_BUTTON_LEFT );
    for ( int a = GAMEPAD_AXIS_LEFT_X; a <= GAMEPAD_AXIS_RIGHT_Y; ++a ) feed( PadAxis, 0, a, 0 );
}

bool InputScript::drawStep( Game &g, float power, float side, float through )
{
    // A hand's movement (SwingStick.h) with the mouse, or with --touch the finger on the swing button.
    if ( g.m_screen != ScreenE::AIM && g.m_screen != ScreenE::SWING )
    {
        if ( m_strokeTime >= 0.0f ) letGo();
        m_strokeTime = -1.0f;
        return true;
    }
    if ( m_strokeTime < 0.0f )
    {
        if ( m_phase++ % 30 != 20 || !g.m_swing.m_draws ) return false;
        m_strokeFrom = { 0.6f * static_cast<float>( GetScreenWidth() ), 0.5f * static_cast<float>( GetScreenHeight() ) };
        for ( const TouchControlS &c : g.m_touch.controls() )
            if ( c.m_id == ControlE::SWING ) m_strokeFrom = c.m_centre;
        m_curve = StrokeCurveS{};
        const float mark = g.m_meter.recommend();
        m_curve.m_power = power > 0.0f ? power : mark > 0.0f ? std::min( mark, 1.0f ) : 0.9f;
        m_curve.m_side = side;
        m_curve.m_through = through > 0.0f ? through : 0.34f;
        if ( through == 0.0f ) m_curve.m_through = 3.0f;
        m_strokeTime = 0.0f;
        if ( m_pad ) return false;
        feed( MousePosition, static_cast<int>( m_strokeFrom.x ), static_cast<int>( m_strokeFrom.y ) );
        feed( MouseDown, MOUSE_BUTTON_LEFT );
        return false;
    }
    m_strokeTime += 1.0f / 60.0f;
    const Vector2 p = strokeCurveAt( m_curve, m_strokeTime );
    if ( m_pad )
    {
        const bool left = g.m_settings.m_swingMode == static_cast<int>( SwingModeE::DRAW_LEFT );
        feed( PadAxis, 0, left ? GAMEPAD_AXIS_LEFT_X : GAMEPAD_AXIS_RIGHT_X, padValue( p.x ) );
        feed( PadAxis, 0, left ? GAMEPAD_AXIS_LEFT_Y : GAMEPAD_AXIS_RIGHT_Y, padValue( p.y ) );
    }
    const float   range = g.m_touch.enabled() ? g.m_touch.strokeRange() : g.m_input.strokeRange();
    if ( !m_pad ) feed( MousePosition, static_cast<int>( std::lround( m_strokeFrom.x + p.x * range ) ), static_cast<int>( std::lround( m_strokeFrom.y + p.y * range ) ) );
    if ( m_strokeTime > strokeCurveLength( m_curve ) + 0.1f )
    {
        letGo();
        m_strokeTime = -1.0f;
        return true;
    }
    return false;
}

bool InputScript::swingStep( Game &g )
{
    if ( g.m_settings.m_swingMode != static_cast<int>( SwingModeE::CLICK ) ) return drawStep( g, 0.0f, 0.0f, -1.0f );
    // The meter is read, the clicks are keys: the first at once, the second at the mark, the third at the line.
    const SwingMeter &m = g.m_meter;
    if ( g.m_screen == ScreenE::AIM )
    {
        if ( m_phase++ % 30 == 10 ) press( KEY_SPACE );
        return false;
    }
    if ( g.m_screen != ScreenE::SWING ) return true;
    if ( m.state() == SwingMeter::StateE::RISING )
    {
        const float want = m.recommend() > 0.0f ? std::min( m.recommend(), 0.995f ) : 0.9f;
        if ( m.marker() >= want - 0.004f ) press( KEY_SPACE );
    }
    else if ( m.state() == SwingMeter::StateE::FALLING && m.marker() <= 0.01f )
        press( KEY_SPACE );
    return false;
}

void InputScript::step( Game &g )
{
    if ( m_pad ) feed( PadConnect, 0 );   // the window's own look at the gamepads takes it away every frame
    if ( m_downKey != 0 && --m_downFor < 0 )
    {
        feed( KeyUp, m_downKey );
        m_downKey = 0;
        return;
    }
    if ( m_done || m_downKey != 0 || !g.m_scriptShot.empty() ) return;
    if ( m_idle > 0 )
    {
        --m_idle;
        return;
    }
    if ( m_at >= m_steps.size() )
    {
        g.m_quit = m_done = true;
        return;
    }
    const StepS       &s = m_steps[m_at];
    std::istringstream args( s.m_text );
    if ( m_phase == 0 )
    {
        std::printf( "SCRIPT %.1f s: %s %s\n", g.m_time, s.m_name.c_str(), s.m_text.c_str() );
        std::fflush( stdout );
    }
    const auto rows = [&]() { return g.m_menuUi.rowTexts( g.menuEnv() ); };
    if ( s.m_name == "key" || s.m_name == "hold" )
    {
        std::string name;
        float       n = 1.0f;
        args >> name >> n;
        const int key = keyOf( name );
        if ( key == 0 ) return fail( "no such key" );
        if ( s.m_name == "hold" )
        {
            press( key, std::max( 1, static_cast<int>( n * 60.0f ) ) );
            return next();
        }
        press( key );
        m_idle = 4;
        if ( ++m_phase >= static_cast<int>( n ) ) next();
    }
    else if ( s.m_name == "goto" || s.m_name == "choose" )
    {
        const std::vector<std::string> r = rows();
        const int                      at = g.m_menuUi.selected();
        if ( at >= 0 && at < static_cast<int>( r.size() ) && r[at].find( s.m_text ) != std::string::npos )
        {
            if ( s.m_name == "choose" ) press( KEY_ENTER );
            return next( 12 );
        }
        if ( ++m_phase > static_cast<int>( r.size() ) + 2 ) return fail( "no such row on this page" );
        press( KEY_DOWN );
        m_idle = 3;
    }
    else if ( s.m_name == "page" )
    {
        if ( !g.m_menuUi.isOpen() || g.m_menuUi.page() != pageFromName( s.m_text, nullptr ) )
            return fail( "page " + std::to_string( static_cast<int>( g.m_menuUi.page() ) ) + " is on top" );
        next( 0 );
    }
    else if ( s.m_name == "expect" )
    {
        bool found = g.m_menuUi.saveNote().find( s.m_text ) != std::string::npos;
        for ( const std::string &r : rows() ) found = found || r.find( s.m_text ) != std::string::npos;
        if ( !found ) return fail( "not on the page; the message says \"" + g.m_menuUi.saveNote() + "\"" );
        next( 0 );
    }
    else if ( s.m_name == "rows" )
    {
        const std::vector<std::string> r = rows();
        for ( size_t i = 0; i < r.size(); ++i ) std::printf( "  %s %s\n", static_cast<int>( i ) == g.m_menuUi.selected() ? ">" : " ", r[i].c_str() );
        if ( !g.m_menuUi.saveNote().empty() ) std::printf( "  message: %s\n", g.m_menuUi.saveNote().c_str() );
        next( 0 );
    }
    else if ( s.m_name == "wait" ) next( static_cast<int>( std::atof( s.m_text.c_str() ) * 60.0 ) );
    else if ( s.m_name == "until" )
    {
        std::string screen;
        float       limit = 30.0f;
        args >> screen >> limit;
        if ( screen == Screens[static_cast<int>( g.m_screen )] ) return next( 2 );
        if ( ++m_phase > static_cast<int>( limit * 60.0f ) ) return fail( std::string( "still on " ) + Screens[static_cast<int>( g.m_screen )] );
    }
    else if ( s.m_name == "swing" )
    {
        if ( swingStep( g ) ) next( 2 );
    }
    else if ( s.m_name == "draw" )
    {
        std::vector<float> v;
        for ( float x = 0.0f; args >> x; ) v.push_back( x );
        if ( drawStep( g, !v.empty() ? v[0] : 0.0f, v.size() > 1 ? v[1] : 0.0f, v.size() > 2 ? v[2] : -1.0f ) ) next( 2 );
    }
    else if ( s.m_name == "pad" )
    {
        m_pad = s.m_text != "off";
        next( 2 );
    }
    else if ( s.m_name == "stick" )
    {
        float       x = 0.0f, y = 0.0f, seconds = 0.5f;
        std::string with;
        args >> x >> y >> seconds >> with;
        const bool over = ++m_phase > static_cast<int>( seconds * 60.0f );
        feed( PadAxis, 0, GAMEPAD_AXIS_RIGHT_X, over ? 0 : padValue( x ) );
        feed( PadAxis, 0, GAMEPAD_AXIS_RIGHT_Y, over ? 0 : padValue( y ) );
        feed( with == "lb" && !over ? PadDown : PadUp, 0, GAMEPAD_BUTTON_LEFT_TRIGGER_1 );
        if ( over ) next( 2 );
    }
    else if ( s.m_name == "play" )
    {
        if ( m_holesLeft < 0 ) m_holesLeft = std::max( 1, std::atoi( s.m_text.c_str() ) );
        if ( ( g.m_screen == ScreenE::AIM || g.m_screen == ScreenE::SWING ) && !g.computerTurn() ) (void)swingStep( g );
        else if ( g.m_screen == ScreenE::CHOICE ) { if ( m_phase++ % 30 == 25 && g.m_screenTime > 0.6f ) press( KEY_SPACE ); }   // the ball proposed
        else m_phase = std::max( m_phase, 1 );
        if ( m_strokeTime >= 0.0f && g.m_screen != ScreenE::AIM && g.m_screen != ScreenE::SWING ) (void)drawStep( g, 0.0f, 0.0f, -1.0f );   // it struck: let go
        if ( g.m_screen == ScreenE::INTRO && g.m_screenTime > 0.4f ) press( KEY_X );
        if ( g.m_screen == ScreenE::HOLE_DONE && g.m_screenTime > 1.5f )
        {
            if ( m_holesLeft > 1 || feastFinaleTime() < 0.0f ) press( KEY_SPACE );   // New Year's fireworks are left to the script
            if ( --m_holesLeft == 0 )
            {
                m_holesLeft = -1;
                return next( 30 );
            }
            m_idle = 20;
        }
    }
    else if ( s.m_name == "tap" || s.m_name == "drag" )
    {
        int x = 0, y = 0, x2 = 0, y2 = 0;
        args >> x >> y;
        x2 = x, y2 = y;
        args >> x2 >> y2;
        const int frames = s.m_name == "tap" ? 4 : 24;
        if ( m_phase <= frames )
        {
            const float f = static_cast<float>( m_phase ) / static_cast<float>( frames );
            feed( MousePosition, x + static_cast<int>( f * ( x2 - x ) ), y + static_cast<int>( f * ( y2 - y ) ) );
            if ( m_phase == 1 ) feed( MouseDown, MOUSE_BUTTON_LEFT );
            ++m_phase;
            return;
        }
        feed( MouseUp, MOUSE_BUTTON_LEFT );
        next( 12 );
    }
    else if ( s.m_name == "set" )
    {
        std::stringstream io;
        writeSettings( io, g.m_settings );
        io << s.m_text << "\n";
        SettingsS fresh;
        readSettings( io, fresh );
        g.m_settings = fresh;
        next( 0 );
    }
    else if ( s.m_name == "shot" )
    {
        g.m_scriptShot = m_out + "/" + s.m_text + ".png";   // Game::takeScreenshot() at the end of the next drawn frame
        next( 1 );
    }
    else if ( s.m_name == "dump" )
    {
        std::ofstream o( m_out + "/" + s.m_text + ".ini" );
        writeSettings( o, g.m_settings );
        if ( !o ) return fail( "cannot write" );
        next( 0 );
    }
    else if ( s.m_name == "quit" ) g.m_quit = m_done = true;
}

}   // namespace evergreen
