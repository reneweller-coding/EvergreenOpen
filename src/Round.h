/**
 * @file Round.h
 * @brief The rules: one hole played shot by shot (strokes, penalties and drops, holing out, picking up), and a round
 *        of holes with its scorecard. No window needed: the game, the autopilot and the sim checks share it.
 * @author Rene Weller
 */
#pragma once

#include "Ball.h"
#include "Rng.h"
#include "Shot.h"
#include "Terrain.h"
#include "Wind.h"

#include <string>
#include <vector>

namespace evergreen
{

/** @brief How a shot ended. */
enum class OutcomeE : int
{
    NONE,     ///< still moving
    REST,     ///< lies somewhere playable
    HOLED,    ///< in the cup
    WATER,    ///< penalty, dropped
    OB,       ///< penalty, played again from where it was
    PICKUP    ///< too many strokes: the hole is over
};

/** @brief One hole being played. */
class HolePlay
{
public:
    /**
     * @brief Starts the hole: the ball on the tee.
     * @param[in] terrain    the hole (must outlive this)
     * @param[in] seed       wind gusts, tree deflections
     * @param[in] windScale  the difficulty's wind factor
     */
    void start( const Terrain &terrain, unsigned seed, float windScale = 1.0f );

    /**
     * @brief Puts the ball somewhere else (the checks, --start approach|green).
     * @param[in] p  x, z
     */
    void placeBall( Vector2 p );

    /**
     * @brief Hits the ball.
     * @param[in] launch  its start
     */
    void hit( const BallLaunchS &launch );

    /**
     * @brief Moves time on: the ball in fixed steps, the wind's clock.
     * @param[in]  dt      seconds
     * @param[out] events  what the ball did (may be nullptr)
     * @return how the shot ended this frame (NONE while it moves or nothing was hit)
     */
    OutcomeE update( float dt, std::vector<BallEventS> *events );

    /**
     * @brief Adds a spin to the ball in the air (the arcade spin while it flies).
     * @param[in] back  backspin (rad/s)
     * @param[in] side  sidespin (rad/s, + left)
     */
    void nudgeSpin( float back, float side );

    /** @return the ball */
    const BallS &ball() const { return m_ball; }
    /** @return the ball is moving */
    bool moving() const { return m_ball.m_phase == BallPhaseE::FLIGHT || m_ball.m_phase == BallPhaseE::ROLL; }
    /** @return strokes so far, penalties included */
    int strokes() const { return m_strokes; }
    /** @return the hole is over (holed or picked up) */
    bool finished() const { return m_finished; }
    /** @return holed (not picked up) */
    bool holed() const { return m_holed; }
    /** @return where the ball lies now */
    Vector3 ballPos() const { return m_ball.m_pos; }
    /** @return the lie */
    SurfaceE lie() const { return m_terrain->surfaceAt( m_ball.m_pos.x, m_ball.m_pos.z ); }
    /** @return the ball lies on the tee box and no shot was played yet */
    bool onTee() const { return m_strokes == 0; }
    /** @return metres to the cup (in xz) */
    float distanceToPin() const;
    /** @return the hole */
    const Terrain &terrain() const { return *m_terrain; }
    /** @return the wind */
    const Wind &wind() const { return m_wind; }
    /** @return the wind's clock */
    float windTime() const { return m_windTime; }
    /** @return the difficulty's wind factor */
    float windScale() const { return m_windScale; }
    /** @param[in] help  0..1: the help at the cup for the coming shot (BallWorldS::m_cupHelp) */
    void setCupHelp( float help ) { m_cupHelp = help; }
    /** @return the flagstick is in (it comes out once the ball is on the green) */
    bool flagIn() const { return m_flagIn; }
    /** @return the world the ball flies through now (for previews and the planner) */
    BallWorldS world() const;
    /** @return the strokes at which the hole ends anyway (three times par unless set otherwise) */
    int pickupAt() const { return m_limit > 0 ? m_limit : 3 * m_terrain->hole().m_par; }
    /**
     * @brief Sets the stroke limit.
     * @param[in] strokes  strokes at which the hole is picked up (0: three times par)
     */
    void setStrokeLimit( int strokes ) { m_limit = strokes; }
    /**
     * @brief Syncs the wind's clock (hot seat: every player's ball sees the same gusts).
     * @param[in] t  seconds
     */
    void setWindTime( float t ) { m_windTime = t; }
    /**
     * @param[in] radius  metres
     * @return the ball lies on the green, at rest, within the radius of the cup (a gimme)
     */
    bool gimmeAvailable( float radius ) const;
    /** @brief Gives the putt: one stroke more, the ball is in. */
    void giveGimmie();
    /** @return the last shot can be taken back (a mulligan) */
    bool canTakeBack() const { return m_undoValid && !m_finished && !moving(); }
    /** @brief Takes the last shot back: the ball and the count as they were before it. */
    void takeBack();
    /** @brief The last shot is settled (a team has chosen its ball, TeamPlay.h): it can no longer be taken back. */
    void forgetUndo() { m_undoValid = false; }
    /** @return putts so far (strokes played from the green) */
    int putts() const { return m_st.m_putts; }
    /** @return penalty strokes so far */
    int penalties() const { return m_st.m_penalties; }
    /** @return the tee shot found the fairway (par 4 and 5 only) */
    bool fairwayHit() const { return m_st.m_fairway; }
    /** @return the green was reached in par minus two strokes or fewer */
    bool greenInRegulation() const { return m_st.m_greenAt > 0 && m_st.m_greenAt <= m_terrain->hole().m_par - 2; }
    /** @return how far the tee shot went (m; 0 for a penalty, or a par 3) */
    float driveLength() const { return m_st.m_drive; }
    /** @return the longest shot from off the green so far (m; a lost ball does not count) */
    float longestShot() const { return m_st.m_longest; }
    /** @return the length of the putt that holed out (m; 0 if the last shot was no putt) */
    float holedPutt() const { return m_st.m_puttHoled; }
    /** @return holed out from off the green with a shot that was no tee shot */
    bool chipIn() const { return m_holed && !m_st.m_gimmie && m_st.m_lastWasPutt == false && m_strokes > 1; }
    /** @return the putt was a gimme */
    bool gimmie() const { return m_st.m_gimmie; }
    /** @return where the last shot began */
    Vector3 shotOrigin() const { return m_origin; }
    /** @return the ball came to rest at a thing on the ground and got a free drop beside it (Obstacles.h) */
    bool relieved() const { return m_relief; }
    /** @return where the last shot first landed */
    Vector3 lastLanding() const { return m_ball.m_landing; }

private:
    /** @brief What a hole's statistics need to know. */
    struct StatsS
    {
        int   m_putts = 0;             ///< strokes from the green
        int   m_penalties = 0;         ///< water and out of bounds
        bool  m_fairway = false;       ///< the tee shot rests on the fairway
        bool  m_teeShotDone = false;   ///< the first shot has ended
        int   m_greenAt = 0;           ///< the stroke count when the ball first rested on the green
        float m_drive = 0.0f;          ///< the tee shot's length
        float m_longest = 0.0f;        ///< the longest shot from off the green
        float m_puttHoled = 0.0f;      ///< the length of the putt that went in
        float m_lastDist = 0.0f;       ///< the distance to the cup when the last shot was struck
        bool  m_lastWasPutt = false;   ///< the last shot was struck from the green
        bool  m_gimmie = false;        ///< the hole was finished by a gimme
    };
    /** @brief The state before the last shot (a mulligan restores it). */
    struct UndoS
    {
        BallS   m_ball;
        Vector3 m_origin{};
        int     m_strokes = 0;
        bool    m_flagIn = true;
        StatsS  m_st;
    };

    const Terrain *m_terrain = nullptr;
    StatsS         m_st;
    UndoS          m_undo;
    bool           m_undoValid = false;
    int            m_limit = 0;
    Wind           m_wind;
    float          m_windTime = 0.0f;
    float          m_cupHelp = 0.0f;      ///< the help at the cup
    float          m_windScale = 1.0f;
    BallS          m_ball;
    Vector3        m_origin{};
    int            m_strokes = 0;
    bool           m_finished = false;
    bool           m_holed = false;
    bool           m_flagIn = true;
    bool           m_relief = false;     ///< the ball got a free drop beside a thing on the ground
    float          m_accum = 0.0f;
    Rng            m_rng;

    /** @brief Finds where to drop after the water. */
    Vector3 dropPoint( Vector3 splash ) const;
};

/**
 * @brief A playable point near another one (not in water, out of bounds or sand).
 * @param[in] terrain  the hole
 * @param[in] from     the point it was lost at
 * @param[in] towards  the direction to go back (the shot's origin)
 * @return the drop
 */
Vector3 findDrop( const Terrain &terrain, Vector3 from, Vector3 towards );

/**
 * @param[in] strokes  strokes on a hole
 * @param[in] par      its par
 * @return the score's name, friendly ("Birdie!", "Par", "Bogey" ...)
 */
const char *scoreName( int strokes, int par );

/** @brief What one player did on one hole (the scorecard's cell and the statistics' input). */
struct HoleScoreS
{
    int   m_strokes = 0;           ///< strokes, penalties included
    int   m_putts = 0;             ///< putts
    int   m_penalties = 0;         ///< penalty strokes
    bool  m_fairwayHole = false;   ///< the hole has a fairway to hit (par 4 and 5)
    bool  m_fairway = false;       ///< the tee shot found it
    bool  m_gir = false;           ///< green in regulation
    bool  m_pickedUp = false;      ///< the hole was picked up at the limit
    bool  m_chipIn = false;        ///< holed from off the green
    bool  m_gimmie = false;        ///< the last putt was given
    float m_drive = 0.0f;          ///< the tee shot (m)
    float m_longest = 0.0f;        ///< the longest shot from off the green (m)
    float m_holedPutt = 0.0f;      ///< the putt that went in (m)
};

/**
 * @param[in] play  a hole played
 * @return its score cell
 */
HoleScoreS holeScoreOf( const HolePlay &play );

/** @brief A round of holes for one to four players (stroke play, hot seat). */
struct RoundS
{
    int                     m_course = 0;       ///< the course
    std::vector<int>        m_holes;            ///< the holes played, in order (indices into the course)
    int                     m_current = 0;      ///< index into m_holes
    int                     m_players = 1;      ///< 1..4
    int                     m_character[4] = { 0, 1, 2, 3 };   ///< each player's character
    std::vector<HoleScoreS> m_card[4];          ///< per player the holes played so far
    int                     m_mulligans[4] = {};   ///< take-backs left per player
    int                     m_honour[4] = { 0, 1, 2, 3 };      ///< the tee order of the next hole (first = honour)
    bool                    m_practice = false; ///< a practice round: no records
    int                     m_weather = -1;     ///< the round's weather (WeatherE, Weather.h; -1: chosen when the first hole loads)
    bool                    m_computer[4] = {}; ///< the autopilot plays this player (a match-play rival)
    bool                    m_hasLook[4] = {};  ///< the player wears m_look instead of m_character's registry entry
    CharacterS              m_look[4];          ///< a rival's own golfer (look, colours, stats)

    /** @return the round is over */
    bool over() const { return m_current >= static_cast<int>( m_holes.size() ); }
    /**
     * @param[in] player  0-based
     * @return total strokes so far
     */
    int total( int player = 0 ) const;
    /**
     * @param[in] player  0-based
     * @return the par of the holes the player has finished
     */
    int parSoFar( int player = 0 ) const;
    /** @return how many holes are finished (by everybody) */
    int holesDone() const;
    /**
     * @brief Gives every player their mulligans and the honour order its start.
     * @param[in] mulligans  take-backs per player
     */
    void begin( int mulligans );
    /** @brief A hole is finished by all: the honour goes to the best score, ties keep their order. */
    void updateHonour();
};

/** @brief What the turn order needs to know about a player. */
struct TurnS
{
    bool  m_finished = false;   ///< holed or picked up
    int   m_strokes = 0;        ///< strokes so far
    float m_distance = 0.0f;    ///< ball to the cup (m)
};

/**
 * @brief Who plays next: first everybody who has not yet teed off, in the honour order; then the one farthest from
 *        the cup (ties: the earlier in the honour order).
 * @param[in] players  every player's state (index = player)
 * @param[in] honour   the tee order (player indices)
 * @return the player, or -1 when all are finished
 */
int nextToPlay( const std::vector<TurnS> &players, const int *honour );

/** @brief A game mode: what a round is made of. Registered like the courses (Modes.cpp). */
struct GameModeS
{
    std::string m_id;          ///< short id
    std::string m_nameDe;      ///< shown name (German)
    std::string m_nameEn;      ///< ... (English)
    int         m_order = 0;   ///< sorts the menu
    /**
     * @brief Sets up a round.
     * @param[in] course  the course's index
     * @return the round
     */
    RoundS ( *m_setup )( int course ) = nullptr;
};

/** @brief Registers a game mode from a static object. */
struct GameModeRegistrarS
{
    /**
     * @brief Registers.
     * @param[in] make  builds the mode
     */
    explicit GameModeRegistrarS( GameModeS ( *make )() );
};

/** @return how many modes there are */
int gameModeCount();

/**
 * @param[in] id  a mode's id ("quick", "front9", "back9", "full18")
 * @return its index, or -1
 */
int gameModeIndex( const std::string &id );

/**
 * @param[in] i  0 .. gameModeCount() - 1 (clamped)
 * @return the mode
 */
const GameModeS &gameMode( int i );

}   // namespace evergreen
