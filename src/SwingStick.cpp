/**
 * @file SwingStick.cpp
 * @brief The drawn swing's measure (see SwingStick.h).
 * @author Rene Weller
 */
#include "SwingStick.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr float LeaveAt = 0.85f;       ///< the tempo's clock starts at this share of the way back
constexpr float TempoWindow = 0.50f;   ///< one window: this much of the natural logarithm of the tempo's ratio
constexpr float LineWindow = 0.21f;    ///< one window: this far beside the start at full power
constexpr float StartStick = 0.12f;    ///< a stick leaves the ball here
constexpr float StartHand = 0.06f;     ///< a finger or the mouse
constexpr float MiddleStick = 0.15f;   ///< a stick stands in the middle within this
constexpr float LeastPower = 0.05f;    ///< less is no swing
constexpr int   SpeedSteps = 12;       ///< the speed is measured over these steps (50 ms)
constexpr int   PeakSteps = 20;        ///< the power is the furthest point of the last 83 ms before it turns brisk
constexpr int   BackSteps = 36;        ///< a backswing takes at least 0.15 s: a jab is none
constexpr int   BeyondSteps = 60;      ///< a stick past the middle has a quarter of a second to go forward
constexpr int   ForwardSteps = 5;      ///< ... and stays there this long
/// Forward by more than this many times the way that is left, a second: swung through. Led back at an even speed, however
/// fast, the club turns "brisk" only so near the ball that the way from there takes longer than StrokeSlowest: no strike.
constexpr float Brisk = 1.1f;

}   // namespace

void SwingStroke::reset()
{
    m_state = StateE::WAIT;
    m_ready = false;
    m_neutral = 0;
    m_count = 0;
    m_since = 0;
    m_brisk = false;
    m_done = false;
}

float SwingStroke::drawn() const
{
    return m_state == StateE::WAIT ? 0.0f : std::clamp( m_at.y, 0.0f, 1.0f );
}

SwingStroke::EventE SwingStroke::cancel()
{
    reset();
    return EventE::CANCELLED;
}

SwingStroke::EventE SwingStroke::finish( float crossed, float x, float tolerance )
{
    // From leaving 85 % of the way back to the start line, both between two steps.
    const float t = std::max( ( static_cast<float>( m_leave ) + m_leaveFrac ) * StrokeStep - crossed, 0.02f );
    const float tol = std::max( tolerance, 0.05f );
    m_tempoTime = t;
    m_tempo = std::log( StrokeTempo / t ) / ( TempoWindow * tol );
    m_line = -x / ( LineWindow * ( 0.6f + 0.4f * m_power ) * tol );
    m_error = std::clamp( m_tempo + m_line, -3.0f, 3.0f );
    reset();
    m_done = true;
    return EventE::STRUCK;
}

SwingStroke::EventE SwingStroke::step( Vector2 p, StrokeDeviceE device, float tolerance )
{
    m_ring[static_cast<size_t>( m_count % Ring )] = p;
    ++m_count;
    if ( m_count > Ring * 1024 ) m_count -= Ring * 512;
    const bool stick = device == StrokeDeviceE::STICK;
    if ( m_state == StateE::WAIT )
    {
        if ( stick )
        {
            m_neutral = std::fabs( p.x ) < MiddleStick && std::fabs( p.y ) < MiddleStick ? m_neutral + 1 : 0;
            if ( m_neutral >= SpeedSteps ) m_ready = true;
        }
        const float start = stick ? StartStick : StartHand;
        if ( !m_ready || p.y < start || p.y < std::fabs( p.x ) ) return EventE::NONE;
        m_state = StateE::DRAW;
        m_device = device;
        m_ready = false;
        m_since = 0;
        m_brisk = false;
        m_done = false;
        return EventE::STARTED;
    }
    ++m_since;
    const int   seen = std::min( { m_since, m_count - 1, Ring - 2 } );
    const float forward = ( ago( std::min( SpeedSteps, seen ) ).y - p.y ) /
                          ( static_cast<float>( std::max( std::min( SpeedSteps, seen ), 1 ) ) * StrokeStep );
    if ( m_state == StateE::DRAW )
    {
        if ( p.y <= ( stick ? StartStick * 0.8f : StartHand * 0.6f ) ) return cancel();   // led back to the ball
        const bool was = m_brisk;
        m_brisk = forward >= std::max( Brisk * p.y, 0.25f );
        if ( was || !m_brisk || m_since < BackSteps )
            return EventE::NONE;   // only the moment it turns brisk begins a swing
        float peak = 0.0f;
        for ( int i = 0; i <= std::min( PeakSteps, seen ); ++i ) peak = std::max( peak, ago( i ).y );
        peak = std::min( peak, 1.0f );
        if ( peak < LeastPower ) return EventE::NONE;
        m_state = StateE::THROUGH;
        m_power = peak;
        // Back to where it left 85 % of the way.
        const float level = LeaveAt * peak;
        m_leave = 0;
        while ( m_leave < seen && ago( m_leave ).y < level ) ++m_leave;
        m_leaveFrac = 0.0f;
        if ( m_leave > 0 )
        {
            const float a = ago( m_leave ).y, b = ago( m_leave - 1 ).y;   // above the level, below it
            m_leaveFrac = -( a - level ) / std::max( a - b, 1e-5f );
        }
        return EventE::THROUGH;
    }
    ++m_leave;
    if ( m_state == StateE::THROUGH )
    {
        const float level = LeaveAt * m_power;
        if ( p.y >= level )   // not yet on its way, or drawn back again
        {
            m_leave = 0;
            m_leaveFrac = 0.0f;
            if ( p.y > m_power + 0.02f || forward < 0.0f ) m_state = StateE::DRAW;
            return EventE::NONE;
        }
        if ( m_leave == 1 )
        {
            const float a = ago( 1 ).y, b = p.y;
            m_leaveFrac = -std::clamp( ( a - level ) / std::max( a - b, 1e-5f ), 0.0f, 1.0f );
        }
        if ( static_cast<float>( m_leave ) * StrokeStep > StrokeSlowest || forward < 0.1f )
        {
            m_state = StateE::DRAW;   // it stopped or creeps: that is adjusting
            return EventE::NONE;
        }
        if ( p.y > 0.0f ) return EventE::NONE;
        const Vector2 q = ago( 1 );
        const float   u = std::clamp( q.y / std::max( q.y - p.y, 1e-5f ), 0.0f, 1.0f );
        m_crossFrac = 1.0f - u;
        m_crossX = q.x + ( p.x - q.x ) * u;
        if ( !stick ) return finish( m_crossFrac * StrokeStep, m_crossX, tolerance );
        m_state = StateE::BEYOND;
        m_beyond = 0;
        m_forward = 0;
    }
    ++m_beyond;
    if ( p.y <= -StickThrough && ++m_forward >= ForwardSteps )
        return finish( ( static_cast<float>( m_beyond - 1 ) + m_crossFrac ) * StrokeStep, m_crossX, tolerance );
    if ( m_beyond > BeyondSteps ) return cancel();   // it was let go and sprang back
    return EventE::NONE;
}

SwingStroke::EventE SwingStroke::update( const StrokeInputS &in, float dt, float tolerance )
{
    const bool stick = in.m_device == StrokeDeviceE::STICK;
    const bool held = in.m_device != StrokeDeviceE::NONE && ( stick || in.m_held );
    if ( active() && in.m_device != m_device && in.m_device != StrokeDeviceE::NONE )   // something else took over
    {
        m_held = held;
        m_at = in.m_pos;
        return cancel();
    }
    if ( held && ( !m_held || in.m_device != m_device ) )
    {
        // Something new holds the club: measured from here.
        m_held = true;
        m_device = in.m_device;
        m_at = in.m_pos;
        m_left = 0.0f;
        m_count = 0;
        m_ready = !stick;
        m_neutral = 0;
        m_ring[0] = m_at;
        m_count = 1;
        return EventE::NONE;
    }
    if ( !held )
    {
        const bool was = m_held;
        m_held = false;
        if ( !active() || !was )
        {
            m_ready = false;
            m_neutral = 0;
            return EventE::NONE;
        }
        // Let go on the way through: the club goes on as it moved.
        if ( m_state == StateE::THROUGH && m_at.y < 0.6f * m_power )
        {
            const int     n = std::min( { SpeedSteps, m_since, m_count - 1 } );
            const Vector2 a = ago( std::max( n, 1 ) );
            const float   secs = static_cast<float>( std::max( n, 1 ) ) * StrokeStep, v = ( a.y - m_at.y ) / secs;
            const float   on = std::max( m_at.y, 0.0f ) / std::max( v, 0.1f );
            if ( v > 0.25f && static_cast<float>( m_leave ) * StrokeStep + on < StrokeSlowest )
                return finish( -on, m_at.x + ( m_at.x - a.x ) / secs * on, tolerance );
        }
        return cancel();
    }
    // The frames' places joined by a straight line, read at the measuring step.
    const Vector2 from = m_at;
    m_at = in.m_pos;
    EventE out = EventE::NONE;
    if ( dt <= 0.0f ) return out;
    float t = StrokeStep - m_left;
    for ( ; t <= dt; t += StrokeStep )
    {
        const float  u = t / dt;
        const EventE e =
            step( { from.x + ( m_at.x - from.x ) * u, from.y + ( m_at.y - from.y ) * u }, in.m_device, tolerance );
        if ( e == EventE::NONE ) continue;
        if ( e == EventE::CANCELLED && out == EventE::STARTED )
            out = EventE::NONE;   // begun and ended within the frame: nothing
        else if ( !( e == EventE::THROUGH && out == EventE::STARTED ) )
            out = e;
        if ( e == EventE::STRUCK || e == EventE::CANCELLED )
        {
            t += StrokeStep;
            break;
        }
    }
    m_left = std::clamp( dt - ( t - StrokeStep ), 0.0f, StrokeStep );
    return out;
}

Vector2 strokeCurveAt( const StrokeCurveS &c, float t )
{
    if ( t <= 0.0f ) return { 0.0f, 0.0f };
    if ( t < c.m_back )
    {
        const float u = t / c.m_back;
        return { 0.0f, c.m_power * u * u * ( 3.0f - 2.0f * u ) };
    }
    t -= c.m_back + c.m_hold;
    if ( t <= 0.0f ) return { 0.0f, c.m_power };
    // Through: a pendulum to the start line, then on to its end in front.
    const float w = 1.5707963f / std::max( c.m_through, 0.01f );
    const float y = c.m_power * std::cos( std::min( w * t, 3.1415927f ) );
    const float front = std::max( c.m_beyond, 0.0f );
    const float side = c.m_side * std::min( t / std::max( c.m_through, 0.01f ), 1.0f );
    return { side, y >= 0.0f ? y : -std::min( -y / std::max( c.m_power, 0.05f ), 1.0f ) * front };
}

float strokeCurveLength( const StrokeCurveS &c )
{
    return c.m_back + c.m_hold + 2.0f * c.m_through;
}

}   // namespace evergreen
