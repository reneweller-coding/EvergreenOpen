/**
 * @file FeastHud.cpp
 * @brief The feasts in the HUD (Feasts.h): the Easter basket's line, there for a moment at the hole's start and whenever an
 *        egg was found (never a standing score: nobody has to find them all), and the finale's quiet hint.
 * @author Rene Weller
 */
#include "FeastHud.h"
#include "Achievements.h"
#include "Feasts.h"
#include "GameHud.h"
#include "HudStyle.h"
#include "Lang.h"
#include "MathUtil.h"
#include "MenuUtil.h"
#include "Showcase.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

using namespace menu;

namespace
{

/** @return a colour with its alpha scaled */
Color faded( Color c, float a )
{
    return { c.r, c.g, c.b, static_cast<unsigned char>( c.a * clampf( a, 0.0f, 1.0f ) ) };
}

/** @brief A little wicker basket with eggs peeping out (middle c, half its width r). */
void drawBasket( Vector2 c, float r, float a )
{
    const Color wicker = faded( { 184, 128, 72, 255 }, a ), dark = faded( { 142, 94, 50, 255 }, a );
    DrawRing( { c.x, c.y - r * 0.05f }, r * 0.82f, r * 1.0f, 180.0f, 360.0f, 24, dark );
    for ( int i = 0; i < 3; ++i )
    {
        static const Color eggs[3] = { { 236, 88, 128, 255 }, { 252, 200, 66, 255 }, { 70, 172, 214, 255 } };
        const float        x = c.x + ( i - 1 ) * r * 0.55f, y = c.y - r * ( i == 1 ? 0.22f : 0.08f );
        DrawEllipse( static_cast<int>( x ), static_cast<int>( y ), r * 0.3f, r * 0.4f, faded( eggs[i], a ) );
        DrawRectangleRec( { x - r * 0.25f, y - r * 0.06f, r * 0.5f, r * 0.09f },
                          faded( { 255, 252, 244, 255 }, 0.9f * a ) );
    }
    DrawRectangleRounded( { c.x - r, c.y, 2.0f * r, r * 0.3f }, 0.9f, 6, dark );
    DrawTriangle( { c.x - r * 0.9f, c.y + r * 0.28f }, { c.x - r * 0.62f, c.y + r * 0.95f },
                  { c.x + r * 0.62f, c.y + r * 0.95f }, wicker );
    DrawTriangle( { c.x - r * 0.9f, c.y + r * 0.28f }, { c.x + r * 0.62f, c.y + r * 0.95f },
                  { c.x + r * 0.9f, c.y + r * 0.28f }, wicker );
}

}   // namespace

bool feastBasketShown()
{
    const BasketS &b = feastBasket();
    return b.m_hidden > 0 && ( b.m_age < 4.5f || ( b.m_found == 0 && b.m_shown < 6.0f ) );
}

void feastBasketLine( const Ui &ui, float x, float y, bool middle, const HudContextS *slim )
{
    if ( !feastBasketShown() ) return;
    const BasketS    &b = feastBasket();
    const bool        fresh = b.m_age < 4.5f;
    const float       a = fresh ? smooth01( b.m_age / 0.2f ) * smooth01( ( 4.5f - b.m_age ) / 0.6f )
                                : smooth01( b.m_shown / 0.4f ) * smooth01( ( 6.0f - b.m_shown ) / 0.6f );
    const bool        all = b.m_found >= b.m_hidden;
    const std::string line =
        b.m_found == 0
            ? std::string( TextFormat( L( "%d Eier sind hier versteckt", "%d eggs are hidden here" ), b.m_hidden ) )
        : all ? std::string( L( "Alle Eier gefunden!", "Every egg found!" ) )
              : std::string( TextFormat( L( "Osterei! %d von %d", "Easter egg! %d of %d" ), b.m_found, b.m_hidden ) );
    const float     size = S( slim ? 19 : 21 ), w = ui.width( line, size ) + S( slim ? 68 : 74 ), hgt = S( slim ? 38 : 42 );
    const Rectangle r = slim ? hud::underHole( *slim, w, hgt ) : Rectangle{ middle ? x - w * 0.5f : x, y, w, hgt };
    const float     pop = fresh ? 1.0f + 0.12f * std::exp( -5.0f * b.m_age ) * std::cos( 14.0f * b.m_age ) : 1.0f;
    if ( slim )
        hud::glass( r, a );
    else
        ui.panel( r, faded( { 252, 247, 236, 225 }, a ) );
    drawBasket( { r.x + S( slim ? 28 : 30 ), r.y + hgt * 0.5f - S( 1 ) }, S( slim ? 12.0f : 14.0f ) * pop, a );
    hud::textAt( ui, line, r.x + S( slim ? 52 : 58 ), r.y + hgt * 0.5f, size, faded( slim ? hud::Cream : Ink, a ) );
}

namespace
{

/** @brief The round: under the hole's panel, below the line of a ghost or the daily round; with touch buttons in the middle. */
void drawBasketLine( const HudContextS &h )
{
    if ( h.m_intro >= 0.0f || h.m_photo || h.m_paused || ( h.m_show && h.m_show->replaying() ) ) return;
    if ( h.m_slim )
        feastBasketLine( *h.m_ui, 0.0f, 0.0f, false, &h );
    else if ( h.m_touch )
        feastBasketLine( *h.m_ui, Ui::viewW() * 0.5f, S( toastsPending() > 0 ? 206 : 163 ), true );   // under a message, not behind it
    else
        feastBasketLine( *h.m_ui, S( h.m_left ), S( ( h.m_playerCount > 1 && h.m_golfer ? 168 : 136 ) + h.m_underHole - FeastLineHeight ), false );   // Game counts it in
}

/** @brief The finale: how to go on, once the first flowers have opened (drawHud() is not called behind the scorecard). */
void drawFinaleHint( const HudContextS &h )
{
    const float t = feastFinaleTime();
    if ( t < 5.0f || h.m_demo || h.m_photo ) return;
    const char *text = h.m_touch     ? L( "Tippen: zur Scorekarte", "Tap: to the scorecard" )
                       : h.m_gamepad ? L( "A: zur Scorekarte", "A: to the scorecard" )
                                     : L( "Leertaste: zur Scorekarte", "Space: to the scorecard" );
    // in the corner: the golfers stand at the foot of the picture, on either side of the flag
    h.m_ui->text( text, Ui::viewW() - S( 28 ), Ui::viewH() - S( 48 ), S( 22 ),
                  faded( { 255, 250, 236, 220 }, smooth01( ( t - 5.0f ) / 1.2f ) ), AlignE::RIGHT, true );
}

const HudRegistrarS g_basketHud( "basket", 18, &drawBasketLine );   ///< registers the line
const HudRegistrarS g_finaleHud( "finale", 91, &drawFinaleHint );   ///< registers the hint

}   // namespace

}   // namespace evergreen
