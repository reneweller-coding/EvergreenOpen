/**
 * @file GameHud.cpp
 * @brief The HUD's registry and its built-in elements, the scorecard, the minimap.
 * @author Rene Weller
 */
#include "GameHud.h"

#include "Clubs.h"
#include "Lang.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace evergreen
{

namespace
{

/** @brief A registered element. */
struct ElementS
{
    const char *m_id;
    int         m_order;
    HudDrawFn   m_fn;
};

/** @return the elements */
std::vector<ElementS> &elements()
{
    static std::vector<ElementS> e;
    return e;
}

const Color Ink = { 52, 46, 40, 255 };          ///< dark warm text on light panels
const Color Paper = { 252, 247, 236, 225 };     ///< the panels: warm cream
const Color Soft = { 120, 108, 96, 255 };       ///< secondary text
const Color Leaf = { 96, 168, 84, 255 };        ///< friendly green
const Color Sun = { 246, 186, 72, 255 };        ///< warm gold
const Color Berry = { 222, 98, 86, 255 };       ///< soft red

/** @return pixels for design pixels */
float S( float v )
{
    return v * Ui::scale();
}

/** @brief The hole: number, name, par, length, strokes, the round so far. */
void holePanel( const HudContextS &h )
{
    if ( !h.m_hole ) return;
    const Ui &ui = *h.m_ui;
    ui.panel( { S( 20 ), S( 18 ), S( 300 ), S( 112 ) }, Paper );
    ui.text( TextFormat( L( "Loch %d", "Hole %d" ), h.m_holeNumber ), S( 36 ), S( 26 ), S( 30 ), Ink, AlignE::LEFT, false );
    ui.text( holeName( *h.m_hole ), S( 140 ), S( 31 ), S( 22 ), Soft, AlignE::LEFT, false );
    ui.text( TextFormat( "Par %d  ·  %.0f m", h.m_hole->m_par, holeLength( *h.m_hole ) ), S( 36 ), S( 62 ), S( 22 ), Ink, AlignE::LEFT, false );
    int total = 0, par = 0;
    if ( h.m_round )
    {
        total = h.m_round->total();
        par = h.m_round->parSoFar();
    }
    const int   diff = total - par;
    const char *round = diff == 0 ? "E" : TextFormat( "%+d", diff );
    ui.text( TextFormat( L( "Schlag %d", "Stroke %d" ), h.m_strokes + ( h.m_flying ? 0 : 1 ) ), S( 36 ), S( 92 ), S( 22 ), Ink, AlignE::LEFT, false );
    ui.text( TextFormat( L( "Runde %s", "Round %s" ), round ), S( 304 ), S( 92 ), S( 22 ), diff <= 0 ? Leaf : Soft, AlignE::RIGHT, false );
}

/** @brief The wind: an arrow turned as the camera looks, its speed. */
void windGauge( const HudContextS &h )
{
    const Ui     &ui = *h.m_ui;
    const float   w = static_cast<float>( GetScreenWidth() );
    const Vector2 c = { w * 0.5f, S( 62 ) };
    ui.panel( { c.x - S( 70 ), S( 18 ), S( 140 ), S( 100 ) }, Paper );
    const float speed = std::sqrt( h.m_wind.x * h.m_wind.x + h.m_wind.z * h.m_wind.z );
    // The wind's direction relative to where the camera looks: up the screen is away from the camera.
    const float a = std::atan2( h.m_wind.x, h.m_wind.z ) - h.m_cameraYaw;
    const Vector2 d = { -std::sin( a ), -std::cos( a ) };
    const Vector2 tip = { c.x + d.x * S( 26 ), c.y - S( 8 ) + d.y * S( 26 ) };
    const Vector2 tail = { c.x - d.x * S( 22 ), c.y - S( 8 ) - d.y * S( 22 ) };
    DrawCircleV( { c.x, c.y - S( 8 ) }, S( 30 ), { 230, 236, 240, 255 } );
    DrawLineEx( tail, tip, S( 6 ), speed < 0.3f ? Soft : Color{ 80, 140, 210, 255 } );
    const Vector2 n = { -d.y, d.x };
    DrawTriangle( { tip.x + d.x * S( 6 ), tip.y + d.y * S( 6 ) }, { tip.x - d.x * S( 8 ) - n.x * S( 9 ), tip.y - d.y * S( 8 ) - n.y * S( 9 ) },
                  { tip.x - d.x * S( 8 ) + n.x * S( 9 ), tip.y - d.y * S( 8 ) + n.y * S( 9 ) }, { 80, 140, 210, 255 } );
    DrawTriangle( { tip.x + d.x * S( 6 ), tip.y + d.y * S( 6 ) }, { tip.x - d.x * S( 8 ) + n.x * S( 9 ), tip.y - d.y * S( 8 ) + n.y * S( 9 ) },
                  { tip.x - d.x * S( 8 ) - n.x * S( 9 ), tip.y - d.y * S( 8 ) - n.y * S( 9 ) }, { 80, 140, 210, 255 } );
    ui.text( TextFormat( "%s m/s", number( speed, 1 ).c_str() ), c.x, S( 92 ), S( 20 ), Ink, AlignE::CENTER, false );
}

/** @brief The shot: club, type, carry, lie, distance to the pin, power shots. */
void shotPanel( const HudContextS &h )
{
    if ( !h.m_setup || ( !h.m_aiming && !h.m_swinging ) ) return;
    const Ui   &ui = *h.m_ui;
    const float H = static_cast<float>( GetScreenHeight() );
    const float x = S( 20 ), y = H - S( 186 );
    ui.panel( { x, y, S( 300 ), S( 166 ) }, Paper );
    ui.text( clubName( h.m_setup->m_club ), x + S( 16 ), y + S( 10 ), S( 32 ), Ink, AlignE::LEFT, false );
    ui.text( shotTypeName( h.m_setup->m_type ), x + S( 284 ), y + S( 18 ), S( 22 ), Leaf, AlignE::RIGHT, false );
    const bool putt = h.m_setup->m_type == ShotTypeE::PUTT;
    ui.text( TextFormat( putt ? L( "Reichweite %.0f m", "Range %.0f m" ) : L( "Weite ~%.0f m", "Carry ~%.0f m" ), h.m_carry ),
             x + S( 16 ), y + S( 50 ), S( 22 ), Ink, AlignE::LEFT, false );
    ui.text( TextFormat( L( "Fahne %s m", "Pin %s m" ), number( h.m_distance, h.m_distance < 20.0f ? 1 : 0 ).c_str() ),
             x + S( 284 ), y + S( 50 ), S( 22 ), Ink, AlignE::RIGHT, false );
    ui.text( TextFormat( L( "Lage: %s", "Lie: %s" ), surfaceName( h.m_lie ) ), x + S( 16 ), y + S( 80 ), S( 20 ), Soft, AlignE::LEFT, false );
    if ( !putt )
    {
        const Color pc = h.m_setup->m_powerShot ? Berry : Soft;
        ui.text( TextFormat( L( "Power-Schlag: %s (%d übrig)", "Power shot: %s (%d left)" ),
                             h.m_setup->m_powerShot ? L( "an", "on" ) : L( "aus", "off" ), h.m_powerShots ),
                 x + S( 16 ), y + S( 106 ), S( 20 ), pc, AlignE::LEFT, false );
    }
    if ( h.m_golfer ) ui.text( h.m_golfer->m_name, x + S( 16 ), y + S( 134 ), S( 20 ), Soft, AlignE::LEFT, false );
}

/** @brief The impact point on the ball (spin). */
void impactBall( const HudContextS &h )
{
    if ( !h.m_setup || !h.m_aiming || h.m_setup->m_type == ShotTypeE::PUTT ) return;
    const float   H = static_cast<float>( GetScreenHeight() );
    const Vector2 c = { S( 370 ), H - S( 104 ) };
    DrawCircleV( c, S( 40 ), { 60, 50, 40, 60 } );
    DrawCircleV( c, S( 36 ), { 250, 250, 246, 255 } );
    DrawCircleLinesV( c, S( 36 ), { 180, 170, 160, 255 } );
    DrawLineV( { c.x - S( 36 ), c.y }, { c.x + S( 36 ), c.y }, { 220, 214, 204, 255 } );
    DrawLineV( { c.x, c.y - S( 36 ) }, { c.x, c.y + S( 36 ) }, { 220, 214, 204, 255 } );
    const Vector2 p = { c.x + h.m_setup->m_impact.x * S( 30 ), c.y - h.m_setup->m_impact.y * S( 30 ) };
    DrawCircleV( p, S( 7 ), Berry );
    const Vector2 i = h.m_setup->m_impact;
    const char   *label = i.y > 0.35f ? L( "Topspin", "Topspin" ) : i.y < -0.35f ? L( "Rückspin", "Backspin" ) : "";
    const char   *side = i.x < -0.35f ? "Draw" : i.x > 0.35f ? "Fade" : "";
    h.m_ui->text( TextFormat( "%s %s", label, side ), c.x, c.y + S( 42 ), S( 17 ), { 255, 255, 255, 230 }, AlignE::CENTER );
}

/** @brief The three-click meter. */
void swingMeter( const HudContextS &h )
{
    if ( !h.m_meter || !h.m_setup || ( !h.m_aiming && !h.m_swinging ) ) return;
    const SwingMeter &m = *h.m_meter;
    const float       W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float       bw = S( 560 ), bh = S( 34 ), x0 = W * 0.5f - bw * 0.5f, y = H - S( 108 );
    const float       lo = -0.3f, hi = 1.0f;
    auto              X = [&]( float v ) { return x0 + ( v - lo ) / ( hi - lo ) * bw; };
    h.m_ui->panel( { x0 - S( 14 ), y - S( 14 ), bw + S( 28 ), bh + S( 46 ) }, Paper );
    // The bar: a soft gradient from the impact line to full power.
    DrawRectangleRounded( { x0, y, bw, bh }, 0.4f, 8, { 236, 228, 214, 255 } );
    DrawRectangleGradientH( static_cast<int>( X( 0.0f ) ), static_cast<int>( y + S( 4 ) ), static_cast<int>( X( 1.0f ) - X( 0.0f ) ),
                            static_cast<int>( bh - S( 8 ) ), { 170, 214, 140, 255 }, { 246, 170, 90, 255 } );
    // The accuracy window round the impact line, its perfect middle.
    const float w = m.window();
    DrawRectangleRec( { X( -w ), y - S( 3 ), X( w ) - X( -w ), bh + S( 6 ) }, { 96, 168, 84, 200 } );
    DrawRectangleRec( { X( -w * 0.25f ), y - S( 3 ), X( w * 0.25f ) - X( -w * 0.25f ), bh + S( 6 ) }, Sun );
    // The recommended power (assist).
    if ( m.recommend() >= 0.0f && h.m_settings && h.m_settings->m_assists.m_powerMark )
    {
        const float rx = X( m.recommend() );
        DrawTriangle( { rx, y - S( 2 ) }, { rx - S( 8 ), y - S( 14 ) }, { rx + S( 8 ), y - S( 14 ) }, { 80, 140, 210, 255 } );
    }
    // The power set.
    if ( m.state() == SwingMeter::StateE::FALLING || m.state() == SwingMeter::StateE::DONE )
        DrawRectangleRec( { X( m.power() ) - S( 2 ), y - S( 6 ), S( 4 ), bh + S( 12 ) }, Berry );
    // The marker.
    if ( m.state() != SwingMeter::StateE::IDLE )
    {
        const float mx = X( m.marker() );
        DrawRectangleRounded( { mx - S( 4 ), y - S( 9 ), S( 8 ), bh + S( 18 ) }, 0.5f, 4, Ink );
    }
    h.m_ui->text( TextFormat( "%d%%", static_cast<int>( std::round( m.power() * 100.0f ) ) ), X( 1.0f ), y + bh + S( 4 ), S( 18 ), Soft,
                  AlignE::RIGHT, false );
}

/** @brief The hole from above, the ball and the pin on it. */
void minimap( const HudContextS &h )
{
    if ( !h.m_minimap || h.m_minimap->id == 0 || !h.m_terrain ) return;
    const float   W = static_cast<float>( GetScreenWidth() );
    const float   mh = S( 300 ), mw = mh * h.m_minimap->width / std::max( 1, h.m_minimap->height );
    const Vector2 o = { W - S( 20 ) - mw, S( 18 ) };
    h.m_ui->panel( { o.x - S( 6 ), o.y - S( 6 ), mw + S( 12 ), mh + S( 12 ) }, Paper );
    DrawTexturePro( *h.m_minimap, { 0, 0, static_cast<float>( h.m_minimap->width ), static_cast<float>( h.m_minimap->height ) },
                    { o.x, o.y, mw, mh }, { 0, 0 }, 0.0f, WHITE );
    const Vector2 lo = h.m_terrain->gridMin(), hi = h.m_terrain->gridMax();
    auto          at = [&]( Vector3 p )
    { return Vector2{ o.x + ( hi.x - p.x ) / ( hi.x - lo.x ) * mw, o.y + ( hi.y - p.z ) / ( hi.y - lo.y ) * mh }; };
    const Vector2 pin = at( h.m_pin ), ball = at( h.m_ball );
    DrawLineEx( pin, { pin.x, pin.y - S( 10 ) }, S( 2 ), Ink );
    DrawTriangle( { pin.x, pin.y - S( 10 ) }, { pin.x, pin.y - S( 5 ) }, { pin.x + S( 7 ), pin.y - S( 7.5f ) }, Berry );
    if ( h.m_aiming )
    {
        const Vector2 d = { -std::sin( h.m_aim ), -std::cos( h.m_aim ) };
        const float   len = h.m_carry / ( hi.y - lo.y ) * mh;
        DrawLineEx( ball, { ball.x + d.x * len, ball.y + d.y * len }, S( 2 ), { 255, 255, 255, 200 } );
    }
    DrawCircleV( ball, S( 4 ), WHITE );
    DrawCircleLinesV( ball, S( 4 ), Ink );
}

/** @brief The big friendly message. */
void banner( const HudContextS &h )
{
    if ( h.m_banner.empty() || h.m_bannerAge > 2.6f ) return;
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float in = smooth01( h.m_bannerAge / 0.25f ), out = 1.0f - smooth01( ( h.m_bannerAge - 2.1f ) / 0.5f );
    const float a = in * out;
    const float pop = 1.0f + 0.15f * ( 1.0f - in );
    Color       c = h.m_bannerColor;
    c.a = static_cast<unsigned char>( 255 * a );
    h.m_ui->text( h.m_banner, W * 0.5f, H * 0.26f, S( 64 ) * pop, c, AlignE::CENTER );
    if ( !h.m_subBanner.empty() )
        h.m_ui->text( h.m_subBanner, W * 0.5f, H * 0.26f + S( 70 ), S( 26 ), { 255, 255, 255, static_cast<unsigned char>( 235 * a ) }, AlignE::CENTER );
}

/** @brief What the keys do now. */
void hints( const HudContextS &h )
{
    if ( h.m_demo || h.m_touch || ( !h.m_aiming && !h.m_swinging ) ) return;
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    std::string t;
    if ( h.m_swinging )
        t = h.m_gamepad ? L( "A: Kraft, dann Treffpunkt", "A: power, then accuracy" ) : L( "Leertaste: Kraft, dann Treffpunkt", "Space: power, then accuracy" );
    else
        t = h.m_gamepad ? L( "Stick zielen · Steuerkreuz Schläger · X Schlagart · rechter Stick Spin · RB Power · A Schwung",
                             "Stick aim · D-pad club · X shot type · right stick spin · RB power · A swing" )
                        : L( "Pfeile zielen/Schläger · Tab Schlagart · WASD Spin · Q Power · C Blick · Leertaste Schwung",
                             "Arrows aim/club · Tab shot type · WASD spin · Q power · C look · Space swing" );
    h.m_ui->text( t, W * 0.5f, H - S( 26 ), S( 17 ), { 255, 255, 255, 220 }, AlignE::CENTER );
}

const HudRegistrarS g_hole( "hole", 10, &holePanel );       ///< built-in
const HudRegistrarS g_wind( "wind", 20, &windGauge );       ///< built-in
const HudRegistrarS g_shot( "shot", 30, &shotPanel );       ///< built-in
const HudRegistrarS g_impact( "impact", 40, &impactBall );  ///< built-in
const HudRegistrarS g_meter( "meter", 50, &swingMeter );    ///< built-in
const HudRegistrarS g_map( "minimap", 60, &minimap );       ///< built-in
const HudRegistrarS g_banner( "banner", 80, &banner );      ///< built-in
const HudRegistrarS g_hints( "hints", 90, &hints );         ///< built-in

}   // namespace

HudRegistrarS::HudRegistrarS( const char *id, int order, HudDrawFn fn )
{
    std::vector<ElementS> &e = elements();
    e.push_back( { id, order, fn } );
    std::stable_sort( e.begin(), e.end(), []( const ElementS &a, const ElementS &b ) { return a.m_order < b.m_order; } );
}

void drawHud( const HudContextS &h )
{
    for ( const ElementS &e : elements() ) e.m_fn( h );
}

void drawScorecard( const Ui &ui, const RoundS &round, const std::string &title )
{
    const float        W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const CourseSpecS &c = course( round.m_course );
    const int          n = static_cast<int>( round.m_holes.size() );
    const float        cw = S( 92 ), x0 = W * 0.5f - ( n + 2 ) * cw * 0.5f, y0 = H * 0.30f;
    ui.panel( { x0 - S( 30 ), y0 - S( 110 ), ( n + 2 ) * cw + S( 60 ), S( 340 ) }, Paper );
    ui.text( title, W * 0.5f, y0 - S( 96 ), S( 40 ), Ink, AlignE::CENTER, false );
    ui.text( courseName( c ), W * 0.5f, y0 - S( 50 ), S( 22 ), Soft, AlignE::CENTER, false );
    const char *rows[3] = { L( "Loch", "Hole" ), "Par", L( "Schläge", "Strokes" ) };
    for ( int r = 0; r < 3; ++r ) ui.text( rows[r], x0, y0 + r * S( 52 ), S( 24 ), Soft, AlignE::LEFT, false );
    int par = 0, total = 0;
    for ( int i = 0; i < n; ++i )
    {
        const float      x = x0 + ( i + 1 ) * cw + cw * 0.5f;
        const HoleSpecS &h = c.m_holes[round.m_holes[i]];
        ui.text( TextFormat( "%d", round.m_holes[i] + 1 ), x, y0, S( 24 ), Ink, AlignE::CENTER, false );
        ui.text( TextFormat( "%d", h.m_par ), x, y0 + S( 52 ), S( 24 ), Ink, AlignE::CENTER, false );
        if ( i < static_cast<int>( round.m_strokes.size() ) )
        {
            const int s = round.m_strokes[i];
            const Color col = s < h.m_par ? Leaf : s == h.m_par ? Ink : Color{ 170, 120, 90, 255 };
            if ( s < h.m_par ) DrawCircleLinesV( { x, y0 + S( 104 + 14 ) }, S( 18 ), Leaf );
            ui.text( TextFormat( "%d", s ), x, y0 + S( 104 ), S( 28 ), col, AlignE::CENTER, false );
            total += s;
            par += h.m_par;
        }
    }
    const float xt = x0 + ( n + 1 ) * cw + cw * 0.5f;
    ui.text( L( "Gesamt", "Total" ), xt, y0, S( 22 ), Soft, AlignE::CENTER, false );
    ui.text( TextFormat( "%d", par ), xt, y0 + S( 52 ), S( 24 ), Ink, AlignE::CENTER, false );
    ui.text( TextFormat( "%d", total ), xt, y0 + S( 104 ), S( 28 ), Ink, AlignE::CENTER, false );
    const int   d = total - par;
    const char *line = d < 0 ? L( "Unter Par – wunderbar gespielt!", "Under par – lovely golf!" )
                       : d == 0 ? L( "Genau Par – sehr schön!", "Level par – very nice!" )
                                : L( "Schöne Runde – bis zum nächsten Mal!", "A nice round – see you next time!" );
    ui.text( line, W * 0.5f, y0 + S( 170 ), S( 26 ), Leaf, AlignE::CENTER, false );
}

Texture2D makeMinimap( const Terrain &t )
{
    const int step = 4;   // every 2 m
    const int w = t.nx() / step, h = t.nz() / step;
    Image     img = GenImageColor( w, h, BLANK );
    for ( int j = 0; j < h; ++j )
        for ( int i = 0; i < w; ++i )
        {
            const SurfaceE s = t.surfaceSample( i * step, j * step );
            Color          c = surfaceProps( s ).m_color;
            if ( s == SurfaceE::WATER ) c = { 96, 160, 200, 255 };
            if ( s == SurfaceE::OB ) c = { 60, 96, 46, 255 };
            // The hole runs upwards; +x (the left) is on the left.
            ImageDrawPixel( &img, w - 1 - i, h - 1 - j, c );
        }
    const Vector2 lo = t.gridMin();
    for ( const TreeS &tr : t.trees() )
    {
        const int i = static_cast<int>( ( tr.m_pos.x - lo.x ) / ( t.cell() * step ) );
        const int j = static_cast<int>( ( tr.m_pos.z - lo.y ) / ( t.cell() * step ) );
        ImageDrawCircle( &img, w - 1 - i, h - 1 - j, std::max( 1, static_cast<int>( tr.m_crown / ( t.cell() * step ) * 0.7f ) ),
                         { 44, 78, 40, 255 } );
    }
    Texture2D tex = LoadTextureFromImage( img );
    SetTextureFilter( tex, TEXTURE_FILTER_BILINEAR );
    UnloadImage( img );
    return tex;
}

}   // namespace evergreen
