/**
 * @file Highlights.h
 * @brief The round's best shots: collecting them while the round is played, choosing three, planning the cameras.
 *
 * Nothing is recorded for this alone: when a shot has ended the instant replay's own frames (Showcase) are looked at
 * once, and only a shot that is worth showing is kept, its path thinned to a centimetre and a half. At most
 * HighlightsPerKind of each kind are kept, so a round of 18 holes with four players needs no more memory than one of
 * three holes. A shot waits until the player's next one: a shot taken back never counts.
 *
 * The cameras stand still and are planned before the shot is shown, from the terrain alone (on a worker): each place is
 * tried for room (over the ground and the water, out of every crown and trunk) and for a free view of the ball's path.
 * No window here; the playing is HighlightShow.h.
 *
 * @author Rene Weller
 */
#pragma once

#include "Clubs.h"
#include "Round.h"
#include "Shot.h"
#include "Terrain.h"

#include <cstddef>
#include <string>
#include <vector>

namespace evergreen
{

constexpr int HighlightsShown = 3;         ///< so many are shown after a round
constexpr int HighlightsPerKind = 4;       ///< so many of a kind are kept while the round goes on
constexpr int HighlightMaxPoints = 1200;   ///< a kept path has at most so many points

/** @brief What makes a shot worth showing. */
enum class HighlightE : int
{
    ACE = 0,     ///< a hole-in-one
    CHIP_IN,     ///< holed from off the green
    LONG_PUTT,   ///< a long putt holed
    APPROACH,    ///< a shot onto the green, close to the pin
    DRIVE,       ///< a long tee shot that found the fairway
    COUNT
};

/** @brief A moment of the ball's way. */
struct HighlightPointS
{
    float   m_t = 0.0f;   ///< the ball's own time (s since the strike)
    Vector3 m_pos{};      ///< where it is
};

/** @brief A shot with all that is needed to show it again. */
struct HighlightS
{
    HighlightE m_kind = HighlightE::DRIVE;   ///< why
    float      m_score = 0.0f;               ///< how nice
    float      m_value = 0.0f;               ///< what the caption tells: the putt's length, metres left, the drive
    float      m_from = 0.0f;                ///< the distance to the pin before it (m)
    int        m_hole = 0;                   ///< the course's hole (0-based)
    int        m_player = 0;                 ///< whose
    int        m_stroke = 1;                 ///< the stroke's number on the hole
    int        m_mood = 0;                   ///< the light it was played in (MoodE)
    int        m_club = 0;                   ///< with which club
    ShotTypeE  m_type = ShotTypeE::NORMAL;   ///< how
    SurfaceE   m_lie = SurfaceE::TEE;        ///< from where
    float      m_aim = 0.0f;                 ///< the aim (rad)
    float      m_power = 1.0f;               ///< the swing's power (how far the backswing goes)
    bool       m_holed = false;              ///< it went in
    Vector3    m_origin{};                   ///< where the ball lay
    Vector3    m_pin{};                      ///< where the pin stood
    float      m_land = 0.0f;                ///< the ball's time when it first came down (0: a putt)
    std::vector<HighlightPointS> m_path;     ///< its way

    /** @return how long it runs (s) */
    float duration() const { return m_path.empty() ? 0.0f : m_path.back().m_t; }

    /**
     * @param[in] t  the ball's time
     * @return where the ball is then (its first place before, its last after)
     */
    Vector3 at( float t ) const;
};

/** @brief What a shot was like, for highlightJudge(). */
struct HighlightFactsS
{
    OutcomeE m_outcome = OutcomeE::NONE;   ///< how it ended
    SurfaceE m_end = SurfaceE::ROUGH;      ///< where it came to rest
    int      m_par = 4;                    ///< the hole's par
};

/**
 * @brief Judges a shot: sets its kind, its score and the caption's value.
 * @param[in,out] h      the shot (origin, pin, stroke, type, lie, path set)
 * @param[in]     facts  how it ended
 * @return it is worth keeping
 */
bool highlightJudge( HighlightS &h, const HighlightFactsS &facts );

/**
 * @brief Thins a path: leaves out what the straight line between its neighbours tells as well.
 * @param[in] path       the ball's frames
 * @param[in] tolerance  the largest error (m)
 * @return the points left (HighlightMaxPoints at most)
 */
std::vector<HighlightPointS> highlightThin( const std::vector<HighlightPointS> &path, float tolerance = 0.015f );

/** @brief The round's best shots so far. */
class Highlights
{
public:
    /** @brief A new round: nothing yet. */
    void clear();

    /**
     * @brief A shot has ended.
     * @param[in] h      the shot
     * @param[in] facts  how it ended
     * @return it is kept for now
     */
    bool add( HighlightS h, const HighlightFactsS &facts );

    /**
     * @brief The player's last shot was taken back.
     * @param[in] player  0-based
     */
    void takeBack( int player );

    /**
     * @brief A hole is played again: its shots so far are forgotten.
     * @param[in] hole  the course's hole
     */
    void holeAgain( int hole );

    /**
     * @brief Chooses the ones to show: three different ones, kinds and holes mixed where there is a choice, the best last.
     * @return them (fewer when the round had no more)
     */
    std::vector<HighlightS> choose() const;

    /** @return how many are kept */
    int count() const;

    /** @return the memory their paths take (bytes) */
    size_t bytes() const;

private:
    void keep( HighlightS h );

    std::vector<HighlightS> m_kept;          ///< the best of each kind
    HighlightS              m_last[4];       ///< each player's last shot
    bool                    m_has[4] = {};   ///< ... there is one that may still be taken back
};

/** @brief A camera that stands still and turns with the ball. */
struct HighlightCamS
{
    float   m_from = 0.0f;   ///< from this time of the ball on (negative: before the strike)
    float   m_to = 0.0f;     ///< until then
    Vector3 m_pos{};         ///< where it stands
    float   m_wide = 2.2f;   ///< how many metres round the ball the picture shows at least
};

/**
 * @param[in] t     the hole
 * @param[in] c     a place
 * @param[in] room  how far it is from every crown and trunk at least (m)
 * @return a camera can stand there: over the ground and the water, in no tree
 */
bool highlightRoom( const Terrain &t, Vector3 c, float room = 0.6f );

/**
 * @param[in] t  the hole
 * @param[in] c  the camera
 * @param[in] p  what it looks at
 * @return nothing is in between (the ground, a crown, a trunk)
 */
bool highlightSees( const Terrain &t, Vector3 c, Vector3 p );

/**
 * @brief Plans a shot's cameras: one for a putt and a short chip; one at the strike and one where the ball comes down for
 *        the rest (the flight's middle is left out).
 * @param[in] t  the hole (its pin where it stood then)
 * @param[in] h  the shot
 * @return the cameras in order, at least one
 */
std::vector<HighlightCamS> highlightPlan( const Terrain &t, const HighlightS &h );

/** @return a shot's title ("Ein langer Putt") */
const char *highlightTitle( const HighlightS &h );

/**
 * @param[in] h  a shot
 * @return the line under the title ("8,4 m", "aus 112 m auf 1,2 m")
 */
std::string highlightLine( const HighlightS &h );

}   // namespace evergreen
