/**
 * @file MatchPlay.cpp
 * @brief Match play's rules and texts.
 * @author Rene Weller
 */
#include "MatchPlay.h"

#include "Lang.h"

#include <cstdio>
#include <cstdlib>

namespace evergreen
{

int matchHoleResult( int a, int b )
{
    return a < b ? 1 : a > b ? -1 : 0;
}

void matchAddHole( MatchS &m, int a, int b )
{
    if ( matchDecided( m ) ) return;
    const int r = matchHoleResult( a, b );
    m.m_lastResult = r;
    m.m_results.push_back( r );
    m.m_up += r;
    m.m_wonA += r > 0;
    m.m_wonB += r < 0;
    ++m.m_played;
}

bool matchDecided( const MatchS &m )
{
    return m.m_played >= m.m_total || std::abs( m.m_up ) > matchHolesLeft( m );
}

bool matchDormie( const MatchS &m )
{
    return m.m_up != 0 && std::abs( m.m_up ) == matchHolesLeft( m );
}

std::string matchStatusText( const MatchS &m, const std::string &nameA, const std::string &nameB )
{
    char buf[160];
    if ( m.m_up == 0 ) return L( "Gleichstand", "All square" );
    const std::string &who = m.m_up > 0 ? nameA : nameB;
    std::snprintf( buf, sizeof( buf ), L( "%s %d auf%s", "%s %d up%s" ), who.c_str(), std::abs( m.m_up ), matchDormie( m ) ? " · dormie" : "" );
    return buf;
}

std::string matchResultText( const MatchS &m )
{
    char      buf[64];
    const int lead = std::abs( m.m_up ), left = matchHolesLeft( m );
    if ( lead == 0 ) return L( "geteilt", "halved" );
    if ( left > 0 )
        std::snprintf( buf, sizeof( buf ), "%d & %d", lead, left );
    else
        std::snprintf( buf, sizeof( buf ), L( "%d auf", "%d up" ), lead );
    return buf;
}

bool matchConcedes( float distance, int up, int strokesOwn, int strokesOther, bool ownFinished )
{
    if ( distance <= 0.9f ) return true;
    // When holing it cannot win the hole for the putting side, and missing it cannot lose it, a friendly rival waves
    // it away from a little further too.
    if ( ownFinished && distance <= 2.0f && strokesOther + 1 >= strokesOwn && up >= 0 ) return true;
    return false;
}

}   // namespace evergreen
