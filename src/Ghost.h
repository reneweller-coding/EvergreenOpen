/**
 * @file Ghost.h
 * @brief A round's ball paths, kept to be flown again beside the player: recording, looking up where the ghost's ball
 *        is, and the file. No window needed (Sim_Daily.cpp checks it); GhostPlay.h is the game's side.
 *
 * Kept are sampled paths and not the player's inputs: a replay through the simulation would need the very same wind
 * clock, frame times (the spin nudges), sine and cosine to the last bit and unchanged physics; the libraries of
 * Windows, Linux and Android differ there, and every later change of the ball would send an old ghost into the woods.
 * A path of ten points a second (and one at every bounce) is right for ever, everywhere, and takes about 4 bytes a
 * point.
 *
 * The file (`ghosts/<key>.ghost` in the settings folder, key "<course>_<3|9|9b|18>" or "daily"), little endian; v is
 * an unsigned number of 7-bit groups (low first, the top bit: more follow), z the same for a signed one (zigzag):
 *
 *     "EGGH", u8 version (1), v date (yyyymmdd), v difficulty, v key length, the key,
 *     v holes, for each: v hole (0-based), v par, v strokes, v shots,
 *       for each shot: v flags (1 holed, 2 lost), v points, for each point: v ms since the point before,
 *         z x, z y, z z (centimetres, less what going on straight from the two points before gives),
 *     u32 FNV-1a of everything before it.
 *
 * A file is at most GhostMaxBytes; a longer round is not kept. Anything that does not read cleanly is no ghost.
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

#include <cstddef>
#include <string>
#include <vector>

namespace evergreen
{

class Terrain;

constexpr float  GhostStep = 0.1f;             ///< seconds between two points of a path
constexpr size_t GhostMaxBytes = 128 * 1024;   ///< the largest file (a usual round of 18 holes: about 25 KB)
constexpr int    GhostMaxPoints = 900;         ///< the most points of a shot (90 s; only its end is added after that)

/** @brief A point of a path. */
struct GhostPointS
{
    int     m_ms = 0;   ///< milliseconds since the strike
    Vector3 m_pos{};    ///< the ball's centre (m, the hole's coordinates)
};

/** @brief A shot. */
struct GhostShotS
{
    std::vector<GhostPointS> m_path;            ///< from the strike to the ball's rest
    bool                     m_holed = false;   ///< it went in
    bool                     m_lost = false;    ///< it went into the water or out of bounds

    /** @return how long it lasts (s) */
    float duration() const { return m_path.empty() ? 0.0f : m_path.back().m_ms / 1000.0f; }

    /**
     * @param[in] t  seconds since the strike
     * @return where the ball is then (its first place before, its last after)
     */
    Vector3 at( float t ) const;
};

/** @brief A hole. */
struct GhostHoleS
{
    int                     m_hole = 0;      ///< the course's hole (0-based)
    int                     m_par = 4;       ///< its par
    int                     m_strokes = 0;   ///< the strokes taken, penalties included
    std::vector<GhostShotS> m_shots;         ///< the shots struck
};

/** @brief A round. */
struct GhostRunS
{
    std::string             m_key;              ///< what it is the best of (ghostKey())
    int                     m_date = 0;         ///< the day it was played (yyyymmdd)
    int                     m_difficulty = 1;   ///< the difficulty then
    std::vector<GhostHoleS> m_holes;            ///< the holes in the order played

    /** @return the strokes of the first n holes (all by default) */
    int strokes( size_t n = static_cast<size_t>( -1 ) ) const;

    /** @return the hole of the course, or nullptr */
    const GhostHoleS *hole( int index ) const;
};

/** @brief Records a round as it is played. */
class GhostRecorder
{
public:
    /**
     * @brief A new round.
     * @param[in] key         see GhostRunS
     * @param[in] date        yyyymmdd
     * @param[in] difficulty  0..2
     */
    void start( const std::string &key, int date, int difficulty );

    /**
     * @brief A hole begins (again, when it is the one just begun).
     * @param[in] hole  the course's hole
     * @param[in] par   its par
     */
    void holeStart( int hole, int par );

    /**
     * @brief A shot is struck.
     * @param[in] from  the ball
     */
    void strike( Vector3 from );

    /**
     * @brief The ball moved on.
     * @param[in] dt    seconds
     * @param[in] pos   the ball
     * @param[in] keep  keep this point whatever the time (a bounce)
     */
    void step( float dt, Vector3 pos, bool keep = false );

    /**
     * @brief The shot is over.
     * @param[in] pos    where the ball ended
     * @param[in] holed  it went in
     * @param[in] lost   it went into the water or out of bounds
     */
    void shotEnd( Vector3 pos, bool holed, bool lost );

    /** @brief The last shot is taken back. */
    void takeBack();

    /**
     * @brief The hole is over.
     * @param[in] strokes  the strokes on the card
     */
    void holeDone( int strokes );

    /** @return the round so far */
    const GhostRunS &run() const { return m_run; }

private:
    GhostRunS m_run;
    float     m_time = 0.0f;      ///< seconds since the strike
    bool      m_flying = false;   ///< a shot is under way

    /** @brief Adds a point at the time now. */
    void add( Vector3 pos );
};

/**
 * @param[in] run  a round
 * @return the file's bytes
 */
std::string ghostPack( const GhostRunS &run );

/**
 * @brief Reads a file's bytes.
 * @param[in]  bytes  the file
 * @param[out] run    the round
 * @return it was a whole and sound one (else run is empty)
 */
bool ghostUnpack( const std::string &bytes, GhostRunS &run );

/**
 * @param[in] courseId  a course's id
 * @param[in] length    roundLength() ("3", "9", "9b", "18")
 * @return the key, or "" for a length that keeps no ghost
 */
std::string ghostKey( const std::string &courseId, const std::string &length );

/**
 * @brief Reads a ghost from the settings folder.
 * @param[in]  key  ghostKey(), "daily" or "late" (a day of the week caught up)
 * @param[out] run  the round
 * @return there is one
 */
bool ghostLoad( const std::string &key, GhostRunS &run );

/**
 * @brief Keeps a round as its key's ghost (written beside and renamed, so a crash leaves the old one).
 * @param[in] run  the round
 * @return written
 */
bool ghostSave( const GhostRunS &run );

/**
 * @brief Whether a finished round takes the ghost's place.
 * @param[in] run  the round
 * @param[in] old  the ghost there is (its key empty: none)
 * @return fewer strokes, or there was none, or (the daily round) it is another day's
 */
bool ghostBetter( const GhostRunS &run, const GhostRunS &old );

/**
 * @brief Whether a ghost was played on the ground as it is now: every stroke starts, and every ball that was not lost
 *        rests, on it. A hole laid out anew since (the master holes of 0.8) leaves its old ghost out.
 * @param[in] hole     the ghost's hole
 * @param[in] terrain  the hole today
 * @return it fits
 */
bool ghostFits( const GhostHoleS &hole, const Terrain &terrain );

}   // namespace evergreen
