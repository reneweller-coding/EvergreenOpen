/**
 * @file Sim_Swing.cpp
 * @brief The swing suite (PLAN_0.8, 5 and 6): ordinary shots launch bit for bit as in 0.7; the drawn swing (SwingStick.h)
 *        measures the same at 30, 60 and 144 frames a second, is as fair as the clicks, can be cancelled and never strikes
 *        by accident; the favourite shots (Favourite.h) fly as they are shown.
 * @author Rene Weller
 */
#include "Ball.h"
#include "Characters.h"
#include "Clubs.h"
#include "Favourite.h"
#include "MathUtil.h"
#include "Rng.h"
#include "Shot.h"
#include "Sim.h"
#include "SwingStick.h"
#include "Weather.h"
#include "Wind.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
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
}

const SimSuiteRegistrarS g_swing( "swing", &swingSuite );   ///< built-in

}   // namespace

}   // namespace evergreen
