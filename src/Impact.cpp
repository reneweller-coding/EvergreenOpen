/**
 * @file Impact.cpp
 * @brief The strike's table and its sparks (see Impact.h).
 * @author Rene Weller
 */
#include "Impact.h"

#include "Decor.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace evergreen
{

namespace
{

/** @brief A spark or a bit of turf. */
struct BitS
{
    Vector3 m_pos{};
    Vector3 m_vel{};
    Color   m_color = WHITE;
    float   m_age = 0.0f;
    float   m_life = 0.4f;
    float   m_size = 0.02f;
    float   m_fall = 9.81f;
    float   m_drag = 1.0f;
    bool    m_light = false;   ///< it glows (a spark); else it covers (turf)
};

/** @brief A ring running out over the ground. */
struct RingS
{
    Vector3 m_at{};
    Color   m_color = WHITE;
    float   m_age = 0.0f;   ///< negative: it waits
    float   m_life = 0.35f;
    float   m_from = 0.1f;
    float   m_to = 1.0f;
    float   m_width = 0.05f;
};

std::vector<BitS>  g_bits;          ///< what flies
std::vector<RingS> g_rings;         ///< what runs out
Rng                g_rng{ 2026 };   ///< looks only

/** @brief One more bit. */
void spawn( Vector3 p, Vector3 v, Color c, float life, float size, float fall, float drag, bool light )
{
    BitS b;
    b.m_pos = p, b.m_vel = v, b.m_color = c, b.m_life = life, b.m_size = size, b.m_fall = fall, b.m_drag = drag,
    b.m_light = light;
    g_bits.push_back( b );
}

/** @brief Moves and draws them. */
class ImpactLayer : public DecorLayer
{
public:
    void loadHole( const Terrain &terrain ) override
    {
        m_terrain = &terrain;
        g_bits.clear(), g_rings.clear();
    }

    void unloadHole() override
    {
        m_terrain = nullptr;
        g_bits.clear(), g_rings.clear();
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        (void)ctx;
        for ( BitS &b : g_bits )
        {
            b.m_age += dt;
            b.m_vel.y -= b.m_fall * dt;
            b.m_vel = b.m_vel * std::max( 0.0f, 1.0f - b.m_drag * dt );
            b.m_pos = b.m_pos + b.m_vel * dt;
            if ( m_terrain && !b.m_light )
            {
                const float g = m_terrain->heightAt( b.m_pos.x, b.m_pos.z ) + 0.012f;
                if ( b.m_pos.y < g ) b.m_pos.y = g, b.m_vel = {};
            }
        }
        std::erase_if( g_bits, []( const BitS &b ) { return b.m_age > b.m_life; } );
        for ( RingS &r : g_rings ) r.m_age += dt;
        std::erase_if( g_rings, []( const RingS &r ) { return r.m_age > r.m_life; } );
    }

    void draw( Renderer &r ) const override
    {
        if ( r.inShadowPass() || r.inReflection() || ( g_bits.empty() && g_rings.empty() ) ) return;
        if ( m_terrain )
            for ( const RingS &q : g_rings )
            {
                if ( q.m_age < 0.0f ) continue;
                const float f = q.m_age / q.m_life, out = 1.0f - ( 1.0f - f ) * ( 1.0f - f );
                Color       c = q.m_color;
                c.a = static_cast<unsigned char>( static_cast<float>( c.a ) * ( 1.0f - f ) );
                r.drawGroundRing( q.m_at, lerpf( q.m_from, q.m_to, out ), q.m_width * ( 1.0f - 0.5f * f ), c,
                                  [this]( float x, float z ) { return m_terrain->heightAt( x, z ) + 0.01f; } );
            }
        m_pts.clear(), m_cols.clear(), m_rads.clear();
        for ( const BitS &b : g_bits )
        {
            const float f = b.m_age / b.m_life, near = 1.0f + 0.03f * Vector3Distance( r.cameraPosition(), b.m_pos );
            const float fade = clampf( ( 1.0f - f ) * ( b.m_light ? 1.6f : 3.0f ), 0.0f, 1.0f );
            auto        dot = [&]( Vector3 at, Color c, float strength, float size )
            {
                c.a = static_cast<unsigned char>( static_cast<float>( c.a ) * fade * strength );
                m_pts.push_back( at ), m_cols.push_back( c ), m_rads.push_back( b.m_size * near * size );
            };
            if ( !b.m_light )
            {
                dot( b.m_pos, b.m_color, 1.0f, 1.0f );
                continue;
            }
            // A quick spark is a streak along its way that shortens as it slows: a glowing rim, a bright core. Laid over the
            // picture, not added to it: added light turns yellow-green on grass.
            constexpr int Tail = 7;
            const float   thin = 1.0f - 0.5f * f;
            for ( const bool core : { false, true } )
                for ( int k = Tail - 1; k >= 0; --k )
                {
                    const float u = static_cast<float>( k ) / static_cast<float>( Tail );
                    dot( b.m_pos - b.m_vel * ( 0.022f * u ),
                         core ? mixColor( { 255, 255, 246, 255 }, b.m_color, u ) : b.m_color,
                         core ? 1.0f - 0.8f * u : 0.55f * ( 1.0f - u ),
                         thin * ( core ? 0.62f : 1.35f ) * ( 1.0f - 0.65f * u ) );
                }
        }
        if ( !m_pts.empty() )
            r.drawSoftDots( m_pts.data(), m_cols.data(), m_rads.data(), static_cast<int>( m_pts.size() ) );
    }

private:
    const Terrain               *m_terrain = nullptr;
    mutable std::vector<Vector3> m_pts;    ///< scratch
    mutable std::vector<Color>   m_cols;   ///< scratch
    mutable std::vector<float>   m_rads;   ///< scratch
};

const DecorRegistrarS g_layer( []() -> std::unique_ptr<DecorLayer>
                               { return std::make_unique<ImpactLayer>(); } );   ///< registers the layer

}   // namespace

StrikeE strikeKind( const SwingResultS &r )
{
    if ( r.m_missed ) return StrikeE::MISSED;
    if ( r.m_perfect ) return StrikeE::PERFECT;
    const float e = std::fabs( r.m_error );
    return e <= 0.5f ? StrikeE::GOOD : e <= 1.0f ? StrikeE::DECENT : r.m_error > 0.0f ? StrikeE::FAT : StrikeE::THIN;
}

StrikeFeelS strikeFeel( const StrikeFactsS &f, ImpactLevelE level )
{
    StrikeFeelS o;
    o.m_kind = strikeKind( f.m_swing );
    if ( level == ImpactLevelE::OFF )
    {
        if ( o.m_kind == StrikeE::PERFECT && !f.m_computer ) o.m_rumble = { 0.35f, 0.21f, 0.14f };
        return o;
    }
    const float p = clampf( f.m_swing.m_power, 0.0f, 1.0f ), k = 0.45f + 0.55f * p;
    const bool  sand = f.m_lie == SurfaceE::BUNKER, wood = f.m_club == ClubKindE::WOOD;
    int         n = 0;
    auto        layer = [&]( SoundE s, float strength )
    {
        if ( n < ImpactLayers ) o.m_layers[n++] = { s, clampf( strength, 0.0f, 1.0f ) };
    };
    if ( f.m_putt )
    {
        // A putt rolls away quietly: a warm tone and a glint, nothing that holds it up.
        if ( o.m_kind == StrikeE::PERFECT )
            layer( SoundE::PUTT_PURE, 0.6f + 0.4f * p ), o.m_rumble = { 0.12f, 0.28f, 0.07f }, o.m_ring = true;
        if ( o.m_kind == StrikeE::GOOD ) layer( SoundE::PUTT_PURE, 0.2f ), o.m_rumble = { 0.0f, 0.18f, 0.05f };
        if ( o.m_kind == StrikeE::THIN || o.m_kind == StrikeE::FAT )
            o.m_body = 0.75f, o.m_rumble = { 0.15f, 0.0f, 0.08f };
    }
    else
        switch ( o.m_kind )
        {
        case StrikeE::PERFECT:
            layer( SoundE::IMPACT_THUMP, k * 0.85f );
            if ( !sand ) layer( SoundE::IMPACT_SNAP, k * ( wood ? 0.9f : 0.7f ) );
            o.m_hold = 0.045f + 0.03f * p;
            o.m_nudge = 0.0014f + 0.0016f * p;
            o.m_rumble = { 0.45f + 0.2f * p, 0.35f, 0.13f };
            o.m_sparks = 16 + static_cast<int>( 14.0f * p );
            o.m_ring = true;
            break;
        case StrikeE::GOOD:
            layer( SoundE::IMPACT_THUMP, k * 0.45f );
            o.m_hold = 0.02f + 0.015f * p;
            o.m_nudge = 0.0012f * p;
            o.m_rumble = { 0.28f, 0.14f, 0.09f };
            o.m_sparks = 7;
            break;
        case StrikeE::DECENT: o.m_rumble = { 0.12f, 0.05f, 0.06f }; break;
        case StrikeE::THIN:   // the edge: a hard, thin clack that stings in the hands
            layer( SoundE::HIT_THIN, k );
            o.m_body = 0.5f;
            o.m_rumble = { 0.0f, 0.55f, 0.2f };
            o.m_sparks = 4;
            break;
        case StrikeE::FAT:   // the ground first: a dull thud, a clod of turf
            layer( SoundE::HIT_FAT, k );
            o.m_body = 0.45f;
            o.m_nudge = 0.0012f * p;
            o.m_rumble = { 0.6f, 0.0f, 0.2f };
            o.m_turf = sand ? 10 : 26;
            break;
        case StrikeE::MISSED: o.m_body = 0.7f; break;
        }
    // The grass the club goes through: the long lies rustle under every strike.
    if ( !f.m_putt && ( f.m_lie == SurfaceE::ROUGH || f.m_lie == SurfaceE::FOREST ) )
        layer( SoundE::BOUNCE_ROUGH, 0.35f * k );
    if ( level == ImpactLevelE::GENTLE )
    {
        o.m_hold = o.m_nudge = 0.0f;
        for ( SoundLayerS &l : o.m_layers ) l.m_strength *= 0.55f;
        o.m_rumble.m_low *= 0.5f, o.m_rumble.m_high *= 0.5f;
        o.m_sparks = o.m_sparks * 2 / 5;
        o.m_turf /= 2;
    }
    if ( f.m_computer ) o.m_hold = o.m_nudge = 0.0f, o.m_rumble = {};
    return o;
}

float impactPush( float since )
{
    // t e^(1 - t): the top after 33 ms, under a twentieth after 0.2 s.
    const float t = since / 0.033f;
    return t <= 0.0f || since > 0.3f ? 0.0f : t * std::exp( 1.0f - t );
}

void impactShow( const StrikeFeelS &f, Vector3 at, float aim, SurfaceE lie )
{
    const Vector3 ahead = { std::sin( aim ), 0.0f, std::cos( aim ) }, left = { ahead.z, 0.0f, -ahead.x };
    const bool    perfect = f.m_kind == StrikeE::PERFECT;
    for ( int i = 0; i < f.m_sparks; ++i )
    {
        // A fan along the shot, low and quick; the thin one's few are cold.
        const float   a = g_rng.range( -1.0f, 1.0f ) * ( perfect ? 0.75f : 0.5f ),
                      s = g_rng.range( 1.6f, perfect ? 6.5f : 4.0f );
        const Vector3 v =
            ( ahead * std::cos( a ) + left * std::sin( a ) ) * s + Vector3{ 0.0f, g_rng.range( 0.4f, 2.6f ), 0.0f };
        const Color c = f.m_kind == StrikeE::THIN ? Color{ 214, 228, 246, 220 }
                        : i % 3 == 0              ? Color{ 255, 226, 140, 255 }
                                                  : Color{ 255, 176, 52, 250 };
        spawn( at + Vector3{ 0.0f, 0.03f, 0.0f }, v, c, g_rng.range( 0.18f, perfect ? 0.46f : 0.32f ),
               g_rng.range( 0.012f, 0.024f ), 5.0f, 4.0f, true );
    }
    const bool sand = lie == SurfaceE::BUNKER;
    for ( int i = 0; i < f.m_turf; ++i )
    {
        const float   a = g_rng.range( -0.9f, 0.9f ), s = g_rng.range( 0.5f, 2.6f );
        const Vector3 v =
            ( ahead * std::cos( a ) + left * std::sin( a ) ) * s + Vector3{ 0.0f, g_rng.range( 1.0f, 3.4f ), 0.0f };
        const Color c = sand         ? Color{ 236, 214, 164, 245 }
                        : i % 3 == 0 ? Color{ 74, 62, 42, 255 }
                        : i % 3 == 1 ? Color{ 96, 146, 62, 255 }
                                     : Color{ 126, 172, 82, 255 };
        spawn( at + ahead * g_rng.range( -0.12f, 0.02f ), v, c, g_rng.range( 0.6f, 1.1f ),
               g_rng.range( 0.014f, 0.036f ), 9.81f, 1.0f, false );
    }
    if ( f.m_ring )
    {
        RingS r;
        r.m_at = at;
        r.m_color = { 255, 240, 190, 150 };
        const bool putt = f.m_sparks == 0;
        r.m_from = 0.06f, r.m_to = putt ? 0.32f : 0.95f, r.m_width = putt ? 0.025f : 0.06f,
        r.m_life = putt ? 0.4f : 0.32f;
        g_rings.push_back( r );
    }
}

void impactHoleOut( Vector3 cup, bool joy, ImpactLevelE level )
{
    if ( level == ImpactLevelE::OFF ) return;
    const bool  full = level == ImpactLevelE::FULL;
    const Color c = joy ? Color{ 255, 226, 130, 255 } : Color{ 226, 244, 232, 255 };
    for ( int k = 0; k < ( full ? 3 : 1 ); ++k )
    {
        RingS r;
        r.m_at = cup;
        r.m_color = { c.r, c.g, c.b, static_cast<unsigned char>( 170 - 45 * k ) };
        r.m_age = -0.11f * static_cast<float>( k );
        r.m_from = 0.07f, r.m_to = 0.75f + 0.45f * static_cast<float>( k ), r.m_width = 0.07f, r.m_life = 0.6f;
        g_rings.push_back( r );
    }
    for ( int i = 0; i < ( full ? ( joy ? 34 : 14 ) : 8 ); ++i )
    {
        // Out of the cup, straight up, and falling back like a small fountain.
        const float a = g_rng.range( 0.0f, 6.2832f ), s = g_rng.range( 0.1f, 0.7f );
        spawn( cup + Vector3{ std::cos( a ) * 0.04f, 0.02f, std::sin( a ) * 0.04f },
               { std::cos( a ) * s, g_rng.range( 1.4f, joy ? 3.6f : 2.4f ), std::sin( a ) * s },
               i % 4 == 0 ? Color{ 255, 252, 236, 255 } : c, g_rng.range( 0.45f, 0.9f ), g_rng.range( 0.011f, 0.02f ),
               4.6f, 0.8f, true );
    }
}

void flightTrail( Renderer &r, const std::vector<Vector3> &path, float frame, const FlightTrailS &look )
{
    static std::vector<Vector3> pts, strand;   // scratch
    const int most = std::clamp( static_cast<int>( FlightTrailTime / std::max( frame, 1e-3f ) + 0.5f ), 12, 118 );
    const int all = static_cast<int>( path.size() );
    pts.clear();
    for ( int i = std::max( 0, all - most ); i < all; ++i )
        if ( Vector3Distance( path[static_cast<size_t>( i )], r.cameraPosition() ) > 12.0f )
            pts.push_back( path[static_cast<size_t>( i )] );
    const int n = static_cast<int>( pts.size() );
    if ( n < 2 ) return;
    auto alpha = [&]( float k )
    {
        Color c = look.m_color;
        c.a = static_cast<unsigned char>( static_cast<float>( c.a ) * k );
        return c;
    };
    if ( look.m_twined )
    {
        // Two strands about the ball's path. The turn hangs on the place in the world, so the ribbon once laid stays still.
        static constexpr Color other = { 255, 226, 176, 235 };
        for ( int s = 0; s < 2; ++s )
        {
            strand.clear();
            for ( int i = 0; i < n; ++i )
            {
                const Vector3 a = pts[static_cast<size_t>( std::max( i - 1, 0 ) )],
                              b = pts[static_cast<size_t>( std::min( i + 1, n - 1 ) )],
                              p = pts[static_cast<size_t>( i )];
                const Vector3 t = Vector3Normalize( b - a );
                Vector3       side = Vector3CrossProduct( t, { 0, 1, 0 } );
                side = Vector3Length( side ) < 1e-3f ? Vector3{ 1, 0, 0 } : Vector3Normalize( side );
                const Vector3 up = Vector3CrossProduct( side, t );
                const float d = Vector3Distance( r.cameraPosition(), p ),
                            wide =
                                ( 0.05f + 0.0052f * d ) * clampf( static_cast<float>( n - 1 - i ) / 6.0f, 0.0f, 1.0f );
                const float turn =
                    std::hypot( p.x - look.m_from.x, p.z - look.m_from.z ) * 0.42f + Pi * static_cast<float>( s );
                strand.push_back( p + ( side * std::sin( turn ) + up * std::cos( turn ) ) * wide );
            }
            const Color c = s == 0 ? look.m_color : other;
            r.drawRibbon( strand.data(), n, look.m_width, c, look.m_grow, 0.0f );
        }
        return;
    }
    // The halo over all of it, the core over its younger part, a glint right behind the ball.
    r.drawRibbon( pts.data(), n, look.m_width * ( look.m_perfect ? 3.4f : 2.8f ),
                  alpha( look.m_perfect ? 0.36f : 0.26f ), look.m_grow * ( look.m_perfect ? 3.2f : 2.6f ), 0.0f );
    r.drawRibbon( pts.data(), n, look.m_width, alpha( 0.8f ), look.m_grow * 0.8f, 0.0f );
    const int core = std::max( 2, n * 2 / 5 );
    r.drawRibbon( pts.data() + ( n - core ), core, look.m_width * 0.4f,
                  look.m_perfect ? Color{ 255, 232, 168, 235 } : Color{ 255, 255, 255, look.m_color.a },
                  look.m_grow * ( look.m_perfect ? 0.46f : 0.36f ), 0.0f );
}

}   // namespace evergreen
