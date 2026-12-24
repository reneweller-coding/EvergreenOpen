/**
 * @file Tournament.h
 * @brief Stroke play against a field of rivals: the tournament's data, the field's rounds simulated hole by hole on a
 *        worker thread (deterministic per seed: every rival's errors come from its own generator, the holes in order),
 *        the leaderboard with shared places ("T3"), and the prize-giving's podium. No window needed.
 * @author Rene Weller
 */
#pragma once

#include "Autopilot.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace evergreen
{

/** @brief A tournament. */
struct TournamentS
{
    int              m_course = 0;       ///< the course
    std::vector<int> m_holes;            ///< one round's holes (indices into the course)
    int              m_rounds = 1;       ///< 1 or 2 rounds
    unsigned         m_seed = 1;         ///< the field's errors, the holes' wind
    int              m_difficulty = 1;   ///< 0 easy .. 2 hard (the field's strength)
    float            m_windScale = 1.0f; ///< the holes' wind
    std::vector<int> m_field;            ///< the rivals (indices into the rival registry)
    std::vector<std::vector<int>> m_fieldStrokes;   ///< per rival the strokes on each hole played (all rounds in a row)
    std::vector<int> m_player;           ///< the player's strokes on each hole played
    std::string      m_playerName;       ///< "Du" / "You" or the character's name

    /** @return holes over all rounds */
    int holesTotal() const { return static_cast<int>( m_holes.size() ) * m_rounds; }
    /**
     * @param[in] k  a hole over all rounds (0-based)
     * @return its index in the course
     */
    int holeAt( int k ) const;
    /**
     * @param[in] k  a hole over all rounds
     * @return its par
     */
    int parAt( int k ) const;
};

/**
 * @brief Picks a field.
 * @param[in] difficulty  0 easy (beginners and club players), 1 medium (club and good players), 2 hard (good and pros)
 * @param[in] size        how many rivals (clamped to the registry)
 * @param[in] seed        which ones (deterministic)
 * @param[in] maxLevel    the strongest level allowed (locked tiers; SkillLevelE as int)
 * @return rival indices, strongest first
 */
std::vector<int> pickField( int difficulty, int size, unsigned seed, int maxLevel = 3 );

/** @brief A line of the leaderboard. */
struct LeaderRowS
{
    int         m_who = -1;        ///< -1 the player, else an index into the tournament's field
    std::string m_name;            ///< shown name
    int         m_strokes = 0;     ///< strokes so far
    int         m_toPar = 0;       ///< against the par of the holes played
    int         m_thru = 0;        ///< holes played
    int         m_pos = 1;         ///< place (shared by ties)
    bool        m_tied = false;    ///< shares the place
    int         m_last = 0;        ///< the last hole against its par (for the arrows)
};

/**
 * @brief The leaderboard after a number of holes: sorted by score against par, ties share the place (the player first
 *        among equals, then by name).
 * @param[in] t      the tournament
 * @param[in] holes  how many holes count (the field has played at least as many)
 * @return the rows, best first
 */
std::vector<LeaderRowS> leaderboard( const TournamentS &t, int holes );

/**
 * @param[in] row  a leaderboard line
 * @return its place as shown: "1", "T3"
 */
std::string placeText( const LeaderRowS &row );

/**
 * @param[in] toPar  strokes against par
 * @return "E", "+2", "-1"
 */
std::string toParText( int toPar );

/**
 * @param[in] board  a final leaderboard
 * @param[in] places  name the first three and invite everybody to tea (not on the page, which draws the podium and lets a
 *                    rival speak)
 * @return a few friendly lines for the prize-giving (the podium), in the current language
 */
std::vector<std::string> podiumLines( const std::vector<LeaderRowS> &board, bool places = true );

/**
 * @brief Plays one hole for every rival of the field (the terrain is built by the caller).
 * @param[in]     t        the tournament
 * @param[in]     k        the hole over all rounds
 * @param[in]     terrain  that hole, built
 * @param[in,out] pilots   one autopilot per rival, carried from hole to hole
 * @param[in]     stop     when set, the rest of the field is skipped (the simulation is being stopped)
 * @return each rival's strokes
 */
std::vector<int> playFieldHole( const TournamentS &t, int k, const Terrain &terrain, std::vector<Autopilot> &pilots,
                                const std::atomic<bool> *stop = nullptr );

/**
 * @param[in] t  a tournament
 * @return one autopilot per rival of its field, seeded from the tournament's seed
 */
std::vector<Autopilot> fieldPilots( const TournamentS &t );

/** @brief The field's rounds, simulated on a worker thread, hole after hole, ahead of the player. */
class FieldSim
{
public:
    FieldSim() = default;
    FieldSim( const FieldSim & ) = delete;
    FieldSim &operator=( const FieldSim & ) = delete;
    ~FieldSim() { stop(); }

    /**
     * @brief Starts the simulation of every hole of a tournament.
     * @param[in] t  the tournament (copied)
     */
    void start( const TournamentS &t );

    /** @brief Stops: the worker ends after the rival it is playing and is joined (no thread outlives this). */
    void stop();

    /** @return how many holes the whole field has finished */
    int ready() const { return m_ready.load(); }

    /**
     * @brief Waits until the field has finished a number of holes.
     * @param[in] holes  how many
     */
    void waitFor( int holes ) const;

    /**
     * @brief Copies the field's strokes so far into a tournament.
     * @param[in,out] t  the tournament (m_fieldStrokes)
     */
    void copyInto( TournamentS &t ) const;

    /**
     * @brief Runs every hole right here (the sim checks; no thread).
     * @param[in,out] t  the tournament: m_fieldStrokes filled
     */
    static void runAll( TournamentS &t );

private:
    TournamentS        m_t;
    std::thread        m_thread;
    std::atomic<int>   m_ready{ 0 };
    std::atomic<bool>  m_stop{ false };
    std::atomic<bool>  m_done{ false };   ///< the worker has ended
    mutable std::mutex m_mutex;
};

}   // namespace evergreen
