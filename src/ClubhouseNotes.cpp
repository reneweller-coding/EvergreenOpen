/**
 * @file ClubhouseNotes.cpp
 * @brief The clubhouse's window-free part: what it remembers of the last round, what the trophy shelf shows, the
 *        notes on the notice board.
 * @author Rene Weller
 */
#include "Clubhouse.h"

#include "Achievements.h"
#include "CritterAlbum.h"
#include "Lang.h"
#include "Daily.h"
#include "Records.h"
#include "Stats.h"
#include "WeekCup.h"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace evergreen
{

namespace
{

/** @return a counter of the settings */
float statOf( const SettingsS &s, const std::string &k )
{
    const auto it = s.m_stats.find( k );
    return it == s.m_stats.end() ? 0.0f : it->second;
}

/** @return a day (days since 1970) as "12.12." / "12/12" */
std::string dayText( int day )
{
    const std::time_t t = static_cast<std::time_t>( day ) * 86400 + 43200;
    std::tm           tmv{};
#ifdef _WIN32
    gmtime_s( &tmv, &t );
#else
    gmtime_r( &t, &tmv );
#endif
    return language() == LangE::DE ? TextFormat( "%d.%d.", tmv.tm_mday, tmv.tm_mon + 1 ) : TextFormat( "%d/%d", tmv.tm_mday, tmv.tm_mon + 1 );
}

}   // namespace

void clubhouseRemember( SettingsS &s, int season, int mood )
{
    s.m_stats["last:season"] = static_cast<float>( std::clamp( season, 0, 3 ) + 1 );
    s.m_stats["last:mood"] = static_cast<float>( std::clamp( mood, 0, 3 ) + 1 );
}

void clubhouseRecall( const SettingsS &s, int *season, int *mood )
{
    const int se = static_cast<int>( std::lround( statOf( s, "last:season" ) ) ) - 1, mo = static_cast<int>( std::lround( statOf( s, "last:mood" ) ) ) - 1;
    if ( season ) *season = se >= 0 && se <= 3 ? se : -1;
    if ( mood ) *mood = mo >= 0 && mo <= 3 ? mo : -1;
}

void clubhouseCountWin( SettingsS &s, bool match )
{
    s.count( match ? "wins:match" : "wins:tournament" );
}

ClubTrophiesS clubhouseTrophies( const SettingsS &s )
{
    ClubTrophiesS t;
    const auto    done = [&]( const char *id ) { return s.m_achieved.count( id ) > 0; };
    t.m_tournaments = std::max( static_cast<int>( statOf( s, "wins:tournament" ) ), done( "tour_win" ) ? 1 : 0 );
    t.m_matches = std::max( static_cast<int>( statOf( s, "wins:match" ) ), done( "match_win" ) ? 1 : 0 );
    t.m_champion = done( "tour_champion" );
    t.m_tourEvent = done( "tour_event" );
    t.m_daily = done( "daily_done" );
    t.m_weekCups = cupsWon( s );
    SettingsS *bound = achievementsSettings();
    if ( bound == &s || !bound )
        for ( int r = 0; r < REWARD_COUNT; ++r )
            if ( bound && albumRewardEarned( r ) ) t.m_rewards.push_back( r );
    for ( int i = 0; i < courseCount(); ++i )
        if ( const MedalE m = medalOf( s, i ); m != MedalE::NONE ) t.m_medals.push_back( static_cast<int>( m ) );
    return t;
}

std::vector<ClubNoteS> clubhouseNotes( const SettingsS &s )
{
    std::vector<ClubNoteS> notes;
    {   // The records: the best rounds of the course last played (or the first), the longest drive and putt.
        ClubNoteS n;
        n.m_title = L( "Rekorde", "Records" );
        n.m_paper = { 255, 244, 170, 255 };
        n.m_icon = 0;
        const int          ci = statOf( s, "last:holes" ) > 0.0f ? static_cast<int>( statOf( s, "last:course" ) ) : std::clamp( s.m_course, 0, std::max( 0, courseCount() - 1 ) );
        const CourseSpecS &c = course( std::clamp( ci, 0, std::max( 0, courseCount() - 1 ) ) );
        n.m_lines.push_back( courseName( c ) );
        const int b18 = bestOf( s, roundKey( c.m_id, "18" ) ), b9 = bestOf( s, roundKey( c.m_id, "9" ) );
        n.m_lines.push_back( b18 > 0 ? TextFormat( L( "18 Loch: %d", "18 holes: %d" ), b18 ) : b9 > 0 ? TextFormat( L( "9 Loch: %d", "9 holes: %d" ), b9 )
                                                                                                    : std::string( L( "Noch keine Runde", "No round yet" ) ) );
        int drive = 0, putt = 0;
        for ( int i = 0; i < courseCount(); ++i )
        {
            drive = std::max( drive, bestOf( s, "drive:" + course( i ).m_id ) );
            putt = std::max( putt, bestOf( s, "putt:" + course( i ).m_id ) );
        }
        if ( drive > 0 ) n.m_lines.push_back( TextFormat( L( "Weitester Drive: %d m", "Longest drive: %d m" ), drive / 10 ) );
        if ( putt > 0 ) n.m_lines.push_back( TextFormat( L( "Längster Putt: %.1f m", "Longest putt: %.1f m" ), putt / 10.0f ) );
        notes.push_back( n );
    }
    {   // The daily round: today's best and the streak, or an invitation.
        ClubNoteS n;
        n.m_title = L( "Tagesrunde", "Daily round" );
        n.m_paper = { 200, 228, 250, 255 };
        n.m_icon = 1;
        const int          today = todayDate(), best = dailyBest( s, today );
        const DailyStreakS streak = dailyStreak( s, today );
        if ( best > 0 ) n.m_lines.push_back( TextFormat( L( "Heute: %d Schläge", "Today: %d strokes" ), best ) );
        else
        {
            n.m_lines.push_back( L( "Heute noch offen", "Still open today" ) );
            n.m_lines.push_back( L( "(Gemütlich spielen)", "(Cosy play)" ) );
        }
        if ( streak.m_current > 1 ) n.m_lines.push_back( TextFormat( L( "%d Tage in Folge", "%d days in a row" ), streak.m_current ) );
        notes.push_back( n );
    }
    {   // The last round.
        ClubNoteS n;
        n.m_title = L( "Letzte Runde", "Last round" );
        n.m_paper = { 214, 240, 200, 255 };
        n.m_icon = 2;
        const int holes = static_cast<int>( statOf( s, "last:holes" ) );
        if ( holes > 0 && courseCount() > 0 )
        {
            const CourseSpecS &c = course( std::clamp( static_cast<int>( statOf( s, "last:course" ) ), 0, courseCount() - 1 ) );
            const int          total = static_cast<int>( statOf( s, "last:total" ) ), par = static_cast<int>( statOf( s, "last:par" ) );
            n.m_lines.push_back( courseName( c ) );
            n.m_lines.push_back( TextFormat( L( "%d Loch: %d (%s)", "%d holes: %d (%s)" ), holes, total, total == par ? "E" : TextFormat( "%+d", total - par ) ) );
            n.m_lines.push_back( TextFormat( L( "am %s", "on %s" ), dayText( static_cast<int>( statOf( s, "last:day" ) ) ).c_str() ) );
        }
        else
        {
            n.m_lines.push_back( L( "Noch keine –", "None yet –" ) );
            n.m_lines.push_back( L( "der Platz wartet!", "the course is waiting!" ) );
        }
        notes.push_back( n );
    }
    return notes;
}

}   // namespace evergreen
