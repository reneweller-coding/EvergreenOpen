/**
 * @file Fireworks.h
 * @brief Soft fireworks for New Year's Eve (Feasts.h): rockets rise far behind the trees and open into slow flowers of light.
 *        Everything is worked out from the clock alone (no particles are kept), so it costs one batch of soft dots.
 *
 * Kind to eyes and ears: never two rockets within FireworkGap (at most about 1.6 openings a second, WCAG 2.3.1 allows
 * three), every flower swells over a quarter of a second and fades over seconds, it covers a small part of the picture,
 * nothing ever lights the whole screen. The sounds are far off and soft (SoundE::FIREWORK_RISE, FIREWORK_BURST).
 *
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <vector>

namespace evergreen
{

class Audio;
class Renderer;

constexpr float FireworkGap = 0.62f;    ///< at least so long between two openings (s)
constexpr float FireworkRise = 1.15f;   ///< a rocket's way up (s)
constexpr float FireworkLife = 3.4f;    ///< the longest a flower glows (s)

/** @brief The flowers. */
enum class FireworkE : int
{
    CHRYSANTHEMUM = 0,   ///< a round one, its tips in a second colour
    WILLOW,              ///< golden, its long branches hanging down slowly
    RING,                ///< a ring round a little heart of light
    HEART,               ///< a heart, facing the viewer
    CLOVER,              ///< a four-leaf clover, facing the viewer
    COUNT                ///< how many
};

/** @brief One rocket. */
struct RocketS
{
    float     m_open = 0.0f;   ///< when it opens (s on the show's clock; it starts FireworkRise before)
    Vector3   m_at{};          ///< where it opens
    float     m_size = 9.0f;   ///< the flower's radius (m)
    FireworkE m_kind = FireworkE::CHRYSANTHEMUM;   ///< which flower
    int       m_colour = 0;                        ///< its colours
    unsigned  m_seed = 0;                          ///< its own randomness
};

/** @brief Where and how a show is given. */
struct FireworkShowS
{
    Vector3  m_centre{};        ///< the middle of the flowers
    Vector3  m_eye{};           ///< who looks (hearts and clovers face it)
    float    m_width = 34.0f;   ///< they spread this far to both sides (m)
    float    m_height = 9.0f;   ///< ... and up and down
    float    m_ground = 0.0f;   ///< the rockets start at this height
    float    m_length = 0.0f;   ///< how long it lasts (s; 0: it never ends)
    bool     m_quiet = false;   ///< a rocket every few seconds (the terrace), else the finale
    unsigned m_seed = 1;        ///< another show
};

/** @brief A show: plans its rockets, plays their sounds, draws them. */
class Fireworks
{
public:
    /** @brief Begins a show at its clock's zero. */
    void start( const FireworkShowS &show );

    /** @brief Ends it at once. */
    void stop();

    /** @return a show is on */
    bool running() const { return m_on; }

    /**
     * @brief Moves the clock on.
     * @param[in]     dt     seconds
     * @param[in,out] audio  for the sounds (may be null)
     */
    void update( float dt, Audio *audio );

    /**
     * @brief Draws the rockets and flowers (one batch).
     * @param[in,out] r     the renderer
     * @param[in]     dark  0 a bright day .. 1 night: by day the colours are deeper and a little smoke stays
     */
    void draw( Renderer &r, float dark ) const;

    /** @return the rockets planned so far (the suite checks their pace) */
    const std::vector<RocketS> &rockets() const { return m_rockets; }

    /** @brief Plans the rockets up to a time. */
    void planTo( float t );

    /** @return the show's clock (s) */
    float time() const { return m_time; }

private:
    FireworkShowS        m_show;
    std::vector<RocketS> m_rockets;         ///< in the order they open
    size_t               m_first = 0;       ///< the first one still glowing
    size_t               m_heardRise = 0;   ///< the next rocket to be heard rising
    size_t               m_heardOpen = 0;   ///< ... and opening
    float                m_time = 0.0f;
    float                m_next = 0.0f;   ///< when the next one opens
    bool                 m_on = false;
};

}   // namespace evergreen
