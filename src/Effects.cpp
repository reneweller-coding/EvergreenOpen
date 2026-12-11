/**
 * @file Effects.cpp
 * @brief Small effects as a decor layer: a puff of sand or dust where the ball lands, a splash in the water, leaves
 *        drifting down from the trees near the camera. Soft dots only (Renderer::drawSoftDots), never touching the ball.
 * @author Rene Weller
 */
#include "Decor.h"
#include "Rng.h"
#include "Scenery.h"
#include "Terrain.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @brief One particle. */
struct BitS
{
    Vector3 m_pos{};
    Vector3 m_vel{};
    float   m_age = 0.0f;
    float   m_life = 1.0f;
    float   m_size = 0.05f;
    Color   m_color = WHITE;
    float   m_drag = 1.0f;
    float   m_fall = 9.81f;
    float   m_phase = 0.0f;   ///< leaves: their flutter
};

/** @brief The effects layer. */
class EffectsLayer : public DecorLayer
{
public:
    void loadHole( const Terrain &terrain ) override
    {
        m_terrain = &terrain;
        m_bits.clear();
        m_leafClock = 0.0f;
    }

    void unloadHole() override
    {
        m_terrain = nullptr;
        m_bits.clear();
    }

    void onEvent( const DecorEventS &e ) override
    {
        if ( !m_terrain ) return;
        if ( e.m_kind == DecorEventE::SPLASH )
        {
            for ( int k = 0; k < 40; ++k )
            {
                const float a = m_rng.range( 0.0f, 6.28f ), s = m_rng.range( 0.5f, 2.2f );
                spawn( e.m_pos, { std::cos( a ) * s, m_rng.range( 2.0f, 5.5f ), std::sin( a ) * s }, m_rng.range( 0.6f, 1.1f ),
                       m_rng.range( 0.04f, 0.09f ), { 235, 245, 250, 220 }, 0.6f, 9.81f );
            }
            return;
        }
        if ( e.m_kind != DecorEventE::BALL_LANDED ) return;
        const SurfaceE s = m_terrain->surfaceAt( e.m_pos.x, e.m_pos.z );
        const float    k = clampf( e.m_strength, 0.2f, 1.0f );
        if ( s == SurfaceE::BUNKER )
        {
            for ( int i = 0; i < 36; ++i )
            {
                const float a = m_rng.range( 0.0f, 6.28f ), sp = m_rng.range( 0.3f, 1.6f ) * k;
                spawn( e.m_pos, { std::cos( a ) * sp, m_rng.range( 0.8f, 3.0f ) * k, std::sin( a ) * sp }, m_rng.range( 0.7f, 1.4f ),
                       m_rng.range( 0.05f, 0.12f ), { 236, 214, 170, 200 }, 2.2f, 6.0f );
            }
            return;
        }
        if ( s == SurfaceE::WATER || s == SurfaceE::PUTTING_GREEN ) return;
        const bool grass = s != SurfaceE::PATH;
        for ( int i = 0; i < 14; ++i )
        {
            const float a = m_rng.range( 0.0f, 6.28f ), sp = m_rng.range( 0.2f, 0.9f ) * k;
            const Color c = grass ? Color{ 120, 150, 80, 170 } : Color{ 200, 186, 156, 170 };
            spawn( e.m_pos, { std::cos( a ) * sp, m_rng.range( 0.5f, 1.6f ) * k, std::sin( a ) * sp }, m_rng.range( 0.4f, 0.8f ),
                   m_rng.range( 0.03f, 0.06f ), c, 3.0f, 5.0f );
        }
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        if ( !m_terrain ) return;
        // Leaves now and then from a tree near the camera.
        // How often follows the landscape's leaf fall (autumn leaves, orchard petals); the colours follow it too.
        const CourseLookS &look = activeLook();
        const bool         petals = look.m_theme == ThemeE::ORCHARD;
        const float        every = 0.35f / ( 0.5f + 4.0f * look.m_leafFall );
        m_leafClock += dt;
        while ( m_leafClock > every )
        {
            m_leafClock -= every;
            const TreeS *best = nullptr;
            for ( int tries = 0; tries < 6 && !m_terrain->trees().empty(); ++tries )
            {
                const TreeS &t = m_terrain->trees()[m_rng.below( static_cast<int>( m_terrain->trees().size() ) )];
                if ( !t.m_conifer && Vector3Distance( t.m_pos, ctx.m_camera ) < 45.0f )
                {
                    best = &t;
                    break;
                }
            }
            if ( !best || m_bits.size() > 600 ) continue;
            const float   a = m_rng.range( 0.0f, 6.28f ), r = best->m_crown * m_rng.range( 0.3f, 0.9f );
            const Vector3 p = best->m_pos + Vector3{ std::cos( a ) * r, best->m_height * m_rng.range( 0.45f, 0.75f ), std::sin( a ) * r };
            const float   u = m_rng.uniform();
            Color         c = u < 0.5f ? Color{ 150, 176, 70, 235 } : u < 0.8f ? Color{ 214, 178, 70, 235 } : Color{ 200, 120, 60, 235 };
            if ( look.m_theme == ThemeE::AUTUMN )
                c = u < 0.35f ? Color{ 236, 170, 50, 240 } : u < 0.65f ? Color{ 214, 96, 40, 240 } : u < 0.85f ? Color{ 176, 54, 36, 240 } : Color{ 150, 100, 50, 240 };
            if ( petals ) c = u < 0.55f ? Color{ 255, 250, 250, 235 } : Color{ 250, 196, 214, 235 };
            BitS          b;
            b.m_pos = p;
            b.m_vel = { m_rng.range( -0.4f, 0.4f ), -0.6f, m_rng.range( -0.4f, 0.4f ) };
            if ( petals ) b.m_vel = b.m_vel * 0.6f + Vector3{ 0.8f, 0.15f, 0.3f };   // petals drift far on the breeze
            b.m_life = 12.0f;
            b.m_size = petals ? 0.03f : 0.045f;
            b.m_color = c;
            b.m_drag = 0.0f;
            b.m_fall = 0.0f;
            b.m_phase = m_rng.range( 0.0f, 6.28f );
            m_bits.push_back( b );
        }
        for ( BitS &b : m_bits )
        {
            b.m_age += dt;
            if ( b.m_fall == 0.0f )
            {
                // A leaf: sinks slowly, swinging to and fro.
                const float sw = std::sin( b.m_age * 2.2f + b.m_phase );
                b.m_pos = b.m_pos + Vector3{ b.m_vel.x + sw * 0.5f, b.m_vel.y + std::fabs( sw ) * 0.25f, b.m_vel.z + std::cos( b.m_age * 1.7f + b.m_phase ) * 0.3f } * dt;
                const float g = m_terrain->heightAt( b.m_pos.x, b.m_pos.z ) + 0.03f;
                if ( b.m_pos.y < g ) b.m_pos.y = g, b.m_vel = {}, b.m_life = std::min( b.m_life, b.m_age + 2.0f );
                continue;
            }
            b.m_vel.y -= b.m_fall * dt;
            b.m_vel = b.m_vel * std::max( 0.0f, 1.0f - b.m_drag * dt );
            b.m_pos = b.m_pos + b.m_vel * dt;
        }
        std::erase_if( m_bits, []( const BitS &b ) { return b.m_age > b.m_life; } );
    }

    void draw( Renderer &r ) const override
    {
        if ( r.inShadowPass() || m_bits.empty() ) return;
        for ( int leaves = 0; leaves < 2; ++leaves )
        {
            m_pts.clear();
            m_cols.clear();
            for ( const BitS &b : m_bits )
            {
                if ( ( b.m_fall == 0.0f ) != ( leaves == 1 ) ) continue;
                const float f = b.m_age / b.m_life;
                Color       c = b.m_color;
                c.a = static_cast<unsigned char>( c.a * clampf( ( 1.0f - f ) * 3.0f, 0.0f, 1.0f ) * clampf( b.m_age * 8.0f, 0.0f, 1.0f ) );
                m_pts.push_back( b.m_pos );
                m_cols.push_back( c );
            }
            if ( m_pts.empty() ) continue;
            // Puffs grow with distance a little so far ones still read.
            const float d = Vector3Distance( r.cameraPosition(), m_pts.front() );
            const float rad = leaves ? clampf( 0.05f + d * 0.0015f, 0.05f, 0.09f ) : clampf( 0.07f + d * 0.002f, 0.07f, 0.4f );
            r.drawSoftDots( m_pts.data(), m_cols.data(), static_cast<int>( m_pts.size() ), rad );
        }
    }

private:
    const Terrain               *m_terrain = nullptr;
    std::vector<BitS>            m_bits;
    mutable std::vector<Vector3> m_pts;
    mutable std::vector<Color>   m_cols;
    Rng                          m_rng{ 99 };
    float                        m_leafClock = 0.0f;

    void spawn( Vector3 p, Vector3 v, float life, float size, Color c, float drag, float fall )
    {
        BitS b;
        b.m_pos = p + Vector3{ 0, 0.05f, 0 };
        b.m_vel = v;
        b.m_life = life;
        b.m_size = size;
        b.m_color = c;
        b.m_drag = drag;
        b.m_fall = fall;
        m_bits.push_back( b );
    }
};

const DecorRegistrarS g_effects( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<EffectsLayer>(); } );

}   // namespace

}   // namespace evergreen
