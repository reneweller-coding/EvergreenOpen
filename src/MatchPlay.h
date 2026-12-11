/**
 * @file MatchPlay.h
 * @brief Match play's rules, one against one: each hole is won, lost or halved; the match is "2 up", "dormie" or
 *        "all square", and over as soon as one side leads by more holes than are left ("3 & 2"). No window needed.
 * @author Rene Weller
 */
#pragma once

#include <string>
#include <vector>

namespace evergreen
{

/** @brief A match as it stands (side A is the player, side B the rival). */
struct MatchS
{
    int m_total = 18;    ///< holes in the match
    int m_played = 0;    ///< holes played
    int m_up = 0;        ///< holes A leads by (negative: B leads)
    int m_wonA = 0;      ///< holes A won
    int m_wonB = 0;      ///< holes B won
    int m_lastResult = 0;   ///< the last hole: +1 A won it, -1 B won it, 0 halved
    std::vector<int> m_results;   ///< every hole's result (+1, -1, 0)
};

/**
 * @param[in] strokesA  side A's strokes on the hole
 * @param[in] strokesB  side B's strokes
 * @return +1 A wins the hole, -1 B wins it, 0 halved
 */
int matchHoleResult( int strokesA, int strokesB );

/**
 * @brief Adds a hole to the match.
 * @param[in,out] m         the match
 * @param[in]     strokesA  side A's strokes
 * @param[in]     strokesB  side B's strokes
 */
void matchAddHole( MatchS &m, int strokesA, int strokesB );

/** @return holes left to play */
inline int matchHolesLeft( const MatchS &m )
{
    return m.m_total - m.m_played;
}

/** @return the match is decided (one side leads by more holes than are left, or all holes are played) */
bool matchDecided( const MatchS &m );

/** @return one side is dormie: it leads by exactly as many holes as are left */
bool matchDormie( const MatchS &m );

/**
 * @param[in] m      the match
 * @param[in] nameA  side A's name ("Du" / "You")
 * @param[in] nameB  side B's name
 * @return how it stands, e.g. "Du 2 auf", "Greta 1 auf · dormie", "Gleichstand" (German or English by the language)
 */
std::string matchStatusText( const MatchS &m, const std::string &nameA, const std::string &nameB );

/**
 * @param[in] m  a decided match
 * @return the result in the classic short form: "3 & 2", "1 auf" / "1 up", "geteilt" / "halved"
 */
std::string matchResultText( const MatchS &m );

/**
 * @param[in] distance  the putt's length (m)
 * @param[in] up        the conceding side's lead before this hole
 * @param[in] strokesOwn       the conceding side's strokes on the hole (finished or not)
 * @param[in] strokesOther     the putting side's strokes so far
 * @param[in] ownFinished      the conceding side has holed out
 * @return the computer gives the putt: short ones always, a little longer when it cannot change the hole
 */
bool matchConcedes( float distance, int up, int strokesOwn, int strokesOther, bool ownFinished );

}   // namespace evergreen
