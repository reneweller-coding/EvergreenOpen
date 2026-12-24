/**
 * @file Sim_Swing.cpp
 * @brief The swing suite (PLAN_0.8, 5 and 6): ordinary shots launch bit for bit as in 0.7; the drawn swing (SwingStick.h)
 *        measures the same at 30, 60 and 144 frames a second, is as fair as the clicks, can be cancelled and never strikes
 *        by accident; the favourite shots (Favourite.h) fly as they are shown.
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Ball.h"
#include "CharacterEditor.h"
#include "Characters.h"
#include "Clubs.h"
#include "Config.h"
#include "Course.h"
#include "Favourite.h"
#include "Impact.h"
#include "MathUtil.h"
#include "Rng.h"
#include "Round.h"
#include "Shot.h"
#include "Sim.h"
#include "SwingStick.h"
#include "Terrain.h"
#include "Touch.h"
#include "Weather.h"
#include "Wind.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace evergreen
{

namespace
{

/** @return the same bits (a NaN never is) */
bool same( float a, float b )
{
    return std::memcmp( &a, &b, sizeof( float ) ) == 0;
}

/** @return the launches are the same bit for bit */
bool same( const BallLaunchS &a, const BallLaunchS &b )
{
    return same( a.m_vel.x, b.m_vel.x ) && same( a.m_vel.y, b.m_vel.y ) && same( a.m_vel.z, b.m_vel.z ) &&
           same( a.m_spin.x, b.m_spin.x ) && same( a.m_spin.y, b.m_spin.y ) && same( a.m_spin.z, b.m_spin.z );
}

// ------------------------------------------------------------------------------------------------ the launch of 0.7

/** @brief computeLaunch() as 0.7 had it, written down to compare with (setups without a favourite must not change). */
BallLaunchS launch07( const ShotSetupS &setup, const SwingResultS &swing, const CharacterS &golfer, SurfaceE lie )
{
    static const float types[5][5] = { { 1.0f, 0.0f, 1.0f, 1.0f, 1.0f },
                                       { 0.5f, 0.0f, 0.5f, 0.88f, 1.0f },
                                       { 1.25f, 6.0f, 1.15f, 0.82f, 0.85f },
                                       { 0.62f, 0.0f, 0.45f, 0.42f, 1.2f },
                                       { 0.0f, 0.0f, 0.0f, 1.0f, 1.25f } };
    BallLaunchS        out;
    const ClubS       &c = club( setup.m_club );
    const float        e = clampf( swing.m_error, -3.0f, 3.0f );
    const float        ae = std::fabs( e );
    if ( setup.m_type == ShotTypeE::PUTT || c.m_kind == ClubKindE::PUTTER )
    {
        const float d = clampf( swing.m_power, 0.0f, 1.05f ) * setup.m_puttRange;
        const float grass = surfaceProps( SurfaceE::PUTTING_GREEN ).m_rolling * activeConditions().m_roll;
        const float v = std::sqrt( 2.0f * grass * std::max( d, 0.0f ) ) * 1.01f;
        const float off = e * ( ae <= 1.0f ? 0.9f : 2.2f ) * ( 1.2f - 0.4f * golfer.m_putting ) * DegToRad;
        const float yaw = setup.m_aim + off;
        out.m_vel = Vector3{ std::sin( yaw ), 0.0f, std::cos( yaw ) } * v;
        return out;
    }
    const float *t = types[static_cast<int>( setup.m_type )];
    const float  lieFactor =
        lie == SurfaceE::BUNKER && c.m_kind == ClubKindE::WEDGE ? 0.88f : surfaceProps( lie ).m_power;
    float share = clampf( swing.m_power, 0.0f, 1.0f ) * ( setup.m_powerShot ? 1.1f : 1.0f ) * t[3];
    if ( ae > 1.0f ) share *= 1.0f - 0.07f * std::min( ae - 1.0f, 2.0f );
    if ( swing.m_missed ) share *= 0.5f;
    share *= ( 0.92f + 0.16f * clampf( golfer.m_power, 0.0f, 1.0f ) ) * lieFactor;
    const float speed = launchSpeed( setup.m_club, share );
    const float spinStat = 0.8f + 0.4f * clampf( golfer.m_spin, 0.0f, 1.0f );
    const float rad = c.m_spin * 2.0f * Pi / 60.0f;
    float       back = rad * t[2] * spinStat;
    const float iy = clampf( setup.m_impact.y, -1.0f, 1.0f ), ix = clampf( setup.m_impact.x, -1.0f, 1.0f );
    back *= iy > 0.0f ? 1.0f - 0.8f * iy : 1.0f + 0.55f * -iy;
    const float curveBase = std::max( rad, 4200.0f * 2.0f * Pi / 60.0f );
    float       side = -ix * curveBase * 0.16f * spinStat;
    side += e * curveBase * ( ae <= 1.0f ? 0.06f : 0.13f );
    const float off = e * ( ae <= 1.0f ? 1.0f : 2.6f ) * DegToRad;
    float       launch = c.m_launch * t[0] + t[1];
    if ( lie == SurfaceE::BUNKER ) launch += 3.0f;
    if ( lie == SurfaceE::ROUGH || lie == SurfaceE::FOREST ) launch += 1.0f, back *= 0.7f;
    const float   el = launch * DegToRad, yaw = setup.m_aim + off;
    const Vector3 f = { std::sin( yaw ), 0.0f, std::cos( yaw ) };
    out.m_vel = f * ( speed * std::cos( el ) ) + Vector3{ 0, 1, 0 } * ( speed * std::sin( el ) );
    out.m_spin = spinVector( f, back, side );
    return out;
}

/** @brief Every club, type, lie, golfer and a few errors: the same bits as 0.7. */
void launchChecks( SimLog &log, Rng &rng )
{
    int differ = 0, shots = 0;
    for ( int g = -1; g < characterCount(); ++g )
    {
        const CharacterS golfer = g < 0 ? averageCharacter() : character( g );
        for ( int c = 0; c < clubCount(); ++c )
            for ( int ty = 0; ty < 5; ++ty )
                for ( const SurfaceE lie : { SurfaceE::TEE, SurfaceE::FAIRWAY, SurfaceE::ROUGH, SurfaceE::FOREST,
                                             SurfaceE::BUNKER, SurfaceE::PUTTING_GREEN } )
                    for ( int k = 0; k < 6; ++k )
                    {
                        ShotSetupS s;
                        s.m_club = c;
                        s.m_type = static_cast<ShotTypeE>( ty );
                        s.m_impact =
                            k % 2 ? Vector2{ rng.range( -1.0f, 1.0f ), rng.range( -1.0f, 1.0f ) } : Vector2{ 0, 0 };
                        s.m_aim = rng.range( -3.0f, 3.0f );
                        s.m_powerShot = k % 3 == 2;
                        s.m_puttRange = rng.range( 3.0f, 40.0f );
                        SwingResultS r;
                        r.m_power = rng.range( 0.02f, 1.0f );
                        r.m_error = k == 0 ? 0.0f : rng.range( -3.0f, 3.0f );
                        r.m_missed = k == 5;
                        ++shots;
                        if ( !same( computeLaunch( s, r, golfer, lie ), launch07( s, r, golfer, lie ) ) ) ++differ;
                    }
    }
    log.check( differ == 0, "%d launches without a favourite: bit for bit as in 0.7 (%d differ)", shots, differ );
}

// ------------------------------------------------------------------------------------------------ the drawn swing

/** @brief What a movement came to. */
struct StrokeRunS
{
    int   m_struck = 0;      ///< strikes
    int   m_cancelled = 0;   ///< cancels
    int   m_started = 0;     ///< starts
    float m_power = 0.0f;
    float m_error = 0.0f;
    float m_tempo = 0.0f;
    float m_line = 0.0f;
};

/**
 * @brief Plays a movement at a frame rate.
 * @param[in] at       the club's place at a time (s)
 * @param[in] length   how long to watch (s)
 * @param[in] fps      frames a second
 * @param[in] device   what draws
 * @param[in] letGo    when a finger or button is lifted (s, negative: never)
 * @param[in] offset   the first frame falls this part of a frame after the movement's start
 * @param[in] tol      how forgiving
 */
StrokeRunS play( const std::function<Vector2( float )> &at, float length, float fps, StrokeDeviceE device,
                 float letGo = -1.0f, float offset = 0.0f, float tol = 1.0f )
{
    SwingStroke s;
    StrokeRunS  out;
    const float dt = 1.0f / fps;
    // A little while at the ball first: a stick stands in the middle, a finger goes down.
    float   t = -0.3f + offset * dt;
    Vector2 last = { 0, 0 };
    for ( ; t < length + 0.4f; t += dt )
    {
        StrokeInputS in;
        in.m_device = device;
        in.m_held = letGo < 0.0f || t < letGo;
        in.m_pos = in.m_held ? at( std::clamp( t, 0.0f, length ) ) : last;
        last = in.m_pos;
        const SwingStroke::EventE e = s.update( in, dt, tol );
        out.m_started += e == SwingStroke::EventE::STARTED ? 1 : 0;
        out.m_cancelled += e == SwingStroke::EventE::CANCELLED ? 1 : 0;
        if ( e == SwingStroke::EventE::STRUCK )
        {
            ++out.m_struck;
            out.m_power = s.power(), out.m_error = s.error(), out.m_tempo = s.tempoError(), out.m_line = s.lineError();
        }
    }
    return out;
}

/** @brief The same at a frame rate for a written-down movement. */
StrokeRunS play( const StrokeCurveS &c, float fps, StrokeDeviceE device, float offset = 0.0f, float tol = 1.0f )
{
    return play( [&c]( float t ) { return strokeCurveAt( c, t ); }, strokeCurveLength( c ), fps, device, -1.0f, offset,
                 tol );
}

/** @brief The same movement at every frame rate: the same power, the same error. */
void rateChecks( SimLog &log, Rng &rng )
{
    for ( const StrokeDeviceE device : { StrokeDeviceE::STICK, StrokeDeviceE::FINGER } )
    {
        float worstPower = 0.0f, worstError[3] = {};
        int   wrong = 0, n = 0;
        for ( int k = 0; k < 240; ++k )
        {
            StrokeCurveS c;
            c.m_power = rng.range( 0.2f, 1.0f );
            c.m_back = rng.range( 0.35f, 1.2f );
            c.m_hold = rng.range( 0.05f, 0.6f );
            c.m_through = rng.range( 0.2f, 0.5f );
            c.m_side = rng.range( -0.2f, 0.2f );
            const StrokeRunS fine = play( c, 960.0f, device );
            for ( int f = 0; f < 3; ++f )
            {
                static const float fps[3] = { 30.0f, 60.0f, 144.0f };
                const StrokeRunS   r = play( c, fps[f], device, rng.uniform() );
                ++n;
                if ( r.m_struck != 1 || r.m_cancelled != 0 || fine.m_struck != 1 )
                    ++wrong;
                else
                    worstPower = std::max( worstPower, std::fabs( r.m_power - fine.m_power ) ),
                    worstError[f] = std::max( worstError[f], std::fabs( r.m_error - fine.m_error ) );
            }
        }
        log.check(
            wrong == 0 && worstPower <= 0.012f && worstError[0] <= 0.2f && worstError[1] <= 0.1f &&
                worstError[2] <= 0.06f,
            "%s: %d movements at 30, 60 and 144 frames a second strike once each, as finely measured (power within %.4f; error within %.3f, %.3f, %.3f windows; %d wrong)",
            device == StrokeDeviceE::STICK ? "stick" : "finger", n, worstPower, worstError[0], worstError[1],
            worstError[2], wrong );
    }
    // The even tempo is even, and each side of it has its sign.
    StrokeCurveS     c;
    const StrokeRunS even = play( c, 60.0f, StrokeDeviceE::STICK );
    log.check( std::fabs( even.m_error ) < 0.1f && std::fabs( even.m_power - c.m_power ) < 0.005f,
               "an even swing: power %.3f of %.2f, error %.3f", even.m_power, c.m_power, even.m_error );
    c.m_through = 0.2f;
    const StrokeRunS hasty = play( c, 60.0f, StrokeDeviceE::STICK );
    c.m_through = 0.52f;
    const StrokeRunS lame = play( c, 60.0f, StrokeDeviceE::STICK );
    log.check( hasty.m_error > 0.6f && lame.m_error < -0.6f, "hasty is early (%.2f), lame is late (%.2f)",
               hasty.m_error, lame.m_error );
    c.m_through = 0.34f;
    c.m_side = 0.2f;
    const StrokeRunS right = play( c, 60.0f, StrokeDeviceE::FINGER );
    c.m_side = -0.2f;
    const StrokeRunS left = play( c, 60.0f, StrokeDeviceE::FINGER );
    log.check( right.m_error < -0.6f && left.m_error > 0.6f,
               "pushed to the right %.2f, to the left %.2f (positive: the ball goes left)", right.m_error,
               left.m_error );
    // The same rhythm at every length: a short one is no faster.
    float worst = 0.0f;
    for ( const float p : { 0.15f, 0.3f, 0.6f, 1.0f } )
    {
        StrokeCurveS q;
        q.m_power = p;
        worst = std::max( worst, std::fabs( play( q, 60.0f, StrokeDeviceE::STICK ).m_error ) );
    }
    log.check( worst < 0.12f, "one rhythm for every length (error within %.3f)", worst );
}

/** @brief Cancelling, and everything that must not strike. */
void accidentChecks( SimLog &log, Rng &rng )
{
    struct CaseS
    {
        const char                     *m_name;
        StrokeDeviceE                   m_device;
        std::function<Vector2( float )> m_at;
        float                           m_length;
        float                           m_letGo;
        bool                            m_cancel;   ///< it must say so (else it may do nothing at all)
    };
    auto ramp = []( float t, float a, float b, float t0, float t1 )
    { return a + ( b - a ) * std::clamp( ( t - t0 ) / ( t1 - t0 ), 0.0f, 1.0f ); };
    std::vector<CaseS> cases = {
        { "led back slowly (1.2 s)", StrokeDeviceE::STICK, [&]( float t )
          { return Vector2{ 0, t < 0.8f ? ramp( t, 0, 0.8f, 0, 0.6f ) : ramp( t, 0.8f, 0.0f, 0.8f, 2.0f ) }; }, 2.2f,
          -1.0f, true },
        { "led back slowly by a finger", StrokeDeviceE::FINGER, [&]( float t )
          { return Vector2{ 0, t < 0.8f ? ramp( t, 0, 0.8f, 0, 0.6f ) : ramp( t, 0.8f, 0.0f, 0.8f, 2.0f ) }; }, 2.2f,
          -1.0f, true },
        { "led back slowly and a little beyond", StrokeDeviceE::MOUSE, [&]( float t )
          { return Vector2{ 0, t < 0.8f ? ramp( t, 0, 0.5f, 0, 0.6f ) : ramp( t, 0.5f, -0.2f, 0.8f, 2.2f ) }; }, 2.4f,
          -1.0f, true },
        { "led back at once (0.9 s)", StrokeDeviceE::STICK, [&]( float t )
          { return Vector2{ 0, t < 0.8f ? ramp( t, 0, 1.0f, 0, 0.6f ) : ramp( t, 1.0f, 0.0f, 0.8f, 1.7f ) }; }, 1.9f,
          -1.0f, true },
        { "led back from half way (0.8 s)", StrokeDeviceE::FINGER, [&]( float t )
          { return Vector2{ 0, t < 0.8f ? ramp( t, 0, 0.5f, 0, 0.6f ) : ramp( t, 0.5f, -0.1f, 0.8f, 1.8f ) }; }, 1.9f,
          -1.0f, true },
        { "a finger lifted at the top", StrokeDeviceE::FINGER,
          [&]( float t ) { return Vector2{ 0, ramp( t, 0, 0.9f, 0, 0.6f ) }; }, 1.0f, 0.9f, true },
        { "a tap on the button", StrokeDeviceE::FINGER, []( float ) { return Vector2{ 0.01f, 0.01f }; }, 0.3f, 0.08f,
          false },
        { "a finger wiped sideways", StrokeDeviceE::FINGER,
          [&]( float t ) { return Vector2{ ramp( t, 0, 1.0f, 0, 0.2f ), 0.05f }; }, 0.4f, 0.3f, false },
        { "a finger wiped upwards", StrokeDeviceE::FINGER,
          [&]( float t ) { return Vector2{ 0, ramp( t, 0, -1.0f, 0, 0.2f ) }; }, 0.4f, 0.3f, false },
        { "a stick pushed forward", StrokeDeviceE::STICK,
          [&]( float t ) { return Vector2{ 0, -std::sin( std::min( t * 8.0f, 3.14f ) ) }; }, 0.6f, -1.0f, false },
        { "a jab down and up (0.13 s)", StrokeDeviceE::STICK, [&]( float t )
          { return Vector2{ 0, t < 0.06f ? ramp( t, 0, 0.6f, 0, 0.06f ) : ramp( t, 0.6f, -0.9f, 0.06f, 0.13f ) }; },
          0.4f, -1.0f, false },
        { "trembling at the ball", StrokeDeviceE::STICK, [&rng]( float )
          { return Vector2{ rng.range( -0.09f, 0.09f ), rng.range( -0.09f, 0.09f ) }; }, 3.0f, -1.0f, false },
    };
    // A stick let go from anywhere: it springs back and swings past the middle.
    for ( const float from : { 0.3f, 0.6f, 1.0f } )
        for ( const float period : { 0.05f, 0.09f, 0.15f } )
            cases.push_back( { "a stick let go", StrokeDeviceE::STICK,
                               [from, period, ramp]( float t )
                               {
                                   if ( t < 0.7f ) return Vector2{ 0, ramp( t, 0, from, 0, 0.5f ) };
                                   const float u = t - 0.7f;
                                   return Vector2{ 0, from * std::exp( -u / ( period * 0.45f ) ) *
                                                          std::cos( u / period * 6.2831853f ) };
                               },
                               1.4f, -1.0f, true } );
    int bad = 0, n = 0;
    for ( const CaseS &c : cases )
        for ( const float fps : { 30.0f, 60.0f, 144.0f } )
            for ( const float off : { 0.0f, 0.33f, 0.71f } )
            {
                const StrokeRunS r = play( c.m_at, c.m_length, fps, c.m_device, c.m_letGo, off );
                ++n;
                if ( r.m_struck == 0 && ( !c.m_cancel || r.m_cancelled == 1 ) &&
                     ( c.m_cancel || r.m_started == r.m_cancelled ) )
                    continue;
                ++bad;
                log.check( false, "%s at %.0f frames a second: %d strikes, %d starts, %d cancels", c.m_name, fps,
                           r.m_struck, r.m_started, r.m_cancelled );
            }
    log.check( bad == 0, "%d movements that are no swing: none strikes, the begun ones are cancelled", n );
    // A finger that leaves the glass on the way through struck all the same.
    int   struck = 0, tries = 0;
    float worst = 0.0f;
    for ( const float power : { 0.3f, 0.6f, 1.0f } )
        for ( const float fps : { 30.0f, 60.0f, 144.0f } )
        {
            StrokeCurveS c;
            c.m_power = power;
            const StrokeRunS whole = play( c, fps, StrokeDeviceE::FINGER );
            const StrokeRunS r = play( [&c]( float t ) { return strokeCurveAt( c, t ); }, strokeCurveLength( c ), fps,
                                       StrokeDeviceE::FINGER, c.m_back + c.m_hold + 0.3f );
            ++tries;
            struck += r.m_struck;
            worst = std::max( worst, std::fabs( r.m_error - whole.m_error ) );
        }
    log.check(
        struck == tries && worst < 0.25f,
        "a finger lifted just before the start line: %d of %d strike, the error within %.2f of the whole swing's",
        struck, tries, worst );
    // Adjusted downwards and swung from there without a stop: the power is where it turned.
    {
        float far = 0.0f;
        int   ok = 0;
        for ( const float fps : { 30.0f, 60.0f, 144.0f } )
        {
            StrokeCurveS c;
            c.m_power = 0.5f;
            c.m_back = 0.0f;
            c.m_hold = 0.0f;
            const StrokeRunS r = play(
                [&]( float t )
                {
                    return t < 0.6f   ? Vector2{ 0, ramp( t, 0, 0.8f, 0, 0.5f ) }
                           : t < 1.6f ? Vector2{ 0, ramp( t, 0.8f, 0.5f, 0.6f, 1.6f ) }
                                      : strokeCurveAt( c, t - 1.6f + 1e-4f );
                },
                2.4f, fps, StrokeDeviceE::FINGER );
            ok += r.m_struck;
            far = std::max( far, std::fabs( r.m_power - 0.5f ) );
        }
        log.check( ok == 3 && far < 0.03f, "adjusted from 0.8 down to 0.5 and swung: strikes with 0.5 (within %.3f)",
                   far );
    }
    // Trembling while it is held does not strike, and the power is what the bar showed.
    int   wrong = 0;
    float off = 0.0f;
    for ( const float fps : { 30.0f, 60.0f, 144.0f } )
        for ( int k = 0; k < 20; ++k )
        {
            StrokeCurveS c;
            c.m_power = 0.6f;
            c.m_hold = 1.5f;
            Rng              tremor( 90u + static_cast<unsigned>( k ) );
            const StrokeRunS r = play(
                [&]( float t )
                {
                    const Vector2 p = strokeCurveAt( c, t );
                    return Vector2{ p.x + tremor.range( -0.012f, 0.012f ), p.y + tremor.range( -0.012f, 0.012f ) };
                },
                strokeCurveLength( c ), fps, StrokeDeviceE::STICK );
            if ( r.m_struck != 1 )
                ++wrong;
            else
                off = std::max( off, std::fabs( r.m_power - 0.6f ) );
        }
    log.check( wrong == 0 && off < 0.02f,
               "a trembling hand strikes once, when it swings (power off by at most %.3f; %d wrong)", off, wrong );
}

/** @brief A spread of errors: how often perfect, good, inside. */
struct SpreadS
{
    float m_perfect = 0.0f, m_good = 0.0f, m_inside = 0.0f, m_power = 0.0f;
};

/**
 * @brief The clicks and the drawn swing by the same practised hand, over the difficulties. The hand is an assumption: a
 *        click falls within 22 ms (standard deviation), a drawn swing keeps its tempo within 13 %, its line within 6 % of
 *        the range and its length within 2 %.
 */
void fairChecks( SimLog &log, Rng &rng )
{
    const CharacterS golfer = averageCharacter();
    for ( int d = 0; d < 3; ++d )
        for ( const SurfaceE lie : { SurfaceE::FAIRWAY, SurfaceE::ROUGH } )
        {
            const DifficultyS diff = difficultyFor( d );
            ShotSetupS        s;
            s.m_club = 6;
            SwingMeter m;
            m.arm( meterWindow( s, golfer, lie, diff ), diff.m_meterTime, false, 0.7f );
            SpreadS   click, drawn;
            const int n = 4000;
            int       lost = 0;
            for ( int k = 0; k < n; ++k )
            {
                const float ms = 0.022f, speed = 1.0f / diff.m_meterTime;
                const float e = rng.normal() * ms * speed * SwingMeter::FallSpeedUp / m.window(),
                            p = rng.normal() * ms * speed;
                click.m_perfect += std::fabs( e ) < 0.25f ? 1.0f : 0.0f,
                    click.m_good += std::fabs( e ) < 0.5f ? 1.0f : 0.0f,
                    click.m_inside += std::fabs( e ) < 1.0f ? 1.0f : 0.0f;
                click.m_power += p * p;
                StrokeCurveS c;
                c.m_power = 0.7f + rng.normal() * 0.02f;
                c.m_through = 0.34f * std::exp( rng.normal() * 0.13f );
                c.m_side = rng.normal() * 0.06f;
                const StrokeRunS r = play( c, 60.0f, StrokeDeviceE::STICK, 0.0f, m.tolerance() );
                const float      a = r.m_struck == 1 ? std::fabs( r.m_error ) : 9.0f;
                lost += r.m_struck == 1 ? 0 : 1;
                if ( r.m_struck != 1 )
                    log.info( "not struck: %.3f back, %.3f s through, %.3f beside", c.m_power, c.m_through, c.m_side );
                if ( r.m_struck != 1 ) continue;
                drawn.m_perfect += a < 0.25f ? 1.0f : 0.0f, drawn.m_good += a < 0.5f ? 1.0f : 0.0f,
                    drawn.m_inside += a < 1.0f ? 1.0f : 0.0f;
                drawn.m_power += ( r.m_power - 0.7f ) * ( r.m_power - 0.7f );
            }
            for ( SpreadS *q : { &click, &drawn } )
                q->m_perfect /= n, q->m_good /= n, q->m_inside /= n, q->m_power = std::sqrt( q->m_power / n );
            static const char *names[3] = { "easy", "normal", "hard" };
            log.check(
                std::fabs( click.m_perfect - drawn.m_perfect ) < 0.13f &&
                    std::fabs( click.m_good - drawn.m_good ) < 0.10f &&
                    std::fabs( click.m_inside - drawn.m_inside ) < 0.08f && drawn.m_power < 0.03f && lost == 0,
                "%s, %s: clicks %.0f / %.0f / %.0f %% perfect / good / inside, drawn %.0f / %.0f / %.0f %%; power +-%.3f and +-%.3f, %d not struck",
                names[d], lie == SurfaceE::ROUGH ? "rough" : "fairway", click.m_perfect * 100, click.m_good * 100,
                click.m_inside * 100, drawn.m_perfect * 100, drawn.m_good * 100, drawn.m_inside * 100, click.m_power,
                drawn.m_power, lost );
        }
}

/** @brief The meter shows the drawn swing and gives its result like the clicks'. */
void meterChecks( SimLog &log )
{
    SwingMeter m;
    m.arm( 0.065f, 1.0f, false, 0.6f );
    log.check( std::fabs( m.tolerance() - 1.0f ) < 1e-5f,
               "the average window on normal is the measure (tolerance %.4f)", m.tolerance() );
    m.draw( 0.6f );
    const bool drawn = m.state() == SwingMeter::StateE::RISING && same( m.power(), 0.6f );
    m.cancel();
    const bool idle =
        m.state() == SwingMeter::StateE::IDLE && same( m.recommend(), 0.6f ) && same( m.window(), 0.065f );
    m.draw( 0.62f );
    m.through( 0.62f, 0.3f );
    const bool falls = m.state() == SwingMeter::StateE::FALLING && same( m.marker(), 0.3f );
    m.strike( 0.62f, 0.2f );
    const SwingResultS r = m.result();
    log.check( drawn && idle && falls && m.state() == SwingMeter::StateE::DONE && r.m_perfect && !r.m_missed &&
                   same( r.m_power, 0.62f ) && std::fabs( r.m_error - 0.2f ) < 1e-6f,
               "the meter follows: drawn, led back, through, struck (perfect at 0.2 windows)" );
    m.arm( 0.065f, 1.0f, true, 0.6f );
    m.strike( 0.62f, -1.4f );
    log.check( same( m.result().m_error, 0.0f ) && !m.result().m_perfect,
               "with the two-click help the drawn swing is straight, too, and never perfect" );
}

// ------------------------------------------------------------------------------------------------ the favourite shots

/** @brief How a shot flew over a flat fairway. */
struct FlownS
{
    float m_carry = 0.0f, m_total = 0.0f, m_apex = 0.0f;
    float m_off = 0.0f;      ///< metres left of the aim line where it came down
    float m_widest = 0.0f;   ///< ... and the furthest beside it on the way
};

/** @brief Flies a setup at an even swing. */
FlownS fly( const ShotSetupS &s, const CharacterS &g, SurfaceE lie, float power = 1.0f, float error = 0.0f,
            const Wind *wind = nullptr, SurfaceE ground = SurfaceE::FAIRWAY )
{
    SwingResultS r;
    r.m_power = power, r.m_error = error;
    const BallLaunchS l = computeLaunch( s, r, g, lie );
    BallWorldS        w;
    w.m_wind = wind;
    w.m_flat = ground;
    w.m_pin = { 1e5f, 0, 1e5f };
    BallS b;
    launchBall( b, { 0, BallRadius, 0 }, l.m_vel, l.m_spin );
    FlownS out;
    while ( ( b.m_phase == BallPhaseE::FLIGHT || b.m_phase == BallPhaseE::ROLL ) && b.m_time < 40.0f )
    {
        stepBall( b, w, PhysicsStep, nullptr );
        if ( !b.m_landed && std::fabs( b.m_pos.x ) > std::fabs( out.m_widest ) ) out.m_widest = b.m_pos.x;
    }
    out.m_carry = std::hypot( b.m_landing.x, b.m_landing.z );
    out.m_off = b.m_landing.x;   // the aim is +z, the left +x
    out.m_total = std::hypot( b.m_pos.x, b.m_pos.z );
    out.m_apex = b.m_apex;
    return out;
}

/** @brief Each favourite does what its sentence says, no more, and flies as far as the meter shows. */
void favouriteChecks( SimLog &log )
{
    const CharacterS g = averageCharacter();
    struct CaseS
    {
        FavouriteE m_fav;
        int        m_club;
        SurfaceE   m_lie, m_ground;
    };
    const CaseS cases[] = { { FavouriteE::STINGER, 0, SurfaceE::TEE, SurfaceE::FAIRWAY },
                            { FavouriteE::STINGER, 5, SurfaceE::FAIRWAY, SurfaceE::FAIRWAY },
                            { FavouriteE::STOPPER, 6, SurfaceE::FAIRWAY, SurfaceE::PUTTING_GREEN },
                            { FavouriteE::STOPPER, 9, SurfaceE::FAIRWAY, SurfaceE::PUTTING_GREEN },
                            { FavouriteE::STRAIGHT, 0, SurfaceE::TEE, SurfaceE::FAIRWAY },
                            { FavouriteE::STRAIGHT, 6, SurfaceE::FAIRWAY, SurfaceE::PUTTING_GREEN },
                            { FavouriteE::FLOP, 12, SurfaceE::FAIRWAY, SurfaceE::PUTTING_GREEN },
                            { FavouriteE::FLOP, 12, SurfaceE::BUNKER, SurfaceE::PUTTING_GREEN },
                            { FavouriteE::BEND, 1, SurfaceE::TEE, SurfaceE::FAIRWAY },
                            { FavouriteE::BEND, 5, SurfaceE::FAIRWAY, SurfaceE::FAIRWAY },
                            { FavouriteE::BEND, 8, SurfaceE::FAIRWAY, SurfaceE::PUTTING_GREEN },
                            { FavouriteE::BIG_DRIVE, 0, SurfaceE::TEE, SurfaceE::FAIRWAY },
                            { FavouriteE::BIG_DRIVE, 1, SurfaceE::TEE, SurfaceE::FAIRWAY },
                            { FavouriteE::WIND_READER, 0, SurfaceE::TEE, SurfaceE::FAIRWAY },
                            { FavouriteE::WIND_READER, 6, SurfaceE::FAIRWAY, SurfaceE::FAIRWAY } };
    float       worst = 0.0f;
    for ( const CaseS &c : cases )
    {
        ShotSetupS s;
        s.m_club = c.m_club;
        const FlownS n = fly( s, g, c.m_lie, 1.0f, 0.0f, nullptr, c.m_ground );
        s.m_powerShot = true;
        const FlownS p = fly( s, g, c.m_lie, 1.0f, 0.0f, nullptr, c.m_ground );
        s.m_powerShot = false;
        s.m_favourite = c.m_fav;
        const FlownS f = fly( s, g, c.m_lie, 1.0f, 0.0f, nullptr, c.m_ground );
        const float  shown = nominalCarry( s, g, c.m_lie );
        worst = std::max( worst, std::fabs( f.m_carry - shown ) / shown );
        log.info(
            "%-28s club %2d: %5.1f m +%4.1f, %4.1f high, %+5.1f beside at most, %+5.1f down (shown %5.1f) | ordinary %5.1f m +%4.1f, %4.1f high | power %5.1f +%4.1f",
            favouriteName( c.m_fav ), c.m_club, f.m_carry, f.m_total - f.m_carry, f.m_apex, f.m_widest, f.m_off, shown,
            n.m_carry, n.m_total - n.m_carry, n.m_apex, p.m_carry, p.m_total - p.m_carry );
    }
    log.check( worst < 0.03f, "the favourites carry what the meter shows (within %.1f %%)", worst * 100.0f );

    // What each sentence promises.
    auto pair =
        [&]( FavouriteE f, int c, SurfaceE lie, float error, const Wind *wind, SurfaceE ground, float side = 1.0f )
    {
        ShotSetupS s;
        s.m_club = c;
        const FlownS n = fly( s, g, lie, 1.0f, error, wind, ground );
        s.m_favourite = f;
        s.m_side = side;
        BallWorldS w;
        w.m_wind = wind;
        s.m_lead = favouriteLead( w, { 0, BallRadius, 0 }, s, g, lie, 1.0f );
        return std::pair<FlownS, FlownS>( n, fly( s, g, lie, 1.0f, error, wind, ground ) );
    };
    Wind head, cross;
    head.steady( { 0, 0, -8.0f } );
    cross.steady( { 6.0f, 0, 0 } );
    for ( const int c : { 0, 5 } )
    {
        const auto [n, f] =
            pair( FavouriteE::STINGER, c, c ? SurfaceE::FAIRWAY : SurfaceE::TEE, 0.0f, &head, SurfaceE::FAIRWAY );
        log.check( f.m_total > n.m_total + 3.0f && f.m_apex < 0.5f * n.m_apex,
                   "the stinger into 8 m/s, club %d: %.0f m in all, %.0f high; the ordinary shot %.0f m, %.0f high", c,
                   f.m_total, f.m_apex, n.m_total, n.m_apex );
    }
    for ( const int c : { 6, 8, 9, 11 } )
    {
        const auto [n, f] = pair( FavouriteE::STOPPER, c, SurfaceE::FAIRWAY, 0.0f, nullptr, SurfaceE::PUTTING_GREEN );
        log.check( f.m_total - f.m_carry < 0.68f * ( n.m_total - n.m_carry ),
                   "the stopper runs %.1f m on the green, the ordinary shot %.1f (club %d)", f.m_total - f.m_carry,
                   n.m_total - n.m_carry, c );
    }
    for ( const float e : { -1.8f, -0.9f, 0.9f, 1.8f } )
    {
        const auto [n, f] = pair( FavouriteE::STRAIGHT, 0, SurfaceE::TEE, e, nullptr, SurfaceE::FAIRWAY );
        log.check( std::fabs( f.m_off ) < 0.55f * std::fabs( n.m_off ),
                   "the safe one at an error of %+.1f: %+.1f m beside, the ordinary drive %+.1f", e, f.m_off, n.m_off );
    }
    for ( const float side : { -1.0f, 1.0f } )
        for ( const int c : { 1, 5, 8 } )
        {
            const auto [n, f] = pair( FavouriteE::BEND, c, SurfaceE::FAIRWAY, 0.0f, nullptr, SurfaceE::FAIRWAY, side );
            log.check(
                std::fabs( f.m_off ) < 0.5f && f.m_widest * side < -0.05f * f.m_carry,
                "the bender, club %d, curving to the %s: %.1f m out on the way, %.2f m from the aim line where it lands",
                c, side > 0.0f ? "left" : "right", std::fabs( f.m_widest ), std::fabs( f.m_off ) );
        }
    for ( const int c : { 0, 6, 11 } )
    {
        const auto [n, f] = pair( FavouriteE::WIND_READER, c, SurfaceE::FAIRWAY, 0.0f, &cross, SurfaceE::FAIRWAY );
        log.check( std::fabs( f.m_off ) < 0.5f && std::fabs( n.m_off ) > 3.0f,
                   "the wind reader in a 6 m/s crosswind, club %d: %.2f m beside, the ordinary shot %.1f", c, f.m_off,
                   n.m_off );
    }
    {
        const auto [n, f] = pair( FavouriteE::BIG_DRIVE, 0, SurfaceE::TEE, 0.0f, nullptr, SurfaceE::FAIRWAY );
        ShotSetupS p;
        p.m_club = 0, p.m_powerShot = true;
        const FlownS q = fly( p, g, SurfaceE::TEE );
        log.check( f.m_total > n.m_total * 1.07f && f.m_total <= q.m_total + 0.5f,
                   "the big drive: %.0f m, the ordinary %.0f, a power shot %.0f", f.m_total, n.m_total, q.m_total );
        const auto [n2, f2] = pair( FavouriteE::FLOP, 12, SurfaceE::ROUGH, 0.0f, nullptr, SurfaceE::PUTTING_GREEN );
        log.check( f2.m_apex > 1.3f * n2.m_apex && f2.m_total - f2.m_carry < 1.5f,
                   "the lob: %.0f m high, %.1f m of run; the ordinary wedge %.0f and %.1f", f2.m_apex,
                   f2.m_total - f2.m_carry, n2.m_apex, n2.m_total - n2.m_carry );
        ShotSetupS t;
        t.m_club = putterIndex(), t.m_type = ShotTypeE::PUTT;
        SwingResultS r;
        r.m_error = 0.8f;
        const BallLaunchS a = computeLaunch( t, r, g, SurfaceE::PUTTING_GREEN );
        t.m_favourite = FavouriteE::CALM_PUTT;
        const BallLaunchS b = computeLaunch( t, r, g, SurfaceE::PUTTING_GREEN );
        log.check( std::fabs( std::atan2( b.m_vel.x, b.m_vel.z ) / std::atan2( a.m_vel.x, a.m_vel.z ) - 0.5f ) <
                           0.01f &&
                       std::fabs( Vector3Length( a.m_vel ) - Vector3Length( b.m_vel ) ) < 1e-4f,
                   "the calm putt: half the way off the line, as fast as any putt" );
    }
    // Where they can be played, and the window.
    log.check( favouriteFits( FavouriteE::BIG_DRIVE, 0, SurfaceE::TEE, true, 380.0f ) &&
                   !favouriteFits( FavouriteE::BIG_DRIVE, 0, SurfaceE::FAIRWAY, false, 200.0f ) &&
                   favouriteClub( FavouriteE::BIG_DRIVE, 5, SurfaceE::FAIRWAY, false, 200.0f ) < 0 &&
                   favouriteClub( FavouriteE::FLOP, 9, SurfaceE::ROUGH, false, 30.0f ) == putterIndex() - 1 &&
                   favouriteClub( FavouriteE::FLOP, 9, SurfaceE::ROUGH, false, 60.0f ) < 0 &&
                   favouriteClub( FavouriteE::CALM_PUTT, putterIndex(), SurfaceE::PUTTING_GREEN, false, 8.0f ) ==
                       putterIndex() &&
                   favouriteClub( FavouriteE::CALM_PUTT, 6, SurfaceE::FAIRWAY, false, 8.0f ) < 0 &&
                   favouriteClub( FavouriteE::STINGER, putterIndex(), SurfaceE::PUTTING_GREEN, false, 8.0f ) < 0,
               "each has its places" );
    ShotSetupS w;
    w.m_club = 0;
    const float plain = meterWindow( w, g, SurfaceE::TEE, difficultyFor( 1 ) );
    w.m_favourite = FavouriteE::BIG_DRIVE;
    const float narrow = meterWindow( w, g, SurfaceE::TEE, difficultyFor( 1 ) );
    w.m_favourite = FavouriteE::STRAIGHT;
    log.check( narrow < plain && meterWindow( w, g, SurfaceE::TEE, difficultyFor( 1 ) ) > plain,
               "the big drive's window is narrower, the safe one's wider" );
}

/** @brief The charge: three clean strikes, spent by the shot, given back with a shot taken back. */
void chargeChecks( SimLog &log )
{
    FavouriteChargeS c;
    int              counted = 0;
    for ( const bool clean : { true, false, true } ) counted += c.strike( false, clean );
    const bool two = counted == 2 && !c.full();
    counted += c.strike( false, true );
    const bool three = counted == 3 && c.full();
    const bool kept = !c.strike( false, true ) && c.full();   // it waits, it does not pile up
    c.strike( true, true );
    const bool spent = c.m_now == 0;
    c.takeBack();
    log.check( two && three && kept && spent && c.full(),
               "three clean strikes fill it, the shot spends it, a take-back gives it back" );
    SwingResultS r;
    r.m_error = -0.5f;
    const bool good = favouriteClean( r, false, 100.0f, false, 0.8f ) && !favouriteClean( r, true, 1.0f, false, 0.8f );
    r.m_error = 0.6f;
    const bool wide = !favouriteClean( r, false, 100.0f, false, 0.8f );
    r.m_error = 0.0f, r.m_power = 0.7f;
    const bool two2 =
        !favouriteClean( r, false, 100.0f, true, 0.8f ) && favouriteClean( r, false, 100.0f, true, 0.72f );
    r.m_missed = true;
    log.check( good && wide && two2 && !favouriteClean( r, false, 100.0f, false, 0.7f ),
               "clean: \"Gut!\" or better, no tap-in; with two clicks the power decides" );
    // Every figure has one of its own, no two the same; the average golfer of the balance table has none.
    bool used[static_cast<int>( FavouriteE::COUNT )] = {};
    int  own = 0;
    for ( int i = 0; i < std::min( characterCount(), 8 ); ++i )
    {
        const int f = static_cast<int>( character( i ).m_favourite );
        own += f > 0 && !used[f];
        used[f] = true;
    }
    log.check( own == 8 && averageCharacter().m_favourite == FavouriteE::NONE,
               "eight figures, eight shots; the average golfer has none" );
}

/** @brief Computer golfers with and without their favourites: how often, and what it is worth. */
void pilotChecks( SimLog &log, unsigned seed )
{
    const char *e = std::getenv( "EVERGREEN_SWING_ROUNDS" );     // more rounds to measure with
    const char *who = std::getenv( "EVERGREEN_SWING_FIGURE" );   // ... of this figure only
    const int   rounds = std::clamp( e ? std::atoi( e ) : 1, 1, 200 ), courses = e ? courseCount() : 1,
                only = who ? std::atoi( who ) : -1;
    struct SumS
    {
        int m_with = 0, m_without = 0, m_used = 0;
    };
    std::vector<SumS> sums( static_cast<size_t>( 8 * rounds * courses ) );
    std::atomic<int>  next{ 0 };
    for ( int i = 0; i < 8; ++i ) (void)character( i );
    (void)club( 0 );
    // Every thread takes a course and a round: all eight figures on its holes.
    auto work = [&]()
    {
        for ( int j = next++; j < rounds * courses; j = next++ )
        {
            const int              c = j % courses;
            std::vector<Autopilot> pilots;
            for ( int k = 0; k < 16; ++k )
                pilots.emplace_back( skillOf( ( j / courses + k / 2 ) % 2 ? SkillLevelE::GOOD : SkillLevelE::CLUB ),
                                     seed * 31u + static_cast<unsigned>( j ) * 7919u +
                                         static_cast<unsigned>( k / 2 ) * 131u );
            for ( size_t h = 0; h < course( c ).m_holes.size();
                  h += e ? 1 : 2 )   // nine holes are enough for the everyday check
            {
                Terrain t;
                t.build( course( c ).m_holes[h] );
                for ( int k = 0; k < 16; ++k )
                {
                    if ( only >= 0 && k / 2 != only ) continue;
                    CharacterS golfer = character( k / 2 );
                    if ( k % 2 ) golfer.m_favourite = FavouriteE::NONE;
                    int              used = 0;
                    const PilotHoleS p = pilotPlayHole(
                        t, pilots[static_cast<size_t>( k )], golfer,
                        seed + static_cast<unsigned>( j ) * 977u + static_cast<unsigned>( h ) * 31u, 1.0f, 0, &used );
                    SumS &s = sums[static_cast<size_t>( j * 8 + k / 2 )];
                    ( k % 2 ? s.m_without : s.m_with ) += p.m_score.m_strokes;
                    s.m_used += used;
                }
            }
        }
    };
    std::vector<std::thread> pool;
    for ( int i = 0; i < 4; ++i ) pool.emplace_back( work );
    for ( std::thread &t : pool ) t.join();
    float used = 0.0f, worth = 0.0f, most = 0.0f;
    for ( int k = 0; k < 8; ++k )
    {
        SumS s;
        for ( int j = 0; j < rounds * courses; ++j )
        {
            const SumS &q = sums[static_cast<size_t>( j * 8 + k )];
            s.m_with += q.m_with, s.m_without += q.m_without, s.m_used += q.m_used;
        }
        const float n = static_cast<float>( rounds * courses ) / ( e ? 1.0f : 2.0f ),
                    u = static_cast<float>( s.m_used ) / n;
        log.info( "%-10s %-24s %.1f a round, %+.2f strokes", character( k ).m_name.c_str(),
                  favouriteName( character( k ).m_favourite ), u, static_cast<float>( s.m_with - s.m_without ) / n );
        used += u / 8.0f, most = std::max( most, u ), worth += static_cast<float>( s.m_with - s.m_without ) / n / 8.0f;
    }
    if ( only >= 0 ) return;
    log.check( used >= 0.3f && used <= 4.0f && most <= ( e ? 6.0f : 10.0f ),
               "computer golfers use it sparingly: %.1f a round, at most %.1f", used, most );
    log.check( std::fabs( worth ) < ( e ? 1.5f : 6.0f ),
               "it is worth %+.2f strokes a round (a power shot is played three times)", worth );
}

/** @brief The strike's feel: how long the hold is, and that the flight does not notice it. */
void impactChecks( SimLog &log )
{
    // The table: every kind is different, nothing is longer than it may be, a computer's shot and "off" do nothing.
    float longest = 0.0f, nudge = 0.0f;
    int   bad = 0;
    for ( int k = 0; k < 6; ++k )
        for ( const float p : { 0.05f, 0.5f, 1.0f } )
            for ( const ClubKindE c : { ClubKindE::WOOD, ClubKindE::IRON, ClubKindE::WEDGE, ClubKindE::PUTTER } )
                for ( const SurfaceE lie :
                      { SurfaceE::TEE, SurfaceE::ROUGH, SurfaceE::BUNKER, SurfaceE::PUTTING_GREEN } )
                {
                    static const float errors[6] = { 0.1f, 0.4f, 0.8f, -1.6f, 1.6f, 0.0f };
                    StrikeFactsS       f;
                    f.m_swing.m_error = errors[k], f.m_swing.m_perfect = k == 0, f.m_swing.m_missed = k == 5,
                    f.m_swing.m_power = p;
                    f.m_club = c, f.m_putt = c == ClubKindE::PUTTER, f.m_lie = lie;
                    const StrikeFeelS full = strikeFeel( f, ImpactLevelE::FULL ),
                                      soft = strikeFeel( f, ImpactLevelE::GENTLE ),
                                      off = strikeFeel( f, ImpactLevelE::OFF );
                    longest = std::max( longest, full.m_hold ), nudge = std::max( nudge, full.m_nudge );
                    bad += static_cast<int>( full.m_kind ) != k || ( f.m_putt && full.m_hold > 0.0f );
                    bad += soft.m_hold > 0.0f || soft.m_nudge > 0.0f || soft.m_sparks > full.m_sparks ||
                           soft.m_rumble.m_low > full.m_rumble.m_low;
                    bad += off.m_hold > 0.0f || off.m_nudge > 0.0f || off.m_sparks > 0 || off.m_turf > 0 ||
                           off.m_ring || off.m_body != 1.0f || off.m_layers[0].m_sound != SoundE::COUNT ||
                           ( off.m_rumble.m_time > 0.0f ) != ( k == 0 );
                    f.m_computer = true;
                    const StrikeFeelS other = strikeFeel( f, ImpactLevelE::FULL );
                    bad += other.m_hold > 0.0f || other.m_nudge > 0.0f || other.m_rumble.m_time > 0.0f;
                }
    log.check(
        bad == 0 && longest > 0.05f && longest <= ImpactHoldMost && nudge < 0.0035f,
        "the strike's table: the hold %.0f ms at most, the nudge %.2f degrees, none for putts and computer golfers; \"off\" is the plain sound",
        longest * 1000.0f, nudge * RAD2DEG );
    log.check( impactPush( 0.0f ) == 0.0f && std::fabs( impactPush( 0.033f ) - 1.0f ) < 1e-4f &&
                   impactPush( 0.2f ) < 0.05f && impactPush( 0.4f ) == 0.0f,
               "the nudge comes to rest within a fifth of a second" );
    // The hold: whole frames, never more than its length; the flight after it is the same bit for bit, the wind's clock too.
    Terrain t;
    t.build( course( 0 ).m_holes[0] );
    for ( const float rate : { 30.0f, 60.0f, 144.0f } )
    {
        const float dt = 1.0f / rate;
        HolePlay    plain, held;
        plain.start( t, 77u, 1.0f );
        held.start( t, 77u, 1.0f );
        ShotSetupS s;
        s.m_club = 0;
        SwingResultS r;
        r.m_power = 0.93f, r.m_error = 0.1f, r.m_perfect = true;
        const BallLaunchS l = computeLaunch( s, r, averageCharacter(), SurfaceE::TEE );
        plain.hit( l );
        held.hit( l );
        HoldS h;
        h.start( longest );
        int  waited = 0, frames = 0, differ = 0;
        bool over = false;
        while ( h.frame( dt ) ) ++waited;
        while ( !over && frames < 60 * 144 )
        {
            const bool     again = h.frame( dt );   // it is over: never a second time
            const OutcomeE a = plain.update( dt, nullptr ), b = held.update( dt, nullptr );
            differ += again || a != b || !same( plain.ballPos().x, held.ballPos().x ) ||
                      !same( plain.ballPos().y, held.ballPos().y ) || !same( plain.ballPos().z, held.ballPos().z ) ||
                      !same( plain.windTime(), held.windTime() );
            over = a != OutcomeE::NONE;
            ++frames;
        }
        log.check(
            over && differ == 0 && waited > 0 && static_cast<float>( waited ) * dt <= ImpactHoldMost + 1e-4f,
            "%3.0f frames a second: held %d frames (%.0f ms), then the same %d frames of flight and roll, bit for bit",
            rate, waited, static_cast<float>( waited ) * dt * 1000.0f, frames );
    }
}

/** @brief What is kept: the options, the key, a custom golfer's shot. */
void keptChecks( SimLog &log )
{
    SettingsS  s, back;
    const bool plain = s.m_swingMode == 0 && s.m_swingImpact == 0;
    s.m_swingMode = 2, s.m_swingImpact = 1;
    std::stringstream io;
    writeSettings( io, s );
    readSettings( io, back );
    log.check( plain && back.m_swingMode == 2 && back.m_swingImpact == 1,
               "swing_mode and swing_impact are kept; clicks and the full strike are the defaults" );
    // Settings of 0.7: they do not know the new action; whoever put its key on something else keeps that.
    const int fav = static_cast<int>( ActionE::FAVOURITE ), key = s.m_bind.m_key[fav];
    for ( const bool taken : { false, true } )
    {
        std::stringstream whole, old;
        SettingsS         t, u;
        if ( taken ) t.m_bind.m_key[0] = key;
        writeSettings( whole, t );
        for ( std::string line; std::getline( whole, line ); )
            if ( line.rfind( "swing_", 0 ) != 0 && line.rfind( "key_" + std::to_string( fav ) + "=", 0 ) != 0 &&
                 line.rfind( "pad_" + std::to_string( fav ) + "=", 0 ) != 0 )
                old << line << "\n";
        readSettings( old, u );
        log.check( u.m_swingMode == 0 && u.m_bind.m_key[fav] == ( taken ? 0 : key ) &&
                       u.m_bind.m_key[0] == t.m_bind.m_key[0],
                   taken ? "settings of 0.7 with its key in use: the favourite's key stays empty"
                         : "settings of 0.7: the favourite's key is its default" );
    }
    int wrong = 0;
    for ( unsigned k = 0; k < 200; ++k )
    {
        CustomS c = randomCustom( k ), d, e;
        c.m_v[static_cast<int>( FieldE::FAVOURITE )] = static_cast<int>( k % 8u );
        const std::string text = customToText( c );
        wrong += !customFromText( text, d ) ||
                 buildCustom( d, "draft" ).m_favourite != static_cast<FavouriteE>( k % 8u + 1u );
        // Kept by 0.7: without the last field.
        wrong += !customFromText( text.substr( 0, text.rfind( '.' ) ), e ) ||
                 buildCustom( e, "draft" ).m_favourite == FavouriteE::NONE;
        d.m_v[static_cast<int>( FieldE::FAVOURITE )] = e.m_v[static_cast<int>( FieldE::FAVOURITE )] = 0;
        wrong += customToText( d ) != customToText( e );   // the rest is untouched
    }
    log.check(
        wrong == 0,
        "custom golfers keep their shot; those of 0.7 get one that suits them and are otherwise the same (%d wrong)",
        wrong );
}

/** @brief A finger on the swing button, through Touch as the game asks it: from aiming into the swing. */
void touchChecks( SimLog &log )
{
    const float   W = 1920.0f, H = 1200.0f, dpi = 300.0f;
    const Vector4 safe = { 0, 0, 0, 0 };
    for ( const float fps : { 30.0f, 60.0f, 144.0f } )
    {
        for ( const bool give : { false, true } )
        {
            Touch       t;
            SwingStroke stroke;
            TouchViewS  view;
            view.m_mode = TouchModeE::AIM;
            view.m_stroke = true;
            int          struck = 0, cancelled = 0, clicks = 0;
            float        turned = 0.0f, power = 0.0f, error = 9.0f;
            StrokeCurveS c;
            c.m_power = 0.7f, c.m_back = 0.7f, c.m_hold = 0.3f, c.m_through = 0.34f;
            Vector2     from = {};
            float       range = 1.0f;
            const float end = strokeCurveLength( c );
            for ( float now = -0.2f; now < end + 0.4f; now += 1.0f / fps )
            {
                InputS                in;
                std::vector<PointerS> fingers;
                // Given up: led back over a second and a half instead of swung.
                const float   back = now - c.m_back - c.m_hold;
                const Vector2 p = give && back > 0.0f
                                      ? Vector2{ 0.0f, c.m_power * std::max( 0.0f, 1.0f - back / 1.5f ) }
                                      : strokeCurveAt( c, std::clamp( now, 0.0f, end ) );
                if ( now >= 0.0f && now < end + 0.1f )
                    fingers.push_back( { 3, { from.x + p.x * range, from.y + p.y * range } } );
                t.process( in, 1.0f / fps, view, fingers, W, H, dpi, safe );
                if ( now < 0.0f )
                    for ( const TouchControlS &b : t.controls() )
                        if ( b.m_id == ControlE::SWING ) from = b.m_centre;
                range = t.strokeRange();
                clicks += in.pressed( ActionE::SWING ),
                    turned += std::fabs( in.m_aim ) + std::fabs( in.m_impact.x ) + std::fabs( in.m_impact.y );
                const SwingStroke::EventE ev = stroke.update( in.m_stroke, 1.0f / fps, 1.0f );
                if ( ev == SwingStroke::EventE::STARTED )
                    view.m_mode = TouchModeE::SWING;   // as Game does: the buttons change under the finger
                if ( ev == SwingStroke::EventE::CANCELLED ) ++cancelled, view.m_mode = TouchModeE::AIM;
                if ( ev == SwingStroke::EventE::STRUCK ) ++struck, power = stroke.power(), error = stroke.error();
            }
            if ( give )
                log.check( struck == 0 && cancelled == 1 && clicks == 0 && turned == 0.0f,
                           "%3.0f frames a second: a finger led back slowly plays nothing", fps );
            else
                log.check(
                    struck == 1 && cancelled == 0 && clicks == 0 && turned == 0.0f &&
                        std::fabs( power - 0.7f ) < 0.012f && std::fabs( error ) < 0.3f,
                    "%3.0f frames a second: a finger from the swing button strikes once (power %.3f, error %.2f), clicks nothing and turns nothing",
                    fps, power, error );
        }
    }
}

/** @brief The suite. */
void swingSuite( SimLog &log, unsigned seed )
{
    Rng rng( seed ^ 0x5u );
    launchChecks( log, rng );
    rateChecks( log, rng );
    accidentChecks( log, rng );
    fairChecks( log, rng );
    meterChecks( log );
    favouriteChecks( log );
    chargeChecks( log );
    impactChecks( log );
    keptChecks( log );
    touchChecks( log );
    pilotChecks( log, seed );
}

const SimSuiteRegistrarS g_swing( "swing", &swingSuite );   ///< built-in

}   // namespace

}   // namespace evergreen
