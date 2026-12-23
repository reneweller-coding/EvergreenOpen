/**
 * @file Daily.cpp
 * @brief The daily round: what a date plays, the day's best, the streak.
 * @author Rene Weller
 */
#include "Daily.h"

#include "Lang.h"
#include "Rng.h"
#include "Terrain.h"

#include <raylib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <future>
#include <mutex>
#include <set>
#include <utility>
#include <vector>

namespace evergreen
{

namespace
{

int g_today = 0;   ///< --daily-date (0: the clock)

/** @return the calendar's season of a month 1..12 (the northern half's, by whole months) */
SeasonE seasonOfMonth( int month )
{
    return month == 12 || month <= 2 ? SeasonE::WINTER
           : month <= 5              ? SeasonE::SPRING
           : month <= 8              ? SeasonE::SUMMER
                                     : SeasonE::AUTUMN;
}

/**
 * @brief The day's pin: the first of a few candidates on a puttable spot, else the hole's own.
 *
 * The candidate is rounded to 5 cm before it is tried, so that a last digit of a sine that differs between two
 * machines' libraries cannot move it.
 * @param[in]     h    the hole
 * @param[in,out] rng  the day's dice
 * @return the pin
 */
Vector2 dailyPin( const HoleSpecS &h, Rng &rng )
{
    Terrain t;   // the pin does not change the ground: one hole for all the candidates
    t.build( h );
    for ( int k = 0; k < 6; ++k )
    {
        const float   r = std::min( h.m_green.m_radii.x, h.m_green.m_radii.y ) * ( 0.20f + 0.05f * rng.below( 6 ) );
        const float   a = rng.below( 360 ) * DegToRad;
        const Vector2 c = h.m_green.m_centre + Vector2{ std::cos( a ) * r, std::sin( a ) * r };
        const Vector2 p = { std::round( c.x * 20.0f ) / 20.0f, std::round( c.y * 20.0f ) / 20.0f };
        bool          ok = t.surfaceAt( p.x, p.y ) == SurfaceE::PUTTING_GREEN;
        for ( float dx = -3.0f; dx <= 3.0f && ok; dx += 1.0f )
            for ( float dz = -3.0f; dz <= 3.0f && ok; dz += 1.0f )
            {
                const Vector3 n = t.normalAt( p.x + dx, p.y + dz );
                ok = std::sqrt( n.x * n.x + n.z * n.z ) / n.y < 0.045f &&
                     t.surfaceAt( p.x + dx, p.y + dz ) == SurfaceE::PUTTING_GREEN;
            }
        if ( ok ) return p;
    }
    return h.m_green.m_pin;
}

/** @brief A hole of a course. */
struct HoleRefS
{
    int m_course = 0;   ///< the course
    int m_hole = 0;     ///< its hole
};

/** @return every hole of every course once, in the order of a round of days (a shuffle of its own each time) */
std::vector<HoleRefS> holesInTurn( int turn )
{
    std::vector<HoleRefS> v;
    for ( int c = 0; c < courseCount(); ++c )
        for ( int h = 0; h < static_cast<int>( course( c ).m_holes.size() ); ++h ) v.push_back( { c, h } );
    Rng rng( static_cast<uint64_t>( std::max( 0, turn ) ) * 7919ull + 20261224ull );
    for ( int i = static_cast<int>( v.size() ) - 1; i > 0; --i ) std::swap( v[i], v[rng.below( i + 1 )] );
    return v;
}

/**
 * @brief The day's hole: every hole comes once before any comes again.
 * @param[in] days  days since 1970
 * @return the hole
 */
HoleRefS holeOfDay( int days )
{
    std::vector<HoleRefS> v = holesInTurn( 0 );
    const int             n = static_cast<int>( v.size() );
    if ( n == 0 || days < 0 ) return {};
    v = holesInTurn( days / n );
    if ( days % n < 2 && days >= n && n > 2 )
    {
        // Where two rounds of days meet: not the same hole on both days.
        const HoleRefS last = holesInTurn( days / n - 1 ).back();
        if ( last.m_course == v[0].m_course && last.m_hole == v[0].m_hole ) std::swap( v[0], v[1] );
    }
    return v[days % n];
}

/** @return a date's hole, worked out */
DailyS workOut( int date )
{
    DailyS d;
    d.m_date = date;
    Rng            rng( static_cast<uint64_t>( std::max( 0, date ) ) * 2654435761ull + 97ull );
    const HoleRefS ref = holeOfDay( daysOfDate( date ) );
    d.m_course = ref.m_course;
    d.m_hole = ref.m_hole;
    const CourseSpecS &c = course( d.m_course );
    d.m_seed = static_cast<unsigned>( rng.next() >> 40 ) | 1u;
    d.m_wind.m_direction = static_cast<float>( rng.below( 72 ) * 5 );
    d.m_wind.m_speed = 0.5f + 0.5f * rng.below( 12 );
    d.m_wind.m_gusts = 0.1f * ( 1 + rng.below( 6 ) );
    // The tee time: mostly the day, now and then the evening.
    static const MoodE moods[8] = { MoodE::MORNING,   MoodE::MORNING,   MoodE::MIDDAY,    MoodE::MIDDAY,
                                    MoodE::AFTERNOON, MoodE::AFTERNOON, MoodE::AFTERNOON, MoodE::EVENING };
    d.m_mood = moods[rng.below( 8 )];
    d.m_season = seasonOfMonth( date / 100 % 100 );
    d.m_weather = chooseWeather( c.m_look.m_theme, d.m_mood, static_cast<unsigned>( rng.next() >> 40 ) | 1u );
    if ( !c.m_holes.empty() ) d.m_pin = dailyPin( c.m_holes[d.m_hole], rng );
    return d;
}

/** @return a date that the calendar has */
bool dateExists( int date )
{
    const int m = date / 100 % 100, day = date % 100;
    return date >= 19700101 && date <= 99991231 && m >= 1 && m <= 12 && day >= 1 &&
           dateOfDays( daysOfDate( date ) ) == date;
}

}   // namespace

int todayDate()
{
    if ( g_today > 0 ) return g_today;
    const std::time_t now = std::time( nullptr );
    std::tm           t{};
#ifdef _WIN32
    localtime_s( &t, &now );
#else
    localtime_r( &now, &t );
#endif
    return ( t.tm_year + 1900 ) * 10000 + ( t.tm_mon + 1 ) * 100 + t.tm_mday;
}

void dailySetToday( int date )
{
    g_today = date;
}

int parseDate( const std::string &text )
{
    std::string digits;
    for ( char c : text )
    {
        if ( c >= '0' && c <= '9' )
            digits += c;
        else if ( c != '-' )
            return 0;
    }
    if ( digits.size() != 8 ) return 0;
    const int date = std::atoi( digits.c_str() );
    return dateExists( date ) ? date : 0;
}

int daysOfDate( int date )
{
    // The civil calendar counted from March, in eras of 400 years.
    const int m = date / 100 % 100, d = date % 100, y = date / 10000 - ( m <= 2 ? 1 : 0 );
    const int era = y / 400, yoe = y - era * 400;
    const int doy = ( 153 * ( m > 2 ? m - 3 : m + 9 ) + 2 ) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

int dateOfDays( int days )
{
    const int z = days + 719468, era = z / 146097, doe = z - era * 146097;
    const int yoe = ( doe - doe / 1460 + doe / 36524 - doe / 146096 ) / 365;
    const int doy = doe - ( 365 * yoe + yoe / 4 - yoe / 100 ), mp = ( 5 * doy + 2 ) / 153;
    const int d = doy - ( 153 * mp + 2 ) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
    return ( yoe + era * 400 + ( m <= 2 ? 1 : 0 ) ) * 10000 + m * 100 + d;
}

std::string dateText( int date )
{
    static const char *dayDe[7] = { "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag", "Sonntag" };
    static const char *dayEn[7] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday" };
    static const char *monDe[12] = { "Januar", "Februar", "März",      "April",   "Mai",      "Juni",
                                     "Juli",   "August",  "September", "Oktober", "November", "Dezember" };
    static const char *monEn[12] = { "January", "February", "March",     "April",   "May",      "June",
                                     "July",    "August",   "September", "October", "November", "December" };
    const int          wd = ( daysOfDate( date ) + 3 ) % 7;   // 1970-01-01 was a Thursday
    const int          m = std::clamp( date / 100 % 100, 1, 12 ) - 1, w = std::clamp( wd, 0, 6 );
    return language() == LangE::DE ? TextFormat( "%s, %d. %s %d", dayDe[w], date % 100, monDe[m], date / 10000 )
                                   : TextFormat( "%s, %d %s %d", dayEn[w], date % 100, monEn[m], date / 10000 );
}

DailyS dailyOf( int date )
{
    // The pin's check builds the hole, and the pages ask every frame: the last answers are kept. Who asks while the
    // worker of dailyReady() is at it waits for its answer.
    static std::mutex           busy;
    static DailyS               kept[8];
    static int                  next = 0;
    std::lock_guard<std::mutex> lock( busy );
    for ( const DailyS &d : kept )
        if ( d.m_date == date && date != 0 ) return d;
    const DailyS d = workOut( date );
    kept[next] = d;
    next = ( next + 1 ) % 8;
    return d;
}

bool dailyReady( int date )
{
    static std::future<void> job;
    static int               asked = 0;
    if ( asked != date )
    {
        if ( job.valid() && job.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready )
            return false;   // one at a time
        course( 0 );        // the courses are made on this thread
        asked = date;
        job = std::async( std::launch::async, [date]() { dailyOf( date ); } );
    }
    return job.valid() && job.wait_for( std::chrono::seconds( 0 ) ) == std::future_status::ready;
}

HoleSpecS dailyHole( const DailyS &d )
{
    HoleSpecS h = course( d.m_course ).m_holes[d.m_hole];
    h.m_green.m_pin = d.m_pin;
    h.m_wind = d.m_wind;
    return h;
}

DailyPlaceS dailyPlace( int date )
{
    const HoleRefS ref = holeOfDay( daysOfDate( date ) );
    return { ref.m_course, ref.m_hole };
}

int dailyPar( int date )
{
    const DailyPlaceS             ref = dailyPlace( date );
    const std::vector<HoleSpecS> &holes = course( ref.m_course ).m_holes;
    return ref.m_hole < static_cast<int>( holes.size() ) ? holes[ref.m_hole].m_par : 4;
}

int dailyBest( const SettingsS &s, int date )
{
    const auto it = s.m_best.find( "daily:" + std::to_string( date ) );
    return it == s.m_best.end() ? 0 : it->second;
}

bool dailyRecord( SettingsS &s, int date, int strokes )
{
    if ( strokes <= 0 || date <= 0 ) return false;
    const int had = dailyBest( s, date );
    if ( had > 0 && strokes >= had ) return false;
    s.m_best["daily:" + std::to_string( date )] = strokes;
    return true;
}

DailyStreakS dailyStreak( const SettingsS &s, int today )
{
    DailyStreakS  st;
    std::set<int> days;
    for ( auto it = s.m_best.lower_bound( "daily:" ); it != s.m_best.end() && it->first.compare( 0, 6, "daily:" ) == 0;
          ++it )
        if ( const int date = parseDate( it->first.substr( 6 ) ); date > 0 && it->second > 0 )
            days.insert( daysOfDate( date ) );
    st.m_days = static_cast<int>( days.size() );
    int run = 0, last = 0;
    for ( int d : days )
    {
        run = run > 0 && d == last + 1 ? run + 1 : 1;
        last = d;
        st.m_longest = std::max( st.m_longest, run );
    }
    const int now = daysOfDate( today );
    st.m_today = days.count( now ) > 0;
    for ( int d = st.m_today ? now : now - 1; days.count( d ) > 0; --d ) ++st.m_current;
    return st;
}

}   // namespace evergreen
