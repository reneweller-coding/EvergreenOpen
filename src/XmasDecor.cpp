/**
 * @file XmasDecor.cpp
 * @brief Christmas on the courses (XmasDecor.h): the plan of a hole and the layer that draws it. Everything that stands
 *        still is merged into three meshes (sculpted, cloth and wire, bulbs); the firs' ornaments are drawn instanced
 *        with the trees' own transforms, so they sway along; all the lights' glow is one batch of soft dots, faint by
 *        day and warm at dusk. About eight draw calls on high, five on low.
 * @author Rene Weller
 */
#include "XmasDecor.h"

#include "Critters.h"
#include "Feasts.h"
#include "GroundSpots.h"
#include "Weather.h"
#include "Wobble.h"
#include "Xmas.h"
#include "XmasProps.h"

#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstring>
#include <future>

namespace evergreen
{

namespace
{

/** @brief The best trees round a point: pick() gives a price in metres (negative: not this one), the lowest win. */
template <class Pick>
void nearestTrees( const Terrain &t, Vector3 from, float reach, int most, const Pick &pick, std::vector<int> &out )
{
    std::vector<std::pair<float, int>> found;
    for ( size_t i = 0; i < t.trees().size(); ++i )
    {
        const TreeS &tr = t.trees()[i];
        const float  d = std::hypot( tr.m_pos.x - from.x, tr.m_pos.z - from.z );
        const float  price = d < reach ? pick( tr, d ) : -1.0f;
        if ( price >= 0.0f ) found.push_back( { price, static_cast<int>( i ) } );
    }
    std::sort( found.begin(), found.end() );
    int n = 0;
    for ( const auto &f : found )
    {
        if ( n >= most ) break;
        if ( std::find( out.begin(), out.end(), f.second ) != out.end() ) continue;
        out.push_back( f.second );
        ++n;
    }
}

}   // namespace

XmasPlanS xmasPlan( const Terrain &t, int level )
{
    XmasPlanS      p;
    const Vector3  tee = t.tee(), pin = t.pin();
    const Vector2  ahead = t.centreAt( 30.0f );
    const Vector2  fwd = Vector2Normalize( { ahead.x - tee.x, ahead.y - tee.z } );
    const unsigned seed = t.hole().m_seed * 2654435761u >> 7;
    level = std::clamp( level, 0, 2 );
    // Nothing within 3.3 m of the straight line to the flag (a dogleg's leaves the fairway early), nor where a lantern
    // stands on an evening or a night round (Night.h).
    const GroundSpots spots( t );
    auto              clear = [&]( float x, float z, float r ) { return spots.clear( x, z, r ); };
    auto              ground = []( const Terrain &on, float x, float z ) { return Vector3{ x, on.heightAt( x, z ), z }; };
    if ( t.hole().m_garden )
    {
        // The minigolf's garden: the lanes lie in the middle, so only its edges (outside the benches).
        const struct
        {
            float m_x, m_z;
            int   m_kind;
        } edges[2] = { { 16.8f, 20.5f, 0 }, { -16.8f, 33.0f, 1 } };
        for ( const auto &s : edges )
        {
            p.m_things.push_back( { XmasThingE::SNOWMAN, ground( t, s.m_x, s.m_z ), s.m_x > 0.0f ? -Pi * 0.5f : Pi * 0.5f, 1.0f, s.m_kind } );
            for ( int k = 0; k < 2; ++k )
                p.m_things.push_back( { XmasThingE::GIFT, ground( t, s.m_x + ( k ? 0.35f : -0.1f ), s.m_z + ( k ? 1.15f : -0.95f ) ), 0.4f + k, 0.42f - 0.1f * k, s.m_kind * 2 + k } );
        }
    }
    else
    {
        // The snowman beside the tee, looking at the player; what is round him changes from hole to hole.
        bool    left = seed % 2 == 0;
        Vector3 at{};
        bool    ok = false;
        for ( int tries = 0; tries < 2 && !ok; ++tries )
        {
            // the signpost stands on the left, 6 m ahead and 1.5 m out: further out there, or it hides him
            for ( float along : { left ? 10.5f : 7.5f, left ? 13.0f : 10.0f, 16.0f, 4.5f } )
                if ( !ok && decorNearTee( t, along, left ? 4.4f : 2.2f, left, at ) && clear( at.x, at.z, 0.7f ) ) ok = true;
            if ( !ok ) left = !left;
        }
        if ( ok )
        {
            const float   yaw = std::atan2( tee.x - at.x, tee.z - at.z );
            const Vector2 face = { std::sin( yaw ), std::cos( yaw ) }, side = { face.y, -face.x };
            const int     scene = static_cast<int>( seed / 2 % 3 );
            p.m_things.push_back( { XmasThingE::SNOWMAN, at, yaw, 1.0f, scene == 1 ? 1 : 0 } );
            auto beside = [&]( XmasThingE what, float s, float f, float r, float turn, float size, int kind )
            {
                const float x = at.x + side.x * s + face.x * f, z = at.z + side.y * s + face.y * f;
                if ( clear( x, z, r ) ) p.m_things.push_back( { what, ground( t, x, z ), yaw + turn, size, kind } );
            };
            const int paper = static_cast<int>( seed / 16 % 5 );
            // the putter stands at his left hand (+side): the presents on the other side
            if ( scene == 1 ) beside( XmasThingE::SLED, -1.35f, 0.15f, 0.6f, 0.55f, 1.0f, paper );
            else beside( XmasThingE::GIFT, -0.95f, 0.1f, 0.25f, 0.3f, 0.46f, paper );
            // the little one: on the putter's side, or beyond the presents where the signpost would hide it
            if ( scene == 2 ) beside( XmasThingE::SNOWMAN, left ? -1.75f : 1.25f, -0.1f, 0.35f, left ? 0.2f : -0.2f, 0.62f, 2 );
            if ( scene != 1 ) beside( XmasThingE::GIFT, -0.72f, 0.6f, 0.2f, -0.4f, 0.3f, paper + 1 );
            if ( scene == 0 ) beside( XmasThingE::GIFT, -1.4f, 0.45f, 0.2f, 0.9f, 0.34f, paper + 3 );
        }
        // Pennants and lights between two posts on the other side, along the tee.
        Vector3 a{};
        if ( decorNearTee( t, 2.5f, 2.7f, !left, a ) )
            for ( float len : { 7.0f, 5.5f } )
            {
                const Vector2 b = { a.x + fwd.x * len, a.z + fwd.y * len };
                if ( !clear( a.x, a.z, 0.15f ) || !clear( b.x, b.y, 0.15f ) ) continue;
                const Vector3 e = ground( t, b.x, b.y );
                if ( std::fabs( e.y - a.y ) > 1.6f ) continue;
                p.m_things.push_back( { XmasThingE::POLE, a, 0.0f, XmasPoleHeight, 0 } );
                p.m_things.push_back( { XmasThingE::POLE, e, 0.0f, XmasPoleHeight, 1 } );
                break;
            }
    }
    for ( const DecorSpotS &s : t.hole().m_decor )
        if ( s.m_kind == "bridge" ) p.m_bridges.push_back( bridgeAt( t, s ) );
    // The firs: the nearest ones in front of the tee and round the green; where none grows, lights round trunks.
    const int nTee[3] = { 1, 3, 5 }, nGreen[3] = { 1, 2, 4 }, nTrunk[3] = { 1, 2, 3 };
    // From the tee: in the player's view and at the wood's edge (else other trees hide them); round the green: near it.
    auto price = [&]( const TreeS &tr, float d, bool green )
    {
        const float edge = std::max( 0.0f, t.fairwayEdgeAt( tr.m_pos.x, tr.m_pos.z ) );
        if ( green ) return d + 0.5f * edge;
        const float ahead2 = ( ( tr.m_pos.x - tee.x ) * fwd.x + ( tr.m_pos.z - tee.z ) * fwd.y ) / std::max( d, 1.0f );
        return ahead2 < 0.2f ? -1.0f : d + 1.5f * edge + ( ahead2 < 0.78f ? 60.0f : 0.0f );
    };
    for ( const bool green : { false, true } )
    {
        const Vector3 from = green ? pin : tee;
        const size_t  before = p.m_firs.size();
        nearestTrees( t, from, green ? 46.0f : 100.0f, green ? nGreen[level] : nTee[level],
                      [&]( const TreeS &tr, float d ) { return tr.m_form == TreeFormE::CONIFER ? price( tr, d, green ) : -1.0f; }, p.m_firs );
        if ( p.m_firs.size() == before )
            nearestTrees( t, from, green ? 40.0f : 60.0f, nTrunk[level],
                          [&]( const TreeS &tr, float d )
                          {
                              const bool stem = ( tr.m_form == TreeFormE::BROAD || tr.m_form == TreeFormE::BIRCH || tr.m_form == TreeFormE::PINE ) && tr.m_crownLo > 1.6f && tr.m_trunkTop > 1.6f;
                              return stem ? price( tr, d, green ) : -1.0f;
                          },
                          p.m_trunks );
    }
    return p;
}

void xmasObstacles( const XmasPlanS &p, std::vector<ObstacleS> &out )
{
    for ( size_t i = 0; i < p.m_things.size(); ++i )
    {
        const XmasPlaceS &s = p.m_things[i];
        ObstacleS         o;
        o.m_at = s.m_at, o.m_yaw = s.m_yaw, o.m_thing = static_cast<int>( i );
        // The middle of what stands together with it: a ball on top rolls off to the outside.
        int n = 0;
        for ( const XmasPlaceS &q : p.m_things )
            if ( ( q.m_what == XmasThingE::POLE ) == ( s.m_what == XmasThingE::POLE ) && std::hypot( q.m_at.x - s.m_at.x, q.m_at.z - s.m_at.z ) < 2.6f )
                o.m_group = o.m_group + Vector2{ q.m_at.x, q.m_at.z }, ++n;
        o.m_group = o.m_group * ( 1.0f / static_cast<float>( std::max( n, 1 ) ) );
        switch ( s.m_what )
        {
        case XmasThingE::SNOWMAN:
        {
            // the lower ball, the middle one, head and cap: three capsules, as xmasSnowman() sculpts them
            const float k = s.m_size;
            const float r[3] = { 0.44f, 0.31f, 0.235f }, top[3] = { 0.36f, 0.94f, 1.5f };
            o.m_kind = ObstacleKindE::SNOW;
            for ( int b = 0; b < 3; ++b )
            {
                o.m_round = r[b] * k, o.m_top = top[b] * k;
                out.push_back( o );
            }
            break;
        }
        case XmasThingE::GIFT:
        {
            const float w = s.m_size * 0.5f, h = w * ( 0.72f + 0.16f * static_cast<float>( ( s.m_kind / 2 ) % 3 ) );   // xmasGift()
            o.m_kind = ObstacleKindE::PARCEL;
            o.m_round = 0.04f;
            o.m_halfX = w * 1.05f - o.m_round, o.m_halfZ = w * 0.9f - o.m_round, o.m_top = 2.0f * h - 0.02f - o.m_round;
            out.push_back( o );
            break;
        }
        case XmasThingE::SLED:
            o.m_kind = ObstacleKindE::WOOD;
            o.m_round = 0.06f;
            o.m_halfX = 0.19f, o.m_halfZ = 0.62f, o.m_top = 0.56f;
            out.push_back( o );
            break;
        case XmasThingE::POLE:
            o.m_kind = ObstacleKindE::WOOD;
            o.m_round = 0.045f, o.m_top = s.m_size;
            out.push_back( o );
            break;
        }
    }
}

namespace
{

/** @brief The layer. */
class XmasLayer : public DecorLayer
{
public:
    void loadHole( const Terrain &t ) override
    {
        unloadHole();
        m_terrain = &t;
    }

    void unloadHole() override
    {
        if ( m_job.valid() ) m_job.get();   // it reads the terrain, which is built anew after this
        for ( Mesh *m : { &m_soft, &m_thin, &m_bulbs, &m_balls[0], &m_balls[1], &m_lights[0], &m_lights[1] } )
        {
            if ( m->vertexCount > 0 ) UnloadMesh( *m );
            *m = Mesh{};
        }
        for ( SnowmanS &s : m_snowmen )
            for ( Mesh *m : { &s.m_soft, &s.m_thin } )
                if ( m->vertexCount > 0 ) UnloadMesh( *m );
        m_snowmen.clear();
        m_flakes.clear();
        m_glow.clear();
        for ( auto &f : m_firs ) f.clear();
        m_built = false;
        m_plan = XmasPlanS{};
        m_terrain = nullptr;
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        m_time = ctx.m_time;
        for ( SnowmanS &s : m_snowmen ) s.m_wobble.update( dt );
        for ( FlakeS &f : m_flakes )
        {
            f.m_age += dt;
            f.m_vel.y -= 3.2f * dt;
            f.m_vel = f.m_vel * std::exp( -1.6f * dt );
            f.m_at = f.m_at + f.m_vel * dt;
        }
        std::erase_if( m_flakes, []( const FlakeS &f ) { return f.m_age > 1.1f; } );
        if ( m_built || !m_terrain || !xmasCourse() ) return;
        if ( !m_job.valid() )
        {
            // The sculpting takes a few tenths of a second: on a worker, so the hole's start does not stall.
            m_theme = ctx.m_theme;
            const int level = std::strncmp( renderProfile().m_name, "phone", 5 ) == 0 ? std::min( ctx.m_graphics, 1 ) : ctx.m_graphics;
            m_job = std::async( std::launch::async,
                                [this, t = m_terrain, level, stand = feastGround()]()
                                {
                                    MeshBuilder::deferUploads( true );
                                    build( *t, level, stand );
                                    MeshBuilder::deferUploads( false );
                                } );
        }
        // A hidden run (screenshots) waits for it, so its pictures do not depend on the machine's speed.
        if ( !IsWindowState( FLAG_WINDOW_HIDDEN ) && m_job.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready ) return;
        m_job.get();
        for ( Mesh *m : { &m_soft, &m_thin, &m_bulbs, &m_balls[0], &m_balls[1], &m_lights[0], &m_lights[1] } ) uploadPending( *m );
        for ( SnowmanS &s : m_snowmen ) uploadPending( s.m_soft ), uploadPending( s.m_thin );
        m_built = true;
    }

    void onEvent( const DecorEventS &e ) override
    {
        if ( e.m_kind != DecorEventE::BUMP || !m_built ) return;
        // The ball met a snowman: it rocks, a little snow comes off.
        for ( SnowmanS &s : m_snowmen )
        {
            if ( std::hypot( e.m_pos.x - s.m_at.x, e.m_pos.z - s.m_at.z ) > 0.62f * s.m_size + 0.1f ) continue;
            s.m_wobble.hit( s.m_at, e.m_pos, 2.0f * e.m_strength );
            const int n = 7 + static_cast<int>( 14.0f * clampf( 2.0f * e.m_strength, 0.0f, 1.0f ) );
            for ( int i = 0; i < n; ++i )
            {
                const float a = 6.2832f * hashOf( 3 * i + 1 ), v = 0.4f + 0.9f * hashOf( 3 * i + 2 );
                m_flakes.push_back( { e.m_pos, { std::cos( a ) * v, 0.5f + 1.1f * hashOf( 3 * i + 3 ), std::sin( a ) * v }, 0.0f, 0.022f + 0.03f * hashOf( i + 71 ) } );
            }
        }
    }

    void draw( Renderer &r ) const override
    {
        if ( !m_built ) return;   // the worker is still at it
        if ( r.inShadowPass() )
        {
            r.draw( m_soft, LitModeE::PLAIN );
            r.draw( m_thin, LitModeE::PLAIN );
            for ( const SnowmanS &s : m_snowmen )
            {
                r.draw( s.m_soft, LitModeE::PLAIN, s.m_wobble.at( s.m_at ) );
                r.draw( s.m_thin, LitModeE::PLAIN, s.m_wobble.at( s.m_at ) );
            }
            return;
        }
        if ( m_soft.vertexCount > 0 ) m_toon.add( m_soft, MatrixIdentity(), 2, 0.01f );
        for ( const SnowmanS &s : m_snowmen )
            if ( r.inView( s.m_at + Vector3{ 0.0f, 1.0f, 0.0f }, 1.6f ) ) m_toon.add( s.m_soft, s.m_wobble.at( s.m_at ), 2, 0.01f );
        m_toon.flush( r );
        for ( const SnowmanS &s : m_snowmen )
            if ( r.inView( s.m_at + Vector3{ 0.0f, 1.0f, 0.0f }, 1.6f ) ) r.draw( s.m_thin, LitModeE::PLAIN, s.m_wobble.at( s.m_at ) );
        r.draw( m_thin, LitModeE::PLAIN );
        r.draw( m_bulbs, LitModeE::UNLIT );
        const Vector3 eye = r.cameraPosition();
        for ( int v = 0; v < 2; ++v )
        {
            m_shown.clear();
            for ( const FirS &f : m_firs[v] )
                if ( Vector3Distance( f.m_mid, eye ) < 150.0f && r.inView( f.m_mid, f.m_reach ) ) m_shown.push_back( f.m_at );
            if ( m_shown.empty() ) continue;
            r.drawInstanced( m_balls[v], LitModeE::PLAIN, m_shown.data(), static_cast<int>( m_shown.size() ) );
            r.drawInstanced( m_lights[v], LitModeE::UNLIT, m_shown.data(), static_cast<int>( m_shown.size() ) );
        }
        if ( r.inReflection() ) return;
        // The glow: each light breathes at its own pace, faint on a bright day, warm and wide at dusk.
        const float dusk = clampf( weatherNow().m_dusk, 0.0f, 1.0f );
        m_pts.clear(), m_cols.clear(), m_rads.clear();
        for ( const FlakeS &f : m_flakes )
        {
            m_pts.push_back( f.m_at );
            m_cols.push_back( { 250, 252, 255, static_cast<unsigned char>( 230.0f * clampf( ( 1.1f - f.m_age ) / 0.6f, 0.0f, 1.0f ) ) } );
            m_rads.push_back( f.m_size );
        }
        for ( const GlowS &g : m_glow )
        {
            const float d = Vector3Distance( g.m_at, eye );
            if ( d > 130.0f || d < 1.2f ) continue;
            const float tw = 0.5f + 0.5f * std::sin( m_time * g.m_pace + g.m_phase );
            const float a = ( 0.3f + 0.7f * tw * tw ) * lerpf( 78.0f, 150.0f, dusk ) * clampf( ( 130.0f - d ) / 40.0f, 0.0f, 1.0f );
            m_pts.push_back( g.m_at );
            m_cols.push_back( { 255, 214, 132, static_cast<unsigned char>( a ) } );
            m_rads.push_back( g.m_size * lerpf( 1.0f, g.m_size > 0.2f ? 2.1f : 1.35f, dusk ) * ( 0.85f + 0.25f * tw ) * ( 1.0f + d * 0.006f ) );
        }
        if ( !m_pts.empty() ) r.drawSoftDots( m_pts.data(), m_cols.data(), m_rads.data(), static_cast<int>( m_pts.size() ) );
    }

    bool cameraShot( Vector3 &pos, Vector3 &target ) const override
    {
        // --critter-closeup xmas:snowman|gift|sled|line|bridge|fir|trunk
        float              ang = 0.0f;
        const std::string &k = critterCloseupKind( &ang );
        if ( k.rfind( "xmas:", 0 ) != 0 || !m_terrain || !m_built ) return false;
        const std::string what = k.substr( 5 );
        float             d = 3.4f;
        bool              found = false;
        Vector3           front = { 0, 0, 1 };
        for ( const XmasPlaceS &s : m_plan.m_things )
        {
            const bool mine = ( what == "snowman" && s.m_what == XmasThingE::SNOWMAN ) || ( what == "gift" && s.m_what == XmasThingE::GIFT ) ||
                              ( what == "sled" && s.m_what == XmasThingE::SLED ) || ( what == "line" && s.m_what == XmasThingE::POLE );
            if ( !mine || found ) continue;
            found = true;
            target = s.m_at + Vector3{ 0.0f, what == "snowman" ? 0.95f : what == "line" ? 1.6f : 0.3f, 0.0f };
            front = { std::sin( s.m_yaw ), 0.0f, std::cos( s.m_yaw ) };
            d = what == "snowman" ? 3.6f : what == "line" ? 7.0f : 2.2f;
        }
        if ( what == "bridge" && !m_plan.m_bridges.empty() )
        {
            const BridgeS &b = m_plan.m_bridges.front();
            target = { b.m_centre.x, b.deck( 0.0f ) + 0.5f, b.m_centre.y }, d = b.m_len * 0.8f + 2.0f, found = true;
            front = { b.m_dir.y, 0.0f, -b.m_dir.x };
        }
        const std::vector<int> &trees = what == "trunk" ? m_plan.m_trunks : m_plan.m_firs;
        if ( ( what == "fir" || what == "trunk" ) && !trees.empty() )
        {
            const TreeS &tr = m_terrain->trees()[static_cast<size_t>( trees.front() )];
            target = tr.m_pos + Vector3{ 0.0f, what == "fir" ? tr.m_height * 0.5f : 1.4f, 0.0f }, d = what == "fir" ? tr.m_height * 1.3f : 4.0f, found = true;
            front = Vector3Normalize( { m_terrain->tee().x - tr.m_pos.x, 0.0f, m_terrain->tee().z - tr.m_pos.z } );
        }
        if ( !found ) return false;
        const float a = ( ang - 180.0f ) * DegToRad, c = std::cos( a ), sn = std::sin( a );   // 180: from the front
        const Vector3 v = { front.x * c + front.z * sn, 0.0f, -front.x * sn + front.z * c };
        pos = target + v * d + Vector3{ 0.0f, d * 0.16f, 0.0f };
        pos.y = std::max( pos.y, m_terrain->heightAt( pos.x, pos.z ) + 0.5f );
        return true;
    }

    ~XmasLayer() override { unloadHole(); }

private:
    /** @brief A light's glow. */
    struct GlowS
    {
        Vector3 m_at;
        float   m_size, m_pace, m_phase;
    };

    /** @brief A decorated fir. */
    struct FirS
    {
        Matrix  m_at;      ///< the tree's own transform (Scenery::build())
        Vector3 m_mid;     ///< its middle
        float   m_reach;   ///< ... and a ball round it
    };

    /** @brief A snowman: its own meshes round its foot, so it can rock when the ball meets it. */
    struct SnowmanS
    {
        Vector3 m_at{};
        float   m_size = 1.0f;
        Mesh    m_soft{}, m_thin{};
        WobbleS m_wobble;
    };

    /** @brief A bit of snow knocked off. */
    struct FlakeS
    {
        Vector3 m_at, m_vel;
        float   m_age, m_size;
    };

    void glowAt( Vector3 p, float size )
    {
        const float h = hashOf( static_cast<int>( m_glow.size() ) );
        m_glow.push_back( { p, size, 0.7f + 1.1f * h, 40.0f * h } );
    }

    /** @return the radius of the trunk as Scenery draws it, y metres up (thicker than the one the ball meets) */
    float barkRadius( const TreeS &tr, float y ) const
    {
        const float k = y / std::max( tr.m_height, 1.0f );
        const bool  orchard = m_theme == ThemeE::ORCHARD || ( m_theme == ThemeE::VINEYARD && tr.m_variant % 3 == 2 );
        if ( tr.m_form == TreeFormE::PINE ) return 0.027f * tr.m_scale.x;
        if ( tr.m_form == TreeFormE::BIRCH ) return ( 0.031f - 0.0273f * k ) * tr.m_scale.x;
        return ( orchard ? lerpf( 0.045f, 0.03f, clampf( k / 0.36f, 0.0f, 1.0f ) ) : lerpf( 0.04f, 0.022f, clampf( k / 0.55f, 0.0f, 1.0f ) ) ) * tr.m_scale.x;
    }

    static float hashOf( int i ) { return static_cast<float>( ( static_cast<unsigned>( i ) * 2654435761u ) >> 12 & 1023u ) / 1023.0f; }

    /**
     * @brief Plans and makes everything (on a worker; nothing else touches the members until m_job is done).
     * @param[in] t      the hole
     * @param[in] level  how much (xmasPlan())
     * @param[in] stand  the things on the ground too (not in the daily round, feastGround())
     */
    void build( const Terrain &t, int level, bool stand )
    {
        m_plan = xmasPlan( t, level );
        if ( !stand && !t.hole().m_garden ) m_plan.m_things.clear();
        MeshBuilder          soft, thin, bulbs;
        std::vector<Vector3> glow;
        const XmasPlaceS    *pole = nullptr;
        for ( const XmasPlaceS &s : m_plan.m_things )
            switch ( s.m_what )
            {
            case XmasThingE::SNOWMAN:
            {
                MeshBuilder own, ownThin;
                xmasSnowman( own, ownThin, {}, s.m_yaw, s.m_size, s.m_kind );
                SnowmanS man;
                man.m_at = s.m_at - Vector3{ 0.0f, 0.03f, 0.0f }, man.m_size = s.m_size;
                man.m_soft = own.build(), man.m_thin = ownThin.build();
                m_snowmen.push_back( man );
                break;
            }
            case XmasThingE::GIFT: xmasGift( soft, s.m_at - Vector3{ 0.0f, 0.02f, 0.0f }, s.m_yaw, s.m_size, s.m_kind ); break;
            case XmasThingE::SLED: xmasSled( soft, s.m_at, s.m_yaw ); break;
            case XmasThingE::POLE:
            {
                const Vector3 top = s.m_at + Vector3{ 0.0f, s.m_size, 0.0f };
                thin.tube( s.m_at - Vector3{ 0.0f, 0.2f, 0.0f }, top + Vector3{ 0.0f, 0.06f, 0.0f }, 0.045f, 7, { 142, 98, 62, 255 } );
                blob( thin, top + Vector3{ 0.0f, 0.1f, 0.0f }, { 0.085f, 0.085f, 0.085f }, { 250, 250, 246, 255 }, { 214, 220, 232, 255 }, 10, 7 );   // a golf ball on top
                if ( s.m_kind == 0 ) pole = &s;
                else if ( pole )
                {
                    const Vector3 a = pole->m_at + Vector3{ 0.0f, pole->m_size, 0.0f };
                    xmasPennants( thin, a, top, 0.34f, 0.24f );
                    xmasLights( thin, bulbs, &glow, a - Vector3{ 0.0f, 0.32f, 0.0f }, top - Vector3{ 0.0f, 0.32f, 0.0f }, 0.42f, 0.42f, 0.034f );
                }
                break;
            }
            }
        for ( const BridgeS &b : m_plan.m_bridges )
            for ( float sd : { -1.0f, 1.0f } )
            {
                // swags from post to post along both rails (the posts stand every 1.6 m)
                const float step = 1.6f, half = b.m_len * 0.5f;
                for ( float k = -half + 0.2f; k + 0.4f < half; k += step )
                {
                    const float   k2 = std::min( k + step, half - 0.1f );
                    const Vector3 out = Vector3{ b.m_dir.y, 0.0f, -b.m_dir.x } * ( 0.05f * sd );
                    xmasLights( thin, bulbs, &glow, b.rail( k, sd ) + out, b.rail( k2, sd ) + out, 0.2f, level > 0 ? 0.32f : 0.5f, 0.032f );
                }
            }
        for ( int i : m_plan.m_trunks )
        {
            const TreeS &tr = t.trees()[static_cast<size_t>( i )];
            const float  y0 = 0.4f, y1 = std::min( { 2.7f, tr.m_crownLo, tr.m_trunkTop } );
            xmasTrunkLights( thin, bulbs, &glow, tr.m_pos, barkRadius( tr, y0 ), barkRadius( tr, y1 ), y0, y1 );
        }
        for ( size_t i = 0; i < glow.size(); i += level > 1 ? 1 : level > 0 ? 2 : 4 ) glowAt( glow[i], 0.13f );
        m_soft = soft.empty() ? Mesh{} : soft.build();
        m_thin = thin.empty() ? Mesh{} : thin.build();
        m_bulbs = bulbs.empty() ? Mesh{} : bulbs.build();
        // The firs' ornaments: one pair of meshes for each of Scenery's two prototypes.
        for ( int v = 0; v < 2; ++v )
        {
            std::vector<Vector3> lights;
            bool                 made = false;
            for ( int i : m_plan.m_firs )
            {
                const TreeS &tr = t.trees()[static_cast<size_t>( i )];
                if ( tr.m_variant % 2 != v ) continue;
                if ( !made )
                {
                    MeshBuilder balls, dots;
                    xmasTreeOrnaments( balls, dots, lights, 6 + v );
                    m_balls[v] = balls.build();
                    m_lights[v] = dots.build();
                    made = true;
                }
                FirS f;
                f.m_at = MatrixMultiply( MatrixMultiply( MatrixScale( tr.m_scale.x, tr.m_scale.y, tr.m_scale.x ), MatrixRotateY( tr.m_turn ) ),
                                         MatrixTranslate( tr.m_pos.x, tr.m_pos.y - 0.05f, tr.m_pos.z ) );
                f.m_mid = tr.m_pos + Vector3{ 0.0f, tr.m_height * 0.55f, 0.0f };
                f.m_reach = tr.m_height * 0.6f;
                m_firs[v].push_back( f );
                for ( size_t g = 0; g < lights.size(); g += level > 1 ? 1 : 2 ) glowAt( Vector3Transform( lights[g], f.m_at ), 0.24f );
            }
        }
    }

    const Terrain               *m_terrain = nullptr;
    XmasPlanS                    m_plan;
    ThemeE                       m_theme = ThemeE::PARKLAND;   ///< the landscape (its trees' trunks)
    Mesh                         m_soft{}, m_thin{}, m_bulbs{};
    Mesh                         m_balls[2]{}, m_lights[2]{};   ///< the firs' ornaments, by prototype
    std::vector<SnowmanS>        m_snowmen;
    std::vector<FlakeS>          m_flakes;
    std::vector<FirS>            m_firs[2];
    std::vector<GlowS>           m_glow;
    std::future<void>            m_job;             ///< the worker
    bool                         m_built = false;   ///< made and on the GPU
    float                        m_time = 0.0f;
    mutable ToonList             m_toon;
    mutable std::vector<Matrix>  m_shown;
    mutable std::vector<Vector3> m_pts;
    mutable std::vector<Color>   m_cols;
    mutable std::vector<float>   m_rads;
};

const DecorRegistrarS g_xmasLayer( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<XmasLayer>(); } );

}   // namespace

}   // namespace evergreen
