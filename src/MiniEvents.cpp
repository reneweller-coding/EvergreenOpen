/**
 * @file MiniEvents.cpp
 * @brief The little joys (MiniEvents.h): the director and the squirrel's timing (no GPU), and the decor layer that
 *        casts the critters for the hole-out moments and the mini-events, moves them with their own kinds' moves
 *        (kindOps(): their states driven from here), draws them as the critter layer does and adds its own falling
 *        leaves, petals and splashes.
 * @author Rene Weller
 */
#include "MiniEvents.h"

#include "Audio.h"
#include "BallLook.h"
#include "CritterQuad.h"
#include "CritterRigs.h"
#include "Critters.h"
#include "Decor.h"
#include "Rng.h"
#include "Scenery.h"
#include "Season.h"
#include "Xmas.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace evergreen
{

// ---- The director and the squirrel's timing (no GPU) --------------------------------------------------------------

void SquirrelScriptS::update( float dt, bool arrived )
{
    m_t += dt;
    auto next = [&]( SquirrelStepE s )
    {
        m_step = s;
        m_t = 0.0f;
    };
    switch ( m_step )
    {
    case SquirrelStepE::COME:
        if ( m_hurry ) next( SquirrelStepE::LEAVE );   // it had not taken it yet: off it goes
        else if ( arrived || m_t > 7.0f ) next( SquirrelStepE::GRAB );
        break;
    case SquirrelStepE::GRAB:
        if ( m_t > 0.6f ) next( m_hurry ? SquirrelStepE::PUT : SquirrelStepE::RUN );
        break;
    case SquirrelStepE::RUN:
        if ( m_hurry || arrived || m_t > 4.0f ) next( m_hurry ? SquirrelStepE::BACK : SquirrelStepE::SIT );
        break;
    case SquirrelStepE::SIT:
        if ( m_hurry || m_t > 2.6f ) next( SquirrelStepE::BACK );
        break;
    case SquirrelStepE::BACK:
        if ( arrived || m_t > 4.0f ) next( SquirrelStepE::PUT );
        break;
    case SquirrelStepE::PUT:
        if ( m_t > 0.8f ) next( SquirrelStepE::LEAVE );
        break;
    case SquirrelStepE::LEAVE:
        if ( arrived || m_t > 5.0f ) next( SquirrelStepE::DONE );
        break;
    default: break;
    }
}

void SquirrelScriptS::hurry()
{
    m_hurry = true;
}

void MiniDirector::roundStart( unsigned seed )
{
    Rng rng( 0x51ce5eedu ^ static_cast<uint64_t>( seed ) * 2654435761u );
    const float chance[static_cast<int>( MiniE::COUNT )] = { 0.0f, 0.6f, 0.3f, 0.4f, 0.35f };
    for ( int k = 0; k < static_cast<int>( MiniE::COUNT ); ++k )
    {
        m_used[k] = false;
        m_rolled[k] = rng.uniform() < chance[k];
    }
    m_active = MiniE::NONE;
    m_molePending = false;
    m_wasBusy = false;
}

void MiniDirector::force( MiniE k )
{
    m_force = k;
}

void MiniDirector::missedPutt( float distance )
{
    if ( distance > 0.15f && distance < 2.5f ) m_molePending = true, m_moleWait = 0.0f;
}

MiniE MiniDirector::update( const JoyPlayS &p, bool enabled, bool winter, float dt )
{
    // the swing ends whatever is under way, and nothing starts until the ball has come to rest
    if ( p.m_busy && m_active != MiniE::NONE ) end();
    m_wasBusy = p.m_busy;
    if ( m_molePending && ( m_moleWait += dt ) > 4.0f ) m_molePending = false;
    if ( p.m_busy || !p.m_inRound || m_active != MiniE::NONE ) return MiniE::NONE;
    auto may = [&]( MiniE k )
    {
        const int i = static_cast<int>( k );
        if ( m_used[i] ) return false;
        if ( m_force == k ) return true;
        return m_force == MiniE::NONE && enabled && m_rolled[i] && !p.m_computer;
    };
    auto start = [&]( MiniE k )
    {
        m_active = k;
        m_used[static_cast<int>( k )] = true;
        return k;
    };
    const bool forced = m_force != MiniE::NONE;
    if ( may( MiniE::MOLE ) && ( !winter || forced ) && ( m_molePending || ( forced && p.m_aiming && p.m_putt && p.m_aimTime > 1.0f ) ) )
    {
        m_molePending = false;
        return start( MiniE::MOLE );
    }
    if ( !p.m_aiming ) return MiniE::NONE;
    if ( may( MiniE::SQUIRREL ) && p.m_onTee && !p.m_putt && p.m_aimTime > ( forced ? 1.0f : 14.0f ) ) return start( MiniE::SQUIRREL );
    if ( !p.m_putt ) return MiniE::NONE;
    if ( may( MiniE::DUCK ) && p.m_aimTime > ( forced ? 0.6f : 2.5f ) ) return start( MiniE::DUCK );
    if ( may( MiniE::BUTTERFLY ) && ( !winter || forced ) && p.m_aimTime > ( forced ? 0.6f : 5.0f ) ) return start( MiniE::BUTTERFLY );
    return MiniE::NONE;
}

void MiniDirector::end()
{
    m_active = MiniE::NONE;
}

namespace
{

JoyPlayS     g_play;
MiniDirector g_director;
bool         g_hidden = false;   ///< the squirrel holds the ball
bool         g_hold = false;     ///< the swing waits
bool         g_hurry = false;    ///< the player asked to swing while it waited

}   // namespace

void joysSetPlay( const JoyPlayS &p )
{
    g_play = p;
}

const JoyPlayS &joysPlay()
{
    return g_play;
}

void joysRoundStart( unsigned seed )
{
    g_director.roundStart( seed );
}

bool joysBallHidden()
{
    return g_hidden;
}

bool joysHoldSwing()
{
    return g_hold;
}

void joysHurry()
{
    g_hurry = true;
}

MiniDirector &joysDirector()
{
    return g_director;
}

// ---- The layer ----------------------------------------------------------------------------------------------------

namespace
{

/** @brief The kinds the layer casts. */
const CritterKindE Cast[] = { CritterKindE::SQUIRREL, CritterKindE::DUCK, CritterKindE::MOLE, CritterKindE::BUTTERFLY, CritterKindE::SPARROW,
                              CritterKindE::FISH, CritterKindE::GULL, CritterKindE::MARMOT, CritterKindE::BEE };

/** @brief What an actor does. */
enum class RoleE : int
{
    SPARROW,     ///< pecks a moment, then flutters up (Lindenhain; the winter's stand-in elsewhere)
    FISH,        ///< jumps once (Silbersee)
    GULL,        ///< glides in, circles crying, leaves (Dünenkamm)
    MARMOT,      ///< pops up from its mound, whistles, ducks (Almwiese)
    BEE,         ///< rises out of the heather (Heidekamp)
    SQUIRREL,    ///< the ball thief
    DUCK,        ///< the polite duck
    MOLE,        ///< the mole beside a missed putt
    BUTTERFLY    ///< lands on the ball
};

/** @brief One animal of the layer. */
struct ActorS
{
    CritterS        m_c;                  ///< the critter (its kind moves and poses it)
    RoleE           m_role = RoleE::SPARROW;
    float           m_t = 0.0f;           ///< seconds of its part
    int             m_step = 0;           ///< its part's step
    Vector3         m_a{}, m_b{}, m_c2{}; ///< its places
    Vector3         m_my{};               ///< where it is (x, z) when this layer moves it
    float           m_flush = 0.0f;       ///< sparrows: when they fly
    int             m_prop = -1;          ///< a hill drawn under it (0 molehill, 1 marmot mound)
    float           m_propK = 0.0f;       ///< ... how far up (0..1)
    bool            m_gone = false;       ///< done: removed
    SquirrelScriptS m_script;             ///< the squirrel's steps
};

/** @brief A falling leaf, a petal, a drop. */
struct BitS
{
    Vector3 m_pos{};
    Vector3 m_vel{};
    float   m_age = 0.0f;
    float   m_life = 3.0f;
    float   m_size = 0.04f;
    float   m_phase = 0.0f;
    Color   m_color = WHITE;
    bool    m_flutter = false;   ///< sinks swinging (a leaf, a petal) instead of falling
    bool    m_ring = false;      ///< foam spreading on the water (no fall, slowing)
    Vector3 m_drift{};           ///< a breeze carrying it (m/s)
};

/** @return the event named by the close-up (--critter-closeup joys:squirrel ...) */
MiniE closeupEvent( const std::string &k )
{
    if ( k == "joys:squirrel" ) return MiniE::SQUIRREL;
    if ( k == "joys:duck" ) return MiniE::DUCK;
    if ( k == "joys:mole" ) return MiniE::MOLE;
    if ( k == "joys:butterfly" ) return MiniE::BUTTERFLY;
    return MiniE::NONE;
}

/** @brief The layer of the little joys. */
class JoysLayer : public DecorLayer
{
public:
    explicit JoysLayer( bool headless ) : m_headless( headless ) {}

    ~JoysLayer() override
    {
        if ( m_job.valid() ) m_job.wait();
        if ( m_headless ) return;
        for ( ModelS &m : m_models ) m.release();
        for ( Mesh *m : { &m_hill, &m_mound, &m_feet, &m_disc } )
            if ( m->vertexCount > 0 ) UnloadMesh( *m ), *m = {};
    }

    void loadHole( const Terrain &t ) override
    {
        m_terrain = &t;
        m_actors.clear();
        m_bits.clear();
        m_moment = -1.0f;
        m_holeTime = 0.0f;
        m_focusSet = false;
        m_static.clear();
        float ang = 0.0f;
        const std::string &k = critterCloseupKind( &ang );
        m_closeAngle = ang;
        m_closeup = k.rfind( "joys:", 0 ) == 0;
        m_forceHoleOut = k == "joys:holeout";
        m_ballView = k == "joys:ball";   // a look at the ball itself (its colours and patterns)
        if ( closeupEvent( k ) != MiniE::NONE ) g_director.force( closeupEvent( k ) );
    }

    void unloadHole() override
    {
        m_terrain = nullptr;
        m_actors.clear();
        m_bits.clear();
        m_static.clear();
        g_hidden = g_hold = false;
    }

    void onEvent( const DecorEventS &e ) override
    {
        if ( !m_terrain ) return;
        if ( e.m_kind == DecorEventE::HOLE_START )
        {
            m_actors.clear();
            m_holeTime = 0.0f;
            m_holedOut = false;
            if ( g_director.active() != MiniE::NONE ) g_director.end();
        }
        if ( e.m_kind == DecorEventE::HOLED && m_moment < 0.0f ) m_moment = 0.0f, m_momentAt = e.m_pos;   // the moment comes a breath later
        if ( e.m_kind == DecorEventE::BALL_REST && g_play.m_putt )
            g_director.missedPutt( std::hypot( e.m_pos.x - m_terrain->pin().x, e.m_pos.z - m_terrain->pin().z ) );
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        if ( !m_terrain ) return;
        dt = std::min( dt, 0.05f );
        m_ctx = ctx;
        m_time = ctx.m_time;
        m_holeTime += dt;
        if ( !m_headless && !m_ready && !m_job.valid() && ( ctx.m_time > 3.0f || m_closeup ) ) startBuild();
        if ( !m_ready ) takeBuild();
        // the world as the cast sees it
        m_w = WorldS{};
        m_w.m_terrain = m_terrain;
        m_w.m_camera = ctx.m_camera;
        m_w.m_golfer = ctx.m_golfer;
        m_w.m_pin = m_terrain->pin();
        m_w.m_time = ctx.m_time;
        m_w.m_audio = ctx.m_audio;
        m_w.m_theme = ctx.m_theme;
        m_w.m_since = 99.0f;
        m_w.m_all = &m_none;
        if ( ctx.m_ball ) m_w.m_ball = ctx.m_ball->m_pos, m_w.m_ballVel = ctx.m_ball->m_vel;
        const bool winter = activeSeason() == SeasonE::WINTER;
        // the hole-out moment (a close-up's comes by itself two seconds into the hole)
        if ( m_forceHoleOut && !m_holedOut && m_holeTime > 2.0f && m_moment < 0.0f ) m_moment = 0.0f, m_momentAt = m_terrain->pin();
        if ( m_moment >= 0.0f )
        {
            m_moment += dt;
            if ( m_moment > 0.5f && m_ready )
            {
                holeOut( m_momentAt, winter );
                m_moment = -1.0f;
                m_holedOut = true;
            }
        }
        // the mini-events
        const MiniE was = g_director.active();
        const MiniE start = m_ready ? g_director.update( g_play, ctx.m_settings ? ctx.m_settings->m_surprises : true, winter, dt ) : MiniE::NONE;
        if ( was != MiniE::NONE && g_director.active() == MiniE::NONE ) endEvent();   // the swing came
        if ( start != MiniE::NONE && !begin( start ) ) g_director.end();
        if ( g_hurry )
        {
            g_hurry = false;
            for ( ActorS &a : m_actors )
                if ( a.m_role == RoleE::SQUIRREL ) a.m_script.hurry();
        }
        g_hidden = false;
        for ( ActorS &a : m_actors ) act( a, dt );
        std::erase_if( m_actors, []( const ActorS &a ) { return a.m_gone; } );
        bool squirrel = false, mine = false;
        for ( const ActorS &a : m_actors )
        {
            squirrel = squirrel || ( a.m_role == RoleE::SQUIRREL && a.m_script.m_step < SquirrelStepE::LEAVE );
            mine = mine || ( a.m_role == roleOf( g_director.active() ) );
        }
        if ( g_director.active() != MiniE::NONE && !mine ) g_director.end();   // its animal is done
        // the swing waits while the squirrel has the ball (and in a close-up while its event shows)
        g_hold = squirrel || ( g_director.forced() != MiniE::NONE && g_director.active() != MiniE::NONE );
        updateBits( dt );
    }

    void draw( Renderer &r ) const override
    {
        if ( m_actors.empty() && m_bits.empty() && m_static.empty() ) return;
        const bool shadow = r.inShadowPass();
        for ( const ActorS &a : m_actors )
        {
            const CritterS &c = a.m_c;
            if ( a.m_prop >= 0 && a.m_propK > 0.01f ) drawProp( a.m_prop, a.m_b, a.m_propK, a.m_c.m_yaw );
            if ( !c.m_visible || !c.m_model || c.m_model->m_nodes.empty() ) continue;
            if ( Vector3Distance( c.m_pos, r.cameraPosition() ) > 140.0f ) continue;
            Matrix world[MaxNodes];
            pose( c, world );
            if ( a.m_role == RoleE::SQUIRREL && a.m_script.holding() && !shadow && m_ctx.m_settings )
            {
                // the ball in its paws (or its mouth): the player's own look, where the nut would be
                const Vector3 at = Vector3Transform( { 0.0f, 0.0f, 0.0f }, world[Q_X1] );
                ballDraw( r, ballLookOf( *m_ctx.m_settings, g_play.m_player ), at, 1.5f, MatrixIdentity() );   // a little larger than life: it must read in its paws
            }
            if ( a.m_role == RoleE::DUCK && m_feet.vertexCount > 0 )
            {
                // the duck's feet, stepping under it as it waddles
                const float s = c.m_scale, ph = 2.0f * Pi * c.m_phase;
                for ( int side = 0; side < 2; ++side )
                {
                    const float   sd = side ? -1.0f : 1.0f, k = std::sin( ph + side * Pi );
                    const Vector3 off = { sd * 0.03f * s, std::max( 0.0f, k ) * 0.02f * s * c.m_gait, k * 0.035f * s * c.m_gait };
                    const Matrix  m = MatrixMultiply( MatrixMultiply( MatrixScale( s, s, s ), MatrixTranslate( off.x, off.y, off.z ) ),
                                                      MatrixMultiply( MatrixRotateY( c.m_yaw ), MatrixTranslate( c.m_pos.x, m_terrain->heightAt( c.m_pos.x, c.m_pos.z ) + 0.004f, c.m_pos.z ) ) );
                    m_toon.add( m_feet, m, 0, 0.003f * s );
                }
            }
            if ( !shadow && m_disc.vertexCount > 0 && c.m_model->m_shadow > 0.0f && c.m_kind != CritterKindE::FISH )
            {
                const float g = m_terrain->heightAt( c.m_pos.x, c.m_pos.z ), up = std::max( 0.0f, c.m_pos.y - g );
                const float fade = clampf( 1.0f - up / ( 1.2f * c.m_scale ), 0.0f, 1.0f );
                const float rad = c.m_model->m_shadow * c.m_scale * ( 0.75f + 0.25f * fade ) * ( a.m_role == RoleE::DUCK ? 1.6f : 1.0f );
                if ( fade > 0.05f )
                    m_shadows.push_back( { MatrixMultiply( MatrixMultiply( MatrixScale( rad, 1.0f, rad * 1.25f ), MatrixRotateY( c.m_yaw ) ), MatrixTranslate( c.m_pos.x, g + 0.02f, c.m_pos.z ) ),
                                           { 255, 255, 255, static_cast<unsigned char>( 120.0f * fade ) } } );
            }
        }
        for ( const StaticS &s : m_static ) drawProp( s.m_prop, s.m_at, 1.0f, s.m_yaw );
        m_toon.flush( r );
        if ( !shadow )
            for ( const auto &s : m_shadows ) r.draw( m_disc, LitModeE::DECAL, s.first, s.second );
        m_shadows.clear();
        if ( shadow || r.inReflection() || m_bits.empty() ) return;
        m_pts.clear(), m_cols.clear(), m_rads.clear();
        for ( const BitS &b : m_bits )
        {
            if ( b.m_age < 0.0f ) continue;
            const float f = b.m_age / b.m_life;
            Color       c = b.m_color;
            c.a = static_cast<unsigned char>( c.a * clampf( ( 1.0f - f ) * 3.0f, 0.0f, 1.0f ) * clampf( b.m_age * 8.0f, 0.0f, 1.0f ) );
            m_pts.push_back( b.m_pos ), m_cols.push_back( c );
            m_rads.push_back( b.m_size * ( 1.0f + Vector3Distance( r.cameraPosition(), b.m_pos ) * 0.012f ) );
        }
        r.drawSoftDots( m_pts.data(), m_cols.data(), m_rads.data(), static_cast<int>( m_pts.size() ) );
    }

    bool cameraShot( Vector3 &pos, Vector3 &target ) const override
    {
        if ( !m_closeup || !m_terrain ) return false;
        // the camera looks at the event from its own good side (m_view); --angle turns it round from there (180: as is)
        Vector3 f = m_focusSet ? m_focus : g_play.m_ball + Vector3{ 0.0f, 0.1f, 0.0f };
        float   d = m_focusSet ? m_focusDist : 3.0f;
        Vector3 v = m_focusSet ? m_view : flatDir( m_terrain->pin(), m_terrain->tee() );
        if ( !m_focusSet && m_forceHoleOut ) f = m_terrain->pin() + Vector3{ 0.0f, 0.6f, 0.0f }, d = 9.0f;
        if ( m_ballView ) f = g_play.m_ball + Vector3{ 0.0f, g_play.m_teeLift, 0.0f }, d = 0.3f;
        const float a = ( m_closeAngle - 180.0f ) * DegToRad;
        v = { v.x * std::cos( a ) + v.z * std::sin( a ), 0.0f, -v.x * std::sin( a ) + v.z * std::cos( a ) };
        target = f;
        pos = { f.x + v.x * d, f.y + 0.3f * d, f.z + v.z * d };
        pos.y = std::max( pos.y, m_terrain->heightAt( pos.x, pos.z ) + ( m_ballView ? 0.06f : 0.4f ) );
        return true;
    }

    // ---- for the sim suite ----

    /** @return the actors of a role (the sim suite) */
    int count( RoleE r ) const
    {
        int n = 0;
        for ( const ActorS &a : m_actors ) n += a.m_role == r ? 1 : 0;
        return n;
    }

    /** @return animals and bits of a moment on the way */
    int busyness() const { return static_cast<int>( m_actors.size() + m_bits.size() ) + ( m_moment >= 0.0f ? 1 : 0 ) + m_bells + ( m_bleat > 0.0f ? 1 : 0 ); }

private:
    struct StaticS
    {
        int     m_prop;
        Vector3 m_at;
        float   m_yaw;
    };

    bool                           m_headless = false;
    const Terrain                 *m_terrain = nullptr;
    DecorContextS                  m_ctx;
    WorldS                         m_w;
    std::vector<CritterS>          m_none;
    std::vector<ActorS>            m_actors;
    std::vector<BitS>              m_bits;
    std::vector<StaticS>           m_static;
    Rng                            m_rng{ 0x10c4 };
    float                          m_time = 0.0f;
    float                          m_holeTime = 0.0f;
    float                          m_moment = -1.0f;   ///< seconds since the ball dropped (-1: none due)
    Vector3                        m_momentAt{};
    bool                           m_holedOut = false;
    bool                           m_closeup = false;
    bool                           m_forceHoleOut = false;
    bool                           m_ballView = false;
    float                          m_closeAngle = 0.0f;
    Vector3                        m_focus{};
    Vector3                        m_view{ 0.0f, 0.0f, 1.0f };   ///< the close-up's side (flat, from the focus to the camera)
    float                          m_focusDist = 3.0f;
    bool                           m_focusSet = false;
    // the models (sculpted on a worker, uploaded here)
    ModelS                         m_models[static_cast<int>( CritterKindE::COUNT )];
    Mesh                           m_hill = {}, m_mound = {}, m_feet = {}, m_disc = {};
    std::future<void>              m_job;
    bool                           m_ready = false;
    mutable ToonList               m_toon;
    mutable std::vector<std::pair<Matrix, Color>> m_shadows;
    mutable std::vector<Vector3>   m_pts;
    mutable std::vector<Color>     m_cols;
    mutable std::vector<float>     m_rads;

    // ---- models ----

    void startBuild()
    {
        m_job = std::async( std::launch::async,
                            [this]()
                            {
                                MeshBuilder::deferUploads( true );
                                for ( CritterKindE k : Cast ) kindOps( k ).m_build( m_models[static_cast<int>( k )] );
                                m_hill = buildHill( true );
                                m_mound = buildHill( false );
                                MeshBuilder feet;   // a webbed foot and its short leg (the duck swims without them)
                                blob( feet, { 0.0f, 0.005f, 0.014f }, { 0.02f, 0.006f, 0.027f }, { 255, 160, 60, 255 }, { 236, 130, 44, 255 }, 10, 5 );
                                blob( feet, { 0.0f, 0.027f, 0.0f }, { 0.006f, 0.026f, 0.006f }, { 250, 150, 56, 255 }, 8, 4 );
                                m_feet = feet.build();
                                MeshBuilder disc;
                                for ( int k = 0; k < 16; ++k )
                                {
                                    const float a0 = 2.0f * Pi * k / 16, a1 = 2.0f * Pi * ( k + 1 ) / 16;
                                    auto        v = [&]( float a, float r )
                                    {
                                        const Vector3 p = { std::cos( a ) * r, 0.0f, std::sin( a ) * r };
                                        disc.vertex( p, { 0, 1, 0 }, WHITE, { 0.5f + p.x * 0.5f, 0.5f + p.z * 0.5f } );
                                    };
                                    v( 0, 0 ), v( a1, 1 ), v( a0, 1 );
                                }
                                m_disc = disc.build();
                                MeshBuilder::deferUploads( false );
                            } );
    }

    void takeBuild()
    {
        if ( m_headless )
        {
            m_ready = true;
            return;
        }
        if ( !m_job.valid() || m_job.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready ) return;
        m_job.get();
        for ( ModelS &m : m_models )
        {
            for ( Mesh &mesh : m.m_meshes ) uploadPending( mesh );
            for ( Mesh &mesh : m.m_lod ) uploadPending( mesh );
        }
        for ( Mesh *m : { &m_hill, &m_mound, &m_feet, &m_disc } ) uploadPending( *m );
        m_ready = true;
    }

    /** @brief A molehill (or a marmot's grassy mound), as the critter layer makes them. */
    static Mesh buildHill( bool mole )
    {
        const Color earth = { 150, 106, 72, 255 }, earthDark = { 112, 78, 54, 255 };
        const float ks = kindOps( mole ? CritterKindE::MOLE : CritterKindE::MARMOT ).m_scale, r = ( mole ? 0.15f : 0.2f ) * ks, h = ( mole ? 0.07f : 0.06f ) * ks;
        Sculpt      s;
        s.ellipsoid( { 0.0f, -h * 0.2f, 0.0f }, { r, h, r }, earth, 0.0f );
        for ( int k = 0; k < 6; ++k ) s.ellipsoid( { std::sin( k * 1.1f ) * r * 0.75f, -h * 0.3f, std::cos( k * 1.1f ) * r * 0.75f }, { r * 0.3f, h * 0.5f, r * 0.3f }, earth, 0.06f );
        s.carve( { 0.0f, h * 0.75f, mole ? 0.0f : r * 0.4f }, { r * 0.3f, h * 0.45f, r * 0.3f }, 0.03f );
        s.paint( { 0.0f, h * 0.6f, mole ? 0.0f : r * 0.4f }, { r * 0.4f, h * 0.5f, r * 0.4f }, earthDark, 0.4f );
        if ( !mole ) s.paint( { 0.0f, h, 0.0f }, { r * 0.7f, h * 0.3f, r * 0.7f }, { 130, 170, 90, 255 }, 0.6f );
        MeshBuilder mb;
        s.build( mb, 26 );
        return mb.build();
    }

    void drawProp( int prop, Vector3 at, float k, float yaw ) const
    {
        const Mesh &m = prop == 0 ? m_hill : m_mound;
        if ( m.vertexCount == 0 ) return;
        const float  e = smooth01( k );
        const Matrix t = MatrixMultiply( MatrixMultiply( MatrixScale( 0.4f + 0.6f * e, e, 0.4f + 0.6f * e ), MatrixRotateY( yaw ) ),
                                         MatrixTranslate( at.x, m_terrain->heightAt( at.x, at.z ), at.z ) );
        m_toon.add( m, t, 2, 0.01f );
    }

    /** @brief The rig's matrices of a critter as posed (as the critter layer draws them); adds its parts. */
    void pose( const CritterS &c, Matrix *world ) const
    {
        const Matrix root = MatrixMultiply( MatrixMultiply( MatrixMultiply( MatrixScale( c.m_scale, c.m_scale, c.m_scale ), MatrixRotateX( c.m_pitch ) ), MatrixRotateY( c.m_yaw ) ),
                                            MatrixTranslate( c.m_pos.x, c.m_pos.y, c.m_pos.z ) );
        const int   n = static_cast<int>( std::min<size_t>( c.m_model->m_nodes.size(), MaxNodes ) );
        bool        on[MaxNodes];
        const float outline = c.m_model->m_outline * c.m_scale;
        for ( int i = 0; i < n; ++i )
        {
            const NodeS &nd = c.m_pose[i];
            Matrix       l = MatrixMultiply( MatrixScale( nd.m_scale.x, nd.m_scale.y, nd.m_scale.z ), MatrixRotateX( nd.m_rot.x ) );
            l = MatrixMultiply( MatrixMultiply( l, MatrixRotateY( nd.m_rot.y ) ), MatrixRotateZ( nd.m_rot.z ) );
            l = MatrixMultiply( l, MatrixTranslate( nd.m_pos.x, nd.m_pos.y, nd.m_pos.z ) );
            world[i] = nd.m_parent >= 0 ? MatrixMultiply( l, world[nd.m_parent] ) : MatrixMultiply( l, root );
            on[i] = nd.m_on && ( nd.m_parent < 0 || on[nd.m_parent] );
            if ( !on[i] || nd.m_mesh < 0 ) continue;
            const size_t mi = static_cast<size_t>( nd.m_mesh );
            if ( mi >= c.m_model->m_meshes.size() ) continue;
            m_toon.add( c.m_model->m_meshes[mi], world[i], nd.m_part, nd.m_part == 1 ? 0.0f : outline );
        }
    }

    // ---- casting ----

    /** @return a new actor of a kind at a place */
    ActorS &cast( CritterKindE k, RoleE role, Vector3 at, float yaw, int variant = 0 )
    {
        CritterPlanS p{ k, at, yaw, variant };
        ActorS       a;
        a.m_c = makeCritter( p, m_w );
        a.m_c.m_model = &m_models[static_cast<int>( k )];
        a.m_c.m_rng.reseed( m_rng.next() );
        a.m_c.m_aux[3] = m_rng.range( 0.0f, 6.0f );
        a.m_role = role;
        a.m_my = at;
        m_actors.push_back( a );
        return m_actors.back();
    }

    /** @return the role of an event's animal */
    static RoleE roleOf( MiniE k )
    {
        switch ( k )
        {
        case MiniE::SQUIRREL: return RoleE::SQUIRREL;
        case MiniE::DUCK: return RoleE::DUCK;
        case MiniE::MOLE: return RoleE::MOLE;
        default: return RoleE::BUTTERFLY;
        }
    }

    /** @return the ground's height or, on water, its level */
    float floorAt( float x, float z ) const
    {
        const float wl = m_terrain->waterLevelAt( x, z );
        return wl != Terrain::NoWater ? std::max( wl, m_terrain->heightAt( x, z ) ) : m_terrain->heightAt( x, z );
    }

    /** @return dry ground, not too steep, inside the hole */
    bool dry( float x, float z ) const
    {
        const Vector2 lo = m_terrain->gridMin(), hi = m_terrain->gridMax();
        if ( x < lo.x + 3.0f || z < lo.y + 3.0f || x > hi.x - 3.0f || z > hi.y - 3.0f ) return false;
        if ( m_terrain->waterLevelAt( x, z ) != Terrain::NoWater ) return false;
        const SurfaceE s = m_terrain->surfaceAt( x, z );
        if ( s == SurfaceE::WATER || s == SurfaceE::BUNKER ) return false;
        return std::fabs( m_terrain->heightAt( x + 0.5f, z ) - m_terrain->heightAt( x - 0.5f, z ) ) < 0.45f &&
               std::fabs( m_terrain->heightAt( x, z + 0.5f ) - m_terrain->heightAt( x, z - 0.5f ) ) < 0.45f;
    }

    /**
     * @brief A dry place round a centre, searched from a preferred direction outwards.
     * @return found
     */
    bool placeNear( Vector3 centre, Vector3 dir, float rMin, float rMax, Vector3 &out, bool walkableOnly = false ) const
    {
        const float base = std::atan2( dir.x, dir.z );
        for ( int ring = 0; ring < 4; ++ring )
            for ( int k = 0; k < 12; ++k )
            {
                const float a = base + ( k % 2 ? 1.0f : -1.0f ) * ( k / 2 ) * 0.42f;
                const float r = lerpf( rMin, rMax, ring / 3.0f );
                const float x = centre.x + std::sin( a ) * r, z = centre.z + std::cos( a ) * r;
                if ( !dry( x, z ) || ( walkableOnly && !m_w.walkable( x, z ) ) ) continue;
                out = { x, m_terrain->heightAt( x, z ), z };
                return true;
            }
        return false;
    }

    /** @return the flat unit direction from a to b (or a fallback) */
    static Vector3 flatDir( Vector3 a, Vector3 b, Vector3 fallback = { 0.0f, 0.0f, 1.0f } )
    {
        const Vector3 d = { b.x - a.x, 0.0f, b.z - a.z };
        const float   l = std::hypot( d.x, d.z );
        return l > 1e-3f ? Vector3{ d.x / l, 0.0f, d.z / l } : fallback;
    }

    void focus( Vector3 at, float dist, Vector3 view )
    {
        if ( m_focusSet && m_closeup ) return;   // a close-up keeps its first view
        m_focus = at;
        m_focusDist = dist;
        m_view = flatDir( {}, view );
        m_focusSet = true;
    }

    // ---- the hole-out moments ----

    void holeOut( Vector3 pin, bool winter )
    {
        const Vector3 toCam = flatDir( pin, m_ctx.m_camera );
        const Vector3 side = { -toCam.z, 0.0f, toCam.x };
        ThemeE        theme = m_ctx.m_theme;
        if ( xmasActive() )
        {
            // Christmas time: a little snow comes down on the green to small bells; the course's own moment joins in,
            // unless that is petals or bells itself.
            snowfall( pin );
            if ( theme == ThemeE::VINEYARD || theme == ThemeE::ORCHARD ) return;
        }
        // asleep in winter: the fish, the marmot, the bees (the sparrows stand in; the heath's sheep still bleats)
        const bool sparrows = theme == ThemeE::PARKLAND || ( winter && ( theme == ThemeE::LAKES || theme == ThemeE::ALPINE ) );
        if ( sparrows )
        {
            for ( int i = 0; i < 5; ++i )
            {
                Vector3 at;
                if ( !placeNear( pin, Vector3Normalize( side * m_rng.range( -1.0f, 1.0f ) + toCam * 0.6f ), 2.0f, 4.5f, at ) ) continue;
                at.x += m_rng.range( -0.4f, 0.4f ), at.z += m_rng.range( -0.4f, 0.4f );
                ActorS &a = cast( CritterKindE::SPARROW, RoleE::SPARROW, at, m_rng.range( -Pi, Pi ) );
                a.m_flush = 0.5f + 0.12f * i;
                a.m_a = pin;
            }
            focus( pin + Vector3{ 0.0f, 0.6f, 0.0f }, 8.0f, toCam );
            return;
        }
        switch ( theme )
        {
        case ThemeE::LAKES:
        {
            // a fish leaps out of the nearest water
            Vector3 spot{};
            float   best = 1e9f;
            for ( float r = 2.0f; r < 70.0f && best > 1e8f; r += 2.0f )
                for ( int k = 0; k < 32; ++k )
                {
                    const float a = 2.0f * Pi * k / 32.0f, x = pin.x + std::sin( a ) * r, z = pin.z + std::cos( a ) * r;
                    const float wl = m_terrain->waterLevelAt( x, z );
                    bool        open = wl != Terrain::NoWater;   // water all round (not right at the bank)
                    for ( int n = 0; n < 4 && open; ++n ) open = m_terrain->waterLevelAt( x + ( n == 0 ? 0.8f : n == 1 ? -0.8f : 0.0f ), z + ( n == 2 ? 0.8f : n == 3 ? -0.8f : 0.0f ) ) != Terrain::NoWater;
                    if ( !open ) continue;
                    const float score = r - 3.0f * Vector3DotProduct( flatDir( pin, { x, 0, z } ), toCam );
                    if ( score < best ) best = score, spot = { x, wl, z };
                }
            if ( best > 1e8f )
            {
                petals( pin, false, true );   // no water near: the breeze lifts dandelion fluff instead
                return;
            }
            ActorS &a = cast( CritterKindE::FISH, RoleE::FISH, spot, 0.0f );
            a.m_c.m_home = spot;
            a.m_c.m_state = FI_LEAD;
            a.m_c.m_vel = { spot.x, 0.0f, spot.z };
            a.m_c.m_age = 0.01f;   // past its first-frame setup (which would hide it for a long while)
            a.m_c.m_visible = false;
            focus( spot + Vector3{ 0.0f, 0.3f, 0.0f }, 6.0f, toCam );
            break;
        }
        case ThemeE::LINKS:
        {
            // gulls glide in from the sea's side and circle over the green, crying
            for ( int i = 0; i < 3; ++i )
            {
                const float   a = m_rng.range( 0.0f, 2.0f * Pi );
                const Vector3 from = pin + Vector3{ std::sin( a ) * 22.0f, 9.0f + i, std::cos( a ) * 22.0f };
                ActorS       &g = cast( CritterKindE::GULL, RoleE::GULL, from, a + Pi );
                g.m_c.m_home = pin + Vector3{ 0.0f, 5.0f + 0.8f * i, 0.0f };
                g.m_a = g.m_c.m_home;
                g.m_flush = 0.4f + 1.3f * i;   // when it cries
            }
            focus( pin + Vector3{ 0.0f, 3.0f, 0.0f }, 10.0f, toCam );
            break;
        }
        case ThemeE::AUTUMN: leaves( pin ); break;
        case ThemeE::ALPINE:
        {
            Vector3 at;
            if ( !placeNear( pin, Vector3Normalize( toCam * 0.4f + side ), 4.5f, 7.0f, at, true ) && !placeNear( pin, toCam, 4.0f, 8.0f, at ) )
            {
                petals( pin, false, true );
                return;
            }
            ActorS &a = cast( CritterKindE::MARMOT, RoleE::MARMOT, at, std::atan2( pin.x - at.x, pin.z - at.z ) );
            a.m_c.m_age = 0.01f;
            a.m_c.m_state = MM_PEEK;
            a.m_c.m_sit = 1.0f;
            a.m_prop = 1;
            a.m_b = at;
            a.m_propK = 1.0f;
            focus( at + Vector3{ 0.0f, 0.3f, 0.0f }, 3.4f, flatDir( at, pin ) );
            break;
        }
        case ThemeE::ORCHARD: petals( pin, true, false ); break;
        case ThemeE::HEATH:
        {
            m_w.sound( SoundE::SHEEP_BLEAT, pin, 0.9f );
            if ( !winter )
                for ( int i = 0; i < 6; ++i )
                {
                    Vector3 at;
                    if ( !placeNear( pin, Vector3Normalize( side * m_rng.range( -1.0f, 1.0f ) + toCam * 0.5f ), 1.6f, 3.2f, at ) ) continue;
                    at.y += 0.2f;
                    ActorS &b = cast( CritterKindE::BEE, RoleE::BEE, at, m_rng.range( -Pi, Pi ) );
                    b.m_a = at;
                    b.m_c.m_radius = 0.35f;
                    b.m_c.m_scale *= 1.6f;   // a little larger than the orchard's: they must read from the green
                }
            m_bleat = 1.9f;
            focus( pin + Vector3{ 0.0f, 0.9f, 0.0f }, 5.5f, toCam );
            break;
        }
        case ThemeE::VINEYARD:
            m_bells = 3;
            m_bellClock = 0.0f;
            focus( pin + Vector3{ 0.0f, 0.6f, 0.0f }, 9.0f, toCam );
            break;
        default: break;
        }
    }

    /** @brief Goldbuche: leaves come down from the nearest broadleaf (in winter a little snow slips off it). */
    void leaves( Vector3 pin )
    {
        const TreeS *best = nullptr;
        float        bd = 45.0f;
        for ( const TreeS &t : m_terrain->trees() )
        {
            const float d = std::hypot( t.m_pos.x - pin.x, t.m_pos.z - pin.z );
            if ( !t.m_conifer && d < bd ) bd = d, best = &t;
        }
        const SeasonE season = activeSeason();
        Vector3       crown = best ? best->m_pos + Vector3{ 0.0f, best->m_height * 0.6f, 0.0f } : pin + Vector3{ -2.0f, 5.0f, 1.0f };
        const float   reach = best ? best->m_crown : 2.5f;
        // a gust shakes the tree: some leaves come down round it, most are carried over the green and the cup
        const Vector3 fromTree = flatDir( crown, pin, { 1.0f, 0.0f, 0.0f } );
        for ( int i = 0; i < 130; ++i )
        {
            const float a = m_rng.range( 0.0f, 2.0f * Pi ), r = reach * std::sqrt( m_rng.uniform() );
            BitS        b;
            const bool  carried = i % 3 != 0 || bd > 25.0f;
            if ( carried )
            {
                const float rr = 3.5f * std::sqrt( m_rng.uniform() );
                b.m_pos = pin - fromTree * 2.5f + Vector3{ std::cos( a ) * rr, m_rng.range( 2.5f, 6.0f ), std::sin( a ) * rr };
                b.m_drift = fromTree * m_rng.range( 0.4f, 0.8f );
            }
            else
                b.m_pos = crown + Vector3{ std::cos( a ) * r, m_rng.range( -0.25f, 0.25f ) * ( best ? best->m_height : 3.0f ), std::sin( a ) * r };
            b.m_vel = { m_rng.range( -0.3f, 0.3f ), -m_rng.range( 0.3f, 0.6f ), m_rng.range( -0.3f, 0.3f ) };
            b.m_age = carried ? -m_rng.range( 0.0f, 2.5f ) : 0.0f;   // the gust's leaves come one after another
            b.m_life = m_rng.range( 6.0f, 9.0f );
            b.m_size = 0.06f;
            b.m_flutter = true;
            b.m_phase = m_rng.range( 0.0f, 6.28f );
            const float u = m_rng.uniform();
            b.m_color = u < 0.35f ? Color{ 236, 170, 50, 245 } : u < 0.65f ? Color{ 214, 96, 40, 245 } : u < 0.85f ? Color{ 176, 54, 36, 245 } : Color{ 240, 200, 80, 245 };
            if ( season == SeasonE::SPRING || season == SeasonE::SUMMER ) b.m_color = u < 0.6f ? Color{ 140, 190, 70, 240 } : Color{ 176, 210, 96, 240 };
            if ( season == SeasonE::WINTER ) b.m_color = { 246, 248, 252, 230 }, b.m_size = 0.035f;
            m_bits.push_back( b );
        }
        m_w.sound( SoundE::LEAVES, Vector3Lerp( crown, pin, 0.6f ), 1.0f );
        focus( pin + Vector3{ 0.0f, 1.6f, 0.0f }, 8.0f, flatDir( pin, m_ctx.m_camera ) );
    }

    /** @brief Kirschgarten: petals burst from the cup and float down (in winter snowflakes; fluff: dandelion seeds). */
    void petals( Vector3 pin, bool chime, bool fluff )
    {
        const bool winter = activeSeason() == SeasonE::WINTER;
        for ( int i = 0; i < 100; ++i )
        {
            const float a = m_rng.range( 0.0f, 2.0f * Pi ), s = m_rng.range( 0.4f, 1.5f );
            BitS        b;
            b.m_pos = pin + Vector3{ 0.0f, 0.08f, 0.0f };
            b.m_vel = { std::cos( a ) * s, m_rng.range( 2.0f, 3.6f ), std::sin( a ) * s };
            b.m_life = m_rng.range( 4.0f, 6.5f );
            b.m_size = 0.04f;
            b.m_flutter = true;
            b.m_phase = m_rng.range( 0.0f, 6.28f );
            const float u = m_rng.uniform();
            b.m_color = u < 0.45f ? Color{ 255, 250, 252, 245 } : u < 0.85f ? Color{ 255, 196, 216, 245 } : Color{ 246, 150, 186, 245 };
            if ( winter || fluff ) b.m_color = { 246, 248, 252, 235 }, b.m_size = fluff ? 0.03f : 0.04f;
            m_bits.push_back( b );
        }
        if ( chime && m_ctx.m_audio ) m_w.sound( SoundE::PERFECT, pin, 0.45f );
        focus( pin + Vector3{ 0.0f, 0.9f, 0.0f }, 6.5f, flatDir( pin, m_ctx.m_camera ) );
    }

    /** @brief Christmas time: snowflakes float down over the green for a few seconds, small bells ring. */
    void snowfall( Vector3 pin )
    {
        for ( int i = 0; i < 130; ++i )
        {
            const float a = m_rng.range( 0.0f, 2.0f * Pi ), d = 4.2f * std::sqrt( m_rng.uniform() );
            BitS        b;
            b.m_pos = pin + Vector3{ std::cos( a ) * d, m_rng.range( 2.4f, 4.6f ), std::sin( a ) * d };
            b.m_vel = { m_rng.range( -0.2f, 0.2f ), -0.5f, m_rng.range( -0.2f, 0.2f ) };
            b.m_age = -m_rng.range( 0.0f, 2.6f );
            b.m_life = m_rng.range( 4.0f, 6.0f );
            b.m_size = m_rng.range( 0.028f, 0.052f );
            b.m_flutter = true;
            b.m_phase = m_rng.range( 0.0f, 6.28f );
            b.m_color = { 250, 252, 255, 240 };
            m_bits.push_back( b );
        }
        m_w.sound( SoundE::SLEIGH_BELLS, pin, 0.8f );
        focus( pin + Vector3{ 0.0f, 1.3f, 0.0f }, 7.0f, flatDir( pin, m_ctx.m_camera ) );
    }

    /** @brief A little splash where the fish goes in or out. */
    void splash( Vector3 at )
    {
        for ( int k = 0; k < 24; ++k )
        {
            const float a = m_rng.range( 0.0f, 6.28f ), s = m_rng.range( 0.3f, 1.0f );
            BitS        b;
            b.m_pos = at + Vector3{ 0.0f, 0.03f, 0.0f };
            b.m_vel = { std::cos( a ) * s, m_rng.range( 1.2f, 2.6f ), std::sin( a ) * s };
            b.m_life = m_rng.range( 0.5f, 0.8f );
            b.m_size = m_rng.range( 0.025f, 0.05f );
            b.m_color = { 236, 246, 252, 230 };
            m_bits.push_back( b );
        }
        for ( int k = 0; k < 28; ++k )
        {
            // a ring of foam spreading where it broke the water
            const float a = 2.0f * Pi * k / 28.0f;
            BitS        b;
            b.m_pos = at + Vector3{ 0.0f, 0.02f, 0.0f };
            b.m_vel = { std::cos( a ) * 0.9f, 0.0f, std::sin( a ) * 0.9f };
            b.m_life = 1.4f;
            b.m_size = 0.035f;
            b.m_color = { 246, 250, 255, 170 };
            b.m_ring = true;
            m_bits.push_back( b );
        }
    }

    void updateBits( float dt )
    {
        // the bells of Rebenhang's village, the heath's second bleat
        if ( m_bells > 0 && ( m_bellClock -= dt ) <= 0.0f )
        {
            if ( m_ctx.m_audio ) m_ctx.m_audio->play( SoundE::VILLAGE_BELL, m_bells == 3 ? 0.9f : 0.75f );
            --m_bells;
            m_bellClock = 1.5f;
        }
        if ( m_bleat > 0.0f && ( m_bleat -= dt ) <= 0.0f ) m_w.sound( SoundE::SHEEP_BLEAT, m_terrain->pin(), 0.6f );
        for ( BitS &b : m_bits )
        {
            b.m_age += dt;
            if ( b.m_age < 0.0f ) continue;   // not yet
            if ( b.m_flutter )
            {
                b.m_pos = b.m_pos + b.m_drift * dt;
                // thrown up, then sinking, swinging to and fro
                b.m_vel.y = std::max( b.m_vel.y - 6.0f * dt, -0.55f );
                b.m_vel.x *= std::max( 0.0f, 1.0f - 1.2f * dt ), b.m_vel.z *= std::max( 0.0f, 1.0f - 1.2f * dt );
                const float sw = std::sin( b.m_age * 2.3f + b.m_phase );
                b.m_pos = b.m_pos + Vector3{ b.m_vel.x + sw * 0.45f, b.m_vel.y + std::fabs( sw ) * 0.2f, b.m_vel.z + std::cos( b.m_age * 1.7f + b.m_phase ) * 0.3f } * dt;
                const float g = floorAt( b.m_pos.x, b.m_pos.z ) + 0.03f;
                if ( b.m_pos.y < g ) b.m_pos.y = g, b.m_vel = {}, b.m_life = std::min( b.m_life, b.m_age + 1.5f );
                continue;
            }
            if ( b.m_ring ) b.m_vel = b.m_vel * std::max( 0.0f, 1.0f - 1.3f * dt );
            else b.m_vel.y -= 9.81f * dt;
            b.m_pos = b.m_pos + b.m_vel * dt;
        }
        std::erase_if( m_bits, []( const BitS &b ) { return b.m_age > b.m_life; } );
    }

    int   m_bells = 0;
    float m_bellClock = 0.0f;
    float m_bleat = 0.0f;

    // ---- the mini-events ----

    /** @return the event could be cast */
    bool begin( MiniE k )
    {
        const Vector3 ball = g_play.m_ball, pin = m_terrain->pin();
        const Vector3 line = flatDir( ball, pin );
        Vector3       perp = { -line.z, 0.0f, line.x };
        if ( Vector3DotProduct( perp, g_play.m_golfer - ball ) > 0.0f ) perp = perp * -1.0f;   // the side away from the golfer
        switch ( k )
        {
        case MiniE::SQUIRREL:
        {
            // in from the side away from the golfer, a few metres off; it will sit a little way beyond the ball
            const Vector3 away = flatDir( g_play.m_golfer, ball, perp );
            Vector3       from, sit;
            if ( !placeNear( ball, Vector3Normalize( away + line * 0.3f ), 6.0f, 8.5f, from ) ) return false;
            if ( !placeNear( ball, Vector3Normalize( away * 0.8f - line * 0.6f ), 2.0f, 2.8f, sit ) ) return false;
            ActorS &a = cast( CritterKindE::SQUIRREL, RoleE::SQUIRREL, from, std::atan2( ball.x - from.x, ball.z - from.z ) );
            a.m_a = from;
            a.m_b = ball - flatDir( from, ball ) * 0.13f;   // where it stands to take the ball
            a.m_c2 = sit;
            a.m_c.m_age = 0.01f;
            a.m_c.m_sit = 0.0f;
            focus( Vector3Lerp( ball, sit, 0.4f ) + Vector3{ 0.0f, 0.12f, 0.0f }, 2.6f, line );
            return true;
        }
        case MiniE::DUCK:
        {
            const float   toPin = std::hypot( pin.x - ball.x, pin.z - ball.z );
            const Vector3 wait = ball + line * std::clamp( toPin * 0.45f, 0.8f, 2.4f ) + perp * 1.7f;
            const Vector3 from = wait + perp * 3.2f + line * 1.2f;
            if ( !dry( wait.x, wait.z ) || !dry( from.x, from.z ) ) return false;
            ActorS &a = cast( CritterKindE::DUCK, RoleE::DUCK, { from.x, m_terrain->heightAt( from.x, from.z ), from.z }, std::atan2( wait.x - from.x, wait.z - from.z ) );
            a.m_a = from;
            a.m_b = wait;
            a.m_c.m_wait = 99.0f;
            focus( Vector3Lerp( ball, wait, 0.6f ) + Vector3{ 0.0f, 0.1f, 0.0f }, 3.0f, perp * 0.5f - line );
            return true;
        }
        case MiniE::MOLE:
        {
            // beside the missed putt, behind it and off its line
            Vector3 at = ball - line * 0.7f + perp * 0.8f;
            if ( !dry( at.x, at.z ) ) at = ball - line * 0.7f - perp * 0.8f;
            if ( !dry( at.x, at.z ) ) return false;
            at.y = m_terrain->heightAt( at.x, at.z );
            ActorS &a = cast( CritterKindE::MOLE, RoleE::MOLE, at, std::atan2( ball.x - at.x, ball.z - at.z ) );
            a.m_c.m_age = 0.01f;
            a.m_c.m_state = ML_HIDE;
            a.m_c.m_wait = 99.0f;
            a.m_c.m_aux[0] = -0.3f;
            a.m_prop = 0;
            a.m_b = at;
            focus( Vector3Lerp( at, ball, 0.3f ) + Vector3{ 0.0f, 0.12f, 0.0f }, 2.3f, line - perp * 0.3f );
            return true;
        }
        case MiniE::BUTTERFLY:
        {
            const float   a0 = m_rng.range( 0.0f, 2.0f * Pi );
            const Vector3 from = ball + Vector3{ std::sin( a0 ) * 3.5f, 1.1f, std::cos( a0 ) * 3.5f };
            ActorS       &a = cast( CritterKindE::BUTTERFLY, RoleE::BUTTERFLY, from, a0 + Pi, m_rng.below( 4 ) );
            a.m_c.m_age = 0.01f;
            a.m_c.m_state = WS_FLUTTER;
            a.m_c.m_wait = 99.0f;
            a.m_c.m_home = ball;
            a.m_c.m_radius = 50.0f;
            focus( ball + Vector3{ 0.0f, 0.08f, 0.0f }, 1.1f, line + perp * 0.4f );
            return true;
        }
        default: return false;
        }
    }

    /** @brief The swing came: the event's animal steps back (the squirrel cannot: the swing waited for it). */
    void endEvent()
    {
        for ( ActorS &a : m_actors )
        {
            if ( a.m_role == RoleE::BUTTERFLY && a.m_step < 2 ) a.m_step = 2, a.m_t = 0.0f;
            if ( a.m_role == RoleE::MOLE && a.m_step < 2 ) a.m_step = 2, a.m_t = 0.0f;
            if ( a.m_role == RoleE::DUCK && a.m_step < 2 ) a.m_step = 2, a.m_t = 0.0f;
        }
    }

    /** @brief Runs the kind's own update (its pose and its little life) and counts its clocks. */
    void kindStep( ActorS &a, float dt, WorldS &w )
    {
        kindOps( a.m_c.m_kind ).m_update( a.m_c, dt, w );
        a.m_c.m_age += dt;
        a.m_c.m_t += dt;
    }

    /**
     * @brief Moves an actor on its own ground (this layer's, not the kind's: the tee box and the green are fine
     *        for it), only while its hop is in the air (so the feet do not slide) or at a walk.
     * @return it arrived
     */
    bool travel( ActorS &a, Vector3 goal, float speed, float dt, bool hops )
    {
        const float dx = goal.x - a.m_my.x, dz = goal.z - a.m_my.z, d = std::hypot( dx, dz );
        if ( d < 0.04f ) return true;
        if ( !hops || a.m_c.m_airK >= 0.0f )
        {
            const float step = std::min( d, speed * dt );
            a.m_my.x += dx / d * step, a.m_my.z += dz / d * step;
        }
        a.m_c.m_target = { goal.x, 0.0f, goal.z };
        return false;
    }

    void place( ActorS &a, float lift )
    {
        a.m_c.m_pos.x = a.m_my.x, a.m_c.m_pos.z = a.m_my.z;
        a.m_c.m_pos.y = m_terrain->heightAt( a.m_my.x, a.m_my.z ) + lift;
    }

    void act( ActorS &a, float dt )
    {
        a.m_t += dt;
        WorldS     w = m_w;
        CritterS  &c = a.m_c;
        const bool busy = g_play.m_busy;
        switch ( a.m_role )
        {
        case RoleE::SPARROW:
        {
            if ( c.m_state == SP_GROUND && a.m_t > a.m_flush )
            {
                // up and away from the cup, chirping
                DecorEventS e{ DecorEventE::BALL_LANDED, a.m_a };
                kindOps( c.m_kind ).m_event( c, e, w );
            }
            kindStep( a, dt, w );
            if ( c.m_state == SP_GONE || a.m_t > 6.0f ) a.m_gone = true;
            break;
        }
        case RoleE::FISH:
        {
            const int before = c.m_state;
            kindStep( a, dt, w );
            if ( before == FI_LEAD && c.m_state != FI_LEAD ) splash( c.m_pos );
            if ( before != FI_WAIT && c.m_state == FI_WAIT ) splash( c.m_pos ), a.m_gone = a.m_t > 0.3f;
            if ( a.m_t > 5.0f ) a.m_gone = true;
            break;
        }
        case RoleE::GULL:
        {
            if ( a.m_t > 7.5f ) c.m_home = a.m_a + Vector3{ 30.0f, 8.0f, 30.0f };   // off back to the sea
            kindStep( a, dt, w );
            if ( c.m_state != GL_SAIL ) c.m_state = GL_SAIL;
            if ( a.m_step == 0 ) c.m_aux[1] = m_rng.range( 4.0f, 6.0f ), a.m_step = 1;   // a tight circle over the green
            if ( a.m_flush > 0.0f && a.m_t > a.m_flush )
            {
                w.sound( SoundE::CHIRP, c.m_pos, 1.0f );
                a.m_flush = a.m_t < 4.0f ? a.m_t + m_rng.range( 1.6f, 2.6f ) : -1.0f;
            }
            if ( a.m_t > 12.0f ) a.m_gone = true;
            break;
        }
        case RoleE::MARMOT:
        {
            if ( a.m_step == 0 && a.m_t > 1.5f )
            {
                c.m_state = MM_WHISTLE, c.m_t = 0.0f, a.m_step = 1;
                w.sound( SoundE::CHIRP, c.m_pos, 1.0f );
            }
            if ( a.m_step == 1 && a.m_t > 1.9f ) w.sound( SoundE::CHIRP, c.m_pos, 0.8f ), a.m_step = 2;
            w.m_since = 0.0f;   // stays down once down
            kindStep( a, dt, w );
            if ( c.m_state == MM_WATCH && a.m_step >= 1 ) c.m_state = MM_DOWN, c.m_t = 0.0f;
            if ( ( c.m_state == MM_DOWN && !c.m_visible ) || a.m_t > 8.0f )
            {
                m_static.push_back( { 1, a.m_b, c.m_yaw } );   // its mound stays
                a.m_gone = true;
            }
            break;
        }
        case RoleE::BEE:
        {
            // up out of the heather, drifting off as they rise
            c.m_home = a.m_a + Vector3{ 0.3f * a.m_t, 0.75f * a.m_t, -0.2f * a.m_t };
            c.m_radius = 0.4f;
            kindStep( a, dt, w );
            if ( a.m_t > 5.0f ) a.m_gone = true;
            break;
        }
        case RoleE::SQUIRREL: squirrel( a, dt, w ); break;
        case RoleE::DUCK:
        {
            // 0 waddles in, 1 waits politely, 2 watches the putt, 3 waddles off
            const Vector3 ball = m_ctx.m_ball ? m_ctx.m_ball->m_pos : g_play.m_ball;
            bool          walking = false;
            if ( a.m_step == 0 )
            {
                walking = true;
                if ( travel( a, a.m_b, 0.55f, dt, false ) )
                {
                    a.m_step = 1, a.m_t = 0.0f;
                    w.sound( SoundE::DUCK_QUACK, c.m_pos, 0.5f );
                }
            }
            else if ( a.m_step == 1 )
            {
                if ( busy ) a.m_step = 2, a.m_t = 0.0f;
                if ( g_director.forced() == MiniE::DUCK && a.m_t > 4.5f && g_director.active() == MiniE::DUCK ) g_director.end();   // a close-up: then the putt
            }
            else if ( a.m_step == 2 )
            {
                if ( !busy && a.m_t > 1.2f )
                {
                    a.m_step = 3, a.m_t = 0.0f;
                    const bool holed = std::hypot( ball.x - m_terrain->pin().x, ball.z - m_terrain->pin().z ) < 0.05f || !m_ctx.m_ball ||
                                       m_ctx.m_ball->m_phase == BallPhaseE::HOLED;
                    w.sound( holed ? SoundE::DUCK_QUACK : SoundE::QUACK, c.m_pos, 0.6f );
                }
            }
            else
            {
                walking = true;
                if ( travel( a, a.m_a, 0.6f, dt, false ) || a.m_t > 12.0f ) a.m_gone = true;
            }
            c.m_state = DK_IDLE;
            c.m_wait = 99.0f;
            const float lift = 0.058f * c.m_scale;
            c.m_home.y = m_terrain->heightAt( a.m_my.x, a.m_my.z ) + lift;
            // it watches the ball (and the putt), turning to it as it waits
            w.m_ball = ball + Vector3{ 0.0f, 0.05f, 0.0f };
            w.m_ballFlying = a.m_step >= 1 && a.m_step <= 2;
            kindStep( a, dt, w );
            place( a, lift );
            if ( walking )
            {
                const Vector3 goal = a.m_step == 0 ? a.m_b : a.m_a;
                c.m_yaw = turnYaw( c.m_yaw, std::atan2( goal.x - a.m_my.x, goal.z - a.m_my.z ), 5.0f, dt );
                c.m_phase += dt * 2.2f;
                c.m_gait = approach( c.m_gait, 1.0f, 6.0f, dt );
            }
            else
            {
                c.m_gait = approach( c.m_gait, 0.0f, 6.0f, dt );
                if ( a.m_step == 1 ) c.m_yaw = turnYaw( c.m_yaw, std::atan2( ball.x - a.m_my.x, ball.z - a.m_my.z ), 3.0f, dt );
            }
            // the waddle: a roll from foot to foot; a polite little bow when it has arrived
            c.m_pose[B_BODY].m_rot.z += 0.16f * c.m_gait * std::sin( 2.0f * Pi * c.m_phase );
            c.m_pos.y += 0.008f * c.m_scale * c.m_gait * std::fabs( std::sin( 2.0f * Pi * c.m_phase ) );
            if ( a.m_step == 1 && a.m_t < 1.2f ) c.m_pose[B_HEAD].m_rot.x += 0.5f * std::sin( Pi * a.m_t / 1.2f ), c.m_pose[B_N1].m_rot.x += 0.25f * std::sin( Pi * a.m_t / 1.2f );
            break;
        }
        case RoleE::MOLE:
        {
            // 0 the hill rises and it peeks, 1 a sympathetic shake of the head, 2 down again and the hill sinks
            if ( a.m_step == 0 )
            {
                a.m_propK = std::min( 1.0f, a.m_t / 0.6f );
                if ( a.m_t > 0.5f ) c.m_state = ML_PEEK, c.m_wait = 99.0f;
                if ( a.m_t > 1.0f && a.m_t - dt <= 1.0f ) w.sound( SoundE::SQUEAK, c.m_pos, 0.7f );
                if ( a.m_t > 2.2f ) a.m_step = 1, a.m_t = 0.0f;
            }
            else if ( a.m_step == 1 )
            {
                c.m_state = ML_SAD;
                w.m_sad = 1.0f;
                if ( a.m_t > 1.8f ) a.m_step = 2, a.m_t = 0.0f;
            }
            else
            {
                c.m_state = ML_HIDE;
                c.m_wait = 99.0f;
                if ( a.m_t > 0.6f ) a.m_propK = std::max( 0.0f, 1.0f - ( a.m_t - 0.6f ) / ( busy ? 0.3f : 0.8f ) );
                if ( a.m_propK <= 0.0f && a.m_t > 0.7f ) a.m_gone = true;
            }
            kindStep( a, dt, w );
            break;
        }
        case RoleE::BUTTERFLY:
        {
            // 0 flutters in, 1 sits on the ball opening and closing its wings, 2 flutters off
            const Vector3 ball = g_play.m_ball;
            const Vector3 top = ball + Vector3{ 0.0f, BallRadius + 0.004f, 0.0f };
            if ( a.m_step == 0 )
            {
                c.m_state = WS_FLUTTER;
                c.m_target = Vector3Distance( c.m_pos, top ) > 0.6f ? top + Vector3{ 0.0f, 0.25f, 0.0f } : top;
                if ( Vector3Distance( c.m_pos, top ) < 0.06f ) a.m_step = 1, a.m_t = 0.0f;
                if ( busy || a.m_t > 12.0f ) a.m_step = 2, a.m_t = 0.0f;
            }
            else if ( a.m_step == 1 )
            {
                c.m_state = WS_LANDED;
                c.m_target = top;
                const float stay = g_director.forced() == MiniE::BUTTERFLY ? 4.5f : 9.0f;
                if ( busy || a.m_t > stay ) a.m_step = 2, a.m_t = 0.0f;
            }
            else
            {
                c.m_state = WS_FLUTTER;
                c.m_target = ball + Vector3{ std::sin( c.m_aux[3] ) * 5.0f, 2.5f, std::cos( c.m_aux[3] ) * 5.0f };
                if ( a.m_t > 5.0f ) a.m_gone = true;
            }
            c.m_wait = 99.0f;
            kindStep( a, dt, w );
            if ( a.m_step == 1 ) c.m_pos = Vector3Lerp( c.m_pos, top, std::min( 1.0f, 8.0f * dt ) );
            break;
        }
        default: break;
        }
    }

    /** @brief The ball thief: in, takes the ball, off a little way, sits, thinks better of it, brings it back. */
    void squirrel( ActorS &a, float dt, WorldS &w )
    {
        CritterS          &c = a.m_c;
        SquirrelScriptS   &s = a.m_script;
        const SquirrelStepE was = s.m_step;
        Vector3            goal = a.m_b;
        bool               moving = false;
        float              speed = 2.4f;
        switch ( s.m_step )
        {
        case SquirrelStepE::COME: moving = true; break;
        case SquirrelStepE::RUN: goal = a.m_c2, moving = true, speed = 3.2f; break;
        case SquirrelStepE::BACK: moving = true, speed = s.m_hurry ? 4.0f : 2.0f; break;
        case SquirrelStepE::LEAVE: goal = a.m_a, moving = true, speed = 3.6f; break;
        default: break;
        }
        // the kind does the hopping and the sitting; this layer says where (and moves it, also over the tee box)
        c.m_state = moving ? ( speed > 3.0f ? SQ_DASH : SQ_HOP ) : SQ_SIT;
        c.m_other = -1;
        c.m_tree = -1;
        c.m_wait = 99.0f;
        c.m_carry = 0;
        c.m_target = { goal.x, 0.0f, goal.z };
        // it looks at the golfer while it sits with the ball, then lowers its ears (and when it puts the ball back)
        const Vector3 face = m_ctx.m_golfer + Vector3{ 0.0f, 1.4f, 0.0f };
        w.m_ballFlying = s.m_step == SquirrelStepE::SIT || s.m_step == SquirrelStepE::GRAB || s.m_step == SquirrelStepE::PUT;
        w.m_ball = s.m_step == SquirrelStepE::SIT ? face : g_play.m_ball;
        w.m_sad = ( s.m_step == SquirrelStepE::SIT && s.m_t > 1.0f ) || s.m_step == SquirrelStepE::PUT ? 1.0f : 0.0f;
        kindStep( a, dt, w );
        const bool arrived = moving && travel( a, goal, speed, dt, true );
        place( a, c.m_lift * c.m_scale );
        if ( !moving ) c.m_sit = approach( c.m_sit, 1.0f, 6.0f, dt );
        // it carries the ball where the kind holds its nut: the nut itself stays hidden
        if ( c.m_model && static_cast<int>( c.m_model->m_nodes.size() ) > Q_X1 )
        {
            c.m_pose[Q_X1].m_on = false;
            // sitting: held out in front of its tummy (the nut's place is inside the chest for a ball this small)
            if ( !moving ) c.m_pose[Q_X1].m_pos = { 0.0f, 0.02f - 0.08f * c.m_sit, 0.068f };
        }
        s.update( dt, arrived );
        if ( s.m_step != was )
        {
            if ( s.m_step == SquirrelStepE::GRAB || s.m_step == SquirrelStepE::PUT ) w.sound( SoundE::SQUIRREL_CHITTER, c.m_pos, 0.8f );
            if ( s.m_step == SquirrelStepE::BACK ) a.m_my = { c.m_pos.x, 0.0f, c.m_pos.z };
        }
        g_hidden = g_hidden || s.holding();
        if ( s.m_step == SquirrelStepE::DONE ) a.m_gone = true;
    }
};

const DecorRegistrarS g_joys( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<JoysLayer>( false ); } );

}   // namespace

/**
 * @brief The layer without a GPU (the sim suite): the cast moves, nothing is built or drawn.
 * @return the layer
 */
std::unique_ptr<DecorLayer> makeJoysLayerHeadless()
{
    return std::make_unique<JoysLayer>( true );
}

/**
 * @brief Counts a headless layer's animals of the mini-events and its moment's bits (the sim suite).
 * @param[in] layer  a layer from makeJoysLayerHeadless()
 * @param[in] what   0 every animal and bit, 1 the squirrel, 2 the duck, 3 the mole, 4 the butterfly
 * @return how many
 */
int joysLayerCount( const DecorLayer &layer, int what )
{
    const JoysLayer &l = static_cast<const JoysLayer &>( layer );
    switch ( what )
    {
    case 1: return l.count( RoleE::SQUIRREL );
    case 2: return l.count( RoleE::DUCK );
    case 3: return l.count( RoleE::MOLE );
    case 4: return l.count( RoleE::BUTTERFLY );
    default: return l.busyness();
    }
}

}   // namespace evergreen
