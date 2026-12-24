/**
 * @file Favourite.h
 * @brief The favourite shot (PLAN_0.8, 6): each golfer has one real golf shot of their own. Three clean strikes fill it, then
 *        it is chosen like the power shot, one shot long.
 *
 * | golfer  | shot            | what it does to the launch                                                             |
 * |---------|-----------------|----------------------------------------------------------------------------------------|
 * | Ole     | STINGER         | half the launch angle, little backspin: under the wind, a long run                     |
 * | Tilda   | STOPPER         | higher, nearly twice the backspin: comes down steeply, bites, runs half as far         |
 * | Hinnerk | STRAIGHT        | the errors halved in a wider window, 5 % shorter                                       |
 * | Mats    | FLOP            | the wedge laid open, 60 degrees up, about 40 m far, hardly any run                     |
 * | Frieda  | CALM_PUTT       | the whole line is shown, the errors halved in a wider window                           |
 * | Juna    | BEND            | starts to one side and curves back to the aim, left or right                           |
 * | Bruno   | BIG_DRIVE       | from the tee with a wood: 9 % more carry (the power shot: 10 %), a narrower window     |
 * | Selma   | WIND_READER     | starts into the wind by as much as it drifts: lands on the aim line                    |
 *
 * The shot is a part of the setup (ShotSetupS::m_favourite, m_side, m_lead) and computeLaunch() is the one place that
 * knows what it does: the preview, the power mark, the planner of the computer golfers and the strike all ask it, so what
 * is shown is what flies. A setup without a favourite launches bit for bit as before (sim suite "swing").
 *
 * The rules are the power shot's: allowed everywhere, for everybody the same, never together with it. The charge belongs to a
 * player and a round; a taken-back shot gives it back as it was.
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"
#include "Surface.h"

#include <string>

namespace evergreen
{

struct BallWorldS;
struct CharacterS;
struct ShotSetupS;
struct SwingResultS;

/** @brief The favourite shots (the numbers are in the custom golfers' texts and never change). */
enum class FavouriteE : int
{
    NONE = 0,          ///< an ordinary shot; a golfer without one (averageCharacter())
    STINGER = 1,       ///< the flat long one under the wind
    STOPPER = 2,       ///< the one that stops on the green
    STRAIGHT = 3,      ///< the safe straight one
    FLOP = 4,          ///< the magic lob round the green
    CALM_PUTT = 5,     ///< the calm putt
    BEND = 6,          ///< the curve round the trees
    BIG_DRIVE = 7,     ///< the big drive
    WIND_READER = 8,   ///< the wind reader's
    COUNT = 9          ///< how many
};

/** @brief How many clean strikes fill it. */
constexpr int FavouriteFull = 3;

/** @brief A player's way to it: clean strikes since the last one. */
struct FavouriteChargeS
{
    int m_now = 0;      ///< clean strikes, FavouriteFull at most
    int m_before = 0;   ///< ... before the last shot

    /** @return it is ready */
    bool full() const { return m_now >= FavouriteFull; }

    /**
     * @brief A shot was struck.
     * @param[in] used   it was the favourite: the charge is spent (whatever came of it)
     * @param[in] clean  it was clean (favouriteClean())
     * @return one more counts
     */
    bool strike( bool used, bool clean )
    {
        m_before = m_now;
        if ( used )
            m_now = 0;
        else if ( clean && !full() )
        {
            ++m_now;
            return true;
        }
        return false;
    }

    /** @brief The last shot was taken back: as it was before it. */
    void takeBack() { m_now = m_before; }
};

/** @brief What a favourite does to an ordinary full swing (or a putt). */
struct FavouriteShapeS
{
    float m_launch = 1.0f;   ///< factor on the club's launch angle
    float m_add = 0.0f;      ///< degrees added
    float m_spin = 1.0f;     ///< factor on its backspin
    float m_carry = 1.0f;    ///< factor on the club's carry
    float m_window = 1.0f;   ///< factor on the meter's window
    float m_error = 1.0f;    ///< factor on what a timing error does to direction and curve
    float m_side = 0.0f;     ///< sidespin of its own (share of the curve's base, towards ShotSetupS::m_side)
};

/** @return the shape of a favourite (NONE: an ordinary shot's) */
const FavouriteShapeS &favouriteShape( FavouriteE f );

/** @return the sidespin that FavouriteShapeS::m_side is a share of (rad/s): the same base as a timing error's curve */
float favouriteCurve( int club );

/** @return its name in the language in use */
const char *favouriteName( FavouriteE f );

/** @return what it does, one short sentence */
const char *favouriteLine( FavouriteE f );

/** @return where it can be played, a few words ("nur auf dem Grün") */
const char *favouriteWhere( FavouriteE f );

/**
 * @brief Whether a favourite can be played from here with this club.
 * @param[in] f      the favourite
 * @param[in] club   the club
 * @param[in] lie    where the ball lies
 * @param[in] tee    from the tee box
 * @param[in] toPin  metres to the pin
 * @return it can
 */
bool favouriteFits( FavouriteE f, int club, SurfaceE lie, bool tee, float toPin );

/**
 * @brief The club for a favourite from here: the one chosen when it fits, else the nearest that does.
 * @param[in] f      the favourite
 * @param[in] club   the club chosen
 * @param[in] lie    where the ball lies
 * @param[in] tee    from the tee box
 * @param[in] toPin  metres to the pin
 * @return the club, or -1: not from here
 */
int favouriteClub( FavouriteE f, int club, SurfaceE lie, bool tee, float toPin );

/**
 * @brief The ball speed that carries a share of the club's full carry with the favourite's launch and spin (flown once per
 *        club and favourite, as launchSpeed()).
 * @param[in] f      the favourite (one with a full swing)
 * @param[in] club   the club
 * @param[in] share  of the club's full carry
 * @return m/s
 */
float favouriteSpeed( FavouriteE f, int club, float share );

/**
 * @brief How far to the side the shot must start so that it comes down on the aim line: the BEND's in calm air (the wind is
 *        the player's to allow for, as with every shot), the WIND_READER's in the wind as it blows.
 * @param[in] world   the hole and the wind
 * @param[in] ball    where the ball lies
 * @param[in] setup   the setup (its lead is ignored)
 * @param[in] golfer  the character
 * @param[in] lie     the lie
 * @param[in] power   the power it is meant for (the power mark)
 * @return the lead (rad, for ShotSetupS::m_lead); 0 for the other shots
 */
float favouriteLead( const BallWorldS &world, Vector3 ball, const ShotSetupS &setup, const CharacterS &golfer,
                     SurfaceE lie, float power );

/**
 * @brief Whether a strike counts for the charge: at least "Gut!" (inside half the window), no tap-in. With the two-click
 *        assist, whose accuracy is done for the player, the power decides: within 4 % of the power mark.
 * @param[in] r         the swing
 * @param[in] putt      it was a putt
 * @param[in] toPin     metres to the pin before it
 * @param[in] twoClick  the two-click assist is on
 * @param[in] mark      the power mark (1 when the pin is out of reach)
 * @return it was clean
 */
bool favouriteClean( const SwingResultS &r, bool putt, float toPin, bool twoClick, float mark );

}   // namespace evergreen
