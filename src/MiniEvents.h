/**
 * @file MiniEvents.h
 * @brief Little joys between the shots (PLAN_0.5 1D): the hole-out moments of each course (Lindenhain's sparrows
 *        flutter up, a fish jumps at the Silbersee, gulls circle crying over the Dünenkamm, leaves fall from the
 *        nearest beech at Goldbuche, a marmot pops up and whistles on the Almwiese, petals burst in the Kirschgarten,
 *        a sheep bleats and bees rise on the Heidekamp, the village bell rings over the Rebenhang) and the rare
 *        mini-events ("Kleine Überraschungen", settings key surprises): a squirrel steals the ball from the tee when
 *        the player hesitates long and sheepishly brings it back; a duck waddles over the green and waits politely
 *        before a putt; a molehill pops up beside a missed short putt; a butterfly lands on the ball on the green.
 *
 * Rules: each mini-event at most once per round, never started during the swing or the ball's flight (one under way
 * ends when the swing starts; while the squirrel holds the ball the swing waits, joysHoldSwing()), never touching the
 * ball or the score: the stolen ball is only not drawn (joysBallHidden()) and the squirrel's is a look-alike.
 *
 * The animals are the critters' own models and moves (Critters.h's public API: kindOps(), makeCritter(), the posing
 * helpers, ToonList), owned by a decor layer of their own (MiniEvents.cpp). The game tells the layer what is going on
 * with joysSetPlay() every frame.
 *
 * @author Rene Weller
 */
#pragma once

#include "raylib.h"

#include <memory>

namespace evergreen
{

/** @brief What the game is doing, for the little joys (set every frame by Game). */
struct JoyPlayS
{
    bool    m_inRound = false;    ///< a round is played (not the title or a menu page)
    bool    m_aiming = false;     ///< the aim screen
    bool    m_busy = false;       ///< the swing, the ball's flight or its replay
    bool    m_computer = false;   ///< the computer's turn (the demo, a rival)
    bool    m_putt = false;       ///< the shot set up (or flying) is a putt
    bool    m_onTee = false;      ///< the hole's first stroke, from the tee
    float   m_aimTime = 0.0f;     ///< seconds on the aim screen for this shot
    int     m_player = 0;         ///< whose turn it is
    Vector3 m_ball{};             ///< the ball (at rest while aiming)
    float   m_teeLift = 0.0f;     ///< the ball sits this high on its tee peg
    Vector3 m_golfer{};           ///< the golfer's feet
    float   m_golferYaw = 0.0f;   ///< the golfer faces (rad about y)
};

/** @brief The mini-events. */
enum class MiniE : int
{
    NONE = 0,    ///< none
    SQUIRREL,    ///< the squirrel steals the ball from the tee and brings it back
    DUCK,        ///< a duck waddles over the green and waits politely
    MOLE,        ///< a molehill beside a missed short putt
    BUTTERFLY,   ///< a butterfly lands on the ball on the green
    COUNT        ///< how many
};

/** @brief The squirrel's steps. */
enum class SquirrelStepE : int
{
    COME = 0,   ///< hops to the ball
    GRAB,       ///< takes it (from here the real ball is not drawn)
    RUN,        ///< off with it a few metres
    SIT,        ///< sits holding it, looks at the golfer, ears down
    BACK,       ///< hops back with it
    PUT,        ///< puts it down where it was (drawn again from the start of this step)
    LEAVE,      ///< hops off
    DONE        ///< gone
};

/**
 * @brief The squirrel's timing (no GPU; the sim suite runs it): which step, how long each takes, when the ball is
 *        held.
 */
struct SquirrelScriptS
{
    SquirrelStepE m_step = SquirrelStepE::COME;   ///< where it is
    float         m_t = 0.0f;                    ///< seconds in the step
    bool          m_hurry = false;               ///< the player wants to swing: straight back

    /**
     * @brief Moves on (the walking steps end when the layer says it arrived, or after their time).
     * @param[in] dt       seconds
     * @param[in] arrived  the squirrel reached the step's place (COME, RUN, BACK, LEAVE)
     */
    void update( float dt, bool arrived );

    /** @return the ball is in its paws (not drawn at its place) */
    bool holding() const { return m_step >= SquirrelStepE::GRAB && m_step < SquirrelStepE::PUT; }

    /** @brief The player pressed swing: it returns at once. */
    void hurry();
};

/**
 * @brief When which mini-event starts (no GPU; the sim suite runs it): the round's dice, the waits, once per round,
 *        never during the swing or the flight.
 */
class MiniDirector
{
public:
    /**
     * @brief A new round: every event may come once, each with its chance.
     * @param[in] seed  the round's dice
     */
    void roundStart( unsigned seed );

    /**
     * @brief Forces one event to come at its first chance, with short waits (close-ups, tests).
     * @param[in] k  the event
     */
    void force( MiniE k );

    /** @return the forced event (NONE in normal play) */
    MiniE forced() const { return m_force; }

    /**
     * @brief A putt came to rest short of the hole: the mole may come.
     * @param[in] distance  from the cup (m)
     */
    void missedPutt( float distance );

    /**
     * @brief Decides what starts now.
     * @param[in] p        the play
     * @param[in] enabled  the option is on (forced events come anyway)
     * @param[in] winter   the season (no butterflies, the moles sleep)
     * @param[in] dt       seconds
     * @return the event to start (NONE)
     */
    MiniE update( const JoyPlayS &p, bool enabled, bool winter, float dt );

    /** @brief The event under way ended (or could not be shown). */
    void end();

    /** @return the event under way */
    MiniE active() const { return m_active; }

    /** @return the event came this round */
    bool used( MiniE k ) const { return m_used[static_cast<int>( k )]; }

private:
    MiniE    m_active = MiniE::NONE;
    MiniE    m_force = MiniE::NONE;
    bool     m_used[static_cast<int>( MiniE::COUNT )] = {};
    bool     m_rolled[static_cast<int>( MiniE::COUNT )] = {};   ///< its dice said yes this round
    bool     m_molePending = false;
    float    m_moleWait = 0.0f;
    bool     m_wasBusy = false;
};

/** @brief The game's state for the layer (every frame, before the decor layers move). */
void joysSetPlay( const JoyPlayS &p );

/** @return what joysSetPlay() was told last */
const JoyPlayS &joysPlay();

/**
 * @brief A round starts (the mini-events' dice).
 * @param[in] seed  the round's seed
 */
void joysRoundStart( unsigned seed );

/** @return the player's ball is in the squirrel's paws: the game does not draw it at its place */
bool joysBallHidden();

/** @return the swing waits (the squirrel has the ball; a close-up's event still shows) */
bool joysHoldSwing();

/** @brief The player pressed swing while the swing waits: the squirrel brings the ball back at once. */
void joysHurry();

/** @return the director (the sim suite) */
MiniDirector &joysDirector();

class DecorLayer;

/** @return the layer of the little joys without a GPU (the sim suite: the animals move, nothing is built or drawn) */
std::unique_ptr<DecorLayer> makeJoysLayerHeadless();

/**
 * @brief Counts a headless layer's animals and bits (the sim suite).
 * @param[in] layer  a layer from makeJoysLayerHeadless()
 * @param[in] what   0 every animal and bit of a moment, 1 the squirrel, 2 the duck, 3 the mole, 4 the butterfly
 * @return how many
 */
int joysLayerCount( const DecorLayer &layer, int what );

}   // namespace evergreen
