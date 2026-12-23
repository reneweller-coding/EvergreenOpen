/**
 * @file Sim_Daily.cpp
 * @brief The daily suite: the daily round's draw (the same for a date on every machine, a fair pin, plenty of variety),
 *        its dates, the day's best and the streak (also with the clock put back), and the ghost's paths (Ghost.h):
 *        recorded from a real hole, packed and read again, damaged files, the size, the file in the settings folder.
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Characters.h"
#include "Clubs.h"
#include "Course.h"
#include "Daily.h"
#include "Ghost.h"
#include "Lang.h"
#include "Records.h"
#include "Rng.h"
#include "Sim.h"
#include "Training.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <system_error>

namespace evergreen
{

namespace
{

/** @brief The calendar. */
void dates( SimLog &log )
{
    log.check( parseDate( "2026-12-24" ) == 20261224 && parseDate( "20261224" ) == 20261224,
               "dates are read in both spellings" );
    bool bad = false;
    for ( const char *t :
          { "", "2026-13-01", "2026-02-29", "2026-2-3", "heute", "2026-12-24x", "2026-00-10", "2026-04-31" } )
        bad = bad || parseDate( t ) != 0;
    log.check( !bad && parseDate( "2028-02-29" ) == 20280229, "what is no date is refused, the leap day is one" );
    log.check( daysOfDate( 19700101 ) == 0 && daysOfDate( 20261224 ) == 20811 && dateOfDays( 20811 ) == 20261224,
               "days since 1970 (%d)", daysOfDate( 20261224 ) );
    bool round = true;
    for ( int d = 18000; d < 26000; ++d ) round = round && daysOfDate( dateOfDays( d ) ) == d;
    log.check( round, "every day from 2019 to 2041 goes there and back" );
    const LangE was = language();
    setLanguage( LangE::DE );
    const std::string de = dateText( 20261224 );
    setLanguage( LangE::EN );
    const std::string en = dateText( 20261224 );
    setLanguage( was );
    log.check( de == "Donnerstag, 24. Dezember 2026" && en == "Thursday, 24 December 2026",
               "the date in words: %s / %s", de.c_str(), en.c_str() );
    const int today = todayDate();
    log.check( today > 20200101 && today < 21000101, "today is a date (%d)", today );
    dailySetToday( 20300102 );
    log.check( todayDate() == 20300102, "--daily-date is today" );
    dailySetToday( 0 );
    log.check( todayDate() == today, "and the clock again" );
}

/** @brief The draw. */
void draws( SimLog &log )
{
    // What a date draws must be the same with every compiler: these were noted on Windows (MSVC). A new course or a
    // change of the draw changes them, and then the day's hole for everybody: note the new ones.
    const struct
    {
        int      m_date, m_course, m_hole, m_wind10, m_direction;
        WeatherE m_weather;
        MoodE    m_mood;
    } known[] = {
        { 20261223, 5, 10, 15, 20, WeatherE( 5 ), MoodE( 2 ) },
        { 20261224, 3, 5, 60, 210, WeatherE( 1 ), MoodE( 1 ) },
        { 20270101, 7, 12, 10, 310, WeatherE( 0 ), MoodE( 0 ) },
        { 20270615, 7, 10, 40, 305, WeatherE( 0 ), MoodE( 0 ) },
        { 20280229, 6, 15, 5, 310, WeatherE( 1 ), MoodE( 2 ) },
    };
    for ( const auto &k : known )
    {
        const DailyS d = dailyOf( k.m_date );
        const int    wind = static_cast<int>( std::lround( d.m_wind.m_speed * 10.0f ) ),
                  dir = static_cast<int>( std::lround( d.m_wind.m_direction ) );
        log.check( d.m_course == k.m_course && d.m_hole == k.m_hole && wind == k.m_wind10 && dir == k.m_direction &&
                       d.m_weather == k.m_weather && d.m_mood == k.m_mood,
                   "%d draws { %d, %d, %d, %d, %d, WeatherE( %d ), MoodE( %d ) }", k.m_date, k.m_date, d.m_course,
                   d.m_hole, wind, dir, static_cast<int>( d.m_weather ), static_cast<int>( d.m_mood ) );
    }
    std::set<int> holes, courses, weathers, moods;
    int           onGreen = 0, steep = 0, repeated = 0, last = -1;
    int           inAll = 0;
    for ( int c = 0; c < courseCount(); ++c ) inAll += static_cast<int>( course( c ).m_holes.size() );
    const int days = 60, first = ( daysOfDate( 20261201 ) / inAll + 1 ) * inAll - 1;   // over the seam of two turns
    uint32_t  pins = 2166136261u;
    float     windMin = 99.0f, windMax = 0.0f, slowest = 0.0f;
    for ( int i = 0; i < days; ++i )
    {
        const auto   from = std::chrono::steady_clock::now();
        const DailyS d = dailyOf( dateOfDays( first + i ) );
        slowest = std::max( slowest, std::chrono::duration<float>( std::chrono::steady_clock::now() - from ).count() );
        const int id = d.m_course * 100 + d.m_hole;
        repeated += id == last;
        last = id;
        holes.insert( id ), courses.insert( d.m_course ), weathers.insert( static_cast<int>( d.m_weather ) ),
            moods.insert( static_cast<int>( d.m_mood ) );
        windMin = std::min( windMin, d.m_wind.m_speed ), windMax = std::max( windMax, d.m_wind.m_speed );
        for ( float v : { d.m_pin.x, d.m_pin.y } )
            pins = ( pins ^ static_cast<uint32_t>( std::lround( v * 20.0f ) ) ) * 16777619u;
        Terrain t;
        t.build( dailyHole( d ) );
        onGreen += t.surfaceAt( d.m_pin.x, d.m_pin.y ) == SurfaceE::PUTTING_GREEN;
        const Vector3 n = t.normalAt( d.m_pin.x, d.m_pin.y );
        steep += std::sqrt( n.x * n.x + n.z * n.z ) / std::max( 0.1f, n.y ) > 0.05f;
    }
    log.info( "the 60 pins' fingerprint: %08x (compare it between two platforms)", pins );
    log.info( "working a day out takes %.0f ms at most", slowest * 1000.0f );
    log.check( onGreen == days && steep == 0, "60 days: every pin is on the green (%d), none on a steep spot (%d)",
               onGreen, steep );
    log.check( static_cast<int>( holes.size() ) >= days - 1 && static_cast<int>( courses.size() ) == courseCount() &&
                   repeated == 0,
               "60 days: %d different holes on %d courses, none two days running", static_cast<int>( holes.size() ),
               static_cast<int>( courses.size() ) );
    log.check( weathers.size() >= 3 && moods.size() >= 3 && windMin >= 0.5f && windMax <= 6.0f,
               "60 days: %d kinds of weather, %d tee times, wind %.1f to %.1f m/s", static_cast<int>( weathers.size() ),
               static_cast<int>( moods.size() ), windMin, windMax );
    const DailyS a = dailyOf( 20261211 );
    dailyOf( 20270703 ), dailyOf( 20270704 ), dailyOf( 20270705 );
    const DailyS b = dailyOf( 20261211 );
    log.check( a.m_course == b.m_course && a.m_hole == b.m_hole && a.m_seed == b.m_seed && a.m_pin.x == b.m_pin.x &&
                   a.m_pin.y == b.m_pin.y,
               "the same date gives the same hole, wind and pin" );
    log.check( dailyOf( 20260115 ).m_season == SeasonE::WINTER && dailyOf( 20260415 ).m_season == SeasonE::SPRING &&
                   dailyOf( 20260715 ).m_season == SeasonE::SUMMER && dailyOf( 20261015 ).m_season == SeasonE::AUTUMN,
               "the season is the calendar's" );
    const DrillSessionS s = drillSetup( DrillE::DAILY, 0, 1, 20261211 );
    log.check( s.m_course == a.m_course && s.m_holes.size() == 1 && s.m_holes[0] == a.m_hole &&
                   s.m_daily.m_date == 20261211,
               "the round is that one hole" );
}

/** @brief The day's best and the streak. */
void streaks( SimLog &log )
{
    SettingsS s;
    log.check( dailyStreak( s, 20261223 ).m_current == 0 && dailyBest( s, 20261223 ) == 0,
               "nothing played, no streak" );
    log.check( dailyRecord( s, 20261220, 5 ) && !dailyRecord( s, 20261220, 6 ) && !dailyRecord( s, 20261220, 5 ) &&
                   dailyRecord( s, 20261220, 4 ) && dailyBest( s, 20261220 ) == 4,
               "any number of tries, the best counts" );
    dailyRecord( s, 20261221, 3 );
    dailyRecord( s, 20261222, 5 );
    DailyStreakS k = dailyStreak( s, 20261223 );
    log.check( k.m_current == 3 && !k.m_today && k.m_longest == 3 && k.m_days == 3,
               "three days in a row, today still open (%d)", k.m_current );
    dailyRecord( s, 20261223, 4 );
    k = dailyStreak( s, 20261223 );
    log.check( k.m_current == 4 && k.m_today, "today makes it four (%d)", k.m_current );
    // The clock put back: an older day played now joins the days, nothing is lost.
    dailyRecord( s, 20261210, 4 );
    log.check( dailyStreak( s, 20261210 ).m_current == 1 && dailyStreak( s, 20261223 ).m_current == 4 &&
                   dailyStreak( s, 20261223 ).m_longest == 4,
               "a clock put back and forth again leaves the streak" );
    log.check( dailyStreak( s, 20261225 ).m_current == 0 && dailyStreak( s, 20261225 ).m_longest == 4,
               "a day left out ends it, the longest stays" );
    SettingsS y;
    for ( int d : { 20261230, 20261231, 20270101, 20270102 } ) dailyRecord( y, d, 4 );
    log.check( dailyStreak( y, 20270102 ).m_current == 4, "over the turn of the year" );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    log.check( dailyBest( back, 20261220 ) == 4 && dailyStreak( back, 20261223 ).m_current == 4,
               "the days survive the settings file" );
    // An old save had the last day and a count of days: it loads, and starts a streak of its own.
    std::stringstream old( "best:daily:last=5\nstat:daily:last=20261211\nstat:daily:days=7\nbest:daily:abc=3\n" );
    SettingsS         was;
    readSettings( old, was );
    log.check( dailyStreak( was, 20261212 ).m_days == 0 && dailyRecord( was, 20261212, 4 ) &&
                   dailyStreak( was, 20261212 ).m_current == 1,
               "an old save's keys do no harm" );
}

/** @brief The computer plays a hole into a recorder; checks the sampled paths against the flown ones. */
void recordHoleInto( GhostRecorder &rec, const Terrain &t, int hole, unsigned seed, float &worst )
{
    Autopilot        pilot( skillOf( SkillLevelE::CLUB ), seed );
    const CharacterS golfer = averageCharacter();
    HolePlay         play;
    play.start( t, seed );
    pilot.beginHole();
    rec.holeStart( hole, t.hole().m_par );
    while ( !play.finished() )
    {
        const ShotPlanS plan = pilot.plan( play, golfer );
        play.hit( computeLaunch(
            plan.m_setup, pilot.swing( plan, meterWindow( plan.m_setup, golfer, play.lie(), difficultyFor( 1 ) ) ),
            golfer, play.lie() ) );
        rec.strike( play.shotOrigin() );
        std::vector<Vector3>    flown;
        std::vector<BallEventS> events;
        OutcomeE                o = OutcomeE::NONE;
        for ( int i = 0; i < 60 * 70 && o == OutcomeE::NONE; ++i )
        {
            events.clear();
            o = play.update( 1.0f / 60.0f, &events );
            bool keep = false;
            for ( const BallEventS &e : events )
                keep = keep || e.m_kind == BallEventE::LAND || e.m_kind == BallEventE::BOUNCE;
            const bool lost = o == OutcomeE::WATER || o == OutcomeE::OB || o == OutcomeE::PICKUP;
            if ( !lost || flown.empty() ) flown.push_back( play.ballPos() );
            rec.step( 1.0f / 60.0f, flown.back(), keep );
        }
        rec.shotEnd( flown.back(), o == OutcomeE::HOLED, o == OutcomeE::WATER || o == OutcomeE::OB );
        const GhostShotS &shot = rec.run().m_holes.back().m_shots.back();
        for ( size_t i = 0; i < flown.size(); ++i )
            worst = std::max( worst, Vector3Distance( shot.at( ( i + 1 ) / 60.0f ), flown[i] ) );
        if ( o == OutcomeE::NONE ) break;
    }
    rec.holeDone( play.strokes() );
}

/** @return two rounds are the same to the centimetre; worst: the largest difference */
bool sameRun( const GhostRunS &a, const GhostRunS &b, float &worst )
{
    if ( a.m_key != b.m_key || a.m_date != b.m_date || a.m_difficulty != b.m_difficulty ||
         a.m_holes.size() != b.m_holes.size() )
        return false;
    for ( size_t h = 0; h < a.m_holes.size(); ++h )
    {
        const GhostHoleS &p = a.m_holes[h], &q = b.m_holes[h];
        if ( p.m_hole != q.m_hole || p.m_par != q.m_par || p.m_strokes != q.m_strokes ||
             p.m_shots.size() != q.m_shots.size() )
            return false;
        for ( size_t s = 0; s < p.m_shots.size(); ++s )
        {
            const GhostShotS &x = p.m_shots[s], &y = q.m_shots[s];
            if ( x.m_holed != y.m_holed || x.m_lost != y.m_lost || x.m_path.size() != y.m_path.size() ) return false;
            for ( size_t i = 0; i < x.m_path.size(); ++i )
            {
                if ( x.m_path[i].m_ms != y.m_path[i].m_ms ) return false;
                worst = std::max( worst, Vector3Distance( x.m_path[i].m_pos, y.m_path[i].m_pos ) );
            }
        }
    }
    return true;
}

/** @brief The ghost. */
void ghosts( SimLog &log, unsigned seed )
{
    GhostRecorder rec;
    rec.start( ghostKey( course( 0 ).m_id, "18" ), 20261223, 1 );
    float worst = 0.0f;
    for ( int h = 0; h < static_cast<int>( course( 0 ).m_holes.size() ); ++h )
    {
        Terrain t;
        t.build( course( 0 ).m_holes[h] );
        recordHoleInto( rec, t, h, seed * 31u + static_cast<unsigned>( h ), worst );
    }
    const GhostRunS run = rec.run();
    size_t          points = 0, shots = 0;
    for ( const GhostHoleS &h : run.m_holes )
        for ( const GhostShotS &s : h.m_shots ) points += s.m_path.size(), ++shots;
    const std::string bytes = ghostPack( run );
    log.info( "a round of 18 holes: %d shots, %d points, %d bytes (%.1f a point)", static_cast<int>( shots ),
              static_cast<int>( points ), static_cast<int>( bytes.size() ),
              static_cast<double>( bytes.size() ) / std::max<size_t>( 1, points ) );
    log.check( run.m_holes.size() == 18 && bytes.size() < 48 * 1024,
               "a club player's round of 18 holes stays under 48 KB (%d bytes)", static_cast<int>( bytes.size() ) );
    log.check( worst < 0.6f, "the sampled paths keep to the flown ones (%.2f m at most)", worst );
    GhostRunS back;
    float     off = 0.0f;
    log.check( ghostUnpack( bytes, back ) && sameRun( run, back, off ) && off < 0.011f,
               "packed and read again: the same to the centimetre (%.1f mm)", off * 1000.0f );
    log.check( ghostPack( back ) == bytes, "and packed again: the same bytes" );
    // Damage: every kind of it is no ghost, and none crashes.
    int taken = 0;
    for ( size_t i = 0; i < bytes.size(); i += 7 )
    {
        std::string broken = bytes;
        broken[i] = static_cast<char>( broken[i] ^ ( 1 << ( i % 8 ) ) );
        taken += ghostUnpack( broken, back );
    }
    for ( size_t n = 0; n < bytes.size(); n += 97 ) taken += ghostUnpack( bytes.substr( 0, n ), back );
    log.check( taken == 0 && back.m_holes.empty(), "a flipped bit or a missing end is noticed" );
    // Garbage with a right checksum: only the limits hold it back.
    Rng rng( seed + 5u );
    for ( int k = 0; k < 4000; ++k )
    {
        std::string junk = bytes.substr( 0, 16 + rng.below( 600 ) );
        for ( int n = 0; n < 6; ++n )
            junk[5 + rng.below( static_cast<int>( junk.size() ) - 5 )] = static_cast<char>( rng.below( 256 ) );
        uint32_t sum = 2166136261u;
        for ( char c : junk ) sum = ( sum ^ static_cast<unsigned char>( c ) ) * 16777619u;
        for ( int i = 0; i < 4; ++i ) junk += static_cast<char>( ( sum >> ( 8 * i ) ) & 255 );
        if ( ghostUnpack( junk, back ) )
            for ( const GhostHoleS &h : back.m_holes ) taken += h.m_shots.size() > 200;
    }
    log.check( taken == 0, "garbage is held back by the limits" );
    // Taking back, starting a hole again, the ball at rest.
    GhostRecorder r2;
    r2.start( "x_3", 20261223, 1 );
    r2.holeStart( 0, 4 );
    r2.strike( { 0, 1, 0 } );
    for ( int i = 1; i <= 30; ++i ) r2.step( 0.1f, { 0, 1, static_cast<float>( i ) } );
    r2.shotEnd( { 0, 1, 30 }, false, false );
    r2.strike( { 0, 1, 30 } );
    r2.shotEnd( { 5, 1, 60 }, false, true );
    r2.takeBack();
    log.check( r2.run().m_holes[0].m_shots.size() == 1, "a shot taken back is gone" );
    const GhostShotS &one = r2.run().m_holes[0].m_shots[0];
    log.check( std::fabs( one.at( 1.55f ).z - 15.5f ) < 0.01f && one.at( -1.0f ).z == 0.0f &&
                   one.at( 99.0f ).z == 30.0f && std::fabs( one.duration() - 3.0f ) < 0.001f,
               "between two points it goes straight, after the last it lies still" );
    r2.holeStart( 0, 4 );
    log.check( r2.run().m_holes.size() == 1 && r2.run().m_holes[0].m_shots.empty(), "a hole begun again starts empty" );
    r2.strike( { 0, 1, 0 } );
    for ( int i = 0; i < 60 * 300; ++i ) r2.step( 1.0f / 60.0f, { 0, 1, 0 }, true );
    log.check( static_cast<int>( r2.run().m_holes[0].m_shots[0].m_path.size() ) <= GhostMaxPoints,
               "a shot has at most %d points", GhostMaxPoints );
    // Which round is kept.
    GhostRunS a, b, none;
    a.m_key = b.m_key = "x_9";
    a.m_date = b.m_date = 20261223;
    a.m_holes.resize( 1 ), b.m_holes.resize( 1 );
    a.m_holes[0].m_strokes = 40, b.m_holes[0].m_strokes = 41;
    log.check( ghostBetter( a, none ) && ghostBetter( a, b ) && !ghostBetter( b, a ) && !ghostBetter( a, a ) &&
                   !ghostBetter( none, a ),
               "the round with fewer strokes is kept" );
    a.m_key = b.m_key = "daily";
    b.m_date = 20261224;
    log.check( ghostBetter( b, a ), "a new day's try takes the old day's place" );
    log.check( ghostKey( "links", "9b" ) == "links_9b" && ghostKey( "links", "7" ).empty(),
               "a ghost per course and usual length" );
    // The file, in a folder of its own.
    const std::filesystem::path scratch = std::filesystem::temp_directory_path() / "evergreen-sim-ghosts";
    std::error_code             ec;
    std::filesystem::remove_all( scratch, ec );
    setSettingsDir( scratch.string() );
    GhostRunS loaded;
    log.check( !ghostLoad( run.m_key, loaded ), "no file, no ghost" );
    log.check( ghostSave( run ) && ghostLoad( run.m_key, loaded ) && sameRun( run, loaded, off ),
               "the file is written and read" );
    GhostRunS other = run;
    other.m_holes.pop_back();
    log.check( ghostSave( other ) && ghostLoad( run.m_key, loaded ) && loaded.m_holes.size() == 17,
               "a better round takes its place" );
    int files = 0;
    for ( const auto &e : std::filesystem::directory_iterator( scratch / "ghosts", ec ) ) files += e.is_regular_file();
    log.check( files == 1, "nothing else is left beside it (%d file)", files );
    other.m_key = "../evil";
    log.check( !ghostSave( other ) && !ghostLoad( "../evil", loaded ), "a key that is no plain name is refused" );
    {
        std::ofstream junk( scratch / "ghosts" / "x_3.ghost", std::ios::binary );
        junk << "not a ghost";
    }
    log.check( !ghostLoad( "x_3", loaded ) && loaded.m_holes.empty(), "a file that is none is no ghost" );
    std::filesystem::remove_all( scratch, ec );
    setSettingsDir( "" );
}

void dailySuite( SimLog &log, unsigned seed )
{
    dates( log );
    draws( log );
    streaks( log );
    ghosts( log, seed );
}

const SimSuiteRegistrarS g_daily( "daily", &dailySuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
