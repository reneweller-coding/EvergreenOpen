/**
 * @file Bench.cpp
 * @brief --bench: GPU timestamps between the frame's passes, CPU times, the start's moments.
 * @author Rene Weller
 */
#include "Bench.h"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "Platform.h"

namespace evergreen
{

namespace
{

using ClockT = std::chrono::steady_clock;

const ClockT::time_point g_t0 = ClockT::now();   ///< about when the program started (static initialisation)

constexpr int Marks = static_cast<int>( BenchMarkE::COUNT );
constexpr int Ring = 4;   ///< frames in flight before a frame's queries are read

bool                                         g_on = false;
std::vector<std::pair<std::string, double>>  g_startup;   ///< (what, seconds since the start)
double                                       g_cpu[Marks] = {};   ///< this frame's CPU times of the marks
bool                                         g_marked[Marks] = {};
double                                       g_lastEnd = 0.0;      ///< the previous frame's end (CPU)
std::vector<float>                           g_gpu[Marks];         ///< per pass (index = the mark that ends it), ms
std::vector<float>                           g_gpuFrame;           ///< START .. HUD on the GPU, ms
std::vector<float>                           g_cpuUpdate, g_cpuDraw, g_cpuSwap;   ///< ms

/** @brief A frame somebody would see as a hitch. */
struct SlowS
{
    double m_at;                          ///< seconds since the start
    float  m_update, m_draw, m_swap;      ///< where the time went, ms
};
std::vector<SlowS> g_slow;                ///< the frames of more than SlowMs
constexpr float    SlowMs = 20.0f;
/** @brief A frame that kept the graphics card longer than SlowMs. */
struct SlowGpuS
{
    double m_at;                ///< when its times came back (a few frames later), seconds since the start
    float  m_pass[Marks];       ///< per pass, ms
};
std::vector<SlowGpuS> g_slowGpu;
// GL 3.3's timestamp queries (not in GLES 3.0: there the GPU columns stay empty).
using GenQueriesF = void ( * )( int, unsigned * );
using QueryCounterF = void ( * )( unsigned, unsigned );
using GetQueryObjectivF = void ( * )( unsigned, unsigned, int * );
using GetQueryObjectui64vF = void ( * )( unsigned, unsigned, unsigned long long * );
GenQueriesF          g_glGenQueries = nullptr;
QueryCounterF        g_glQueryCounter = nullptr;
GetQueryObjectivF    g_glGetQueryObjectiv = nullptr;
GetQueryObjectui64vF g_glGetQueryObjectui64v = nullptr;
unsigned g_query[Ring][Marks] = {};
bool     g_used[Ring][Marks] = {};
bool     g_pending[Ring] = {};
int      g_slot = 0;
bool     g_gpuOk = false;

/** @return seconds since the start */
double now()
{
    return std::chrono::duration<double>( ClockT::now() - g_t0 ).count();
}

/** @brief Reads a finished frame's timestamps into the pass lists. */
void collect( int slot )
{
    if ( !g_pending[slot] ) return;
    g_pending[slot] = false;
    unsigned long long t[Marks] = {};
    bool               have[Marks] = {};
    for ( int m = 0; m < Marks; ++m )
    {
        if ( !g_used[slot][m] ) continue;
        int ready = 0;
        g_glGetQueryObjectiv( g_query[slot][m], 0x8867 /* GL_QUERY_RESULT_AVAILABLE */, &ready );
        if ( !ready ) return;   // too slow a driver: the frame is left out
        g_glGetQueryObjectui64v( g_query[slot][m], 0x8866 /* GL_QUERY_RESULT */, &t[m] );
        have[m] = true;
    }
    if ( !have[0] || !have[Marks - 1] ) return;
    unsigned long long last = t[0];
    for ( int m = 1; m < Marks; ++m )
    {
        // A pass that was not marked this frame took no time.
        const unsigned long long at = have[m] ? std::max( t[m], last ) : last;
        g_gpu[m].push_back( static_cast<float>( ( at - last ) * 1e-6 ) );
        last = at;
    }
    g_gpuFrame.push_back( static_cast<float>( ( t[Marks - 1] - t[0] ) * 1e-6 ) );
    if ( g_gpuFrame.back() > SlowMs )
    {
        SlowGpuS s = { now(), {} };
        for ( int m = 1; m < Marks; ++m ) s.m_pass[m] = g_gpu[m].back();
        g_slowGpu.push_back( s );
    }
}

/** @return the mean and the 95 % value of a list in ms (the mean: passes that skip frames still add up to the frame) */
std::pair<float, float> stats( std::vector<float> v )
{
    if ( v.empty() ) return { 0.0f, 0.0f };
    std::sort( v.begin(), v.end() );
    double sum = 0.0;
    for ( float x : v ) sum += x;
    return { static_cast<float>( sum / v.size() ), v[std::min( v.size() - 1, v.size() * 95 / 100 )] };
}

}   // namespace

void benchEnable()
{
    g_on = true;
    g_glGenQueries = reinterpret_cast<GenQueriesF>( glFunction( "glGenQueries" ) );
    g_glQueryCounter = reinterpret_cast<QueryCounterF>( glFunction( "glQueryCounter" ) );
    g_glGetQueryObjectiv = reinterpret_cast<GetQueryObjectivF>( glFunction( "glGetQueryObjectiv" ) );
    g_glGetQueryObjectui64v = reinterpret_cast<GetQueryObjectui64vF>( glFunction( "glGetQueryObjectui64v" ) );
    g_gpuOk = g_glGenQueries && g_glQueryCounter && g_glGetQueryObjectiv && g_glGetQueryObjectui64v;
    if ( g_gpuOk )
        for ( auto &q : g_query ) g_glGenQueries( Marks, q );
}

bool benchOn()
{
    return g_on;
}

void benchMark( BenchMarkE mark )
{
    if ( !g_on ) return;
    const int m = static_cast<int>( mark );
    rlDrawRenderBatchActive();
    g_cpu[m] = now();
    g_marked[m] = true;
    if ( g_gpuOk )
    {
        g_glQueryCounter( g_query[g_slot][m], 0x8E28 /* GL_TIMESTAMP */ );
        g_used[g_slot][m] = true;
    }
}

void benchFrameEnd()
{
    if ( !g_on ) return;
    const double end = now();
    if ( g_marked[0] && g_marked[Marks - 1] && g_lastEnd > 0.0 )
    {
        g_cpuUpdate.push_back( static_cast<float>( ( g_cpu[0] - g_lastEnd ) * 1000.0 ) );
        g_cpuDraw.push_back( static_cast<float>( ( g_cpu[Marks - 1] - g_cpu[0] ) * 1000.0 ) );
        g_cpuSwap.push_back( static_cast<float>( ( end - g_cpu[Marks - 1] ) * 1000.0 ) );
        if ( ( end - g_lastEnd ) * 1000.0 > SlowMs ) g_slow.push_back( { end, g_cpuUpdate.back(), g_cpuDraw.back(), g_cpuSwap.back() } );
    }
    g_lastEnd = end;
    std::fill( std::begin( g_marked ), std::end( g_marked ), false );
    if ( g_gpuOk )
    {
        g_pending[g_slot] = true;
        g_slot = ( g_slot + 1 ) % Ring;
        collect( g_slot );   // the oldest frame in the ring, Ring - 1 frames ago
        std::fill( std::begin( g_used[g_slot] ), std::end( g_used[g_slot] ), false );
    }
}

void benchStartup( const char *what )
{
    if ( !g_on ) return;
    for ( const auto &s : g_startup )
        if ( s.first == what ) return;
    g_startup.emplace_back( what, now() );
}

void benchReport( std::FILE *out )
{
    if ( !g_on ) return;
    static const char *const names[Marks] = { "update", "shadow", "reflect", "scene", "post", "hud" };
    if ( !g_gpuFrame.empty() )
    {
        std::fprintf( out, "bench gpu (mean / 95%% ms, %d frames):", static_cast<int>( g_gpuFrame.size() ) );
        for ( int m = 1; m < Marks; ++m )
        {
            const auto s = stats( g_gpu[m] );
            std::fprintf( out, " %s %.2f/%.2f", names[m], s.first, s.second );
        }
        const auto f = stats( g_gpuFrame );
        std::fprintf( out, " | frame %.2f/%.2f\n", f.first, f.second );
    }
    if ( !g_cpuDraw.empty() )
    {
        const auto u = stats( g_cpuUpdate ), d = stats( g_cpuDraw ), s = stats( g_cpuSwap );
        std::fprintf( out, "bench cpu (mean / 95%% ms): update %.2f/%.2f draw %.2f/%.2f swap %.2f/%.2f\n", u.first, u.second, d.first,
                      d.second, s.first, s.second );
    }
    if ( !g_slow.empty() )
    {
        // The hitches: when, and update + draw + swap (the driver's and the graphics card's share lies in the swap).
        std::fprintf( out, "bench slow (%d frames over %.0f ms):", static_cast<int>( g_slow.size() ), SlowMs );
        for ( size_t i = 0; i < std::min<size_t>( g_slow.size(), 12 ); ++i )
            std::fprintf( out, " %.2f s %.0f+%.0f+%.0f", g_slow[i].m_at, g_slow[i].m_update, g_slow[i].m_draw, g_slow[i].m_swap );
        std::fprintf( out, "\n" );
    }
    if ( !g_slowGpu.empty() )
    {
        std::fprintf( out, "bench slow gpu (%d; shadow+reflect+scene+post+hud ms):", static_cast<int>( g_slowGpu.size() ) );
        for ( size_t i = 0; i < std::min<size_t>( g_slowGpu.size(), 12 ); ++i )
        {
            std::fprintf( out, " %.2f s ", g_slowGpu[i].m_at );
            for ( int m = 1; m < Marks; ++m ) std::fprintf( out, "%s%.0f", m > 1 ? "+" : "", g_slowGpu[i].m_pass[m] );
        }
        std::fprintf( out, "\n" );
    }
    if ( !g_startup.empty() )
    {
        std::fprintf( out, "bench start (s):" );
        for ( const auto &s : g_startup ) std::fprintf( out, " %s %.3f", s.first.c_str(), s.second );
        std::fprintf( out, "\n" );
    }
    std::fflush( out );
}

}   // namespace evergreen
