/**
 * @file MinigolfScene.cpp
 * @brief The clubhouse garden and its nine lanes as meshes: green felt on raised timber frames, the rails, slalom
 *        posts, the bridge with its moat, the snail's shell, a hollow log, the ramp's ledge, the pond with its stones,
 *        the windmill (its sails turn), gravel paths, low hedges round the garden and flower beds. Built once when the
 *        garden is laid out (MeshBuilder, vertices merged; the toon-shaded things through Sculpt and ToonList).
 * @author Rene Weller
 */
#include "MinigolfScene.h"

#include "Critters.h"
#include "CritterSculpt.h"
#include "HoleBuild.h"
#include "MeshBuilder.h"
#include "Rng.h"

#include <cmath>

namespace evergreen
{

/** @brief The garden's meshes. */
struct MiniSceneS
{
    Mesh             m_felt = {};    ///< the lanes' felt (PLAIN)
    Mesh             m_wood = {};    ///< rails, frames, posts, planks, gravel (PLAIN)
    Mesh             m_water = {};   ///< the moat and the pond (PLAIN, blue)
    Mesh             m_sails = {};   ///< the windmill's sails (round the axle at the origin, in the x-y plane)
    Mesh             m_toon = {};    ///< the mill, the log, stones, flowers (toon, outlined)
    Mesh             m_hedge = {};   ///< the hedges (toon)
    Matrix           m_sailAt{};     ///< where the axle is (without the turn)
    int              m_millLane = -1;
    mutable ToonList m_list;
};

namespace
{

const Color Felt = { 52, 132, 74, 255 }, FeltTee = { 40, 96, 60, 255 };
const Color Timber = { 168, 116, 70, 255 }, TimberLight = { 204, 158, 104, 255 }, TimberDark = { 120, 82, 54, 255 };
const Color Gravel = { 214, 198, 168, 255 };

/** @brief Colour with a little noise (felt, gravel). */
Color speckle( Color c, float x, float z, float amount )
{
    const float n = valueNoise( x * 17.0f, z * 17.0f ) - 0.5f + ( valueNoise( x * 61.0f + 3.0f, z * 61.0f ) - 0.5f ) * 0.6f;
    return scaleColor( c, 1.0f + n * amount );
}

/** @brief A box between two points on the ground plane, from y0 to y1, thick across (half), coloured. */
void beam( MeshBuilder &mb, Vector3 a, Vector3 b, float y0, float y1, float half, Color c )
{
    const Vector3 d = { b.x - a.x, 0.0f, b.z - a.z };
    const float   len = Vector3Length( d );
    if ( len < 1e-4f ) return;
    const Vector3 f = d / len, side = { f.z, 0.0f, -f.x };
    const Vector3 mid = { ( a.x + b.x ) * 0.5f, ( y0 + y1 ) * 0.5f, ( a.z + b.z ) * 0.5f };
    mb.box( mid, f * ( len * 0.5f ), { 0.0f, ( y1 - y0 ) * 0.5f, 0.0f }, side * half, c );
}

/** @brief Builds one lane's felt, rails, posts and its special pieces into the builders. */
void buildLane( const MiniHoleS &h, const Terrain &t, MeshBuilder &felt, MeshBuilder &wood, MeshBuilder &water, MeshBuilder &toonMb )
{
    (void)t;
    Sculpt toon;   // each sculpted piece is built on its own (the grid fits it)
    auto   flush = [&]( int cells )
    {
        if ( !toon.empty() ) toon.build( toonMb, cells );
        toon = Sculpt{};
    };
    const Vector3 o = h.m_origin;
    auto          W = [&]( float x, float z, float lift = 0.0f ) { return Vector3{ o.x + x, o.y + h.height( { x, z } ) + lift, o.z + z }; };
    const float   ground = o.y - 0.16f;   // the frames stand on the lawn (a little into it)
    // ---- the felt: small cells over the floor, reaching just under the rails
    const Rectangle bb = h.bounds();
    const float     cell = 0.08f;
    for ( float z = bb.y - 0.04f; z < bb.y + bb.height + 0.04f; z += cell )
        for ( float x = bb.x - 0.04f; x < bb.x + bb.width + 0.04f; x += cell )
        {
            const Vector2 c = { x + cell * 0.5f, z + cell * 0.5f };
            if ( !h.onFloor( c, -0.035f ) ) continue;
            bool wet = false;
            for ( const Vector3 &p : h.m_water ) wet = wet || Vector2Distance( c, { p.x, p.y } ) < p.z;
            if ( wet ) continue;
            const bool tee = std::fabs( c.x - h.m_tee.x ) < 0.25f && std::fabs( c.y - h.m_tee.y ) < 0.2f;
            auto       v = [&]( float px, float pz )
            {
                const Vector2 s = h.slope( { px, pz } );
                // a touch lighter where the felt rises (the waves, the ramp, the bridge), darker in the hollows
                const Color base = scaleColor( Felt, 1.0f + clampf( h.height( { px, pz } ) * 1.6f, -0.18f, 0.25f ) );
                felt.vertex( W( px, pz ), Vector3Normalize( { -s.x, 1.0f, -s.y } ), tee ? FeltTee : speckle( base, o.x + px, o.z + pz, 0.08f ) );
            };
            v( x, z ), v( x, z + cell ), v( x + cell, z + cell );
            v( x, z ), v( x + cell, z + cell ), v( x + cell, z );
        }
    // the cup: a dark hole with a white rim
    {
        const Vector3 c = W( h.m_cup.x, h.m_cup.y, 0.003f );
        for ( int k = 0; k < 20; ++k )
        {
            const float a0 = 2.0f * Pi * k / 20, a1 = 2.0f * Pi * ( k + 1 ) / 20;
            const Vector3 p0 = c + Vector3{ std::cos( a0 ), 0.0f, std::sin( a0 ) } * CupRadius, p1 = c + Vector3{ std::cos( a1 ), 0.0f, std::sin( a1 ) } * CupRadius;
            felt.triangle( c + Vector3{ 0.0f, -0.0005f, 0.0f }, p1, p0, { 22, 26, 22, 255 } );
            const Vector3 q0 = c + Vector3{ std::cos( a0 ), 0.0f, std::sin( a0 ) } * ( CupRadius + 0.012f ), q1 = c + Vector3{ std::cos( a1 ), 0.0f, std::sin( a1 ) } * ( CupRadius + 0.012f );
            felt.quad( p0, p1, q1, q0, { 246, 246, 240, 255 } );
        }
    }
    // ---- the rails: timber pieces following the felt's height; the outer ones stand on the lawn (the frame)
    for ( const MiniSegS &s : h.m_rails )
    {
        if ( !s.m_draw && s.m_half <= 0.0f ) continue;
        const Vector2 d = s.m_b - s.m_a;
        const float   len = Vector2Length( d );
        if ( len < 1e-4f ) continue;
        const Vector2 dir = d / len;
        Vector2       n = { -dir.y, dir.x };
        const Vector2 mid = ( s.m_a + s.m_b ) * 0.5f;
        if ( s.m_half <= 0.0f && h.onFloor( mid + n * 0.05f ) ) n = n * -1.0f;   // outwards, away from the felt
        const float half = s.m_half > 0.0f ? s.m_half : 0.03f;
        const Vector2 shift = s.m_half > 0.0f ? Vector2{ 0.0f, 0.0f } : n * 0.03f;
        const int     pieces = std::max( 1, static_cast<int>( std::ceil( len / 0.35f ) ) );
        for ( int k = 0; k < pieces; ++k )
        {
            const Vector2 a = s.m_a + d * ( static_cast<float>( k ) / pieces ) + shift, b = s.m_a + d * ( static_cast<float>( k + 1 ) / pieces ) + shift;
            const Vector2 m = ( a + b ) * 0.5f - shift;
            const float   top = o.y + h.height( m ) + ( s.m_draw ? s.m_top : 0.06f );
            const float   bottom = s.m_half > 0.0f ? o.y + h.height( m ) - 0.01f : ground;
            const Color   c = ( k % 2 ) ? Timber : scaleColor( Timber, 1.06f );
            beam( wood, { o.x + a.x, 0.0f, o.z + a.y }, { o.x + b.x, 0.0f, o.z + b.y }, bottom, top - 0.012f, half, c );
            beam( wood, { o.x + a.x, 0.0f, o.z + a.y }, { o.x + b.x, 0.0f, o.z + b.y }, top - 0.012f, top, half + 0.006f, TimberLight );   // the cap
        }
        // a post at each end closes the corners
        for ( const Vector2 &e : { s.m_a, s.m_b } )
        {
            const Vector2 p = e + shift;
            const float   top = o.y + h.height( e ) + ( s.m_draw ? s.m_top : 0.06f ) + 0.008f;
            wood.cube( { o.x + p.x, ( top + ( s.m_half > 0.0f ? o.y + h.height( e ) : ground ) ) * 0.5f, o.z + p.y },
                       { half * 2.0f + 0.01f, top - ( s.m_half > 0.0f ? o.y + h.height( e ) : ground ), half * 2.0f + 0.01f }, TimberDark );
        }
    }
    // ---- posts: red and white bands
    for ( const MiniPostS &p : h.m_posts )
    {
        const float y0 = o.y + h.height( p.m_c );
        const int   bands = std::max( 2, static_cast<int>( p.m_height / 0.07f ) );
        for ( int k = 0; k < bands; ++k )
            wood.tube( { o.x + p.m_c.x, y0 + p.m_height * k / bands, o.z + p.m_c.y }, { o.x + p.m_c.x, y0 + p.m_height * ( k + 1 ) / bands, o.z + p.m_c.y }, p.m_r, 10,
                       k % 2 ? Color{ 250, 248, 240, 255 } : Color{ 214, 64, 56, 255 } );
        wood.frustum( { o.x + p.m_c.x, y0 + p.m_height, o.z + p.m_c.y }, 0.035f, p.m_r * 1.15f, p.m_r * 0.35f, 10, { 214, 64, 56, 255 }, { 230, 90, 80, 255 }, true );
    }
    // ---- the bridge: planks over the arch, a hand rail either side, the moat's water and its frame
    if ( h.m_bridge.width > 0.0f )
    {
        const Rectangle b = h.m_bridge;
        for ( float z = b.y; z < b.y + b.height - 0.01f; z += 0.1f )
        {
            const float zc = z + 0.05f, y = o.y + h.height( { 0.0f, zc } );
            wood.box( { o.x + b.x + b.width * 0.5f, y + 0.004f, o.z + zc }, { b.width * 0.5f + 0.03f, 0.0f, 0.0f }, { 0.0f, 0.006f, 0.0f }, { 0.0f, 0.0f, 0.046f },
                      ( static_cast<int>( z * 10.0f ) % 2 ) ? TimberLight : scaleColor( TimberLight, 0.9f ) );
        }
        for ( float sx : { b.x - 0.035f, b.x + b.width + 0.035f } )
        {
            for ( float z = b.y; z <= b.y + b.height + 0.01f; z += b.height / 3.0f )
            {
                const float y = o.y + h.height( { 0.0f, z } );
                wood.tube( { o.x + sx, y, o.z + z }, { o.x + sx, y + 0.3f, o.z + z }, 0.018f, 6, TimberDark );
            }
            for ( int k = 0; k < 8; ++k )
            {
                const float za = b.y + b.height * k / 8.0f, zb = b.y + b.height * ( k + 1 ) / 8.0f;
                const float ya = o.y + h.height( { 0.0f, za } ) + 0.3f, yb = o.y + h.height( { 0.0f, zb } ) + 0.3f;
                wood.tube( { o.x + sx, ya, o.z + za }, { o.x + sx, yb, o.z + zb }, 0.016f, 6, Timber );
            }
        }
        // The moat: water either side of the bridge from the funnel to the flare, a timber frame round it.
        const float z0 = b.y - 0.8f, z1 = b.y + b.height + 0.8f, yw = o.y - 0.07f;
        for ( float sx : { -1.0f, 1.0f } )
        {
            const float xa = sx * ( b.width * 0.5f + 0.06f ), xb = sx * 0.655f;
            water.quad( { o.x + xa, yw, o.z + z0 }, { o.x + xa, yw, o.z + z1 }, { o.x + xb, yw, o.z + z1 }, { o.x + xb, yw, o.z + z0 }, { 86, 150, 190, 255 } );
            beam( wood, { o.x + sx * 0.685f, 0.0f, o.z + z0 }, { o.x + sx * 0.685f, 0.0f, o.z + z1 }, ground, o.y + 0.02f, 0.03f, Timber );
            for ( int k = 0; k < 4; ++k )   // stones in the moat
            {
                toon.ellipsoid( { o.x + sx * ( 0.42f + 0.06f * ( k % 2 ) ), yw + 0.015f, o.z + z0 + 0.5f + 0.9f * k }, { 0.05f, 0.03f, 0.04f }, { 150, 146, 140, 255 }, 0.0f );
                flush( 12 );
            }
        }
    }
    // ---- the pond: water, stones round it, a lily pad with a flower
    for ( const Vector3 &p : h.m_water )
    {
        const Vector3 c = { o.x + p.x, o.y - 0.035f, o.z + p.y };
        for ( int k = 0; k < 28; ++k )
        {
            const float a0 = 2.0f * Pi * k / 28, a1 = 2.0f * Pi * ( k + 1 ) / 28;
            water.triangle( c, c + Vector3{ std::cos( a1 ), 0.0f, std::sin( a1 ) } * p.z, c + Vector3{ std::cos( a0 ), 0.0f, std::sin( a0 ) } * p.z, { 86, 150, 190, 255 } );
            // the pond's wall down to the water
            const Vector3 e0 = c + Vector3{ std::cos( a0 ), 0.0f, std::sin( a0 ) } * p.z, e1 = c + Vector3{ std::cos( a1 ), 0.0f, std::sin( a1 ) } * p.z;
            felt.quad( e0 + Vector3{ 0.0f, 0.04f, 0.0f }, e1 + Vector3{ 0.0f, 0.04f, 0.0f }, e1, e0, { 96, 84, 70, 255 } );
        }
        Rng rng( 77u );
        for ( int k = 0; k < 18; ++k )
        {
            const float   a = 2.0f * Pi * k / 18 + rng.range( -0.05f, 0.05f );
            const float   r = p.z + 0.02f + rng.range( 0.0f, 0.03f );
            const float   s = rng.range( 0.035f, 0.06f );
            toon.ellipsoid( { c.x + std::cos( a ) * r, o.y + 0.01f, c.z + std::sin( a ) * r }, { s * 1.2f, s * 0.7f, s }, { static_cast<unsigned char>( 150 + rng.below( 30 ) ), 146, 136, 255 }, 0.01f );
        }
        flush( 70 );
        toonMb.frustum( { c.x + 0.2f, c.y + 0.004f, c.z - 0.15f }, 0.006f, 0.13f, 0.13f, 12, { 80, 150, 70, 255 }, { 90, 160, 76, 255 }, true );
        toon.ellipsoid( { c.x + 0.22f, c.y + 0.04f, c.z - 0.14f }, { 0.035f, 0.03f, 0.035f }, { 246, 180, 210, 255 }, 0.01f );
        flush( 14 );
    }
    // ---- the log tunnel: two timber blocks either side and a hollow log over the way through
    if ( h.m_tunnel.width > 0.0f )
    {
        const Rectangle tn = h.m_tunnel;
        const float     cx = tn.x + tn.width * 0.5f, y = o.y;
        const Color     bark = { 120, 86, 60, 255 }, cut = { 220, 184, 128, 255 };
        toon.cone( { o.x + cx, y + 0.17f, o.z + tn.y - 0.02f }, { o.x + cx, y + 0.17f, o.z + tn.y + tn.height + 0.02f }, 0.31f, 0.29f, bark, 0.0f );
        toon.carveBox( { o.x + cx, y + 0.06f, o.z + tn.y + tn.height * 0.5f }, { tn.width * 0.5f - 0.02f, 0.14f, tn.height * 0.5f + 0.2f } );
        toon.carve( { o.x + cx, y + 0.2f, o.z + tn.y + tn.height * 0.5f }, { tn.width * 0.5f - 0.02f, 0.14f, tn.height * 0.5f + 0.2f }, 0.01f );
        for ( float z : { tn.y - 0.02f, tn.y + tn.height + 0.02f } ) toon.paint( { o.x + cx, y + 0.17f, o.z + z }, { 0.34f, 0.34f, 0.03f }, cut, 0.3f );
        toon.paint( { o.x + cx, y + 0.45f, o.z + tn.y + tn.height * 0.4f }, { 0.18f, 0.06f, 0.3f }, { 110, 150, 80, 255 }, 0.4f );   // moss
        for ( float x0 : { -0.625f, tn.x + tn.width } )
        {
            const float x1 = x0 < 0.0f ? tn.x : 0.625f;
            toon.box( { o.x + ( x0 + x1 ) * 0.5f, y + 0.14f, o.z + tn.y + tn.height * 0.5f }, { ( x1 - x0 ) * 0.5f, 0.15f, tn.height * 0.5f }, 0.03f, TimberLight );
            for ( int k = 0; k < 4; ++k ) toon.paint( { o.x + ( x0 + x1 ) * 0.5f, y + 0.04f + 0.08f * k, o.z + tn.y + tn.height * 0.5f }, { 0.5f, 0.008f, tn.height * 0.6f }, Timber, 0.2f );
        }
        flush( 80 );
    }
    // ---- the windmill: a white tower with a red cap and a door through its foot
    if ( h.m_mill )
    {
        const float zc = h.m_millDoor.y + h.m_millDepth * 0.5f, cx = h.m_millDoor.x, y = o.y;
        const float rb = h.m_millDepth * 0.5f;
        toon.cone( { o.x + cx, y - 0.05f, o.z + zc }, { o.x + cx, y + 1.75f, o.z + zc }, rb, rb * 0.72f, { 246, 242, 232, 255 }, 0.0f );
        toon.cone( { o.x + cx, y + 1.72f, o.z + zc }, { o.x + cx, y + 2.45f, o.z + zc }, rb * 0.95f, 0.04f, { 206, 84, 64, 255 }, 0.02f );
        toon.carveBox( { o.x + cx, y + 0.12f, o.z + zc }, { h.m_millHalf - 0.01f, 0.13f, rb + 0.2f } );
        toon.carve( { o.x + cx, y + 0.24f, o.z + zc }, { h.m_millHalf - 0.01f, 0.07f, rb + 0.2f }, 0.005f );
        for ( float yy : { 0.55f, 1.05f } ) toon.paint( { o.x + cx, y + yy + 0.25f, o.z + zc - rb * 0.85f }, { 0.09f, 0.12f, 0.05f }, { 110, 150, 196, 255 }, 0.2f );   // windows
        toon.paint( { o.x + cx, y + 0.02f, o.z + zc }, { rb + 0.1f, 0.06f, rb + 0.1f }, { 170, 160, 150, 255 }, 0.3f );   // the stone foot
        toon.cone( { o.x + cx, y + 1.35f, o.z + h.m_millDoor.y + 0.25f }, { o.x + cx, y + 1.35f, o.z + h.m_millDoor.y - 0.13f }, 0.06f, 0.05f, TimberDark, 0.01f );   // the axle
        flush( 96 );
    }
}

/** @brief The windmill's sails: four lattice sails round the axle (local: the axle along z at the origin). */
Mesh buildSails()
{
    MeshBuilder mb;
    const Color cloth = { 250, 244, 228, 255 };
    for ( int k = 0; k < 4; ++k )
    {
        const float   a = k * Pi * 0.5f;
        const Vector3 up = { -std::sin( a ), std::cos( a ), 0.0f }, side = { std::cos( a ), std::sin( a ), 0.0f };
        mb.box( up * 0.62f, up * 0.62f, side * 0.022f, { 0.0f, 0.0f, 0.022f }, TimberDark );
        // the lattice: a frame on one side of the spar, cloth stretched in it
        for ( float r : { 0.25f, 0.55f, 0.85f, 1.2f } ) mb.box( up * r + side * 0.14f, up * 0.01f, side * 0.14f, { 0.0f, 0.0f, 0.012f }, Timber );
        mb.box( up * 0.725f + side * 0.28f, up * 0.475f, side * 0.01f, { 0.0f, 0.0f, 0.012f }, Timber );
        const Vector3 c0 = up * 0.26f + side * 0.02f + Vector3{ 0.0f, 0.0f, 0.008f }, c1 = up * 1.19f + side * 0.02f + Vector3{ 0.0f, 0.0f, 0.008f };
        const Vector3 c2 = up * 1.19f + side * 0.27f + Vector3{ 0.0f, 0.0f, 0.008f }, c3 = up * 0.26f + side * 0.27f + Vector3{ 0.0f, 0.0f, 0.008f };
        mb.quad( c0, c1, c2, c3, cloth );
        mb.quad( c3, c2, c1, c0, cloth );
    }
    mb.tube( { 0.0f, 0.0f, -0.05f }, { 0.0f, 0.0f, 0.05f }, 0.07f, 8, TimberDark );
    return mb.build();
}

/** @brief The garden round the lanes: gravel paths, low hedges, flower beds at the lanes' ends. */
void buildGarden( const std::vector<MiniHoleS> &lanes, const Terrain &t, SeasonE season, MeshBuilder &wood, MeshBuilder &toonMb )
{
    auto ground = [&]( float x, float z ) { return t.heightAt( x, z ); };
    // Gravel paths: along the garden's middle between the columns and across in front of each row.
    auto path = [&]( float x0, float z0, float x1, float z1 )
    {
        const float step = 0.5f;
        for ( float z = z0; z < z1; z += step )
            for ( float x = x0; x < x1; x += step )
            {
                auto v = [&]( float px, float pz ) { wood.vertex( { px, ground( px, pz ) + 0.03f, pz }, { 0, 1, 0 }, speckle( Gravel, px, pz, 0.12f ) ); };
                const float xb = std::min( x + step, x1 ), zb = std::min( z + step, z1 );
                v( x, z ), v( x, zb ), v( xb, zb ), v( x, z ), v( xb, zb ), v( xb, z );
            }
    };
    for ( float x : { -4.2f, 4.2f } ) path( x - 0.8f, -2.0f, x + 0.8f, 56.0f );
    for ( float z : { 0.4f, 18.4f, 36.4f } ) path( -12.0f, z - 0.8f, 12.0f, z + 0.8f );
    for ( size_t i = 0; i < lanes.size(); ++i )
    {
        // A flower bed behind each lane's far end.
        const MiniHoleS &h = lanes[i];
        const Rectangle  b = h.bounds();
        const Vector3    c = { h.m_origin.x + b.x + b.width * 0.5f, ground( h.m_origin.x, h.m_origin.z + b.y + b.height + 0.9f ), h.m_origin.z + b.y + b.height + 0.9f };
        Sculpt toon;
        toon.box( c + Vector3{ 0.0f, 0.04f, 0.0f }, { 0.9f, 0.08f, 0.35f }, 0.05f, { 110, 78, 56, 255 } );
        Rng rng( 31u + static_cast<unsigned>( i ) * 7u );
        const bool  autumn = season == SeasonE::AUTUMN;   // asters and chrysanthemums
        const Color petals[4] = { autumn ? Color{ 200, 84, 60, 255 } : Color{ 236, 120, 160, 255 }, autumn ? Color{ 236, 160, 60, 255 } : Color{ 250, 214, 90, 255 },
                                  { 246, 246, 240, 255 }, { 170, 120, 220, 255 } };
        for ( int k = 0; k < 14; ++k )
        {
            const Vector3 p = c + Vector3{ rng.range( -0.8f, 0.8f ), 0.0f, rng.range( -0.28f, 0.28f ) };
            const float   hgt = rng.range( 0.16f, 0.3f );
            if ( season == SeasonE::WINTER )
            {
                // Nothing blooms: little fir sprigs with red berries, the earth between them under snow (as in the clubhouse's boxes).
                if ( k % 2 )
                    toon.ellipsoid( p + Vector3{ 0.0f, 0.07f, 0.0f }, { 0.2f, 0.045f, 0.13f }, { 240, 244, 250, 255 }, 0.05f );
                else
                {
                    toon.ellipsoid( p + Vector3{ 0.0f, hgt * 0.45f, 0.0f }, { 0.075f, hgt * 0.55f, 0.075f }, { 46, 92, 64, 255 }, 0.02f );
                    toon.ellipsoid( p + Vector3{ 0.03f, hgt + 0.02f, -0.02f }, { 0.055f, 0.03f, 0.055f }, { 240, 244, 250, 255 }, 0.02f );
                    toon.ellipsoid( p + Vector3{ -0.05f, hgt * 0.62f, -0.055f }, { 0.024f, 0.024f, 0.024f }, { 206, 44, 44, 255 }, 0.0f );
                }
                continue;
            }
            toon.ellipsoid( p + Vector3{ 0.0f, hgt * 0.5f, 0.0f }, { 0.07f, hgt * 0.5f, 0.07f }, { 70, 130, 60, 255 }, 0.03f );
            toon.ellipsoid( p + Vector3{ 0.0f, hgt + 0.02f, 0.0f }, { 0.06f, 0.045f, 0.06f }, petals[rng.below( 4 )], 0.01f );
        }
        toon.build( toonMb, 64 );
        // the lane's number post at the tee: a post with a little plate (the HUD names it)
        const float   qx = h.m_origin.x + b.x - 0.32f, qz = h.m_origin.z + h.m_tee.y + 1.2f;   // on the right, a step past the tee
        const Vector3 q = { qx, ground( qx, qz ), qz };
        wood.tube( q, q + Vector3{ 0.0f, 0.75f, 0.0f }, 0.025f, 6, TimberDark );
        wood.box( q + Vector3{ 0.0f, 0.8f, 0.0f }, { 0.12f, 0.0f, 0.0f }, { 0.0f, 0.09f, 0.0f }, { 0.0f, 0.0f, 0.015f }, { 250, 246, 236, 255 } );
        for ( int k = 0; k <= static_cast<int>( i ); ++k )   // dots for the number, as on the garden's old plates
            wood.box( q + Vector3{ -0.09f + 0.045f * ( k % 5 ), 0.84f - 0.045f * ( k / 5 ), -0.017f }, { 0.012f, 0.0f, 0.0f }, { 0.0f, 0.012f, 0.0f }, { 0.0f, 0.0f, 0.002f },
                      { 60, 110, 70, 255 } );
    }
}

/** @brief A hedge from a to b in short sculpted pieces (snow: its top is white). */
void hedgeLine( MeshBuilder &mb, const Terrain &t, Vector2 a, Vector2 b, bool snow )
{
    const float len = Vector2Distance( a, b );
    const int   n = std::max( 1, static_cast<int>( std::ceil( len / 3.0f ) ) );
    const float yaw = std::atan2( b.x - a.x, b.y - a.y );
    for ( int k = 0; k < n; ++k )
    {
        const Vector2 p = a + ( b - a ) * ( ( k + 0.5f ) / n );
        const float   l = len / n * 0.5f + 0.08f;
        Sculpt        s;
        s.box( { 0.0f, 0.34f, 0.0f }, { 0.3f, 0.36f, l }, 0.15f, { 62, 116, 58, 255 } );
        for ( int j = 0; j < 4; ++j ) s.paint( { 0.0f, 0.62f, ( j - 1.5f ) / 2.0f * l }, { 0.32f, 0.12f, 0.35f }, snow ? Color{ 238, 242, 249, 255 } : Color{ 88, 146, 72, 255 }, 0.5f );
        s.build( mb, 34, { p.x, t.heightAt( p.x, p.y ) - 0.04f, p.y }, yaw );
    }
}

}   // namespace

HoleSpecS miniGardenSpec( const CourseSpecS &c )
{
    // The garden is a lawn in front of the first tee (the hole runs away from the clubhouse, towards -z): the clubhouse
    // stands behind the tee at the garden's far end, trees round it, benches by the paths.
    HoleSpecS h = startHole( "Clubgarten", "Clubhouse garden", 4, 4711u,
                             { { 0.0f, 112.0f, 24.0f, 0.0f }, { 0.0f, 62.0f, 66.0f, 0.0f }, { 0.0f, 30.0f, 66.0f, 0.0f }, { 0.0f, -10.0f, 66.0f, 0.0f }, { 0.0f, -80.0f, 36.0f, 0.0f },
                               { 0.0f, -170.0f, 30.0f, 0.0f } },
                             22.0f );   // out of bounds close behind the tee: the clubhouse stands there, in view
    shapeGreen( h, 13.0f, 15.0f, 0.0f, 0.1f, 0.0f, { 0.0f, 0.0f }, { 0.0f, -0.01f } );
    h.m_roughness = 0.3f;
    h.m_banks = 0.0f;
    h.m_garden = true;
    h.m_decor.clear();
    for ( const TreeGroupS g : { TreeGroupS{ { -38.0f, 6.0f }, 9.0f, 5, 0.2f, 13.0f }, TreeGroupS{ { 37.0f, 26.0f }, 10.0f, 6, 0.2f, 14.0f },
                                 TreeGroupS{ { -39.0f, 46.0f }, 10.0f, 6, 0.25f, 15.0f }, TreeGroupS{ { 36.0f, 64.0f }, 9.0f, 5, 0.2f, 13.0f },
                                 TreeGroupS{ { -30.0f, -36.0f }, 12.0f, 7, 0.3f, 15.0f }, TreeGroupS{ { 31.0f, -30.0f }, 12.0f, 7, 0.3f, 15.0f } } )
        h.m_treeGroups.push_back( g );
    h.m_decor.push_back( { { 14.6f, 12.0f }, "bench", 270.0f } );
    h.m_decor.push_back( { { 14.6f, 30.0f }, "bench", 270.0f } );
    h.m_decor.push_back( { { -14.6f, 22.0f }, "bench", 90.0f } );
    h.m_decor.push_back( { { -15.5f, 52.0f }, "birdhouse", 120.0f } );
    h.m_decor.push_back( { { 19.0f, 44.0f }, "picnic", 250.0f } );
    h.m_decor.push_back( { { -22.0f, 34.0f }, "squirrels", 0.0f } );
    if ( !c.m_holes.empty() )
    {
        h.m_theme = c.m_holes[0].m_theme;
        h.m_woodConifers = c.m_holes[0].m_woodConifers;
    }
    return h;
}

MiniSceneS *miniSceneBuild( std::vector<MiniHoleS> &lanes, const Terrain &t, SeasonE season )
{
    // The lanes stand on low timber frames over the lawn: the felt 0.14 m over the highest ground under them.
    for ( MiniHoleS &h : lanes )
    {
        const Rectangle b = h.bounds();
        float           top = -1e9f;
        for ( float z = b.y; z <= b.y + b.height; z += 0.5f )
            for ( float x = b.x; x <= b.x + b.width; x += 0.5f ) top = std::max( top, t.heightAt( h.m_origin.x + x, h.m_origin.z + z ) );
        h.m_origin.y = top + 0.14f;
    }
    MiniSceneS *s = new MiniSceneS;
    MeshBuilder felt, wood, water, toonMb, hedge;
    for ( size_t i = 0; i < lanes.size(); ++i )
    {
        buildLane( lanes[i], t, felt, wood, water, toonMb );
        if ( lanes[i].m_mill ) s->m_millLane = static_cast<int>( i );
    }
    buildGarden( lanes, t, season, wood, toonMb );
    for ( const auto &seg : { std::pair<Vector2, Vector2>{ { -12.6f, -1.6f }, { -12.6f, 57.5f } }, std::pair<Vector2, Vector2>{ { 12.6f, -1.6f }, { 12.6f, 57.5f } },
                              std::pair<Vector2, Vector2>{ { -12.6f, 57.5f }, { -3.0f, 57.5f } }, std::pair<Vector2, Vector2>{ { 3.0f, 57.5f }, { 12.6f, 57.5f } } } )
        hedgeLine( hedge, t, seg.first, seg.second, season == SeasonE::WINTER );
    s->m_felt = felt.build();
    s->m_wood = wood.build();
    s->m_water = water.build();
    s->m_toon = toonMb.build();
    s->m_hedge = hedge.build();
    s->m_sails = buildSails();
    if ( s->m_millLane >= 0 )
    {
        const MiniHoleS &h = lanes[s->m_millLane];
        s->m_sailAt = MatrixTranslate( h.m_origin.x + h.m_millDoor.x, h.m_origin.y + 1.35f, h.m_origin.z + h.m_millDoor.y - 0.1f );
    }
    return s;
}

void miniSceneFree( MiniSceneS *s )
{
    if ( !s ) return;
    for ( Mesh *m : { &s->m_felt, &s->m_wood, &s->m_water, &s->m_sails, &s->m_toon, &s->m_hedge } )
        if ( m->vertexCount > 0 ) UnloadMesh( *m );
    delete s;
}

void miniSceneDraw( const MiniSceneS &s, Renderer &r, const std::vector<MiniHoleS> &lanes, float clock )
{
    Matrix sails = MatrixIdentity();
    if ( s.m_millLane >= 0 ) sails = MatrixMultiply( MatrixRotateZ( lanes[s.m_millLane].millAngle( clock ) ), s.m_sailAt );
    if ( r.inShadowPass() )
    {
        for ( const Mesh *m : { &s.m_wood, &s.m_toon, &s.m_hedge } )
            if ( m->vertexCount > 0 ) r.draw( *m, LitModeE::PLAIN );
        if ( s.m_millLane >= 0 ) r.draw( s.m_sails, LitModeE::PLAIN, sails );
        return;
    }
    r.draw( s.m_felt, LitModeE::PLAIN );
    r.draw( s.m_wood, LitModeE::PLAIN );
    if ( s.m_water.vertexCount > 0 ) r.draw( s.m_water, LitModeE::PLAIN );
    if ( s.m_millLane >= 0 ) r.draw( s.m_sails, LitModeE::PLAIN, sails );
    if ( s.m_toon.vertexCount > 0 ) s.m_list.add( s.m_toon, MatrixIdentity(), 2, 0.008f );
    if ( s.m_hedge.vertexCount > 0 ) s.m_list.add( s.m_hedge, MatrixIdentity(), 0, 0.01f );
    s.m_list.flush( r );
}

}   // namespace evergreen
