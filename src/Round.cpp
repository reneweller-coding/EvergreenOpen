/**
 * @file Round.cpp
 * @brief Strokes, penalties, drops, the scorecard, the mode registry and the built-in quick round.
 * @author Rene Weller
 */
#include "Round.h"

#include "Course.h"
#include "Lang.h"

#include <algorithm>

namespace evergreen
{

void HolePlay::start( const Terrain &terrain, unsigned seed, float windScale )
{
    m_terrain = &terrain;
    m_wind.reset( terrain.hole().m_wind, seed );
    m_windTime = 0.0f;
    m_windScale = windScale;
    m_rng.reseed( seed * 977u + 3u );
    m_strokes = 0;
    m_finished = m_holed = false;
    m_flagIn = true;
    m_accum = 0.0f;
    m_ball = BallS{};
    m_ball.m_pos = terrain.tee() + Vector3{ 0.0f, BallRadius + 0.03f, 0.0f };   // on a tee peg
    m_origin = m_ball.m_pos;
}

void HolePlay::placeBall( Vector2 p )
{
    m_ball = BallS{};
    m_ball.m_pos = { p.x, m_terrain->heightAt( p.x, p.y ) + BallRadius, p.y };
    m_origin = m_ball.m_pos;
    m_flagIn = lie() != SurfaceE::PUTTING_GREEN;
}

float HolePlay::distanceToPin() const
{
    const Vector3 p = m_terrain->pin();
    return Vector2Distance( { m_ball.m_pos.x, m_ball.m_pos.z }, { p.x, p.z } );
}

BallWorldS HolePlay::world() const
{
    BallWorldS w;
    w.m_terrain = m_terrain;
    w.m_wind = &m_wind;
    w.m_windTime = m_windTime;
    w.m_windScale = m_windScale;
    w.m_pin = m_terrain->pin();
    w.m_flagstick = m_flagIn;
    return w;
}

void HolePlay::hit( const BallLaunchS &launch )
{
    if ( m_finished ) return;
    ++m_strokes;
    m_origin = m_ball.m_pos;
    m_flagIn = lie() != SurfaceE::PUTTING_GREEN;
    launchBall( m_ball, m_ball.m_pos, launch.m_vel, launch.m_spin );
    m_accum = 0.0f;
}

void HolePlay::nudgeSpin( float back, float side )
{
    if ( m_ball.m_phase != BallPhaseE::FLIGHT || m_ball.m_landed ) return;
    const Vector3 f = Vector3Normalize( { m_ball.m_vel.x, 0.0f, m_ball.m_vel.z } );
    m_ball.m_spin = m_ball.m_spin + spinVector( f, back, side );
}

OutcomeE HolePlay::update( float dt, std::vector<BallEventS> *events )
{
    m_windTime += dt;
    if ( !moving() ) return OutcomeE::NONE;
    BallWorldS w = world();
    w.m_windTime = m_windTime - m_ball.m_time;   // the ball's own clock adds its time
    w.m_rng = &m_rng;
    m_accum += dt;
    while ( m_accum >= PhysicsStep && moving() )
    {
        m_accum -= PhysicsStep;
        stepBall( m_ball, w, PhysicsStep, events );
    }
    if ( moving() ) return OutcomeE::NONE;

    // The shot is over: the rules.
    OutcomeE out = OutcomeE::REST;
    switch ( m_ball.m_phase )
    {
    case BallPhaseE::HOLED:
        m_finished = m_holed = true;
        return OutcomeE::HOLED;
    case BallPhaseE::WATER:
    {
        ++m_strokes;
        const Vector3 d = dropPoint( m_ball.m_splash );
        m_ball = BallS{};
        m_ball.m_pos = d;
        out = OutcomeE::WATER;
        break;
    }
    case BallPhaseE::OUT:
        ++m_strokes;
        m_ball = BallS{};
        m_ball.m_pos = m_origin;
        out = OutcomeE::OB;
        break;
    default:
        m_ball.m_phase = BallPhaseE::REST;
        if ( lie() == SurfaceE::OB )
        {
            ++m_strokes;
            m_ball = BallS{};
            m_ball.m_pos = m_origin;
            out = OutcomeE::OB;
        }
        break;
    }
    if ( m_strokes >= pickupAt() )
    {
        m_finished = true;
        m_strokes = pickupAt();
        return OutcomeE::PICKUP;
    }
    return out;
}

Vector3 HolePlay::dropPoint( Vector3 splash ) const
{
    return findDrop( *m_terrain, splash, m_origin );
}

Vector3 findDrop( const Terrain &t, Vector3 from, Vector3 towards )
{
    // Back along the line of play from where it went in, until the ground is dry, in bounds and not sand, with two
    // metres of dry grass all round.
    Vector2       p = { from.x, from.z };
    const Vector2 o = { towards.x, towards.z };
    const Vector2 dir = Vector2Length( o - p ) > 0.1f ? Vector2Normalize( o - p ) : Vector2{ 0, -1 };
    auto          good = [&]( Vector2 q )
    {
        for ( float dx = -2.0f; dx <= 2.0f; dx += 2.0f )
            for ( float dz = -2.0f; dz <= 2.0f; dz += 2.0f )
            {
                const SurfaceE s = t.surfaceAt( q.x + dx, q.y + dz );
                if ( s == SurfaceE::WATER || s == SurfaceE::OB || s == SurfaceE::BUNKER ) return false;
            }
        return true;
    };
    for ( float d = 0.0f; d < 160.0f; d += 1.0f )
    {
        const Vector2 q = p + dir * d;
        if ( good( q ) ) return { q.x, t.heightAt( q.x, q.y ) + BallRadius, q.y };
    }
    return { towards.x, t.heightAt( towards.x, towards.z ) + BallRadius, towards.z };
}

const char *scoreName( int strokes, int par )
{
    if ( strokes == 1 ) return L( "Ass!", "Hole in one!" );
    switch ( strokes - par )
    {
    case -3: return "Albatross!";
    case -2: return "Eagle!";
    case -1: return "Birdie!";
    case 0: return "Par";
    case 1: return "Bogey";
    case 2: return L( "Doppel-Bogey", "Double bogey" );
    default: return strokes < par ? L( "Traumhaft!", "Dreamy!" ) : L( "Eingelocht", "Holed out" );
    }
}

int RoundS::total() const
{
    int t = 0;
    for ( int s : m_strokes ) t += s;
    return t;
}

int RoundS::parSoFar() const
{
    int p = 0;
    const CourseSpecS &c = course( m_course );
    for ( size_t i = 0; i < m_strokes.size() && i < m_holes.size(); ++i ) p += c.m_holes[m_holes[i]].m_par;
    return p;
}

namespace
{

/** @return the registered makers */
std::vector<GameModeS ( * )()> &modeMakers()
{
    static std::vector<GameModeS ( * )()> m;
    return m;
}

/** @return the modes */
const std::vector<GameModeS> &modes()
{
    static std::vector<GameModeS> m;
    static bool                   built = false;
    if ( !built )
    {
        built = true;
        for ( auto make : modeMakers() ) m.push_back( make() );
        std::stable_sort( m.begin(), m.end(), []( const GameModeS &a, const GameModeS &b ) { return a.m_order < b.m_order; } );
    }
    return m;
}

/** @return the quick round: every hole of the course (the foundation's three) */
GameModeS quickRound()
{
    GameModeS m;
    m.m_id = "quick";
    m.m_nameDe = "Schnelle Runde";
    m.m_nameEn = "Quick round";
    m.m_order = 0;
    m.m_setup = []( int c )
    {
        RoundS r;
        r.m_course = c;
        const int n = std::min( 3, static_cast<int>( course( c ).m_holes.size() ) );
        for ( int i = 0; i < n; ++i ) r.m_holes.push_back( i );
        return r;
    };
    return m;
}

const GameModeRegistrarS g_quick( &quickRound );   ///< registers the quick round

}   // namespace

GameModeRegistrarS::GameModeRegistrarS( GameModeS ( *make )() )
{
    modeMakers().push_back( make );
}

int gameModeCount()
{
    return static_cast<int>( modes().size() );
}

const GameModeS &gameMode( int i )
{
    static const GameModeS none = quickRound();
    const std::vector<GameModeS> &m = modes();
    if ( m.empty() ) return none;
    return m[std::clamp( i, 0, static_cast<int>( m.size() ) - 1 )];
}

}   // namespace evergreen
