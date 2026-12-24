/**
 * @file HudWater.cpp
 * @brief A HUD element: a small water-drop pictogram with "Wasser" / "Water" over water that lies within reach of the
 *        shot's landing zone but is hidden from the camera (WaterHint.h). Like the pin beacon: only while the player
 *        sets up a shot, never in a replay or the flyover.
 * @author Rene Weller
 */
#include "GameHud.h"
#include "HudStyle.h"
#include "Lang.h"
#include "Palette.h"
#include "Showcase.h"
#include "WaterHint.h"

#include <cmath>

namespace evergreen
{

namespace
{

/** @return pixels for design pixels */
float px( float v )
{
    return v * Ui::scale();
}

/** @return a colour with its alpha scaled */
Color faded( Color c, float a )
{
    c.a = static_cast<unsigned char>( clampf( c.a * a, 0.0f, 255.0f ) );
    return c;
}

/**
 * @brief A water drop: a round belly and a pointed top, a white rim, a highlight.
 * @param[in] c     the belly's middle
 * @param[in] r     its radius
 * @param[in] fill  the colour
 */
void drop( Vector2 c, float r, Color fill )
{
    const Vector2 tip = { c.x, c.y - r * 2.1f };
    const float   a = 0.62f;   // where the flanks leave the belly
    const Vector2 lft = { c.x - r * std::cos( a ), c.y - r * std::sin( a ) }, rgt = { c.x + r * std::cos( a ), c.y - r * std::sin( a ) };
    const float   rim = std::max( 1.5f, r * 0.2f );
    // The rim: the same shape a little larger in white.
    const Vector2 tipO = { tip.x, tip.y - rim * 1.6f };
    const Vector2 lftO = { c.x - ( r + rim ) * std::cos( a ), c.y - ( r + rim ) * std::sin( a ) };
    const Vector2 rgtO = { c.x + ( r + rim ) * std::cos( a ), c.y - ( r + rim ) * std::sin( a ) };
    const Color   white = { 255, 252, 244, fill.a };
    DrawCircleV( c, r + rim, white );
    DrawTriangle( tipO, lftO, rgtO, white );
    DrawCircleV( c, r, fill );
    DrawTriangle( tip, lft, rgt, fill );
    // A soft highlight on the belly.
    DrawCircleV( { c.x - r * 0.35f, c.y - r * 0.2f }, r * 0.28f, { 255, 255, 255, static_cast<unsigned char>( fill.a * 0.7f ) } );
}

/**
 * @param[in] h  the snapshot
 * @param[in] r  a rectangle (HUD pixels)
 * @return nothing else is there: no touch button, not the hole, the wind and the shot panel, the spin ball, the meter, the minimap
 */
bool freePlace( const HudContextS &h, Rectangle r )
{
    const float W = Ui::viewW(), H = Ui::viewH();
    if ( r.x < px( 8 ) || r.x + r.width > W - px( 8 ) || r.y < px( 8 ) || r.y + r.height > H - px( 8 ) ) return false;
    if ( !clearOfTouch( h, r, px( 6 ) ) ) return false;
    if ( h.m_slim )
    {
        // Never over the golfer either.
        const Rectangle taken[] = { { 0, 0, W, px( 66 ) },  { 0, H - px( 122 ), W, px( 122 ) }, { W - px( 160 ), 0, px( 160 ), px( 210 ) },
                                    h.m_figure,             hud::keysPlace(),                   hud::underHoleTaken() };
        for ( const Rectangle &t : taken )
            if ( t.width > 0.0f && CheckCollisionRecs( r, t ) ) return false;
        return true;
    }
    const float     side = h.m_mirror ? W - px( 420 ) : 0.0f;   // the shot panel and the spin ball
    const Rectangle taken[] = { { 0, 0, px( 330 ), px( 170 + h.m_underHole ) }, { W * 0.5f - px( 200 ), 0, px( 400 ), px( 166 ) },
                                { side, H - px( 196 ), px( 420 ), px( 196 ) },  { px( 300 ), H - px( 206 ), W - px( 600 ), px( 206 ) },
                                { W - px( 260 ), 0, px( 260 ), px( 332 ) } };
    for ( const Rectangle &t : taken )
        if ( CheckCollisionRecs( r, t ) ) return false;
    return true;
}

Rectangle g_drawn{};   ///< the drop and its word as last drawn

/** @brief The pictogram over the hidden water. */
void waterDrop( const HudContextS &h )
{
    g_drawn = {};
    const WaterHintS &w = waterHint();
    if ( !w.m_show || !h.m_settings || !h.m_ui || !( h.m_aiming || h.m_swinging ) || h.m_demo || h.m_photo ) return;
    if ( h.m_intro >= 0.0f || ( h.m_show && h.m_show->replaying() ) ) return;
    // Only in front of the camera; held inside the picture.
    const Camera3D &cam = w.m_camera;
    const Vector3   fwd = Vector3Normalize( cam.target - cam.position );
    if ( Vector3DotProduct( w.m_water - cam.position, fwd ) < 2.0f ) return;
    const InsetS  in = Ui::inset();
    const Vector2 s = GetWorldToScreen( w.m_water + Vector3{ 0.0f, 0.4f, 0.0f }, cam );
    const float   W = Ui::viewW(), H = Ui::viewH();
    Vector2       p = { clampf( s.x - in.m_left, px( 60 ), W - px( 60 ) ), clampf( s.y - in.m_top, px( 140 ), H - px( 170 ) ) };
    const std::string t = L( "Wasser", "Water" );
    const float       size = px( 17 );
    const float       tw = h.m_ui->width( t, size ) + px( 18 ), th = px( 26 );
    // Never under a button or a panel: the nearest free place round it (upwards first; none near: it stays).
    auto place = [&]( Vector2 q ) { return Rectangle{ q.x - tw * 0.5f - px( 4 ), q.y - px( 30 ), tw + px( 8 ), px( 72 ) }; };
    bool found = freePlace( h, place( p ) );
    for ( int ring = 1; ring <= 36 && !found; ++ring )
        for ( int k = 0; k <= 8 && !found; ++k )
            for ( float sgn : { 1.0f, -1.0f } )
            {
                const float   a = sgn * k * PI / 8.0f;
                const Vector2 q = { p.x + std::sin( a ) * px( 10 ) * ring, p.y - std::cos( a ) * px( 10 ) * ring };
                if ( !freePlace( h, place( q ) ) ) continue;
                p = q;
                found = true;
                break;
            }
    g_drawn = place( p );
    // A soft pool of light under it, the drop, the word in a small pill.
    const float r = px( 10 );
    DrawCircleGradient( static_cast<int>( p.x ), static_cast<int>( p.y ), px( 26 ), { 150, 210, 255, 90 }, { 150, 210, 255, 0 } );
    drop( { p.x, p.y - px( 4 ) }, r, withAlpha( paletteColor( PaletteE::WATER_MARK ), 240 ) );
    const Rectangle pill = { p.x - tw * 0.5f, p.y + px( 12 ), tw, th };
    if ( h.m_slim )
    {
        hud::glass( pill );
        hud::textAt( *h.m_ui, t, p.x, pill.y + th * 0.5f, size, { 176, 220, 255, 255 }, AlignE::CENTER );
        return;
    }
    h.m_ui->panel( pill, faded( { 238, 247, 255, 230 }, 1.0f ) );
    h.m_ui->text( t, p.x, pill.y + ( th - size ) * 0.5f - px( 1 ), size, { 40, 104, 168, 255 }, AlignE::CENTER, false );
}

const HudRegistrarS g_waterDrop( "waterdrop", 9, &waterDrop );   ///< just over the pin beacon

}   // namespace

Rectangle hud::waterDrawn()
{
    return g_drawn;
}

}   // namespace evergreen
