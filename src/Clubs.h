/**
 * @file Clubs.h
 * @brief The set of clubs: what each carries, how high it launches, how much it spins; the ball speed that gives a
 *        carry, found once by flying the ball (so the carries stay right whatever the aerodynamics are tuned to).
 * @author Rene Weller
 */
#pragma once

#include "Surface.h"

namespace evergreen
{

/** @brief Kinds of club. */
enum class ClubKindE : int
{
    WOOD,     ///< driver and fairway woods
    IRON,     ///< irons
    WEDGE,    ///< wedges
    PUTTER    ///< the putter
};

/** @brief A club. */
struct ClubS
{
    const char *m_short;    ///< short name on the HUD ("1W", "7E"/"7I" via clubName())
    const char *m_nameDe;   ///< full name (German)
    const char *m_nameEn;   ///< full name (English)
    ClubKindE   m_kind;     ///< kind
    float       m_carry;    ///< carry of a full shot for an average golfer in calm air (m)
    float       m_launch;   ///< launch angle (deg)
    float       m_spin;     ///< backspin of a full shot (rpm)
    float       m_length;   ///< length (m; the golfer's address)
    float       m_lie;      ///< the shaft's angle to the ground at address (deg)
};

/** @return how many clubs there are */
int clubCount();

/**
 * @param[in] i  0 .. clubCount() - 1 (clamped); 0 is the driver, the last the putter
 * @return the club
 */
const ClubS &club( int i );

/** @return the putter's index */
int putterIndex();

/**
 * @param[in] i  a club
 * @return its name in the language in use ("Driver", "7er-Eisen" / "7 iron")
 */
const char *clubName( int i );

/**
 * @brief The ball speed that carries a share of the club's full carry with its launch and spin, in calm air on flat
 *        ground (calibrated once by flying the ball).
 * @param[in] i      a club (not the putter)
 * @param[in] share  0.05 .. 1.25 of the full carry
 * @return m/s
 */
float launchSpeed( int i, float share );

/**
 * @param[in] i    a club
 * @param[in] lie  where the ball lies
 * @param[in] tee  the shot is from the tee box (the driver is only played from there)
 * @return the club may be played from there
 */
bool clubAllowed( int i, SurfaceE lie, bool tee );

}   // namespace evergreen
