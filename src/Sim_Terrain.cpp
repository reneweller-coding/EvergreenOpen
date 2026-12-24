/**
 * @file Sim_Terrain.cpp
 * @brief The suite "terrain": a hole's ground is the same to the bit however many threads build it; how long it takes.
 * @author Rene Weller
 */
#include "Course.h"
#include "Sim.h"
#include "Terrain.h"

#include <chrono>

namespace evergreen
{

namespace
{

/** @brief Builds one hole of every course and one whole course. @return their numbers together, and the time */
unsigned long long buildSome( int threads, int &holes, double &seconds )
{
    Terrain::buildThreads( threads );
    const auto         t0 = std::chrono::steady_clock::now();
    unsigned long long sum = 0;
    holes = 0;
    for ( int c = 0; c < courseCount(); ++c )
        for ( size_t h = 0; h < course( c ).m_holes.size(); h += c == 1 ? 1 : 5 )
        {
            Terrain t;
            t.build( course( c ).m_holes[h] );
            sum = sum * 31ull + t.fingerprint();
            ++holes;
        }
    Terrain::buildThreads( 1 );
    seconds = std::chrono::duration<double>( std::chrono::steady_clock::now() - t0 ).count();
    return sum;
}

void terrainSuite( SimLog &log, unsigned )
{
    int                      holes = 0;
    double                   s = 0.0;
    const unsigned long long one = buildSome( 1, holes, s );
    log.info( "one thread: %d holes, %.0f ms each, fingerprint %016llx", holes, 1000.0 * s / holes, one );
    for ( int threads : { 3, 4 } )
    {
        const unsigned long long many = buildSome( threads, holes, s );
        log.check( many == one, "%d threads build the same ground to the bit (%.0f ms a hole, %016llx)", threads, 1000.0 * s / holes, many );
    }
}

const SimSuiteRegistrarS g_terrain( "terrain", &terrainSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
