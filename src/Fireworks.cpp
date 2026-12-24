/**
 * @file Fireworks.cpp
 * @brief Soft fireworks (Fireworks.h).
 * @author Rene Weller
 */
#include "Fireworks.h"

#include "Audio.h"
#include "Critters.h"
#include "MathUtil.h"
#include "Renderer.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @brief A flower's two colours by night. */
struct ColoursS
{
    Color m_first, m_second;
};

const ColoursS Pairs[] = {
    { { 255, 88, 118, 255 }, { 255, 206, 140, 255 } },  { { 84, 176, 255, 255 }, { 214, 236, 255, 255 } },
    { { 255, 196, 78, 255 }, { 255, 236, 176, 255 } },  { { 104, 232, 128, 255 }, { 244, 240, 130, 255 } },
    { { 188, 118, 255, 255 }, { 255, 168, 214, 255 } }, { { 255, 142, 62, 255 }, { 255, 222, 128, 255 } }
};
constexpr int PairCount = static_cast<int>( sizeof( Pairs ) / sizeof( Pairs[0] ) );

/** @return how many stars a flower has */
int starsOf( FireworkE k )
{
    switch ( k )
    {
    case FireworkE::WILLOW: return 46;
    case FireworkE::RING: return 48;
    case FireworkE::HEART: return 54;
    case FireworkE::CLOVER: return 56;
    default: return 88;
    }
}

/** @return how long it glows (s) */
float lifeOf( FireworkE k )
{
    return k == FireworkE::WILLOW ? FireworkLife : k == FireworkE::CHRYSANTHEMUM ? 2.5f : 2.7f;
}

}   // namespace

void Fireworks::start( const FireworkShowS &show )
{
    m_show = show;
    m_rockets.clear();
    m_first = m_heardRise = m_heardOpen = 0;
    m_time = 0.0f;
    m_next = FireworkRise + 0.2f;
    m_on = true;
}

void Fireworks::stop()
{
    m_on = false;
    m_rockets.clear();
    m_first = m_heardRise = m_heardOpen = 0;
}

void Fireworks::planTo( float t )
{
    const Vector3 to = m_show.m_centre - m_show.m_eye;
    const float   flat = std::max( std::hypot( to.x, to.z ), 1.0f );
    const Vector3 side = { to.z / flat, 0.0f, -to.x / flat };
    while ( m_next < t && ( m_show.m_length <= 0.0f || m_next < m_show.m_length ) )
    {
        const int i = static_cast<int>( m_rockets.size() );
        Rng       rng( m_show.m_seed * 9176u + static_cast<unsigned>( i ) * 131u + 7u );
        RocketS   k;
        k.m_open = m_next;
        k.m_seed = m_show.m_seed * 77u + static_cast<unsigned>( i ) * 31u;
        // left, right and the middle in turn, never two over each other
        static const float place[5] = { -0.2f, 0.62f, -0.78f, 0.24f, 0.95f };
        const float x = ( place[i % 5] * ( i / 5 % 2 ? -1.0f : 1.0f ) + rng.range( -0.13f, 0.13f ) ) * m_show.m_width;
        k.m_at = m_show.m_centre + side * x + Vector3{ 0.0f, rng.range( -1.0f, 1.0f ) * m_show.m_height, 0.0f } +
                 Vector3Normalize( to ) * rng.range( -8.0f, 8.0f );
        static const FireworkE order[8] = { FireworkE::CHRYSANTHEMUM, FireworkE::RING,          FireworkE::WILLOW,
                                            FireworkE::HEART,         FireworkE::CHRYSANTHEMUM, FireworkE::CLOVER,
                                            FireworkE::WILLOW,        FireworkE::CHRYSANTHEMUM };
        k.m_kind = order[( i + ( m_show.m_quiet ? m_show.m_seed : 0u ) ) % 8];
        k.m_colour = ( i * 5 + static_cast<int>( m_show.m_seed % 6u ) ) % PairCount;
        if ( k.m_kind == FireworkE::HEART ) k.m_colour = 0;
        if ( k.m_kind == FireworkE::CLOVER ) k.m_colour = 3;
        if ( k.m_kind == FireworkE::WILLOW ) k.m_colour = 2;
        const float far = Vector3Distance( k.m_at, m_show.m_eye );
        k.m_size = far * ( m_show.m_quiet ? 0.108f : 0.15f ) *
                   ( k.m_kind == FireworkE::HEART || k.m_kind == FireworkE::CLOVER ? 0.88f : 1.0f ) *
                   rng.range( 0.85f, 1.18f );
        m_rockets.push_back( k );
        float gap = 0.0f;
        if ( m_show.m_quiet )
            gap = rng.range( 3.2f, 6.5f );
        else
        {
            // it starts with single ones, grows, and ends in a fuller sky; a short rest after every five
            const float u = m_show.m_length > 0.0f ? clampf( m_next / m_show.m_length, 0.0f, 1.0f ) : 0.5f;
            gap = lerpf( 1.35f, FireworkGap, smooth01( u * 1.25f ) ) + rng.range( 0.0f, 0.3f ) +
                  ( i % 5 == 4 && u < 0.7f ? 0.7f : 0.0f );
        }
        m_next += std::max( gap, FireworkGap );
    }
}

void Fireworks::update( float dt, Audio *audio )
{
    if ( !m_on ) return;
    m_time += dt;
    planTo( m_time + FireworkRise + 0.5f );
    while ( m_first < m_rockets.size() && m_time > m_rockets[m_first].m_open + FireworkLife + 0.2f ) ++m_first;
    const float soft = m_show.m_quiet ? 0.45f : 1.0f;
    for ( ; m_heardRise < m_rockets.size() && m_time >= m_rockets[m_heardRise].m_open - FireworkRise; ++m_heardRise )
        if ( audio && m_heardRise % 2 == 0 )
            audio->play( SoundE::FIREWORK_RISE, soft );   // every other one: never a wall of whistles
    // far away: the puff comes a moment after the light
    for ( ; m_heardOpen < m_rockets.size() && m_time >= m_rockets[m_heardOpen].m_open + 0.22f; ++m_heardOpen )
        if ( audio )
            audio->play( SoundE::FIREWORK_BURST,
                         soft * ( m_rockets[m_heardOpen].m_kind == FireworkE::WILLOW ? 1.0f : 0.8f ) );
    if ( m_show.m_length > 0.0f && m_time > m_show.m_length + FireworkLife + 0.5f ) m_on = false;
}

void Fireworks::draw( Renderer &r, float dark ) const
{
    if ( !m_on || r.inShadowPass() ) return;
    static std::vector<Vector3> pts;
    static std::vector<Color>   cols;
    static std::vector<float>   rads;
    pts.clear(), cols.clear(), rads.clear();
    auto dot = [&]( Vector3 p, float rad, Color c, float a )
    {
        if ( a <= 0.01f ) return;
        pts.push_back( p ), rads.push_back( rad );
        cols.push_back( { c.r, c.g, c.b, static_cast<unsigned char>( 255.0f * clampf( a, 0.0f, 1.0f ) ) } );
    };
    const bool mirror = r.inReflection();
    for ( size_t i = m_first; i < m_rockets.size(); ++i )
    {
        const RocketS &k = m_rockets[i];
        const float    t = m_time - k.m_open;
        if ( t < -FireworkRise ) break;
        const float far = Vector3Distance( k.m_at, r.cameraPosition() ),
                    unit = far * 0.0021f;   // a star's size in the picture stays the same
        if ( t < 0.0f )
        {
            // the rocket: a spark with a short golden tail, slowing as it climbs, dimming before it opens
            for ( int j = 0; j < 9; ++j )
            {
                const float u = 1.0f + ( t - 0.03f * j ) / FireworkRise;
                if ( u < 0.0f ) break;
                const float   up = 1.0f - ( 1.0f - u ) * ( 1.0f - u );
                const Vector3 p = { k.m_at.x + std::sin( u * 9.0f + i ) * 0.25f, lerpf( m_show.m_ground, k.m_at.y, up ),
                                    k.m_at.z };
                dot( p, unit * ( 1.5f - 0.1f * j ), { 255, 214, 140, 255 },
                     ( 0.7f - 0.07f * j ) * clampf( -t * 4.0f, 0.0f, 1.0f ) * clampf( u * 5.0f, 0.0f, 1.0f ) );
            }
            continue;
        }
        const float life = lifeOf( k.m_kind );
        if ( t > life ) continue;
        const ColoursS &c = Pairs[k.m_colour % PairCount];
        const float swell = smooth01( t / 0.26f ), fade = 1.0f - smooth01( ( t - life * 0.42f ) / ( life * 0.58f ) ),
                    light = swell * fade;
        // by day: fuller, deeper colours and a little smoke that stays
        auto tone = [&]( Color x ) { return mixColor( scaleColor( x, 0.94f ), x, dark ); };
        if ( dark < 0.6f && !mirror )
            for ( int j = 0; j < 5; ++j )
            {
                const float a = j * 1.2566f + k.m_seed;
                dot( k.m_at + Vector3{ std::cos( a ) * k.m_size * 0.3f, std::sin( a ) * k.m_size * 0.3f - 0.4f * t,
                                       std::sin( a ) * k.m_size * 0.3f },
                     k.m_size * ( 0.4f + 0.12f * t ), { 252, 250, 248, 255 }, 0.1f * ( 1.0f - dark ) * swell * fade );
            }
        // the glow in the middle: it swells and goes softly, never a flash
        dot( k.m_at, k.m_size * ( 0.55f + 0.35f * swell ), mixColor( c.m_first, c.m_second, 0.5f ),
             ( mirror ? 0.12f : 0.2f ) * smooth01( t / 0.35f ) * ( 1.0f - smooth01( ( t - 0.25f ) / 1.1f ) ) );
        const Vector3 to = Vector3Normalize( k.m_at - r.cameraPosition() );
        const Vector3 right = Vector3Normalize( Vector3CrossProduct( to, { 0, 1, 0 } ) ),
                      up = Vector3CrossProduct( right, to );
        const bool    willow = k.m_kind == FireworkE::WILLOW;
        const float   drag = willow ? 1.35f : 2.3f, sink = willow ? 2.9f : 1.0f;
        const int     n = starsOf( k.m_kind ), tail = mirror                                 ? 1
                                                      : willow                               ? 10
                                                      : k.m_kind == FireworkE::CHRYSANTHEMUM ? 6
                                                                                             : 3;
        const float   back = willow ? 0.085f : 0.05f;
        for ( int s = 0; s < n; ++s )
        {
            const float h1 = static_cast<float>(
                                 ( ( k.m_seed + static_cast<unsigned>( s ) * 7919u ) * 2654435761u ) >> 12 & 1023u ) /
                             1023.0f;
            Vector3     v{};
            bool        second = false;
            switch ( k.m_kind )
            {
            case FireworkE::RING:
                if ( s < 36 )
                {
                    // a ring leaning a little, each in its own way
                    const float a = 2.0f * Pi * s / 36.0f,
                                lean = 0.35f + 0.4f * std::sin( static_cast<float>( k.m_seed ) );
                    v = right * std::sin( a ) + ( up * std::cos( lean ) + to * std::sin( lean ) ) * std::cos( a );
                }
                else
                {
                    const float a = 2.0f * Pi * s / 12.0f;
                    v = ( right * std::sin( a ) + up * std::cos( a ) ) * ( 0.36f + 0.06f * ( s % 2 ) );
                    second = true;
                }
                break;
            case FireworkE::HEART:
            {
                const float a = 2.0f * Pi * s / n, sx = std::sin( a );
                v = right * ( 1.0f * sx * sx * sx ) + up * ( ( 13.0f * std::cos( a ) - 5.0f * std::cos( 2 * a ) -
                                                               2.0f * std::cos( 3 * a ) - std::cos( 4 * a ) ) /
                                                                 16.0f +
                                                             0.1f );
                second = s % 2 == 1;
                break;
            }
            case FireworkE::CLOVER:
            {
                // four hearts pointing at the middle; the last stars are the stalk
                if ( s >= 52 )
                    v = up * ( -0.35f - 0.17f * ( s - 52 ) ) + right * ( 0.05f * ( s - 52 ) );
                else
                {
                    const int   leaf = s % 4;
                    const float a = 0.785f + 1.5708f * leaf, w = 2.0f * Pi * ( s / 4 ) / 13.0f,
                                x = 0.44f * std::pow( std::sin( w ), 3.0f );
                    const float y = 0.56f + 0.027f * ( 13.0f * std::cos( w ) - 5.0f * std::cos( 2 * w ) -
                                                       2.0f * std::cos( 3 * w ) - std::cos( 4 * w ) );
                    v = right * ( std::cos( a ) * x + std::sin( a ) * y ) +
                        up * ( std::cos( a ) * y - std::sin( a ) * x );
                }
                second = s % 3 == 0;
                break;
            }
            default:
            {
                // evenly over a sphere (a golden spiral), each a little faster or slower
                const float y = 1.0f - 2.0f * ( s + 0.5f ) / n, q = std::sqrt( std::max( 0.0f, 1.0f - y * y ) ),
                            a = s * 2.39996f;
                v = Vector3{ std::cos( a ) * q, willow ? 0.25f + 0.75f * y * 0.8f : y, std::sin( a ) * q } *
                    ( willow ? 0.72f + 0.3f * h1 : 0.86f + 0.2f * h1 );
                second = s % 5 == 0;
                break;
            }
            }
            for ( int j = 0; j < tail; ++j )
            {
                const float q = t - back * j;
                if ( q < 0.0f ) break;
                const float   out = 1.0f - std::exp( -drag * q ),
                              drop = sink * ( q - ( 1.0f - std::exp( -1.2f * q ) ) / 1.2f );
                const Vector3 p = k.m_at + v * ( k.m_size * out ) - Vector3{ 0.0f, drop, 0.0f };
                const float   along = 1.0f - static_cast<float>( j ) / static_cast<float>( tail );
                Color         col = second ? c.m_second : c.m_first;
                if ( j == 0 )
                    col = mixColor( col, { 255, 252, 240, 255 },
                                    0.5f * ( 1.0f - smooth01( t / 0.7f ) ) );   // hot tips at first
                if ( willow )
                    col = mixColor( { 255, 236, 176, 255 }, { 240, 158, 70, 255 },
                                    clampf( ( q + 0.1f * j ) / life, 0.0f, 1.0f ) );
                // the stars twinkle softly as they go out, each at its own slow pace
                const float tw = 1.0f - 0.35f * smooth01( t / life ) *
                                            ( 0.5f + 0.5f * std::sin( t * ( 3.0f + 3.0f * h1 ) + 20.0f * h1 ) );
                dot( p, unit * ( j == 0 ? 1.75f : 1.25f * along + 0.35f ), tone( col ),
                     light * tw * ( j == 0 ? 1.0f : 0.5f * along ) );
                if ( j == 0 && !mirror && s % 2 == 0 ) dot( p, unit * 5.0f, tone( col ), 0.2f * light * dark );
            }
        }
    }
    // Before a dark sky they add their light, by day they cover it (added to a bright sky they would vanish).
    if ( !pts.empty() )
        r.drawSoftDots( pts.data(), cols.data(), rads.data(), static_cast<int>( pts.size() ), dark > 0.5f );
}

}   // namespace evergreen
