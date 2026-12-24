/**
 * @file Feasts.cpp
 * @brief The feasts through the year: the dates, who decides, what they give (Feasts.h).
 * @author Rene Weller
 */
#include "Feasts.h"

#include "Lang.h"
#include "Season.h"
#include "Stickers.h"
#include "Weather.h"
#include "Xmas.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>

namespace evergreen
{

namespace
{

constexpr int FeastCount = static_cast<int>( FeastE::COUNT );

FeastStateS  g_state;            ///< what is being shown
bool         g_ground = true;    ///< setFeastGround()
bool         g_finaleSeen = false;   ///< feastFinaleSeen() has told
bool         g_lastYear = false; ///< it is still December: another greeting
BasketS      g_basket;           ///< the Easter basket on this hole
float        g_finale = -1.0f;   ///< the fireworks' clock
FinaleStageS g_stage;            ///< ... and where they are seen from

/** @return the days since 1 March of the year 0 (the civil calendar) */
int dayNumber( const DayS &d )
{
    const int y = d.m_month > 2 ? d.m_year : d.m_year - 1, m = ( d.m_month + 9 ) % 12;
    return 365 * y + y / 4 - y / 100 + y / 400 + ( 153 * m + 2 ) / 5 + d.m_day - 1;
}

/** @return the stats' counter */
float statOf( const SettingsS &s, const std::string &key )
{
    const auto it = s.m_stats.find( key );
    return it == s.m_stats.end() ? 0.0f : it->second;
}

}   // namespace

DayS easterSunday( int year )
{
    // The anonymous Gregorian computus (Nature 1876): the golden number, the century's corrections, the epact, the Sunday.
    const int a = year % 19, b = year / 100, c = year % 100;
    const int d = b / 4, e = b % 4, f = ( b + 8 ) / 25, g = ( b - f + 1 ) / 3;
    const int h = ( 19 * a + b - d - g + 15 ) % 30;
    const int i = c / 4, k = c % 4;
    const int l = ( 32 + 2 * e + 2 * i - h - k ) % 7;
    const int m = ( a + 11 * h + 22 * l ) / 451;
    const int n = h + l - 7 * m + 114;
    return { year, n / 31, n % 31 + 1 };
}

int daysInMonth( int year, int month )
{
    static const int days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    const bool       leap = ( year % 4 == 0 && year % 100 != 0 ) || year % 400 == 0;
    return days[std::clamp( month, 1, 12 ) - 1] + ( month == 2 && leap ? 1 : 0 );
}

int daysBetween( const DayS &a, const DayS &b )
{
    return dayNumber( b ) - dayNumber( a );
}

bool feastDate( FeastE f, const DayS &d, int birthDay, int birthMonth )
{
    switch ( f )
    {
    case FeastE::NEW_YEAR: return ( d.m_month == 12 && d.m_day >= 30 ) || ( d.m_month == 1 && d.m_day == 1 );
    case FeastE::EASTER:
    {
        const int k = daysBetween( easterSunday( d.m_year ), d );
        return k >= -7 && k <= 1;
    }
    case FeastE::LANTERN: return d.m_month == 11 && d.m_day <= 15;
    case FeastE::BIRTHDAY:
        return birthDay > 0 && birthMonth > 0 && d.m_month == birthMonth &&
               d.m_day == std::min( birthDay, daysInMonth( d.m_year, birthMonth ) );
    default: return false;
    }
}

FeastStateS feastsDecide( const SettingsS &s, const LaunchS &o, bool scripted, const DayS &day )
{
    FeastStateS st;
    st.m_xmas = xmasDecide( s.m_xmas, o.m_xmas, scripted, day.m_month, day.m_day );
    if ( !o.m_feast.empty() )
    {
        for ( int f = 0; f < FeastCount; ++f ) st.m_on[f] = o.m_feast == feastKey( static_cast<FeastE>( f ) );
        return st;
    }
    if ( scripted ) return st;
    if ( s.m_feastAuto == 0 )
        for ( int f = 0; f < FeastCount; ++f )
            st.m_on[f] = feastDate( static_cast<FeastE>( f ), day, s.m_birthDay, s.m_birthMonth );
    if ( s.m_feastPick <= 0 || s.m_feastPick > FeastCount ) return st;
    // Switched on by hand: this one (a birthday of today stays, it is on the terrace only).
    const FeastE pick = static_cast<FeastE>( s.m_feastPick - 1 );
    for ( int f = 0; f < FeastCount; ++f )
        if ( f != static_cast<int>( FeastE::BIRTHDAY ) && pick != FeastE::BIRTHDAY ) st.m_on[f] = false;
    st.m_on[static_cast<int>( pick )] = true;
    if ( s.m_xmas == static_cast<int>( XmasWishE::AUTO ) && o.m_xmas < 0 )
    {
        if ( pick == FeastE::NEW_YEAR ) st.m_xmas = true;                             // it lies in Christmas time
        if ( pick == FeastE::EASTER || pick == FeastE::LANTERN ) st.m_xmas = false;   // no eggs in the snow
    }
    return st;
}

DayS today()
{
    const std::time_t now = std::time( nullptr );
    std::tm           t{};
#ifdef _WIN32
    localtime_s( &t, &now );
#else
    localtime_r( &now, &t );
#endif
    return { t.tm_year + 1900, t.tm_mon + 1, t.tm_mday };
}

bool feastsBegin( const SettingsS &s, const LaunchS &o )
{
    bool scripted = o.m_sim || o.m_demo || o.background();
    DayS day = today();
    if ( const char *e = std::getenv( "EVERGREEN_FEAST_DAY" ) )   // a test run on another day, by the calendar
        if ( DayS d; std::sscanf( e, "%d-%d-%d", &d.m_year, &d.m_month, &d.m_day ) == 3 ) day = d, scripted = false;
    const FeastStateS st = feastsDecide( s, o, scripted, day );
    g_lastYear = !scripted && day.m_month == 12;
    const bool        changed = !( st == g_state ) || st.m_xmas != xmasActive();
    g_state = st;
    setXmasActive( st.m_xmas );
    return changed;
}

bool feastActive( FeastE f )
{
    return f < FeastE::COUNT && g_state.m_on[static_cast<int>( f )];
}

void setFeastActive( FeastE f, bool on )
{
    if ( f < FeastE::COUNT ) g_state.m_on[static_cast<int>( f )] = on;
}

int feastSeasonWish( int wish )
{
    if ( wish >= 0 ) return wish;
    if ( xmasActive() ) return xmasSeasonWish( wish );
    if ( feastActive( FeastE::EASTER ) ) return static_cast<int>( SeasonE::SPRING );
    if ( feastActive( FeastE::LANTERN ) ) return static_cast<int>( SeasonE::AUTUMN );
    return wish;
}

int feastMoodWish( bool title, int wish )
{
    const bool lantern = feastActive( FeastE::LANTERN );
    if ( title && ( lantern || feastActive( FeastE::NEW_YEAR ) ) ) return static_cast<int>( MoodE::EVENING );
    return wish < 0 && lantern ? static_cast<int>( MoodE::EVENING ) : wish;
}

bool setFeastGround( bool on )
{
    const bool changed = on != g_ground;
    g_ground = on;
    return changed;
}

bool feastGround()
{
    return g_ground;
}

const char *feastName( FeastE f )
{
    switch ( f )
    {
    case FeastE::NEW_YEAR: return L( "Silvester", "New Year's Eve" );
    case FeastE::EASTER: return L( "Ostern", "Easter" );
    case FeastE::LANTERN: return L( "Laternenfest", "Lantern festival" );
    case FeastE::BIRTHDAY: return L( "Geburtstag", "Birthday" );
    default: return "";
    }
}

const char *feastGreeting()
{
    if ( feastActive( FeastE::BIRTHDAY ) )
    {
        // Two on one day: both are greeted.
        if ( feastActive( FeastE::NEW_YEAR ) )
            return g_lastYear ? L( "Alles Gute und guten Rutsch!", "Happy birthday and Happy New Year!" )
                              : L( "Alles Gute und prosit Neujahr!", "Happy birthday and Happy New Year!" );
        if ( feastActive( FeastE::EASTER ) ) return L( "Alles Gute und frohe Ostern!", "Happy birthday and Happy Easter!" );
        return L( "Alles Gute zum Geburtstag!", "Happy birthday!" );
    }
    if ( feastActive( FeastE::NEW_YEAR ) )
        return g_lastYear ? L( "Guten Rutsch!", "Happy New Year's Eve!" ) : L( "Prosit Neujahr!", "Happy New Year!" );
    if ( feastActive( FeastE::EASTER ) ) return L( "Frohe Ostern!", "Happy Easter!" );
    if ( feastActive( FeastE::LANTERN ) ) return L( "Es ist Laternenzeit", "It is lantern time" );
    return nullptr;
}

const char *feastKey( FeastE f )
{
    static const char *const keys[FeastCount] = { "newyear", "easter", "lantern", "birthday" };
    return f < FeastE::COUNT ? keys[static_cast<int>( f )] : "none";
}

std::string feastWhen( FeastE f, const DayS &day, int birthDay, int birthMonth )
{
    static const char *const de[12] = { "Januar", "Februar", "März",      "April",   "Mai",      "Juni",
                                        "Juli",   "August",  "September", "Oktober", "November", "Dezember" };
    static const char *const en[12] = { "January", "February", "March",     "April",   "May",      "June",
                                        "July",    "August",   "September", "October", "November", "December" };
    auto                     text = [&]( int d, int m ) -> std::string
    {
        const bool german = language() == LangE::DE;
        return std::to_string( d ) + ( german ? ". " : " " ) + ( german ? de : en )[std::clamp( m, 1, 12 ) - 1];
    };
    switch ( f )
    {
    case FeastE::NEW_YEAR: return text( 30, 12 ) + L( " bis ", " to " ) + text( 1, 1 );
    case FeastE::LANTERN: return ( language() == LangE::DE ? "1. bis " : "1 to " ) + text( 15, 11 );
    case FeastE::EASTER:
    {
        // this year's, or the next one's when it is over
        DayS sunday = easterSunday( day.m_year );
        if ( daysBetween( sunday, day ) > 1 ) sunday = easterSunday( day.m_year + 1 );
        auto shift = [&]( int by )
        {
            DayS d = sunday;
            d.m_day += by;
            if ( d.m_day < 1 )
                --d.m_month, d.m_day += daysInMonth( d.m_year, d.m_month );
            else if ( d.m_day > daysInMonth( d.m_year, d.m_month ) )
                d.m_day -= daysInMonth( d.m_year, d.m_month ), ++d.m_month;
            return d;
        };
        const DayS a = shift( -7 ), b = shift( 1 );
        return text( a.m_day, a.m_month ) + L( " bis ", " to " ) + text( b.m_day, b.m_month ) + " " +
               std::to_string( b.m_year );
    }
    case FeastE::BIRTHDAY:
        return birthDay > 0 && birthMonth > 0 ? text( birthDay, birthMonth )
                                              : std::string( L( "noch nicht eingetragen", "not entered yet" ) );
    default: return "";
    }
}

bool feastGift( const SettingsS &s, FeastGiftE g )
{
    switch ( g )
    {
    case FeastGiftE::SPARKS: return statOf( s, "feast:newyear" ) > 0.0f;
    case FeastGiftE::EASTER_EGG: return statOf( s, "feast:eggs" ) >= static_cast<float>( FeastEggsForBall );
    case FeastGiftE::LAMPION: return statOf( s, "feast:lantern" ) > 0.0f;
    default: return false;
    }
}

void feastHoleMoments( SettingsS &s, int par, const HoleScoreS &h )
{
    const bool under = !h.m_pickedUp && h.m_strokes < par;
    if ( feastActive( FeastE::NEW_YEAR ) )
    {
        s.m_stats["feast:newyear"] = 1.0f;   // the sparks stay in the bag after the feast
        if ( under ) stickerMoment( "feast_pig" );
    }
    if ( feastActive( FeastE::LANTERN ) )
    {
        s.m_stats["feast:lantern"] = 1.0f;
        if ( weatherNow().m_dusk > 0.35f ) stickerMoment( "feast_lantern" );
    }
    if ( feastActive( FeastE::BIRTHDAY ) ) stickerMoment( "feast_birthday" );
}

BasketS &feastBasket()
{
    return g_basket;
}

void feastEggFound( SettingsS *s )
{
    ++g_basket.m_found;
    g_basket.m_age = 0.0f;
    if ( !s ) return;
    const int before = static_cast<int>( statOf( *s, "feast:eggs" ) );
    s->count( "feast:eggs" );
    stickerMoment( "feast_egg" );
    if ( before + 1 >= FeastEggsForSticker ) stickerMoment( "feast_basket" );
    if ( g_basket.m_hidden > 0 && g_basket.m_found >= g_basket.m_hidden ) stickerMoment( "feast_hare" );
}

const FeastStateS &feastsNow()
{
    return g_state;
}

void feastFinaleStart( const FinaleStageS &stage )
{
    g_stage = stage;
    g_finale = 0.0f;
    g_finaleSeen = false;
}

const FinaleStageS &feastFinaleStage()
{
    return g_stage;
}

FinaleStageS feastFinaleView( const Terrain &t, Vector3 golfer )
{
    const Vector3 pin = t.pin();
    FinaleStageS  best;
    float         bestPrice = 1e9f, bestHorizon = 0.0f;
    Vector2       bestDir = { 0.0f, 1.0f };
    for ( int k = 0; k < 32; ++k )
    {
        const float   a = 2.0f * Pi * k / 32.0f;
        const Vector2 dir = { std::sin( a ), std::cos( a ) };
        for ( const float back : { 10.5f, 8.5f, 13.0f } )
        {
            const float    x = pin.x - dir.x * back, z = pin.z - dir.y * back;
            const SurfaceE s = t.surfaceAt( x, z );
            if ( s == SurfaceE::WATER || t.waterLevelAt( x, z ) != Terrain::NoWater ) continue;
            const float   ground = t.heightAt( x, z );
            const Vector3 eye = { x, std::max( ground + 1.55f, pin.y + 0.9f ), z };
            // the skyline in the view: trees (their tops) and hills
            float skyline = 0.0f, price = 0.0f;
            for ( const TreeS &tr : t.trees() )
            {
                const Vector2 d = { tr.m_pos.x - x, tr.m_pos.z - z };
                const float   along = d.x * dir.x + d.y * dir.y, aside = std::fabs( d.x * dir.y - d.y * dir.x ),
                              len = std::hypot( d.x, d.y );
                if ( len < 3.5f ) price += 40.0f;   // a crown at the lens
                if ( along < 1.0f || aside > along * 0.5f + 2.0f || along > 160.0f ) continue;
                const float up = ( tr.m_pos.y + tr.m_height - eye.y ) / std::max( len, 1.0f );
                // in the middle of the picture it counts in full, less towards its sides
                skyline =
                    std::max( skyline, up * ( 1.0f - 0.5f * clampf( aside / ( along * 0.5f + 2.0f ), 0.0f, 1.0f ) ) );
            }
            for ( float u = 15.0f; u < 170.0f; u += 12.0f )
                skyline = std::max( skyline, ( t.heightAt( x + dir.x * u, z + dir.y * u ) - eye.y ) / u );
            if ( ground < pin.y - 1.4f || ground > pin.y + 2.5f ) price += 6.0f * std::fabs( ground - pin.y );
            if ( s == SurfaceE::BUNKER ) price += 3.0f;
            const Vector2 g = { golfer.x - x, golfer.z - z };
            const float   gl = std::hypot( g.x, g.y ), gd = ( g.x * dir.x + g.y * dir.y ) / std::max( gl, 0.1f );
            if ( gl < 3.2f )
                price += 30.0f;
            else if ( gl < 24.0f && gd > 0.9f )
                price -= 5.0f;   // the golfer watches too
            price += skyline * 57.0f + ( back > 10.0f && back < 11.0f ? 0.0f : 2.0f );
            if ( price >= bestPrice ) continue;
            bestPrice = price, bestHorizon = skyline, bestDir = dir;
            best.m_pos = eye;
        }
    }
    // The flowers open above the skyline; the view is lifted so the flag stays at its foot.
    const float far = 96.0f, rise = clampf( bestHorizon + 0.2f, 0.36f, 0.62f );
    best.m_centre = { best.m_pos.x + bestDir.x * far, best.m_pos.y + far * rise, best.m_pos.z + bestDir.y * far };
    best.m_ground = t.heightAt( best.m_centre.x, best.m_centre.z );
    const float pitch = clampf( rise - 0.15f, 0.2f, 0.42f );
    best.m_target = { best.m_pos.x + bestDir.x * 30.0f, best.m_pos.y + 30.0f * pitch,
                      best.m_pos.z + bestDir.y * 30.0f };
    return best;
}

void feastFinaleStop()
{
    g_finale = -1.0f;
}

bool feastFinaleSeen()
{
    if ( g_finale < 4.0f || g_finaleSeen ) return false;
    g_finaleSeen = true;
    return true;
}

float feastFinaleTime()
{
    return g_finale;
}

void feastFinaleUpdate( float dt )
{
    if ( g_finale >= 0.0f ) g_finale += dt;
}

}   // namespace evergreen
