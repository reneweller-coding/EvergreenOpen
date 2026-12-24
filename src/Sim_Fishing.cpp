/**
 * @file Sim_Fishing.cpp
 * @brief The fishing suite (first survey).
 * @author Rene Weller
 */
#include "Fishing.h"
#include "Sim.h"
#include <chrono>

namespace evergreen
{

namespace
{

void fishingSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    for ( int c = 0; c < courseCount(); ++c )
        for ( int h = 0; h < static_cast<int>( course( c ).m_holes.size() ); ++h )
        {
            const auto c0 = std::chrono::steady_clock::now();
            Terrain t;
            t.build( course( c ).m_holes[static_cast<size_t>( h )] );
            const auto c1 = std::chrono::steady_clock::now();
            const auto pl = fishPlaces( t );
            const auto c2 = std::chrono::steady_clock::now();
            log.info( "T %.1f %.1f", std::chrono::duration<double, std::milli>( c1 - c0 ).count(), std::chrono::duration<double, std::milli>( c2 - c1 ).count() );
            for ( const FishSpotS &s : pl )
                log.info( "%s %d: %s water %u at %.0f %.0f, over water %.2f, cast %.1f .. %.1f", course( c ).m_id.c_str(), h + 1, s.m_jetty ? "jetty" : "bank", s.m_water, s.m_seat.x, s.m_seat.z,
                          s.m_seat.y - s.m_level, s.m_near, s.m_far );
        }
}

const SimSuiteRegistrarS g_fishing( "fishing", &fishingSuite );

}   // namespace

}   // namespace evergreen
