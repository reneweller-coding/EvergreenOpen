/**
 * @file Night.cpp
 * @brief The lanterns (a decor layer of the evening round) and the night's glows.
 * @author Rene Weller
 */
#include "Night.h"

#include "Decor.h"
#include "MathUtil.h"
#include "MeshBuilder.h"
#include "Platform.h"
#include "Renderer.h"
#include "Weather.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return a lantern may stand there */
bool freeGround( const Terrain &t, float x, float z )
{
    for ( int k = 0; k < 5; ++k )
    {
        const float    ox = k == 1 ? 0.8f : k == 2 ? -0.8f : 0.0f, oz = k == 3 ? 0.8f : k == 4 ? -0.8f : 0.0f;
        const SurfaceE s = t.surfaceAt( x + ox, z + oz );
        if ( s == SurfaceE::TEE || s == SurfaceE::FAIRWAY || s == SurfaceE::PUTTING_GREEN || s == SurfaceE::FRINGE ||
             s == SurfaceE::BUNKER || s == SurfaceE::WATER )
            return false;
    }
    return true;
}

/** @brief Adds a spot if the ground is free and no other lantern is near. */
void place( const Terrain &t, std::vector<Vector3> &out, Vector2 p, int count )
{
    if ( static_cast<int>( out.size() ) >= count || !freeGround( t, p.x, p.y ) ) return;
    for ( const Vector3 &q : out )
        if ( std::hypot( q.x - p.x, q.z - p.y ) < 9.0f ) return;
    out.push_back( { p.x, t.heightAt( p.x, p.y ), p.y } );
}

}   // namespace

std::vector<Vector3> nightLanternSpots( const Terrain &terrain, int count )
{
    std::vector<Vector3> out;
    const HoleSpecS     &h = terrain.hole();
    const Vector3        pin = terrain.pin(), tee = terrain.tee();
    // Behind the green first (they frame it in the dark): out from the green's centre until the ground is free.
    const Vector2 c = h.m_green.m_centre;
    Vector2       away = { c.x - tee.x, c.y - tee.z };
    const float   al = std::hypot( away.x, away.y );
    away = al > 0.1f ? Vector2{ away.x / al, away.y / al } : Vector2{ 0.0f, 1.0f };
    const float base = std::atan2( away.y, away.x );
    for ( float off : { -1.0f, 0.0f, 1.0f, -2.0f, 2.0f } )
        for ( float r = 6.0f; r < 34.0f; r += 1.5f )
        {
            const Vector2 p = { pin.x + std::cos( base + off * 0.75f ) * r, pin.z + std::sin( base + off * 0.75f ) * r };
            if ( freeGround( terrain, p.x, p.y ) )
            {
                place( terrain, out, p, std::min( count, 4 ) );
                break;
            }
        }
    // Along the path, on alternating sides; a hole without one gets its lanterns beside the fairway.
    float walked = 9.0f;
    int   side = 1;
    for ( size_t i = 1; i < h.m_path.size(); ++i )
    {
        const Vector2 a = h.m_path[i - 1], b = h.m_path[i];
        const float   len = std::hypot( b.x - a.x, b.y - a.y );
        if ( len < 0.01f ) continue;
        const Vector2 d = { ( b.x - a.x ) / len, ( b.y - a.y ) / len };
        for ( float u = 0.0f; u < len; u += 1.0f )
        {
            walked += 1.0f;
            if ( walked < 16.0f ) continue;
            const size_t before = out.size();
            place( terrain, out, { a.x + d.x * u + d.y * 1.9f * side, a.y + d.y * u - d.x * 1.9f * side }, count );
            if ( out.size() > before ) walked = 0.0f, side = -side;
        }
    }
    const std::vector<CentreS> &line = terrain.centreLine();
    if ( static_cast<int>( out.size() ) < count / 2 )
    {
        walked = 0.0f, side = 1;
        for ( size_t i = 1; i < line.size(); ++i )
        {
            const Vector2 d = { line[i].m_pos.x - line[i - 1].m_pos.x, line[i].m_pos.y - line[i - 1].m_pos.y };
            const float   len = std::hypot( d.x, d.y );
            walked += len;
            if ( walked < 26.0f || len < 0.01f ) continue;
            for ( float r = 9.0f; r < 32.0f; r += 2.0f )
            {
                const Vector2 p = { line[i].m_pos.x + d.y / len * r * side, line[i].m_pos.y - d.x / len * r * side };
                if ( !freeGround( terrain, p.x, p.y ) ) continue;
                place( terrain, out, p, count );
                walked = 0.0f;
                break;
            }
            side = -side;
        }
    }
    return out;
}

namespace
{

/** @return how strongly the lamps shine, 0 by day .. 1 */
float lampLight()
{
    return smooth01( ( weatherNow().m_dusk - 0.3f ) / 0.55f );
}

/** @brief The lanterns of an evening round: posts and lamps built once a hole, their pools and halos. */
class LanternLayer : public DecorLayer
{
public:
    ~LanternLayer() override { unloadHole(); }

    void loadHole( const Terrain &terrain ) override
    {
        unloadHole();
        m_terrain = &terrain;
    }

    void unloadHole() override
    {
        if ( m_posts.vertexCount > 0 ) UnloadMesh( m_posts );
        if ( m_glass.vertexCount > 0 ) UnloadMesh( m_glass );
        m_posts = m_glass = Mesh{};
        m_spots.clear();
        m_pool.clear();
        m_built = false;
        m_terrain = nullptr;
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        (void)dt;
        if ( !m_terrain || m_built || weatherNow().m_dusk <= 0.0f ) return;
        build( onAndroid() || ctx.m_graphics == 0 ? 8 : 18, ctx.m_graphics );
    }

    void draw( Renderer &r ) const override
    {
        if ( !m_built || weatherNow().m_dusk <= 0.0f || m_spots.empty() ) return;
        r.draw( m_posts, LitModeE::PLAIN );
        if ( r.inShadowPass() ) return;
        r.draw( m_glass, LitModeE::LAMP );
        const float k = lampLight();
        if ( k <= 0.0f || r.inReflection() ) return;
        // The pools of light: additive fans lying on the ground.
        if ( !m_pool.empty() )
        {
            rlDrawRenderBatchActive();
            rlDisableDepthMask();
            rlDisableBackfaceCulling();
            BeginBlendMode( BLEND_ADDITIVE );
            rlBegin( RL_TRIANGLES );
            for ( size_t i = 0; i < m_pool.size(); ++i )
            {
                const unsigned char a = i % 3 == 0 ? static_cast<unsigned char>( 62.0f * k ) : 0;
                rlColor4ub( 255, 176, 92, a );
                rlVertex3f( m_pool[i].x, m_pool[i].y, m_pool[i].z );
            }
            rlEnd();
            rlDrawRenderBatchActive();
            EndBlendMode();
            rlEnableBackfaceCulling();
            rlEnableDepthMask();
        }
        static std::vector<Vector3> at;
        static std::vector<Color>   cols;
        static std::vector<float>   rads;
        at.clear(), cols.clear(), rads.clear();
        for ( const Vector3 &p : m_spots )
        {
            const Vector3 lamp = p + Vector3{ 0.0f, 1.28f, 0.0f };
            if ( !r.inView( lamp, 3.0f ) ) continue;
            const float d = Vector3Distance( r.cameraPosition(), lamp );
            at.push_back( lamp );
            cols.push_back( { 255, 190, 110, static_cast<unsigned char>( 140.0f * k ) } );
            rads.push_back( std::min( 1.1f, 0.3f + d * 0.012f ) );
        }
        r.drawSoftDots( at.data(), cols.data(), rads.data(), static_cast<int>( at.size() ) );
    }

private:
    void build( int count, int graphics )
    {
        m_built = true;
        m_spots = nightLanternSpots( *m_terrain, count );
        if ( m_spots.empty() ) return;
        MeshBuilder posts, glass;
        const Color wood = { 76, 60, 48, 255 }, metal = { 44, 42, 44, 255 };
        for ( const Vector3 &p : m_spots )
        {
            posts.tube( { p.x, p.y - 0.02f, p.z }, { p.x, p.y + 1.15f, p.z }, 0.035f, 5, wood );
            posts.box( { p.x, p.y + 1.16f, p.z }, { 0.1f, 0, 0 }, { 0, 0.015f, 0 }, { 0, 0, 0.1f }, metal );
            posts.frustum( { p.x, p.y + 1.42f, p.z }, 0.10f, 0.15f, 0.02f, 4, metal, metal );
            glass.box( { p.x, p.y + 1.28f, p.z }, { 0.07f, 0, 0 }, { 0, 0.11f, 0 }, { 0, 0, 0.07f }, { 255, 206, 122, 255 } );
            if ( graphics == 0 ) continue;
            // The pool: a fan of 14 triangles following the ground, bright in the middle.
            const float R = 2.6f;
            auto        on = [&]( float a )
            {
                const float x = p.x + std::cos( a ) * R, z = p.z + std::sin( a ) * R;
                return Vector3{ x, m_terrain->heightAt( x, z ) + 0.05f, z };
            };
            for ( int i = 0; i < 14; ++i )
            {
                m_pool.push_back( { p.x, p.y + 0.06f, p.z } );
                m_pool.push_back( on( 6.2832f * ( i + 1 ) / 14.0f ) );
                m_pool.push_back( on( 6.2832f * i / 14.0f ) );
            }
        }
        m_posts = posts.build();
        m_glass = glass.build();
    }

    const Terrain       *m_terrain = nullptr;
    std::vector<Vector3> m_spots, m_pool;
    Mesh                 m_posts{}, m_glass{};
    bool                 m_built = false;
};

const DecorRegistrarS g_lanterns( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<LanternLayer>(); } );

}   // namespace

void nightBallGlow( Renderer &r, Vector3 ball, float scale, bool glow )
{
    const float dusk = smooth01( ( weatherNow().m_dusk - 0.3f ) / 0.6f );
    const float k = glow ? 0.25f + 0.75f * dusk : 0.55f * dusk;
    if ( k <= 0.01f ) return;
    const Color c = glow ? Color{ 176, 255, 190, 255 } : Color{ 236, 242, 255, 255 };
    r.drawSoftDot( ball, 0.075f * scale * ( glow ? 1.6f : 1.0f ), { c.r, c.g, c.b, static_cast<unsigned char>( 150.0f * k ) } );
    if ( glow ) r.drawSoftDot( ball, 0.3f * scale, { c.r, c.g, c.b, static_cast<unsigned char>( 55.0f * k ) } );
}

void nightBallTrail( Renderer &r, const Vector3 *points, int count, bool glow )
{
    const float dusk = smooth01( ( weatherNow().m_dusk - 0.3f ) / 0.6f );
    if ( count < 2 || dusk <= 0.01f ) return;
    const Color c = glow ? Color{ 150, 255, 176, 255 } : Color{ 224, 234, 255, 255 };
    r.drawRibbon( points, count, glow ? 0.22f : 0.1f, { c.r, c.g, c.b, static_cast<unsigned char>( ( glow ? 210.0f : 110.0f ) * dusk ) }, 0.0022f, 0.0f );
}

void nightPinGlow( Renderer &r, const Terrain &terrain )
{
    const float k = lampLight();
    if ( k <= 0.01f ) return;
    const Vector3 pin = terrain.pin();
    const float   d = Vector3Distance( r.cameraPosition(), pin );
    r.drawSoftDot( pin + Vector3{ 0.0f, 2.25f, 0.0f }, 0.1f + d * 0.0035f, { 255, 232, 150, static_cast<unsigned char>( 220.0f * k ) } );
    r.drawSoftDot( pin + Vector3{ 0.0f, 1.9f, 0.0f }, 0.6f + d * 0.008f, { 255, 204, 120, static_cast<unsigned char>( 80.0f * k ) } );
    r.drawGroundRing( pin, 0.5f, 0.05f + d * 0.0012f, { 255, 236, 180, static_cast<unsigned char>( 190.0f * k ) },
                      [&]( float x, float z ) { return terrain.heightAt( x, z ); } );
}

}   // namespace evergreen
