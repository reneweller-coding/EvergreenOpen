/**
 * @file Decor.cpp
 * @brief The decor registry and the furniture layer: small things in the critters' toy style (soft sculpted shapes,
 *        cel shading, a gentle outline) at the hole's decor spots (benches, bird houses, picnic blankets, footbridges
 *        that span their brook, jetties at pond banks, alpine huts) and a few by the course's landscape (a signpost
 *        at every tee; a bee hive in the orchard, hay bales on the alp, a beach chair on the links, mushrooms and
 *        pumpkins in the autumn woods, bee skeps on the heath, a wine barrel and grape crates in the vineyard). Built
 *        on the first update (the landscape comes with the context).
 * @author Rene Weller
 */
#include "Decor.h"

#include "Critters.h"
#include "MeshBuilder.h"
#include "Season.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return the registered makers */
std::vector<std::unique_ptr<DecorLayer> ( * )()> &makers()
{
    static std::vector<std::unique_ptr<DecorLayer> ( * )()> m;
    return m;
}

const Color Wood = { 176, 124, 78, 255 }, WoodDark = { 128, 88, 58, 255 }, WoodLight = { 214, 170, 118, 255 }, Roof = { 214, 96, 74, 255 };

/** @return the place is dry, open ground (not water, sand, the tee, green, fringe or out of bounds) */
bool openGround( const Terrain &t, float x, float z )
{
    const SurfaceE s = t.surfaceAt( x, z );
    if ( s == SurfaceE::WATER || s == SurfaceE::BUNKER || s == SurfaceE::TEE || s == SurfaceE::PUTTING_GREEN || s == SurfaceE::FRINGE || s == SurfaceE::OB ) return false;
    return t.waterLevelAt( x, z ) == Terrain::NoWater;
}

/** @return wet (water above the ground) */
bool wet( const Terrain &t, float x, float z )
{
    const float l = t.waterLevelAt( x, z );
    return l != Terrain::NoWater && l > t.heightAt( x, z ) + 0.02f;
}

/** @return the unit direction across the nearest brook (or towards the nearest water), or false */
bool acrossWater( const Terrain &t, Vector2 p, Vector2 &dir, float reach = 16.0f )
{
    float best = reach;
    bool  found = false;
    for ( const StreamS &s : t.hole().m_streams )
        for ( size_t i = 0; i + 1 < s.m_path.size(); ++i )
        {
            const Vector2 a = s.m_path[i], b = s.m_path[i + 1], ab = { b.x - a.x, b.y - a.y };
            const float   l2 = ab.x * ab.x + ab.y * ab.y;
            if ( l2 < 1e-6f ) continue;
            const float   u = clampf( ( ( p.x - a.x ) * ab.x + ( p.y - a.y ) * ab.y ) / l2, 0.0f, 1.0f );
            const float   d = std::hypot( a.x + ab.x * u - p.x, a.y + ab.y * u - p.y );
            if ( d < best )
            {
                best = d;
                const float l = std::sqrt( l2 );
                dir = { -ab.y / l, ab.x / l };   // across the flow
                found = true;
            }
        }
    if ( found ) return true;
    // a pond: towards the nearest water
    for ( float r = 1.0f; r < reach; r += 1.0f )
        for ( int k = 0; k < 16; ++k )
        {
            const float a = k * Pi / 8.0f;
            if ( wet( t, p.x + std::sin( a ) * r, p.y + std::cos( a ) * r ) )
            {
                dir = { std::sin( a ), std::cos( a ) };
                return true;
            }
        }
    return false;
}

/** @brief The tee's frame: where it is, the way down the hole, the player's left. */
struct TeeFrameS
{
    Vector3 m_tee;
    Vector2 m_fwd, m_left;
    float   m_half;   ///< the fairway's half width near the tee
};

TeeFrameS teeFrame( const Terrain &t )
{
    TeeFrameS     f;
    f.m_tee = t.tee();
    const Vector2 a = t.centreAt( 30.0f );
    Vector2       d = { a.x - f.m_tee.x, a.y - f.m_tee.z };
    const float   l = std::max( std::hypot( d.x, d.y ), 0.01f );
    f.m_fwd = { d.x / l, d.y / l };
    f.m_left = { f.m_fwd.y, -f.m_fwd.x };   // +x is the player's left when looking down +z
    const auto &line = t.centreLine();
    f.m_half = line.empty() ? 6.0f : std::max( line[std::min( line.size() - 1, static_cast<size_t>( 10 ) )].m_width * 0.5f, 4.0f );
    return f;
}

/** @return a free open place near the tee: `along` ahead, `side` metres to the left (negative: right), searched outwards */
bool nearTee( const Terrain &t, float along, float side, Vector3 &out )
{
    const TeeFrameS f = teeFrame( t );
    for ( int k = 0; k < 24; ++k )
    {
        const float a = along + ( k % 4 ) * 2.0f, s = side + ( side >= 0.0f ? 1.0f : -1.0f ) * ( k / 4 ) * 1.5f;
        const float x = f.m_tee.x + f.m_fwd.x * a + f.m_left.x * s, z = f.m_tee.z + f.m_fwd.y * a + f.m_left.y * s;
        bool ok = true;
        for ( int j = 0; j < 5 && ok; ++j ) ok = openGround( t, x + ( j == 1 ? 1.0f : j == 2 ? -1.0f : 0.0f ), z + ( j == 3 ? 1.0f : j == 4 ? -1.0f : 0.0f ) );
        if ( !ok || t.fairwayEdgeAt( x, z ) < 1.0f ) continue;
        out = { x, t.heightAt( x, z ), z };
        return true;
    }
    return false;
}

}   // namespace

bool beehivePlace( const Terrain &t, Vector3 &out )
{
    // beside the first bench or picnic of the hole, else on the tee's left
    for ( const DecorSpotS &s : t.hole().m_decor )
        if ( s.m_kind == "bench" || s.m_kind == "picnic" )
            for ( float r : { 2.5f, 3.5f, 4.5f } )
                for ( int k = 0; k < 8; ++k )
                {
                    const float x = s.m_pos.x + std::sin( k * 0.785f ) * r, z = s.m_pos.y + std::cos( k * 0.785f ) * r;
                    if ( openGround( t, x, z ) && t.fairwayEdgeAt( x, z ) > 2.0f )
                    {
                        out = { x, t.heightAt( x, z ), z };
                        return true;
                    }
                }
    return nearTee( t, 14.0f, teeFrame( t ).m_half + 7.0f, out );
}

bool decorNearTee( const Terrain &t, float along, float outside, bool left, Vector3 &out )
{
    return nearTee( t, along, ( left ? 1.0f : -1.0f ) * ( teeFrame( t ).m_half + outside ), out );
}

BridgeS bridgeAt( const Terrain &t, const DecorSpotS &s )
{
    BridgeS b;
    b.m_dir = { std::sin( s.m_angle * DegToRad ), std::cos( s.m_angle * DegToRad ) };
    acrossWater( t, s.m_pos, b.m_dir );   // the direction from the water, not the spot's angle
    // centre it on the water and reach dry ground both ways: the wet stretch along its direction through the spot
    float first = 1e9f, last = -1e9f;
    for ( float u = -14.0f; u <= 14.0f; u += 0.25f )
        if ( wet( t, s.m_pos.x + b.m_dir.x * u, s.m_pos.y + b.m_dir.y * u ) ) first = std::min( first, u ), last = std::max( last, u );
    if ( first > last ) first = -2.0f, last = 2.0f;
    const float lo = first - 1.6f, hi = last + 1.6f, mid = ( lo + hi ) * 0.5f;
    b.m_len = clampf( hi - lo, 5.0f, 16.0f );
    b.m_centre = { s.m_pos.x + b.m_dir.x * mid, s.m_pos.y + b.m_dir.y * mid };
    b.m_e0 = t.heightAt( b.m_centre.x - b.m_dir.x * b.m_len * 0.5f, b.m_centre.y - b.m_dir.y * b.m_len * 0.5f );
    b.m_e1 = t.heightAt( b.m_centre.x + b.m_dir.x * b.m_len * 0.5f, b.m_centre.y + b.m_dir.y * b.m_len * 0.5f );
    return b;
}

JettyS jettyAt( const Terrain &t, const DecorSpotS &s )
{
    JettyS  j;
    Vector2 dir;
    if ( !acrossWater( t, s.m_pos, dir, 20.0f ) ) return j;
    // start on the bank where the water begins
    Vector2 b = s.m_pos;
    for ( float u = 0.0f; u < 20.0f; u += 0.25f )
        if ( wet( t, s.m_pos.x + dir.x * u, s.m_pos.y + dir.y * u ) )
        {
            b = { s.m_pos.x + dir.x * ( u - 1.4f ), s.m_pos.y + dir.y * ( u - 1.4f ) };
            break;
        }
    j.m_level = t.heightAt( b.x, b.y );
    for ( float u = 1.5f; u < 8.0f; u += 0.5f )
        if ( const float l = t.waterLevelAt( b.x + dir.x * u, b.y + dir.y * u ); l != Terrain::NoWater )
        {
            j.m_level = l;
            break;
        }
    j.m_ok = true;
    j.m_bank = b;
    j.m_dir = dir;
    j.m_deck = std::max( j.m_level + 0.28f, t.heightAt( b.x, b.y ) + 0.08f );
    return j;
}

namespace
{

/** @brief The furniture of a hole. */
class FurnitureLayer : public DecorLayer
{
public:
    void loadHole( const Terrain &t ) override
    {
        unloadHole();
        m_terrain = &t;
    }

    void unloadHole() override
    {
        for ( Mesh *m : { &m_soft, &m_hard } )
            if ( m->vertexCount > 0 ) UnloadMesh( *m );
        m_soft = m_hard = {};
        m_built = false;
        m_things.clear();
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        (void)dt;
        if ( m_built || !m_terrain ) return;
        ThemeE theme = ctx.m_theme;
        if ( const char *th = std::getenv( "EVERGREEN_CRITTER_THEME" ) ) theme = static_cast<ThemeE>( std::clamp( std::atoi( th ), 0, 7 ) );
        build( *m_terrain, theme, ctx.m_graphics );
        m_built = true;
    }

    void draw( Renderer &r ) const override
    {
        if ( r.inShadowPass() )
        {
            r.draw( m_soft, LitModeE::PLAIN );
            r.draw( m_hard, LitModeE::PLAIN );
            return;
        }
        if ( m_soft.vertexCount > 0 ) m_toon.add( m_soft, MatrixIdentity(), 2, 0.01f );
        if ( m_hard.vertexCount > 0 ) m_toon.add( m_hard, MatrixIdentity(), 2, 0.0f );
        m_toon.flush( r );
    }

    bool cameraShot( Vector3 &pos, Vector3 &target ) const override
    {
        // --critter-closeup decor:KIND: a look at the first thing of that kind
        float              ang = 0.0f;
        const std::string &k = critterCloseupKind( &ang );
        if ( k.rfind( "decor:", 0 ) != 0 ) return false;
        for ( const ThingS &t : m_things )
            if ( k.compare( 6, std::string::npos, t.m_kind ) == 0 )
            {
                const float a = ang * DegToRad, d = t.m_size * 2.2f + 1.0f;
                target = t.m_pos + Vector3{ 0.0f, t.m_size * 0.4f, 0.0f };
                pos = target + Vector3{ std::sin( a ) * d, d * 0.35f, std::cos( a ) * d };
                return true;
            }
        return false;
    }

    ~FurnitureLayer() override { unloadHole(); }

private:
    /** @brief A thing put down (for the close-up). */
    struct ThingS
    {
        std::string m_kind;
        Vector3     m_pos;
        float       m_size;
    };
    mutable std::vector<ThingS> m_things;
    const Terrain   *m_terrain = nullptr;
    Mesh             m_soft = {}, m_hard = {};
    bool             m_built = false;
    mutable ToonList m_toon;

    /** @brief A box along a frame (side, up, forward), for the long wooden things. */
    static void plank( MeshBuilder &mb, Vector3 c, Vector3 side, Vector3 up, Vector3 fwd, Color col ) { mb.box( c, side, up, fwd, col ); }

    void build( const Terrain &t, ThemeE theme, int graphics )
    {
        MeshBuilder soft, hard;
        for ( const DecorSpotS &s : t.hole().m_decor )
        {
            const float   a = s.m_angle * DegToRad;
            const Vector3 p = { s.m_pos.x, t.heightAt( s.m_pos.x, s.m_pos.y ), s.m_pos.y };
            if ( s.m_kind != "pond_bank" ) m_things.push_back( { s.m_kind, p, s.m_kind == "hut" ? 3.0f : s.m_kind == "bridge" ? 4.0f : 1.0f } );
            if ( s.m_kind == "bench" ) bench( soft, p, a );
            else if ( s.m_kind == "birdhouse" ) birdhouse( soft, p, a );
            else if ( s.m_kind == "picnic" ) picnic( soft, hard, p, a );
            else if ( s.m_kind == "bridge" ) bridge( t, soft, hard, s );
            else if ( s.m_kind == "pond_bank" || s.m_kind == "jetty" ) jetty( t, soft, hard, s );
            else if ( s.m_kind == "hut" ) hut( t, soft, hard, p, a, theme );
        }
        Vector3 q;
        // a signpost beside every tee, in view of the aiming camera
        if ( nearTee( t, 6.0f, teeFrame( t ).m_half + 1.5f, q ) ) m_things.push_back( { "signpost", q, 1.0f } ), signpost( soft, q, std::atan2( -teeFrame( t ).m_fwd.x, -teeFrame( t ).m_fwd.y ) );
        Rng rng( t.hole().m_seed * 7919u + 3u );
        switch ( theme )
        {
        case ThemeE::ORCHARD:
            if ( beehivePlace( t, q ) ) m_things.push_back( { "beehive", q, 0.6f } ), beehive( soft, q, rng.range( -Pi, Pi ) );
            break;
        case ThemeE::HEATH:
            // The heath beekeeper's skeps: three in a row on a plank (the bees fly round them, Critters.cpp).
            if ( beehivePlace( t, q ) )
            {
                const float   an = rng.range( -Pi, Pi );
                const Vector3 side = { std::cos( an ), 0.0f, -std::sin( an ) };
                m_things.push_back( { "beehive", q, 0.6f } );
                for ( int k = -1; k <= 1; ++k )
                {
                    const Vector3 at = q + side * ( 0.75f * k );
                    beehive( soft, { at.x, t.heightAt( at.x, at.z ), at.z }, an );
                }
            }
            break;
        case ThemeE::VINEYARD:
            // The vintage by the tee: a wine barrel, and in autumn crates full of grapes.
            if ( nearTee( t, 9.0f, teeFrame( t ).m_half + 2.5f, q ) )
            {
                m_things.push_back( { "harvest", q, 0.8f } );
                harvest( soft, q, rng.range( -Pi, Pi ), activeSeason() == SeasonE::AUTUMN );
            }
            break;
        case ThemeE::ALPINE:
            for ( int k = 0; k < ( graphics > 0 ? 3 : 1 ); ++k )
                if ( nearTee( t, 18.0f + 22.0f * k, ( k % 2 ? -1.0f : 1.0f ) * ( teeFrame( t ).m_half + 9.0f + 3.0f * k ), q ) ) m_things.push_back( { "haybale", q, 1.0f } ), hayBale( soft, q, rng.range( -Pi, Pi ) );
            break;
        case ThemeE::LINKS:
            if ( nearTee( t, 12.0f, -( teeFrame( t ).m_half + 4.0f ), q ) ) m_things.push_back( { "strandkorb", q, 1.2f } ), strandkorb( soft, q, std::atan2( t.tee().x - q.x, t.tee().z - q.z ) - 0.5f );   // open towards the tee
            break;
        case ThemeE::AUTUMN:
        {
            if ( nearTee( t, 8.0f, -( teeFrame( t ).m_half + 2.5f ), q ) ) m_things.push_back( { "pumpkins", q, 0.6f } ), pumpkins( soft, q, rng );
            int n = 0;
            for ( const TreeS &tr : t.trees() )
            {
                if ( n >= ( graphics > 0 ? 5 : 2 ) ) break;
                if ( tr.m_conifer || t.fairwayEdgeAt( tr.m_pos.x, tr.m_pos.z ) > 14.0f || t.alongAt( tr.m_pos.x, tr.m_pos.z ) > 90.0f + 60.0f * n ) continue;
                const float an = rng.range( 0.0f, 2.0f * Pi );
                const float x = tr.m_pos.x + std::sin( an ) * ( tr.m_trunk + 0.5f ), z = tr.m_pos.z + std::cos( an ) * ( tr.m_trunk + 0.5f );
                if ( !openGround( t, x, z ) ) continue;
                mushrooms( soft, { x, t.heightAt( x, z ), z }, rng );
                m_things.push_back( { "mushrooms", { x, t.heightAt( x, z ), z }, 0.4f } );
                ++n;
            }
            break;
        }
        default: break;
        }
        m_soft = soft.empty() ? Mesh{} : soft.build();
        m_hard = hard.empty() ? Mesh{} : hard.build();
    }

    // ---- the things ----

    static void bench( MeshBuilder &mb, Vector3 p, float a )
    {
        Sculpt s;
        for ( int k = 0; k < 3; ++k ) s.box( { 0.0f, 0.455f, -0.12f + 0.12f * k }, { 0.9f, 0.025f, 0.05f }, 0.02f, k == 1 ? WoodLight : Wood );
        for ( int k = 0; k < 2; ++k ) s.box( { 0.0f, 0.7f + 0.13f * k, -0.24f }, { 0.9f, 0.05f, 0.022f }, 0.02f, Wood, 0.0f, { -0.12f, 0.0f, 0.0f } );
        for ( float x : { -0.75f, 0.75f } )
        {
            s.box( { x, 0.22f, 0.08f }, { 0.04f, 0.22f, 0.04f }, 0.015f, WoodDark );
            s.box( { x, 0.4f, -0.2f }, { 0.04f, 0.4f, 0.04f }, 0.015f, WoodDark, 0.0f, { -0.12f, 0.0f, 0.0f } );
        }
        s.build( mb, 64, p, a );
    }

    static void birdhouse( MeshBuilder &mb, Vector3 p, float a )
    {
        Sculpt s;
        s.cone( {}, { 0.0f, 1.95f, 0.0f }, 0.05f, 0.04f, WoodDark, 0.0f );
        s.box( { 0.0f, 2.12f, 0.0f }, { 0.15f, 0.17f, 0.15f }, 0.03f, { 240, 214, 160, 255 } );
        for ( float sd : { 1.0f, -1.0f } ) s.box( { sd * 0.11f, 2.36f, 0.0f }, { 0.14f, 0.02f, 0.2f }, 0.015f, Roof, 0.004f, { 0.0f, 0.0f, sd * 0.7f } );
        s.carve( { 0.0f, 2.15f, 0.15f }, { 0.045f, 0.045f, 0.05f }, 0.005f );
        s.paint( { 0.0f, 2.15f, 0.14f }, { 0.06f, 0.06f, 0.04f }, { 60, 40, 30, 255 }, 0.3f );
        s.cone( { 0.0f, 2.06f, 0.14f }, { 0.0f, 2.06f, 0.22f }, 0.012f, 0.01f, WoodDark, 0.004f );
        s.build( mb, 70, p, a );
    }

    static void picnic( MeshBuilder &soft, MeshBuilder &hard, Vector3 p, float a )
    {
        const Vector3 f = { std::sin( a ), 0.0f, std::cos( a ) }, side = { std::cos( a ), 0.0f, -std::sin( a ) }, up = { 0, 1, 0 };
        for ( int i = 0; i < 4; ++i )
            for ( int j = 0; j < 4; ++j )
            {
                const Color   c = ( i + j ) % 2 ? Color{ 246, 240, 230, 255 } : Color{ 226, 92, 84, 255 };
                const Vector3 o = p + up * 0.03f + side * ( ( i - 2 ) * 0.4f ) + f * ( ( j - 2 ) * 0.4f );
                hard.quad( o, o + f * 0.4f, o + f * 0.4f + side * 0.4f, o + side * 0.4f, c );
            }
        Sculpt s;   // a basket with a handle and an apple
        s.box( { 0.32f, 0.12f, 0.1f }, { 0.18f, 0.1f, 0.12f }, 0.04f, { 206, 160, 96, 255 } );
        s.carve( { 0.32f, 0.22f, 0.1f }, { 0.15f, 0.05f, 0.09f }, 0.02f );
        s.tube( { 0.16f, 0.2f, 0.1f }, { 0.32f, 0.42f, 0.1f }, { 0.48f, 0.2f, 0.1f }, 0.015f, 0.015f, 0.0f, { 176, 126, 70, 255 }, { 176, 126, 70, 255 }, 8, 0.01f );
        s.ellipsoid( { -0.3f, 0.07f, -0.2f }, { 0.05f, 0.045f, 0.05f }, { 230, 60, 50, 255 }, 0.0f );
        s.build( soft, 50, p + up * 0.03f, a );
    }

    /** @brief A footbridge across its brook (the direction from the water, not the spot's angle), ends on the banks. */
    void bridge( const Terrain &t, MeshBuilder &soft, MeshBuilder &hard, const DecorSpotS &s ) const
    {
        const BridgeS br = bridgeAt( t, s );
        const Vector2 dir = br.m_dir, c = br.m_centre;
        const float   len = br.m_len;
        const Vector3 f = { dir.x, 0.0f, dir.y }, side = { dir.y, 0.0f, -dir.x }, up = { 0, 1, 0 };
        auto          deckY = [&]( float k ) { return br.deck( k ); };
        int i = 0;
        for ( float k = -len * 0.5f; k < len * 0.5f; k += 0.32f, ++i )
        {
            const Vector3 q = { c.x + f.x * k, deckY( k ), c.y + f.z * k };
            plank( hard, q, f * 0.14f, up * 0.04f, side * 0.75f, i % 2 ? Wood : WoodLight );
        }
        // the rails: posts and a soft rail
        for ( float sd : { -0.72f, 0.72f } )
        {
            for ( float k = -len * 0.5f + 0.2f; k <= len * 0.5f - 0.1f; k += 1.6f )
            {
                const Vector3 q = Vector3{ c.x + f.x * k, deckY( k ), c.y + f.z * k } + side * sd;
                Sculpt        ps;
                ps.box( { 0.0f, 0.45f, 0.0f }, { 0.045f, 0.45f, 0.045f }, 0.02f, WoodDark );
                ps.build( soft, 24, q );
            }
            for ( float k = -len * 0.5f + 0.2f; k < len * 0.5f - 0.2f; k += 0.5f )
            {
                const float   k2 = std::min( k + 0.5f, len * 0.5f - 0.1f );
                const Vector3 a = Vector3{ c.x + f.x * k, deckY( k ) + 0.88f, c.y + f.z * k } + side * sd;
                const Vector3 b = Vector3{ c.x + f.x * k2, deckY( k2 ) + 0.88f, c.y + f.z * k2 } + side * sd;
                hard.tube( a, b, 0.035f, 6, Wood );
            }
        }
    }

    /** @brief A little jetty from the bank out over the pond. */
    void jetty( const Terrain &t, MeshBuilder &soft, MeshBuilder &hard, const DecorSpotS &s ) const
    {
        const JettyS j = jettyAt( t, s );
        if ( !j.m_ok ) return;
        const Vector2 b = j.m_bank, dir = j.m_dir;
        const float   level = j.m_level, deck = j.m_deck;
        const Vector3 f = { dir.x, 0.0f, dir.y }, side = { dir.y, 0.0f, -dir.x }, up = { 0, 1, 0 };
        const float   len = j.m_len;
        m_things.push_back( { "jetty", { b.x + dir.x * 2.5f, deck, b.y + dir.y * 2.5f }, 2.0f } );
        int           i = 0;
        for ( float k = 0.0f; k < len; k += 0.3f, ++i ) plank( hard, Vector3{ b.x, deck, b.y } + f * k, f * 0.13f, up * 0.035f, side * 0.6f, i % 2 ? Wood : WoodLight );
        for ( float k : { 0.6f, 2.8f, len - 0.1f } )
            for ( float sd : { -0.55f, 0.55f } )
            {
                const Vector3 q = Vector3{ b.x, 0.0f, b.y } + f * k + side * sd;
                const float   g = std::min( t.heightAt( q.x, q.z ), level - 0.4f );
                Sculpt        ps;
                ps.cone( { 0.0f, g - deck, 0.0f }, { 0.0f, 0.25f, 0.0f }, 0.06f, 0.055f, WoodDark, 0.0f );
                ps.build( soft, 40, { q.x, deck, q.z } );
            }
    }

    /** @brief An alpine hut: log walls on a stone base, a wide shingled roof, a door, a window with a flower box. */
    static void hut( const Terrain &t, MeshBuilder &soft, MeshBuilder &hard, Vector3 p, float a, ThemeE theme )
    {
        (void)hard;
        // The heath's shepherd's hut: red brick under a thick thatch; the vineyard's: a whitewashed stone hut with tiles.
        const bool  heath = theme == ThemeE::HEATH, vines = theme == ThemeE::VINEYARD;
        const Color roof = heath ? Color{ 150, 128, 88, 255 } : vines ? Color{ 188, 90, 62, 255 } : Color{ 160, 92, 70, 255 };
        const Color rows = heath ? Color{ 126, 106, 72, 255 } : vines ? Color{ 160, 72, 50, 255 } : Color{ 128, 70, 54, 255 };
        const Color walls = heath ? Color{ 172, 88, 64, 255 } : vines ? Color{ 236, 228, 210, 255 } : Wood;
        const Color seams = heath ? Color{ 110, 80, 60, 255 } : vines ? Color{ 200, 192, 176, 255 } : WoodDark;
        const Vector3 f = { std::sin( a ), 0.0f, std::cos( a ) }, side = { std::cos( a ), 0.0f, -std::sin( a ) };
        float         g = p.y;
        for ( float sx : { -1.8f, 1.8f } )
            for ( float sz : { -1.4f, 1.4f } ) g = std::min( g, t.heightAt( p.x + side.x * sx + f.x * sz, p.z + side.z * sx + f.z * sz ) );
        const float ry = 2.4f;
        Sculpt      s;
        // the roof first: a turned box (a diamond prism) whose lower half is cut away, wide eaves all round
        s.box( { 0.0f, ry, 0.0f }, { 2.15f, 1.25f, 1.25f }, 0.06f, roof, 0.0f, { 0.785f, 0.0f, 0.0f } );
        s.carveBox( { 0.0f, ry - 2.0f, 0.0f }, { 3.0f, 2.0f, 3.0f } );
        for ( int k = 0; k < 6; ++k ) s.paint( { 0.0f, ry + 0.15f + 0.26f * k, 0.0f }, { 2.3f, 0.03f, 2.0f }, rows, 0.4f );   // shingle rows
        for ( float sx : { -2.15f, 2.15f } ) s.paint( { sx, ry + 0.6f, 0.0f }, { 0.1f, 0.9f, 1.4f }, WoodDark, 0.3f );   // the gable ends
        // the stone base and the log walls under it
        s.box( { 0.0f, 0.2f, 0.0f }, { 1.9f, 0.3f, 1.5f }, 0.08f, { 170, 164, 156, 255 } );
        s.box( { 0.0f, 0.4f + ( ry - 0.4f ) * 0.5f, 0.0f }, { 1.75f, ( ry - 0.4f ) * 0.5f + 0.05f, 1.35f }, 0.06f, walls );
        for ( int k = 0; k < 7; ++k ) s.paint( { 0.0f, 0.55f + 0.25f * k, 0.0f }, { 2.0f, 0.045f, 1.6f }, seams, 0.4f );   // the logs' (bricks', stones') seams
        // the door, a window with shutters and a flower box
        s.box( { 0.6f, 1.05f, 1.36f }, { 0.4f, 0.62f, 0.06f }, 0.04f, { 150, 96, 60, 255 } );
        s.ellipsoid( { 0.85f, 1.05f, 1.44f }, { 0.035f, 0.035f, 0.035f }, { 230, 200, 100, 255 }, 0.0f );
        s.box( { -0.8f, 1.5f, 1.36f }, { 0.34f, 0.3f, 0.05f }, 0.03f, { 250, 240, 214, 255 } );
        s.box( { -0.8f, 1.5f, 1.39f }, { 0.27f, 0.23f, 0.04f }, 0.02f, { 130, 176, 214, 255 } );
        for ( float sx : { -1.22f, -0.38f } ) s.box( { sx, 1.5f, 1.38f }, { 0.08f, 0.3f, 0.04f }, 0.02f, { 90, 140, 90, 255 } );
        s.box( { -0.8f, 1.12f, 1.48f }, { 0.4f, 0.08f, 0.1f }, 0.03f, { 150, 96, 60, 255 } );
        for ( int k = 0; k < 5; ++k ) s.ellipsoid( { -1.1f + 0.15f * k, 1.24f, 1.5f }, { 0.08f, 0.07f, 0.08f }, k % 2 ? Color{ 240, 70, 80, 255 } : Color{ 255, 120, 150, 255 }, 0.02f );
        s.build( soft, 96, { p.x, g, p.z }, a );
    }

    static void signpost( MeshBuilder &mb, Vector3 p, float a )
    {
        Sculpt s;
        s.cone( {}, { 0.0f, 1.55f, 0.0f }, 0.05f, 0.045f, WoodDark, 0.0f );
        s.box( { 0.0f, 1.62f, 0.0f }, { 0.08f, 0.03f, 0.08f }, 0.02f, Roof );
        // two arrow boards, cream with a coloured tip
        for ( int k = 0; k < 2; ++k )
        {
            const float sd = k == 0 ? 1.0f : -1.0f, y = 1.35f - 0.25f * k;
            s.box( { sd * 0.25f, y, 0.0f }, { 0.25f, 0.07f, 0.02f }, 0.015f, { 248, 236, 206, 255 }, 0.0f, { 0.0f, k * 0.5f, 0.0f } );
            s.paint( { sd * 0.45f, y, 0.0f }, { 0.08f, 0.1f, 0.1f }, k == 0 ? Color{ 90, 160, 90, 255 } : Color{ 220, 100, 80, 255 }, 0.3f );
        }
        s.build( mb, 60, p, a );
    }

    static void beehive( MeshBuilder &mb, Vector3 p, float a )
    {
        Sculpt s;   // a straw skep on a little stand
        s.box( { 0.0f, 0.3f, 0.0f }, { 0.3f, 0.03f, 0.3f }, 0.015f, Wood );
        for ( float x : { -0.22f, 0.22f } )
            for ( float z : { -0.22f, 0.22f } ) s.box( { x, 0.14f, z }, { 0.03f, 0.15f, 0.03f }, 0.01f, WoodDark );
        for ( int k = 0; k < 5; ++k )
        {
            const float r = 0.24f - 0.035f * k;
            s.ellipsoid( { 0.0f, 0.4f + 0.085f * k, 0.0f }, { r, 0.06f, r }, k % 2 ? Color{ 236, 190, 96, 255 } : Color{ 220, 170, 80, 255 }, 0.03f );
        }
        s.ellipsoid( { 0.0f, 0.8f, 0.0f }, { 0.07f, 0.05f, 0.07f }, { 236, 190, 96, 255 }, 0.04f );
        s.carve( { 0.0f, 0.38f, 0.22f }, { 0.06f, 0.04f, 0.06f }, 0.01f );
        s.paint( { 0.0f, 0.38f, 0.21f }, { 0.07f, 0.05f, 0.05f }, { 70, 46, 30, 255 }, 0.3f );
        s.build( mb, 50, p, a );
    }

    static void harvest( MeshBuilder &mb, Vector3 p, float a, bool grapes )
    {
        Sculpt s;   // a wine barrel on its side on a cradle; in autumn two crates of grapes beside it
        const Color oak = { 168, 112, 66, 255 }, hoop = { 70, 66, 64, 255 };
        s.box( { 0.0f, 0.42f, 0.0f }, { 0.38f, 0.34f, 0.5f }, 0.3f, oak );
        for ( float z : { -0.36f, -0.12f, 0.12f, 0.36f } ) s.paint( { 0.0f, 0.42f, z }, { 0.45f, 0.42f, 0.025f }, hoop, 0.2f );
        for ( float z : { -0.3f, 0.3f } ) s.box( { 0.0f, 0.08f, z }, { 0.36f, 0.08f, 0.05f }, 0.02f, WoodDark );
        if ( grapes )
            for ( int k = 0; k < 2; ++k )
            {
                const float x = 0.75f + 0.05f * k, z = -0.3f + 0.6f * k, y = 0.0f;
                s.box( { x, y + 0.14f, z }, { 0.22f, 0.14f, 0.16f }, 0.02f, WoodLight );
                s.carve( { x, y + 0.27f, z }, { 0.19f, 0.06f, 0.13f }, 0.01f );
                for ( int j = 0; j < 6; ++j )
                    s.ellipsoid( { x - 0.12f + 0.05f * j, y + 0.29f, z + ( j % 2 ? 0.05f : -0.05f ) }, { 0.06f, 0.05f, 0.06f }, j % 3 ? Color{ 92, 50, 104, 255 } : Color{ 120, 70, 128, 255 }, 0.02f );
            }
        s.build( mb, 50, p, a );
    }

    static void hayBale( MeshBuilder &mb, Vector3 p, float a )
    {
        Sculpt s;   // a round bale on its side, with a cut face
        s.box( { 0.0f, 0.55f, 0.0f }, { 0.6f, 0.55f, 0.55f }, 0.25f, { 236, 196, 92, 255 }, 0.0f );
        for ( float x : { -0.56f, 0.56f } ) s.paint( { x, 0.55f, 0.0f }, { 0.08f, 0.45f, 0.45f }, { 214, 176, 90, 255 }, 0.4f );
        for ( float x : { -0.2f, 0.2f } ) s.paint( { x, 0.55f, 0.0f }, { 0.03f, 0.6f, 0.6f }, { 200, 160, 80, 255 }, 0.3f );
        s.build( mb, 40, p + Vector3{ 0.0f, -0.05f, 0.0f }, a );
    }

    static void strandkorb( MeshBuilder &mb, Vector3 p, float a )
    {
        Sculpt s;   // the hooded wicker beach chair: a wicker base, a rounded hood, blue and white stripes inside, a seat cushion
        const Color wick = { 214, 184, 128, 255 }, blue = { 70, 130, 210, 255 }, white = { 250, 250, 246, 255 };
        s.box( { 0.0f, 0.27f, 0.0f }, { 0.68f, 0.27f, 0.45f }, 0.08f, wick );
        s.box( { 0.0f, 1.0f, -0.1f }, { 0.68f, 0.62f, 0.38f }, 0.26f, wick, 0.05f );
        s.carve( { 0.0f, 0.95f, 0.22f }, { 0.56f, 0.52f, 0.45f }, 0.04f );
        s.box( { 0.0f, 0.57f, 0.08f }, { 0.55f, 0.07f, 0.33f }, 0.05f, white, 0.02f );
        for ( int k = -3; k <= 3; ++k ) s.paint( { 0.16f * k, 1.0f, 0.0f }, { 0.045f, 0.6f, 0.34f }, k % 2 ? white : blue, 0.2f );
        for ( int k = 0; k < 6; ++k ) s.paint( { 0.0f, 0.12f + 0.1f * k, 0.46f }, { 0.75f, 0.015f, 0.05f }, scaleColor( wick, 0.8f ), 0.3f );   // the wicker's weave
        s.build( mb, 64, p, a );
    }

    static void pumpkins( MeshBuilder &mb, Vector3 p, Rng &rng )
    {
        Sculpt s;
        for ( int k = 0; k < 3; ++k )
        {
            const float r = 0.22f - 0.05f * k, x = 0.45f * k - 0.4f, z = 0.25f * ( k % 2 );
            for ( int j = 0; j < 6; ++j ) s.ellipsoid( { x + std::sin( j * 1.047f ) * r * 0.45f, r * 0.75f, z + std::cos( j * 1.047f ) * r * 0.45f }, { r * 0.6f, r * 0.75f, r * 0.6f }, { 246, 140, 40, 255 }, r * 0.25f );
            s.cone( { x, r * 1.4f, z }, { x + 0.03f, r * 1.4f + 0.09f, z }, 0.025f, 0.018f, { 110, 130, 60, 255 }, 0.01f );
        }
        s.build( mb, 50, p, rng.range( -Pi, Pi ) );
    }

    static void mushrooms( MeshBuilder &mb, Vector3 p, Rng &rng )
    {
        Sculpt s;   // a little group of toadstools, red with white dots
        const int n = 2 + rng.below( 3 );
        for ( int k = 0; k < n; ++k )
        {
            const float x = rng.range( -0.25f, 0.25f ), z = rng.range( -0.25f, 0.25f ), h = rng.range( 0.1f, 0.22f ), r = h * 0.6f;
            s.cone( { x, 0.0f, z }, { x, h, z }, r * 0.35f, r * 0.3f, { 250, 244, 228, 255 }, 0.0f );
            s.ellipsoid( { x, h, z }, { r, r * 0.55f, r }, { 226, 60, 50, 255 }, 0.01f );
            for ( int j = 0; j < 4; ++j ) s.paint( { x + std::sin( j * 1.6f ) * r * 0.5f, h + r * 0.4f, z + std::cos( j * 1.6f ) * r * 0.5f }, { r * 0.15f, r * 0.15f, r * 0.15f }, WHITE, 0.3f );
        }
        s.build( mb, 40, p, 0.0f );
    }
};

const DecorRegistrarS g_furniture( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<FurnitureLayer>(); } );

}   // namespace

DecorRegistrarS::DecorRegistrarS( std::unique_ptr<DecorLayer> ( *make )() )
{
    makers().push_back( make );
}

std::vector<std::unique_ptr<DecorLayer>> makeDecorLayers()
{
    std::vector<std::unique_ptr<DecorLayer>> v;
    for ( auto make : makers() ) v.push_back( make() );
    return v;
}

}   // namespace evergreen
