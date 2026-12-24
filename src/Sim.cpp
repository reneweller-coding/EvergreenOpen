/**
 * @file Sim.cpp
 * @brief The suite registry and the runner.
 * @author Rene Weller
 */
#include "Sim.h"

#include "Terrain.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <utility>
#include <vector>

namespace evergreen
{

namespace
{

/** @return the registered suites */
std::vector<std::pair<std::string, SimSuiteFn>> &suites()
{
    static std::vector<std::pair<std::string, SimSuiteFn>> s;
    return s;
}

}   // namespace

void SimLog::check( bool ok, const char *fmt, ... )
{
    ++m_checks;
    if ( !ok ) ++m_failures;
    char    buf[512];
    va_list args;
    va_start( args, fmt );
    std::vsnprintf( buf, sizeof( buf ), fmt, args );
    va_end( args );
    std::printf( "  %s  %s\n", ok ? "ok  " : "FAIL", buf );
    std::fflush( stdout );
}

void SimLog::info( const char *fmt, ... )
{
    char    buf[512];
    va_list args;
    va_start( args, fmt );
    std::vsnprintf( buf, sizeof( buf ), fmt, args );
    va_end( args );
    std::printf( "        %s\n", buf );
    std::fflush( stdout );
}

SimSuiteRegistrarS::SimSuiteRegistrarS( const char *name, SimSuiteFn fn )
{
    suites().emplace_back( name, fn );
}

bool simCourse( int course )
{
    const char *e = std::getenv( "EVERGREEN_SIM_COURSES" );
    if ( !e || !*e ) return true;
    std::stringstream ss( e );
    std::string       item;
    while ( std::getline( ss, item, ',' ) )
        if ( !item.empty() && std::atoi( item.c_str() ) == course ) return true;
    return false;
}

int runSimulation( bool check, const std::string &suite, unsigned seed )
{
    Terrain::buildThreads( 1 );   // the suites run side by side as processes
    int failures = 0, ran = 0;
    for ( const auto &[name, fn] : suites() )
    {
        if ( !suite.empty() && suite != name ) continue;
        std::printf( "suite %s\n", name.c_str() );
        const auto t0 = std::chrono::steady_clock::now();
        SimLog     log;
        fn( log, seed );
        const double s = std::chrono::duration<double>( std::chrono::steady_clock::now() - t0 ).count();
        std::printf( "suite %s: %d checks, %d failed (%.1f s)\n", name.c_str(), log.checks(), log.failures(), s );
        failures += log.failures();
        ++ran;
    }
    if ( ran == 0 )
    {
        std::printf( "no suite called '%s'\n", suite.c_str() );
        return 2;
    }
    std::fflush( stdout );
    return check && failures > 0 ? 1 : 0;
}

}   // namespace evergreen
