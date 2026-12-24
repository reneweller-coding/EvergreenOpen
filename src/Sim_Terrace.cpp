/**
 * @file Sim_Terrace.cpp
 * @brief The terrace suite: every piece in every place it may stand, turned every way, in every season. It keeps inside its
 *        place's room (also its moving parts); the rooms keep clear of the house, the railing, the posts, the chairs, the
 *        cat's bench, the shelf, the golfers and of each other; nothing hangs in the air or pokes through the floor; seen
 *        from the title's camera nothing covers the notes, the trophies, the cat or a golfer. The choices, "as it was" and
 *        back, the acorns (worked out from the statistics: never twice, also after a restore) and their balance.
 * @author Rene Weller
 */
#include "Clubhouse.h"
#include "ClubhouseFeasts.h"
#include "ClubhouseXmas.h"
#include "Companion.h"
#include "Daily.h"
#include "MathUtil.h"
#include "Rng.h"
#include "Sim.h"
#include "Terrace.h"
#include "TerraceItems.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace evergreen
{

namespace
{

/** @return v turned about y */
Vector3 turnY( Vector3 v, float yaw )
{
    const float c = std::cos( yaw ), s = std::sin( yaw );
    return { v.x * c + v.z * s, v.y, -v.x * s + v.z * c };
}

/** @brief Something that stands there anyway: an upright box, turned. */
struct ObstacleS
{
    const char *m_name;
    Vector3     m_at;     ///< the middle of its foot
    float       m_yaw;    ///< turned
    Vector3     m_half;   ///< half its size along x and z; y: its height
    float       m_low;    ///< it begins this high
};

/** @return what stands on the terrace anyway (Clubhouse.cpp, PartsS::build()) */
std::vector<ObstacleS> obstacles()
{
    std::vector<ObstacleS> o = {
        { "the house", { 7.1f, 0, 0.6f }, 0, { 3.0f, 2.7f, 8.6f }, 0 },
        { "the door", { 4.05f, 0, -1.9f }, 0, { 0.1f, 2.2f, 0.6f }, 0 },
        { "the doormat", { 3.45f, 0, -1.9f }, 0, { 0.35f, 0.04f, 0.55f }, 0 },
        { "the shelf", { 4.0f, 0, 7.3f }, 0, { 0.17f, 2.0f, 1.3f }, 1.0f },
        { "the cat's bench", { 3.72f, 0, 5.0f }, 0, { 0.23f, 1.0f, 0.9f }, 0 },
        { "the front railing", { -2.5f, 0, 7.55f }, 0, { 6.6f, 1.02f, 0.08f }, 0 },
        { "the right railing", { -9.05f, 0, 0.3f }, 0, { 0.08f, 1.06f, 7.3f }, 0 },
        { "the lamp post", { -6.0f, 0, 7.55f }, 0, { 0.13f, 2.9f, 0.13f }, 0 },
        { "the table",
          { -3.9f, 0, 5.9f },
          0,
          { 0.42f, 0.735f, 0.42f },
          0 },   // the round top's inner square; its rim is a check of its own
        { "the team's pennant",
          { WallPennant.x, 0, WallPennant.z },
          0,
          { 0.1f, WallPennant.y + 0.03f, 0.24f },
          WallPennant.y - 0.75f },
        { "the weekly cups",
          { WallCups.x, 0, WallCups.z },
          0,
          { 0.14f, WallCups.y + 0.28f, 0.26f },
          WallCups.y - 0.16f },
    };
    for ( float z : { -4.6f, 0.9f, 3.9f } )
        o.push_back( { "a window's flower box", { 3.97f, 0, z }, 0, { 0.15f, 1.25f, 0.5f }, 0.77f } );
    for ( float z : { -5.0f, -1.0f, 2.2f, 4.6f } )
        o.push_back( { "a veranda post", { 2.3f, 0, z }, 0, { 0.06f, 2.42f, 0.06f }, 0 } );
    for ( float x : { 2.7f, -4.6f } )
        o.push_back( { "a flower box on the railing", { x, 0, 7.55f }, 0, { 0.55f, 1.45f, 0.12f }, 1.03f } );
    {
        const Vector3 at = { 2.25f, 0.0f, 6.7f }, n = Vector3Normalize( { -1.3f - at.x, 0.0f, -2.6f - at.z } ),
                      u = Vector3CrossProduct( { 0, 1, 0 }, n );
        const float   yaw = std::atan2( n.x, n.z );
        for ( float s : { -0.78f, 0.78f } )
            o.push_back( { "the notice board's post", at + u * s, yaw, { 0.06f, 2.4f, 0.06f }, 0 } );
        o.push_back( { "the notice board", at, yaw, { 0.9f, 2.4f, 0.2f }, 1.1f } );
    }
    const Vector3 t = { -3.9f, 0.0f, 5.9f };
    for ( float a : { 0.7f, 3.6f } )
    {
        const Vector3 c = t + Vector3{ std::cos( a ) * 0.9f, 0, std::sin( a ) * 0.9f };
        o.push_back( { "a chair", c, std::atan2( t.x - c.x, t.z - c.z ), { 0.22f, 1.03f, 0.23f }, 0 } );
    }
    for ( Vector3 g : { Vector3{ 0.0f, 0, 4.2f }, Vector3{ -1.2f, 0, 5.4f }, Vector3{ -2.3f, 0, 4.0f } } )
        o.push_back( { "a golfer", g, 0, { 0.45f, 1.75f, 0.45f }, 0 } );
    return o;
}

/** @brief A place's room, as an upright box or cylinder. */
struct RoomS
{
    Vector3 m_at;
    float   m_yaw, m_round;
    Vector3 m_half;
    float   m_low, m_high;
};

RoomS roomOf( int place, unsigned guests )
{
    const TerracePlaceS &p = terracePlace( place );
    const Vector3        at = terraceFoot( place, guests );
    return { at, p.m_yaw, p.m_round, p.m_half, at.y + p.m_low, at.y + p.m_high };
}

/** @return the points of a room's outline on the floor (its corners, or a ring) */
std::vector<Vector3> outline( const RoomS &r )
{
    std::vector<Vector3> out;
    if ( r.m_round > 0.0f )
        for ( int i = 0; i < 40; ++i )
            out.push_back( r.m_at +
                           Vector3{ std::cos( i * 0.15708f ) * r.m_round, 0, std::sin( i * 0.15708f ) * r.m_round } );
    else
        for ( int i = 0; i < 40; ++i )
        {
            // round the box's edge
            const float   u = i / 10.0f, f = u - std::floor( u ), v = 2.0f * f - 1.0f;
            const Vector2 e = i < 10   ? Vector2{ v, -1 }
                              : i < 20 ? Vector2{ 1, v }
                              : i < 30 ? Vector2{ -v, 1 }
                                       : Vector2{ -1, -v };
            out.push_back( r.m_at + turnY( { e.x * r.m_half.x, 0, e.y * r.m_half.z }, r.m_yaw ) );
        }
    return out;
}

/** @return how deep a room reaches into a box (m; 0 for not at all) */
float overlap( const RoomS &r, const ObstacleS &o )
{
    if ( r.m_high <= o.m_at.y + o.m_low + 0.002f || r.m_low >= o.m_at.y + o.m_half.y - 0.002f ) return 0.0f;
    float deep = 0.0f;
    for ( const Vector3 &p : outline( r ) )
    {
        const Vector3 q = turnY( { p.x - o.m_at.x, 0, p.z - o.m_at.z }, -o.m_yaw );
        deep = std::max( deep, std::min( o.m_half.x - std::fabs( q.x ), o.m_half.z - std::fabs( q.z ) ) );
    }
    // a small thing inside a big room
    const Vector3 c = turnY( o.m_at - r.m_at, -r.m_yaw );
    const float   in = r.m_round > 0.0f ? r.m_round - std::hypot( c.x, c.z )
                                        : std::min( r.m_half.x - std::fabs( c.x ), r.m_half.z - std::fabs( c.z ) );
    return std::max( deep, in );
}

void rooms( SimLog &log )
{
    const std::vector<ObstacleS> things = obstacles();
    int                          bad = 0, near = 0;
    for ( int p = 0; p < TerracePlaces; ++p )
        for ( unsigned guests : { 0u, 1u, 2u, 3u } )
        {
            const RoomS r = roomOf( p, guests );
            for ( const ObstacleS &o : things )
            {
                if ( p == static_cast<int>( TerracePlaceE::TABLE ) && std::string( o.m_name ) == "the table" ) continue;
                if ( p == static_cast<int>( TerracePlaceE::WALL ) && std::string( o.m_name ) == "the house" )
                    continue;   // it hangs there (the pieces' own check)
                const float d = overlap( r, o );
                if ( d > 0.02f ) ++bad, log.info( "  %s reaches %.2f m into %s", terracePlace( p ).m_id, d, o.m_name );
            }
            for ( int q = p + 1; q < TerracePlaces; ++q )
            {
                const RoomS s = roomOf( q, guests );
                ObstacleS   o{ terracePlace( q ).m_id,
                               { s.m_at.x, 0, s.m_at.z },
                               s.m_yaw,
                               { s.m_round > 0.0f ? s.m_round * 0.7071f : s.m_half.x, s.m_high,
                                 s.m_round > 0.0f ? s.m_round * 0.7071f : s.m_half.z },
                               s.m_low };
                float       d = overlap( r, o );
                if ( r.m_round > 0.0f && s.m_round > 0.0f && r.m_high > s.m_low && s.m_high > r.m_low )
                    d = r.m_round + s.m_round - std::hypot( r.m_at.x - s.m_at.x, r.m_at.z - s.m_at.z );
                if ( d > 0.02f )
                    ++near, log.info( "  %s and %s share %.2f m", terracePlace( p ).m_id, terracePlace( q ).m_id, d );
            }
        }
    log.check( bad == 0, "the %d places' rooms keep clear of everything that stands there (%d do not)", TerracePlaces,
               bad );
    log.check( near == 0, "no two places share room (%d do)", near );
    const TerracePlaceS &t = terracePlace( static_cast<int>( TerracePlaceE::TABLE ) );
    log.check( t.m_round <= 0.56f && std::fabs( t.m_at.y - 0.74f ) < 0.002f,
               "what stands on the table stands within its edge (%.2f m of 0.56)", t.m_round );
}

/** @brief A piece's triangles in its own frame, its moving parts at a time. */
std::vector<Vector3> triangles( const TerraceShapeS &s, float time )
{
    std::vector<Vector3> out;
    auto                 put = [&]( const MeshBuilder &mb, const Matrix &m )
    {
        const std::vector<float> &p = mb.positions();
        for ( size_t i = 0; i + 2 < p.size(); i += 3 )
            out.push_back( Vector3Transform( { p[i], p[i + 1], p[i + 2] }, m ) );
    };
    const Matrix front = MatrixRotateY( s.m_front );
    for ( const MeshBuilder *mb : { &s.m_plain, &s.m_soft, &s.m_lamp } ) put( *mb, front );
    for ( const TerraceMoverS &m : s.m_movers ) put( m.m_mesh, MatrixMultiply( terraceMoverPose( m, time ), front ) );
    return out;
}

/** @brief What the title's picture shows of the terrace and what must stay in sight. */
struct SightS
{
    const char *m_name;
    Vector3     m_at;
};

std::vector<SightS> sights()
{
    std::vector<SightS> v;
    const Vector3       at = { 2.25f, 1.66f, 6.7f }, n = Vector3Normalize( { -1.3f - at.x, 0.0f, -2.6f - at.z } ),
                        u = Vector3CrossProduct( { 0, 1, 0 }, n );
    for ( float x : { -0.65f, -0.35f, 0.0f, 0.35f, 0.65f } )
        for ( float y : { -0.42f, -0.2f, 0.1f, 0.42f } )
            v.push_back( { "the notice board", at + n * 0.07f + u * x + Vector3{ 0, y, 0 } } );
    for ( float z = 6.25f; z < 8.5f; z += 0.25f )
        for ( float y : { 1.2f, 1.3f, 1.5f, 1.75f, 1.9f } ) v.push_back( { "the trophy shelf", { 4.0f, y, z } } );
    for ( float y : { 0.55f, 0.7f, 0.85f } )
        for ( float z : { 5.12f, 5.3f, 5.48f } ) v.push_back( { "the cat", { 3.66f, y, z } } );
    for ( Vector3 g : { Vector3{ 0.0f, 0, 4.2f }, Vector3{ -1.2f, 0, 5.4f }, Vector3{ -2.3f, 0, 4.0f } } )
        for ( float y : { 0.1f, 0.4f, 0.8f, 1.1f, 1.4f } )
            for ( float x : { -0.18f, 0.0f, 0.18f } ) v.push_back( { "a golfer", g + Vector3{ x, y, 0 } } );
    return v;
}

void pieces( SimLog &log )
{
    int                       out = 0, floats = 0, covers = 0, empty = 0, checked = 0, tris = 0, most = 0, mostItem = 0;
    const std::vector<SightS> see = sights();
    // the title's camera (Clubhouse::camera()): the picture's plane
    const Vector3 eye = { -1.3f, 2.05f, -2.6f }, F = Vector3Normalize( Vector3{ 0, 1.2f, 10 } - eye ),
                  R = Vector3Normalize( Vector3CrossProduct( F, { 0, 1, 0 } ) ), U = Vector3CrossProduct( R, F );
    auto          screen = [&]( Vector3 p )
    {
        const Vector3 d = p - eye;
        const float   z = Vector3DotProduct( d, F );
        return Vector3{ Vector3DotProduct( d, R ) / std::max( z, 0.05f ),
                        Vector3DotProduct( d, U ) / std::max( z, 0.05f ), z };
    };
    std::set<std::pair<int, int>> told;   // a piece that is wrong in a place is named once
    std::vector<Vector3>          flat;
    for ( const SightS &s : see ) flat.push_back( screen( s.m_at ) );
    for ( int item = 1; item < TerraceItems; ++item )
        for ( int season = 0; season < 4; ++season )
        {
            TerraceShapeS s;
            terraceShape( s, item, season );
            const std::vector<Vector3> now = triangles( s, 0.0f );
            if ( now.size() < 60 )
                ++empty,
                    log.info( "  %s has only %d corners", terraceItem( item ).m_id, static_cast<int>( now.size() ) );
            tris = static_cast<int>( now.size() ) / 3;
            if ( tris > most ) most = tris, mostItem = item;
            // the room it needs, moving parts and all
            float     round = 0.0f, low = 1e9f, high = -1e9f, still = 1e9f;
            Rectangle box = { 1e9f, 1e9f, -1e9f, -1e9f };   // x, z from and to
            for ( float t = 0.0f; t < 26.0f; t += s.m_movers.empty() ? 100.0f : 0.41f )
                for ( const Vector3 &p : triangles( s, t ) )
                {
                    round = std::max( round, std::hypot( p.x, p.z ) );
                    low = std::min( low, p.y ), high = std::max( high, p.y );
                    box.x = std::min( box.x, p.x ), box.width = std::max( box.width, p.x );
                    box.y = std::min( box.y, p.z ), box.height = std::max( box.height, p.z );
                }
            for ( const Vector3 &p : now ) still = std::min( still, p.y );
            for ( int place = 0; place < TerracePlaces; ++place )
            {
                if ( !terraceFits( item, place ) ) continue;
                const TerracePlaceS &pl = terracePlace( place );
                const float          e = 0.012f;
                const bool           wall = place == static_cast<int>( TerracePlaceE::WALL ),
                                     eave = place == static_cast<int>( TerracePlaceE::EAVE );
                bool                 in = low >= pl.m_low - 0.045f && high <= pl.m_high + e;
                if ( pl.m_round > 0.0f )
                    in = in && round <= pl.m_round + e;
                else
                    in = in && std::max( -box.x, box.width ) <= pl.m_half.x + e &&
                         ( wall ? box.y >= -0.03f && box.height <= pl.m_half.z + e
                                : std::max( -box.y, box.height ) <= pl.m_half.z + e );
                if ( !in )
                {
                    ++out;
                    if ( told.insert( { item, place } ).second )
                        log.info(
                            "  %s (season %d) in \"%s\": round %.3f of %.2f, x %.2f .. %.2f, z %.2f .. %.2f, y %.3f .. %.3f of %.2f .. %.2f",
                            terraceItem( item ).m_id, season, pl.m_id, round, pl.m_round, box.x, box.width, box.y,
                            box.height, low, high, pl.m_low, pl.m_high );
                }
                // it stands (hangs, is nailed) where it should
                const bool stands =
                    eave   ? high > -0.02f
                    : wall ? box.y < 0.02f
                           : still > -0.045f && still < 0.012f;   // a mound of earth begins a little under the boards
                if ( !stands ) ++floats;
                if ( !stands && told.insert( { item, place } ).second )
                    log.info( "  %s (season %d) in \"%s\" floats: lowest %.3f, highest %.3f, back %.3f",
                              terraceItem( item ).m_id, season, pl.m_id, still, high, box.y );
                // from the title's camera, each way round
                for ( int turn = 0; turn < pl.m_turns; ++turn )
                {
                    ++checked;
                    const Matrix         m = MatrixMultiply( MatrixRotateY( terraceYaw( place, turn ) ),
                                                             MatrixTranslate( pl.m_at.x, pl.m_at.y, pl.m_at.z ) );
                    std::vector<Vector3> q( now.size() );
                    for ( size_t i = 0; i < now.size(); ++i ) q[i] = screen( Vector3Transform( now[i], m ) );
                    std::set<std::string> hidden;
                    for ( size_t i = 0; i + 2 < q.size(); i += 3 )
                    {
                        const Vector3 &a = q[i], &b = q[i + 1], &c = q[i + 2];
                        if ( a.z < 0.1f || b.z < 0.1f || c.z < 0.1f ) continue;
                        const float x0 = std::min( { a.x, b.x, c.x } ), x1 = std::max( { a.x, b.x, c.x } ),
                                    y0 = std::min( { a.y, b.y, c.y } ), y1 = std::max( { a.y, b.y, c.y } );
                        for ( size_t k = 0; k < flat.size(); ++k )
                        {
                            const Vector3 &p = flat[k];
                            if ( p.x < x0 || p.x > x1 || p.y < y0 || p.y > y1 || p.z < std::min( { a.z, b.z, c.z } ) )
                                continue;
                            const float ab = ( b.x - a.x ) * ( p.y - a.y ) - ( b.y - a.y ) * ( p.x - a.x ),
                                        bc = ( c.x - b.x ) * ( p.y - b.y ) - ( c.y - b.y ) * ( p.x - b.x ),
                                        ca = ( a.x - c.x ) * ( p.y - c.y ) - ( a.y - c.y ) * ( p.x - c.x );
                            if ( ( ab >= 0 && bc >= 0 && ca >= 0 ) || ( ab <= 0 && bc <= 0 && ca <= 0 ) )
                                hidden.insert( see[k].m_name );
                        }
                    }
                    if ( !hidden.empty() )
                    {
                        ++covers;
                        if ( told.insert( { item, place } ).second )
                            for ( const std::string &h : hidden )
                                log.info( "  %s (season %d) in \"%s\", turned %d, hides part of %s",
                                          terraceItem( item ).m_id, season, pl.m_id, turn, h.c_str() );
                    }
                }
            }
        }
    log.info( "  %d views from the title's camera; the richest piece is %s (%d triangles)", checked,
              terraceItem( mostItem ).m_id, most );
    log.check( empty == 0, "every piece has a shape in every season" );
    log.check( out == 0, "every piece keeps inside its place's room, its moving parts too (%d do not)", out );
    log.check( floats == 0, "nothing hangs in the air or stands in the floor (%d do)", floats );
    log.check( covers == 0, "from the title nothing hides the notes, the trophies, the cat or a golfer (%d do)",
               covers );
    log.check( most < 90000, "no piece is too rich for the Steam Deck (%d triangles)", most );
}

/** @brief The feasts' things and Christmas time's among the player's pieces: nothing may stick in a piece, nothing hang in the air. */
void feasts( SimLog &log )
{
    struct GuestS
    {
        const char          *m_name;
        unsigned             m_guests;
        int                  m_season;   ///< -1: any
        std::vector<Vector3> m_at;
    };
    std::vector<GuestS> all;
    const char *const   names[] = { "New Year's Eve", "Easter", "the lantern festival", "the birthday" };
    for ( int f = 0; f < static_cast<int>( FeastE::COUNT ); ++f )
        all.push_back( { names[f], GUEST_FEAST, -1, ClubhouseFeasts::corners( static_cast<FeastE>( f ) ) } );
    const size_t single = all.size();
    for ( int f = 0; f < static_cast<int>( FeastE::COUNT ); ++f )
        if ( static_cast<FeastE>( f ) != FeastE::BIRTHDAY )
            all.push_back(
                { names[f], GUEST_FEAST, -1, ClubhouseFeasts::corners( static_cast<FeastE>( f ), true ) } );
    all.push_back( { "Christmas in the snow", GUEST_SNOWMAN, 3, ClubhouseXmas::corners( true ) } );
    all.push_back( { "Christmas without snow", 0u, 1, ClubhouseXmas::corners( false ) } );
    int bad = 0, corners = 0;
    for ( const GuestS &g : all )
    {
        corners += static_cast<int>( g.m_at.size() );
        for ( int place = 0; place < TerracePlaces; ++place )
        {
            // First the room: most things are far away.
            const TerracePlaceS &p = terracePlace( place );
            const Vector3        at = terraceFoot( place, g.m_guests );
            std::vector<Vector3> close;
            const float reach = 0.02f + ( p.m_round > 0.0f ? p.m_round : std::hypot( p.m_half.x, p.m_half.z ) );
            for ( const Vector3 &v : g.m_at )
                if ( std::hypot( v.x - at.x, v.z - at.z ) < reach && v.y > at.y + p.m_low - 0.02f &&
                     v.y < at.y + p.m_high + 0.02f )
                    close.push_back( v );
            if ( close.empty() ) continue;
            // Then the pieces themselves: a corner of the feast's closer than 2.5 cm to one of the piece's.
            for ( int item = 1; item < TerraceItems; ++item )
            {
                if ( !terraceFits( item, place ) ) continue;
                float   near = 1e9f;
                Vector3 where{};
                for ( int season = 0; season < 4; ++season )
                {
                    if ( g.m_season >= 0 && season != g.m_season ) continue;
                    TerraceShapeS s;
                    terraceShape( s, item, season );
                    for ( int turn = 0; turn < p.m_turns; ++turn )
                    {
                        const Matrix         m = MatrixMultiply( MatrixRotateY( terraceYaw( place, turn ) ),
                                                                 MatrixTranslate( at.x, at.y, at.z ) );
                        std::vector<Vector3> tri = triangles( s, 0.0f );
                        for ( Vector3 &v : tri ) v = Vector3Transform( v, m );
                        for ( const Vector3 &c : close )
                            for ( const Vector3 &v : tri )
                                if ( const float d = Vector3DistanceSqr( c, v ); d < near ) near = d, where = c;
                    }
                }
                near = std::sqrt( near );
                if ( near < 0.025f )
                    ++bad, log.info( "  %s: %s in \"%s\" is %.3f m from it at %.2f %.2f %.2f", g.m_name,
                                     terraceItem( item ).m_id, p.m_id, near, where.x, where.y, where.z );
            }
        }
    }
    log.check( bad == 0 && corners > 20000,
               "the feasts' things and the Christmas decoration keep clear of every piece (%d corners, %d touch)",
               corners, bad );
    // Two at once: a birthday on another feast's day, a feast in Christmas time. What stands on the boards keeps apart
    // (what hangs from the one string is chosen: ClubhouseFeasts::hangsOver()).
    int  crowd = 0, pairs = 0;
    auto apart = [&]( const GuestS &a, const GuestS &b )
    {
        ++pairs;
        float   near = 1e9f;
        Vector3 where{};
        for ( const Vector3 &v : a.m_at )
            if ( v.y < 1.6f && v.z < 7.2f )
                for ( const Vector3 &w : b.m_at )
                    if ( w.y < 1.6f && w.z < 7.2f )
                        if ( const float d = Vector3DistanceSqr( v, w ); d < near ) near = d, where = v;
        near = std::sqrt( near );
        if ( near >= 0.05f ) return;
        ++crowd;
        log.info( "  %s and %s are %.3f m apart at %.2f %.2f %.2f", a.m_name, b.m_name, near, where.x, where.y, where.z );
    };
    const GuestS &birthday = all[static_cast<size_t>( FeastE::BIRTHDAY )], &snow = all[all.size() - 2];
    for ( size_t i = single; i + 2 < all.size(); ++i ) apart( birthday, all[i] );
    for ( size_t i = 0; i + 2 < all.size(); ++i ) apart( snow, all[i] );
    int golfers = 0;   // those moved before the golfers stand clear of them
    for ( size_t i = single; i + 2 < all.size(); ++i )
        for ( const Vector3 &v : all[i].m_at )
            for ( const Vector3 &g : { Vector3{ 0.0f, 0, 4.2f }, Vector3{ -1.2f, 0, 5.4f }, Vector3{ -2.3f, 0, 4.0f } } )
                golfers += v.y < 1.6f && std::hypot( v.x - g.x, v.z - g.z ) < 0.45f;
    log.check( crowd == 0 && golfers == 0 && pairs == 10,
               "two feasts at once keep apart, from each other and from the golfers (%d pairs, %d touch)", pairs, crowd );
}

void choices( SimLog &log )
{
    int                   freeOnes = 0, beds[6] = {}, bedPieces = 0;
    bool                  texts = true, somewhere = true;
    std::set<std::string> ids;
    for ( int i = 1; i < TerraceItems; ++i )
    {
        const TerraceItemS &t = terraceItem( i );
        freeOnes += t.m_cost == 0 ? 1 : 0;
        if ( t.m_companion >= 0 ) ++beds[t.m_companion], ++bedPieces;
        texts =
            texts && *t.m_id && *t.m_nameDe && *t.m_nameEn && *t.m_lineDe && *t.m_lineEn && ids.insert( t.m_id ).second;
        bool fits = false;
        for ( int p = 0; p < TerracePlaces; ++p ) fits = fits || terraceFits( i, p );
        somewhere = somewhere && fits;
        TerraceShapeS s;
        terraceShape( s, i, 1 );
        texts = texts && ( t.m_companion >= 0 ) == ( s.m_bed.y >= 0.0f );
    }
    log.check( TerraceItems - 1 >= 28 && freeOnes >= 9 && freeOnes <= 12, "%d pieces, %d of them from the start",
               TerraceItems - 1, freeOnes );
    log.check( bedPieces == 6 && *std::min_element( beds, beds + 6 ) == 1, "each of the six companions has its bed" );
    log.check( texts && somewhere, "every piece has names, a line, an id of its own and a place" );
    int fewest = 99;
    for ( int p = 0; p < TerracePlaces; ++p )
    {
        SettingsS s;
        fewest = std::min( fewest, static_cast<int>( terraceChoices( s, p ).size() ) - 1 );
        texts = texts && *terracePlace( p ).m_nameDe && *terracePlace( p ).m_nameEn &&
                terraceFits( static_cast<int>( terracePlace( p ).m_default ), p );
    }
    log.check( texts && fewest >= 3, "each of the %d places offers at least three pieces (%d)", TerracePlaces, fewest );

    // An existing save sees the terrace as it was; everything that stood there is the player's.
    SettingsS s;
    s.m_stats["holes"] = 163.0f;
    const TerraceLayoutS was = terraceDefault();
    bool                 same = terraceLayout( s ) == was && terraceIsDefault( s );
    int                  stood = 0;
    for ( int p = 0; p < TerracePlaces; ++p )
        if ( was.m_item[p] > 0 ) ++stood, same = same && terraceOwned( s, was.m_item[p] );
    log.check( same && stood == 6,
               "an existing save sees the terrace as it was (%d pieces stood there, all the player's)", stood );

    // Put things about, save, load, as it was, back again.
    Rng  rng( 77 );
    bool keeps = true, clean = true;
    for ( int round = 0; round < 60; ++round )
    {
        TerraceLayoutS want = terraceLayout( s );
        for ( int k = 0; k < 6; ++k )
        {
            const int              p = static_cast<int>( rng.uniform() * TerracePlaces ) % TerracePlaces;
            const std::vector<int> c = terraceChoices( s, p );
            const int item = c[static_cast<size_t>( rng.uniform() * static_cast<float>( c.size() ) ) % c.size()],
                      turn = static_cast<int>( rng.uniform() * 11.0f ) - 1, n = terracePlace( p ).m_turns;
            terraceSet( s, p, item, turn );
            want.m_item[p] = item, want.m_turn[p] = ( ( turn % n ) + n ) % n;
        }
        std::stringstream io;
        writeSettings( io, s );
        SettingsS read;
        readSettings( io, read );
        keeps = keeps && terraceLayout( read ) == want;
        const bool own = !terraceIsDefault( read );
        terraceReset( read );
        clean = clean && terraceIsDefault( read ) && terraceLayout( read ) == was && terraceHasMine( read ) == own;
        terraceReset( read );   // pressed again: what waits stays
        terraceMine( read );
        clean = clean && terraceLayout( read ) == want && !terraceHasMine( read );
    }
    log.check( keeps, "what stands where is kept" );
    log.check( clean, "\"as it was\" brings back the terrace of before, and the player's own again" );
    s.m_stats["terrace_at:table"] = 900.0f, s.m_stats["terrace_at:wall"] = 13.0f, s.m_stats["terrace_turn:sun"] = -7.0f;
    const TerraceLayoutS odd = terraceLayout( s );
    log.check( odd.m_item[4] == was.m_item[4] && odd.m_item[11] == was.m_item[11] && odd.m_turn[6] >= 0,
               "numbers of another version show what was there before" );
}

void acorns( SimLog &log )
{
    // What was played already counts at once.
    SettingsS s;
    log.check( terraceEarned( s ) == 0 && terraceAcorns( s ) == 0, "a new player starts with none" );
    s.m_stats["holes"] = 163.0f, s.m_stats["pars"] = 54.0f, s.m_stats["birdies"] = 9.0f, s.m_stats["aces"] = 1.0f,
    s.m_stats["mini:rounds"] = 4.0f;
    const int had = terraceEarned( s );
    log.check( had == 163 * AcornsHole + 54 * AcornsPar + 10 * AcornsBirdie + 4 * AcornsMini,
               "what was played already counts: 163 holes make %d acorns", had );
    s.m_discovered.insert( "critter:fox" );
    log.check( terraceEarned( s ) == had + AcornsSticker, "a sticker brings %d", AcornsSticker );
    // A team's hole is in nobody's statistics: it has a counter of its own. A new catch is a sticker of the book.
    {
        SettingsS t = s;
        terraceTeamHole( t, 4, 4, false ), terraceTeamHole( t, 5, 4, false ), terraceTeamHole( t, 3, 9, true );
        log.check( terraceEarned( t ) == terraceEarned( s ) + 4 + 5 + 3,
                   "a team's holes count like one's own, once for the team" );
        std::stringstream io;
        writeSettings( io, t );
        SettingsS r;
        readSettings( io, r );
        const int catches = terraceEarned( t );
        t.m_discovered.insert( "fish:trout" ), t.m_discovered.insert( "fish:trout" );
        log.check( terraceEarned( r ) == catches && terraceEarned( t ) == catches + AcornsSticker,
                   "... also after a restore; a new catch brings %d, the same fish again none", AcornsSticker );
    }
    // Each day of the daily round is a hole, once, with its best; a day of the weekly cup caught up later too.
    {
        SettingsS d;
        const int par = dailyPar( 20261221 );
        dailyRecord( d, 20261221, par + 1 );
        const int first = terraceEarned( d );
        dailyRecord( d, 20261221, par + 2 );
        const int again = terraceEarned( d );
        dailyRecord( d, 20261221, par );
        const int better = terraceEarned( d );
        d.m_best["cup_late:20261221"] = par + 3, d.m_best["cup_late:20261220"] = 9, d.m_best["daily:nonsense"] = 2;
        log.check( first == AcornsHole && again == first && better == AcornsHole + AcornsPar &&
                       terraceEarned( d ) == better + AcornsHole,
                   "a day's hole counts once, with its best try, also caught up later (%d, %d, %d, %d)", first, again,
                   better, terraceEarned( d ) );
    }
    // One by one, never into debt, never twice.
    bool honest = true;
    int  traded = 0;
    for ( int i = 1; i < TerraceItems; ++i )
    {
        const int  before = terraceAcorns( s ), cost = terraceItem( i ).m_cost;
        const bool owned = terraceOwned( s, i ), can = !owned && before >= cost;
        const bool did = terraceTrade( s, i );
        honest = honest && did == can && terraceAcorns( s ) == before - ( did ? cost : 0 ) && terraceAcorns( s ) >= 0 &&
                 ( !did || terraceOwned( s, i ) );
        honest = honest && !terraceTrade( s, i );
        traded += did ? 1 : 0;
    }
    log.check( honest && traded > 10, "%d pieces traded one by one, none twice, never more than there was", traded );
    // A backup, played on, restored: the same as when it was written; restored twice: still.
    std::stringstream io;
    writeSettings( io, s );
    const std::string file = io.str();
    const int         left = terraceAcorns( s ), own = terraceOwnedCount( s );
    s.m_stats["holes"] += 18.0f;
    bool same = terraceAcorns( s ) == left + 18 * AcornsHole;
    for ( int k = 0; k < 3; ++k )
    {
        std::stringstream in( file );
        SettingsS         r;
        readSettings( in, r );
        same = same && terraceAcorns( r ) == left && terraceOwnedCount( r ) == own;
        s = r;
    }
    log.check( same, "a restored backup has the acorns and the pieces it was written with, however often" );
    // "Alle Stücke sofort"
    SettingsS all;
    setTerraceAll( all, true );
    bool open = true;
    for ( int i = 1; i < TerraceItems; ++i ) open = open && terraceOpen( all, i );
    const bool none = terraceSpent( all ) == 0 && terraceOwnedCount( all ) < TerraceItems - 1;
    setTerraceAll( all, false );
    log.check( open && none && !terraceOpen( all, static_cast<int>( TerraceItemE::SWINGSEAT ) ) && all.m_stats.empty(),
               "\"all pieces at once\" opens every piece and leaves no trace when switched off" );
    // The balance: rounds of nine holes, some pars, a birdie now and then, the stickers found bit by bit.
    int cost = 0, count = 0;
    for ( int i = 1; i < TerraceItems; ++i )
        cost += terraceItem( i ).m_cost, count += terraceItem( i ).m_cost > 0 ? 1 : 0;
    for ( const bool good : { false, true } )
    {
        SettingsS p;
        Rng       rng( good ? 5u : 4u );
        int       rounds = 0, firstFive = 0, dry = 0, longest = 0, perRound = 0;
        while ( terraceOwnedCount( p ) < TerraceItems - 1 && rounds < 400 )
        {
            ++rounds;
            const int was = terraceEarned( p );
            for ( int h = 0; h < 9; ++h )
            {
                const float u = rng.uniform();
                p.m_stats["holes"] += 1.0f;
                if ( u < ( good ? 0.2f : 0.04f ) )
                    p.m_stats["birdies"] += 1.0f;
                else if ( u < ( good ? 0.7f : 0.25f ) )
                    p.m_stats["pars"] += 1.0f;
            }
            perRound += terraceEarned( p ) - was;
            bool got = false;
            for ( bool more = true; more; )
            {
                more = false;
                for ( int i = 1; i < TerraceItems && !more; ++i )
                    more = terraceTrade( p, i );   // what can be had is taken
                got = got || more;
            }
            dry = got ? 0 : dry + 1;
            longest = std::max( longest, dry );
            if ( rounds == 5 ) firstFive = terraceOwnedCount( p );
        }
        const float each = static_cast<float>( perRound ) / static_cast<float>( rounds ),
                    per = static_cast<float>( count ) / static_cast<float>( rounds );
        log.check(
            per > 0.95f && per < 1.8f && longest <= 1,
            "%s player: %.1f acorns a round of nine holes, %.2f new pieces a round (a piece costs %.1f), all %d after %d rounds, %d after five",
            good ? "a good" : "a casual", each, per, static_cast<float>( cost ) / static_cast<float>( count ),
            TerraceItems - 1, rounds, firstFive );
    }
    log.check( terraceHoleAcorns( 4, 4, false ) == 4 && terraceHoleAcorns( 4, 3, false ) == 5 &&
                   terraceHoleAcorns( 3, 1, false ) == 5 && terraceHoleAcorns( 4, 9, false ) == 3 &&
                   terraceHoleAcorns( 4, 4, true ) == 3,
               "a hole brings three acorns, a par one more, a birdie two" );
}

void terraceSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    rooms( log );
    pieces( log );
    feasts( log );
    choices( log );
    acorns( log );
}

const SimSuiteRegistrarS g_terrace( "terrace", &terraceSuite );

}   // namespace

}   // namespace evergreen
