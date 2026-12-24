/**
 * @file Shot.h
 * @brief The shot: its setup (club, type, impact point, aim, power shot), the three-click swing meter (or the two-click
 *        assist), and the ball's launch from both; the club and type suggestions.
 *
 * The meter: the first click starts the marker, which climbs from 0 to full power; the second click sets the power and
 * sends it back down; the third click must come when it passes the impact line at 0. Early is a hook (positive
 * error), late a slice; the window is narrower from the rough and the sand, with a power shot, on hard. Inside a
 * quarter of the window the shot is perfect. Nothing is ever mashed: every input is a timed click.
 *
 * @author Rene Weller
 */
#pragma once

#include "Ball.h"
#include "Characters.h"
#include "Config.h"
#include "Favourite.h"
#include "MathUtil.h"
#include "Surface.h"

namespace evergreen
{

/** @brief Kinds of shot. */
enum class ShotTypeE : int
{
    NORMAL = 0,   ///< full swing
    PUNCH,        ///< low, under branches and against the wind, runs out
    LOB,          ///< high and soft
    CHIP,         ///< short and low near the green
    PUTT,         ///< rolled on the green
    COUNT         ///< how many
};

/**
 * @param[in] t  a type
 * @return its name in the language in use
 */
const char *shotTypeName( ShotTypeE t );

/** @brief How a shot is set up before the swing. */
struct ShotSetupS
{
    int       m_club = 0;                     ///< the club
    ShotTypeE m_type = ShotTypeE::NORMAL;     ///< the type
    Vector2   m_impact = { 0.0f, 0.0f };      ///< impact point on the ball -1..1 (x: - left side = draw; y: + top)
    float     m_aim = 0.0f;                   ///< direction (rad from +z towards +x)
    bool      m_powerShot = false;            ///< +10 %, a narrower window
    float     m_puttRange = 10.0f;            ///< a full putt rolls this far on a flat green (m)
    FavouriteE m_favourite = FavouriteE::NONE;   ///< the golfer's favourite shot (Favourite.h), NONE: an ordinary one
    float     m_side = 1.0f;                  ///< the favourite's curve goes to the left (+1) or the right (-1)
    float     m_lead = 0.0f;                  ///< the favourite starts this much beside the aim (rad; favouriteLead())
};

/** @brief How the swing went. */
struct SwingResultS
{
    float m_power = 1.0f;      ///< 0..1 of the meter
    float m_error = 0.0f;      ///< timing error in windows (+ early: hook; - late: slice)
    bool  m_perfect = false;   ///< inside a quarter of the window
    bool  m_missed = false;    ///< the third click never came
};

/** @brief A ball's start. */
struct BallLaunchS
{
    Vector3 m_vel{};    ///< m/s
    Vector3 m_spin{};   ///< rad/s
};

/**
 * @brief The ball's launch from a setup and a swing.
 * @param[in] setup  the setup
 * @param[in] swing  the swing
 * @param[in] golfer the character
 * @param[in] lie    where the ball lies
 * @return the launch
 */
BallLaunchS computeLaunch( const ShotSetupS &setup, const SwingResultS &swing, const CharacterS &golfer, SurfaceE lie );

/**
 * @brief The carry a full swing gives, roughly (from the club table, not flown).
 * @param[in] setup   the setup
 * @param[in] golfer  the character
 * @param[in] lie     the lie
 * @return metres (for a putt: its range)
 */
float nominalCarry( const ShotSetupS &setup, const CharacterS &golfer, SurfaceE lie );

/**
 * @brief The meter's accuracy window.
 * @param[in] setup   the setup
 * @param[in] golfer  the character
 * @param[in] lie     the lie
 * @param[in] diff    the difficulty
 * @return half its width in meter units (the meter runs 0..1)
 */
float meterWindow( const ShotSetupS &setup, const CharacterS &golfer, SurfaceE lie, const DifficultyS &diff );

/**
 * @brief The club that carries a distance from a lie (the auto club assist; also the start for the player's choice).
 * @param[in] distance  to the target (m)
 * @param[in] lie       the lie
 * @param[in] tee       from the tee box
 * @param[in] golfer    the character
 * @param[in] tailwind  the wind along the shot (m/s, + from behind)
 * @return the club
 */
int suggestClub( float distance, SurfaceE lie, bool tee, const CharacterS &golfer, float tailwind );

/**
 * @brief The shot type for a lie and a distance (the auto type assist).
 * @param[in] distanceToPin  m
 * @param[in] lie            the lie
 * @return the type
 */
ShotTypeE suggestType( float distanceToPin, SurfaceE lie );

/**
 * @param[in] distance  to the hole (m)
 * @return the putt's range that suits it (3, 6, 10, 15, 20, 30 or 45 m)
 */
float puttRangeFor( float distance );

/** @brief Where the pin is on the power meter. */
struct PinPowerS
{
    float m_power = 1.0f;     ///< the power after which the ball comes to rest at the pin (a putt: a little past it)
    bool  m_reach = true;     ///< it gets there at all
    float m_short = 0.0f;     ///< m left to the pin after full power, if not
};

/**
 * @brief The power for the pin from the ball's real way over the ground: the run after the landing, slopes and wet
 *        grass are in it (trees are not; the wind only as far as the world carries any).
 * @param[in] world   the hole, the wind and the pin
 * @param[in] ball    where the ball lies
 * @param[in] setup   the setup (the aim is ignored: straight at the pin)
 * @param[in] golfer  the character
 * @param[in] lie     the lie
 * @return the power
 */
PinPowerS powerToPin( const BallWorldS &world, Vector3 ball, const ShotSetupS &setup, const CharacterS &golfer, SurfaceE lie );

/** @brief Where to aim a putt so that the green's slope brings it to the hole. */
struct PuttAimS
{
    float   m_aim = 0.0f;       ///< the aim (rad from +z towards +x)
    Vector3 m_point{};          ///< the aim point: on the aim line at the hole's distance, on the green
    float   m_miss = 0.0f;      ///< m the best line still passes the hole by (sideways)
    float   m_break = 0.0f;     ///< m between the aim point and the hole
    bool    m_valid = false;    ///< worked out
};

/**
 * @brief Reads a putt: rolls it on the real green at a power and turns the aim until the ball passes through the hole
 *        (the cup itself taken away), as a player reads the break.
 * @param[in] world   the hole and the pin
 * @param[in] ball    where the ball lies
 * @param[in] setup   the putt's setup (its range; the aim is ignored)
 * @param[in] golfer  the character
 * @param[in] power   the stroke's power (the power mark: powerToPin())
 * @return the line and its aim point
 */
PuttAimS puttAimPoint( const BallWorldS &world, Vector3 ball, const ShotSetupS &setup, const CharacterS &golfer, float power );

/**
 * @brief The metres the meter's scale shows at a power: what the ball carries (a putt: rolls) on flat ground without
 *        wind from a perfect strike (the same number the preview and the recommended power use).
 * @param[in] setup   the setup
 * @param[in] golfer  the character
 * @param[in] lie     the lie
 * @param[in] power   0..1 of the meter
 * @return metres
 */
float distanceAtPower( const ShotSetupS &setup, const CharacterS &golfer, SurfaceE lie, float power );

/** @brief Where a point lies against the pin, seen along the line of play. */
struct PinOffsetS
{
    float m_along = 0.0f;   ///< m past the pin (positive: long, negative: short)
    float m_right = 0.0f;   ///< m to the right of the pin (negative: left), looking from the origin to the pin
};

/**
 * @brief The point's place against the pin along the line from where the shot began to the pin.
 * @param[in] origin  where the shot is played from
 * @param[in] pin     the pin
 * @param[in] point   the ball, or where the aim line crosses the pin's distance
 * @return the offset (right is the golfer's right: the world's -x when facing +z)
 */
PinOffsetS pinOffset( Vector3 origin, Vector3 pin, Vector3 point );

/** @brief The swing meter. */
class SwingMeter
{
public:
    /** @brief Its states. */
    enum class StateE : int
    {
        IDLE,      ///< waiting for the first click
        RISING,    ///< the power climbs
        FALLING,   ///< back down to the impact line
        DONE       ///< the swing is over (result())
    };

    /**
     * @brief Gets the meter ready for a shot.
     * @param[in] window      half the accuracy window (meterWindow())
     * @param[in] riseTime    seconds from 0 to full power
     * @param[in] twoClick    the accuracy click is done for the player
     * @param[in] recommend   the power mark (negative: none)
     */
    void arm( float window, float riseTime, bool twoClick, float recommend );

    /** @brief A click: start, power, accuracy. */
    void click();

    /**
     * @brief Moves the marker.
     * @param[in] dt  seconds
     */
    void update( float dt );

    /**
     * @brief Holds the marker still (test runs: --meter).
     * @param[in] power  where
     * @param[in] set    the power is set (the marker falls) instead of rising
     */
    void hold( float power, bool set );

    /**
     * @brief The drawn swing (SwingStick.h): the marker stands where the club is drawn back to.
     * @param[in] power  0..1
     */
    void draw( float power );

    /**
     * @brief The drawn swing goes through: the power is set, the marker runs with it back to the impact line.
     * @param[in] power   the power set
     * @param[in] marker  where the club is now (1..0 of the meter)
     */
    void through( float power, float marker );

    /**
     * @brief The drawn swing strikes: the meter is done, as after the third click.
     * @param[in] power  the power
     * @param[in] error  the error in windows
     * @param[in] clean  it may be perfect
     */
    void strike( float power, float error, bool clean = true );

    /** @brief The drawn swing was led back: the meter waits again as arm() left it. */
    void cancel();

    /** @return the state */
    StateE state() const { return m_state; }
    /** @return the marker (-0.3 .. 1) */
    float marker() const { return m_marker; }
    /** @return the power set by the second click (or the marker while rising) */
    float power() const { return m_state == StateE::RISING ? m_marker : m_power; }
    /** @return half the window */
    float window() const { return m_window; }
    /** @return the power mark (negative: none) */
    float recommend() const { return m_recommend; }
    /** @param[in] power  the power mark (negative: none) */
    void setRecommend( float power ) { m_recommend = power; }
    /** @return the swing's result (valid when DONE) */
    const SwingResultS &result() const { return m_result; }
    /** @return seconds since the first click */
    float time() const { return m_time; }
    /** @return how forgiving it is for the drawn swing: 1 = an average golfer's window on normal (SwingStick.h) */
    float tolerance() const { return m_window * m_riseTime / 0.065f; }
    /** @return seconds the marker needs from the power to the impact line once it falls */
    float fallTime() const { return m_power * m_riseTime / FallSpeedUp; }
    /** @return the marker falls this much faster than it rose */
    static constexpr float FallSpeedUp = 1.25f;

private:
    StateE       m_state = StateE::IDLE;
    float        m_marker = 0.0f;
    float        m_power = 0.0f;
    float        m_window = 0.06f;
    float        m_riseTime = 1.0f;
    bool         m_twoClick = false;
    float        m_recommend = -1.0f;
    float        m_time = 0.0f;
    SwingResultS m_result;

    /** @brief Ends the swing at the marker's place. */
    void finish( float error, bool missed );
};

}   // namespace evergreen
