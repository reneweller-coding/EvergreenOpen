/**
 * @file StickerPen.h
 * @brief The stickers' pen: shapes in the badge's own frame (unit radius, turned with the sticker), shared by the files
 *        that draw the stickers' art (StickerArt.cpp, StickerArtFish.cpp).
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

#include <raylib.h>

#include <cmath>

namespace evergreen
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
        if ( cross > 0.0f )
            DrawTriangle( a, d, b, c( k ) );
        else
            DrawTriangle( a, b, d, c( k ) );
    }

    /** @brief A triangle in the frame. */
    void tri( float x1, float y1, float x2, float y2, float x3, float y3, Color k ) const
    {
        tri( p( x1, y1 ), p( x2, y2 ), p( x3, y3 ), k );
    }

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
    void line( float x1, float y1, float x2, float y2, float w, Color k ) const
    {
        DrawLineEx( p( x1, y1 ), p( x2, y2 ), w * m_r, c( k ) );
    }

    /** @brief An arc (a0 .. a1, rad, 0 = right, y down). */
    void arc( float x, float y, float r, float a0, float a1, float w, Color k, int seg = 14 ) const
    {
        for ( int i = 0; i < seg; ++i )
        {
            const float u0 = a0 + ( a1 - a0 ) * i / seg, u1 = a0 + ( a1 - a0 ) * ( i + 1 ) / seg;
            line( x + std::cos( u0 ) * r, y + std::sin( u0 ) * r, x + std::cos( u1 ) * r, y + std::sin( u1 ) * r, w,
                  k );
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

/**
 * @brief A catch of the page "By the water": the fish, the shoe, the ball, the bottle.
 * @param[in] p     the pen
 * @param[in] fish  FishE
 * @param[in] time  seconds (a blink)
 */
void fishSticker( const PenS &p, int fish, float time );

/**
 * @param[in] fish  FishE
 * @return its badge's colour
 */
Color fishStickerColor( int fish );

/**
 * @brief A sticker of the page "Master holes": a course's landmark (StickerArtMaster.cpp).
 * @param[in] p       the pen
 * @param[in] course  0 .. 7 in the courses' order (StickerS::m_kind)
 * @param[in] time    seconds (the windmill turns)
 */
void masterSticker( const PenS &p, int course, float time );

/**
 * @param[in] course  0 .. 7
 * @return its badge's colour (the sky)
 */
Color masterStickerColor( int course );

/**
 * @brief A small one-coloured fish, its head to the left (the panels).
 * @param[in] c     the middle (pixels)
 * @param[in] r     half its length
 * @param[in] tint  the colour
 */
void drawFishIcon( Vector2 c, float r, Color tint );

/**
 * @brief A small red and white float (the cast's bar).
 * @param[in] c  the middle (pixels)
 * @param[in] r  half its height
 */
void drawFloatIcon( Vector2 c, float r );

}   // namespace evergreen
