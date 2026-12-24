/**
 * @file WeekCup.cpp
 * @brief The weekly cup: its week, its results, its little picture.
 * @author Rene Weller
 */
#include "WeekCup.h"

#include "Daily.h"
#include "Lang.h"

#include <raylib.h>

#include <algorithm>
#include <set>

namespace evergreen
{

namespace
{

/** @return a number kept for a day ("cup_late:20261221"), 0 when there is none */
int kept( const SettingsS &s, const char *what, int date )
{
    const auto it = s.m_best.find( what + std::to_string( date ) );
    return it == s.m_best.end() ? 0 : it->second;
}

/** @return a day's par: as it was written down, else its hole's */
int parOfDay( const SettingsS &s, int date )
{
    const int par = kept( s, "cup_par:", date );
    return par >= 3 && par <= 6 ? par : dailyPar( date );
}

/** @brief Writes the pars down of every day that was played and has none yet. */
void keepPars( SettingsS &s )
{
    std::vector<int> open;
    for ( const char *what : { "daily:", "cup_late:" } )
    {
        const std::string key = what;
        for ( auto it = s.m_best.lower_bound( key );
              it != s.m_best.end() && it->first.compare( 0, key.size(), key ) == 0; ++it )
            if ( const int date = parseDate( it->first.substr( key.size() ) );
                 date > 0 && kept( s, "cup_par:", date ) == 0 )
                open.push_back( date );
    }
    for ( int date : open ) s.m_best["cup_par:" + std::to_string( date )] = dailyPar( date );
}

/** @return the Mondays of the weeks with a day played */
std::set<int> weeksPlayed( const SettingsS &s )
{
    std::set<int> weeks;
    for ( const char *what : { "daily:", "cup_late:" } )
    {
        const std::string key = what;
        for ( auto it = s.m_best.lower_bound( key );
              it != s.m_best.end() && it->first.compare( 0, key.size(), key ) == 0; ++it )
            if ( const int date = parseDate( it->first.substr( key.size() ) ); date > 0 && it->second > 0 )
                weeks.insert( cupMonday( date ) );
    }
    return weeks;
}

}   // namespace

int cupMonday( int date )
{
    const int days = daysOfDate( date );
    return dateOfDays( days - ( days + 3 ) % 7 );   // 1970-01-01 was a Thursday
}

int cupPlayDay( int wish, int today )
{
    return wish > 0 && wish < today && cupMonday( wish ) == cupMonday( today ) &&
                   parseDate( std::to_string( wish ) ) == wish
               ? wish
               : today;
}

MedalE cupMedal( int played, int toPar )
{
    if ( played < 7 ) return MedalE::NONE;
    return toPar <= CupGoldToPar ? MedalE::GOLDEN : toPar <= CupSilverToPar ? MedalE::SILVER : MedalE::BRONZE;
}

int cupBest( const SettingsS &s, int date )
{
    const int day = std::max( 0, dailyBest( s, date ) ), late = std::max( 0, kept( s, "cup_late:", date ) );
    return day > 0 && late > 0 ? std::min( day, late ) : std::max( day, late );
}

CupTryS cupRecord( SettingsS &s, int date, int started, int strokes )
{
    CupTryS t;
    if ( strokes <= 0 || date <= 0 ) return t;
    t.m_onDay = date == started;
    if ( !t.m_onDay && cupPlayDay( date, started ) != date ) return t;   // no day of the cup: nothing is kept
    const MedalE before = cupWeek( s, date, started ).m_medal;
    const int    had = cupBest( s, date );
    if ( t.m_onDay )
    {
        // The day's best is kept for itself; it cannot be worse than what was caught up, which only comes later.
        const bool first = dailyBest( s, date ) == 0;
        t.m_kept = dailyRecord( s, date, strokes );
        t.m_better = t.m_kept && !first;
    }
    else if ( had == 0 || strokes < had )
    {
        s.m_best["cup_late:" + std::to_string( date )] = strokes;
        t.m_kept = true;
        t.m_better = had > 0;
    }
    keepPars( s );
    const MedalE now = cupWeek( s, date, started ).m_medal;
    if ( now > before ) t.m_won = now;
    return t;
}

CupWeekS cupWeek( const SettingsS &s, int date, int today )
{
    CupWeekS w;
    w.m_monday = cupMonday( date );
    const int  first = daysOfDate( w.m_monday );
    const bool now = w.m_monday == cupMonday( today );
    for ( int k = 0; k < 7; ++k )
    {
        CupDayS &d = w.m_days[k];
        d.m_date = dateOfDays( first + k );
        d.m_par = parOfDay( s, d.m_date );
        d.m_strokes = cupBest( s, d.m_date );
        const int day = dailyBest( s, d.m_date );
        d.m_late = d.m_strokes > 0 && ( day <= 0 || day > d.m_strokes );
        d.m_open = now && d.m_date <= today;
        if ( d.m_strokes <= 0 ) continue;
        ++w.m_played;
        w.m_toPar += d.m_strokes - d.m_par;
    }
    w.m_medal = cupMedal( w.m_played, w.m_toPar );
    return w;
}

std::vector<CupWeekS> cupPast( const SettingsS &s, int today, int most )
{
    std::vector<CupWeekS> out;
    const std::set<int>   weeks = weeksPlayed( s );
    for ( auto it = weeks.rbegin(); it != weeks.rend() && static_cast<int>( out.size() ) < most; ++it )
        if ( *it < cupMonday( today ) ) out.push_back( cupWeek( s, *it, today ) );
    return out;
}

int cupsWon( const SettingsS &s )
{
    int cups = 0;
    for ( int monday : weeksPlayed( s ) )
        if ( const MedalE m = cupWeek( s, monday, monday ).m_medal; m != MedalE::NONE )
            cups |= 1 << ( static_cast<int>( m ) - 1 );
    return cups;
}

const char *cupDayName( int day )
{
    static const char *de[7] = { "Mo", "Di", "Mi", "Do", "Fr", "Sa", "So" };
    static const char *en[7] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
    day = std::clamp( day, 0, 6 );
    return L( de[day], en[day] );
}

std::string cupWeekText( const CupWeekS &week )
{
    static const char *en[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    const int          a = week.m_monday, b = week.m_days[6].m_date;
    const int          ma = std::clamp( a / 100 % 100, 1, 12 ), mb = std::clamp( b / 100 % 100, 1, 12 );
    if ( language() == LangE::DE )
        return ma == mb ? TextFormat( "%d.–%d.%d.", a % 100, b % 100, mb )
                        : TextFormat( "%d.%d.–%d.%d.", a % 100, ma, b % 100, mb );
    return ma == mb ? TextFormat( "%d–%d %s", a % 100, b % 100, en[mb - 1] )
                    : TextFormat( "%d %s – %d %s", a % 100, en[ma - 1], b % 100, en[mb - 1] );
}

void drawCupIcon( Vector2 c, float h, MedalE medal )
{
    const Color fill = medal == MedalE::GOLDEN   ? Color{ 248, 200, 70, 255 }
                       : medal == MedalE::SILVER ? Color{ 200, 208, 220, 255 }
                       : medal == MedalE::BRONZE ? Color{ 206, 134, 80, 255 }
                                                 : Color{ 226, 216, 198, 255 };
    const Color dark = { static_cast<unsigned char>( fill.r * 0.72f ), static_cast<unsigned char>( fill.g * 0.72f ),
                         static_cast<unsigned char>( fill.b * 0.72f ), 255 };
    const float top = c.y - h * 0.5f, w = h * 0.36f;
    // The handles behind, the bowl (a half round under a rim), the stem, the foot.
    for ( float s : { -1.0f, 1.0f } )
        DrawRing( { c.x + s * w * 0.95f, top + h * 0.2f }, h * 0.09f, h * 0.15f, 0.0f, 360.0f, 20, dark );
    DrawCircleSector( { c.x, top + h * 0.14f }, w, 0.0f, 180.0f, 20, fill );
    DrawRectangleRec( { c.x - w, top + h * 0.02f, w * 2.0f, h * 0.13f }, fill );
    DrawRectangleRec( { c.x - w, top + h * 0.02f, w * 2.0f, h * 0.045f }, dark );
    DrawRectangleRec( { c.x - h * 0.05f, top + h * 0.46f, h * 0.1f, h * 0.34f }, dark );
    DrawRectangleRounded( { c.x - h * 0.24f, top + h * 0.78f, h * 0.48f, h * 0.17f }, 0.4f, 4, fill );
    if ( medal != MedalE::NONE )
        DrawRectangleRounded( { c.x - w * 0.62f, top + h * 0.12f, h * 0.07f, h * 0.24f }, 0.9f, 4,
                              { 255, 255, 255, 120 } );
}

}   // namespace evergreen
