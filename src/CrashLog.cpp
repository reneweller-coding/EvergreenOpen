/**
 * @file CrashLog.cpp
 * @brief The run's log (CrashLog.h): its lines, raylib's messages, the last run's crash kept.
 * @author Rene Weller
 */
#include "CrashLog.h"
#include "Platform.h"

#include <raylib.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <mutex>
#include <string>
#include <system_error>

#ifdef __ANDROID__
#include <android/log.h>
#endif

namespace evergreen
{

namespace
{

constexpr size_t MostBytes = 512 * 1024;   ///< a warning repeated every frame must not fill the disk

std::mutex g_mutex;                  ///< the workers warn too
bool       g_open = false;           ///< logOpen() succeeded
bool       g_lastCrashed = false;    ///< logLastCrashed()
std::filesystem::path g_folder;      ///< logFolder()
size_t     g_bytes = 0;              ///< written so far

/** @brief One line with the time of day. */
void put( const char *text )
{
    const std::lock_guard<std::mutex> hold( g_mutex );
    if ( !g_open || g_bytes > MostBytes ) return;
    const std::time_t now = std::time( nullptr );
    char              line[1200];
    std::tm           t{};
#ifdef _WIN32
    localtime_s( &t, &now );
#else
    localtime_r( &now, &t );
#endif
    const int n = std::snprintf( line, sizeof( line ) - 1, "%02d:%02d:%02d %s", t.tm_hour, t.tm_min, t.tm_sec, text );
    size_t    len = n < 0 ? 0 : std::min( static_cast<size_t>( n ), sizeof( line ) - 2 );
    line[len++] = '\n';
    trapWrite( line, len );
    g_bytes += len;
    if ( g_bytes > MostBytes ) trapWrite( "(full)\n", 7 );
}

/** @brief raylib's messages: printed as raylib prints them, warnings and worse in the log too. */
void traced( int level, const char *format, va_list args )
{
    char text[1024];
    std::vsnprintf( text, sizeof( text ), format, args );
    const char *name = level == LOG_FATAL     ? "FATAL: "
                       : level == LOG_ERROR   ? "ERROR: "
                       : level == LOG_WARNING ? "WARNING: "
                       : level == LOG_INFO    ? "INFO: "
                                              : "DEBUG: ";
#ifdef __ANDROID__
    __android_log_write( level >= LOG_ERROR ? ANDROID_LOG_ERROR : level == LOG_WARNING ? ANDROID_LOG_WARN : ANDROID_LOG_INFO, "raylib", text );
#else
    std::printf( "%s%s\n", name, text );
    std::fflush( stdout );
#endif
    if ( level >= LOG_WARNING ) put( ( std::string( name ) + text ).c_str() );
    if ( level == LOG_FATAL ) std::exit( EXIT_FAILURE );   // as raylib does
}

}   // namespace

bool logOpen( const std::filesystem::path &folder )
{
    std::error_code ec;
    std::filesystem::create_directories( folder, ec );
    const std::filesystem::path file = folder / "evergreen.log", crash = folder / "crash.log";
    {
        std::ifstream in( file );
        std::string   line;
        while ( !g_lastCrashed && std::getline( in, line ) ) g_lastCrashed = line.rfind( "CRASH: ", 0 ) == 0;
    }
    if ( g_lastCrashed )
    {
        std::filesystem::remove( crash, ec );
        std::filesystem::rename( file, crash, ec );
    }
    g_open = trapOpen( file );
    if ( !g_open ) return false;
    g_folder = folder;
    trapInstall();
    SetTraceLogCallback( traced );
    const std::time_t now = std::time( nullptr );
    char              day[32] = "";
    std::strftime( day, sizeof( day ), "%Y-%m-%d", std::localtime( &now ) );
    logLine( "Evergreen Open %s, %s, %s, %d MB", EVERGREEN_VERSION, day, trapSystem().c_str(), deviceMemoryMb() );
    return true;
}

void logLine( const char *format, ... )
{
    if ( !g_open ) return;
    char    text[1024];
    va_list args;
    va_start( args, format );
    std::vsnprintf( text, sizeof( text ), format, args );
    va_end( args );
    put( text );
}

std::filesystem::path logFolder()
{
    return g_folder;
}

void logClose()
{
    logLine( "end" );
}

bool logLastCrashed()
{
    return g_lastCrashed;
}

void crashTest( double seconds )
{
    static const std::string kind = debugSwitch( "crash" );
    if ( !kind.empty() && seconds > 1.0 ) trapTest( kind );
}

}   // namespace evergreen
