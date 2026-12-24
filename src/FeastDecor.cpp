/**
 * @file FeastDecor.cpp
 * @brief The feasts on the courses (FeastDecor.h): the plan of a hole and the layer that draws it. What stands still is
 *        merged into two meshes; the pig rocks when a ball meets it, the hare hops, the lanterns and balloons sway. A
 *        hole's feast is some 6 to 14 draw calls; the fireworks are one batch of soft dots (Fireworks.h).
 * @author Rene Weller
 */
#include "FeastDecor.h"

#include "Audio.h"
#include "Critters.h"
#include "FeastProps.h"
#include "Fireworks.h"
#include "GroundSpots.h"
#include "MiniEvents.h"
#include "Rng.h"
#include "Weather.h"
#include "Wobble.h"
#include "Xmas.h"
#include "XmasDecor.h"
#include "XmasProps.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <future>

namespace evergreen
{

namespace
{

constexpr float CrookHeight = 1.75f;   ///< a crook's bow (m)
constexpr float PostHeight = 2.35f;    ///< the lantern line's posts (m)
constexpr float LineSag = 0.3f;        ///< the line hangs through (m)
constexpr int   LineLanterns = 5;      ///< lanterns on the line

/** @brief The places already given away on a hole. */
struct TakenS
{
    std::vector<Vector3> m_at;   ///< x, radius (in y), z

    /** @return nothing stands within r and a hand's breadth */
    bool free( float x, float z, float r ) const
    {
        for ( const Vector3 &q : m_at )
            if ( std::hypot( q.x - x, q.z - z ) < r + q.y + 0.35f ) return false;
        return true;
    }
    void add( Vector3 p, float r ) { m_at.push_back( { p.x, r, p.z } ); }
};

/** @brief Hides the eggs: one or two by the tee, along the fairway in turn left and right, round the green. */
void hideEggs( const Terrain &t, const GroundSpots &spots, TakenS &taken, unsigned seed, std::vector<Vector3> &eggs )
{
    Rng         rng( seed * 13u + 9u );
    const float len = t.centreLine().empty() ? 0.0f : t.centreLine().back().m_along;
    auto        dry = [&]( float x, float z )
    {
        const SurfaceE s = t.surfaceAt( x, z );
        return ( s == SurfaceE::ROUGH || s == SurfaceE::SEMIROUGH || s == SurfaceE::FOREST ||
                 s == SurfaceE::FAIRWAY ) &&
               t.waterLevelAt( x, z ) == Terrain::NoWater && t.normalAt( x, z ).y > 0.9f;
    };
    auto hide = [&]( float x, float z )
    {
        if ( static_cast<int>( eggs.size() ) >= EggsPerHole || !dry( x, z ) || !taken.free( x, z, 0.15f ) ||
             spots.offLine( x, z ) < 3.4f )
            return false;
        for ( const float dx : { -0.5f, 0.5f } )
            if ( !dry( x + dx, z ) || !dry( x, z + dx ) ) return false;
        std::vector<int> near;
        t.treesNear( x, z, 0.8f, near );
        if ( !near.empty() ) return false;
        for ( const Vector3 &e : eggs )
            if ( std::hypot( e.x - x, e.z - z ) < 5.0f ) return false;
        eggs.push_back( spots.ground( x, z ) );
        return true;
    };
    // By the tee: ahead of it, just beside the mown strip, one on either side.
    for ( const bool left : { seed % 2 == 0, seed % 2 != 0 } )
    {
        bool    done = false;
        Vector3 p{};
        for ( const float along : { left == ( seed % 2 == 0 ) ? 6.5f : 15.0f, 8.5f, 11.0f, 18.0f, 21.0f } )
            for ( const float outside : { 1.3f, 2.1f, 3.0f } )
                if ( !done && decorNearTee( t, along + rng.range( -0.8f, 0.8f ), outside, left, p ) )
                    done = hide( p.x, p.z );
    }
    // Along the fairway: in turn just beside it and on its edge, where a shot a little off the middle comes by.
    const float on[4] = { 0.36f, 0.52f, 0.68f, 0.82f };
    for ( int i = 0; i < 4; ++i )
    {
        bool done = false;
        for ( int tries = 0; tries < 8 && !done; ++tries )
        {
            const float along =
                len * clampf( on[i] + ( tries / 2 ) * 0.035f * ( tries % 4 < 2 ? 1.0f : -1.0f ), 0.1f, 0.93f );
            const Vector2 c = t.centreAt( along ), d = t.centreAt( along + 3.0f );
            const Vector2 dir = Vector2Normalize( d - c );
            const float   sd = ( ( i + static_cast<int>( seed ) + tries ) % 2 ) ? 1.0f : -1.0f;
            const bool    inside = i % 2 == 0;   // on the mown grass, some metres off its middle
            const float   from = inside ? rng.range( 4.5f, 6.5f ) : 4.0f;
            for ( float off = from; off < ( inside ? 9.0f : 34.0f ) && !done; off += 0.6f )
            {
                const float x = c.x + dir.y * sd * off, z = c.y - dir.x * sd * off, edge = t.fairwayEdgeAt( x, z );
                if ( inside ? edge > 3.0f : edge < 0.6f || edge > 5.0f ) continue;
                done = hide( x, z );
            }
        }
    }
    // Round the green: beside it, and behind the flag.
    const Vector3 pin = t.pin();
    const Vector2 before = t.centreAt( std::max( 0.0f, len - 14.0f ) ), end = t.centreAt( len );
    const Vector2 in = Vector2Normalize( end - before );
    for ( const float turn : { 1.25f, -2.3f, -1.1f, 2.6f, 1.8f, 3.14f, -1.7f } )
    {
        if ( static_cast<int>( eggs.size() ) >= EggsPerHole ) break;
        const float sd = seed % 2 ? 1.0f : -1.0f, a = std::atan2( in.x, in.y ) + turn * sd;
        for ( float r = 4.0f; r < 26.0f; r += 0.5f )
        {
            const float    x = pin.x + std::sin( a ) * r, z = pin.z + std::cos( a ) * r;
            const SurfaceE s = t.surfaceAt( x, z );
            if ( s == SurfaceE::PUTTING_GREEN || s == SurfaceE::FRINGE || s == SurfaceE::BUNKER ) continue;
            if ( hide( x + std::sin( a ) * 0.7f, z + std::cos( a ) * 0.7f ) ) break;
        }
    }
}

/** @return a point on the lantern line */
Vector3 onLine( Vector3 a, Vector3 b, float u )
{
    Vector3     p = Vector3Lerp( a, b, u );
    const float k = 2.0f * u - 1.0f;
    p.y -= LineSag * ( 1.0f - k * k );
    return p;
}

}   // namespace

float offWay( Vector3 p, Vector3 a, Vector3 b )
{
    const Vector2 d = { b.x - a.x, b.z - a.z }, v = { p.x - a.x, p.z - a.z };
    const float   k = clampf( ( v.x * d.x + v.y * d.y ) / std::max( d.x * d.x + d.y * d.y, 1e-6f ), 0.0f, 1.0f );
    return std::hypot( v.x - d.x * k, v.y - d.y * k );
}

FeastPlanS feastPlan( const Terrain &t, const FeastStateS &on )
{
    FeastPlanS p;
    const bool pig = on.m_on[static_cast<int>( FeastE::NEW_YEAR )],
               easter = on.m_on[static_cast<int>( FeastE::EASTER )];
    const bool lantern = on.m_on[static_cast<int>( FeastE::LANTERN )],
               birthday = on.m_on[static_cast<int>( FeastE::BIRTHDAY )];
    if ( !pig && !easter && !lantern && !birthday ) return p;
    const Vector3     tee = t.tee(), pin = t.pin();
    const unsigned    seed = t.hole().m_seed * 2654435761u >> 9;
    const GroundSpots spots( t );
    if ( t.hole().m_garden )
    {
        // The minigolf's garden: along its edges, outside the lanes and benches (Christmas has its own corners there).
        const float in = Pi * 0.5f;
        if ( pig ) p.m_things.push_back( { FeastThingE::PIG, spots.ground( 16.9f, 24.0f ), -in, 1.0f, 0 } );
        if ( easter )
        {
            p.m_things.push_back( { FeastThingE::HARE, spots.ground( 16.7f, 21.5f ), -in, 1.15f, 0 } );
            p.m_things.push_back( { FeastThingE::BASKET, spots.ground( 16.9f, 20.8f ), 0.4f, 1.0f, 0 } );
        }
        if ( lantern )
            for ( int i = 0; i < 4; ++i )
                p.m_things.push_back( { FeastThingE::CROOK, spots.ground( i % 2 ? -16.9f : 16.9f, 14.0f + 7.0f * i ),
                                        i % 2 ? in : -in, CrookHeight, i } );
        if ( birthday ) p.m_things.push_back( { FeastThingE::BALLOONS, spots.ground( -16.8f, 27.0f ), in, 1.0f, 0 } );
        return p;
    }
    TakenS taken;
    if ( on.m_xmas )
        for ( const XmasPlaceS &s : xmasPlan( t, 0 ).m_things )
            taken.add( s.m_at, s.m_what == XmasThingE::SNOWMAN ? 0.7f * s.m_size
                               : s.m_what == XmasThingE::SLED  ? 0.8f
                                                               : 0.3f );
    if ( Vector3 sign{}; decorNearTee( t, 6.0f, 1.5f, true, sign ) ) taken.add( sign, 0.5f );
    for ( const DecorSpotS &s : t.hole().m_decor ) taken.add( { s.m_pos.x, 0.0f, s.m_pos.y }, 1.6f );
    // A free place beside the tee, looking at the player; tried from the best one on.
    auto byTee =
        [&]( std::initializer_list<float> alongs, std::initializer_list<float> outs, bool left, float r, Vector3 &at )
    {
        for ( int side = 0; side < 2; ++side, left = !left )
            for ( const float along : alongs )
                for ( const float out : outs )
                    if ( decorNearTee( t, along, out, left, at ) && spots.clear( at.x, at.z, r ) &&
                         taken.free( at.x, at.z, r ) && t.normalAt( at.x, at.z ).y > 0.93f )
                    {
                        taken.add( at, r );
                        return true;
                    }
        return false;
    };
    auto    facing = [&]( Vector3 at ) { return std::atan2( tee.x - at.x, tee.z - at.z ); };
    Vector3 at{};
    if ( pig && byTee( { 8.5f, 10.5f, 12.5f, 6.5f, 14.5f, 17.0f }, { 1.6f, 2.3f, 3.2f, 4.4f }, false, 0.45f, at ) )
        p.m_things.push_back( { FeastThingE::PIG, at, facing( at ), 1.0f, 0 } );
    if ( birthday && byTee( { 8.0f, 10.0f, 12.0f, 6.0f, 15.0f }, { 1.8f, 2.6f, 3.6f, 4.8f }, false, 0.45f, at ) )
        p.m_things.push_back( { FeastThingE::BALLOONS, at, facing( at ) + 0.3f, 1.0f, 0 } );
    if ( easter )
    {
        if ( byTee( { 9.0f, 11.0f, 13.0f, 7.0f, 16.0f }, { 1.8f, 2.6f, 3.6f, 4.8f }, seed % 2 == 0, 0.4f, at ) )
        {
            const float yaw = facing( at );
            p.m_things.push_back( { FeastThingE::HARE, at, yaw, 1.2f, 0 } );
            for ( const float sd : { 1.0f, -1.0f } )
            {
                const float x = at.x + std::cos( yaw ) * 0.62f * sd, z = at.z - std::sin( yaw ) * 0.62f * sd;
                if ( !spots.clear( x, z, 0.2f ) ) continue;
                p.m_things.push_back( { FeastThingE::BASKET, spots.ground( x, z ), yaw + 0.5f, 1.05f, 0 } );
                taken.add( spots.ground( x, z ), 0.25f );
                break;
            }
        }
        hideEggs( t, spots, taken, seed, p.m_eggs );
    }
    if ( lantern )
    {
        // The line of lanterns along the tee, between two posts.
        const Vector2 ahead = t.centreAt( 30.0f ), fwd = Vector2Normalize( { ahead.x - tee.x, ahead.y - tee.z } );
        bool          done = false;
        for ( const bool left : { false, true } )
            for ( const float along : { 3.0f, 5.0f } )
                for ( const float len : { 6.5f, 5.2f } )
                {
                    if ( done || !decorNearTee( t, along, left ? 3.6f : 2.5f, left, at ) ) continue;
                    const Vector2 b = { at.x + fwd.x * len, at.z + fwd.y * len };
                    const Vector3 e = spots.ground( b.x, b.y );
                    if ( !spots.clear( at.x, at.z, 0.2f ) || !spots.clear( b.x, b.y, 0.2f ) ||
                         !taken.free( at.x, at.z, 0.2f ) || !taken.free( b.x, b.y, 0.2f ) ||
                         std::fabs( e.y - at.y ) > 1.4f )
                        continue;
                    const float yaw = std::atan2( fwd.x, fwd.y );
                    p.m_things.push_back( { FeastThingE::POST, at, yaw, PostHeight, 0 } );
                    p.m_things.push_back( { FeastThingE::POST, e, yaw, PostHeight, 1 } );
                    taken.add( at, 0.3f ), taken.add( e, 0.3f );
                    done = true;
                }
        // Single ones on crooks: ahead of the tee, along the fairway in turn left and right, round the green.
        int  kind = static_cast<int>( seed % PaperLanterns );
        auto crook = [&]( float x, float z, Vector2 to )
        {
            if ( !spots.clear( x, z, 0.35f ) || !taken.free( x, z, 0.35f ) ) return false;
            p.m_things.push_back(
                { FeastThingE::CROOK, spots.ground( x, z ), std::atan2( to.x - x, to.y - z ), CrookHeight, kind++ } );
            taken.add( { x, 0.0f, z }, 0.35f );
            return true;
        };
        const float len = t.centreLine().empty() ? 0.0f : t.centreLine().back().m_along;
        const float on2[6] = { 14.0f, 26.0f, len * 0.35f, len * 0.52f, len * 0.68f, len * 0.83f };
        for ( int i = 0; i < 6; ++i )
        {
            if ( on2[i] > len - 18.0f ) continue;
            const Vector2 c = t.centreAt( on2[i] ), dir = Vector2Normalize( t.centreAt( on2[i] + 3.0f ) - c );
            const float   sd = ( i + static_cast<int>( seed ) ) % 2 ? 1.0f : -1.0f;
            for ( float off = 4.0f; off < 34.0f; off += 0.5f )
                if ( crook( c.x + dir.y * sd * off, c.y - dir.x * sd * off, c ) ) break;
        }
        for ( const float a : { 0.7f, 2.4f, 4.1f, 5.5f } )
            for ( float r = 5.0f; r < 26.0f; r += 0.5f )
            {
                const float    b = a + static_cast<float>( seed % 7u ) * 0.13f, x = pin.x + std::sin( b ) * r,
                               z = pin.z + std::cos( b ) * r;
                const SurfaceE s = t.surfaceAt( x, z );
                if ( s == SurfaceE::PUTTING_GREEN || s == SurfaceE::FRINGE || s == SurfaceE::BUNKER ) continue;
                if ( crook( x + std::sin( b ) * 1.2f, z + std::cos( b ) * 1.2f, { pin.x, pin.z } ) ) break;
            }
    }
    return p;
}

void feastObstacles( const FeastPlanS &p, std::vector<ObstacleS> &out )
{
    for ( size_t i = 0; i < p.m_things.size(); ++i )
    {
        const FeastPlaceS &s = p.m_things[i];
        ObstacleS          o;
        o.m_at = s.m_at, o.m_yaw = s.m_yaw, o.m_group = { s.m_at.x, s.m_at.z };
        o.m_thing = 100 + static_cast<int>( i );   // apart from Christmas's
        switch ( s.m_what )
        {
        case FeastThingE::PIG:
            o.m_kind = ObstacleKindE::PARCEL;
            o.m_round = 0.27f * s.m_size, o.m_top = 0.28f * s.m_size;
            out.push_back( o );
            o.m_round = 0.2f * s.m_size, o.m_top = 0.7f * s.m_size;   // the head and the hat
            out.push_back( o );
            break;
        case FeastThingE::BASKET:
            o.m_kind = ObstacleKindE::PARCEL;
            o.m_round = 0.18f * s.m_size, o.m_top = 0.1f * s.m_size;
            out.push_back( o );
            break;
        case FeastThingE::BALLOONS:
            o.m_kind = ObstacleKindE::PARCEL;   // the present that holds them (xmasGift(), 0.42 m wide)
            o.m_round = 0.04f, o.m_halfX = 0.18f, o.m_halfZ = 0.15f, o.m_top = 0.34f;
            out.push_back( o );
            break;
        case FeastThingE::CROOK:
            o.m_kind = ObstacleKindE::WOOD;
            o.m_round = 0.022f, o.m_top = s.m_size - 0.2f;
            out.push_back( o );
            break;
        case FeastThingE::POST:
            o.m_kind = ObstacleKindE::WOOD;
            o.m_round = 0.045f, o.m_top = s.m_size;
            out.push_back( o );
            break;
        case FeastThingE::HARE: break;   // it gets out of the way
        }
    }
}

std::vector<ObstacleS> feastGroundObstacles( const Terrain &t, SeasonE season )
{
    std::vector<ObstacleS> out;
    if ( !feastGround() || t.hole().m_garden ) return out;
    if ( xmasActive() && season == SeasonE::WINTER ) xmasObstacles( xmasPlan( t, 0 ), out );
    feastObstacles( feastPlan( t, feastsNow() ), out );
    return out;
}

namespace
{

/** @brief The feasts of a hole, drawn. */
class FeastLayer : public DecorLayer
{
public:
    ~FeastLayer() override { unloadHole(); }

    void loadHole( const Terrain &t ) override
    {
        unloadHole();
        m_terrain = &t;
    }

    void unloadHole() override
    {
        if ( m_job.valid() ) m_job.get();
        for ( Mesh *m : meshes() )
        {
            if ( m->vertexCount > 0 ) UnloadMesh( *m );
            *m = Mesh{};
        }
        m_plan = FeastPlanS{};
        m_eggs.clear();
        m_lanterns.clear();
        m_balloons.clear();
        m_sparks.clear();
        m_pig = m_hare = -1;
        m_built = m_haveFeet = m_haveBall = false;
        m_terrain = nullptr;
        m_fireworks.stop();
        m_after = false;
        feastBasket() = BasketS{};
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        m_time = ctx.m_time;
        m_dt = dt;
        updateFireworks( dt, ctx );
        if ( !m_terrain ) return;
        const FeastStateS &on = feastsNow();
        if ( !on.m_on[0] && !on.m_on[1] && !on.m_on[2] && !on.m_on[3] ) return;
        if ( !m_built && !build( ctx ) ) return;
        m_wobble.update( dt );
        updateEggs( dt, ctx );
        updateHare( dt, ctx );
        for ( SparkS &s : m_sparks )
        {
            s.m_age += dt;
            s.m_vel.y -= 2.4f * dt;
            s.m_at = s.m_at + s.m_vel * dt;
        }
        std::erase_if( m_sparks, []( const SparkS &s ) { return s.m_age > 0.9f; } );
    }

    void onEvent( const DecorEventS &e ) override
    {
        if ( e.m_kind != DecorEventE::BUMP || m_pig < 0 ) return;
        const FeastPlaceS &s = m_plan.m_things[static_cast<size_t>( m_pig )];
        if ( std::hypot( e.m_pos.x - s.m_at.x, e.m_pos.z - s.m_at.z ) > 0.45f * s.m_size ) return;
        m_wobble.hit( s.m_at, e.m_pos, 2.0f * e.m_strength );
        for ( int i = 0; i < 10; ++i ) spark( e.m_pos, i, { 150, 226, 120, 255 } );   // a little luck comes off
    }

    void draw( Renderer &r ) const override
    {
        // The sky first: by night the flowers of light stand behind everything (they are far away).
        m_fireworks.draw( r, clampf( weatherNow().m_dusk, 0.0f, 1.0f ) );
        if ( !m_built ) return;
        const bool    shadow = r.inShadowPass();
        const Vector3 eye = r.cameraPosition();
        auto          toon = [&]( const Mesh &m, const Matrix &at, float outline )
        {
            if ( m.vertexCount == 0 ) return;
            if ( shadow )
                r.draw( m, LitModeE::PLAIN, at );
            else
                m_toon.add( m, at, 2, outline );
        };
        toon( m_soft, MatrixIdentity(), 0.007f );
        if ( m_pig >= 0 )
        {
            const Matrix at = m_wobble.at( m_plan.m_things[static_cast<size_t>( m_pig )].m_at );
            toon( m_pigSoft, at, 0.008f );
            r.draw( m_pigThin, LitModeE::PLAIN, at );
        }
        if ( m_hare >= 0 )
        {
            const Matrix at = hareAt();
            toon( m_hareSoft, at, 0.006f );
            r.draw( m_hareThin, LitModeE::PLAIN, at );
            for ( int s = 0; s < 2; ++s ) toon( m_ear[s], earAt( s, at ), 0.005f );
        }
        if ( !shadow ) m_toon.flush( r );
        r.draw( m_thin, LitModeE::PLAIN );
        // the eggs (one that was found hops up, turns and is gone)
        for ( int d = 0; d < EggDesigns; ++d )
        {
            m_shown.clear();
            for ( const EggS &e : m_eggs )
                if ( e.m_design == d && e.m_found < 0.75f && Vector3Distance( e.m_at, eye ) < 120.0f &&
                     r.inView( e.m_at, 1.2f ) )
                    m_shown.push_back( eggAt( e ) );
            if ( !m_shown.empty() )
                r.drawInstanced( m_egg[d], LitModeE::PLAIN, m_shown.data(), static_cast<int>( m_shown.size() ) );
        }
        const float dusk = clampf( weatherNow().m_dusk, 0.0f, 1.0f );
        const bool  lit = dusk > 0.1f;
        for ( int k = 0; k < PaperLanterns; ++k )
        {
            m_shown.clear();
            for ( const LanternS &l : m_lanterns )
                if ( l.m_kind == k && Vector3Distance( l.m_hook, eye ) < 160.0f && r.inView( l.m_hook, 0.8f ) )
                    m_shown.push_back( swayAt( l.m_hook, l.m_yaw, l.m_phase, 0.09f ) );
            if ( !m_shown.empty() )
                r.drawInstanced( lit ? m_lanternLit[k] : m_lantern[k],
                                 lit && !shadow ? LitModeE::UNLIT : LitModeE::PLAIN, m_shown.data(),
                                 static_cast<int>( m_shown.size() ) );
        }
        for ( int c = 0; c < BalloonColours; ++c )
        {
            m_shown.clear();
            for ( const LanternS &b : m_balloons )
                if ( b.m_kind == c && r.inView( b.m_hook, 2.5f ) )
                    m_shown.push_back( MatrixMultiply( b.m_lean, swayAt( b.m_hook, 0.0f, b.m_phase, 0.07f ) ) );
            if ( !m_shown.empty() )
                r.drawInstanced( m_balloon[c], LitModeE::PLAIN, m_shown.data(), static_cast<int>( m_shown.size() ) );
        }
        if ( shadow || r.inReflection() ) return;
        m_pts.clear(), m_cols.clear(), m_rads.clear();
        auto dot = [&]( Vector3 p, float rad, Color c, float a )
        {
            m_pts.push_back( p ), m_rads.push_back( rad ),
                m_cols.push_back( { c.r, c.g, c.b, static_cast<unsigned char>( 255.0f * clampf( a, 0.0f, 1.0f ) ) } );
        };
        if ( lit )
            for ( const LanternS &l : m_lanterns )
            {
                const Vector3 p = l.m_hook - Vector3{ 0.0f, LanternDrop, 0.0f };
                const float   d = Vector3Distance( p, eye );
                if ( d > 170.0f || d < 1.0f || !r.inView( p, 1.5f ) ) continue;
                const float breath = 0.9f + 0.1f * std::sin( m_time * 1.3f + l.m_phase );   // a candle's calm
                dot( p, ( 0.42f + 0.3f * dusk ) * ( 1.0f + d * 0.008f ), feastLanternGlow( l.m_kind ),
                     0.34f * dusk * breath );
                dot( l.m_hook - Vector3{ 0.0f, 0.9f, 0.0f }, 0.8f + 0.5f * dusk, feastLanternGlow( l.m_kind ),
                     0.07f * dusk );
            }
        // A hidden egg glints now and then, so a look round finds it.
        for ( const EggS &e : m_eggs )
        {
            const float d = Vector3Distance( e.m_at, eye );
            if ( e.m_found >= 0.0f || d > 90.0f || d < 1.5f ) continue;
            const float u = std::fmod( m_time * 0.4f + e.m_phase, 1.0f ),
                        k = std::sin( Pi * clampf( u / 0.34f, 0.0f, 1.0f ) );
            if ( k > 0.01f )
                star( dot, e.m_at + Vector3{ 0.05f, EggSize * 0.86f, 0.05f }, ( 0.07f + 0.0032f * d ) * k,
                      { 255, 250, 224, 255 }, 0.85f * k, r );
        }
        for ( const SparkS &s : m_sparks )
        {
            const float k = 1.0f - s.m_age / 0.9f;
            dot( s.m_at, 0.035f + 0.03f * k, s.m_color, 0.95f * k );
        }
        if ( !m_pts.empty() )
            r.drawSoftDots( m_pts.data(), m_cols.data(), m_rads.data(), static_cast<int>( m_pts.size() ) );
    }

    bool cameraShot( Vector3 &pos, Vector3 &target ) const override
    {
        // --critter-closeup feast:pig|hare|basket|egg|crook|line|balloons
        float              ang = 0.0f;
        const std::string &k = critterCloseupKind( &ang );
        if ( k.rfind( "feast:", 0 ) != 0 || !m_terrain || !m_built ) return false;
        const std::string what = k.substr( 6 );
        static const struct
        {
            const char *m_name;
            FeastThingE m_what;
            float       m_up, m_far;
        } looks[] = {
            { "pig", FeastThingE::PIG, 0.42f, 2.1f },      { "hare", FeastThingE::HARE, 0.32f, 1.7f },
            { "basket", FeastThingE::BASKET, 0.2f, 1.2f }, { "crook", FeastThingE::CROOK, 1.3f, 2.4f },
            { "line", FeastThingE::POST, 1.75f, 6.0f },    { "balloons", FeastThingE::BALLOONS, 0.95f, 3.4f }
        };
        float d = 1.3f, yaw = 0.0f;
        bool  found = false;
        for ( const auto &l : looks )
            for ( const FeastPlaceS &s : m_plan.m_things )
                if ( !found && what == l.m_name && s.m_what == l.m_what )
                    target = s.m_at + Vector3{ 0.0f,
                                               l.m_up * ( l.m_what == FeastThingE::PIG || l.m_what == FeastThingE::HARE
                                                              ? s.m_size
                                                              : 1.0f ),
                                               0.0f },
                    d = l.m_far, yaw = s.m_yaw, found = true;
        if ( what == "line" && found )   // from the tee's side, at its middle
        {
            const Vector3 f = { std::sin( yaw ), 0.0f, std::cos( yaw ) };
            target = target + f * 3.0f;
            yaw = std::atan2( m_terrain->tee().x - target.x, m_terrain->tee().z - target.z );
        }
        if ( what == "egg" && !m_eggs.empty() )
            target = m_eggs.front().m_at + Vector3{ 0.0f, 0.12f, 0.0f }, found = true, d = 1.0f;
        if ( !found ) return false;
        const float a = yaw + ( ang - 180.0f ) * DegToRad;
        pos = target + Vector3{ std::sin( a ) * d, d * 0.2f, std::cos( a ) * d };
        pos.y = std::max( pos.y, m_terrain->heightAt( pos.x, pos.z ) + 0.25f );
        return true;
    }

private:
    /** @brief A hidden egg. */
    struct EggS
    {
        Vector3 m_at{};
        float   m_yaw = 0.0f, m_phase = 0.0f;
        int     m_design = 0;
        float   m_found = -1.0f;   ///< seconds since it hopped (negative: hidden)
        float   m_wait = -1.0f;    ///< found, its turn comes in so many seconds
    };

    /** @brief Something hanging and swaying: a lantern from its hook, a balloon on its string. */
    struct LanternS
    {
        Vector3 m_hook{};
        float   m_yaw = 0.0f, m_phase = 0.0f;
        int     m_kind = 0;
        Matrix  m_lean = MatrixIdentity();   ///< a balloon's own way to lean
    };

    /** @brief A spark of an egg that was found. */
    struct SparkS
    {
        Vector3 m_at{}, m_vel{};
        float   m_age = 0.0f;
        Color   m_color = WHITE;
    };

    /** @return every mesh of the layer */
    std::vector<Mesh *> meshes()
    {
        std::vector<Mesh *> v = { &m_soft,     &m_thin,     &m_pigSoft, &m_pigThin,
                                  &m_hareSoft, &m_hareThin, &m_ear[0],  &m_ear[1] };
        for ( Mesh &m : m_egg ) v.push_back( &m );
        for ( Mesh &m : m_lantern ) v.push_back( &m );
        for ( Mesh &m : m_lanternLit ) v.push_back( &m );
        for ( Mesh &m : m_balloon ) v.push_back( &m );
        return v;
    }

    /** @brief Starts or ends the making on a worker. @return it is there */
    bool build( const DecorContextS &ctx )
    {
        (void)ctx;
        if ( !m_job.valid() )
            m_job = std::async( std::launch::async,
                                [this, t = m_terrain, on = feastsNow(), stand = feastGround()]()
                                {
                                    MeshBuilder::deferUploads( true );
                                    make( *t, on, stand );
                                    MeshBuilder::deferUploads( false );
                                } );
        if ( !IsWindowState( FLAG_WINDOW_HIDDEN ) &&
             m_job.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready )
            return false;
        m_job.get();
        for ( Mesh *m : meshes() ) uploadPending( *m );
        feastBasket().m_hidden = static_cast<int>( m_eggs.size() );
        m_built = true;
        return true;
    }

    /** @brief Plans and makes everything (on a worker; nothing else touches the members until m_job is done). */
    void make( const Terrain &t, const FeastStateS &on, bool stand )
    {
        m_plan = feastPlan( t, on );
        // The daily round: nothing stands on the ground (every device plays the same hole); the eggs, which stop no ball, stay.
        if ( !stand && !t.hole().m_garden )
            std::erase_if( m_plan.m_things, []( const FeastPlaceS &s ) { return s.m_what != FeastThingE::HARE; } );
        MeshBuilder        soft, thin;
        const FeastPlaceS *post = nullptr;
        const unsigned     seed = t.hole().m_seed;
        for ( size_t i = 0; i < m_plan.m_things.size(); ++i )
        {
            const FeastPlaceS &s = m_plan.m_things[i];
            switch ( s.m_what )
            {
            case FeastThingE::PIG:
            {
                MeshBuilder a, b;
                feastPig( a, b, {}, s.m_yaw, s.m_size );
                m_pigSoft = a.build(), m_pigThin = b.build();
                m_pig = static_cast<int>( i );
                feastClover( thin, s.m_at, 0.75f, seed );
                break;
            }
            case FeastThingE::HARE:
            {
                MeshBuilder a, b, e0, e1;
                feastHare( a, b, s.m_size );
                feastHareEar( e0, s.m_size, -1.0f ), feastHareEar( e1, s.m_size, 1.0f );
                m_hareSoft = a.build(), m_hareThin = b.build(), m_ear[0] = e0.build(), m_ear[1] = e1.build();
                m_hare = static_cast<int>( i );
                m_hareYaw = s.m_yaw;
                break;
            }
            case FeastThingE::BASKET: feastBasketProp( soft, thin, s.m_at, s.m_yaw, s.m_size ); break;
            case FeastThingE::CROOK:
                feastCrook( thin, s.m_at, s.m_yaw, s.m_size );
                m_lanterns.push_back( { feastCrookHook( s.m_at, s.m_yaw, s.m_size ), s.m_yaw,
                                        1.7f * static_cast<float>( i ), s.m_kind % PaperLanterns, MatrixIdentity() } );
                break;
            case FeastThingE::POST:
            {
                const Vector3 top = s.m_at + Vector3{ 0.0f, s.m_size, 0.0f };
                thin.tube( s.m_at - Vector3{ 0.0f, 0.2f, 0.0f }, top + Vector3{ 0.0f, 0.06f, 0.0f }, 0.045f, 7,
                           { 142, 98, 62, 255 } );
                blob( thin, top + Vector3{ 0.0f, 0.1f, 0.0f }, { 0.085f, 0.085f, 0.085f }, { 250, 250, 246, 255 },
                      { 214, 220, 232, 255 }, 10, 7 );
                if ( s.m_kind == 0 )
                    post = &s;
                else if ( post )
                {
                    const Vector3 a = post->m_at + Vector3{ 0.0f, post->m_size, 0.0f };
                    Vector3       last = a;
                    for ( int k = 1; k <= 18; ++k )
                    {
                        const Vector3 q = onLine( a, top, static_cast<float>( k ) / 18.0f );
                        thin.tube( last, q, 0.008f, 4, { 70, 62, 56, 255 } );
                        last = q;
                    }
                    const float across =
                        s.m_yaw + ( Vector3DotProduct( { std::cos( s.m_yaw ), 0.0f, -std::sin( s.m_yaw ) },
                                                       m_terrain->tee() - s.m_at ) > 0.0f
                                        ? 0.5f
                                        : -0.5f ) *
                                      Pi;
                    for ( int k = 0; k < LineLanterns; ++k )
                        m_lanterns.push_back( { onLine( a, top, ( k + 0.7f ) / ( LineLanterns + 0.4f ) ), across,
                                                0.9f * k, ( k + static_cast<int>( seed ) ) % PaperLanterns,
                                                MatrixIdentity() } );
                }
                break;
            }
            case FeastThingE::BALLOONS:
                xmasGift( soft, s.m_at - Vector3{ 0.0f, 0.02f, 0.0f }, s.m_yaw, 0.42f, 3 );
                for ( int k = 0; k < 6; ++k )
                {
                    const float a = 6.2832f * k / 5.0f + 0.4f, lean = k == 5 ? 0.02f : 0.17f + 0.04f * ( k % 2 );
                    LanternS    b;
                    b.m_hook = s.m_at + Vector3{ 0.0f, 0.38f, 0.0f };
                    b.m_kind = k % BalloonColours, b.m_phase = 1.3f * k;
                    b.m_lean = MatrixMultiply( MatrixScale( 1.0f, k == 5 ? 1.0f : 0.8f + 0.06f * ( k % 3 ), 1.0f ),
                                               MatrixRotate( { std::cos( a ), 0.0f, -std::sin( a ) }, lean ) );
                    m_balloons.push_back( b );
                }
                break;
            }
        }
        for ( size_t i = 0; i < m_plan.m_eggs.size(); ++i )
        {
            EggS e;
            e.m_at = m_plan.m_eggs[i], e.m_yaw = 1.9f * i, e.m_phase = 0.37f * i;
            e.m_design = static_cast<int>( ( i + seed ) % EggDesigns );
            m_eggs.push_back( e );
            feastNest( thin, e.m_at, EggSize, seed + static_cast<unsigned>( i ) );
        }
        m_soft = soft.empty() ? Mesh{} : soft.build();
        m_thin = thin.empty() ? Mesh{} : thin.build();
        auto one = []( Mesh &m, const auto &fill )
        {
            MeshBuilder mb;
            fill( mb );
            m = mb.build();
        };
        for ( int d = 0; d < EggDesigns; ++d )
            if ( std::any_of( m_eggs.begin(), m_eggs.end(), [d]( const EggS &e ) { return e.m_design == d; } ) )
                one( m_egg[d], [d]( MeshBuilder &mb ) { feastEgg( mb, {}, 0.0f, EggSize, d ); } );
        for ( int k = 0; k < PaperLanterns; ++k )
            if ( std::any_of( m_lanterns.begin(), m_lanterns.end(),
                              [k]( const LanternS &l ) { return l.m_kind == k; } ) )
            {
                one( m_lantern[k], [k]( MeshBuilder &mb ) { feastLantern( mb, k, false ); } );
                one( m_lanternLit[k], [k]( MeshBuilder &mb ) { feastLantern( mb, k, true ); } );
            }
        if ( !m_balloons.empty() )
            for ( int c = 0; c < BalloonColours; ++c )
                one( m_balloon[c], [c]( MeshBuilder &mb ) { feastBalloon( mb, c, 1.25f ); } );
    }

    /** @return the matrix of something hanging from (or floating over) a point, swaying in the wind */
    Matrix swayAt( Vector3 at, float yaw, float phase, float amount ) const
    {
        const float a = amount *
                        ( 0.7f * std::sin( m_time * 1.35f + phase ) + 0.3f * std::sin( m_time * 2.7f + phase * 2.3f ) ),
                    b = 0.6f * amount * std::sin( m_time * 1.05f + phase * 1.7f );
        return MatrixMultiply( MatrixMultiply( MatrixRotateY( yaw + 0.12f * std::sin( m_time * 0.6f + phase ) ),
                                               MatrixMultiply( MatrixRotateX( a ), MatrixRotateZ( b ) ) ),
                               MatrixTranslate( at.x, at.y, at.z ) );
    }

    /** @return an egg's matrix: at rest in its nest, or hopping up */
    Matrix eggAt( const EggS &e ) const
    {
        const float t = std::max( e.m_found, 0.0f ), hop = t > 0.0f ? 2.9f * t - 3.6f * t * t : 0.0f;
        const float size = t > 0.5f ? 1.0f - smooth01( ( t - 0.5f ) / 0.25f ) : 1.0f;
        return MatrixMultiply( MatrixMultiply( MatrixScale( size, size, size ), MatrixRotateY( e.m_yaw + 9.0f * t ) ),
                               MatrixTranslate( e.m_at.x, e.m_at.y + 0.02f + hop, e.m_at.z ) );
    }

    void spark( Vector3 at, int i, Color c )
    {
        const float a = 2.39996f * i, v = 0.5f + 0.5f * std::fmod( i * 0.618f, 1.0f );
        m_sparks.push_back(
            { at, { std::sin( a ) * v, 0.9f + 0.8f * std::fmod( i * 0.382f, 1.0f ), std::cos( a ) * v }, 0.0f, c } );
    }

    /** @brief A little four-pointed star of soft dots. */
    template <class Dot>
    static void star( const Dot &dot, Vector3 p, float size, Color c, float a, const Renderer &r )
    {
        const Vector3 to = Vector3Normalize( p - r.cameraPosition() ),
                      right = Vector3Normalize( Vector3CrossProduct( to, { 0, 1, 0 } ) ),
                      up = Vector3CrossProduct( right, to );
        dot( p, size * 0.8f, c, a );
        for ( int k = 0; k < 4; ++k )
        {
            const Vector3 d = k == 0 ? right : k == 1 ? right * -1.0f : k == 2 ? up : up * -1.0f;
            dot( p + d * ( size * 0.75f ), size * 0.42f, c, 0.8f * a );
            dot( p + d * ( size * 1.35f ), size * 0.26f, c, 0.6f * a );
        }
    }

    /** @brief Who comes by an egg finds it: a low ball, the golfer from shot to shot, or a walker close to it. */
    void updateEggs( float dt, const DecorContextS &ctx )
    {
        BasketS &basket = feastBasket();
        basket.m_age += dt;
        const bool playing = joysPlay().m_inRound || basket.m_foot;
        if ( playing ) basket.m_shown += dt;
        if ( m_eggs.empty() ) return;
        const Vector3 feet = ctx.m_golfer, ball = ctx.m_ball ? ctx.m_ball->m_pos : Vector3{};
        const Vector3 feet0 = m_haveFeet ? m_feet : feet, ball0 = m_haveBall ? m_ball : ball;
        const bool    low = ctx.m_ball && ctx.m_ball->m_phase != BallPhaseE::HOLED &&
                            m_terrain->surfaceAt( ball.x, ball.z ) != SurfaceE::OB &&
                            ball.y - m_terrain->heightAt( ball.x, ball.z ) < 1.3f;
        m_haveFeet = m_haveFeet || playing, m_haveBall = ctx.m_ball != nullptr && playing;
        m_feet = feet, m_ball = ball;
        const bool jumped = Vector3Distance( ball, ball0 ) > 4.0f;   // put back or dropped: that is no way it rolled
        float      wait = 0.0f;
        for ( const EggS &e : m_eggs ) wait = std::max( wait, e.m_wait );
        for ( EggS &e : m_eggs )
        {
            if ( e.m_found >= 0.0f )
            {
                e.m_found += dt;
                continue;
            }
            if ( e.m_wait >= 0.0f )
            {
                e.m_wait -= dt;
                if ( e.m_wait >= 0.0f ) continue;
                e.m_found = 0.0f;
                feastEggFound( basket.m_real ? ctx.m_settings : nullptr );
                for ( int i = 0; i < 14; ++i )
                    spark( e.m_at + Vector3{ 0.0f, 0.3f, 0.0f }, i,
                           i % 3 ? Color{ 255, 236, 150, 255 } : Color{ 255, 255, 255, 255 } );
                if ( ctx.m_audio ) ctx.m_audio->play( SoundE::EGG_FOUND );
                m_cheer = 0.0f;
                continue;
            }
            if ( !playing || !basket.m_open ) continue;
            const bool byFeet = offWay( e.m_at, feet0, feet ) < ( basket.m_foot ? EggFoot : EggStand );
            const bool byBall = low && !jumped && offWay( e.m_at, ball0, ball ) < EggBall;
            if ( byFeet || byBall ) e.m_wait = wait + 0.32f, wait = e.m_wait;   // one after the other
        }
    }

    /** @brief The hare: looks round, hops for joy at an egg found, leaps aside when a ball comes. */
    void updateHare( float dt, const DecorContextS &ctx )
    {
        m_cheer += dt;
        if ( m_hare < 0 ) return;
        const FeastPlaceS &s = m_plan.m_things[static_cast<size_t>( m_hare )];
        const Vector3      at = s.m_at + m_dodge;
        if ( ctx.m_ball && ( ctx.m_ball->m_phase == BallPhaseE::FLIGHT || ctx.m_ball->m_phase == BallPhaseE::ROLL ) )
        {
            const Vector3 b = ctx.m_ball->m_pos, v = ctx.m_ball->m_vel;
            const float   speed = std::hypot( v.x, v.z );
            // where the ball will be in the next third of a second
            const Vector3 soon = b + v * 0.35f;
            if ( m_leap > 1.2f && speed > 0.3f && offWay( at, b, soon ) < 0.75f &&
                 std::min( b.y, soon.y ) < at.y + 1.0f )
            {
                // out of its way, to the side it is not coming from
                const Vector2 side = { v.z / speed, -v.x / speed };
                const float   sd = ( at.x - b.x ) * side.x + ( at.z - b.z ) * side.y >= 0.0f ? 1.0f : -1.0f;
                m_from = m_dodge;
                m_to = m_dodge + Vector3{ side.x * sd * 1.3f, 0.0f, side.y * sd * 1.3f };
                m_leap = 0.0f;
            }
        }
        m_leap += dt;
        if ( m_leap > 3.5f && Vector3Length( m_to ) > 0.05f )
            m_from = m_dodge, m_to = {}, m_leap = 0.0f;   // back to its place
        m_dodge = Vector3Lerp( m_from, m_to, smooth01( m_leap / 0.42f ) );
        // it follows the golfer with its nose
        const float want = std::atan2( ctx.m_golfer.x - at.x, ctx.m_golfer.z - at.z );
        const float turn = std::remainder( want - m_hareYaw, 2.0f * Pi );
        if ( std::hypot( ctx.m_golfer.x - at.x, ctx.m_golfer.z - at.z ) < 30.0f && std::fabs( turn ) > 0.35f )
            m_hareTurn = want;
        m_hareYaw += std::remainder( m_hareTurn - m_hareYaw, 2.0f * Pi ) * ( 1.0f - std::exp( -2.5f * dt ) );
    }

    Matrix hareAt() const
    {
        const FeastPlaceS &s = m_plan.m_things[static_cast<size_t>( m_hare )];
        Vector3            p = s.m_at + m_dodge;
        p.y = m_terrain->heightAt( p.x, p.z ) - 0.01f;
        float hop = 0.0f, squash = 1.0f + 0.012f * std::sin( m_time * 3.1f );   // it breathes
        if ( m_leap < 0.42f )
            hop = 0.34f * std::sin( Pi * m_leap / 0.42f );
        else if ( m_cheer < 0.96f )
        {
            const float u = std::fmod( m_cheer, 0.48f ) / 0.48f;
            hop = 0.26f * std::sin( Pi * u );
            squash = 1.0f - 0.1f * std::exp( -18.0f * u ) + 0.05f * std::sin( Pi * u );
        }
        const float wide = 1.0f / std::sqrt( squash );
        return MatrixMultiply( MatrixMultiply( MatrixScale( wide, squash, wide ), MatrixRotateY( m_hareYaw ) ),
                               MatrixTranslate( p.x, p.y + hop, p.z ) );
    }

    Matrix earAt( int s, const Matrix &body ) const
    {
        const float sd = s ? 1.0f : -1.0f, k = m_plan.m_things[static_cast<size_t>( m_hare )].m_size;
        // each ear twitches on its own now and then; in a hop they fly back
        const float   t = std::fmod( m_time * 0.31f + 0.43f * s, 1.0f ),
                      twitch = t < 0.09f ? std::sin( t / 0.09f * 2.0f * Pi ) * 0.22f : 0.0f;
        const float   back = m_cheer < 1.0f   ? -0.35f * std::fabs( std::sin( m_cheer * 6.5f ) )
                             : m_leap < 0.42f ? -0.5f * std::sin( Pi * m_leap / 0.42f )
                                              : 0.0f;
        const Vector3 root = feastHareEarRoot( k, sd );
        return MatrixMultiply(
            MatrixMultiply( MatrixMultiply( MatrixRotateX( back - 0.06f + 0.03f * std::sin( m_time * 1.3f + s ) ),
                                            MatrixRotateZ( -sd * ( 0.06f + twitch ) ) ),
                            MatrixTranslate( root.x, root.y, root.z ) ),
            body );
    }

    /** @brief New Year's fireworks: the finale's show after the last putt, then single quiet ones behind the scorecard. */
    void updateFireworks( float dt, const DecorContextS &ctx )
    {
        const float t = feastFinaleTime();
        if ( t < 0.0f )
        {
            if ( m_fireworks.running() ) m_fireworks.stop();
            m_after = false;
            return;
        }
        if ( t >= FinaleFirst && !m_fireworks.running() )
        {
            const FinaleStageS &st = feastFinaleStage();
            FireworkShowS       show;
            show.m_centre = st.m_centre, show.m_eye = st.m_pos, show.m_ground = st.m_ground;
            show.m_width = 40.0f, show.m_height = 7.0f;
            show.m_length = m_after ? 0.0f : FinaleShow;
            show.m_quiet = m_after;
            show.m_seed = m_terrain ? m_terrain->hole().m_seed % 997u + ( m_after ? 1u : 0u ) : 1u;
            m_fireworks.start( show );
            m_after = true;
        }
        m_fireworks.update( dt, ctx.m_audio );
    }

    const Terrain *m_terrain = nullptr;
    FeastPlanS     m_plan;
    Mesh           m_soft{}, m_thin{};
    Mesh           m_pigSoft{}, m_pigThin{}, m_hareSoft{}, m_hareThin{}, m_ear[2]{};
    Mesh m_egg[EggDesigns]{}, m_lantern[PaperLanterns]{}, m_lanternLit[PaperLanterns]{}, m_balloon[BalloonColours]{};
    std::vector<EggS>            m_eggs;
    std::vector<LanternS>        m_lanterns, m_balloons;
    std::vector<SparkS>          m_sparks;
    WobbleS                      m_wobble;   ///< the pig's
    int                          m_pig = -1, m_hare = -1;
    Vector3                      m_dodge{}, m_from{}, m_to{};   ///< the hare beside its place
    float                        m_leap = 9.0f, m_cheer = 9.0f, m_hareYaw = 0.0f, m_hareTurn = 0.0f;
    Vector3                      m_feet{}, m_ball{};
    bool                         m_haveFeet = false, m_haveBall = false;
    Fireworks                    m_fireworks;
    bool                         m_after = false;   ///< the finale's show was given
    std::future<void>            m_job;
    bool                         m_built = false;
    float                        m_time = 0.0f, m_dt = 0.0f;
    mutable ToonList             m_toon;
    mutable std::vector<Matrix>  m_shown;
    mutable std::vector<Vector3> m_pts;
    mutable std::vector<Color>   m_cols;
    mutable std::vector<float>   m_rads;
};

const DecorRegistrarS g_feastLayer( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<FeastLayer>(); } );

}   // namespace

}   // namespace evergreen
