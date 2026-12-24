/**
 * @file StickerArt.cpp
 * @brief The stickers' art: a small pen in the badge's own frame (unit radius, turned with the sticker), the faces of
 *        the critter kinds and the moments' icons.
 * @author Rene Weller
 */
#include "StickerArt.h"

#include "Critters.h"
#include "Ui.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @brief Draws in the badge's frame: x right, y down, the badge's radius 1. */
struct PenS
{
    Vector2 m_c{};
    float   m_r = 1.0f;
    float   m_cos = 1.0f, m_sin = 0.0f;
    float   m_alpha = 1.0f;

    /** @return a point of the frame on the screen */
    Vector2 p( float x, float y ) const
    {
        return { m_c.x + ( x * m_cos - y * m_sin ) * m_r, m_c.y + ( x * m_sin + y * m_cos ) * m_r };
    }

    /** @return a colour with the sticker's alpha */
    Color c( Color k ) const
    {
        k.a = static_cast<unsigned char>( k.a * m_alpha );
        return k;
    }

    /** @brief A filled triangle (either winding). */
    void tri( Vector2 a, Vector2 b, Vector2 d, Color k ) const
    {
        const float cross = ( b.x - a.x ) * ( d.y - a.y ) - ( b.y - a.y ) * ( d.x - a.x );
        if ( cross > 0.0f ) DrawTriangle( a, d, b, c( k ) );
        else DrawTriangle( a, b, d, c( k ) );
    }

    /** @brief A triangle in the frame. */
    void tri( float x1, float y1, float x2, float y2, float x3, float y3, Color k ) const { tri( p( x1, y1 ), p( x2, y2 ), p( x3, y3 ), k ); }

    /** @brief A filled ellipse turned by ang within the frame. */
    void ell( float x, float y, float rx, float ry, Color k, float ang = 0.0f, int seg = 22 ) const
    {
        const Vector2 m = p( x, y );
        const float   ca = std::cos( ang ), sa = std::sin( ang );
        Vector2       prev{};
        for ( int i = 0; i <= seg; ++i )
        {
            const float   a = 2.0f * Pi * i / seg;
            const float   ex = std::cos( a ) * rx, ey = std::sin( a ) * ry;
            const Vector2 q = p( x + ex * ca - ey * sa, y + ex * sa + ey * ca );
            if ( i > 0 ) tri( m, prev, q, k );
            prev = q;
        }
    }

    /** @brief A circle. */
    void circ( float x, float y, float r, Color k ) const { DrawCircleV( p( x, y ), r * m_r, c( k ) ); }

    /** @brief A line. */
    void line( float x1, float y1, float x2, float y2, float w, Color k ) const { DrawLineEx( p( x1, y1 ), p( x2, y2 ), w * m_r, c( k ) ); }

    /** @brief An arc (a0 .. a1, rad, 0 = right, y down). */
    void arc( float x, float y, float r, float a0, float a1, float w, Color k, int seg = 14 ) const
    {
        for ( int i = 0; i < seg; ++i )
        {
            const float u0 = a0 + ( a1 - a0 ) * i / seg, u1 = a0 + ( a1 - a0 ) * ( i + 1 ) / seg;
            line( x + std::cos( u0 ) * r, y + std::sin( u0 ) * r, x + std::cos( u1 ) * r, y + std::sin( u1 ) * r, w, k );
            circ( x + std::cos( u1 ) * r, y + std::sin( u1 ) * r, w * 0.5f, k );
        }
    }

    /** @brief A quad (any winding). */
    void quad( float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, Color k ) const
    {
        tri( x1, y1, x2, y2, x3, y3, k );
        tri( x1, y1, x3, y3, x4, y4, k );
    }

    /** @brief A box, axis-aligned in the frame. */
    void box( float x, float y, float w, float h, Color k ) const { quad( x, y, x + w, y, x + w, y + h, x, y + h, k ); }
};

const Color Ink = { 52, 40, 34, 255 };
const Color White = { 255, 255, 255, 255 };
const Color Shine = { 255, 255, 255, 230 };
const Color Blush = { 255, 150, 150, 150 };

/** @brief Two friendly eyes with a sparkle (blinking now and then). */
void eyes( const PenS &p, float x, float y, float r, float time, Color iris = Ink )
{
    const float blink = std::fmod( time + x * 3.0f, 4.3f ) < 0.13f ? 0.2f : 1.0f;
    for ( float s : { -1.0f, 1.0f } )
    {
        p.ell( s * x, y, r, r * 1.15f * blink, iris );
        if ( blink > 0.5f ) p.circ( s * x + r * 0.35f, y - r * 0.4f, r * 0.38f, Shine );
    }
}

/** @brief Rosy cheeks. */
void cheeks( const PenS &p, float x, float y, float r )
{
    for ( float s : { -1.0f, 1.0f } ) p.ell( s * x, y, r, r * 0.65f, Blush );
}

/** @brief A small smile. */
void smile( const PenS &p, float y, float w )
{
    p.arc( -w * 0.5f, y, w * 0.5f, 0.2f, Pi - 0.2f, 0.045f, Ink, 8 );
    p.arc( w * 0.5f, y, w * 0.5f, 0.2f, Pi - 0.2f, 0.045f, Ink, 8 );
}

/** @brief A face of a critter kind. */
void critterFace( const PenS &p, CritterKindE k, float t )
{
    switch ( k )
    {
    case CritterKindE::SQUIRREL:
    {
        const Color fur = { 206, 104, 52, 255 }, cream = { 250, 226, 190, 255 };
        p.ell( 0.42f, -0.05f, 0.22f, 0.5f, { 226, 128, 66, 255 }, 0.5f );   // the tail behind
        for ( float s : { -1.0f, 1.0f } )
        {
            p.tri( s * 0.42f, -0.18f, s * 0.2f, -0.38f, s * 0.48f, -0.72f, fur );
            p.tri( s * 0.48f, -0.72f, s * 0.42f, -0.84f, s * 0.54f, -0.8f, fur );   // the tufts
        }
        p.ell( 0.0f, 0.05f, 0.52f, 0.48f, fur );
        p.ell( 0.0f, 0.22f, 0.3f, 0.24f, cream );
        eyes( p, 0.2f, -0.02f, 0.085f, t );
        p.ell( 0.0f, 0.12f, 0.07f, 0.05f, Ink );
        smile( p, 0.18f, 0.12f );
        cheeks( p, 0.33f, 0.16f, 0.09f );
        break;
    }
    case CritterKindE::SPARROW:
    {
        p.ell( 0.0f, 0.06f, 0.52f, 0.5f, { 168, 120, 78, 255 } );
        p.ell( 0.0f, -0.2f, 0.42f, 0.26f, { 132, 92, 62, 255 } );   // the cap
        for ( float s : { -1.0f, 1.0f } ) p.ell( s * 0.26f, 0.12f, 0.2f, 0.18f, { 236, 228, 214, 255 } );
        p.ell( 0.0f, 0.4f, 0.16f, 0.1f, { 60, 46, 40, 255 } );   // the bib
        eyes( p, 0.2f, 0.02f, 0.075f, t );
        p.tri( -0.08f, 0.12f, 0.08f, 0.12f, 0.0f, 0.28f, { 236, 170, 70, 255 } );
        break;
    }
    case CritterKindE::DUCK:
    {
        p.ell( 0.0f, 0.0f, 0.5f, 0.5f, { 46, 132, 88, 255 } );
        p.ell( 0.0f, 0.42f, 0.3f, 0.08f, White );   // the collar
        eyes( p, 0.2f, -0.08f, 0.075f, t );
        p.ell( 0.0f, 0.2f, 0.27f, 0.12f, { 246, 196, 64, 255 } );
        p.ell( 0.0f, 0.17f, 0.22f, 0.05f, { 255, 226, 120, 255 } );
        cheeks( p, 0.33f, 0.08f, 0.08f );
        break;
    }
    case CritterKindE::SWAN:
    {
        p.ell( 0.0f, 0.0f, 0.5f, 0.5f, { 250, 250, 246, 255 } );
        p.ell( 0.05f, 0.18f, 0.24f, 0.11f, { 242, 132, 60, 255 }, 0.2f );
        p.ell( -0.12f, 0.12f, 0.08f, 0.08f, Ink );   // the knob
        eyes( p, 0.22f, -0.1f, 0.07f, t );
        cheeks( p, 0.32f, 0.06f, 0.08f );
        break;
    }
    case CritterKindE::MOLE:
    {
        const Color velvet = { 76, 68, 74, 255 }, pink = { 246, 160, 170, 255 };
        p.ell( 0.0f, 0.05f, 0.54f, 0.48f, velvet );
        for ( float s : { -1.0f, 1.0f } ) p.ell( s * 0.42f, 0.4f, 0.16f, 0.1f, pink, s * 0.4f );   // the spade hands
        p.ell( 0.0f, 0.16f, 0.13f, 0.1f, pink );
        for ( int i = 0; i < 6; ++i ) p.circ( std::cos( i * 1.05f ) * 0.13f, 0.16f + std::sin( i * 1.05f ) * 0.1f, 0.04f, pink );
        for ( float s : { -1.0f, 1.0f } ) p.circ( s * 0.2f, -0.06f, 0.035f, Ink );
        cheeks( p, 0.3f, 0.1f, 0.07f );
        break;
    }
    case CritterKindE::RABBIT:
    {
        const Color fur = { 196, 176, 160, 255 }, pink = { 244, 176, 184, 255 };
        for ( float s : { -1.0f, 1.0f } )
        {
            p.ell( s * 0.2f, -0.55f, 0.13f, 0.4f, fur, s * 0.15f );
            p.ell( s * 0.2f, -0.52f, 0.06f, 0.28f, pink, s * 0.15f );
        }
        p.ell( 0.0f, 0.12f, 0.48f, 0.44f, fur );
        p.ell( 0.0f, 0.28f, 0.24f, 0.17f, { 250, 244, 236, 255 } );
        eyes( p, 0.2f, 0.04f, 0.08f, t );
        p.tri( -0.06f, 0.18f, 0.06f, 0.18f, 0.0f, 0.25f, pink );
        smile( p, 0.28f, 0.1f );
        cheeks( p, 0.32f, 0.22f, 0.08f );
        break;
    }
    case CritterKindE::HEDGEHOG:
    {
        const Color spikes = { 112, 82, 60, 255 }, face = { 236, 210, 176, 255 };
        for ( int i = 0; i < 11; ++i )
        {
            const float a = Pi * ( 1.05f + 0.9f * i / 10.0f );
            p.tri( std::cos( a - 0.18f ) * 0.4f, std::sin( a - 0.18f ) * 0.4f + 0.12f, std::cos( a + 0.18f ) * 0.4f, std::sin( a + 0.18f ) * 0.4f + 0.12f,
                   std::cos( a ) * 0.68f, std::sin( a ) * 0.68f + 0.12f, spikes );
        }
        p.ell( 0.0f, 0.0f, 0.5f, 0.34f, spikes );
        p.ell( 0.0f, 0.18f, 0.36f, 0.3f, face );
        p.ell( 0.0f, 0.36f, 0.12f, 0.1f, face );
        p.circ( 0.0f, 0.44f, 0.06f, Ink );
        eyes( p, 0.15f, 0.12f, 0.065f, t );
        cheeks( p, 0.26f, 0.27f, 0.07f );
        break;
    }
    case CritterKindE::FROG:
    {
        const Color green = { 110, 186, 84, 255 }, belly = { 206, 230, 150, 255 };
        for ( float s : { -1.0f, 1.0f } ) p.ell( s * 0.26f, -0.3f, 0.18f, 0.18f, green );
        p.ell( 0.0f, 0.08f, 0.56f, 0.4f, green );
        p.ell( 0.0f, 0.24f, 0.36f, 0.2f, belly );
        for ( float s : { -1.0f, 1.0f } ) p.circ( s * 0.26f, -0.3f, 0.12f, White );
        eyes( p, 0.26f, -0.3f, 0.07f, t );
        smile( p, 0.1f, 0.36f );
        cheeks( p, 0.4f, 0.12f, 0.08f );
        break;
    }
    case CritterKindE::FISH:
    {
        const Color body = { 244, 150, 70, 255 }, fin = { 250, 190, 110, 255 };
        p.tri( 0.36f, 0.0f, 0.72f, -0.32f, 0.72f, 0.32f, fin );
        p.ell( -0.05f, 0.0f, 0.48f, 0.34f, body );
        p.tri( -0.1f, -0.3f, 0.15f, -0.3f, 0.05f, -0.5f, fin );
        p.arc( 0.08f, 0.0f, 0.22f, -0.9f, 0.9f, 0.04f, { 255, 214, 160, 255 }, 6 );
        p.circ( -0.28f, -0.06f, 0.08f, White );
        p.circ( -0.28f, -0.06f, 0.05f, Ink );
        p.circ( -0.3f, -0.08f, 0.02f, Shine );
        p.arc( -0.4f, 0.1f, 0.06f, 0.2f, 2.6f, 0.03f, Ink, 5 );
        for ( int i = 0; i < 3; ++i ) p.circ( -0.62f - 0.06f * i, -0.2f - 0.12f * i, 0.03f + 0.01f * i, { 190, 226, 250, 220 } );
        break;
    }
    case CritterKindE::DACHSHUND:
    {
        const Color fur = { 168, 96, 52, 255 }, dark = { 122, 66, 36, 255 };
        for ( float s : { -1.0f, 1.0f } ) p.ell( s * 0.44f, 0.05f, 0.15f, 0.36f, dark, -s * 0.25f );
        p.ell( 0.0f, -0.02f, 0.42f, 0.44f, fur );
        p.ell( 0.0f, 0.24f, 0.24f, 0.2f, { 198, 130, 82, 255 } );
        p.ell( 0.0f, 0.16f, 0.09f, 0.07f, Ink );
        eyes( p, 0.17f, -0.06f, 0.075f, t );
        p.ell( 0.0f, 0.38f, 0.06f, 0.08f, { 240, 120, 130, 255 } );   // the tongue
        cheeks( p, 0.28f, 0.14f, 0.07f );
        break;
    }
    case CritterKindE::BUTTERFLY:
    {
        const float flap = 0.85f + 0.15f * std::sin( t * 5.0f );
        for ( float s : { -1.0f, 1.0f } )
        {
            p.ell( s * 0.3f * flap, -0.18f, 0.28f * flap, 0.26f, { 246, 160, 72, 255 }, s * 0.4f );
            p.ell( s * 0.24f * flap, 0.22f, 0.2f * flap, 0.18f, { 250, 200, 90, 255 }, -s * 0.4f );
            p.circ( s * 0.32f * flap, -0.2f, 0.07f, White );
        }
        p.ell( 0.0f, 0.02f, 0.06f, 0.36f, { 70, 54, 48, 255 } );
        p.line( 0.0f, -0.32f, -0.12f, -0.55f, 0.03f, Ink );
        p.line( 0.0f, -0.32f, 0.12f, -0.55f, 0.03f, Ink );
        break;
    }
    case CritterKindE::DRAGONFLY:
    {
        for ( float s : { -1.0f, 1.0f } )
        {
            p.ell( s * 0.32f, -0.12f, 0.32f, 0.09f, { 210, 236, 250, 220 }, s * -0.2f );
            p.ell( s * 0.3f, 0.06f, 0.28f, 0.08f, { 210, 236, 250, 220 }, s * 0.2f );
        }
        p.ell( 0.0f, 0.18f, 0.05f, 0.42f, { 60, 140, 210, 255 } );
        p.ell( 0.0f, -0.28f, 0.14f, 0.12f, { 70, 160, 220, 255 } );
        eyes( p, 0.07f, -0.3f, 0.05f, t );
        break;
    }
    case CritterKindE::FIREFLY:
    {
        const float glow = 0.6f + 0.4f * std::sin( t * 3.0f );
        p.circ( 0.0f, 0.2f, 0.5f * glow, { 255, 240, 120, 90 } );
        p.circ( 0.0f, 0.24f, 0.26f, { 255, 236, 110, 255 } );
        p.ell( 0.0f, -0.12f, 0.2f, 0.18f, { 70, 60, 54, 255 } );
        for ( float s : { -1.0f, 1.0f } ) p.ell( s * 0.18f, 0.0f, 0.14f, 0.22f, { 220, 230, 240, 200 }, s * 0.5f );
        eyes( p, 0.07f, -0.14f, 0.04f, t, White );
        break;
    }
    case CritterKindE::DEER:
    {
        const Color fur = { 186, 126, 76, 255 };
        for ( float s : { -1.0f, 1.0f } )
        {
            p.line( s * 0.18f, -0.36f, s * 0.3f, -0.72f, 0.05f, { 150, 104, 66, 255 } );
            p.line( s * 0.26f, -0.56f, s * 0.42f, -0.62f, 0.04f, { 150, 104, 66, 255 } );
            p.ell( s * 0.46f, -0.22f, 0.2f, 0.1f, fur, s * 0.4f );
        }
        p.ell( 0.0f, 0.02f, 0.4f, 0.44f, fur );
        p.ell( 0.0f, 0.3f, 0.2f, 0.16f, { 244, 226, 206, 255 } );
        p.ell( 0.0f, 0.22f, 0.08f, 0.06f, Ink );
        eyes( p, 0.18f, -0.04f, 0.08f, t );
        for ( int i = 0; i < 3; ++i ) p.circ( -0.1f + 0.1f * i, -0.3f + 0.04f * ( i % 2 ), 0.03f, { 250, 236, 220, 255 } );
        cheeks( p, 0.27f, 0.14f, 0.07f );
        break;
    }
    case CritterKindE::HERON:
    {
        p.ell( 0.0f, 0.04f, 0.42f, 0.46f, { 200, 206, 214, 255 } );
        p.ell( 0.0f, -0.3f, 0.36f, 0.1f, { 56, 60, 70, 255 }, 0.1f );   // the crest
        p.line( 0.2f, -0.3f, 0.55f, -0.5f, 0.05f, { 56, 60, 70, 255 } );
        p.ell( 0.0f, 0.0f, 0.36f, 0.3f, White );
        p.quad( -0.08f, 0.1f, 0.08f, 0.1f, 0.03f, 0.72f, -0.03f, 0.72f, { 236, 196, 70, 255 } );
        eyes( p, 0.17f, -0.04f, 0.065f, t, { 230, 180, 40, 255 } );
        break;
    }
    case CritterKindE::GULL:
    {
        p.ell( 0.0f, 0.0f, 0.48f, 0.48f, { 250, 250, 248, 255 } );
        p.ell( 0.0f, -0.36f, 0.4f, 0.14f, { 176, 186, 198, 255 } );
        p.ell( 0.0f, 0.2f, 0.2f, 0.09f, { 246, 206, 60, 255 } );
        p.circ( 0.12f, 0.24f, 0.04f, { 222, 80, 70, 255 } );
        eyes( p, 0.2f, -0.06f, 0.07f, t );
        cheeks( p, 0.3f, 0.08f, 0.07f );
        break;
    }
    case CritterKindE::FOX:
    {
        const Color fur = { 232, 116, 50, 255 }, white = { 252, 244, 232, 255 };
        for ( float s : { -1.0f, 1.0f } )
        {
            p.tri( s * 0.44f, -0.12f, s * 0.14f, -0.36f, s * 0.46f, -0.76f, fur );
            p.tri( s * 0.38f, -0.5f, s * 0.42f, -0.62f, s * 0.46f, -0.76f, Ink );
        }
        p.ell( 0.0f, 0.0f, 0.5f, 0.44f, fur );
        p.tri( -0.5f, 0.0f, 0.0f, 0.46f, -0.1f, 0.12f, white );
        p.tri( 0.5f, 0.0f, 0.0f, 0.46f, 0.1f, 0.12f, white );
        p.ell( 0.0f, 0.34f, 0.08f, 0.06f, Ink );
        eyes( p, 0.2f, -0.04f, 0.075f, t );
        cheeks( p, 0.32f, 0.14f, 0.06f );
        break;
    }
    case CritterKindE::SHEEP:
    {
        const Color wool = { 250, 248, 240, 255 }, face = { 92, 86, 90, 255 };
        for ( int i = 0; i < 9; ++i )
        {
            const float a = 2.0f * Pi * i / 9.0f;
            p.circ( std::cos( a ) * 0.42f, std::sin( a ) * 0.4f - 0.04f, 0.2f, wool );
        }
        for ( float s : { -1.0f, 1.0f } ) p.ell( s * 0.38f, 0.05f, 0.18f, 0.08f, face, s * 0.3f );
        p.ell( 0.0f, 0.1f, 0.28f, 0.36f, face );
        for ( int i = 0; i < 4; ++i ) p.circ( -0.15f + 0.1f * i, -0.24f, 0.09f, wool );
        eyes( p, 0.12f, 0.06f, 0.06f, t, White );
        for ( float s : { -1.0f, 1.0f } ) p.circ( s * 0.12f, 0.06f, 0.03f, Ink );
        p.arc( 0.0f, 0.28f, 0.06f, 0.3f, Pi - 0.3f, 0.03f, White, 6 );
        break;
    }
    case CritterKindE::MARMOT:
    {
        const Color fur = { 178, 140, 98, 255 };
        for ( float s : { -1.0f, 1.0f } ) p.circ( s * 0.34f, -0.34f, 0.1f, { 150, 112, 76, 255 } );
        p.ell( 0.0f, 0.04f, 0.48f, 0.46f, fur );
        p.ell( 0.0f, 0.24f, 0.26f, 0.2f, { 226, 200, 164, 255 } );
        p.ell( 0.0f, 0.15f, 0.08f, 0.055f, Ink );
        p.box( -0.05f, 0.27f, 0.1f, 0.1f, White );
        eyes( p, 0.2f, -0.05f, 0.07f, t );
        cheeks( p, 0.32f, 0.14f, 0.08f );
        break;
    }
    case CritterKindE::BEE:
    {
        const float flap = std::sin( t * 9.0f ) * 0.1f;
        for ( float s : { -1.0f, 1.0f } ) p.ell( s * 0.32f, -0.36f, 0.2f, 0.12f, { 220, 236, 250, 220 }, s * ( -0.5f + flap ) );
        p.ell( 0.0f, 0.06f, 0.5f, 0.42f, { 250, 204, 60, 255 } );
        for ( float y : { -0.12f, 0.12f, 0.33f } ) p.box( -0.46f + std::fabs( y ) * 0.4f, y - 0.05f, 0.92f - std::fabs( y ) * 0.8f, 0.09f, { 70, 54, 44, 255 } );
        p.line( -0.1f, -0.32f, -0.2f, -0.56f, 0.03f, Ink );
        p.line( 0.1f, -0.32f, 0.2f, -0.56f, 0.03f, Ink );
        p.circ( -0.2f, -0.56f, 0.04f, Ink );
        p.circ( 0.2f, -0.56f, 0.04f, Ink );
        eyes( p, 0.17f, -0.02f, 0.06f, t );
        cheeks( p, 0.3f, 0.06f, 0.06f );
        break;
    }
    case CritterKindE::CAT:
    {
        const Color fur = { 236, 156, 84, 255 }, stripe = { 200, 116, 56, 255 }, pink = { 244, 168, 170, 255 };
        for ( float s : { -1.0f, 1.0f } )
        {
            p.tri( s * 0.44f, -0.1f, s * 0.12f, -0.36f, s * 0.42f, -0.66f, fur );
            p.tri( s * 0.38f, -0.2f, s * 0.2f, -0.34f, s * 0.38f, -0.52f, pink );
        }
        p.ell( 0.0f, 0.04f, 0.52f, 0.44f, fur );
        for ( float x : { -0.12f, 0.0f, 0.12f } ) p.line( x, -0.38f, x * 0.7f, -0.22f, 0.04f, stripe );
        p.ell( 0.0f, 0.22f, 0.22f, 0.14f, { 252, 236, 214, 255 } );
        p.tri( -0.05f, 0.14f, 0.05f, 0.14f, 0.0f, 0.2f, pink );
        smile( p, 0.22f, 0.1f );
        for ( float s : { -1.0f, 1.0f } )
            for ( float d : { -0.04f, 0.04f } ) p.line( s * 0.22f, 0.2f + d, s * 0.5f, 0.17f + d * 2.0f, 0.02f, { 120, 100, 90, 200 } );
        eyes( p, 0.2f, -0.03f, 0.075f, t, { 70, 120, 60, 255 } );
        break;
    }
    case CritterKindE::OWL:
    {
        const Color fur = { 150, 110, 76, 255 }, disc = { 236, 214, 180, 255 };
        for ( float s : { -1.0f, 1.0f } ) p.tri( s * 0.36f, -0.24f, s * 0.14f, -0.36f, s * 0.42f, -0.62f, fur );
        p.ell( 0.0f, 0.04f, 0.5f, 0.5f, fur );
        for ( float s : { -1.0f, 1.0f } ) p.circ( s * 0.2f, -0.06f, 0.19f, disc );
        for ( float s : { -1.0f, 1.0f } ) p.circ( s * 0.2f, -0.06f, 0.11f, { 246, 190, 60, 255 } );
        eyes( p, 0.2f, -0.06f, 0.065f, t );
        p.tri( -0.06f, 0.1f, 0.06f, 0.1f, 0.0f, 0.24f, { 230, 170, 70, 255 } );
        for ( int i = 0; i < 4; ++i ) p.arc( -0.15f + 0.1f * i, 0.36f, 0.05f, 0.3f, Pi - 0.3f, 0.025f, { 236, 214, 180, 255 }, 5 );
        break;
    }
    case CritterKindE::BADGER:
        p.circ( -0.34f, -0.32f, 0.13f, { 50, 48, 52, 255 } );
        p.circ( 0.34f, -0.32f, 0.13f, { 50, 48, 52, 255 } );
        p.ell( 0.0f, 0.04f, 0.5f, 0.46f, { 244, 242, 236, 255 } );
        p.ell( -0.22f, -0.04f, 0.13f, 0.4f, { 50, 48, 52, 255 }, 0.35f );
        p.ell( 0.22f, -0.04f, 0.13f, 0.4f, { 50, 48, 52, 255 }, -0.35f );
        p.circ( -0.2f, -0.06f, 0.045f, { 255, 255, 255, 255 } );
        p.circ( 0.2f, -0.06f, 0.045f, { 255, 255, 255, 255 } );
        p.ell( 0.0f, 0.28f, 0.11f, 0.08f, { 40, 36, 40, 255 } );
        break;
    default: p.ell( 0.0f, 0.0f, 0.5f, 0.5f, { 200, 180, 160, 255 } ); break;
    }
}

/** @brief A golf ball. */
void ball( const PenS &p, float x, float y, float r )
{
    p.circ( x, y, r, { 252, 252, 248, 255 } );
    p.circ( x - r * 0.3f, y - r * 0.3f, r * 0.3f, White );
    for ( int i = 0; i < 4; ++i ) p.circ( x + std::cos( i * 1.6f ) * r * 0.5f, y + std::sin( i * 1.6f ) * r * 0.5f, r * 0.1f, { 214, 214, 210, 255 } );
}

/** @brief A cup in the ground with a flag. */
void cupFlag( const PenS &p, float x, float y, Color flag )
{
    p.ell( x, y, 0.42f, 0.13f, { 96, 170, 84, 255 } );
    p.ell( x, y, 0.14f, 0.06f, { 40, 50, 40, 255 } );
    p.line( x, y, x, y - 0.68f, 0.035f, { 245, 245, 240, 255 } );
    p.tri( x, y - 0.68f, x + 0.3f, y - 0.58f, x, y - 0.46f, flag );
}

/** @brief A moment's icon. */
void momentIcon( const Ui &ui, const PenS &p, StickerIconE icon, float t )
{
    const Color gold = { 248, 196, 64, 255 };
    auto        txt = [&]( const char *s, float x, float y, float size, Color k )
    {
        const Vector2 at = p.p( x, y );
        ui.text( s, at.x, at.y - size * p.m_r * 0.5f, size * p.m_r, p.c( k ), AlignE::CENTER, false );
    };
    switch ( icon )
    {
    case StickerIconE::BIRDIE:
        p.ell( 0.0f, 0.05f, 0.36f, 0.32f, { 120, 178, 230, 255 } );
        p.ell( -0.22f, -0.2f, 0.2f, 0.18f, { 120, 178, 230, 255 } );
        p.ell( 0.1f, 0.05f, 0.18f, 0.12f, { 96, 150, 210, 255 }, -0.4f );
        p.tri( -0.4f, -0.22f, -0.56f, -0.16f, -0.4f, -0.12f, { 246, 180, 60, 255 } );
        p.circ( -0.26f, -0.24f, 0.04f, Ink );
        txt( "-1", 0.34f, -0.36f, 0.36f, { 220, 70, 80, 255 } );
        break;
    case StickerIconE::EAGLE:
        p.ell( 0.0f, 0.05f, 0.42f, 0.44f, { 120, 82, 54, 255 } );
        p.ell( 0.0f, -0.12f, 0.34f, 0.3f, White );
        p.tri( 0.1f, 0.0f, 0.42f, 0.06f, 0.12f, 0.24f, gold );
        p.circ( -0.06f, -0.12f, 0.055f, Ink );
        p.line( -0.2f, -0.24f, 0.06f, -0.2f, 0.04f, Ink );
        txt( "-2", -0.3f, 0.36f, 0.3f, { 220, 70, 80, 255 } );
        break;
    case StickerIconE::ACE:
        cupFlag( p, 0.0f, 0.3f, { 230, 80, 80, 255 } );
        ball( p, 0.0f, 0.24f, 0.09f );
        txt( "1", -0.34f, -0.34f, 0.44f, gold );
        break;
    case StickerIconE::CHIP_IN:
        cupFlag( p, 0.18f, 0.34f, { 250, 200, 60, 255 } );
        p.arc( -0.2f, 0.16f, 0.34f, Pi * 1.05f, Pi * 1.95f, 0.03f, { 255, 255, 255, 200 }, 10 );
        ball( p, 0.12f, 0.0f, 0.1f );
        break;
    case StickerIconE::LONG_DRIVE:
        for ( int i = 0; i < 3; ++i ) p.line( -0.6f, -0.12f + 0.12f * i, -0.15f, -0.12f + 0.12f * i, 0.04f, { 255, 255, 255, 200 } );
        ball( p, 0.1f, 0.0f, 0.22f );
        txt( "250 m", 0.0f, 0.38f, 0.22f, Ink );
        break;
    case StickerIconE::LONG_PUTT:
        p.ell( 0.0f, 0.12f, 0.62f, 0.34f, { 110, 190, 96, 255 } );
        for ( int i = 0; i < 6; ++i ) p.circ( -0.46f + 0.12f * i, 0.24f - 0.03f * i, 0.025f, White );
        p.ell( 0.34f, 0.04f, 0.1f, 0.05f, { 40, 50, 40, 255 } );
        ball( p, -0.5f, 0.24f, 0.07f );
        txt( "10 m", 0.0f, -0.32f, 0.24f, Ink );
        break;
    case StickerIconE::PERFECT:
    {
        const float tw = 1.0f + 0.08f * std::sin( t * 4.0f );
        for ( int i = 0; i < 5; ++i )
        {
            const float a = -Pi * 0.5f + 2.0f * Pi * i / 5.0f, b = a + Pi / 5.0f, c = a - Pi / 5.0f;
            p.tri( 0.0f, 0.0f, std::cos( a ) * 0.56f * tw, std::sin( a ) * 0.56f * tw, std::cos( b ) * 0.24f, std::sin( b ) * 0.24f, gold );
            p.tri( 0.0f, 0.0f, std::cos( a ) * 0.56f * tw, std::sin( a ) * 0.56f * tw, std::cos( c ) * 0.24f, std::sin( c ) * 0.24f, gold );
        }
        p.circ( 0.0f, 0.0f, 0.12f, { 255, 236, 150, 255 } );
        p.circ( 0.42f, -0.36f, 0.05f * tw, White );
        p.circ( -0.4f, 0.34f, 0.04f * tw, White );
        break;
    }
    case StickerIconE::PUTTS_100:
        p.line( -0.3f, -0.5f, 0.1f, 0.28f, 0.06f, { 120, 120, 130, 255 } );
        p.box( -0.02f, 0.24f, 0.36f, 0.12f, { 90, 90, 100, 255 } );
        txt( "100", 0.0f, -0.08f, 0.36f, { 220, 70, 80, 255 } );
        break;
    case StickerIconE::RAINBOW:
    {
        const Color bands[5] = { { 236, 90, 90, 255 }, { 246, 170, 70, 255 }, { 246, 220, 90, 255 }, { 120, 196, 110, 255 }, { 100, 150, 226, 255 } };
        for ( int i = 0; i < 5; ++i ) p.arc( 0.0f, 0.24f, 0.52f - 0.08f * i, Pi, 2.0f * Pi, 0.075f, bands[i], 16 );
        for ( float x : { -0.5f, 0.5f } )
        {
            p.circ( x - 0.08f, 0.28f, 0.13f, White );
            p.circ( x + 0.08f, 0.26f, 0.16f, White );
        }
        break;
    }
    case StickerIconE::SNOW:
        p.circ( 0.0f, 0.24f, 0.3f, White );
        p.circ( 0.0f, -0.18f, 0.22f, White );
        p.box( -0.2f, -0.42f, 0.4f, 0.06f, { 60, 60, 70, 255 } );
        p.box( -0.13f, -0.62f, 0.26f, 0.22f, { 60, 60, 70, 255 } );
        p.circ( -0.08f, -0.2f, 0.03f, Ink );
        p.circ( 0.08f, -0.2f, 0.03f, Ink );
        p.tri( 0.0f, -0.14f, 0.0f, -0.1f, 0.18f, -0.12f, { 246, 140, 60, 255 } );
        p.box( -0.24f, -0.02f, 0.48f, 0.07f, { 220, 70, 80, 255 } );
        for ( int i = 0; i < 5; ++i ) p.circ( -0.55f + 0.27f * i, -0.5f + 0.2f * ( i % 2 ), 0.03f, White );
        break;
    case StickerIconE::STARS:
        p.circ( -0.12f, -0.05f, 0.34f, { 252, 226, 140, 255 } );
        p.circ( 0.04f, -0.12f, 0.3f, { 60, 70, 120, 255 } );
        for ( int i = 0; i < 4; ++i )
        {
            const float x = 0.2f + 0.14f * ( i % 2 ) + ( i == 3 ? -0.5f : 0.0f ), y = -0.4f + 0.26f * i;
            const float s = 0.06f + 0.03f * std::sin( t * 3.0f + i );
            p.tri( x, y - s * 2.0f, x - s, y, x + s, y, { 255, 240, 170, 255 } );
            p.tri( x, y + s * 2.0f, x - s, y, x + s, y, { 255, 240, 170, 255 } );
        }
        break;
    case StickerIconE::DRY:
        p.arc( 0.0f, 0.0f, 0.5f, Pi, 2.0f * Pi, 0.08f, { 220, 90, 100, 255 }, 14 );
        p.ell( 0.0f, -0.06f, 0.5f, 0.32f, { 220, 90, 100, 255 } );
        p.box( -0.52f, -0.06f, 1.04f, 0.1f, { 246, 236, 220, 255 } );
        p.line( 0.0f, -0.36f, 0.0f, 0.36f, 0.04f, { 90, 70, 60, 255 } );
        p.arc( 0.08f, 0.36f, 0.08f, 0.0f, Pi, 0.04f, { 90, 70, 60, 255 }, 6 );
        ball( p, -0.3f, 0.4f, 0.1f );
        break;
    case StickerIconE::UNDER_PAR:
        p.tri( -0.2f, 0.1f, -0.36f, 0.62f, -0.06f, 0.5f, { 220, 80, 90, 255 } );
        p.tri( 0.2f, 0.1f, 0.36f, 0.62f, 0.06f, 0.5f, { 220, 80, 90, 255 } );
        p.circ( 0.0f, -0.08f, 0.38f, gold );
        p.circ( 0.0f, -0.08f, 0.28f, { 255, 226, 120, 255 } );
        txt( "-", 0.0f, -0.12f, 0.6f, { 220, 80, 90, 255 } );
        break;
    case StickerIconE::FOURSOME:
    {
        const Color shirts[4] = { { 230, 110, 100, 255 }, { 100, 160, 220, 255 }, { 120, 190, 110, 255 }, { 246, 190, 80, 255 } };
        for ( int i = 0; i < 4; ++i )
        {
            const float x = -0.45f + 0.3f * i, y = i % 2 ? 0.02f : 0.12f;
            p.ell( x, y + 0.3f, 0.15f, 0.18f, shirts[i] );
            p.circ( x, y, 0.14f, { 250, 214, 186, 255 } );
            p.circ( x - 0.05f, y - 0.01f, 0.02f, Ink );
            p.circ( x + 0.05f, y - 0.01f, 0.02f, Ink );
        }
        break;
    }
    case StickerIconE::FULL_18:
        cupFlag( p, -0.1f, 0.36f, { 96, 150, 220, 255 } );
        txt( "18", 0.28f, -0.12f, 0.42f, Ink );
        break;
    case StickerIconE::CUP:
    case StickerIconE::CHAMPION:
    {
        const bool  champ = icon == StickerIconE::CHAMPION;
        p.box( -0.24f, 0.42f, 0.48f, 0.12f, { 120, 82, 54, 255 } );
        p.box( -0.06f, 0.2f, 0.12f, 0.24f, gold );
        p.quad( -0.36f, -0.4f, 0.36f, -0.4f, 0.2f, 0.12f, -0.2f, 0.12f, gold );
        p.ell( 0.0f, 0.12f, 0.2f, 0.08f, gold );
        p.arc( -0.36f, -0.18f, 0.16f, Pi * 0.5f, Pi * 1.5f, 0.05f, gold, 8 );
        p.arc( 0.36f, -0.18f, 0.16f, -Pi * 0.5f, Pi * 0.5f, 0.05f, gold, 8 );
        p.ell( -0.12f, -0.2f, 0.05f, 0.14f, { 255, 240, 180, 255 } );
        if ( champ )
        {
            p.tri( -0.3f, -0.48f, -0.2f, -0.72f, -0.1f, -0.48f, gold );
            p.tri( -0.1f, -0.48f, 0.0f, -0.78f, 0.1f, -0.48f, gold );
            p.tri( 0.1f, -0.48f, 0.2f, -0.72f, 0.3f, -0.48f, gold );
            p.circ( 0.0f, -0.78f, 0.05f, { 220, 80, 90, 255 } );
        }
        break;
    }
    case StickerIconE::DAILY:
        p.box( -0.4f, -0.4f, 0.8f, 0.86f, White );
        p.box( -0.4f, -0.4f, 0.8f, 0.22f, { 220, 80, 90, 255 } );
        for ( float x : { -0.22f, 0.22f } ) p.box( x - 0.03f, -0.5f, 0.06f, 0.18f, { 120, 120, 130, 255 } );
        txt( "1", 0.0f, 0.12f, 0.5f, Ink );
        break;
    case StickerIconE::PRACTICE:
        p.quad( -0.4f, -0.1f, 0.4f, -0.1f, 0.3f, 0.5f, -0.3f, 0.5f, { 96, 150, 210, 255 } );
        for ( int i = 0; i < 5; ++i ) ball( p, -0.28f + 0.14f * i, -0.16f - 0.06f * ( i % 2 ), 0.1f );
        p.arc( 0.0f, -0.1f, 0.4f, Pi * 1.1f, Pi * 1.9f, 0.04f, { 90, 90, 100, 255 }, 10 );
        break;
    case StickerIconE::STREAK:
        for ( int i = 0; i < 5; ++i )
        {
            ball( p, -0.48f + 0.24f * i, 0.0f, 0.1f );
            p.circ( -0.48f + 0.24f * i, 0.24f, 0.04f, { 120, 190, 110, 255 } );
        }
        txt( "5", 0.0f, -0.36f, 0.34f, { 220, 80, 90, 255 } );
        break;
    case StickerIconE::OWN_GOLFER:
        p.circ( -0.1f, -0.05f, 0.34f, { 250, 214, 186, 255 } );
        p.ell( -0.1f, -0.34f, 0.36f, 0.12f, { 140, 90, 60, 255 } );
        p.circ( -0.22f, -0.06f, 0.04f, Ink );
        p.circ( 0.02f, -0.06f, 0.04f, Ink );
        smile( p, 0.06f, 0.12f );
        p.line( 0.2f, 0.5f, 0.5f, 0.0f, 0.06f, { 200, 160, 110, 255 } );
        p.ell( 0.52f, -0.04f, 0.06f, 0.1f, { 220, 80, 120, 255 }, 0.5f );
        break;
    case StickerIconE::GIMME:
        p.box( -0.36f, -0.1f, 0.72f, 0.54f, { 230, 110, 120, 255 } );
        p.box( -0.4f, -0.22f, 0.8f, 0.16f, { 240, 130, 140, 255 } );
        p.box( -0.06f, -0.22f, 0.12f, 0.66f, gold );
        p.ell( -0.14f, -0.32f, 0.14f, 0.08f, gold, 0.4f );
        p.ell( 0.14f, -0.32f, 0.14f, 0.08f, gold, -0.4f );
        break;
    case StickerIconE::SECOND_CHANCE:
        p.arc( 0.0f, 0.0f, 0.38f, -Pi * 0.2f, Pi * 1.3f, 0.09f, { 96, 150, 210, 255 }, 18 );
        p.tri( 0.28f, -0.34f, 0.46f, -0.04f, 0.14f, -0.1f, { 96, 150, 210, 255 } );
        ball( p, 0.0f, 0.0f, 0.13f );
        break;
    case StickerIconE::COURSE_TOUR:
        p.quad( -0.5f, -0.36f, 0.5f, -0.4f, 0.46f, 0.4f, -0.46f, 0.44f, { 236, 220, 180, 255 } );
        for ( int i = 0; i < 5; ++i ) p.circ( -0.34f + 0.17f * i, 0.2f - 0.1f * std::sin( i * 1.3f ) - 0.06f * i, 0.035f, { 220, 80, 90, 255 } );
        p.circ( -0.2f, -0.16f, 0.1f, { 110, 180, 96, 255 } );
        p.circ( 0.2f, 0.08f, 0.12f, { 110, 180, 96, 255 } );
        p.line( 0.34f, -0.06f, 0.34f, -0.34f, 0.03f, Ink );
        p.tri( 0.34f, -0.34f, 0.5f, -0.28f, 0.34f, -0.22f, { 220, 80, 90, 255 } );
        break;
    case StickerIconE::PHOTO_POSE:
        p.circ( 0.0f, -0.28f, 0.17f, { 246, 206, 170, 255 } );
        p.box( -0.13f, -0.1f, 0.26f, 0.34f, { 226, 90, 90, 255 } );
        p.line( -0.11f, -0.04f, -0.42f, -0.42f, 0.09f, { 226, 90, 90, 255 } );
        p.line( 0.11f, -0.04f, 0.42f, -0.42f, 0.09f, { 226, 90, 90, 255 } );
        p.line( -0.07f, 0.22f, -0.2f, 0.56f, 0.1f, { 80, 110, 170, 255 } );
        p.line( 0.07f, 0.22f, 0.2f, 0.56f, 0.1f, { 80, 110, 170, 255 } );
        break;
    case StickerIconE::PHOTO_LEAF:
        p.ell( 0.0f, -0.04f, 0.28f, 0.48f, { 222, 128, 50, 255 }, 0.5f );
        p.line( -0.3f, 0.5f, 0.2f, -0.34f, 0.05f, { 140, 80, 40, 255 } );
        break;
    case StickerIconE::PHOTO_SUNSET:
        p.circ( 0.0f, 0.02f, 0.32f, { 248, 150, 80, 255 } );
        p.ell( -0.2f, 0.34f, 0.46f, 0.22f, { 120, 176, 110, 255 } );
        p.ell( 0.24f, 0.38f, 0.42f, 0.2f, { 90, 150, 96, 255 } );
        break;
    case StickerIconE::PHOTO_LANTERN:
        p.circ( 0.0f, -0.14f, 0.42f, { 255, 214, 130, 120 } );
        p.box( -0.04f, 0.1f, 0.08f, 0.5f, { 120, 90, 64, 255 } );
        p.box( -0.16f, -0.3f, 0.32f, 0.4f, { 255, 196, 90, 255 } );
        p.tri( -0.26f, -0.3f, 0.26f, -0.3f, 0.0f, -0.54f, { 60, 56, 60, 255 } );
        break;
    case StickerIconE::PHOTO_BRIDGE:
        p.ell( 0.0f, 0.34f, 0.6f, 0.16f, { 110, 170, 230, 255 } );
        p.arc( 0.0f, 0.4f, 0.46f, Pi * 1.08f, Pi * 1.92f, 0.12f, { 156, 106, 70, 255 } );
        for ( int i = -1; i <= 1; ++i ) p.line( 0.22f * i, -0.3f + 0.06f * std::abs( i ), 0.22f * i, -0.04f + 0.08f * std::abs( i ), 0.05f, { 120, 82, 54, 255 } );
        p.line( -0.36f, -0.14f, 0.36f, -0.14f, 0.05f, { 120, 82, 54, 255 } );
        break;
    case StickerIconE::PHOTO_BENCH:
        p.box( -0.46f, -0.24f, 0.92f, 0.12f, { 176, 122, 78, 255 } );
        p.box( -0.46f, -0.08f, 0.92f, 0.12f, { 176, 122, 78, 255 } );
        p.box( -0.5f, 0.14f, 1.0f, 0.12f, { 150, 100, 64, 255 } );
        p.box( -0.4f, 0.26f, 0.09f, 0.22f, { 80, 70, 66, 255 } );
        p.box( 0.31f, 0.26f, 0.09f, 0.22f, { 80, 70, 66, 255 } );
        break;
    case StickerIconE::PHOTO_FLAG:
        cupFlag( p, 0.0f, 0.34f, { 230, 80, 80, 255 } );
        break;
    case StickerIconE::XMAS_GIFT:
        p.box( -0.36f, -0.06f, 0.72f, 0.52f, { 64, 142, 92, 255 } );
        p.box( -0.41f, -0.2f, 0.82f, 0.17f, { 82, 164, 108, 255 } );
        p.box( -0.07f, -0.2f, 0.14f, 0.66f, { 226, 66, 74, 255 } );
        p.ell( -0.17f, -0.31f, 0.17f, 0.09f, { 226, 66, 74, 255 }, 0.45f );
        p.ell( 0.17f, -0.31f, 0.17f, 0.09f, { 226, 66, 74, 255 }, -0.45f );
        p.circ( 0.0f, -0.24f, 0.07f, { 190, 44, 56, 255 } );
        ball( p, 0.27f, 0.2f, 0.13f );
        break;
    case StickerIconE::XMAS_SNOWMAN:
        p.ell( 0.0f, 0.52f, 0.52f, 0.1f, { 226, 238, 250, 255 } );
        p.circ( 0.0f, 0.24f, 0.3f, { 226, 236, 248, 255 } );
        p.circ( -0.03f, 0.21f, 0.27f, White );
        p.circ( 0.0f, -0.16f, 0.22f, { 230, 240, 250, 255 } );
        p.circ( -0.02f, -0.18f, 0.2f, White );
        p.tri( -0.22f, -0.28f, 0.22f, -0.28f, 0.2f, -0.66f, { 222, 60, 70, 255 } );   // the pointed cap, its tip to one side
        p.box( -0.24f, -0.33f, 0.48f, 0.1f, { 250, 240, 220, 255 } );
        p.circ( 0.21f, -0.66f, 0.07f, { 250, 240, 220, 255 } );
        p.circ( -0.09f, -0.18f, 0.03f, Ink );
        p.circ( 0.09f, -0.18f, 0.03f, Ink );
        p.tri( 0.0f, -0.15f, 0.0f, -0.08f, 0.2f, -0.1f, { 246, 140, 60, 255 } );
        p.box( -0.2f, 0.0f, 0.4f, 0.08f, { 64, 142, 92, 255 } );
        p.line( 0.24f, 0.18f, 0.42f, 0.06f, 0.035f, { 120, 82, 54, 255 } );
        p.line( 0.42f, -0.1f, 0.44f, 0.52f, 0.035f, { 130, 130, 140, 255 } );
        p.box( 0.42f, 0.48f, 0.16f, 0.07f, { 90, 90, 100, 255 } );
        break;
    case StickerIconE::XMAS_LIGHTS:
    {
        p.circ( 0.0f, 0.0f, 0.8f, { 52, 62, 104, 255 } );
        const Color bulbs[4] = { { 255, 214, 110, 255 }, { 240, 96, 86, 255 }, { 255, 238, 190, 255 }, { 120, 200, 120, 255 } };
        for ( int row = 0; row < 2; ++row )
            for ( int i = 0; i < 6; ++i )
            {
                const float u = i / 6.0f, v = ( i + 1 ) / 6.0f, y0 = -0.26f + 0.42f * row, w = 0.68f - 0.1f * row;
                auto        sag = [&]( float k ) { return y0 + 0.2f * ( 1.0f - ( 2.0f * k - 1.0f ) * ( 2.0f * k - 1.0f ) ); };
                p.line( -w + 2.0f * w * u, sag( u ), -w + 2.0f * w * v, sag( v ), 0.022f, { 150, 160, 190, 255 } );
                if ( i == 0 ) continue;
                const float on = 0.7f + 0.3f * std::sin( t * 2.6f + i * 1.9f + row * 2.0f );
                const Color k = bulbs[( i + row ) % 4];
                p.circ( -w + 2.0f * w * u, sag( u ) + 0.08f, 0.13f, { k.r, k.g, k.b, static_cast<unsigned char>( 80.0f * on ) } );
                p.ell( -w + 2.0f * w * u, sag( u ) + 0.08f, 0.055f, 0.075f, k );
            }
        break;
    }
    case StickerIconE::XMAS_TREE:
    {
        p.box( -0.06f, 0.4f, 0.12f, 0.16f, { 128, 88, 58, 255 } );
        for ( int k = 0; k < 3; ++k )
        {
            const float y = 0.42f - 0.27f * k, w = 0.44f - 0.1f * k;
            p.tri( -w, y, w, y, 0.0f, y - 0.42f, k % 2 ? Color{ 74, 150, 96, 255 } : Color{ 60, 132, 84, 255 } );
        }
        const float bx[7] = { -0.24f, 0.04f, 0.26f, -0.12f, 0.16f, -0.05f, 0.08f }, by[7] = { 0.34f, 0.3f, 0.36f, 0.08f, 0.07f, -0.18f, -0.22f };
        const Color bk[3] = { { 226, 66, 74, 255 }, gold, { 250, 246, 236, 255 } };
        for ( int i = 0; i < 7; ++i ) p.circ( bx[i], by[i], 0.055f, bk[i % 3] );
        p.line( 0.0f, -0.5f, 0.0f, -0.78f, 0.025f, { 250, 246, 236, 255 } );
        p.tri( 0.0f, -0.78f, 0.2f, -0.71f, 0.0f, -0.62f, { 226, 66, 74, 255 } );
        ball( p, 0.42f, 0.48f, 0.09f );
        break;
    }
    case StickerIconE::XMAS_CANDY:
    {
        const Color red = { 214, 40, 52, 255 };
        // the cane: a hook of white with red bands
        p.line( 0.3f, 0.56f, 0.3f, -0.3f, 0.13f, White );
        p.arc( 0.12f, -0.3f, 0.18f, Pi, 2.0f * Pi, 0.13f, White, 14 );
        for ( int i = 0; i < 5; ++i ) p.quad( 0.235f, 0.5f - 0.18f * i, 0.365f, 0.42f - 0.18f * i, 0.365f, 0.34f - 0.18f * i, 0.235f, 0.42f - 0.18f * i, red );
        for ( float a : { 1.2f, 1.55f, 1.85f } ) p.arc( 0.12f, -0.3f, 0.18f, Pi * a - 0.18f, Pi * a + 0.18f, 0.13f, red, 4 );
        // the ball
        p.circ( -0.2f, 0.2f, 0.3f, White );
        for ( int i = 0; i < 5; ++i )
        {
            const float a = 2.0f * Pi * i / 5.0f + 0.3f;
            p.tri( -0.2f, 0.2f, -0.2f + std::cos( a ) * 0.3f, 0.2f + std::sin( a ) * 0.3f, -0.2f + std::cos( a + 0.62f ) * 0.3f, 0.2f + std::sin( a + 0.62f ) * 0.3f, red );
        }
        p.circ( -0.3f, 0.08f, 0.05f, { 255, 255, 255, 220 } );
        break;
    }
    case StickerIconE::XMAS_CAP:
        p.ell( 0.0f, 0.3f, 0.46f, 0.38f, { 178, 122, 82, 255 } );
        for ( float s : { -1.0f, 1.0f } ) p.ell( s * 0.44f, 0.28f, 0.12f, 0.26f, { 130, 86, 58, 255 }, s * -0.15f );
        p.ell( 0.0f, 0.44f, 0.22f, 0.17f, { 240, 216, 186, 255 } );
        p.ell( 0.0f, 0.37f, 0.08f, 0.06f, Ink );
        eyes( p, 0.17f, 0.2f, 0.065f, t );
        p.tri( -0.4f, 0.02f, 0.4f, 0.02f, 0.16f, -0.56f, { 222, 60, 70, 255 } );
        p.tri( 0.02f, -0.36f, 0.3f, -0.3f, 0.42f, -0.5f, { 200, 48, 60, 255 } );
        p.ell( 0.0f, 0.02f, 0.44f, 0.1f, { 250, 240, 220, 255 } );
        p.circ( 0.44f, -0.48f, 0.1f, { 250, 240, 220, 255 } );
        break;
    case StickerIconE::TEAM_FIVE:
    {
        // Two mittens that meet, a burst of little rays over them.
        const Color a = { 230, 104, 92, 255 }, b = { 88, 152, 214, 255 }, skin = { 250, 214, 186, 255 };
        for ( int i = 0; i < 5; ++i )
        {
            const float u = Pi * ( 1.14f + 0.18f * i );
            p.line( std::cos( u ) * 0.5f, -0.06f + std::sin( u ) * 0.5f, std::cos( u ) * 0.66f, -0.06f + std::sin( u ) * 0.66f, 0.05f, gold );
        }
        for ( float s : { -1.0f, 1.0f } )
        {
            const Color sleeve = s < 0.0f ? a : b;
            p.line( s * 0.56f, 0.52f, s * 0.24f, 0.2f, 0.2f, sleeve );
            p.ell( s * 0.13f, -0.06f, 0.13f, 0.27f, skin, s * -0.12f );   // the mitten
            p.ell( s * 0.27f, 0.06f, 0.07f, 0.14f, skin, s * 0.6f );      // its thumb
            p.line( s * 0.17f, 0.23f, s * 0.31f, 0.13f, 0.07f, White );   // the cuff
        }
        p.line( 0.0f, -0.28f, 0.0f, 0.16f, 0.025f, { 214, 164, 136, 255 } );
        break;
    }
    case StickerIconE::TEAM_ALTERNATE:
    {
        const Color a = { 230, 104, 92, 255 }, b = { 88, 152, 214, 255 };
        p.arc( 0.0f, 0.0f, 0.44f, Pi * 1.08f, Pi * 1.8f, 0.1f, a, 12 );
        p.tri( 0.5f, -0.02f, 0.2f, -0.22f, 0.5f, -0.36f, a );
        p.arc( 0.0f, 0.0f, 0.44f, Pi * 0.08f, Pi * 0.8f, 0.1f, b, 12 );
        p.tri( -0.5f, 0.02f, -0.2f, 0.22f, -0.5f, 0.36f, b );
        ball( p, 0.0f, 0.0f, 0.2f );
        break;
    }
    case StickerIconE::TEAM_BEST:
        p.ell( 0.0f, 0.36f, 0.6f, 0.16f, { 96, 170, 84, 255 } );
        ball( p, -0.38f, 0.24f, 0.15f );
        ball( p, 0.38f, 0.24f, 0.15f );
        ball( p, 0.0f, 0.12f, 0.24f );
        p.quad( -0.2f, -0.16f, 0.2f, -0.16f, 0.2f, -0.28f, -0.2f, -0.28f, gold );
        for ( int i = 0; i < 3; ++i ) p.tri( -0.2f + 0.133f * i, -0.26f, -0.067f + 0.133f * i, -0.26f, -0.24f + 0.24f * i, -0.5f - ( i == 1 ? 0.05f : 0.0f ), gold );
        for ( int i = 0; i < 3; ++i ) p.circ( -0.24f + 0.24f * i, -0.5f - ( i == 1 ? 0.05f : 0.0f ), 0.045f, { 220, 80, 90, 255 } );
        break;
    case StickerIconE::TEAM_BIRDIE:
        p.line( -0.62f, 0.34f, 0.62f, 0.26f, 0.08f, { 138, 98, 66, 255 } );
        p.ell( 0.5f, 0.12f, 0.13f, 0.07f, { 118, 184, 96, 255 }, -0.6f );
        for ( float s : { -1.0f, 1.0f } )
        {
            const Color c = s < 0.0f ? Color{ 238, 128, 112, 255 } : Color{ 112, 172, 228, 255 };
            p.ell( s * 0.21f, 0.06f, 0.21f, 0.24f, c );
            p.ell( s * 0.18f, 0.14f, 0.12f, 0.13f, { 252, 238, 214, 255 } );
            p.ell( s * 0.34f, 0.1f, 0.08f, 0.15f, scaleColor( c, 0.84f ), s * 0.3f );
            p.circ( s * 0.15f, -0.04f, 0.035f, Ink );
            p.tri( s * 0.06f, -0.02f, s * -0.02f, 0.03f, s * 0.07f, 0.06f, { 246, 180, 60, 255 } );
        }
        p.circ( -0.035f, -0.36f, 0.06f, { 232, 84, 110, 255 } );   // a little heart
        p.circ( 0.035f, -0.36f, 0.06f, { 232, 84, 110, 255 } );
        p.tri( -0.092f, -0.34f, 0.092f, -0.34f, 0.0f, -0.23f, { 232, 84, 110, 255 } );
        break;
    case StickerIconE::TEAM_BOTH:
        p.ell( 0.0f, 0.44f, 0.5f, 0.13f, { 96, 170, 84, 255 } );
        for ( float s : { -1.0f, 1.0f } )
        {
            const Color c = s < 0.0f ? Color{ 230, 104, 92, 255 } : Color{ 88, 152, 214, 255 };
            p.line( s * 0.24f, 0.44f, s * -0.12f, -0.46f, 0.05f, { 245, 245, 240, 255 } );
            p.tri( s * -0.12f, -0.46f, s * -0.52f, -0.42f, s * -0.02f, -0.2f, c );
        }
        ball( p, 0.0f, 0.38f, 0.1f );
        break;
    case StickerIconE::TEAM_RESCUE:
        for ( int i = 0; i < 3; ++i ) p.arc( -0.4f + 0.4f * i, 0.46f, 0.2f, Pi * 1.1f, Pi * 1.9f, 0.06f, { 96, 168, 222, 255 }, 8 );
        for ( int i = 0; i < 8; ++i )
            p.arc( 0.0f, -0.04f, 0.4f, Pi * 0.25f * i - 0.04f, Pi * 0.25f * ( i + 1 ) + 0.04f, 0.2f, i % 2 ? White : Color{ 232, 92, 80, 255 }, 6 );
        ball( p, 0.0f, -0.04f, 0.2f );
        break;
    case StickerIconE::FEAST_FIREWORK:
    {
        p.circ( 0.0f, 0.0f, 0.62f, { 44, 52, 96, 255 } );
        const Color rays[3] = { { 255, 142, 150, 255 }, { 255, 220, 120, 255 }, { 150, 214, 255, 255 } };
        for ( int i = 0; i < 12; ++i )
        {
            const float a = 2.0f * Pi * i / 12.0f, c = std::cos( a ), s = std::sin( a );
            p.line( c * 0.12f, -0.12f + s * 0.12f, c * 0.32f, -0.12f + s * 0.32f, 0.03f, rays[i % 3] );
            p.circ( c * 0.4f, -0.12f + s * 0.4f, 0.034f, rays[i % 3] );
        }
        p.circ( 0.0f, -0.12f, 0.06f, White );
        p.ell( -0.18f, 0.5f, 0.36f, 0.13f, { 40, 84, 66, 255 } );
        p.ell( 0.2f, 0.5f, 0.32f, 0.11f, { 52, 104, 76, 255 } );
        p.line( 0.2f, 0.46f, 0.2f, 0.2f, 0.022f, White );
        p.tri( 0.2f, 0.2f, 0.36f, 0.26f, 0.2f, 0.32f, { 230, 80, 84, 255 } );
        break;
    }
    case StickerIconE::FEAST_PIG:
    {
        const Color pink = { 252, 178, 184, 255 }, deep = { 238, 138, 152, 255 };
        for ( float s : { -1.0f, 1.0f } )
        {
            p.tri( s * 0.2f, -0.34f, s * 0.5f, -0.5f, s * 0.44f, -0.12f, pink );
            p.tri( s * 0.28f, -0.32f, s * 0.46f, -0.42f, s * 0.42f, -0.18f, deep );
        }
        p.ell( 0.0f, 0.02f, 0.48f, 0.42f, pink );
        p.ell( 0.0f, 0.12f, 0.19f, 0.14f, deep );
        for ( float s : { -1.0f, 1.0f } ) p.ell( s * 0.07f, 0.12f, 0.03f, 0.05f, { 186, 86, 104, 255 } );
        eyes( p, 0.22f, -0.1f, 0.06f, t );
        cheeks( p, 0.34f, 0.08f, 0.07f );
        // the clover beside its snout
        for ( int i = 0; i < 4; ++i ) p.circ( 0.3f + 0.1f * std::sin( 0.785f + 1.571f * i ), 0.42f + 0.1f * std::cos( 0.785f + 1.571f * i ), 0.095f, { 74, 172, 84, 255 } );
        p.line( 0.3f, 0.42f, 0.42f, 0.66f, 0.03f, { 56, 138, 66, 255 } );
        break;
    }
    case StickerIconE::FEAST_EGG:
    case StickerIconE::FEAST_BASKET:
    {
        auto egg = [&]( float x, float y, float r, Color a, Color b )
        {
            p.ell( x, y, r * 0.78f, r, a );
            p.box( x - r * 0.74f, y - r * 0.12f, r * 1.48f, r * 0.24f, White );
            for ( int i = -1; i <= 1; ++i ) p.circ( x + i * r * 0.4f, y, r * 0.09f, b );
            for ( int i = 0; i < 2; ++i ) p.circ( x + ( i ? 0.26f : -0.26f ) * r, y + r * 0.5f, r * 0.1f, b ), p.circ( x + ( i ? 0.22f : -0.22f ) * r, y - r * 0.5f, r * 0.1f, b );
        };
        if ( icon == StickerIconE::FEAST_EGG )
        {
            egg( 0.0f, -0.02f, 0.5f, { 238, 92, 132, 255 }, { 255, 214, 96, 255 } );
            for ( int i = 0; i < 7; ++i ) p.tri( -0.5f + 0.15f * i, 0.6f, -0.36f + 0.15f * i, 0.6f, -0.48f + 0.17f * i, 0.3f - 0.05f * ( i % 2 ), i % 2 ? Color{ 118, 186, 84, 255 } : Color{ 94, 160, 68, 255 } );
            break;
        }
        p.arc( 0.0f, 0.0f, 0.44f, Pi, 2.0f * Pi, 0.06f, { 160, 108, 60, 255 }, 16 );
        egg( -0.24f, -0.02f, 0.24f, { 238, 92, 132, 255 }, { 255, 214, 96, 255 } );
        egg( 0.24f, -0.02f, 0.24f, { 84, 176, 218, 255 }, White );
        egg( 0.0f, -0.1f, 0.26f, { 252, 202, 74, 255 }, { 226, 82, 82, 255 } );
        p.quad( -0.5f, 0.06f, 0.5f, 0.06f, 0.36f, 0.56f, -0.36f, 0.56f, { 196, 142, 82, 255 } );
        for ( int i = 0; i < 4; ++i ) p.box( -0.4f + 0.22f * i, 0.18f + 0.12f * ( i % 2 ), 0.14f, 0.05f, { 160, 108, 60, 255 } ), p.box( -0.32f + 0.2f * i, 0.42f - 0.1f * ( i % 2 ), 0.12f, 0.05f, { 160, 108, 60, 255 } );
        p.box( -0.52f, 0.02f, 1.04f, 0.09f, { 172, 120, 68, 255 } );
        break;
    }
    case StickerIconE::FEAST_HARE:
    {
        const Color fur = { 194, 146, 102, 255 }, pale = { 252, 238, 216, 255 };
        for ( float s : { -1.0f, 1.0f } )
        {
            p.ell( s * 0.17f, -0.44f, 0.11f, 0.33f, fur, s * 0.2f );
            p.ell( s * 0.17f, -0.42f, 0.055f, 0.23f, { 250, 192, 184, 255 }, s * 0.2f );
        }
        p.ell( 0.0f, 0.16f, 0.4f, 0.36f, fur );
        for ( float s : { -1.0f, 1.0f } ) p.ell( s * 0.09f, 0.29f, 0.13f, 0.11f, pale );
        p.ell( 0.0f, 0.2f, 0.055f, 0.04f, { 226, 120, 130, 255 } );
        p.box( -0.045f, 0.36f, 0.09f, 0.1f, White );
        eyes( p, 0.17f, 0.08f, 0.06f, t );
        cheeks( p, 0.29f, 0.22f, 0.06f );
        break;
    }
    case StickerIconE::FEAST_LANTERN:
    case StickerIconE::FEAST_WALK:
    {
        const bool  walk = icon == StickerIconE::FEAST_WALK;
        const float x = walk ? 0.32f : 0.0f, y = walk ? 0.0f : 0.02f, r = walk ? 0.24f : 0.38f;
        p.circ( 0.0f, 0.0f, 0.62f, { 52, 60, 108, 255 } );
        for ( int i = 0; i < 5; ++i ) p.circ( -0.42f + 0.21f * i, -0.42f + 0.07f * ( i % 2 ), 0.02f, { 255, 244, 200, 255 } );
        p.circ( x, y, r * 1.42f, { 255, 196, 96, 70 } );
        p.line( x, y - r, x, y - r * 1.55f, 0.025f, { 90, 62, 44, 255 } );
        p.ell( x, y, r, r * 0.94f, { 252, 158, 58, 255 } );
        p.ell( x, y, r * 0.62f, r * 0.94f, { 255, 190, 92, 255 } );
        p.ell( x, y, r * 0.24f, r * 0.94f, { 255, 222, 146, 255 } );
        for ( float s : { -1.0f, 1.0f } ) p.box( x - r * 0.4f, y + s * r * 0.92f - 0.03f, r * 0.8f, 0.06f, { 96, 60, 42, 255 } );
        if ( walk )
        {
            // the companion looks up at it
            p.ell( -0.2f, 0.2f, 0.3f, 0.27f, { 178, 122, 82, 255 } );
            for ( float s : { -1.0f, 1.0f } ) p.ell( -0.2f + s * 0.29f, 0.2f, 0.08f, 0.2f, { 130, 86, 58, 255 }, s * -0.15f );
            p.ell( -0.18f, 0.31f, 0.15f, 0.11f, { 240, 216, 186, 255 } );
            p.ell( -0.17f, 0.26f, 0.05f, 0.04f, Ink );
            for ( float s : { -1.0f, 1.0f } ) p.circ( -0.18f + s * 0.11f, 0.13f, 0.045f, Ink ), p.circ( -0.165f + s * 0.11f, 0.115f, 0.016f, White );
        }
        break;
    }
    case StickerIconE::FEAST_CAKE:
    {
        const Color candles[3] = { { 236, 88, 100, 255 }, { 96, 176, 230, 255 }, { 255, 206, 84, 255 } };
        for ( int i = 0; i < 3; ++i )
        {
            const float x = -0.2f + 0.2f * i;
            p.box( x - 0.03f, -0.4f, 0.06f, 0.26f, candles[i] );
            p.ell( x, -0.49f, 0.045f, 0.08f, { 255, 190, 70, 255 } );
            p.ell( x, -0.47f, 0.022f, 0.045f, { 255, 244, 190, 255 } );
        }
        p.box( -0.32f, -0.16f, 0.64f, 0.26f, { 250, 172, 194, 255 } );
        p.box( -0.46f, 0.1f, 0.92f, 0.34f, { 238, 192, 126, 255 } );
        for ( int i = 0; i < 4; ++i ) p.circ( -0.24f + 0.16f * i, -0.12f + 0.03f * ( i % 2 ), 0.09f, White );
        for ( int i = 0; i < 5; ++i ) p.circ( -0.36f + 0.18f * i, 0.15f + 0.03f * ( i % 2 ), 0.105f, White );
        p.box( -0.32f, -0.2f, 0.64f, 0.06f, White );
        p.box( -0.46f, 0.07f, 0.92f, 0.06f, White );
        for ( int i = 0; i < 4; ++i ) p.circ( -0.33f + 0.22f * i, 0.05f, 0.055f, { 226, 54, 62, 255 } );
        p.ell( 0.0f, 0.47f, 0.56f, 0.07f, { 226, 222, 214, 255 } );
        break;
    }
    default: p.circ( 0.0f, 0.0f, 0.4f, gold ); break;
    }
}

}   // namespace

Color stickerColor( const StickerS &s )
{
    static const Color pastel[8] = { { 255, 226, 214, 255 }, { 214, 236, 252, 255 }, { 220, 244, 214, 255 }, { 252, 240, 200, 255 },
                                     { 238, 222, 250, 255 }, { 210, 244, 238, 255 }, { 252, 220, 236, 255 }, { 236, 236, 214, 255 } };
    unsigned h = 2166136261u;
    for ( char ch : s.m_id ) h = ( h ^ static_cast<unsigned char>( ch ) ) * 16777619u;
    return pastel[h % 8];
}

void drawSticker( const Ui &ui, const StickerS &s, const StickerLookS &l )
{
    PenS p;
    p.m_c = l.m_centre;
    p.m_r = l.m_radius;
    p.m_cos = std::cos( l.m_rot );
    p.m_sin = std::sin( l.m_rot );
    p.m_alpha = std::clamp( l.m_alpha, 0.0f, 1.0f );
    // The shadow: tight when pressed, wide and soft when held up.
    const float   off = 0.05f + 0.12f * l.m_lift;
    const Vector2 sc = { l.m_centre.x + off * l.m_radius * 0.6f, l.m_centre.y + off * l.m_radius };
    for ( int i = 3; i >= 1; --i )
        DrawCircleV( sc, l.m_radius * ( 1.0f + 0.04f * i * ( 1.0f + l.m_lift ) ), { 40, 30, 20, static_cast<unsigned char>( ( 26 - 4 * i ) * p.m_alpha * ( 1.0f - 0.3f * l.m_lift ) ) } );
    // The die-cut rim and the badge.
    p.circ( 0.0f, 0.0f, 1.0f, { 255, 255, 255, 255 } );
    p.circ( 0.0f, 0.0f, 0.88f, stickerColor( s ) );
    p.arc( 0.0f, 0.0f, 0.88f, Pi * 0.95f, Pi * 1.55f, 0.04f, { 255, 255, 255, 160 }, 10 );   // a gloss
    PenS art = p;
    art.m_r = l.m_radius * 0.95f;
    if ( s.m_icon == StickerIconE::CRITTER ) critterFace( art, static_cast<CritterKindE>( s.m_kind ), l.m_time );
    else momentIcon( ui, art, s.m_icon, l.m_time );
    // Peeled back: the lower right edge folds over, its back the backing's silver-white.
    if ( l.m_peel > 0.01f )
    {
        const float a = Pi * 0.25f, w = 0.25f + 0.55f * l.m_peel;
        const float cx = std::cos( a ), cy = std::sin( a );
        const float bx = cx * ( 1.0f - w ), by = cy * ( 1.0f - w );                    // where the fold runs
        const float tx = -cy, ty = cx;                                                   // along the fold
        const float half = std::sqrt( std::max( 0.0f, 1.0f - ( 1.0f - w ) * ( 1.0f - w ) ) );
        const float fx = bx - cx * w * 0.9f, fy = by - cy * w * 0.9f;                    // the folded tip
        p.tri( bx + tx * half, by + ty * half, bx - tx * half, by - ty * half, cx * 1.02f, cy * 1.02f, { 214, 206, 192, 255 } );
        p.tri( bx + tx * half, by + ty * half, bx - tx * half, by - ty * half, fx, fy, { 236, 236, 240, 255 } );
        p.line( bx + tx * half, by + ty * half, bx - tx * half, by - ty * half, 0.02f, { 180, 170, 160, 255 } );
    }
}

void drawStickerSlot( const Ui &ui, Vector2 centre, float radius, Color ink )
{
    const int n = 22;
    for ( int i = 0; i < n; i += 2 )
    {
        const float a0 = 2.0f * Pi * i / n, a1 = 2.0f * Pi * ( i + 1 ) / n;
        DrawLineEx( { centre.x + std::cos( a0 ) * radius, centre.y + std::sin( a0 ) * radius }, { centre.x + std::cos( a1 ) * radius, centre.y + std::sin( a1 ) * radius },
                    std::max( 1.5f, radius * 0.05f ), ink );
    }
    DrawCircleV( centre, radius * 0.86f, { ink.r, ink.g, ink.b, 22 } );
    ui.text( "?", centre.x, centre.y - radius * 0.42f, radius * 0.84f, { ink.r, ink.g, ink.b, 110 }, AlignE::CENTER, false );
}

}   // namespace evergreen
