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
    m_st = StatsS{};
    m_undoValid = false;
    m_finished = m_holed = false;
    m_flagIn = true;
    m_relief = false;
    m_accum = 0.0f;
    m_ball = BallS{};
    m_ball.m_pos = terrain.tee() + Vector3{ 0.0f, BallRadius + 0.03f, 0.0f };   // on a tee peg
    m_origin = m_ball.m_pos;
}

void HolePlay::placeBall( Vector2 p )
{
    m_ball = BallS{};
    m_relief = false;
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
    w.m_cupHelp = m_cupHelp;
    return w;
}

void HolePlay::hit( const BallLaunchS &launch )
{
    if ( m_finished ) return;
    m_undo = { m_ball, m_origin, m_strokes, m_flagIn, m_st };
    m_undoValid = true;
    m_st.m_lastWasPutt = lie() == SurfaceE::PUTTING_GREEN;
    m_st.m_lastDist = distanceToPin();
    if ( m_st.m_lastWasPutt ) ++m_st.m_putts;
    ++m_strokes;
    m_relief = false;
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
    OutcomeE    out = OutcomeE::REST;
    const float length = Vector2Distance( { m_origin.x, m_origin.z }, { m_ball.m_pos.x, m_ball.m_pos.z } );
    switch ( m_ball.m_phase )
    {
    case BallPhaseE::HOLED:
        m_finished = m_holed = true;
        if ( !m_st.m_lastWasPutt ) m_st.m_longest = std::max( m_st.m_longest, length );
        if ( m_st.m_lastWasPutt ) m_st.m_puttHoled = m_st.m_lastDist;
        return OutcomeE::HOLED;
    case BallPhaseE::WATER:
    {
        ++m_strokes;
        ++m_st.m_penalties;
        const Vector3 d = dropPoint( m_ball.m_splash );
        m_ball = BallS{};
        m_ball.m_pos = d;
        out = OutcomeE::WATER;
        break;
    }
    case BallPhaseE::OUT:
        ++m_strokes;
        ++m_st.m_penalties;
        m_ball = BallS{};
        m_ball.m_pos = m_origin;
        out = OutcomeE::OB;
        break;
    default:
        m_ball.m_phase = BallPhaseE::REST;
        if ( lie() == SurfaceE::OB )
        {
            ++m_strokes;
            ++m_st.m_penalties;
            m_ball = BallS{};
            m_ball.m_pos = m_origin;
            out = OutcomeE::OB;
        }
        else if ( Vector3 d; obstacleRelief( *m_terrain, m_ball.m_pos, d ) )
        {
            // At a snowman's foot: a free drop beside it, no stroke (golf's movable obstruction, a kind one).
            m_ball.m_pos = d;
            m_relief = true;
        }
        break;
    }
    if ( out == OutcomeE::REST )
    {
        if ( !m_st.m_teeShotDone && m_terrain->hole().m_par >= 4 )
        {
            m_st.m_fairway = lie() == SurfaceE::FAIRWAY;
            m_st.m_drive = length;
        }
        if ( !m_st.m_lastWasPutt ) m_st.m_longest = std::max( m_st.m_longest, length );
        if ( m_st.m_greenAt == 0 && lie() == SurfaceE::PUTTING_GREEN ) m_st.m_greenAt = m_strokes;
    }
    m_st.m_teeShotDone = true;
    if ( m_strokes >= pickupAt() )
    {
        m_finished = true;
        m_strokes = pickupAt();
        return OutcomeE::PICKUP;
    }
    return out;
}

bool HolePlay::gimmeAvailable( float radius ) const
{
    return !m_finished && !moving() && lie() == SurfaceE::PUTTING_GREEN && distanceToPin() <= radius;
}

void HolePlay::giveGimmie()
{
    if ( m_finished ) return;
    m_undo = { m_ball, m_origin, m_strokes, m_flagIn, m_st };
    m_undoValid = false;
    ++m_strokes;
    ++m_st.m_putts;
    m_st.m_gimmie = true;
    m_st.m_lastWasPutt = true;
    m_st.m_lastDist = distanceToPin();
    m_st.m_puttHoled = 0.0f;   // a given putt is no record
    const Vector3 p = m_terrain->pin();
    m_ball = BallS{};
    m_ball.m_pos = { p.x, p.y, p.z };
    m_ball.m_phase = BallPhaseE::HOLED;
    m_finished = m_holed = true;
}

void HolePlay::takeBack()
{
    if ( !m_undoValid ) return;
    m_ball = m_undo.m_ball;
    m_origin = m_undo.m_origin;
    m_strokes = m_undo.m_strokes;
    m_flagIn = m_undo.m_flagIn;
    m_st = m_undo.m_st;
    m_finished = m_holed = false;
    m_undoValid = false;
    m_relief = false;
    m_accum = 0.0f;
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
        // ... clear of what stands there, and with no spectators right before the ball
        return t.obstacles().empty() || ( obstacleDistance( t.obstacles(), q.x, q.y ) >= ReliefTo &&
                                          !obstacleCrowdInWay( t.obstacles(), { q.x, 0.0f, q.y }, t.pin() ) );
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

HoleScoreS holeScoreOf( const HolePlay &play )
{
    HoleScoreS h;
    h.m_strokes = play.strokes();
    h.m_putts = play.putts();
    h.m_penalties = play.penalties();
    h.m_fairwayHole = play.terrain().hole().m_par >= 4;
    h.m_fairway = play.fairwayHit();
    h.m_gir = play.greenInRegulation();
    h.m_pickedUp = play.finished() && !play.holed();
    h.m_chipIn = play.chipIn();
    h.m_gimmie = play.gimmie();
    h.m_drive = play.driveLength();
    h.m_longest = play.longestShot();
    h.m_holedPutt = play.holedPutt();
    return h;
}

int RoundS::total( int player ) const
{
    int t = 0;
    for ( const HoleScoreS &h : m_card[std::clamp( player, 0, 3 )] ) t += h.m_strokes;
    return t;
}

int RoundS::parSoFar( int player ) const
{
    int                p = 0;
    const CourseSpecS &c = course( m_course );
    const size_t       n = m_card[std::clamp( player, 0, 3 )].size();
    for ( size_t i = 0; i < n && i < m_holes.size(); ++i ) p += c.m_holes[m_holes[i]].m_par;
    return p;
}

int RoundS::holesDone() const
{
    size_t n = m_holes.size();
    for ( int p = 0; p < m_players; ++p ) n = std::min( n, m_card[p].size() );
    return static_cast<int>( n );
}

void RoundS::begin( int mulligans )
{
    m_players = std::clamp( m_players, 1, 4 );
    for ( int p = 0; p < 4; ++p )
    {
        m_card[p].clear();
        m_mulligans[p] = mulligans;
        m_honour[p] = p;
    }
    m_current = 0;
}

void RoundS::updateHonour()
{
    const int done = holesDone();
    if ( done <= 0 ) return;
    std::vector<int> order( m_honour, m_honour + m_players );
    std::stable_sort( order.begin(), order.end(),
                      [&]( int a, int b ) { return m_card[a][done - 1].m_strokes < m_card[b][done - 1].m_strokes; } );
    for ( int i = 0; i < m_players; ++i ) m_honour[i] = order[i];
}

int nextToPlay( const std::vector<TurnS> &players, const int *honour )
{
    const int n = static_cast<int>( players.size() );
    // Whoever has not teed off plays first, in the honour order.
    for ( int i = 0; i < n; ++i )
    {
        const int p = honour[i];
        if ( p >= 0 && p < n && !players[p].m_finished && players[p].m_strokes == 0 ) return p;
    }
    int best = -1;
    for ( int i = 0; i < n; ++i )
    {
        const int p = honour[i];
        if ( p < 0 || p >= n || players[p].m_finished ) continue;
        if ( best < 0 || players[p].m_distance > players[best].m_distance + 0.05f ) best = p;
    }
    return best;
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

/**
 * @brief A round over a stretch of a course's holes.
 * @param[in] c      the course's index
 * @param[in] first  the first hole (0-based; clamped so that the stretch fits)
 * @param[in] count  how many holes at most
 * @return the round
 */
RoundS stretch( int c, int first, int count )
{
    RoundS r;
    r.m_course = c;
    const int n = static_cast<int>( course( c ).m_holes.size() );
    const int len = std::min( count, n );
    const int from = std::clamp( first, 0, std::max( 0, n - len ) );
    for ( int i = 0; i < len; ++i ) r.m_holes.push_back( from + i );
    return r;
}

/** @return the quick round over the first three holes */
GameModeS quickRound()
{
    GameModeS m;
    m.m_id = "quick";
    m.m_nameDe = "3 Loch";
    m.m_nameEn = "3 holes";
    m.m_order = 0;
    m.m_setup = []( int c ) { return stretch( c, 0, 3 ); };
    return m;
}

/** @return the front nine */
GameModeS frontNine()
{
    GameModeS m;
    m.m_id = "front9";
    m.m_nameDe = "Vordere 9";
    m.m_nameEn = "Front 9";
    m.m_order = 1;
    m.m_setup = []( int c ) { return stretch( c, 0, 9 ); };
    return m;
}

/** @return the back nine (the last nine holes; on a short course what is left) */
GameModeS backNine()
{
    GameModeS m;
    m.m_id = "back9";
    m.m_nameDe = "Hintere 9";
    m.m_nameEn = "Back 9";
    m.m_order = 2;
    m.m_setup = []( int c ) { return stretch( c, 9, 9 ); };
    return m;
}

/** @return all eighteen holes */
GameModeS fullRound()
{
    GameModeS m;
    m.m_id = "full18";
    m.m_nameDe = "18 Loch";
    m.m_nameEn = "18 holes";
    m.m_order = 3;
    m.m_setup = []( int c ) { return stretch( c, 0, 18 ); };
    return m;
}

const GameModeRegistrarS g_quick( &quickRound );   ///< registers the quick round
const GameModeRegistrarS g_front( &frontNine );    ///< registers the front nine
const GameModeRegistrarS g_back( &backNine );      ///< registers the back nine
const GameModeRegistrarS g_full( &fullRound );     ///< registers the full round

}   // namespace

GameModeRegistrarS::GameModeRegistrarS( GameModeS ( *make )() )
{
    modeMakers().push_back( make );
}

int gameModeIndex( const std::string &id )
{
    const std::vector<GameModeS> &m = modes();
    for ( size_t i = 0; i < m.size(); ++i )
        if ( m[i].m_id == id ) return static_cast<int>( i );
    return -1;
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
