/**
 * @file Stats.cpp
 * @brief The statistics' and the medals' arithmetic.
 * @author Rene Weller
 */
#include "Stats.h"

#include "Lang.h"
#include "Records.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return a counter of the settings as a whole number */
int counter( const SettingsS &s, const std::string &key )
{
    const auto it = s.m_stats.find( key );
    return it == s.m_stats.end() ? 0 : static_cast<int>( std::lround( it->second ) );
}

/** @return the par of a stretch of holes ("9": the front nine, "9b", "18") */
int parOf( const CourseSpecS &c, const std::string &length )
{
    const size_t from = length == "9b" ? 9 : 0, to = length == "9" ? 9 : 18;
    int          par = 0;
    for ( size_t i = from; i < std::min( to, c.m_holes.size() ); ++i ) par += c.m_holes[i].m_par;
    return par;
}

}   // namespace

void statsHole( SettingsS &s, const CourseSpecS &c, int par, const HoleScoreS &h )
{
    const std::string key = "cs:" + c.m_id + ":";
    s.count( key + "holes" );
    s.count( key + "strokes", static_cast<float>( h.m_strokes ) );
    s.count( key + "putts", static_cast<float>( h.m_putts ) );
    if ( h.m_fairwayHole ) s.count( key + "fwh" );
    if ( h.m_fairwayHole && h.m_fairway ) s.count( key + "fw" );
    if ( h.m_gir ) s.count( key + "gir" );
    if ( !h.m_pickedUp )
    {
        if ( h.m_strokes == 1 )
            s.count( key + "aces" );
        else if ( h.m_strokes <= par - 2 )
            s.count( key + "eagles" ), s.count( "eagles" );
        else if ( h.m_strokes == par - 1 )
            s.count( key + "birdies" );
    }
    const int longest = static_cast<int>( std::lround( std::max( h.m_longest, h.m_drive ) * 10.0f ) );
    if ( longest > bestOf( s, "long:" + c.m_id ) ) s.m_best["long:" + c.m_id] = longest;
}

CourseStatsS courseStats( const SettingsS &s, int index )
{
    CourseStatsS t;
    if ( index < 0 )
    {
        // The counters that every version kept: an old save shows what it has.
        t.m_rounds = counter( s, "rounds" );
        t.m_holes = counter( s, "holes" );
        t.m_strokes = counter( s, "strokes" );
        t.m_putts = counter( s, "putts" );
        t.m_fairwayHoles = counter( s, "fairway_holes" );
        t.m_fairways = counter( s, "fairways" );
        t.m_greens = counter( s, "gir" );
        t.m_eagles = counter( s, "eagles" );
        t.m_birdies = std::max( 0, counter( s, "birdies" ) - t.m_eagles );   // that counter has the eagles in it
        t.m_aces = counter( s, "aces" );
        for ( int i = 0; i < courseCount(); ++i )
        {
            const CourseStatsS c = courseStats( s, i );
            t.m_longest = std::max( t.m_longest, c.m_longest );
            t.m_putt = std::max( t.m_putt, c.m_putt );
        }
        return t;
    }
    const std::string id = course( index ).m_id, key = "cs:" + id + ":";
    t.m_rounds = counter( s, "played:" + id );
    t.m_holes = counter( s, key + "holes" );
    t.m_strokes = counter( s, key + "strokes" );
    t.m_putts = counter( s, key + "putts" );
    t.m_fairwayHoles = counter( s, key + "fwh" );
    t.m_fairways = counter( s, key + "fw" );
    t.m_greens = counter( s, key + "gir" );
    t.m_birdies = counter( s, key + "birdies" );
    t.m_eagles = counter( s, key + "eagles" );
    t.m_aces = std::max( counter( s, key + "aces" ), bestOf( s, "ace:" + id ) );
    t.m_longest = std::max( bestOf( s, "long:" + id ), bestOf( s, "drive:" + id ) ) / 10.0f;
    t.m_putt = bestOf( s, "putt:" + id ) / 10.0f;
    const char *lengths[4] = { "3", "9", "9b", "18" };
    for ( int i = 0; i < 4; ++i ) t.m_best[i] = bestOf( s, roundKey( id, lengths[i] ) );
    return t;
}

int medalLimit( MedalE medal, int holes, int difficulty )
{
    // Bronze, silver, gold per difficulty, over 18 and over 9 holes.
    static const int full[3][3] = { { 9, 3, -3 }, { 12, 6, 0 }, { 15, 9, 3 } };
    static const int half[3][3] = { { 4, 1, -2 }, { 6, 3, -1 }, { 8, 4, 1 } };
    const int        d = std::clamp( difficulty, 0, 2 ), m = std::clamp( static_cast<int>( medal ), 1, 3 ) - 1;
    return holes >= 18 ? full[d][m] : half[d][m];
}

MedalE medalFor( int toPar, int holes, int difficulty )
{
    if ( holes != 9 && holes != 18 ) return MedalE::NONE;
    for ( MedalE m : { MedalE::GOLDEN, MedalE::SILVER, MedalE::BRONZE } )
        if ( toPar <= medalLimit( m, holes, difficulty ) ) return m;
    return MedalE::NONE;
}

MedalE medalRound( SettingsS &s, const RoundS &round, int player )
{
    const CourseSpecS &c = course( round.m_course );
    const std::string  length = roundLength( round );
    if ( length != "9" && length != "9b" && length != "18" ) return MedalE::NONE;
    if ( round.m_card[player].size() != round.m_holes.size() ) return MedalE::NONE;
    const MedalE had = medalOf( s, round.m_course );
    const MedalE won = medalFor( round.total( player ) - round.parSoFar( player ),
                                 static_cast<int>( round.m_holes.size() ), s.m_difficulty );
    if ( won <= had ) return MedalE::NONE;
    s.m_best["medal:" + c.m_id] = static_cast<int>( won );
    return won;
}

MedalE medalOf( const SettingsS &s, int index )
{
    const CourseSpecS &c = course( index );
    int                m = std::clamp( bestOf( s, "medal:" + c.m_id ), 0, 3 );
    for ( const char *length : { "9", "9b", "18" } )
        if ( const int best = bestOf( s, roundKey( c.m_id, length ) ); best > 0 )
            m = std::max( m, static_cast<int>( medalFor( best - parOf( c, length ), length[0] == '9' ? 9 : 18, 0 ) ) );
    return static_cast<MedalE>( m );
}

const char *medalName( MedalE medal )
{
    switch ( medal )
    {
    case MedalE::BRONZE: return L( "Bronze", "Bronze" );
    case MedalE::SILVER: return L( "Silber", "Silver" );
    case MedalE::GOLDEN: return L( "Gold", "Gold" );
    default: return "–";
    }
}

}   // namespace evergreen
