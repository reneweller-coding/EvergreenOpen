/**
 * @file Autopilot.h
 * @brief The computer golfer: plans a shot by flying candidate shots through the real physics (clubs, aim, power,
 *        types), values where they end, picks the one that forgives its own errors best, and swings it with
 *        human-like errors: distance and direction scatter by club, lie and skill, putting reads that miss some of
 *        the break, now and then a fluffed shot, and a little nervousness under pressure. Used by --demo, the sim
 *        checks, the rivals (tournament, match play) and the auto-aim assist (a skill-1 pilot plans without errors).
 * @author Rene Weller
 */
#pragma once

#include "Round.h"

namespace evergreen
{

/** @brief A planned shot. */
struct ShotPlanS
{
    ShotSetupS m_setup;            ///< club, type, aim, putt range
    float      m_power = 1.0f;     ///< meter power to aim for
    float      m_value = 99.0f;    ///< expected strokes to hole out after it
    Vector3    m_rest{};           ///< where it was seen to end without errors
    SurfaceE   m_restLie = SurfaceE::ROUGH;   ///< ... on what
};

/** @brief The calibrated skill levels (balance suite: an 18-hole round's average against par). */
enum class SkillLevelE : int
{
    BEGINNER = 0,   ///< about +14 .. +20
    CLUB,           ///< about +6 .. +10
    GOOD,           ///< about -1 .. +3
    PRO,            ///< about -6 .. -3
    COUNT           ///< how many
};

/**
 * @param[in] level  a level
 * @return its skill 0..1 (calibrated by the balance suite)
 */
float skillOf( SkillLevelE level );

/**
 * @param[in] level  a level
 * @return its name (German or English by the language)
 */
const char *skillLevelName( SkillLevelE level );

/** @brief How a computer golfer's game leans (the rivals' styles); 1 is neutral everywhere. */
struct PlayStyleS
{
    float m_fullShots = 1.0f;   ///< factor on the scatter of full shots
    float m_shortGame = 1.0f;   ///< factor on the scatter of chips, pitches and sand shots
    float m_putting = 1.0f;     ///< factor on the putting errors (pace, line, read)
    float m_mistakes = 1.0f;    ///< factor on the chance of a fluffed shot
    float m_streaky = 0.0f;     ///< 0..1: how much the form swings from hole to hole
};

/**
 * @brief How many strokes it takes, on average, to hole out from a point (the planner's yardstick).
 * @param[in] terrain  the hole
 * @param[in] pos      the ball
 * @return strokes
 */
float positionValue( const Terrain &terrain, Vector3 pos );

/** @brief A way a computer golfer is sent along: landing spots one after the other (a master hole's two ways, Master.h). */
struct RouteS
{
    std::vector<Vector2> m_spots;              ///< the landing spots from the tee on
    bool                 m_inReach = false;    ///< the bold way: from the fairway only at spots the longest club reaches (the safe way lays up only where the green is in reach)

    /** @return the spot to play at from a ball, or null: the last one is behind or right in front */
    const Vector2 *next( Vector3 ball, Vector3 pin ) const;
};

/** @brief The computer golfer. */
class Autopilot
{
public:
    /**
     * @brief Creates one.
     * @param[in] skill  0 a beginner .. 1 a master (errors shrink, the wind is read better; 1 makes none)
     * @param[in] seed   its errors
     */
    explicit Autopilot( float skill = 0.65f, unsigned seed = 1 );

    /**
     * @brief Sets the style (default: neutral).
     * @param[in] style  the style
     */
    void setStyle( const PlayStyleS &style ) { m_style = style; }

    /**
     * @brief Sets the pressure of the moment (the last holes of a close contest).
     * @param[in] pressure  0 relaxed .. 1 the deciding putt
     */
    void setPressure( float pressure ) { m_pressure = clampf( pressure, 0.0f, 1.0f ); }

    /**
     * @brief Sends the golfer along a way (default: none, the best plan wins).
     * @param[in] route  the way (it has to outlive the golfer), null: none
     */
    void setRoute( const RouteS *route ) { m_route = route; }

    /** @brief A new hole begins: a streaky golfer's form moves on. */
    void beginHole();

    /**
     * @brief Plans the next shot (with this golfer's misreads on the green).
     * @param[in] play    the hole as it stands
     * @param[in] golfer  the character
     * @return the plan
     */
    ShotPlanS plan( const HolePlay &play, const CharacterS &golfer );

    /**
     * @brief Swings a plan: the power and the timing with this golfer's errors.
     * @param[in] plan    the plan
     * @param[in] window  the meter's half window (unused: the computer's errors come from its skill)
     * @return the swing
     */
    SwingResultS swing( const ShotPlanS &plan, float window );

    /** @return clean strikes counted for the golfer's favourite shot (Favourite.h; FavouriteFull: the next plan may use it) */
    int charge() const { return m_charge; }
    /** @brief Sets them (the checks). */
    void setCharge( int strikes ) { m_charge = strikes; }

    /** @return the skill */
    float skill() const { return m_skill; }
    /** @return the form factor on the errors (1 neutral) */
    float form() const { return m_form; }

private:
    float      m_skill;             ///< 0..1
    Rng        m_rng;               ///< errors
    PlayStyleS m_style;             ///< leanings
    const RouteS *m_route = nullptr;   ///< a way to follow
    float      m_pressure = 0.0f;   ///< 0..1
    float      m_formLog = 0.0f;    ///< the streak's random walk (log of the form)
    float      m_form = 1.0f;       ///< factor on the errors this hole
    SurfaceE   m_lastLie = SurfaceE::TEE;   ///< the lie of the last planned shot (for the swing's errors)
    float      m_lastDist = 0.0f;           ///< its distance to the pin
    float      m_lastAccuracy = 0.5f;       ///< the golfer's accuracy stat
    float      m_lastPutting = 0.5f;        ///< the golfer's putting stat
    float      m_lastLine = 0.0f;           ///< how far a putt's line was off the hand's own (degrees)
    int        m_charge = 0;                ///< clean strikes for the favourite shot

    /** @brief Flies a candidate and values its end. */
    float evaluate( const HolePlay &play, const CharacterS &golfer, const ShotSetupS &s, float power, ShotPlanS *out ) const;
    /** @brief The value of a plan with this golfer's errors (the sum of five looks at it). */
    float forgiven( const HolePlay &play, const CharacterS &golfer, const ShotPlanS &c ) const;
    /** @brief The golfer's favourite shot from here, if it is charged and clearly better than the best plan. */
    void considerFavourite( const HolePlay &play, const CharacterS &golfer, ShotPlanS &best, float bestV ) const;
    /** @return the factor of this moment on every error (form, pressure) */
    float errorScale() const;
    /** @return the direction error's spread (meter windows) for a shot */
    float directionSigma( const ShotSetupS &s, SurfaceE lie ) const;
    /** @return the power's relative spread for a shot */
    float powerSigma( const ShotSetupS &s, SurfaceE lie, float distance ) const;
};

/** @brief What a computer golfer did on a hole, a little more than the card says (for the balance table). */
struct PilotHoleS
{
    HoleScoreS m_score;            ///< the card's cell
    bool       m_stuck = false;    ///< a shot never came to rest (a bug)
    int        m_shots = 0;        ///< shots struck
};

/**
 * @brief Plays a whole hole with a computer golfer, without a window (sims, the rivals' rounds).
 * @param[in]     terrain    the hole
 * @param[in,out] pilot      the golfer's mind (its form moves on: beginHole() is called)
 * @param[in]     golfer     the character
 * @param[in]     seed       the hole's wind and deflections
 * @param[in]     windScale  the difficulty's wind factor
 * @param[in]     limit      strokes at which the hole is picked up (0: three times par)
 * @param[in,out] favourites counts the favourite shots played (may be nullptr)
 * @return what happened
 */
PilotHoleS pilotPlayHole( const Terrain &terrain, Autopilot &pilot, const CharacterS &golfer, unsigned seed, float windScale = 1.0f,
                          int limit = 0, int *favourites = nullptr );

}   // namespace evergreen
