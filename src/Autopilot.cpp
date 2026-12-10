/**
 * @file Autopilot.cpp
 * @brief Planning by simulation.
 * @author Rene Weller
 */
#include "Autopilot.h"

#include "Clubs.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr float PlanStep = 1.0f / 120.0f;   ///< the planner flies at half the game's rate

/** @return the direction (yaw) from a point to another */
float yawTo( Vector3 from, Vector2 to )
{
    return std::atan2( to.x - from.x, to.y - from.z );
}

}   // namespace

float positionValue( const Terrain &t, Vector3 pos )
{
    const Vector3  pin = t.pin();
    const float    d = Vector2Distance( { pos.x, pos.z }, { pin.x, pin.z } );
    const SurfaceE s = t.surfaceAt( pos.x, pos.z );
    if ( s == SurfaceE::PUTTING_GREEN || ( s == SurfaceE::FRINGE && d < 12.0f ) )
    {
        if ( d < 0.15f ) return 1.0f;
        return 1.0f + clampf( 0.22f + 0.08f * d, 0.0f, 1.2f ) + ( s == SurfaceE::FRINGE ? 0.1f : 0.0f );
    }
    float v = 2.2f + 0.0052f * d;
    switch ( s )
    {
    case SurfaceE::SEMIROUGH: v += 0.08f; break;
    case SurfaceE::ROUGH: v += 0.25f; break;
    case SurfaceE::BUNKER: v += 0.4f; break;
    case SurfaceE::FOREST: v += 0.75f; break;
    case SurfaceE::PATH: v += 0.05f; break;
    case SurfaceE::OB:
    case SurfaceE::WATER: v += 1.5f; break;
    default: break;
    }
    // Trees right in the way to the green: a punch out sideways is likely.
    static thread_local std::vector<int> near;
    const Vector2 dir = Vector2Normalize( Vector2{ pin.x - pos.x, pin.z - pos.z } );
    for ( float a = 4.0f; a < std::min( 30.0f, d ); a += 4.0f )
    {
        const Vector2 q = Vector2{ pos.x, pos.z } + dir * a;
        t.treesNear( q.x, q.y, 3.5f, near );
        for ( int i : near )
            if ( t.trees()[i].m_height > 6.0f )
            {
                v += 0.35f;
                a = 1e9f;
                break;
            }
    }
    return v;
}

Autopilot::Autopilot( float skill, unsigned seed ) : m_skill( clampf( skill, 0.0f, 1.0f ) ), m_rng( seed )
{
}

float Autopilot::evaluate( const HolePlay &play, const CharacterS &golfer, const ShotSetupS &s, float power,
                           ShotPlanS *out ) const
{
    const Terrain &t = play.terrain();
    SwingResultS   sw;
    sw.m_power = power;
    const BallLaunchS l = computeLaunch( s, sw, golfer, play.lie() );
    BallS             b;
    launchBall( b, play.ballPos(), l.m_vel, l.m_spin );
    BallWorldS w = play.world();
    w.m_flagstick = play.lie() != SurfaceE::PUTTING_GREEN;
    // A weaker player reads the wind worse.
    w.m_windScale *= 0.55f + 0.45f * m_skill;
    simulateBall( b, w, PlanStep, nullptr, 30.0f );
    float v;
    switch ( b.m_phase )
    {
    case BallPhaseE::HOLED: v = 0.0f; break;
    case BallPhaseE::WATER: v = 1.0f + positionValue( t, findDrop( t, b.m_splash, play.ballPos() ) ); break;
    case BallPhaseE::OUT: v = 1.0f + positionValue( t, play.ballPos() ); break;
    default:
        v = t.surfaceAt( b.m_pos.x, b.m_pos.z ) == SurfaceE::OB ? 1.0f + positionValue( t, play.ballPos() )
                                                                 : positionValue( t, b.m_pos );
        break;
    }
    if ( out )
    {
        out->m_setup = s;
        out->m_power = power;
        out->m_value = v;
        out->m_rest = b.m_pos;
        out->m_restLie = t.surfaceAt( b.m_pos.x, b.m_pos.z );
    }
    return v;
}

ShotPlanS Autopilot::plan( const HolePlay &play, const CharacterS &golfer )
{
    const Terrain &t = play.terrain();
    const Vector3  ball = play.ballPos();
    const Vector3  pin = t.pin();
    const float    d = play.distanceToPin();
    const SurfaceE lie = play.lie();
    const float    toPin = yawTo( ball, { pin.x, pin.z } );
    std::vector<ShotPlanS> cands;

    if ( lie == SurfaceE::PUTTING_GREEN || ( lie == SurfaceE::FRINGE && d < 12.0f ) )
    {
        // Putts: a fan of lines and paces round the direct one.
        ShotSetupS s;
        s.m_club = putterIndex();
        s.m_type = ShotTypeE::PUTT;
        s.m_puttRange = puttRangeFor( d );
        for ( float a = -12.0f; a <= 12.0f; a += 1.0f )
            for ( float k : { 0.9f, 1.0f, 1.1f, 1.2f, 1.35f, 1.55f, 1.8f } )
            {
                s.m_aim = toPin + a * DegToRad * std::min( 1.0f, 4.0f / std::max( d, 1.0f ) + 0.3f );
                ShotPlanS p;
                evaluate( play, golfer, s, clampf( d * k / s.m_puttRange, 0.02f, 1.0f ), &p );
                p.m_value += 0.004f * std::fabs( a ) + ( k < 1.0f ? 0.03f : 0.0f );
                cands.push_back( p );
            }
    }
    else
    {
        const float along = t.alongOf( { ball.x, ball.z } );
        // Chips near the green.
        if ( d < 40.0f && lie != SurfaceE::BUNKER )
            for ( int c : { putterIndex() - 2, putterIndex() - 4, putterIndex() - 5 } )   // SW, PW, 9
            {
                ShotSetupS s;
                s.m_club = c;
                s.m_type = ShotTypeE::CHIP;
                for ( float a = -6.0f; a <= 6.0f; a += 2.0f )
                    for ( float pw = 0.15f; pw <= 1.0f; pw += 0.085f )
                    {
                        s.m_aim = toPin + a * DegToRad;
                        ShotPlanS p;
                        evaluate( play, golfer, s, pw, &p );
                        cands.push_back( p );
                    }
            }
        // Full shots: the longest clubs that do not fly much past the pin.
        std::vector<int> clubs;
        for ( int c = 0; c < putterIndex(); ++c )
        {
            if ( !clubAllowed( c, lie, play.onTee() ) ) continue;
            ShotSetupS s;
            s.m_club = c;
            if ( nominalCarry( s, golfer, lie ) <= d * 1.12f + 8.0f ) clubs.push_back( c );
            if ( clubs.size() >= 3 ) break;
        }
        if ( clubs.empty() ) clubs.push_back( putterIndex() - 1 );
        for ( int c : clubs )
        {
            ShotSetupS s;
            s.m_club = c;
            s.m_type = ShotTypeE::NORMAL;
            const float carry = nominalCarry( s, golfer, lie );
            // Aim at the pin when it is in reach, else at the fairway where the ball comes down.
            const float centre = carry * 1.05f >= d ? toPin : yawTo( ball, t.centreAt( along + carry * 1.02f ) );
            std::vector<float> powers = { 1.0f };
            if ( carry > d * 0.8f ) powers = { clampf( d * 0.92f / carry, 0.2f, 1.0f ), clampf( d * 0.84f / carry, 0.2f, 1.0f ) };
            for ( float a = -21.0f; a <= 21.0f; a += 3.0f )
                for ( float pw : powers )
                {
                    s.m_aim = centre + a * DegToRad;
                    ShotPlanS p;
                    evaluate( play, golfer, s, pw, &p );
                    p.m_value += 0.002f * std::fabs( a );
                    cands.push_back( p );
                }
            // Under the branches: a punch.
            if ( lie == SurfaceE::FOREST || lie == SurfaceE::ROUGH )
            {
                s.m_type = ShotTypeE::PUNCH;
                for ( float a = -40.0f; a <= 40.0f; a += 8.0f )
                {
                    s.m_aim = centre + a * DegToRad;
                    ShotPlanS p;
                    evaluate( play, golfer, s, 1.0f, &p );
                    cands.push_back( p );
                }
            }
        }
    }
    // The best few once more with the errors this golfer makes: the plan that forgives them wins.
    std::sort( cands.begin(), cands.end(), []( const ShotPlanS &a, const ShotPlanS &b ) { return a.m_value < b.m_value; } );
    const bool  putt = !cands.empty() && cands[0].m_setup.m_type == ShotTypeE::PUTT;
    const float spread = ( putt ? 0.8f : 1.6f + 2.5f * ( 1.0f - m_skill ) ) * DegToRad;
    ShotPlanS   best = cands.empty() ? ShotPlanS{} : cands[0];
    float       bestV = 1e9f;
    for ( size_t i = 0; i < std::min<size_t>( 6, cands.size() ); ++i )
    {
        float      sum = cands[i].m_value;
        ShotSetupS s = cands[i].m_setup;
        const float aim = s.m_aim;
        for ( float k : { -1.0f, 1.0f } )
        {
            s.m_aim = aim + k * spread;
            sum += evaluate( play, golfer, s, cands[i].m_power, nullptr );
        }
        s.m_aim = aim;
        sum += evaluate( play, golfer, s, clampf( cands[i].m_power * 1.05f, 0.02f, 1.0f ), nullptr );
        if ( sum < bestV )
        {
            bestV = sum;
            best = cands[i];
        }
    }
    return best;
}

SwingResultS Autopilot::swing( const ShotPlanS &plan, float window )
{
    (void)window;
    SwingResultS r;
    const float  miss = 1.0f - m_skill;
    const bool   putt = plan.m_setup.m_type == ShotTypeE::PUTT;
    r.m_power = clampf( plan.m_power * ( 1.0f + m_rng.normal() * ( putt ? 0.03f + 0.06f * miss : plan.m_setup.m_type == ShotTypeE::CHIP ? 0.04f + 0.08f * miss : 0.015f + 0.035f * miss ) ), 0.02f, 1.0f );
    r.m_error = clampf( m_rng.normal() * ( 0.2f + 0.75f * miss ), -3.0f, 3.0f );
    r.m_perfect = std::fabs( r.m_error ) < 0.25f;
    return r;
}

}   // namespace evergreen
