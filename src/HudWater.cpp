/**
 * @file HudWater.cpp
 * @brief A HUD element: a small water-drop pictogram with "Wasser" / "Water" over water that lies within reach of the
 *        shot's landing zone but is hidden from the camera (WaterHint.h). Like the pin beacon: only while the player
 *        sets up a shot, never in a replay or the flyover.
 * @author Rene Weller
 */
#include "GameHud.h"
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

/** @brief The pictogram over the hidden water. */
void waterDrop( const HudContextS &h )
{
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
    // A soft pool of light under it, the drop, the word in a small pill.
    const float r = px( 10 );
    DrawCircleGradient( static_cast<int>( p.x ), static_cast<int>( p.y ), px( 26 ), { 150, 210, 255, 90 }, { 150, 210, 255, 0 } );
    drop( { p.x, p.y - px( 4 ) }, r, withAlpha( paletteColor( PaletteE::WATER_MARK ), 240 ) );
    const std::string t = L( "Wasser", "Water" );
    const float       size = px( 17 );
    const float       tw = h.m_ui->width( t, size ) + px( 18 ), th = px( 26 );
    const Rectangle   pill = { p.x - tw * 0.5f, p.y + px( 12 ), tw, th };
    h.m_ui->panel( pill, faded( { 238, 247, 255, 230 }, 1.0f ) );
    h.m_ui->text( t, p.x, pill.y + ( th - size ) * 0.5f - px( 1 ), size, { 40, 104, 168, 255 }, AlignE::CENTER, false );
}

const HudRegistrarS g_waterDrop( "waterdrop", 9, &waterDrop );   ///< just over the pin beacon

}   // namespace

}   // namespace evergreen
