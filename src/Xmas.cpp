/**
 * @file Xmas.cpp
 * @brief Christmas time: the date, the setting, the switch, and the season that goes with it (Xmas.h).
 * @author Rene Weller
 */
#include "Xmas.h"

#include "BallLook.h"
#include "Lang.h"
#include "Stickers.h"
#include "Weather.h"

#include <ctime>

namespace evergreen
{

namespace
{

bool g_xmas = false;   ///< it is Christmas in what is being shown

}   // namespace

bool xmasDate( int month, int day )
{
    return ( month == 12 && day >= 20 ) || ( month == 1 && day <= 6 );
}

bool xmasDecide( int setting, int launch, bool scripted, int month, int day )
{
    if ( launch >= 0 ) return launch > 0;
    if ( scripted ) return false;
    if ( setting == static_cast<int>( XmasWishE::ON ) ) return true;
    if ( setting == static_cast<int>( XmasWishE::OFF ) ) return false;
    return xmasDate( month, day );
}

bool xmasBegin( const SettingsS &s, const LaunchS &o )
{
    const std::time_t now = std::time( nullptr );
    std::tm           t{};
#ifdef _WIN32
    localtime_s( &t, &now );
#else
    localtime_r( &now, &t );
#endif
    const bool on = xmasDecide( s.m_xmas, o.m_xmas, o.m_sim || o.m_demo || o.background(), t.tm_mon + 1, t.tm_mday );
    const bool changed = on != g_xmas;
    g_xmas = on;
    return changed;
}

bool xmasActive()
{
    return g_xmas;
}

bool xmasCourse()
{
    return g_xmas && activeSeason() == SeasonE::WINTER;
}

int xmasSeasonWish( int wish )
{
    return g_xmas && wish < 0 ? static_cast<int>( SeasonE::WINTER ) : wish;
}

void setXmasActive( bool on )
{
    g_xmas = on;
}

bool xmasGift( const SettingsS &s )
{
    if ( g_xmas ) return true;
    const auto it = s.m_stats.find( "xmas:gift" );
    return it != s.m_stats.end() && it->second > 0.0f;
}

void xmasHoleMoments( SettingsS &s, int par, const HoleScoreS &h )
{
    if ( !g_xmas ) return;
    s.m_stats["xmas:gift"] = 1.0f;   // unwrapped: they stay in the bag after Christmas
    if ( xmasCourse() ) stickerMoment( "xmas_snowman" );   // one greets at every decorated tee
    if ( weatherNow().m_dusk > 0.35f ) stickerMoment( "xmas_lights" );
    if ( !h.m_pickedUp && h.m_strokes < par ) stickerMoment( "xmas_birdie" );
    if ( ballLookOf( s, 0 ) == static_cast<int>( BallLookE::CANDY_CANE ) ) stickerMoment( "xmas_candy" );
}

void xmasRoundMoments()
{
    if ( g_xmas ) stickerMoment( "xmas_round" );
}

const char *xmasWishName( int setting )
{
    switch ( setting )
    {
    case static_cast<int>( XmasWishE::ON ): return L( "An", "On" );
    case static_cast<int>( XmasWishE::OFF ): return L( "Aus", "Off" );
    default: return L( "Automatisch", "Automatic" );
    }
}

}   // namespace evergreen
