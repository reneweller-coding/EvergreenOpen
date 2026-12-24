/**
 * @file CrashTrap.cpp
 * @brief The crash trap (CrashLog.h), in a file of its own: windows.h and raylib.h do not share one.
 *
 * Windows: the filter for unhandled exceptions walks the stack from the crash's context with the unwind tables; abort() and
 * the C runtime's checks come in through their handlers. Linux and Android: signal handlers on a stack of their own; the
 * default (a core file, Android's own report) follows. The handlers only use what is safe in a broken program: a fixed buffer
 * and the open file.
 *
 * @author Rene Weller
 */
#include "CrashLog.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <windows.h>

#include <csignal>
#include <crtdbg.h>
#else
#include <csignal>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <unwind.h>
#endif

namespace evergreen
{

namespace
{

constexpr int MostFrames = 48;   ///< calls written

/** @brief Text into the file, formatted in a buffer on the stack. */
template<typename... Args> void put( const char *format, Args... args )
{
    if constexpr ( sizeof...( args ) == 0 )
        trapWrite( format, std::strlen( format ) );
    else
    {
        char      line[320];
        const int n = std::snprintf( line, sizeof( line ), format, args... );
        if ( n > 0 ) trapWrite( line, std::min<size_t>( static_cast<size_t>( n ), sizeof( line ) - 1 ) );
    }
}

/** @brief The message of the C++ exception under way, if there is one. */
void putException()
{
    const std::exception_ptr e = std::current_exception();
    if ( !e ) return;
    try
    {
        std::rethrow_exception( e );
    }
    catch ( const std::exception &x )
    {
        put( "  exception: %s\n", x.what() );
    }
    catch ( ... )
    {
        put( "  exception of another kind\n" );
    }
}

#ifdef _WIN32

HANDLE        g_file = INVALID_HANDLE_VALUE;   ///< the log
volatile LONG g_once = 0;                      ///< one crash is enough
LPTOP_LEVEL_EXCEPTION_FILTER g_before = nullptr;

/** @brief One call: the module's file name and the place in it. */
void putPlace( DWORD64 pc )
{
    HMODULE m = nullptr;
    char    path[MAX_PATH] = "?";
    if ( GetModuleHandleExA( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>( pc ), &m ) )
        GetModuleFileNameA( m, path, MAX_PATH );
    const char *name = std::strrchr( path, '\\' );   // the folder holds the player's name
    put( "  %s+0x%llx\n", name ? name + 1 : path, static_cast<unsigned long long>( pc - reinterpret_cast<DWORD64>( m ) ) );
}

/** @brief The calls that led to a context. */
void putCalls( CONTEXT c )
{
#ifdef _M_X64
    for ( int k = 0; k < MostFrames && c.Rip; ++k )
    {
        putPlace( c.Rip );
        DWORD64                 base = 0, frame = 0;
        void                   *data = nullptr;
        const PRUNTIME_FUNCTION f = RtlLookupFunctionEntry( c.Rip, &base, nullptr );
        if ( f )
            RtlVirtualUnwind( UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame, nullptr );
        else   // a leaf function, or a jump into nothing: the return address lies on top
        {
            if ( IsBadReadPtr( reinterpret_cast<const void *>( c.Rsp ), 8 ) ) break;
            c.Rip = *reinterpret_cast<const DWORD64 *>( c.Rsp );
            c.Rsp += 8;
        }
    }
#else
    (void)c;
#endif
}

/** @brief abort(), a failed check of the C runtime, terminate(): from here. */
void putHere( const char *what )
{
    if ( InterlockedExchange( &g_once, 1 ) ) return;
    put( "CRASH: %s, thread %lu\n", what, GetCurrentThreadId() );
    putException();
    CONTEXT c;
    RtlCaptureContext( &c );
    putCalls( c );
}

LONG WINAPI onException( EXCEPTION_POINTERS *e )
{
    const DWORD code = e->ExceptionRecord->ExceptionCode;
    if ( code == 0xE06D7363 )   // a C++ exception nobody catches: the runtime's own filter calls terminate(), which knows its message
        return g_before ? g_before( e ) : EXCEPTION_CONTINUE_SEARCH;
    if ( !InterlockedExchange( &g_once, 1 ) )
    {
        put( "CRASH: %s 0x%08lx, thread %lu\n",
             code == EXCEPTION_ACCESS_VIOLATION ? "access violation"
             : code == EXCEPTION_STACK_OVERFLOW ? "stack overflow"
             : code == EXCEPTION_INT_DIVIDE_BY_ZERO ? "division by zero"
                                                    : "exception",
             code, GetCurrentThreadId() );
        if ( code == EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->NumberParameters >= 2 )
            put( "  %s 0x%llx\n", e->ExceptionRecord->ExceptionInformation[0] == 1 ? "writing" : e->ExceptionRecord->ExceptionInformation[0] == 8 ? "running" : "reading",
                 static_cast<unsigned long long>( e->ExceptionRecord->ExceptionInformation[1] ) );
        putCalls( *e->ContextRecord );
    }
    return EXCEPTION_CONTINUE_SEARCH;   // Windows ends the program as ever
}

#else

int                   g_file = -1;    ///< the log
volatile sig_atomic_t g_once = 0;     ///< one crash is enough
constexpr int         Signals[] = { SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL };
struct sigaction      g_before[sizeof( Signals ) / sizeof( Signals[0] )];
alignas( 16 ) char    g_stack[64 * 1024];   ///< the handlers' own: the program's may be full

/** @brief One call: the module's file name and the place in it. */
_Unwind_Reason_Code putPlace( _Unwind_Context *context, void *count )
{
    const uintptr_t pc = _Unwind_GetIP( context );
    int            &k = *static_cast<int *>( count );
    if ( !pc || k++ >= MostFrames ) return _URC_END_OF_STACK;
    Dl_info     info{};
    const bool  known = dladdr( reinterpret_cast<void *>( pc ), &info ) != 0 && info.dli_fname;
    const char *name = known ? std::strrchr( info.dli_fname, '/' ) : nullptr;   // the folder holds the player's name
    put( "  %s+0x%llx\n", !known ? "?" : name ? name + 1 : info.dli_fname,
         static_cast<unsigned long long>( pc - ( known ? reinterpret_cast<uintptr_t>( info.dli_fbase ) : 0 ) ) );
    return _URC_NO_REASON;
}

void onSignal( int s, siginfo_t *info, void * )
{
    if ( !g_once )
    {
        g_once = 1;
        const char *name = s == SIGSEGV ? "SIGSEGV" : s == SIGABRT ? "SIGABRT" : s == SIGBUS ? "SIGBUS" : s == SIGFPE ? "SIGFPE" : "SIGILL";
        put( "CRASH: %s, address 0x%llx\n", name, static_cast<unsigned long long>( reinterpret_cast<uintptr_t>( info ? info->si_addr : nullptr ) ) );
        int count = 0;
        _Unwind_Backtrace( putPlace, &count );
    }
    // What was there before: a core file, Android's report.
    for ( size_t k = 0; k < sizeof( Signals ) / sizeof( Signals[0] ); ++k )
        if ( Signals[k] == s ) sigaction( s, &g_before[k], nullptr );
    if ( s == SIGABRT || !info || info->si_code <= 0 ) raise( s );   // the others happen again on return
}

#endif

/** @brief An exception nobody catches: its message, then abort(). */
[[noreturn]] void onTerminate()
{
    putException();
    std::abort();
}

/** @brief Eats the stack. */
int deeper( int n )
{
    volatile char here[4096];
    here[0] = static_cast<char>( n );
    return n < 0 ? 0 : deeper( n + 1 ) + here[0];
}

}   // namespace

bool trapOpen( const std::filesystem::path &file )
{
#ifdef _WIN32
    g_file = CreateFileW( file.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
    return g_file != INVALID_HANDLE_VALUE;
#else
    g_file = open( file.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644 );
    return g_file >= 0;
#endif
}

void trapWrite( const char *text, size_t length )
{
#ifdef _WIN32
    DWORD done = 0;
    if ( g_file != INVALID_HANDLE_VALUE ) WriteFile( g_file, text, static_cast<DWORD>( length ), &done, nullptr );
#else
    if ( g_file >= 0 && write( g_file, text, length ) < 0 ) return;   // nowhere to say so
#endif
}

void trapInstall()
{
    std::set_terminate( onTerminate );
#ifdef _WIN32
    ULONG room = 64 * 1024;   // a full stack leaves the filter that much
    SetThreadStackGuarantee( &room );
    g_before = SetUnhandledExceptionFilter( onException );
    std::signal( SIGABRT, []( int ) { putHere( "abort" ); } );
    _set_abort_behavior( 0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT );
    _set_invalid_parameter_handler( []( const wchar_t *, const wchar_t *, const wchar_t *, unsigned, uintptr_t )
                                    {
                                        putHere( "invalid parameter" );
                                        std::abort();
                                    } );
    _set_purecall_handler( []()
                           {
                               putHere( "pure virtual call" );
                               std::abort();
                           } );
#else
    stack_t own{};
    own.ss_sp = g_stack;
    own.ss_size = sizeof( g_stack );
    sigaltstack( &own, nullptr );   // the main thread's; the workers use their own stack
    struct sigaction a{};
    a.sa_sigaction = onSignal;
    a.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset( &a.sa_mask );
    for ( size_t k = 0; k < sizeof( Signals ) / sizeof( Signals[0] ); ++k ) sigaction( Signals[k], &a, &g_before[k] );
#endif
}

void trapMessage( const std::string &text )
{
#ifdef _WIN32
    wchar_t w[1024] = L"";
    MultiByteToWideChar( CP_UTF8, 0, text.c_str(), -1, w, 1023 );
    MessageBoxW( nullptr, w, L"Evergreen Open", MB_OK | MB_ICONINFORMATION );
#else
    std::fprintf( stderr, "%s\n", text.c_str() );
#endif
}

std::string trapSystem()
{
#ifdef _WIN32
    // GetVersionEx() answers for old programs only; the registry has the build.
    wchar_t build[32] = L"?";
    DWORD   size = sizeof( build );
    RegGetValueW( HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentBuildNumber", RRF_RT_REG_SZ, nullptr, build, &size );
    std::string out = "Windows build ";
    for ( const wchar_t *c = build; *c; ++c ) out += static_cast<char>( *c );
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof( memory );
    if ( GlobalMemoryStatusEx( &memory ) ) out += ", " + std::to_string( memory.ullTotalPhys / ( 1024 * 1024 ) ) + " MB";
    return out;
#else
    utsname u{};
    if ( uname( &u ) != 0 ) return "";
    const long pages = sysconf( _SC_PHYS_PAGES ), size = sysconf( _SC_PAGE_SIZE );
    return std::string( u.sysname ) + " " + u.release + " " + u.machine + ", " + std::to_string( static_cast<long long>( pages ) * size / ( 1024 * 1024 ) ) + " MB";
#endif
}

void trapTest( const std::string &kind )
{
    if ( kind == "abort" ) std::abort();
    if ( kind == "throw" ) throw std::runtime_error( "a test" );
    if ( kind == "stack" ) std::printf( "%d\n", deeper( 0 ) );
    volatile int *volatile nowhere = nullptr;   // both volatile: gcc drops the write otherwise
    *nowhere = 1;
}

}   // namespace evergreen
