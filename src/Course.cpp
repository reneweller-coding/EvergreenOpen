/**
 * @file Course.cpp
 * @brief The course registry.
 * @author Rene Weller
 */
#include "Course.h"

#include "Lang.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return the registered makers (a function's static: safe during static initialisation) */
std::vector<CourseSpecS ( * )()> &makers()
{
    static std::vector<CourseSpecS ( * )()> m;
    return m;
}

/** @return the courses, built on first use and sorted by their order */
const std::vector<CourseSpecS> &courses()
{
    static std::vector<CourseSpecS> c;
    static bool                     built = false;
    if ( !built )
    {
        built = true;
        for ( auto make : makers() )
        {
            c.push_back( make() );
            for ( HoleSpecS &h : c.back().m_holes )   // the trees' forms follow the landscape
            {
                h.m_theme = c.back().m_look.m_theme;
                h.m_woodConifers = c.back().m_look.m_conifers;
            }
        }
        std::stable_sort( c.begin(), c.end(),
                          []( const CourseSpecS &a, const CourseSpecS &b ) { return a.m_order < b.m_order; } );
    }
    return c;
}

}   // namespace

CourseRegistrarS::CourseRegistrarS( CourseSpecS ( *make )() )
{
    makers().push_back( make );
}

int courseCount()
{
    return static_cast<int>( courses().size() );
}

const CourseSpecS &course( int i )
{
    static const CourseSpecS none{};
    const std::vector<CourseSpecS> &c = courses();
    if ( c.empty() ) return none;
    return c[std::clamp( i, 0, static_cast<int>( c.size() ) - 1 )];
}

const char *holeName( const HoleSpecS &hole )
{
    return L( hole.m_nameDe.c_str(), hole.m_nameEn.c_str() );
}

const char *courseName( const CourseSpecS &c )
{
    return L( c.m_nameDe.c_str(), c.m_nameEn.c_str() );
}

float holeLength( const HoleSpecS &hole )
{
    if ( hole.m_tees.empty() ) return 0.0f;
    // From the tee along the centre line's points that lie beyond it, then to the pin.
    Vector2 at = hole.m_tees[0].m_pos;
    float   len = 0.0f;
    for ( const FairwayPointS &p : hole.m_fairway )
    {
        if ( p.m_pos.y <= at.y + 1.0f ) continue;
        if ( Vector2Distance( p.m_pos, hole.m_green.m_pin ) > Vector2Distance( at, hole.m_green.m_pin ) ) continue;
        len += Vector2Distance( at, p.m_pos );
        at = p.m_pos;
    }
    return len + Vector2Distance( at, hole.m_green.m_pin );
}

}   // namespace evergreen
