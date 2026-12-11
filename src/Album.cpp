/**
 * @file Album.cpp
 * @brief The album registry and the built-in "courses" source.
 * @author Rene Weller
 */
#include "Album.h"

#include "Achievements.h"
#include "Course.h"
#include "Lang.h"

#include <algorithm>
#include <vector>

namespace evergreen
{

namespace
{

/** @brief A registered source. */
struct SourceS
{
    std::string      m_name;
    int ( *m_count )();
    AlbumEntryS ( *m_entry )( int );
};

/** @return the sources */
std::vector<SourceS> &sources()
{
    static std::vector<SourceS> s;
    return s;
}

/** @return the number of courses */
int courseEntries()
{
    return courseCount();
}

/**
 * @param[in] i  a course's index
 * @return its album entry
 */
AlbumEntryS courseEntry( int i )
{
    const CourseSpecS &c = course( i );
    return { "course:" + c.m_id, "Plätze", "Courses", c.m_nameDe, c.m_nameEn, c.m_blurbDe, c.m_blurbEn };
}

const AlbumRegistrarS g_courses( "courses", &courseEntries, &courseEntry );   ///< every course played is an entry

}   // namespace

AlbumRegistrarS::AlbumRegistrarS( const char *source, int ( *count )(), AlbumEntryS ( *entry )( int ) )
{
    sources().push_back( { source, count, entry } );
}

int albumCount()
{
    int n = 0;
    for ( const SourceS &s : sources() ) n += s.m_count();
    return n;
}

AlbumEntryS albumEntry( int i )
{
    for ( const SourceS &s : sources() )
    {
        const int n = s.m_count();
        if ( i < n ) return s.m_entry( std::max( 0, i ) );
        i -= n;
    }
    return {};
}

bool albumFound( const std::string &id )
{
    const SettingsS *s = achievementsSettings();
    if ( !s ) return false;
    if ( s->m_discovered.count( id ) > 0 ) return true;
    const auto it = s->m_stats.find( id );   // older saves: animals were only counted as critter:<id>
    return it != s->m_stats.end() && it->second > 0.0f;
}

bool albumDiscover( const std::string &id )
{
    SettingsS *s = achievementsSettings();
    if ( !s || s->m_discovered.count( id ) ) return false;
    for ( int i = 0; i < albumCount(); ++i )
    {
        const AlbumEntryS e = albumEntry( i );
        if ( e.m_id != id ) continue;
        s->m_discovered.insert( id );
        toastShow( L( e.m_nameDe.c_str(), e.m_nameEn.c_str() ), L( "Neu im Album!", "New in the album!" ), { 140, 214, 120, 255 } );
        achievementsCheck();
        return true;
    }
    return false;
}

bool albumAllFound( const std::string &source )
{
    for ( const SourceS &src : sources() )
    {
        if ( src.m_name != source ) continue;
        const int n = src.m_count();
        for ( int i = 0; i < n; ++i )
            if ( !albumFound( src.m_entry( i ).m_id ) ) return false;
        return n > 0;
    }
    return false;
}

int albumFoundCount()
{
    int n = 0;
    for ( int i = 0; i < albumCount(); ++i )
        if ( albumFound( albumEntry( i ).m_id ) ) ++n;
    return n;
}

}   // namespace evergreen
