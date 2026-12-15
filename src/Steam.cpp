/**
 * @file Steam.cpp
 * @brief Steamworks, or nothing.
 * @author Rene Weller
 */
#include "Steam.h"

#include "Achievements.h"
#include "Config.h"

#include <algorithm>
#include <string>

#ifdef EVERGREEN_STEAM
#include <steam/steam_api.h>
#endif

namespace evergreen
{

#ifdef EVERGREEN_STEAM

namespace
{

bool g_steam = false;   ///< SteamAPI_Init went through

/** @return Steam's statistics interface when Steam runs, else nullptr */
ISteamUserStats *stats()
{
    return g_steam ? SteamUserStats() : nullptr;
}

/**
 * @brief Hands a score to a leaderboard (made on the first score if it is not there yet).
 * @param[in] board          the leaderboard's name
 * @param[in] score          the score
 * @param[in] lowestIsBest   lower scores are better
 */
void upload( const std::string &board, int score, bool lowestIsBest )
{
    // Finding the board is asynchronous; the call result uploads the score when it comes.
    ISteamUserStats *st = stats();
    if ( !st ) return;
    struct UploadS
    {
        int                                           m_score;
        CCallResult<UploadS, LeaderboardFindResult_t> m_found;
        void                                          found( LeaderboardFindResult_t *r, bool failed )
        {
            if ( !failed && r->m_bLeaderboardFound && SteamUserStats() )
                SteamUserStats()->UploadLeaderboardScore( r->m_hSteamLeaderboard, k_ELeaderboardUploadScoreMethodKeepBest, m_score, nullptr, 0 );
            delete this;
        }
    };
    UploadS *u = new UploadS{ score, {} };
    u->m_found.Set( st->FindOrCreateLeaderboard( board.c_str(), lowestIsBest ? k_ELeaderboardSortMethodAscending : k_ELeaderboardSortMethodDescending,
                                                 k_ELeaderboardDisplayTypeNumeric ),
                    u, &UploadS::found );
}

float statOf( const SettingsS &s, const std::string &key )
{
    const auto it = s.m_stats.find( key );
    return it == s.m_stats.end() ? 0.0f : it->second;
}

}   // namespace

bool steamInit()
{
    // Not started, or no App ID (steam_appid.txt): SteamAPI_Init says no and the game goes on without.
    g_steam = SteamAPI_Init();
    if ( g_steam && SteamUserStats() ) SteamUserStats()->RequestCurrentStats();
    return g_steam;
}

void steamShutdown()
{
    if ( g_steam )
    {
        if ( SteamFriends() ) SteamFriends()->ClearRichPresence();
        SteamAPI_Shutdown();
    }
    g_steam = false;
}

void steamUpdate()
{
    if ( g_steam ) SteamAPI_RunCallbacks();
}

void steamCatchUp( const SettingsS &settings )
{
    if ( !stats() ) return;
    for ( int i = 0; i < achievementCount(); ++i )
        if ( settings.m_achieved.count( achievement( i ).m_id ) ) stats()->SetAchievement( achievement( i ).m_id );
    steamStats( settings );
}

void steamUnlock( const char *id )
{
    if ( !stats() ) return;
    stats()->SetAchievement( id );
    stats()->StoreStats();
}

void steamStats( const SettingsS &s )
{
    ISteamUserStats *st = stats();
    if ( !st ) return;
    int aces = 0, drive = 0, animals = 0;   // drive in decimetres
    for ( const auto &kv : s.m_best )
    {
        if ( kv.first.rfind( "ace:", 0 ) == 0 ) aces += kv.second;
        else if ( kv.first.rfind( "drive:", 0 ) == 0 ) drive = std::max( drive, kv.second );
        else if ( kv.first.rfind( "course:", 0 ) == 0 && kv.first.size() > 3 && kv.first.compare( kv.first.size() - 3, 3, ":18" ) == 0 && kv.second > 0 )
        {
            const std::string id = kv.first.substr( 7, kv.first.size() - 7 - 3 );
            st->SetStat( ( "best18_" + id ).c_str(), kv.second );
        }
    }
    for ( const auto &kv : s.m_stats )
        if ( kv.first.rfind( "critter:", 0 ) == 0 && kv.second > 0.0f ) ++animals;
    st->SetStat( "rounds_played", static_cast<int>( statOf( s, "rounds" ) ) );
    st->SetStat( "holes_in_one", aces );
    st->SetStat( "longest_drive", drive / 10 );
    st->SetStat( "animals_found", animals );
    st->StoreStats();
}

void steamRound( const std::string &courseId, const std::string &length, int players, int strokes )
{
    if ( length == "18" && players == 1 && strokes > 0 ) upload( "round18_" + courseId, strokes, true );
}

void steamDrive( int metres )
{
    if ( metres > 0 ) upload( "longest_drive", metres, false );
}

void steamDaily( int date, int strokes )
{
    if ( strokes > 0 ) upload( "daily_" + std::to_string( date ), strokes, true );
}

void steamPresence( const char *courseId, int hole )
{
    if ( !g_steam || !SteamFriends() ) return;
    static std::string last;   // called every frame: only a change goes to Steam
    const std::string  now = courseId && *courseId ? std::string( courseId ) + ":" + std::to_string( hole ) : std::string();
    if ( now == last && !last.empty() ) return;
    if ( now.empty() && last == "-" ) return;
    last = now.empty() ? "-" : now;
    if ( !courseId || !*courseId )
    {
        SteamFriends()->SetRichPresence( "steam_display", "#Status_Menu" );
        return;
    }
    // The texts are localisation tokens (Steamworks: Rich Presence), so every friend sees them in their own language.
    SteamFriends()->SetRichPresence( "course", ( std::string( "#Course_" ) + courseId ).c_str() );
    SteamFriends()->SetRichPresence( "hole", std::to_string( hole ).c_str() );
    SteamFriends()->SetRichPresence( "steam_display", "#Status_Hole" );
}

#else

bool steamInit()
{
    return false;
}

void steamShutdown() {}

void steamUpdate() {}

void steamCatchUp( const SettingsS & ) {}

void steamUnlock( const char * ) {}

void steamStats( const SettingsS & ) {}

void steamRound( const std::string &, const std::string &, int, int ) {}

void steamDrive( int ) {}

void steamDaily( int, int ) {}

void steamPresence( const char *, int ) {}

#endif

}   // namespace evergreen
