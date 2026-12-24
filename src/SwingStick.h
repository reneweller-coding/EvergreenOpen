/**
 * @file SwingStick.h
 * @brief The drawn swing (settings swing_mode, "Schwung"): the club is drawn back with a stick, a finger or the mouse and
 *        swung through, instead of the three clicks. It sets the same meter: the same metres, the same power mark, an error
 *        in the same windows.
 *
 * - Drawing back sets the power: the meter's marker stands where the club is. Moving slowly adjusts it, either way.
 * - Letting it slowly back to the start, letting go of it, or "back" cancels; nothing was played.
 * - A brisk movement forward, through the start, strikes. The power is where the club turned.
 * - The error has two parts, shown separately after the strike: the tempo (the way through always takes the same time,
 *   StrokeTempo, however far the club was drawn back: a pendulum; hasty hooks, lame slices) and the line (how far beside the
 *   start the club passes; to the left pushes the ball left). The two add up, as the ball adds them up; perfect is only a
 *   swing with neither. Both are measured in the meter's windows, so difficulty, golfer, lie, shot and club count as they do
 *   for the clicks.
 *
 * No force and no speed is asked for: faster is not further, and yanking is only an error of tempo.
 *
 * Measuring at every frame rate alike: the positions of the frames are joined by straight lines and read at a fixed step
 * (StrokeStep), and the times are the crossings of two levels, not frames. The suite "swing" compares 30, 60 and 144
 * frames a second.
 *
 * Which stick: the right one (swing_mode 1); the left one with swing_mode 2, then the right one aims. The spin point keeps
 * W A S D, the touch pad, and the stick itself while LB ("skip") is held. A stick that is let go springs back through the
 * middle and beyond: it strikes only when it stays well forward (StickThrough), so a spring never does.
 *
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <array>
#include <cstddef>

namespace evergreen
{

/** @brief How the player swings (settings swing_mode). */
enum class SwingModeE : int
{
    CLICK = 0,       ///< three clicks (the default)
    DRAW = 1,        ///< drawn: the right stick, a finger, the mouse
    DRAW_LEFT = 2,   ///< drawn with the left stick (the right one aims), a finger, the mouse
    COUNT = 3        ///< how many
};

/** @brief What draws the club. */
enum class StrokeDeviceE : int
{
    NONE = 0,   ///< nothing
    STICK,      ///< a gamepad's stick: springs back when let go
    FINGER,     ///< a finger that landed on the swing button
    MOUSE       ///< the mouse with its left button held
};

/** @brief Where the club is drawn to this frame. */
struct StrokeInputS
{
    StrokeDeviceE m_device = StrokeDeviceE::NONE;   ///< by what
    bool          m_held = false;                   ///< the finger or button is down (a stick: always)
    Vector2       m_pos = { 0, 0 };                 ///< x to the right, y drawn back, in full ranges (y 1 = full power)
};

constexpr float StrokeStep = 1.0f / 240.0f;   ///< the measuring step (s)
constexpr float StrokeTempo = 0.22f;          ///< the even tempo: seconds from 85 % of the way back to the start point
constexpr float StrokeSlowest = 0.62f;        ///< ... and the slowest that is still a strike
constexpr float StickThrough = 0.35f;         ///< a stick strikes when it stays this far forward

/** @brief The movement's measure, frame by frame. */
class SwingStroke
{
public:
    /** @brief What happened in a frame. */
    enum class EventE
    {
        NONE,        ///< nothing new
        STARTED,     ///< the club leaves the ball
        THROUGH,     ///< it swings through
        CANCELLED,   ///< led back or let go: nothing was played
        STRUCK       ///< it struck: power(), error()
    };

    /** @brief Forgets the movement; a stick must stand in the middle, a finger or button go down again, before the next. */
    void reset();

    /**
     * @brief One frame.
     * @param[in] in         where the club is
     * @param[in] dt         seconds since the last frame
     * @param[in] tolerance  how forgiving: 1 = the meter's window of an average golfer on normal (SwingMeter::tolerance())
     * @return what happened
     */
    EventE update( const StrokeInputS &in, float dt, float tolerance );

    /** @return a stroke is under way */
    bool active() const { return m_state != StateE::WAIT; }
    /** @return it swings through */
    bool through() const { return m_state == StateE::THROUGH || m_state == StateE::BEYOND; }
    /** @return how far the club is drawn back (0..1) */
    float drawn() const;
    /** @return the club's place now (x right, y back) */
    Vector2 at() const { return m_at; }
    /** @return the power (while drawing: as drawn()) */
    float power() const { return through() || m_done ? m_power : drawn(); }
    /** @return the last strike's error in windows (positive: early, hook) */
    float error() const { return m_error; }
    /** @return neither part was off by more than its window: only then can it be perfect (two errors may cancel out) */
    bool clean() const { return m_tempo * m_tempo < 0.5f && m_line * m_line < 0.5f; }
    /** @return its part from the tempo (positive: hasty) */
    float tempoError() const { return m_tempo; }
    /** @return its part from the line (positive: to the left) */
    float lineError() const { return m_line; }
    /** @return seconds the way through took (StrokeTempo: even) */
    float tempoTime() const { return m_tempoTime; }

private:
    /** @brief Where the movement stands. */
    enum class StateE
    {
        WAIT,      ///< at the ball
        DRAW,      ///< drawn back, adjusting
        THROUGH,   ///< on the way through
        BEYOND     ///< a stick past the middle: is it swung or did it spring?
    };

    static constexpr int Ring = 256;   ///< samples kept (a second)

    /** @brief One measuring step at a place. */
    EventE step( Vector2 p, StrokeDeviceE device, float tolerance );

    /** @return the sample some steps ago */
    Vector2 ago( int steps ) const { return m_ring[static_cast<size_t>( ( m_count - 1 - steps + Ring * 4 ) % Ring )]; }

    /** @brief Ends the stroke with a strike: the start line crossed so long ago (s, negative: it will be), at x. */
    EventE finish( float crossed, float x, float tolerance );

    /** @brief Ends it without one. */
    EventE cancel();

    std::array<Vector2, Ring> m_ring{};
    int                       m_count = 0;     ///< samples since the start of the measure
    float                     m_left = 0.0f;   ///< time not yet stepped
    StateE                    m_state = StateE::WAIT;
    StrokeDeviceE             m_device = StrokeDeviceE::NONE;   ///< what draws
    bool                      m_ready = false;      ///< it may start: a stick was in the middle, a finger went down
    bool                      m_held = false;       ///< held last frame
    bool                      m_done = false;       ///< the last movement ended in a strike
    Vector2                   m_at = { 0, 0 };      ///< last frame's place
    int                       m_neutral = 0;        ///< steps a stick stood in the middle
    int                       m_since = 0;          ///< steps since the start
    bool                      m_brisk = false;      ///< it moves forward briskly
    int                       m_leave = 0;          ///< steps since it passed 85 % of the way
    float                     m_leaveFrac = 0.0f;   ///< ... and the part of a step
    int                       m_beyond = 0;         ///< steps past the start line
    int                       m_forward = 0;        ///< ... of them well forward
    float                     m_crossFrac = 0.0f;   ///< the crossing's part of a step
    float                     m_crossX = 0.0f;      ///< ... and place
    float                     m_power = 0.0f;
    float                     m_error = 0.0f;
    float                     m_tempo = 0.0f;
    float                     m_line = 0.0f;
    float                     m_tempoTime = 0.0f;
};

/** @brief A movement written down, for the checks and for test runs without a hand (--script draw). */
struct StrokeCurveS
{
    float m_power = 0.7f;      ///< drawn back so far
    float m_back = 0.6f;       ///< seconds on the way back
    float m_hold = 0.25f;      ///< seconds held there
    float m_through = 0.34f;   ///< seconds from there through the start point (a quarter of a sine; 0.34 is even)
    float m_side = 0.0f;       ///< how far right of the start it passes it
    float m_beyond = 0.9f;     ///< how far forward it ends
};

/**
 * @param[in] c  the movement
 * @param[in] t  seconds since it began
 * @return where the club is then
 */
Vector2 strokeCurveAt( const StrokeCurveS &c, float t );

/** @return seconds the whole movement takes, from the start to its end in front */
float strokeCurveLength( const StrokeCurveS &c );

}   // namespace evergreen
