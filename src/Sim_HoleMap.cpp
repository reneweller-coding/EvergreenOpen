/**
 * @file Sim_HoleMap.cpp
 * @brief The holemap suite: prints a hole as characters seen from above (not a check; for designing holes).
 *        Set EVERGREEN_MAP="course.hole" (1-based hole) before `--sim --suite holemap`.
 * @author Rene Weller
 */
#include "Course.h"
#include "Sim.h"
#include "Terrain.h"

#include <cstdio>
#include <cstdlib>

namespace evergreen
{

namespace
{

void holeMapSuite( SimLog &log, unsigned )
{
    const char *env = std::getenv( "EVERGREEN_MAP" );
    int         ci = 0, hi = 1;
    if ( !env || std::sscanf( env, "%d.%d", &ci, &hi ) != 2 ) return;
    const CourseSpecS &c = course( ci );
    if ( hi < 1 || hi > static_cast<int>( c.m_holes.size() ) ) return;
    Terrain t;
    t.build( c.m_holes[hi - 1] );
    const float dx = 5.0f, dz = 10.0f;
    const Vector2 lo = t.gridMin(), hiC = t.gridMax();
    log.info( "hole %d %s: x %.0f..%.0f (left is +x, printed left), rows z from the green down to the tee, 1 col = %.0f m, 1 row = %.0f m",
              hi, c.m_holes[hi - 1].m_nameEn.c_str(), lo.x, hiC.x, dx, dz );
    log.info( "T tee . fairway , semi ' ' rough \" forest ~ water s sand = path G green g fringe # OB ^ tree" );
    // Only the part within the out-of-bounds line and a margin.
    for ( float z = hiC.y - 20.0f; z > lo.y + 20.0f; z -= dz )
    {
        std::string row;
        for ( float x = hiC.x - 25.0f; x > lo.x + 25.0f; x -= dx )
        {
            char ch = ' ';
            switch ( t.surfaceAt( x, z ) )
            {
            case SurfaceE::TEE: ch = 'T'; break;
            case SurfaceE::FAIRWAY: ch = '.'; break;
            case SurfaceE::SEMIROUGH: ch = ','; break;
            case SurfaceE::ROUGH: ch = ' '; break;
            case SurfaceE::BUNKER: ch = 's'; break;
            case SurfaceE::FRINGE: ch = 'g'; break;
            case SurfaceE::PUTTING_GREEN: ch = 'G'; break;
            case SurfaceE::WATER: ch = '~'; break;
            case SurfaceE::PATH: ch = '='; break;
            case SurfaceE::FOREST: ch = '"'; break;
            case SurfaceE::OB: ch = '#'; break;
            default: break;
            }
            std::vector<int> near;
            t.treesNear( x + dx * 0.5f, z - dz * 0.5f, 5.0f, near );
            if ( !near.empty() && ch != '~' ) ch = '^';
            row += ch;
        }
        while ( !row.empty() && row.back() == ' ' ) row.pop_back();
        std::printf( "%4.0f|%s\n", z, row.c_str() );
    }
    log.check( true, "map printed" );
}

const SimSuiteRegistrarS g_holemap( "holemap", &holeMapSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
