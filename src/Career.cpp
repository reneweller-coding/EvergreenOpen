/**
 * @file Career.cpp
 * @brief The Evergreen Tour's season, points and unlocks.
 * @author Rene Weller
 */
#include "Career.h"

#include "Achievements.h"
#include "Characters.h"
#include "Course.h"
#include "Lang.h"
#include "Rivals.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/// The season: openers on the first two courses, then one event on each course (the heath and the vineyard last), the
/// cup, and the final.
const TourEventS Events[] = {
    { "opener", "Lindenhain-Auftakt", "Lindenhain Opener", "lindenhain", 9, false, false, "", 0, 7, 1.0f },
    { "lakes", "Silbersee-Neun", "Silver Lake Nine", "silbersee", 9, true, false, "", 0, 7, 1.0f },
    { "links", "Dünenkamm Open", "Dune Ridge Open", "duenenkamm", 18, false, false, "", 1, 11, 1.0f },
    { "cup", "Goldbuchen-Lochspielpokal", "Golden Beech Match Cup", "goldbuche", 9, false, true, "kalle", 1, 1, 1.0f },
    { "alps", "Almwiesen-Klassiker", "Alpine Meadow Classic", "almwiese", 18, false, false, "", 1, 11, 1.0f },
    { "blossom", "Kirschblüten-Trophäe", "Cherry Blossom Trophy", "kirschgarten", 18, false, false, "", 2, 11, 1.0f },
    { "heath", "Heideblüten-Preis", "Heather Bloom Prize", "heidekamp", 18, false, false, "", 2, 11, 1.0f },
    { "vintage", "Rebenhang-Weinlese", "Rebenhang Vintage", "rebenhang", 18, false, false, "", 2, 11, 1.0f },
    { "final", "Evergreen-Finale", "Evergreen Final", "lindenhain", 18, false, false, "", 2, 11, 2.0f },
};
constexpr int EventCount = static_cast<int>( sizeof( Events ) / sizeof( Events[0] ) );

/// Points by place (1st .. 12th).
const int Points[] = { 25, 18, 15, 12, 10, 8, 6, 4, 3, 2, 1, 0 };

/** @return a counter of the settings */
float stat( const SettingsS &s, const std::string &k )
{
    auto it = s.m_stats.find( k );
    return it == s.m_stats.end() ? 0.0f : it->second;
}

}   // namespace

int tourEventCount()
{
    return EventCount;
}

const TourEventS &tourEvent( int i )
{
    return Events[std::clamp( i, 0, EventCount - 1 )];
}

const char *tourEventName( int i )
{
    return L( tourEvent( i ).m_nameDe, tourEvent( i ).m_nameEn );
}

int careerNext( const SettingsS &s )
{
    return std::clamp( static_cast<int>( stat( s, "career:event" ) ), 0, EventCount );
}

int careerSeasons( const SettingsS &s )
{
    return static_cast<int>( stat( s, "career:seasons" ) );
}

int tourPoints( int place, int tiedWith, float factor )
{
    const int n = static_cast<int>( sizeof( Points ) / sizeof( Points[0] ) );
    int       sum = 0;
    tiedWith = std::max( 1, tiedWith );
    for ( int p = place; p < place + tiedWith; ++p ) sum += p >= 1 && p <= n ? Points[p - 1] : 0;
    return static_cast<int>( std::ceil( factor * static_cast<float>( sum ) / static_cast<float>( tiedWith ) ) );
}

int matchPoints( int won, float factor )
{
    return static_cast<int>( std::ceil( factor * ( won > 0 ? 20.0f : won == 0 ? 12.0f : 6.0f ) ) );
}

std::vector<StandingS> careerStandings( const SettingsS &s )
{
    std::vector<StandingS> t;
    t.push_back( { "you", L( "Du", "You" ), static_cast<int>( stat( s, "career:pts:you" ) ), 1 } );
    for ( int i = 0; i < rivalCount(); ++i ) t.push_back( { rival( i ).m_id, rivalName( i ), static_cast<int>( stat( s, "career:pts:" + rival( i ).m_id ) ), 1 } );
    std::stable_sort( t.begin(), t.end(), []( const StandingS &a, const StandingS &b ) { return a.m_points > b.m_points; } );
    for ( StandingS &r : t )
        r.m_pos = 1 + static_cast<int>( std::count_if( t.begin(), t.end(), [&]( const StandingS &o ) { return o.m_points > r.m_points; } ) );
    return t;
}

std::vector<UnlockS> tourUnlocksAfter( int event )
{
    std::vector<UnlockS> u;
    auto                 courseAt = [&]( int order )
    {
        for ( int i = 0; i < courseCount(); ++i )
            if ( i == order ) u.push_back( { "course:" + course( i ).m_id, "Platz " + course( i ).m_nameDe, "Course " + course( i ).m_nameEn } );
    };
    auto charAt = [&]( int i )
    {
        if ( i < characterCount() ) u.push_back( { "char:" + character( i ).m_id, "Figur " + character( i ).m_name, "Character " + character( i ).m_name } );
    };
    switch ( event )
    {
    case 0: charAt( 4 ); break;
    case 1: courseAt( 2 ), u.push_back( { "tier:2", "Stärkere Gegner: die Könner", "Stronger rivals: the good players" } ); break;
    case 2: courseAt( 3 ), charAt( 5 ); break;
    case 3: courseAt( 4 ), u.push_back( { "tier:3", "Die Profis der Tour", "The tour's pros" } ); break;
    case 4: courseAt( 5 ), charAt( 6 ); break;
    case 5: courseAt( 6 ), charAt( 7 ); break;
    case 6: courseAt( 7 ); break;
    default: break;
    }
    return u;
}

std::vector<UnlockS> careerFinishEvent( SettingsS &s, int event, const std::vector<std::pair<std::string, int>> &places )
{
    std::vector<UnlockS> fresh;
    if ( event < 0 || event >= EventCount ) return fresh;
    for ( const auto &[who, pts] : places ) s.m_stats["career:pts:" + who] += static_cast<float>( pts );
    s.m_stats["career:event"] = static_cast<float>( event + 1 );
    s.count( "career:events" );
    for ( const UnlockS &u : tourUnlocksAfter( event ) )
    {
        const std::string k = "unlock:" + u.m_key;
        if ( u.m_key.compare( 0, 5, "tier:" ) == 0 )
        {
            const int n = std::atoi( u.m_key.c_str() + 5 );
            if ( static_cast<int>( stat( s, "unlock:tier" ) ) < n )
            {
                s.m_stats["unlock:tier"] = static_cast<float>( n );
                fresh.push_back( u );
            }
            continue;
        }
        if ( stat( s, k ) < 0.5f )
        {
            s.m_stats[k] = 1.0f;
            fresh.push_back( u );
        }
    }
    if ( event + 1 >= EventCount )
    {
        s.count( "career:seasons" );
        const std::vector<StandingS> t = careerStandings( s );
        if ( !t.empty() && t.front().m_who == "you" ) achievementUnlock( "tour_champion" );
    }
    return fresh;
}

void careerNewSeason( SettingsS &s )
{
    for ( auto it = s.m_stats.begin(); it != s.m_stats.end(); )
        if ( it->first.compare( 0, 11, "career:pts:" ) == 0 ) it = s.m_stats.erase( it );
        else ++it;
    s.m_stats["career:event"] = 0.0f;
}

bool unlockAll( const SettingsS &s )
{
    const auto it = s.m_stats.find( "opt:unlockAll" );   // default on: free play never surprises with locks
    return it == s.m_stats.end() || it->second > 0.5f;
}

void setUnlockAll( SettingsS &s, bool on )
{
    s.m_stats["opt:unlockAll"] = on ? 1.0f : 0.0f;
}

bool isUnlocked( const SettingsS &s, const std::string &key )
{
    return unlockAll( s ) || stat( s, "unlock:" + key ) > 0.5f;
}

bool courseUnlocked( const SettingsS &s, int c )
{
    if ( c < 2 ) return true;
    return isUnlocked( s, "course:" + course( c ).m_id );
}

bool characterUnlocked( const SettingsS &s, int c )
{
    if ( c < 4 || c >= builtinCharacterCount() ) return true;   // the custom golfers are always open
    return isUnlocked( s, "char:" + character( c ).m_id );
}

int tierUnlocked( const SettingsS &s )
{
    if ( unlockAll( s ) ) return 3;
    return std::clamp( static_cast<int>( stat( s, "unlock:tier" ) ), 1, 3 );
}

int menuChoice( const SettingsS &s, const std::string &key, int def )
{
    auto it = s.m_stats.find( "opt:" + key );
    return it == s.m_stats.end() ? def : static_cast<int>( it->second );
}

void setMenuChoice( SettingsS &s, const std::string &key, int v )
{
    s.m_stats["opt:" + key] = static_cast<float>( v );
}

}   // namespace evergreen
