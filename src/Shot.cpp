/**
 * @file Shot.cpp
 * @brief Launch, suggestions, the meter.
 * @author Rene Weller
 */
#include "Shot.h"

#include "Ball.h"
#include "Clubs.h"
#include "Lang.h"
#include "Terrain.h"
#include "Weather.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @brief What a shot type does to a full swing. */
struct TypeS
{
    float m_launch;   ///< factor on the club's launch angle
    float m_add;      ///< degrees added
    float m_spin;     ///< factor on its spin
    float m_share;    ///< factor on the carry share
    float m_window;   ///< factor on the window
};

/// By ShotTypeE.
const TypeS Types[] = { { 1.0f, 0.0f, 1.0f, 1.0f, 1.0f },
                        { 0.5f, 0.0f, 0.5f, 0.88f, 1.0f },
                        { 1.25f, 6.0f, 1.15f, 0.82f, 0.85f },
                        { 0.62f, 0.0f, 0.45f, 0.42f, 1.2f },
                        { 0.0f, 0.0f, 0.0f, 1.0f, 1.25f } };

/** @return the character's distance factor */
float powerFactor( const CharacterS &g )
{
    return 0.92f + 0.16f * clampf( g.m_power, 0.0f, 1.0f );
}

/** @return the lie's distance factor for a club */
float lieFactor( int c, SurfaceE lie )
{
    if ( lie == SurfaceE::BUNKER && club( c ).m_kind == ClubKindE::WEDGE ) return 0.88f;
    return surfaceProps( lie ).m_power;
}

/** @return what the setup's type does: a favourite shot shapes an ordinary full swing (Favourite.h) */
const TypeS &typeOf( const ShotSetupS &s )
{
    return Types[static_cast<int>( s.m_favourite != FavouriteE::NONE && s.m_type != ShotTypeE::PUTT ? ShotTypeE::NORMAL : s.m_type )];
}

}   // namespace

const char *shotTypeName( ShotTypeE t )
{
    switch ( t )
    {
    case ShotTypeE::PUNCH: return L( "Flach", "Punch" );
    case ShotTypeE::LOB: return L( "Hoch", "Lob" );
    case ShotTypeE::CHIP: return "Chip";
    case ShotTypeE::PUTT: return "Putt";
    default: return L( "Normal", "Normal" );
    }
}

BallLaunchS computeLaunch( const ShotSetupS &setup, const SwingResultS &swing, const CharacterS &golfer, SurfaceE lie )
{
    BallLaunchS  out;
    const ClubS &c = club( setup.m_club );
    const float  e = clampf( swing.m_error, -3.0f, 3.0f );
    const float  ae = std::fabs( e );
    if ( setup.m_type == ShotTypeE::PUTT || c.m_kind == ClubKindE::PUTTER )
    {
        // A putt rolls: the speed that brings it the power's share of the range on a flat green.
        const float d = clampf( swing.m_power, 0.0f, 1.05f ) * setup.m_puttRange;
        // (on the grass as it is: in the rain the same metres need a firmer stroke).
        const float grass = surfaceProps( SurfaceE::PUTTING_GREEN ).m_rolling * activeConditions().m_roll;
        const float v = std::sqrt( 2.0f * grass * std::max( d, 0.0f ) ) * 1.01f;
        float       off = e * ( ae <= 1.0f ? 0.9f : 2.2f ) * ( 1.2f - 0.4f * golfer.m_putting ) * DegToRad;
        if ( setup.m_favourite != FavouriteE::NONE ) off *= favouriteShape( setup.m_favourite ).m_error;
        const float yaw = setup.m_aim + off;
        out.m_vel = Vector3{ std::sin( yaw ), 0.0f, std::cos( yaw ) } * v;
        return out;
    }
    const TypeS &t = typeOf( setup );
    // The favourite shot's shape: nothing below is touched without one.
    const FavouriteShapeS *fav = setup.m_favourite != FavouriteE::NONE ? &favouriteShape( setup.m_favourite ) : nullptr;
    float        share = clampf( swing.m_power, 0.0f, 1.0f ) * ( setup.m_powerShot ? 1.1f : 1.0f ) * t.m_share;
    if ( ae > 1.0f ) share *= 1.0f - 0.07f * std::min( ae - 1.0f, 2.0f );
    if ( swing.m_missed ) share *= 0.5f;
    share *= powerFactor( golfer ) * lieFactor( setup.m_club, lie );
    const float speed = fav ? favouriteSpeed( setup.m_favourite, setup.m_club, share * fav->m_carry ) : launchSpeed( setup.m_club, share );

    // Spin: the club's, shaped by the type and the impact point; the timing error curves it (hook or slice).
    const float spinStat = 0.8f + 0.4f * clampf( golfer.m_spin, 0.0f, 1.0f );
    const float rad = c.m_spin * 2.0f * Pi / 60.0f;
    float       back = rad * t.m_spin * spinStat;
    const float iy = clampf( setup.m_impact.y, -1.0f, 1.0f ), ix = clampf( setup.m_impact.x, -1.0f, 1.0f );
    back *= iy > 0.0f ? 1.0f - 0.8f * iy : 1.0f + 0.55f * -iy;
    const float curveBase = std::max( rad, 4200.0f * 2.0f * Pi / 60.0f );
    float       side = -ix * curveBase * 0.16f * spinStat;
    side += e * curveBase * ( ae <= 1.0f ? 0.06f : 0.13f );
    float       off = e * ( ae <= 1.0f ? 1.0f : 2.6f ) * DegToRad;
    float       launch = c.m_launch * t.m_launch + t.m_add;
    if ( fav )
    {
        launch = c.m_launch * fav->m_launch + fav->m_add;
        back *= fav->m_spin;
        // The error's part of curve and direction, then the favourite's own curve and its start beside the aim.
        side -= e * curveBase * ( ae <= 1.0f ? 0.06f : 0.13f ) * ( 1.0f - fav->m_error );
        side += setup.m_side * curveBase * fav->m_side;
        off = off * fav->m_error + setup.m_lead;
        if ( setup.m_favourite == FavouriteE::FLOP && lie == SurfaceE::BUNKER ) launch -= 3.0f;   // the face is open enough
    }
    if ( lie == SurfaceE::BUNKER ) launch += 3.0f;
    if ( lie == SurfaceE::ROUGH || lie == SurfaceE::FOREST ) launch += 1.0f, back *= 0.7f;
    const float   el = launch * DegToRad, yaw = setup.m_aim + off;
    const Vector3 f = { std::sin( yaw ), 0.0f, std::cos( yaw ) };
    out.m_vel = f * ( speed * std::cos( el ) ) + Vector3{ 0, 1, 0 } * ( speed * std::sin( el ) );
    out.m_spin = spinVector( f, back, side );
    return out;
}

float nominalCarry( const ShotSetupS &setup, const CharacterS &golfer, SurfaceE lie )
{
    if ( setup.m_type == ShotTypeE::PUTT || club( setup.m_club ).m_kind == ClubKindE::PUTTER ) return setup.m_puttRange;
    const TypeS &t = typeOf( setup );
    const float  carry = club( setup.m_club ).m_carry * t.m_share * powerFactor( golfer ) * lieFactor( setup.m_club, lie ) *
                        ( setup.m_powerShot ? 1.1f : 1.0f );
    return setup.m_favourite != FavouriteE::NONE ? carry * favouriteShape( setup.m_favourite ).m_carry : carry;
}

float distanceAtPower( const ShotSetupS &setup, const CharacterS &golfer, SurfaceE lie, float power )
{
    return nominalCarry( setup, golfer, lie ) * clampf( power, 0.0f, 1.0f );
}

PinOffsetS pinOffset( Vector3 origin, Vector3 pin, Vector3 point )
{
    float dx = pin.x - origin.x, dz = pin.z - origin.z;
    const float len = std::sqrt( dx * dx + dz * dz );
    if ( len > 1e-4f ) dx /= len, dz /= len;
    else dx = 0.0f, dz = 1.0f;
    const float rx = -dz, rz = dx;   // facing +z, the right is -x
    const float ox = point.x - pin.x, oz = point.z - pin.z;
    return { ox * dx + oz * dz, ox * rx + oz * rz };
}

float meterWindow( const ShotSetupS &setup, const CharacterS &golfer, SurfaceE lie, const DifficultyS &diff )
{
    const bool  putt = setup.m_type == ShotTypeE::PUTT;
    const float stat = putt ? golfer.m_putting : golfer.m_accuracy;
    float       w = 0.065f * diff.m_window * ( 0.8f + 0.4f * clampf( stat, 0.0f, 1.0f ) );
    w *= typeOf( setup ).m_window;
    if ( !putt ) w *= lerpf( 1.0f, surfaceProps( lie ).m_window, clampf( diff.m_rough, 0.0f, 1.5f ) );
    if ( setup.m_powerShot ) w *= 0.7f;
    if ( setup.m_favourite != FavouriteE::NONE ) w *= favouriteShape( setup.m_favourite ).m_window;
    return w;
}

int suggestClub( float distance, SurfaceE lie, bool tee, const CharacterS &golfer, float tailwind )
{
    if ( lie == SurfaceE::PUTTING_GREEN ) return putterIndex();
    // The carry wanted: a little short of the target (the ball rolls on), more against the wind.
    const float want = distance * ( 1.0f - 0.012f * clampf( tailwind, -10.0f, 10.0f ) ) * 0.95f;
    int         best = -1;
    for ( int i = 0; i < putterIndex(); ++i )
    {
        if ( !clubAllowed( i, lie, tee ) ) continue;
        ShotSetupS s;
        s.m_club = i;
        if ( nominalCarry( s, golfer, lie ) >= want ) best = i;   // the clubs go from long to short
        else if ( best < 0 ) best = i;   // nothing reaches: the longest allowed
    }
    return best < 0 ? putterIndex() - 1 : best;
}

ShotTypeE suggestType( float distanceToPin, SurfaceE lie )
{
    if ( lie == SurfaceE::PUTTING_GREEN ) return ShotTypeE::PUTT;
    if ( lie == SurfaceE::FRINGE && distanceToPin < 15.0f ) return ShotTypeE::PUTT;
    if ( distanceToPin < 34.0f && lie != SurfaceE::BUNKER ) return ShotTypeE::CHIP;
    return ShotTypeE::NORMAL;
}

float puttRangeFor( float distance )
{
    for ( float r : { 3.0f, 6.0f, 10.0f, 15.0f, 20.0f, 30.0f, 45.0f } )
        if ( r >= distance * 1.2f ) return r;
    return 45.0f;
}

PinPowerS powerToPin( const BallWorldS &world, Vector3 ball, const ShotSetupS &setup, const CharacterS &golfer, SurfaceE lie )
{
    const float dx = world.m_pin.x - ball.x, dz = world.m_pin.z - ball.z;
    const float d = std::sqrt( dx * dx + dz * dz );
    PinPowerS   out;
    if ( d < 0.05f ) return out.m_power = 0.02f, out;
    const bool putt = setup.m_type == ShotTypeE::PUTT || club( setup.m_club ).m_kind == ClubKindE::PUTTER;
    ShotSetupS s = setup;
    s.m_aim = std::atan2( dx, dz );
    BallWorldS w = world;
    w.m_trees = false;
    w.m_flagstick = false;
    w.m_cupHelp = 0.0f;
    w.m_pin.y += 1000.0f;                          // the cup must not stop the ball here ...
    w.m_pin.x += 1000.0f;                          // ... so it is taken away
    // A putt that would die at the hole misses half the time: it is meant to get a foot past it.
    const float target = d + ( putt ? std::min( 0.4f, 0.1f + 0.1f * d ) : 0.0f );
    auto        rest = [&]( float power )
    {
        SwingResultS r;
        r.m_power = power;
        const BallLaunchS l = computeLaunch( s, r, golfer, lie );
        BallS             b;
        launchBall( b, ball, l.m_vel, l.m_spin );
        // Past the target the rest does not matter (a putt down a slope may run for long).
        while ( ( b.m_phase == BallPhaseE::FLIGHT || b.m_phase == BallPhaseE::ROLL ) && b.m_time < 40.0f )
        {
            stepBall( b, w, 1.0f / 120.0f, nullptr );
            if ( b.m_phase == BallPhaseE::ROLL && ( ( b.m_pos.x - ball.x ) * dx + ( b.m_pos.z - ball.z ) * dz ) / d > target + 3.0f && putt ) break;
        }
        return ( ( b.m_pos.x - ball.x ) * dx + ( b.m_pos.z - ball.z ) * dz ) / d;
    };
    // The smallest power that gets there: first in steps, then halved down.
    constexpr int Steps = 16;
    float         lo = 0.0f, far = 0.0f;
    for ( int i = 1; i <= Steps; ++i )
    {
        const float p = static_cast<float>( i ) / Steps, r = rest( p );
        far = std::max( far, r );
        if ( r < target )
        {
            lo = p;
            continue;
        }
        float hi = p;
        for ( int k = 0; k < 7; ++k )
        {
            const float mid = 0.5f * ( lo + hi );
            ( rest( mid ) < target ? lo : hi ) = mid;
        }
        out.m_power = std::max( hi, 0.02f );
        return out;
    }
    out.m_reach = false;
    out.m_short = std::max( d - far, 0.0f );
    return out;
}

PuttAimS puttAimPoint( const BallWorldS &world, Vector3 ball, const ShotSetupS &setup, const CharacterS &golfer, float power )
{
    PuttAimS      out;
    const Vector3 pin = world.m_pin;
    const float   d = std::sqrt( ( pin.x - ball.x ) * ( pin.x - ball.x ) + ( pin.z - ball.z ) * ( pin.z - ball.z ) );
    if ( d < 0.05f ) return out;
    ShotSetupS s = setup;
    s.m_aim = std::atan2( pin.x - ball.x, pin.z - ball.z );
    BallWorldS ghost = world;
    ghost.m_trees = false;
    ghost.m_flagstick = false;
    ghost.m_cupHelp = 0.0f;
    ghost.m_pin = { pin.x + 1e5f, pin.y, pin.z + 1e5f };   // no cup: the ball rolls through where the hole is
    SwingResultS even;
    even.m_power = power;
    float bestAim = s.m_aim, best = 1e9f;
    for ( int n = 0; n < 8; ++n )
    {
        const BallLaunchS l = computeLaunch( s, even, golfer, SurfaceE::PUTTING_GREEN );
        BallS             b;
        launchBall( b, ball, l.m_vel, l.m_spin );
        // Rolled until it passes the hole's distance (or stops short of it): how far right of the hole it is there.
        while ( ( b.m_phase == BallPhaseE::ROLL || b.m_phase == BallPhaseE::FLIGHT ) && b.m_time < 30.0f && pinOffset( ball, pin, b.m_pos ).m_along < 0.0f )
            stepBall( b, ghost, 1.0f / 120.0f, nullptr );
        const float right = pinOffset( ball, pin, b.m_pos ).m_right;
        if ( std::fabs( right ) < best ) best = std::fabs( right ), bestAim = s.m_aim;
        if ( std::fabs( right ) < 0.01f ) break;
        s.m_aim += right / d;   // right of the hole: turn left (the aim turns from +z towards +x, the player's left)
    }
    out.m_aim = bestAim;
    out.m_miss = best;
    const float x = ball.x + std::sin( bestAim ) * d, z = ball.z + std::cos( bestAim ) * d;
    out.m_point = { x, world.m_terrain ? world.m_terrain->heightAt( x, z ) : pin.y, z };
    out.m_break = std::sqrt( ( x - pin.x ) * ( x - pin.x ) + ( z - pin.z ) * ( z - pin.z ) );
    out.m_valid = true;
    return out;
}

void SwingMeter::arm( float window, float riseTime, bool twoClick, float recommend )
{
    m_state = StateE::IDLE;
    m_marker = 0.0f;
    m_power = 0.0f;
    m_window = window;
    m_riseTime = std::max( riseTime, 0.3f );
    m_twoClick = twoClick;
    m_recommend = recommend;
    m_time = 0.0f;
    m_result = SwingResultS{};
}

void SwingMeter::hold( float power, bool set )
{
    m_power = clampf( power, 0.02f, 1.0f );
    m_state = set ? StateE::FALLING : StateE::RISING;
    m_marker = set ? m_power * 0.6f : m_power;
}

void SwingMeter::draw( float power )
{
    m_state = StateE::RISING;
    m_marker = clampf( power, 0.0f, 1.0f );
}

void SwingMeter::through( float power, float marker )
{
    m_power = clampf( power, 0.02f, 1.0f );
    m_marker = clampf( marker, -0.3f, m_power );
    m_state = StateE::FALLING;
}

void SwingMeter::strike( float power, float error, bool clean )
{
    m_power = clampf( power, 0.02f, 1.0f );
    const float e = m_twoClick ? 0.0f : clampf( error, -3.0f, 3.0f );
    m_marker = clampf( e * m_window, -0.3f, 1.0f );   // where a click with this error would have stopped it
    finish( e, false );
    m_result.m_perfect = m_result.m_perfect && clean;
}

void SwingMeter::cancel()
{
    m_state = StateE::IDLE;
    m_marker = 0.0f;
    m_power = 0.0f;
    m_time = 0.0f;
}

void SwingMeter::click()
{
    switch ( m_state )
    {
    case StateE::IDLE:
        m_state = StateE::RISING;
        m_marker = 0.0f;
        m_time = 0.0f;
        break;
    case StateE::RISING:
        m_power = clampf( m_marker, 0.02f, 1.0f );
        m_state = StateE::FALLING;
        break;
    case StateE::FALLING:
        if ( !m_twoClick ) finish( m_marker / m_window, false );
        break;
    default: break;
    }
}

void SwingMeter::update( float dt )
{
    if ( m_state == StateE::RISING || m_state == StateE::FALLING ) m_time += dt;
    if ( m_state == StateE::RISING )
    {
        m_marker += dt / m_riseTime;
        if ( m_marker >= 1.0f )
        {
            // Full power: it turns by itself.
            m_marker = 1.0f;
            m_power = 1.0f;
            m_state = StateE::FALLING;
        }
    }
    else if ( m_state == StateE::FALLING )
    {
        m_marker -= dt * FallSpeedUp / m_riseTime;
        if ( m_twoClick && m_marker <= 0.0f ) finish( 0.0f, false );
        else if ( m_marker < -0.3f ) finish( -3.0f, true );
    }
}

void SwingMeter::finish( float error, bool missed )
{
    m_state = StateE::DONE;
    m_result.m_power = m_power;
    m_result.m_error = clampf( error, -3.0f, 3.0f );
    m_result.m_missed = missed;
    m_result.m_perfect = !missed && !m_twoClick && std::fabs( error ) < 0.25f;
}

}   // namespace evergreen
