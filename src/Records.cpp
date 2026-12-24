/**
 * @file Records.cpp
 * @brief Records and statistics.
 * @author Rene Weller
 */
#include "Records.h"

#include "Achievements.h"
#include "Steam.h"
#include "Album.h"
#include "Feasts.h"
#include "Season.h"
#include "Stats.h"
#include "Stickers.h"
#include "Weather.h"
#include "Xmas.h"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace evergreen
{

namespace
{

/**
 * @param[in] s  the settings
 * @param[in] k  a counter
 * @return its value
 */
float stat( const SettingsS &s, const char *k )
{
    auto it = s.m_stats.find( k );
    return it == s.m_stats.end() ? 0.0f : it->second;
}

/**
 * @brief Raises a record.
 * @param[in,out] s    the settings
 * @param[in]     key  the record
 * @param[in]     v    the new value
 * @return it was beaten (and is stored)
 */
bool raise( SettingsS &s, const std::string &key, int v )
{
    int &cur = s.m_best[key];
    if ( v > cur )
    {
        const bool first = cur == 0;
        cur = v;
        return !first || v > 0;
    }
    return false;
}

}   // namespace

std::string roundLength( const RoundS &r )
{
    const int n = static_cast<int>( r.m_holes.size() );
    if ( n == 9 && r.m_holes.front() >= 9 ) return "9b";
    return std::to_string( n );
}

std::string roundKey( const std::string &courseId, const std::string &length )
{
    return "course:" + courseId + ":" + length;
}

int bestOf( const SettingsS &s, const std::string &key )
{
    auto it = s.m_best.find( key );
    return it == s.m_best.end() ? 0 : it->second;
}

void holeMoments( SettingsS &s, int par, const HoleScoreS &h )
{
    if ( weatherNow().m_rainbow > 0.25f ) stickerMoment( "rainbow" );
    xmasHoleMoments( s, par, h );   // the seasonal page (Xmas.h)
    feastHoleMoments( s, par, h );   // ... and the feasts' (Feasts.h)
}

void roundMoments( const SettingsS &s, const CourseSpecS &c )
{
    if ( activeSeason() == SeasonE::WINTER ) stickerMoment( "snow_round" );
    xmasRoundMoments();
    if ( ( c.m_mood == MoodE::EVENING || s.m_teeMood >= 3 ) && weatherNow().m_dusk > 0.5f ) stickerMoment( "starry_evening" );
}

unsigned recordHole( SettingsS &s, const CourseSpecS &c, int hole, const HoleScoreS &h )
{
    unsigned     flags = REC_NONE;
    const int    par = c.m_holes[std::clamp( hole, 0, static_cast<int>( c.m_holes.size() ) - 1 )].m_par;
    const std::string key = "hole:" + c.m_id + ":" + std::to_string( hole + 1 );
    auto         it = s.m_best.find( key );
    if ( !h.m_pickedUp && ( it == s.m_best.end() || h.m_strokes < it->second ) )
    {
        if ( it != s.m_best.end() ) flags |= REC_HOLE;
        s.m_best[key] = h.m_strokes;
    }
    s.count( "holes" );
    s.count( "strokes", static_cast<float>( h.m_strokes ) );
    s.count( "putts", static_cast<float>( h.m_putts ) );
    s.count( "penalties", static_cast<float>( h.m_penalties ) );
    if ( h.m_fairwayHole )
    {
        s.count( "fairway_holes" );
        if ( h.m_fairway ) s.count( "fairways" );
    }
    s.count( "gir_holes" );
    if ( h.m_gir ) s.count( "gir" );
    statsHole( s, c, par, h );   // the same per course (Stats.h)
    if ( h.m_pickedUp )
    {
        s.count( "pickups" );
        achievementUnlock( "pick_up" );
    }
    else if ( h.m_strokes == 1 )
    {
        s.count( "aces" );
        ++s.m_best["ace:" + c.m_id];
        flags |= REC_ACE;
        achievementUnlock( "hole_in_one" );
    }
    else if ( h.m_strokes < par )
    {
        s.count( "birdies" );
        achievementUnlock( "first_birdie" );
        if ( h.m_strokes <= par - 2 ) achievementUnlock( "first_eagle" );
    }
    else if ( h.m_strokes == par )
        s.count( "pars" );
    if ( h.m_strokes <= par - 2 && h.m_strokes > 1 ) achievementUnlock( "first_eagle" );
    if ( h.m_chipIn )
    {
        s.count( "chipins" );
        achievementUnlock( "chip_in" );
    }
    if ( h.m_gimmie )
    {
        s.count( "gimmies" );
        achievementUnlock( "gimme" );
    }
    const int drive = static_cast<int>( std::lround( h.m_drive * 10.0f ) );
    if ( drive > 0 && raise( s, "drive:" + c.m_id, drive ) ) flags |= REC_DRIVE;
    if ( h.m_drive > 250.0f ) achievementUnlock( "long_drive" );
    const int putt = static_cast<int>( std::lround( h.m_holedPutt * 10.0f ) );
    if ( putt > 0 && raise( s, "putt:" + c.m_id, putt ) ) flags |= REC_PUTT;
    if ( h.m_holedPutt >= 10.0f ) achievementUnlock( "long_putt" );
    // The sticker book's moments (Stickers.h): the hundredth hole finished with a putt, the season's and the feasts'.
    if ( !h.m_pickedUp && !h.m_chipIn && !h.m_gimmie && h.m_putts > 0 && h.m_strokes > 1 ) s.count( "putts_holed" );
    if ( stat( s, "putts_holed" ) >= 100.0f ) stickerMoment( "putts_100" );
    holeMoments( s, par, h );
    if ( flags != REC_NONE && flags != REC_ACE ) s.count( "records_set" );
    achievementsCheck();
    if ( flags & REC_DRIVE ) steamDrive( drive / 10 );
    steamStats( s );
    return flags;
}

unsigned recordRound( SettingsS &s, const RoundS &r, int player )
{
    unsigned          flags = REC_NONE;
    const CourseSpecS &c = course( r.m_course );
    const int         total = r.total( player ), par = r.parSoFar( player );
    const std::string key = roundKey( c.m_id, roundLength( r ) );
    if ( medalRound( s, r, player ) != MedalE::NONE ) flags |= REC_MEDAL;   // before the best round is this one
    auto              it = s.m_best.find( key );
    if ( it == s.m_best.end() || total < it->second )
    {
        if ( it != s.m_best.end() ) flags |= REC_ROUND, s.count( "records_set" );
        s.m_best[key] = total;
    }
    s.count( "rounds" );
    s.count( "played:" + c.m_id );
    albumDiscover( "course:" + c.m_id );
    achievementUnlock( "first_round" );
    if ( total < par ) achievementUnlock( "under_par" );
    if ( r.m_holes.size() >= 18 ) achievementUnlock( "full_round" );
    if ( r.m_players > 1 ) achievementUnlock( "together" );
    if ( r.m_players >= 4 ) achievementUnlock( "foursome" );
    if ( s.m_difficulty >= 2 ) achievementUnlock( "tough_nut" );
    if ( c.m_mood == MoodE::EVENING || s.m_teeMood >= 3 ) achievementUnlock( "evening_round" );
    int penalties = 0;
    for ( const HoleScoreS &h : r.m_card[player] ) penalties += h.m_penalties;
    // A "dry" round: no ball in the water (out of bounds counts here too; a kind rule of thumb).
    if ( penalties == 0 && !r.m_card[player].empty() ) achievementUnlock( "dry_round" );
    roundMoments( s, c );
    if ( player == 0 )
    {
        // The last round, for the clubhouse's cork board (stats "last:*"; the day as days since 1970).
        s.m_stats["last:course"] = static_cast<float>( r.m_course );
        s.m_stats["last:holes"] = static_cast<float>( r.m_holes.size() );
        s.m_stats["last:total"] = static_cast<float>( total );
        s.m_stats["last:par"] = static_cast<float>( par );
        s.m_stats["last:day"] = static_cast<float>( std::time( nullptr ) / 86400 );
    }
    achievementsCheck();
    steamRound( c.m_id, roundLength( r ), r.m_players, total );
    steamStats( s );
    return flags;
}

StatsViewS statsView( const SettingsS &s )
{
    StatsViewS v;
    v.m_rounds = static_cast<int>( stat( s, "rounds" ) );
    v.m_holes = static_cast<int>( stat( s, "holes" ) );
    if ( stat( s, "fairway_holes" ) > 0.0f ) v.m_fairwayPct = 100.0f * stat( s, "fairways" ) / stat( s, "fairway_holes" );
    if ( stat( s, "gir_holes" ) > 0.0f ) v.m_girPct = 100.0f * stat( s, "gir" ) / stat( s, "gir_holes" );
    if ( v.m_holes > 0 )
    {
        v.m_puttsPerRound = 18.0f * stat( s, "putts" ) / static_cast<float>( v.m_holes );
        v.m_strokesPerHole = stat( s, "strokes" ) / static_cast<float>( v.m_holes );
    }
    v.m_birdies = static_cast<int>( stat( s, "birdies" ) + stat( s, "aces" ) );
    v.m_pars = static_cast<int>( stat( s, "pars" ) );
    v.m_aces = static_cast<int>( stat( s, "aces" ) );
    return v;
}

}   // namespace evergreen
