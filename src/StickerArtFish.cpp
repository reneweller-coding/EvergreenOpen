/**
 * @file StickerArtFish.cpp
 * @brief The stickers of the page "By the water": nine fish, the old shoe, the lost golf ball, the message in a bottle;
 *        and the small fish and float of the fishing's panels.
 * @author Rene Weller
 */
#include "Fishing.h"
#include "MathUtil.h"
#include "StickerPen.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace evergreen
{

namespace
{

const Color Ink = { 52, 40, 34, 255 };        ///< lines, pupils
const Color Shine = { 255, 255, 255, 230 };   ///< a light on something round

/** @return a colour between two */
Color mixed( Color a, Color b, float k )
{
    k = clampf( k, 0.0f, 1.0f );
    auto one = [k]( unsigned char x, unsigned char y ) { return static_cast<unsigned char>( x + ( y - x ) * k ); };
    return { one( a.r, b.r ), one( a.g, b.g ), one( a.b, b.b ), one( a.a, b.a ) };
}

/** @brief A fish of the stickers: the nose at the left, u 0 (nose) .. 1 (the tail's root), v -1 (belly) .. 1 (back). */
struct SwimmerS
{
    float m_x0 = -0.66f, m_x1 = 0.36f;    ///< nose, tail root
    float m_y = 0.0f;                     ///< the middle line
    float m_up = 0.26f, m_down = 0.24f;   ///< half heights above and below the middle
    float m_fat = 0.42f;                  ///< where it is thickest (u)
    float m_root = 0.22f;                 ///< the tail's root, of the half height
    float m_nose = 0.62f;                 ///< how blunt the head is (smaller: blunter)

    /** @return the half height at u, of the greatest */
    float thick( float u ) const
    {
        if ( u < m_fat ) return std::pow( std::sin( 0.5f * Pi * u / m_fat ), m_nose );
        const float k = ( u - m_fat ) / ( 1.0f - m_fat );
        return m_root + ( 1.0f - m_root ) * ( 0.5f + 0.5f * std::cos( Pi * k ) );
    }
    /** @return x at u */
    float x( float u ) const { return m_x0 + ( m_x1 - m_x0 ) * u; }
    /** @return y at (u, v) */
    float y( float u, float v ) const { return m_y - v * thick( u ) * ( v > 0.0f ? m_up : m_down ); }

    /** @brief The body: an outline, then small patches coloured by col( u, v ). */
    void draw( const PenS &p, Color rim, const std::function<Color( float, float )> &col ) const
    {
        constexpr int N = 26, M = 8;
        for ( int i = 0; i < N; ++i )
        {
            const float a = static_cast<float>( i ) / N, b = static_cast<float>( i + 1 ) / N;
            p.line( x( a ), y( a, 1.0f ), x( b ), y( b, 1.0f ), 0.05f, rim );
            p.line( x( a ), y( a, -1.0f ), x( b ), y( b, -1.0f ), 0.05f, rim );
        }
        for ( int i = 0; i < N; ++i )
            for ( int j = 0; j < M; ++j )
            {
                const float a = static_cast<float>( i ) / N, b = static_cast<float>( i + 1 ) / N,
                            c = -1.0f + 2.0f * j / M, d = -1.0f + 2.0f * ( j + 1 ) / M;
                p.quad( x( a ), y( a, c ), x( b ), y( b, c ), x( b ), y( b, d ), x( a ), y( a, d ),
                        col( 0.5f * ( a + b ), 0.5f * ( c + d ) ) );
            }
    }

    /** @brief A fin on the back (up) or the belly from u0 to u1, h high, leaning back. */
    void fin( const PenS &p, bool up, float u0, float u1, float h, Color k, Color rim, float lean = 0.10f,
              bool spiny = false ) const
    {
        const float   s = up ? 1.0f : -1.0f;
        constexpr int N = 9;
        float         px = 0, py = 0, qx = 0, qy = 0;
        for ( int i = 0; i <= N; ++i )
        {
            const float t = static_cast<float>( i ) / N, u = lerpf( u0, u1, t ),
                        hh = h * ( spiny ? ( 0.55f + 0.45f * std::sin( ( 0.2f + 0.6f * t ) * Pi ) ) *
                                               ( i % 2 ? 0.78f : 1.0f )
                                         : std::sin( ( 0.16f + 0.76f * t ) * Pi ) );
            const float bx = x( u ), by = y( u, s * 0.86f ), tx = bx + lean, ty = by - s * hh;
            if ( i > 0 )
            {
                p.quad( px, py, bx, by, tx, ty, qx, qy, k );
                p.line( qx, qy, tx, ty, 0.03f, rim );
            }
            px = bx, py = by, qx = tx, qy = ty;
        }
    }

    /** @brief The tail: two lobes, fork 0 (round) .. 1 (deeply forked). */
    void tail( const PenS &p, float size, float fork, Color k, Color rim ) const
    {
        const float rx = x( 0.985f ), up = m_root * m_up * 0.9f, dn = m_root * m_down * 0.9f, ex = rx + size;
        for ( float s : { 1.0f, -1.0f } )
        {
            const float r = s > 0.0f ? up : dn, tipY = m_y - s * size * ( 0.62f + 0.18f * fork ),
                        midX = ex - size * 0.55f * fork;
            p.tri( rx, m_y - s * r, ex, tipY, midX, m_y, k );
            p.tri( rx, m_y - s * r, midX, m_y, rx, m_y, k );
            if ( fork < 0.3f ) p.ell( ex - 0.02f, m_y - s * size * 0.30f, 0.07f, size * 0.36f, k );
            p.line( rx, m_y - s * r, ex, tipY, 0.035f, rim );
            if ( fork >= 0.3f ) p.line( ex, tipY, midX, m_y, 0.03f, rim );
            for ( float q : { 0.35f, 0.65f } )
                p.line( lerpf( rx, midX, 0.4f ), m_y - s * r * 0.4f, lerpf( midX, ex, q ), lerpf( m_y, tipY, q ),
                        0.014f, rim );
        }
    }

    /** @brief The eye with a glint, a small smile. */
    void face( const PenS &p, float u, float v, float r, float time, Color ring, float mouth = 0.10f ) const
    {
        const float ex = x( u ), ey = y( u, v );
        const float blink = std::fmod( time + m_up * 11.0f, 4.7f ) < 0.13f ? 0.15f : 1.0f;
        p.circ( ex, ey, r * 1.35f, ring );
        p.ell( ex, ey, r, r * blink, Ink );
        if ( blink > 0.5f ) p.circ( ex - r * 0.3f, ey - r * 0.38f, r * 0.36f, Shine );
        p.arc( m_x0 + mouth * 0.75f, m_y - 0.01f, mouth, 0.45f, 1.5f, 0.028f, Ink, 6 );
    }
};

/** @return back, side, belly over v */
Color tones( Color back, Color side, Color belly, float v )
{
    return v > 0.0f ? mixed( side, back, ( v - 0.15f ) * 1.6f ) : mixed( side, belly, ( -v - 0.05f ) * 1.6f );
}

/** @brief Little waves under the fish. */
void waves( const PenS &p, float y, Color k )
{
    for ( int r = 0; r < 2; ++r )
        for ( float x = -0.42f + 0.10f * r; x < 0.36f; x += 0.20f )
            p.arc( x, y + 0.13f * r, 0.10f, Pi * 0.15f, Pi * 0.85f, 0.028f, k, 6 );
}

/** @brief The old shoe: a laced boot, worn, a toe that smiles. */
void shoe( const PenS &p )
{
    const Color leather = { 150, 100, 62, 255 }, dark = { 104, 66, 42, 255 }, sole = { 72, 56, 50, 255 },
                lace = { 246, 232, 196, 255 };
    p.quad( -0.02f, -0.52f, 0.50f, -0.48f, 0.52f, 0.30f, -0.10f, 0.30f, leather );
    p.ell( -0.26f, 0.14f, 0.42f, 0.24f, leather );
    p.ell( -0.46f, 0.18f, 0.20f, 0.17f, mixed( leather, { 210, 160, 110, 255 }, 0.45f ) );   // the worn toe
    p.quad( -0.66f, 0.28f, 0.54f, 0.28f, 0.54f, 0.42f, -0.62f, 0.42f, sole );
    p.quad( 0.26f, 0.42f, 0.54f, 0.42f, 0.54f, 0.52f, 0.26f, 0.52f, sole );
    p.ell( 0.24f, -0.50f, 0.27f, 0.08f, dark );                                            // the opening
    p.tri( 0.00f, -0.50f, -0.14f, -0.66f, 0.12f, -0.54f, mixed( leather, dark, 0.4f ) );   // the tongue
    for ( int i = 0; i < 4; ++i )
    {
        const float y = -0.38f + 0.13f * i, x = -0.02f - 0.035f * i;
        p.line( x, y, x + 0.20f, y + 0.05f, 0.04f, lace );
        p.circ( x + 0.20f, y + 0.05f, 0.025f, dark );
    }
    p.arc( -0.06f, -0.52f, 0.12f, Pi * 0.7f, Pi * 1.7f, 0.032f, lace, 8 );   // a loose loop
    p.box( 0.24f, -0.12f, 0.18f, 0.18f, { 196, 88, 70, 255 } );              // a patch
    for ( int i = 0; i < 3; ++i ) p.line( 0.22f, -0.09f + 0.06f * i, 0.27f, -0.09f + 0.06f * i, 0.018f, lace );
    p.line( -0.10f, 0.10f, 0.08f, 0.16f, 0.02f, dark );
    p.circ( 0.60f, 0.10f, 0.045f, { 150, 200, 230, 255 } );   // it drips
    p.circ( 0.64f, 0.26f, 0.035f, { 150, 200, 230, 255 } );
    p.arc( 0.36f, 0.32f, 0.13f, Pi * 1.05f, Pi * 1.8f, 0.05f, { 108, 158, 84, 255 }, 8 );   // a bit of weed
}

/** @brief The lost golf ball with a leaf of duckweed and a number. */
void golfBall( const PenS &p )
{
    p.circ( 0.02f, 0.00f, 0.50f, { 176, 178, 184, 255 } );
    p.circ( 0.00f, -0.02f, 0.48f, { 252, 252, 250, 255 } );
    for ( int i = -3; i <= 3; ++i )
        for ( int j = -3; j <= 3; ++j )
        {
            const float x = 0.125f * i + ( j % 2 ? 0.062f : 0.0f ), y = 0.110f * j - 0.02f,
                        d = std::hypot( x, y + 0.02f );
            if ( d < 0.42f ) p.circ( x, y, 0.030f * ( 1.0f - 0.5f * d ), { 214, 216, 222, 255 } );
        }
    p.ell( -0.22f, -0.26f, 0.13f, 0.08f, { 255, 255, 255, 240 }, -0.6f );
    p.arc( -0.02f, 0.02f, 0.42f, 0.35f, 1.35f, 0.07f, { 120, 172, 84, 255 }, 8 );   // moss at its foot
    p.ell( 0.24f, 0.34f, 0.12f, 0.07f, { 104, 164, 76, 255 }, 0.5f );
    p.ell( 0.40f, 0.22f, 0.09f, 0.055f, { 132, 186, 92, 255 }, -0.4f );
    p.arc( -0.16f, 0.04f, 0.028f, 0.0f, 2.0f * Pi, 0.03f, Ink, 8 );   // two eyes and a small mouth
    p.arc( 0.14f, 0.04f, 0.028f, 0.0f, 2.0f * Pi, 0.03f, Ink, 8 );
    p.arc( -0.01f, 0.09f, 0.075f, 0.4f, Pi - 0.4f, 0.03f, Ink, 8 );
}

/** @brief The message in a bottle, lying on a wave. */
void bottle( const PenS &p )
{
    const Color glass = { 126, 190, 158, 235 }, edge = { 74, 138, 112, 255 }, paper = { 252, 240, 208, 255 };
    auto        at = []( float x, float y )
    { return Vector2{ x * 0.82f + y * 0.57f, -x * 0.57f + y * 0.82f }; };   // turned a little
    auto quad = [&]( float x0, float y0, float x1, float y1, float h0, float h1, Color k )
    {
        const Vector2 a = at( x0, y0 - h0 ), b = at( x1, y1 - h1 ), c = at( x1, y1 + h1 ), d = at( x0, y0 + h0 );
        p.quad( a.x, a.y, b.x, b.y, c.x, c.y, d.x, d.y, k );
    };
    quad( -0.58f, 0.0f, 0.22f, 0.0f, 0.25f, 0.25f, edge );
    quad( 0.22f, 0.0f, 0.42f, 0.0f, 0.25f, 0.11f, edge );
    quad( 0.42f, 0.0f, 0.62f, 0.0f, 0.11f, 0.11f, edge );
    quad( -0.55f, 0.0f, 0.22f, 0.0f, 0.215f, 0.215f, glass );
    quad( 0.22f, 0.0f, 0.42f, 0.0f, 0.215f, 0.078f, glass );
    quad( 0.42f, 0.0f, 0.60f, 0.0f, 0.078f, 0.078f, glass );
    quad( 0.60f, 0.0f, 0.74f, 0.0f, 0.085f, 0.075f, { 206, 156, 98, 255 } );    // the cork
    quad( -0.42f, 0.02f, 0.10f, 0.02f, 0.125f, 0.125f, paper );                 // the rolled letter
    quad( -0.20f, 0.02f, -0.12f, 0.02f, 0.14f, 0.14f, { 214, 78, 70, 255 } );   // its ribbon
    for ( float q : { -0.42f, 0.10f } )
    {
        const Vector2 c = at( q, 0.02f );
        p.ell( c.x, c.y, 0.045f, 0.125f, mixed( paper, { 190, 160, 110, 255 }, 0.45f ), -0.61f );
    }
    const Vector2 g0 = at( -0.48f, -0.15f ), g1 = at( 0.12f, -0.15f );
    p.line( g0.x, g0.y, g1.x, g1.y, 0.035f, { 255, 255, 255, 190 } );
}

}   // namespace

Color fishStickerColor( int fish )
{
    switch ( static_cast<FishE>( fish ) )
    {
    case FishE::MACKEREL: return { 206, 232, 250, 255 };
    case FishE::FLOUNDER: return { 222, 236, 240, 255 };
    case FishE::CATFISH: return { 214, 232, 220, 255 };
    case FishE::KOI: return { 198, 232, 236, 255 };
    case FishE::SHOE: return { 244, 234, 208, 255 };
    case FishE::GOLF_BALL: return { 206, 234, 206, 255 };
    case FishE::BOTTLE: return { 252, 236, 206, 255 };
    default: return { 210, 238, 240, 255 };
    }
}

void fishSticker( const PenS &p, int fish, float time )
{
    const Color water = { 120, 180, 210, 190 };
    SwimmerS    s;
    switch ( static_cast<FishE>( fish ) )
    {
    case FishE::ROACH:
    {
        const Color red = { 236, 96, 62, 255 }, rim = { 74, 96, 108, 255 }, redRim = { 176, 60, 40, 255 };
        s.m_up = 0.25f, s.m_down = 0.24f;
        waves( p, 0.46f, water );
        s.fin( p, true, 0.42f, 0.64f, 0.20f, red, redRim );
        s.fin( p, false, 0.42f, 0.56f, 0.15f, red, redRim );
        s.fin( p, false, 0.68f, 0.84f, 0.14f, red, redRim );
        s.tail( p, 0.32f, 0.8f, red, redRim );
        s.draw( p, rim,
                []( float u, float v )
                {
                    return mixed(
                        tones( { 98, 134, 150, 255 }, { 208, 222, 228, 255 }, { 250, 248, 240, 255 }, v ),
                        { 150, 172, 182, 255 },
                        u > 0.26f &&
                                std::sin( u * 82.0f ) *
                                        std::sin( v * 13.0f + ( std::fmod( u * 26.0f, 2.0f ) < 1.0f ? 0.0f : 1.6f ) ) >
                                    0.45f
                            ? 0.55f
                            : 0.0f );
                } );
        s.fin( p, false, 0.30f, 0.40f, 0.10f, red, redRim, 0.14f );
        s.face( p, 0.13f, 0.18f, 0.055f, time, { 250, 196, 90, 255 } );
        break;
    }
    case FishE::PERCH:
    {
        const Color red = { 240, 112, 48, 255 }, redRim = { 180, 72, 30, 255 }, rim = { 66, 86, 46, 255 };
        s.m_up = 0.29f, s.m_down = 0.24f, s.m_fat = 0.38f;
        waves( p, 0.46f, water );
        s.fin( p, true, 0.28f, 0.58f, 0.20f, { 142, 158, 96, 255 }, rim, 0.05f, true );
        s.fin( p, true, 0.62f, 0.80f, 0.15f, { 178, 180, 108, 255 }, rim );
        s.fin( p, false, 0.40f, 0.52f, 0.16f, red, redRim );
        s.fin( p, false, 0.66f, 0.80f, 0.14f, red, redRim );
        s.tail( p, 0.28f, 0.55f, red, redRim );
        s.draw( p, rim,
                []( float u, float v )
                {
                    const float bar =
                        std::sin( u * 37.0f - 1.0f ) > 0.30f && u > 0.24f && v > -0.42f - 0.2f * std::sin( u * 37.0f )
                            ? 0.80f
                            : 0.0f;
                    return mixed( tones( { 92, 122, 64, 255 }, { 200, 196, 96, 255 }, { 252, 242, 208, 255 }, v ),
                                  { 56, 80, 46, 255 }, bar );
                } );
        s.fin( p, false, 0.28f, 0.37f, 0.09f, { 250, 190, 110, 255 }, redRim, 0.13f );
        s.face( p, 0.14f, 0.22f, 0.055f, time, { 250, 206, 96, 255 } );
        break;
    }
    case FishE::CARP:
    {
        const Color f = { 206, 134, 74, 255 }, rim = { 122, 80, 36, 255 };
        s.m_up = 0.31f, s.m_down = 0.29f, s.m_x0 = -0.68f, s.m_nose = 0.56f;
        waves( p, 0.52f, water );
        s.fin( p, true, 0.36f, 0.80f, 0.15f, f, rim, 0.08f );
        s.fin( p, false, 0.42f, 0.54f, 0.14f, f, rim );
        s.fin( p, false, 0.68f, 0.82f, 0.14f, f, rim );
        s.tail( p, 0.32f, 0.7f, f, rim );
        s.draw( p, rim, []( float, float v )
                { return tones( { 148, 104, 50, 255 }, { 226, 174, 82, 255 }, { 252, 230, 176, 255 }, v ); } );
        for ( int i = 0; i < 6; ++i )   // its big scales
            for ( int j = -2; j <= 2; ++j )
            {
                const float u = 0.34f + 0.095f * i + ( j % 2 ? 0.047f : 0.0f ), v = 0.34f * j;
                if ( u < 0.90f && std::fabs( v ) < 0.8f )
                    p.arc( s.x( u ), s.y( u, v ), 0.055f, -1.2f, 1.2f, 0.018f, { 168, 116, 52, 230 }, 5 );
            }
        p.arc( s.x( 0.22f ), 0.0f, 0.19f, -1.0f, 1.0f, 0.026f, rim, 8 );
        s.face( p, 0.14f, 0.26f, 0.052f, time, { 252, 226, 150, 255 }, 0.09f );
        p.line( -0.63f, 0.09f, -0.68f, 0.20f, 0.028f, rim );   // the barbels
        p.line( -0.58f, 0.13f, -0.60f, 0.23f, 0.028f, rim );
        break;
    }
    case FishE::PIKE:
    {
        const Color f = { 206, 150, 84, 255 }, rim = { 62, 82, 42, 255 };
        s.m_x0 = -0.78f, s.m_x1 = 0.46f, s.m_up = 0.155f, s.m_down = 0.15f, s.m_fat = 0.52f, s.m_nose = 1.0f,
        s.m_root = 0.34f;
        waves( p, 0.36f, water );
        s.fin( p, true, 0.74f, 0.92f, 0.17f, f, rim );
        s.fin( p, false, 0.74f, 0.90f, 0.15f, f, rim );
        s.fin( p, false, 0.50f, 0.60f, 0.12f, f, rim );
        s.tail( p, 0.26f, 0.7f, f, rim );
        s.draw( p, rim, []( float, float v )
                { return tones( { 82, 108, 56, 255 }, { 146, 166, 82, 255 }, { 248, 242, 212, 255 }, v ); } );
        for ( int i = 0; i < 9; ++i )
            for ( int j = -1; j <= 1; ++j )
            {
                const float u = 0.36f + 0.066f * i + ( j ? 0.033f : 0.0f );
                if ( u < 0.93f ) p.ell( s.x( u ), s.y( u, 0.10f + 0.45f * j ), 0.026f, 0.015f, { 232, 230, 156, 255 } );
            }
        p.line( -0.76f, 0.02f, -0.50f, 0.045f, 0.026f, rim );   // the long mouth, turned up at its corner
        p.line( -0.50f, 0.045f, -0.47f, 0.02f, 0.026f, rim );
        for ( float x : { -0.70f, -0.63f, -0.56f } )
            p.tri( x - 0.015f, 0.026f, x + 0.015f, 0.030f, x, 0.062f, { 255, 255, 255, 255 } );
        p.circ( s.x( 0.26f ), -0.055f, 0.058f, { 246, 214, 100, 255 } );
        p.circ( s.x( 0.26f ), -0.055f, 0.040f, Ink );
        p.circ( s.x( 0.26f ) - 0.012f, -0.070f, 0.014f, Shine );
        break;
    }
    case FishE::TROUT:
    {
        const Color f = { 224, 172, 100, 255 }, rim = { 104, 78, 44, 255 };
        s.m_x0 = -0.72f, s.m_x1 = 0.40f, s.m_up = 0.21f, s.m_down = 0.20f, s.m_root = 0.34f;
        waves( p, 0.42f, water );
        s.fin( p, true, 0.42f, 0.58f, 0.15f, f, rim );
        s.fin( p, true, 0.80f, 0.87f, 0.09f, { 240, 126, 84, 255 }, rim );
        s.fin( p, false, 0.48f, 0.58f, 0.13f, f, rim );
        s.fin( p, false, 0.74f, 0.86f, 0.12f, f, rim );
        s.tail( p, 0.27f, 0.35f, f, rim );
        s.draw( p, rim, []( float, float v )
                { return tones( { 136, 108, 62, 255 }, { 226, 188, 104, 255 }, { 254, 242, 210, 255 }, v ); } );
        for ( int i = 0; i < 9; ++i )
        {
            const float u = 0.30f + 0.070f * i;
            p.circ( s.x( u ), s.y( u, 0.62f - 0.18f * ( i % 2 ) ), 0.021f, { 78, 56, 46, 255 } );
            if ( i % 2 == 0 )
            {
                p.circ( s.x( u + 0.03f ), s.y( u, 0.02f ), 0.034f,
                        { 252, 236, 206, 255 } );   // red spots in pale rings
                p.circ( s.x( u + 0.03f ), s.y( u, 0.02f ), 0.021f, { 230, 72, 52, 255 } );
            }
        }
        s.face( p, 0.13f, 0.20f, 0.050f, time, { 250, 214, 120, 255 } );
        break;
    }
    case FishE::CATFISH:
    {
        const Color f = { 128, 132, 138, 255 }, rim = { 52, 58, 68, 255 };
        s.m_x0 = -0.72f, s.m_x1 = 0.56f, s.m_up = 0.23f, s.m_down = 0.25f, s.m_fat = 0.26f, s.m_root = 0.18f,
        s.m_nose = 0.50f;
        waves( p, 0.44f, water );
        s.fin( p, true, 0.34f, 0.42f, 0.11f, f, rim );
        s.fin( p, false, 0.52f, 0.97f, 0.10f, f, rim, 0.05f );
        s.tail( p, 0.17f, 0.0f, f, rim );
        s.draw( p, rim,
                []( float u, float v )
                {
                    return mixed( tones( { 72, 80, 92, 255 }, { 116, 124, 126, 255 }, { 238, 230, 210, 255 }, v ),
                                  { 62, 68, 78, 255 },
                                  v > -0.2f && std::sin( u * 31.0f + 2.0f ) * std::sin( v * 5.0f + u * 14.0f ) > 0.35f
                                      ? 0.5f
                                      : 0.0f );
                } );
        s.fin( p, false, 0.24f, 0.33f, 0.10f, f, rim, 0.14f );
        p.arc( -0.52f, -0.02f, 0.18f, 0.55f, 2.2f, 0.032f, rim, 10 );   // a wide, content mouth
        p.circ( s.x( 0.17f ), s.y( 0.17f, 0.36f ), 0.050f, { 246, 214, 130, 255 } );
        p.circ( s.x( 0.17f ), s.y( 0.17f, 0.36f ), 0.035f, Ink );
        p.circ( s.x( 0.17f ) - 0.01f, s.y( 0.17f, 0.36f ) - 0.012f, 0.013f, Shine );
        p.arc( -0.60f, 0.12f, 0.20f, Pi * 0.95f, Pi * 1.5f, 0.026f, rim, 9 );   // the long whiskers
        p.arc( -0.42f, 0.36f, 0.22f, Pi * 0.75f, Pi * 1.35f, 0.026f, rim, 9 );
        break;
    }
    case FishE::KOI:
    {
        const Color f = { 255, 226, 206, 255 }, rim = { 206, 120, 84, 255 }, orange = { 242, 104, 44, 255 };
        s.m_up = 0.26f, s.m_down = 0.26f;
        p.ell( 0.42f, 0.56f, 0.22f, 0.08f, { 116, 180, 104, 255 } );   // a lily pad with its flower
        p.tri( 0.42f, 0.56f, 0.62f, 0.50f, 0.62f, 0.59f, fishStickerColor( fish ) );
        for ( float a : { -0.6f, 0.0f, 0.6f } )
            p.ell( 0.34f + 0.07f * std::sin( a ), 0.47f - 0.05f * std::cos( a ), 0.035f, 0.075f, { 252, 190, 214, 255 },
                   a );
        waves( p, 0.50f, water );
        s.fin( p, true, 0.36f, 0.70f, 0.15f, { 252, 168, 116, 255 }, rim, 0.08f );
        s.fin( p, false, 0.66f, 0.80f, 0.14f, f, rim );
        s.tail( p, 0.34f, 0.6f, f, rim );
        s.draw( p, rim,
                [&]( float u, float v )
                {
                    auto patch = [&]( float pu, float pv, float ru, float rv )
                    {
                        return std::hypot( ( u - pu ) / ru, ( v - pv ) / rv ) +
                                   0.10f * std::sin( u * 40.0f + v * 6.0f ) <
                               1.0f;
                    };
                    Color c = mixed( { 255, 250, 242, 255 }, { 250, 226, 212, 255 }, -v );
                    if ( patch( 0.16f, 0.75f, 0.12f, 0.75f ) || patch( 0.50f, 0.65f, 0.16f, 1.0f ) ||
                         patch( 0.86f, 0.1f, 0.11f, 1.2f ) )
                        c = orange;
                    if ( patch( 0.34f, 0.65f, 0.045f, 0.34f ) || patch( 0.70f, 0.55f, 0.050f, 0.36f ) )
                        c = { 62, 56, 66, 255 };
                    return c;
                } );
        p.ell( s.x( 0.34f ), 0.15f, 0.15f, 0.075f, f, 0.55f );
        s.face( p, 0.13f, 0.10f, 0.055f, time, { 255, 244, 226, 255 } );
        p.line( -0.61f, 0.08f, -0.66f, 0.18f, 0.024f, rim );
        break;
    }
    case FishE::MACKEREL:
    {
        const Color f = { 128, 170, 180, 255 }, rim = { 30, 74, 94, 255 };
        s.m_x0 = -0.76f, s.m_x1 = 0.44f, s.m_up = 0.175f, s.m_down = 0.18f, s.m_nose = 0.80f, s.m_root = 0.16f;
        waves( p, 0.38f, { 84, 150, 204, 210 } );
        s.fin( p, true, 0.32f, 0.46f, 0.14f, f, rim );
        s.fin( p, true, 0.62f, 0.72f, 0.09f, f, rim );
        s.fin( p, false, 0.62f, 0.72f, 0.08f, f, rim );
        s.tail( p, 0.27f, 1.0f, f, rim );
        s.draw( p, rim,
                []( float u, float v )
                {
                    return mixed( tones( { 48, 138, 152, 255 }, { 204, 226, 230, 255 }, { 254, 252, 246, 255 }, v ),
                                  { 24, 58, 82, 255 },
                                  v > 0.10f && u > 0.20f && std::sin( u * 74.0f + 2.2f * std::sin( v * 5.0f ) ) > 0.10f
                                      ? 0.85f
                                      : 0.0f );
                } );
        s.fin( p, false, 0.28f, 0.36f, 0.06f, f, rim, 0.12f );
        s.face( p, 0.14f, 0.12f, 0.048f, time, { 250, 240, 190, 255 } );
        break;
    }
    case FishE::FLOUNDER:
    {
        // Flat on the sand, both eyes on top.
        const Color skin = { 184, 146, 98, 255 }, fin = { 212, 178, 128, 255 }, rim = { 122, 90, 56, 255 };
        p.ell( 0.0f, 0.46f, 0.60f, 0.12f, { 240, 222, 178, 255 } );
        for ( int i = 0; i < 26; ++i )
        {
            const float a = 2.0f * Pi * i / 26.0f, k = 1.0f + ( i % 2 ? 0.05f : 0.0f );
            p.tri( -0.10f, 0.02f, -0.10f + std::cos( a ) * 0.56f * k, 0.02f + std::sin( a ) * 0.40f * k,
                   -0.10f + std::cos( a + 0.26f ) * 0.56f * k, 0.02f + std::sin( a + 0.26f ) * 0.40f * k,
                   i % 2 ? fin : mixed( fin, rim, 0.25f ) );
        }
        p.tri( 0.36f, 0.02f, 0.72f, -0.18f, 0.72f, 0.22f, fin );
        for ( float y : { -0.12f, 0.02f, 0.15f } ) p.line( 0.46f, 0.02f + y * 0.3f, 0.71f, 0.02f + y, 0.018f, rim );
        p.ell( -0.10f, 0.02f, 0.47f, 0.31f, rim );
        p.ell( -0.10f, 0.02f, 0.445f, 0.285f, skin );
        const float dots[8][2] = { { 0.02f, -0.12f }, { 0.18f, 0.02f },  { -0.02f, 0.14f }, { 0.10f, 0.17f },
                                   { -0.14f, 0.02f }, { 0.22f, -0.10f }, { -0.22f, 0.18f }, { 0.06f, 0.03f } };
        for ( const auto &d : dots ) p.circ( d[0], d[1], 0.030f, { 236, 132, 62, 255 } );
        for ( float x : { -0.40f, -0.24f } )
        {
            p.circ( x, -0.14f, 0.075f, mixed( skin, { 240, 214, 160, 255 }, 0.5f ) );
            p.circ( x, -0.15f, 0.048f, Ink );
            p.circ( x - 0.014f, -0.168f, 0.017f, Shine );
        }
        p.arc( -0.44f, 0.00f, 0.08f, 0.3f, 2.0f, 0.028f, rim, 7 );
        break;
    }
    case FishE::SHOE: shoe( p ); break;
    case FishE::GOLF_BALL:
        waves( p, 0.50f, water );
        golfBall( p );
        break;
    case FishE::BOTTLE:
        bottle( p );
        waves( p, 0.42f, { 84, 150, 204, 230 } );
        break;
    default: break;
    }
}

void drawFishIcon( Vector2 c, float r, Color tint )
{
    PenS p;
    p.m_c = c;
    p.m_r = r;
    p.ell( -0.16f, 0.0f, 0.78f, 0.46f, tint );
    p.tri( 0.42f, 0.0f, 1.0f, -0.52f, 1.0f, 0.52f, tint );
    p.tri( -0.10f, -0.36f, 0.34f, -0.72f, 0.34f, -0.24f, tint );
    p.circ( -0.52f, -0.10f, 0.13f, { 255, 252, 240, 255 } );
}

void drawFloatIcon( Vector2 c, float r )
{
    PenS p;
    p.m_c = c;
    p.m_r = r;
    p.line( 0.0f, -1.25f, 0.0f, 1.1f, 0.20f, Ink );
    p.ell( 0.0f, 0.0f, 0.66f, 0.80f, Ink );
    p.ell( 0.0f, 0.0f, 0.54f, 0.68f, { 255, 252, 244, 255 } );
    for ( int i = 0; i < 12; ++i )   // the red upper half
    {
        const float a = Pi + Pi * i / 12.0f, b = Pi + Pi * ( i + 1 ) / 12.0f;
        p.tri( 0.0f, 0.0f, std::cos( a ) * 0.54f, std::sin( a ) * 0.68f, std::cos( b ) * 0.54f, std::sin( b ) * 0.68f,
               { 226, 66, 52, 255 } );
    }
}

}   // namespace evergreen
