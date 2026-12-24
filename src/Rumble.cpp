/**
 * @file Rumble.cpp
 * @brief The rumble by platform (see Rumble.h). raylib's header stays out: its names clash with windows.h.
 * @author Rene Weller
 */
#include "Rumble.h"

#include <algorithm>

#if defined( _WIN32 )
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#elif defined( __linux__ ) && !defined( __ANDROID__ )
  #include <chrono>
  #include <cstdint>
  #include <cstdio>
  #include <fcntl.h>
  #include <linux/input.h>
  #include <sys/ioctl.h>
  #include <unistd.h>
#endif

namespace evergreen
{

namespace
{

float g_left = 0.0f;   ///< seconds the motors still run

#if defined( _WIN32 )

/** @brief XInput's own layouts (its header would only be needed for these). */
struct XPadS
{
    WORD  m_buttons;
    BYTE  m_leftTrigger, m_rightTrigger;
    SHORT m_axes[4];
};
struct XStateS
{
    DWORD m_packet;
    XPadS m_pad;
};
struct XMotorsS
{
    WORD m_low, m_high;
};
using XGetState = DWORD( WINAPI * )( DWORD, XStateS * );
using XSetState = DWORD( WINAPI * )( DWORD, XMotorsS * );

/** @brief The library, loaded with the first rumble, and the gamepad found in it. */
struct XInputS
{
    XGetState m_get = nullptr;
    XSetState m_set = nullptr;
    int       m_slot = -1;   ///< the gamepad (0..3), -1: not found yet
    ULONGLONG m_next = 0;    ///< not looked for again before this (ms)

    XInputS()
    {
        for ( const wchar_t *name : { L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll" } )
            if ( const HMODULE lib = LoadLibraryExW( name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32 ) )
            {
                m_get =
                    reinterpret_cast<XGetState>( reinterpret_cast<void *>( GetProcAddress( lib, "XInputGetState" ) ) );
                m_set =
                    reinterpret_cast<XSetState>( reinterpret_cast<void *>( GetProcAddress( lib, "XInputSetState" ) ) );
                if ( m_get && m_set ) break;
            }
    }

    /** @brief Sets the motors of the first gamepad that is there. */
    void set( float low, float high )
    {
        if ( !m_get || !m_set ) return;
        XMotorsS m = { static_cast<WORD>( low * 65535.0f ), static_cast<WORD>( high * 65535.0f ) };
        if ( m_slot >= 0 && m_set( static_cast<DWORD>( m_slot ), &m ) == ERROR_SUCCESS ) return;
        m_slot = -1;
        if ( low + high <= 0.0f || GetTickCount64() < m_next ) return;
        m_next = GetTickCount64() + 10000;
        for ( DWORD i = 0; i < 4; ++i )   // asking an empty slot takes a moment: only when the known one is gone
        {
            XStateS s{};
            if ( m_get( i, &s ) != ERROR_SUCCESS ) continue;
            m_slot = static_cast<int>( i );
            m_set( i, &m );
            return;
        }
    }
};

void motors( float low, float high, float seconds )
{
    (void)seconds;
    static XInputS x;
    x.set( low, high );
}

#elif defined( __linux__ ) && !defined( __ANDROID__ )

/** @brief The first gamepad among /dev/input/event* whose motors may be used. */
struct EvdevS
{
    int m_file = -1;
    int m_effect = -1;   ///< the effect kept in the device

    ~EvdevS() { close(); }

    void close()
    {
        if ( m_file >= 0 ) ::close( m_file );
        m_file = m_effect = -1;
    }

    bool find()
    {
        for ( int i = 0; i < 64; ++i )
        {
            char path[32];
            std::snprintf( path, sizeof( path ), "/dev/input/event%d", i );
            const int f = ::open( path, O_RDWR | O_NONBLOCK | O_CLOEXEC );
            if ( f < 0 ) continue;
            uint8_t    ff[FF_MAX / 8 + 1] = {}, keys[KEY_MAX / 8 + 1] = {};
            const bool ok = ioctl( f, EVIOCGBIT( EV_FF, sizeof( ff ) ), ff ) >= 0 &&
                            ioctl( f, EVIOCGBIT( EV_KEY, sizeof( keys ) ), keys ) >= 0 &&
                            ( ff[FF_RUMBLE / 8] >> ( FF_RUMBLE % 8 ) & 1 ) != 0 &&
                            ( keys[BTN_SOUTH / 8] >> ( BTN_SOUTH % 8 ) & 1 ) != 0;
            if ( ok )
            {
                m_file = f;
                return true;
            }
            ::close( f );
        }
        return false;
    }

    bool play( float low, float high, float seconds )
    {
        ff_effect e{};
        e.type = FF_RUMBLE;
        e.id = static_cast<int16_t>( m_effect );
        e.replay.length = static_cast<uint16_t>( seconds * 1000.0f );   // the kernel stops it by itself
        e.u.rumble.strong_magnitude = static_cast<uint16_t>( low * 65535.0f );
        e.u.rumble.weak_magnitude = static_cast<uint16_t>( high * 65535.0f );
        if ( ioctl( m_file, EVIOCSFF, &e ) < 0 ) return false;
        m_effect = e.id;
        input_event go{};
        go.type = EV_FF;
        go.code = static_cast<uint16_t>( m_effect );
        go.value = low + high > 0.0f ? 1 : 0;
        return ::write( m_file, &go, sizeof( go ) ) == static_cast<ssize_t>( sizeof( go ) );
    }
};

void motors( float low, float high, float seconds )
{
    static EvdevS                                dev;
    static std::chrono::steady_clock::time_point next{};   // not looked for again before this
    if ( dev.m_file < 0 )
    {
        const auto now = std::chrono::steady_clock::now();
        if ( low + high <= 0.0f || now < next ) return;
        next = now + std::chrono::seconds( 10 );
        if ( !dev.find() ) return;
    }
    if ( dev.play( low, high, seconds ) ) return;
    dev.close();   // unplugged: another one next time
}

#else

void motors( float, float, float ) {}

#endif

}   // namespace

void rumblePlay( float low, float high, float seconds )
{
    low = std::clamp( low, 0.0f, 1.0f ), high = std::clamp( high, 0.0f, 1.0f );
    if ( seconds <= 0.0f || low + high <= 0.0f ) return;
    g_left = std::min( seconds, 1.0f );
    motors( low, high, g_left );
}

void rumbleUpdate( float dt )
{
    if ( g_left > 0.0f && g_left <= dt )
        rumbleStop();
    else if ( g_left > 0.0f )
        g_left -= dt;
}

void rumbleStop()
{
    if ( g_left <= 0.0f ) return;   // nothing runs: the library is not even loaded
    g_left = 0.0f;
    motors( 0.0f, 0.0f, 0.0f );
}

}   // namespace evergreen
