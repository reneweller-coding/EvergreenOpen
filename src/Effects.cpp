/**
 * @file Effects.cpp
 * @brief Small effects as a decor layer: a puff of sand or dust where the ball lands, a splash in the water, leaves
 *        drifting down from the trees near the camera (the season's: autumn leaves, spring petals, winter's snow slipping
 *        off the branches); the weather's rain, snowfall and seeds; the golfer's breath on a winter day; fireflies in
 *        the evening round's twilight. Soft dots only (Renderer::drawSoftDots), never touching the ball.
 * @author Rene Weller
 */
#include "Decor.h"
#include "Rng.h"
#include "Scenery.h"
#include "Terrain.h"
#include "Weather.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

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
        if ( e.m_kind == DecorEventE::SPLASH ) spawnSplash( e.m_pos );
        if ( e.m_kind == DecorEventE::BALL_LANDED ) landing( e.m_pos, e.m_strength, m_terrain->surfaceAt( e.m_pos.x, e.m_pos.z ) );
    }

    /** @brief A splash where the ball goes into the water. */
    void spawnSplash( Vector3 at )
    {
        const DecorEventS e{ DecorEventE::SPLASH, at };
        {
            // A crown of droplets, a column in the middle, a ring of foam spreading on the water.
            for ( int k = 0; k < 70; ++k )
            {
                const float a = m_rng.range( 0.0f, 6.28f ), s = m_rng.range( 0.6f, 2.6f );
                spawn( e.m_pos, { std::cos( a ) * s, m_rng.range( 2.5f, 6.0f ), std::sin( a ) * s }, m_rng.range( 0.7f, 1.3f ),
                       m_rng.range( 0.06f, 0.14f ), { 236, 246, 252, 235 }, 0.6f, 9.81f );
            }
            for ( int k = 0; k < 16; ++k )
                spawn( e.m_pos, { m_rng.range( -0.3f, 0.3f ), m_rng.range( 4.0f, 7.5f ), m_rng.range( -0.3f, 0.3f ) }, m_rng.range( 0.8f, 1.2f ),
                       m_rng.range( 0.12f, 0.2f ), { 250, 252, 255, 220 }, 0.8f, 9.81f );
            for ( int k = 0; k < 36; ++k )
            {
                const float a = 6.2832f * k / 36.0f;
                BitS b;
                b.m_pos = e.m_pos + Vector3{ 0, 0.03f, 0 };
                b.m_vel = { std::cos( a ) * 1.1f, 0.0f, std::sin( a ) * 1.1f };
                b.m_life = 1.6f;
                b.m_size = 0.07f;
                b.m_color = { 250, 252, 255, 150 };
                b.m_drag = 1.4f;
                b.m_fall = -0.0001f;   // stays on the water (not a leaf: m_fall != 0)
                m_bits.push_back( b );
            }
        }
    }

    /** @brief Sand, dust and grass where the ball lands. */
    void landing( Vector3 at, float strength, SurfaceE s )
    {
        const DecorEventS e{ DecorEventE::BALL_LANDED, at, strength };
        const float    k = clampf( e.m_strength, 0.2f, 1.0f );
        if ( s == SurfaceE::BUNKER )
        {
            // A puff of sand: grains thrown up, a soft cloud that hangs a moment.
            for ( int i = 0; i < 80; ++i )
            {
                const float a = m_rng.range( 0.0f, 6.28f ), sp = m_rng.range( 0.4f, 2.0f ) * k;
                spawn( e.m_pos, { std::cos( a ) * sp, m_rng.range( 1.0f, 3.4f ) * k, std::sin( a ) * sp }, m_rng.range( 0.7f, 1.4f ),
                       m_rng.range( 0.035f, 0.08f ), { 240, 218, 168, 240 }, 2.0f, 7.0f );
            }
            for ( int i = 0; i < 14; ++i )
            {
                const float a = m_rng.range( 0.0f, 6.28f ), sp = m_rng.range( 0.2f, 0.8f );
                spawn( e.m_pos, { std::cos( a ) * sp, m_rng.range( 0.3f, 0.9f ), std::sin( a ) * sp }, m_rng.range( 1.4f, 2.2f ),
                       m_rng.range( 0.16f, 0.26f ), { 236, 222, 190, 70 }, 1.8f, 0.4f );
            }
            return;
        }
        if ( s == SurfaceE::WATER || s == SurfaceE::PUTTING_GREEN ) return;
        const bool grass = s != SurfaceE::PATH;
        // Dust and bits of grass where it lands; a little soft cloud on dry ground.
        for ( int i = 0; i < 30; ++i )
        {
            const float a = m_rng.range( 0.0f, 6.28f ), sp = m_rng.range( 0.3f, 1.2f ) * k;
            const Color c = grass ? ( i % 2 ? Color{ 128, 170, 80, 220 } : Color{ 176, 160, 120, 190 } ) : Color{ 206, 192, 160, 210 };
            spawn( e.m_pos, { std::cos( a ) * sp, m_rng.range( 0.6f, 1.9f ) * k, std::sin( a ) * sp }, m_rng.range( 0.5f, 0.9f ),
                   m_rng.range( 0.035f, 0.07f ), c, 2.5f, 5.0f );
        }
        for ( int i = 0; i < 6; ++i )
        {
            const float a = m_rng.range( 0.0f, 6.28f ), sp = m_rng.range( 0.2f, 0.6f );
            spawn( e.m_pos, { std::cos( a ) * sp, m_rng.range( 0.2f, 0.6f ), std::sin( a ) * sp }, m_rng.range( 0.8f, 1.2f ), m_rng.range( 0.08f, 0.14f ) * ( 0.5f + k ),
                   grass ? Color{ 206, 200, 170, 45 } : Color{ 220, 206, 176, 80 }, 2.0f, 0.3f );
        }
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        if ( !m_terrain ) return;
        if ( m_fx )
        {
            // EVERGREEN_FX=1: a landing puff, a sand puff and a splash in front of the camera by turns (to look at them).
            m_fxClock += dt;
            if ( m_fxClock > 2.0f )
            {
                m_fxClock = 0.0f;
                const Vector3 f = Vector3Normalize( ctx.m_cameraTarget - ctx.m_camera );
                const Vector3 p = ctx.m_camera + Vector3{ f.x, 0.0f, f.z } * 9.0f + Vector3{ -f.z, 0.0f, f.x } * 2.0f;
                const Vector3 g = { p.x, m_terrain->heightAt( p.x, p.z ), p.z };
                const int     kind = m_fxKind++ % 3;
                if ( kind == 2 ) spawnSplash( g );
                else landing( g, 0.9f, kind == 1 ? SurfaceE::BUNKER : SurfaceE::FAIRWAY );
            }
        }
        // Leaves now and then from a tree near the camera.
        // How often follows the landscape's leaf fall (autumn leaves, orchard petals); the colours follow it too.
        const CourseLookS &look = activeLook();
        const SeasonE      season = activeSeason();
        const bool         snow = season == SeasonE::WINTER;   // bare branches shed a little snow instead
        const bool         petals = ( look.m_theme == ThemeE::ORCHARD && season == SeasonE::SPRING ) || ( season == SeasonE::SPRING && m_rng.uniform() < 0.5f );
        // A breeze shakes more leaves loose and carries them further (the weather's wind, Weather.h).
        const WeatherNowS &wx = weatherNow();
        const float        breeze = clampf( Vector3Length( wx.m_wind ) / 8.0f + wx.m_breeze, 0.0f, 1.5f );
        const Vector3      carry = wx.m_wind * ( 0.25f + 0.35f * wx.m_breeze );
        const float        every = 0.35f / ( ( 0.5f + 4.0f * look.m_leafFall ) * ( 1.0f + 1.2f * wx.m_breeze ) ) * ( snow ? 4.0f : 1.0f );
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
            if ( season == SeasonE::AUTUMN )
                c = u < 0.35f ? Color{ 236, 170, 50, 240 } : u < 0.65f ? Color{ 214, 96, 40, 240 } : u < 0.85f ? Color{ 176, 54, 36, 240 } : Color{ 150, 100, 50, 240 };
            if ( season == SeasonE::SPRING && !petals ) c = u < 0.6f ? Color{ 156, 200, 84, 235 } : Color{ 186, 214, 100, 235 };   // a young leaf
            if ( petals ) c = u < 0.55f ? Color{ 255, 250, 250, 235 } : Color{ 250, 196, 214, 235 };
            if ( snow ) c = { 246, 248, 252, 225 };
            BitS          b;
            b.m_pos = p;
            b.m_vel = { m_rng.range( -0.4f, 0.4f ), -0.6f, m_rng.range( -0.4f, 0.4f ) };
            if ( petals ) b.m_vel = b.m_vel * 0.6f + Vector3{ 0.8f, 0.15f, 0.3f };   // petals drift far on the breeze
            b.m_life = 12.0f;
            b.m_size = petals || snow ? 0.03f : 0.045f;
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
                // A leaf: sinks slowly, swinging to and fro, carried downwind.
                const float sw = std::sin( b.m_age * 2.2f + b.m_phase );
                const bool  aloft = b.m_life > b.m_age + 2.0f;
                b.m_pos = b.m_pos + Vector3{ b.m_vel.x + sw * 0.5f * ( 1.0f + breeze ), b.m_vel.y + std::fabs( sw ) * 0.25f, b.m_vel.z + std::cos( b.m_age * 1.7f + b.m_phase ) * 0.3f } * dt;
                if ( aloft ) b.m_pos = b.m_pos + carry * dt;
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
            m_rads.clear();
            for ( const BitS &b : m_bits )
            {
                if ( ( b.m_fall == 0.0f ) != ( leaves == 1 ) ) continue;
                const float f = b.m_age / b.m_life;
                Color       c = b.m_color;
                c.a = static_cast<unsigned char>( c.a * clampf( ( 1.0f - f ) * 3.0f, 0.0f, 1.0f ) * clampf( b.m_age * 8.0f, 0.0f, 1.0f ) );
                m_pts.push_back( b.m_pos );
                m_cols.push_back( c );
                // Each its own size, a little larger far away so it still reads; clouds swell as they fade.
                const float d = Vector3Distance( r.cameraPosition(), b.m_pos );
                m_rads.push_back( leaves ? clampf( 0.05f + d * 0.0015f, 0.05f, 0.09f ) : b.m_size * ( 1.0f + f * ( b.m_size > 0.12f ? 0.8f : 0.2f ) ) * ( 1.0f + d * 0.012f ) );
            }
            if ( m_pts.empty() ) continue;
            r.drawSoftDots( m_pts.data(), m_cols.data(), m_rads.data(), static_cast<int>( m_pts.size() ) );
        }
    }

private:
    const Terrain               *m_terrain = nullptr;
    std::vector<BitS>            m_bits;
    mutable std::vector<Vector3> m_pts;
    mutable std::vector<Color>   m_cols;
    mutable std::vector<float>   m_rads;
    Rng                          m_rng{ 99 };
    float                        m_leafClock = 0.0f;
    bool                         m_fx = std::getenv( "EVERGREEN_FX" ) && *std::getenv( "EVERGREEN_FX" ) && *std::getenv( "EVERGREEN_FX" ) != '0';
    float                        m_fxClock = 0.0f;
    int                          m_fxKind = 0;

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

/** @return a stable random 0..1 for an index and a salt */
float hashUnit( int i, int salt )
{
    unsigned h = static_cast<unsigned>( i ) * 2654435761u ^ static_cast<unsigned>( salt ) * 2246822519u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return static_cast<float>( h & 0xFFFFFF ) / 16777216.0f;
}

/** @return v wrapped into [0, size) */
float wrapf( float v, float size )
{
    return v - size * std::floor( v / size );
}

/**
 * @brief The weather made visible: soft rain streaks round the camera and little splashes where they land; dandelion
 *        seeds and fluff drifting on the wind (more in a breeze). Moves the weather's clock (weatherUpdate()).
 */
class WeatherLayer : public DecorLayer
{
public:
    void loadHole( const Terrain &terrain ) override
    {
        m_terrain = &terrain;
        m_bits.clear();
    }

    void unloadHole() override
    {
        m_terrain = nullptr;
        m_bits.clear();
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        weatherUpdate( dt );
        m_time = ctx.m_time;
        m_camera = ctx.m_camera;
        m_look = ctx.m_cameraTarget;
        m_graphics = ctx.m_graphics;
        if ( !m_terrain ) return;
        const WeatherNowS &w = weatherNow();
        const Vector3      f = Vector3Normalize( Vector3{ ctx.m_cameraTarget.x - ctx.m_camera.x, 0.0f, ctx.m_cameraTarget.z - ctx.m_camera.z } );
        // Splashes: tiny drops jumping up where the rain lands in front of the camera (ground and water alike).
        m_splashClock += dt * w.m_rain * ( m_graphics >= 2 ? 90.0f : m_graphics == 1 ? 55.0f : 25.0f );
        while ( m_splashClock > 1.0f && m_bits.size() < 900 )
        {
            m_splashClock -= 1.0f;
            const float   d = m_rng.range( 2.5f, 16.0f ), a = m_rng.range( -0.9f, 0.9f );
            const Vector3 dir = { f.x * std::cos( a ) - f.z * std::sin( a ), 0.0f, f.x * std::sin( a ) + f.z * std::cos( a ) };
            Vector3       p = ctx.m_camera + dir * d;
            p.y = std::max( m_terrain->heightAt( p.x, p.z ), m_terrain->waterLevelAt( p.x, p.z ) ) + 0.01f;
            for ( int k = 0; k < 3; ++k )
            {
                BitS b;
                b.m_pos = p;
                const float s = m_rng.range( 0.0f, 6.28f );
                b.m_vel = { std::cos( s ) * 0.35f, m_rng.range( 0.5f, 0.9f ), std::sin( s ) * 0.35f };
                b.m_life = m_rng.range( 0.18f, 0.3f );
                b.m_size = 0.012f + 0.0012f * d;
                b.m_color = { 236, 242, 250, 170 };
                b.m_fall = 6.0f;
                m_bits.push_back( b );
            }
        }
        if ( m_splashClock > 1.0f ) m_splashClock = 0.0f;
        // Seeds and fluff on the breeze (meadow landscapes), drifting in from upwind of the camera.
        const ThemeE theme = activeLook().m_theme;
        const bool   meadow = ( theme == ThemeE::PARKLAND || theme == ThemeE::ALPINE || theme == ThemeE::ORCHARD || theme == ThemeE::LAKES ||
                              theme == ThemeE::HEATH || theme == ThemeE::VINEYARD ) &&
                            activeSeason() != SeasonE::WINTER;
        const float  wind = Vector3Length( w.m_wind );
        if ( meadow && w.m_rain < 0.1f && m_graphics > 0 )
        {
            m_seedClock += dt * ( 0.6f + 1.2f * wind / 6.0f + 3.0f * w.m_breeze );
            while ( m_seedClock > 1.0f && m_bits.size() < 900 )
            {
                m_seedClock -= 1.0f;
                const Vector3 down = wind > 0.3f ? w.m_wind / wind : Vector3{ 1, 0, 0 };
                const Vector3 side = { -down.z, 0.0f, down.x };
                Vector3       p = ctx.m_camera + f * m_rng.range( 4.0f, 22.0f ) - down * m_rng.range( 2.0f, 12.0f ) + side * m_rng.range( -10.0f, 10.0f );
                p.y = m_terrain->heightAt( p.x, p.z ) + m_rng.range( 0.6f, 3.2f );
                BitS b;
                b.m_pos = p;
                b.m_vel = { 0.0f, m_rng.range( -0.05f, 0.12f ), 0.0f };
                b.m_life = m_rng.range( 9.0f, 15.0f );
                b.m_size = 0.022f;
                b.m_color = theme == ThemeE::ORCHARD && m_rng.uniform() < 0.5f ? Color{ 255, 236, 242, 220 } : Color{ 252, 252, 246, 215 };
                b.m_fall = 0.0f;   // drifts (not a splash)
                b.m_phase = m_rng.range( 0.0f, 6.28f );
                m_bits.push_back( b );
            }
        }
        // Winter: the golfer's breath, a little soft cloud now and then drifting off on the air.
        if ( activeSeason() == SeasonE::WINTER && m_graphics > 0 )
        {
            m_breathClock += dt;
            if ( m_breathClock > 2.6f && m_bits.size() < 900 )
            {
                m_breathClock = 0.0f;
                const Vector3 mouth = ctx.m_golfer + Vector3{ 0.0f, 1.5f, 0.0f } + f * 0.25f;
                for ( int k = 0; k < 5; ++k )
                {
                    BitS b;
                    b.m_pos = mouth + Vector3{ m_rng.range( -0.03f, 0.03f ), m_rng.range( -0.02f, 0.02f ), m_rng.range( -0.03f, 0.03f ) };
                    b.m_vel = f * m_rng.range( 0.25f, 0.45f ) + Vector3{ 0.0f, m_rng.range( 0.05f, 0.15f ), 0.0f };
                    b.m_life = m_rng.range( 1.2f, 1.8f );
                    b.m_size = m_rng.range( 0.05f, 0.08f );
                    b.m_color = { 244, 246, 250, 60 };
                    b.m_fall = -0.02f;   // a puff (not a seed, not a splash): drifts, slows, grows
                    m_bits.push_back( b );
                }
            }
        }
        const Vector3 air = w.m_wind * ( 0.55f + 0.45f * w.m_breeze );
        for ( BitS &b : m_bits )
        {
            b.m_age += dt;
            if ( b.m_fall == 0.0f )
            {
                // A seed: rides the air, bobbing up and down, settling slowly.
                const float bob = std::sin( b.m_age * 1.3f + b.m_phase );
                b.m_pos = b.m_pos + ( air + Vector3{ std::cos( b.m_age * 0.9f + b.m_phase ) * 0.25f, b.m_vel.y + bob * 0.2f, std::sin( b.m_age * 0.7f + b.m_phase ) * 0.25f } ) * dt;
                const float g = m_terrain->heightAt( b.m_pos.x, b.m_pos.z ) + 0.15f;
                if ( b.m_pos.y < g ) b.m_pos.y = g;
                continue;
            }
            if ( b.m_fall < 0.0f )
            {
                // A breath: slows down, rises a little, drifts with the air, swells as it fades.
                b.m_vel = b.m_vel * std::max( 0.0f, 1.0f - 1.6f * dt );
                b.m_pos = b.m_pos + ( b.m_vel + air * 0.3f ) * dt;
                b.m_size += 0.08f * dt;
                continue;
            }
            b.m_vel.y -= b.m_fall * dt;
            b.m_pos = b.m_pos + b.m_vel * dt;
        }
        std::erase_if( m_bits, []( const BitS &b ) { return b.m_age > b.m_life; } );
    }

    void draw( Renderer &r ) const override
    {
        if ( r.inShadowPass() || r.inReflection() ) return;
        const WeatherNowS &w = weatherNow();
        if ( w.m_snow > 0.01f )
        {
            // Snowfall: flakes in a box that wraps round a point ahead of the camera, sinking slowly, swaying, carried by
            // the wind; each a soft dot, larger near by.
            const int     n = static_cast<int>( ( m_graphics >= 2 ? 1100.0f : m_graphics == 1 ? 650.0f : 300.0f ) * std::min( 1.0f, w.m_snow * 1.2f ) );
            const float   sx = 28.0f, sy = 12.0f;
            const Vector3 drift = { w.m_wind.x * 0.35f, -0.85f, w.m_wind.z * 0.35f };
            const Vector3 eye = r.cameraPosition();
            const Vector3 flatLook = { m_look.x - eye.x, 0.0f, m_look.z - eye.z };
            const Vector3 ahead = Vector3Length( flatLook ) > 0.01f ? Vector3Normalize( flatLook ) : Vector3{ 0.0f, 0.0f, 1.0f };
            const Vector3 c = eye + ahead * 10.0f + Vector3{ 0.0f, 1.5f, 0.0f };
            m_pts.clear();
            m_cols.clear();
            m_rads.clear();
            for ( int i = 0; i < n; ++i )
            {
                const float ph = hashUnit( i, 4 ) * 6.2832f;
                const float x0 = hashUnit( i, 1 ) * sx + drift.x * m_time + 0.35f * std::sin( m_time * 0.9f + ph );
                const float z0 = hashUnit( i, 2 ) * sx + drift.z * m_time + 0.35f * std::cos( m_time * 0.7f + ph );
                const float x = c.x - sx * 0.5f + wrapf( x0 - ( c.x - sx * 0.5f ), sx );
                const float z = c.z - sx * 0.5f + wrapf( z0 - ( c.z - sx * 0.5f ), sx );
                const float y = c.y - 5.0f + wrapf( hashUnit( i, 3 ) * sy + drift.y * m_time * ( 0.8f + 0.4f * hashUnit( i, 5 ) ) - ( c.y - 5.0f ), sy );
                const Vector3 p = { x, y, z };
                const float   d = Vector3Distance( p, eye );
                if ( d < 1.2f ) continue;
                m_pts.push_back( p );
                m_cols.push_back( { 250, 252, 255, static_cast<unsigned char>( 215.0f * clampf( ( d - 1.2f ) / 1.5f, 0.0f, 1.0f ) ) } );
                m_rads.push_back( ( 0.022f + 0.014f * hashUnit( i, 6 ) ) * ( 1.0f + d * 0.015f ) );
            }
            if ( !m_pts.empty() ) r.drawSoftDots( m_pts.data(), m_cols.data(), m_rads.data(), static_cast<int>( m_pts.size() ) );
        }
        if ( w.m_rain > 0.01f )
        {
            // The rain: drops in a box that wraps round the camera, fixed in the world, slanted by the wind.
            const int     n = static_cast<int>( ( m_graphics >= 2 ? 1400.0f : m_graphics == 1 ? 800.0f : 420.0f ) * std::min( 1.0f, w.m_rain * 1.3f ) );
            const float   sx = 30.0f, sy = 12.0f;
            const float   fall = w.m_weather == WeatherE::DRIZZLE ? 4.5f : 7.5f;
            const Vector3 slant = { w.m_wind.x * 0.45f, -fall, w.m_wind.z * 0.45f };
            const Vector3 step = Vector3Normalize( slant ) * ( w.m_weather == WeatherE::DRIZZLE ? 0.4f : 0.8f );
            // The box round a point ahead of the camera: the drops fall where they are seen.
            const Vector3 eye = r.cameraPosition();
            const Vector3 flatLook = { m_look.x - eye.x, 0.0f, m_look.z - eye.z };
            const Vector3 ahead = Vector3Length( flatLook ) > 0.01f ? Vector3Normalize( flatLook ) : Vector3{ 0.0f, 0.0f, 1.0f };
            const Vector3 c = eye + ahead * 11.0f + Vector3{ 0.0f, 1.5f, 0.0f };
            m_a.clear();
            m_b.clear();
            for ( int i = 0; i < n; ++i )
            {
                const float x = c.x - sx * 0.5f + wrapf( hashUnit( i, 1 ) * sx + slant.x * m_time - ( c.x - sx * 0.5f ), sx );
                const float z = c.z - sx * 0.5f + wrapf( hashUnit( i, 2 ) * sx + slant.z * m_time - ( c.z - sx * 0.5f ), sx );
                const float y = c.y - 5.0f + wrapf( hashUnit( i, 3 ) * sy + slant.y * m_time - ( c.y - 5.0f ), sy );
                const Vector3 p = { x, y, z };
                if ( Vector3Distance( p, eye ) < 1.8f ) continue;
                m_a.push_back( p - step );
                m_b.push_back( p );
            }
            const unsigned char alpha = static_cast<unsigned char>( clampf( 70.0f + 110.0f * w.m_rain, 0.0f, 170.0f ) );
            r.drawStreaks( m_a.data(), m_b.data(), static_cast<int>( m_a.size() ), w.m_weather == WeatherE::DRIZZLE ? 0.011f : 0.016f, { 226, 234, 246, alpha } );
        }
        if ( m_bits.empty() ) return;
        m_pts.clear();
        m_cols.clear();
        m_rads.clear();
        for ( const BitS &b : m_bits )
        {
            const float f = b.m_age / b.m_life;
            Color       col = b.m_color;
            col.a = static_cast<unsigned char>( col.a * clampf( ( 1.0f - f ) * 3.0f, 0.0f, 1.0f ) * clampf( b.m_age * ( b.m_fall == 0.0f ? 1.5f : 20.0f ), 0.0f, 1.0f ) );
            m_pts.push_back( b.m_pos );
            m_cols.push_back( col );
            const float d = Vector3Distance( r.cameraPosition(), b.m_pos );
            m_rads.push_back( b.m_size * ( 1.0f + d * 0.01f ) );
        }
        r.drawSoftDots( m_pts.data(), m_cols.data(), m_rads.data(), static_cast<int>( m_pts.size() ) );
    }

private:
    const Terrain               *m_terrain = nullptr;
    std::vector<BitS>            m_bits;
    mutable std::vector<Vector3> m_a, m_b, m_pts;
    mutable std::vector<Color>   m_cols;
    mutable std::vector<float>   m_rads;
    Rng                          m_rng{ 4711 };
    float                        m_time = 0.0f;
    Vector3                      m_camera{};
    Vector3                      m_look{ 0.0f, 0.0f, 1.0f };
    int                          m_graphics = 2;
    float                        m_splashClock = 0.0f;
    float                        m_seedClock = 0.0f;
    float                        m_breathClock = 0.0f;
};

const DecorRegistrarS g_weather( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<WeatherLayer>(); } );

/**
 * @brief The evening round's fireflies: as the twilight comes (WeatherNowS::m_dusk) little lights hover over the rough
 *        and along the ponds' banks in front of the camera, glowing and fading each on its own beat.
 */
class FireflyLayer : public DecorLayer
{
public:
    void loadHole( const Terrain &terrain ) override
    {
        m_terrain = &terrain;
        m_flies.clear();
    }

    void unloadHole() override
    {
        m_terrain = nullptr;
        m_flies.clear();
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        m_time = ctx.m_time;
        if ( !m_terrain ) return;
        const float dusk = weatherNow().m_dusk;
        const bool  warm = activeSeason() == SeasonE::SUMMER || activeSeason() == SeasonE::AUTUMN;
        const int   want = !warm || ctx.m_graphics == 0 ? 0
                         : static_cast<int>( ( ctx.m_graphics >= 2 ? 70.0f : 40.0f ) * smooth01( ( dusk - 0.3f ) / 0.5f ) );
        const Vector3 f = Vector3Normalize( Vector3{ ctx.m_cameraTarget.x - ctx.m_camera.x, 0.0f, ctx.m_cameraTarget.z - ctx.m_camera.z } );
        // Those far behind the view go, new ones come where the grass is long or by the water.
        std::erase_if( m_flies, [&]( const FlyS &q ) { return Vector3Distance( q.m_home, ctx.m_camera ) > 70.0f; } );
        for ( int tries = 0; tries < 12 && static_cast<int>( m_flies.size() ) < want; ++tries )
        {
            const float   d = m_rng.range( 6.0f, 45.0f ), a = m_rng.range( -0.8f, 0.8f );
            const Vector3 dir = { f.x * std::cos( a ) - f.z * std::sin( a ), 0.0f, f.x * std::sin( a ) + f.z * std::cos( a ) };
            const Vector3 p = ctx.m_camera + dir * d;
            const SurfaceE s = m_terrain->surfaceAt( p.x, p.z );
            bool           bank = false;
            for ( int k = 0; k < 6 && !bank; ++k )
                bank = m_terrain->surfaceAt( p.x + std::cos( k * 1.047f ) * 4.0f, p.z + std::sin( k * 1.047f ) * 4.0f ) == SurfaceE::WATER;
            if ( !bank && s != SurfaceE::ROUGH && s != SurfaceE::FOREST && s != SurfaceE::OB ) continue;
            const float ground = std::max( m_terrain->heightAt( p.x, p.z ), m_terrain->waterLevelAt( p.x, p.z ) );
            m_flies.push_back( { { p.x, ground + m_rng.range( 0.3f, 1.6f ), p.z }, m_rng.range( 0.0f, 6.28f ), m_rng.range( 0.6f, 1.4f ) } );
        }
        while ( static_cast<int>( m_flies.size() ) > want ) m_flies.pop_back();
        (void)dt;
    }

    void draw( Renderer &r ) const override
    {
        if ( r.inShadowPass() || r.inReflection() || m_flies.empty() ) return;
        m_pts.clear();
        m_cols.clear();
        m_rads.clear();
        for ( const FlyS &q : m_flies )
        {
            // A slow wander round its home, a glow that swells and fades.
            const float   t = m_time * q.m_speed + q.m_phase;
            const Vector3 p = q.m_home + Vector3{ std::sin( t * 0.7f ) * 0.8f, std::sin( t * 1.3f ) * 0.25f, std::cos( t * 0.5f ) * 0.8f };
            const float   glow = smooth01( std::sin( t * 1.9f ) * 1.4f + 0.2f );
            if ( glow < 0.02f ) continue;
            const float d = Vector3Distance( r.cameraPosition(), p );
            m_pts.push_back( p ), m_cols.push_back( { 214, 255, 120, static_cast<unsigned char>( 70.0f * glow ) } ), m_rads.push_back( 0.12f + d * 0.004f );
            m_pts.push_back( p ), m_cols.push_back( { 240, 255, 190, static_cast<unsigned char>( 235.0f * glow ) } ), m_rads.push_back( 0.025f + d * 0.0012f );
        }
        if ( !m_pts.empty() ) r.drawSoftDots( m_pts.data(), m_cols.data(), m_rads.data(), static_cast<int>( m_pts.size() ) );
    }

private:
    /** @brief A firefly. */
    struct FlyS
    {
        Vector3 m_home{};      ///< where it hovers
        float   m_phase = 0.0f;
        float   m_speed = 1.0f;
    };
    const Terrain               *m_terrain = nullptr;
    std::vector<FlyS>            m_flies;
    mutable std::vector<Vector3> m_pts;
    mutable std::vector<Color>   m_cols;
    mutable std::vector<float>   m_rads;
    Rng                          m_rng{ 2024 };
    float                        m_time = 0.0f;
};

const DecorRegistrarS g_fireflies( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<FireflyLayer>(); } );

}   // namespace

}   // namespace evergreen
