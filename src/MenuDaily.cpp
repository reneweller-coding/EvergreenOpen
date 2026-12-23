/**
 * @file MenuDaily.cpp
 * @brief The page "Tagesrunde" / "Daily round" (Daily.h): today's hole with its picture, wind, weather and tee time,
 *        the best of the day, the last try, and the streak with the last two weeks as a row of leaves.
 * @author Rene Weller
 */
#include "Cosy.h"
#include "Daily.h"
#include "Events.h"
#include "GameHud.h"
#include "Lang.h"
#include "Menu.h"
#include "MenuUtil.h"
#include "Terrain.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <future>

namespace evergreen
{

using namespace menu;

namespace
{

/** @brief The day's hole from above; the page is the only one that shows it. */
struct PictureS
{
    std::future<Image> m_job;         ///< builds the hole and paints it, on a thread of its own
    int                m_asked = 0;   ///< the day it is at
    Texture2D          m_picture{};   ///< the finished one
    int                m_date = 0;    ///< its day
};

PictureS g_picture;   ///< the picture

/**
 * @brief The picture of a day's hole, made in the background.
 * @param[in] d     the day
 * @param[in] wait  wait for it (screenshots)
 * @return the picture, or nullptr while it is being made
 */
const Texture2D *dailyPicture( const DailyS &d, bool wait = false )
{
    PictureS &p = g_picture;
    if ( p.m_date == d.m_date ) return &p.m_picture;
    if ( !p.m_job.valid() )
    {
        p.m_asked = d.m_date;
        p.m_job = std::async( std::launch::async,
                              [d]()
                              {
                                  Terrain t;
                                  t.build( dailyHole( d ) );
                                  return minimapImage( t );
                              } );
    }
    if ( !wait && p.m_job.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready ) return nullptr;
    const Image img = p.m_job.get();
    if ( p.m_picture.id > 0 ) UnloadTexture( p.m_picture );
    p.m_picture = LoadTextureFromImage( img );
    SetTextureFilter( p.m_picture, TEXTURE_FILTER_BILINEAR );
    UnloadImage( img );
    p.m_date = p.m_asked;
    return p.m_date == d.m_date ? &p.m_picture : nullptr;
}

constexpr float PanelW = 480.0f;   ///< the width the hole's panel is laid out for (design units)

/** @return a tee time's name */
const char *moodText( MoodE m )
{
    switch ( m )
    {
    case MoodE::MORNING: return L( "Morgen", "Morning" );
    case MoodE::MIDDAY: return L( "Mittag", "Midday" );
    case MoodE::EVENING: return L( "Abend", "Evening" );
    default: return L( "Nachmittag", "Afternoon" );
    }
}

/** @brief An arrow round a point, along a direction on the screen. */
void windArrow( Vector2 c, Vector2 dir, float r, Color col )
{
    const Vector2 n = { -dir.y, dir.x };
    const Vector2 tip = { c.x + dir.x * r, c.y + dir.y * r }, neck = { c.x + dir.x * r * 0.1f, c.y + dir.y * r * 0.1f };
    DrawLineEx( { c.x - dir.x * r, c.y - dir.y * r }, neck, r * 0.34f, col );
    DrawTriangle( tip, { neck.x - n.x * r * 0.62f, neck.y - n.y * r * 0.62f },
                  { neck.x + n.x * r * 0.62f, neck.y + n.y * r * 0.62f }, col );
}

}   // namespace

void dailyPageFinish()
{
    const DailyS d = dailyOf( todayDate() );
    dailyReady( d.m_date );
    dailyPicture( d, true );
}

std::vector<Menu::RowS> Menu::dailyRows( const MenuEnvS &env, MenuOutS &out )
{
    std::vector<RowS> r;
    SettingsS        &st = *env.m_settings;
    RowS              play;
    play.m_label = dailyBest( st, todayDate() ) > 0 ? L( "Noch ein Versuch", "Another try" )
                                                    : L( "Loch spielen", "Play the hole" );
    play.m_center = play.m_primary = true;
    play.m_hint = drillLine( DrillE::DAILY );
    play.m_act = [this, &out]( int d )
    {
        if ( d != 0 ) return;
        eventRequestDrill( DrillE::DAILY, 0, 1 );
        cosySetReturn( std::find( m_stack.begin(), m_stack.end(), PageE::COSY ) != m_stack.end() );
        out.m_event = MenuEventE::START_ROUND;
    };
    r.push_back( play );
    RowS ghost;
    ghost.m_label = L( "Geist", "Ghost" );
    ghost.m_value = st.m_ghost ? L( "an", "on" ) : L( "aus", "off" );
    ghost.m_arrows = true;
    ghost.m_hint = L( "Dein bester Versuch von heute fliegt als durchscheinender Ball mit.",
                      "Your best try of today flies along as a translucent ball." );
    ghost.m_act = [&st]( int ) { st.m_ghost = !st.m_ghost; };
    r.push_back( ghost );
    RowS back;
    back.m_label = L( "Zurück", "Back" );
    back.m_center = true;
    back.m_act = [this]( int ) { pop(); };
    r.push_back( back );
    return r;
}

Rectangle Menu::dailyListArea() const
{
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( Ui::viewW(), x0, cw );
    return touchFit( { x0, S( 40 ), listWidthBeside( 500, cw, PanelW ), S( 3 * 52 + 28 ) } );
}

void Menu::drawDailyPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui        &ui = *env.m_ui;
    const SettingsS &st = *env.m_settings;
    const float      W = Ui::viewW(), H = Ui::viewH();
    float            cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const Rectangle area = dailyListArea();
    const int       pgi = static_cast<int>( PageE::DAILY ), today = todayDate();
    const RowS     *sel = !rs.empty() && m_sel[pgi] < static_cast<int>( rs.size() ) ? &rs[m_sel[pgi]] : nullptr;
    veil( 0.15f );
    listDraw( env, rs, area, rowHeight() );

    // The streak: how many days in a row, the last two weeks as leaves with the day's strokes on them.
    {
        const DailyStreakS streak = dailyStreak( st, today );
        const float        top = area.y + area.height + S( 18 );
        const Rectangle    p = { area.x, top, area.width, std::min( S( 240 ), H - S( 90 ) - top ) };
        ui.panel( p, Paper );
        const TextFit fit( p, 440.0f, 220.0f );
        const float   x = p.x + S( 26 );
        float       y = p.y + S( 18 );
        ui.text( L( "Deine Serie", "Your streak" ), x, y, S( 19 ), Soft, AlignE::LEFT, false );
        y += S( 24 );
        const std::string run =
            streak.m_current == 1 ? L( "1 Tag", "1 day" )
            : streak.m_current > 1
                ? std::string( TextFormat( L( "%d Tage in Folge", "%d days in a row" ), streak.m_current ) )
                : std::string( L( "Heute ist ein guter Anfang", "Today is a good start" ) );
        ui.text( run, x, y, S( 34 ), streak.m_current > 0 ? Leaf : Ink, AlignE::LEFT, false );
        y += S( 52 );
        const float cell = ( p.width - S( 44 ) ) / 7.0f, r = S( 15 );
        for ( int k = 0; k < 14; ++k )
        {
            const int     day = daysOfDate( today ) - 13 + k, date = dateOfDays( day ), strokes = dailyBest( st, date );
            const Vector2 c = { p.x + S( 22 ) + cell * ( k % 7 + 0.5f ), y + r + ( k / 7 ) * S( 46 ) };
            const Vector2 leaf = { c.x + S( 12 ), c.y };
            ui.text( TextFormat( "%d.", date % 100 ), c.x - S( 8 ), c.y - S( 9 ), S( 17 ), k == 13 ? Ink : Soft,
                     AlignE::RIGHT, false );
            DrawCircleV( leaf, r, strokes > 0 ? Leaf : Color{ 232, 224, 208, 255 } );
            if ( k == 13 ) DrawRing( leaf, r + S( 2 ), r + S( 4.5f ), 0.0f, 360.0f, 32, Sun );
            if ( strokes > 0 )
                ui.text( TextFormat( "%d", strokes ), leaf.x, leaf.y - S( 10 ), S( 19 ), White, AlignE::CENTER, false );
        }
        y += S( 2 * 46 + 4 );
        if ( y + S( 22 ) < p.y + p.height )
            ui.text( TextFormat( L( "Längste Serie: %d · gespielte Tage: %d", "Longest streak: %d · days played: %d" ),
                                 streak.m_longest, streak.m_days ),
                     x, y, S( 19 ), Soft, AlignE::LEFT, false );
    }

    // Today's hole.
    const float     left = area.width + S( 20 );
    const Rectangle side = { x0 + left, area.y, cw - left, std::min( S( 620 ), H - S( 90 ) - area.y ) };
    ui.panel( side, Paper );
    drawDailyHole( env, side );
    if ( sel && !sel->m_hint.empty() )
        ui.text( sel->m_hint, W * 0.5f, H - S( 70 ), S( 21 ), { 255, 252, 240, 245 }, AlignE::CENTER );
}

void Menu::drawDailyHole( const MenuEnvS &env, Rectangle side ) const
{
    const Ui        &ui = *env.m_ui;
    const SettingsS &st = *env.m_settings;
    const int        today = todayDate();
    const TextFit    fit( side, PanelW, 470.0f );
    const float x = side.x + S( 30 );
    float       y = side.y + S( 20 );
    ui.text( dateText( today ), x, y, S( 21 ), Soft, AlignE::LEFT, false );
    y += S( 28 );
    if ( !dailyReady( today ) )
    {
        ui.text( L( "Wird gerade abgesteckt …", "Being set up …" ), x, y, S( 38 ), Ink, AlignE::LEFT, false );
        return;
    }
    const DailyS    d = dailyOf( today );
    const HoleSpecS hole = dailyHole( d );
    ui.text( TextFormat( L( "%s, Loch %d", "%s, hole %d" ), courseName( course( d.m_course ) ), d.m_hole + 1 ), x, y,
             S( 38 ), Ink, AlignE::LEFT, false );
    y += S( 48 );
    ui.text( TextFormat( "%s · Par %d · %s m", holeName( hole ), hole.m_par, number( holeLength( hole ), 0 ).c_str() ),
             x, y, S( 22 ), Soft, AlignE::LEFT, false );
    y += S( 44 );
    const Texture2D *pic = dailyPicture( d );
    {
        // The hole's picture keeps its shape inside its frame, at the panel's right.
        const float     fw = S( 210 ), fh = side.y + side.height - S( 26 ) - y;
        const Rectangle fr = { side.x + side.width - fw - S( 26 ), y, fw, fh };
        DrawRectangleRounded( fr, 0.08f, 6, { 60, 96, 46, 255 } );
        if ( pic && pic->id > 0 )
        {
            const float k = std::min( ( fw - S( 12 ) ) / pic->width, ( fh - S( 12 ) ) / pic->height ),
                        w = pic->width * k, h = pic->height * k;
            const Rectangle to = { fr.x + ( fw - w ) * 0.5f, fr.y + ( fh - h ) * 0.5f, w, h };
            DrawTexturePro( *pic, { 0, 0, static_cast<float>( pic->width ), static_cast<float>( pic->height ) }, to,
                            { 0, 0 }, 0.0f, WHITE );
        }
        // The wind over it, as it blows on the picture (the hole runs upwards, +x is the left).
        const float a = d.m_wind.m_direction * DEG2RAD;
        DrawCircleV( { fr.x + S( 32 ), fr.y + S( 32 ) }, S( 24 ), { 252, 247, 236, 225 } );
        windArrow( { fr.x + S( 32 ), fr.y + S( 32 ) }, { -std::sin( a ), -std::cos( a ) }, S( 16 ),
                   { 70, 120, 170, 255 } );
    }
    auto fact = [&]( const char *label, const std::string &value )
    {
        ui.text( label, x, y, S( 18 ), Soft, AlignE::LEFT, false );
        ui.text( value, x, y + S( 19 ), S( 25 ), Ink, AlignE::LEFT, false );
        y += S( 57 );
    };
    fact( L( "Wind", "Wind" ), TextFormat( "%s m/s", number( d.m_wind.m_speed, 1 ).c_str() ) );
    fact( L( "Wetter", "Weather" ), weatherShownName( static_cast<int>( d.m_weather ), d.m_season ) );
    fact( L( "Tageszeit", "Tee time" ),
          std::string( moodText( d.m_mood ) ) + " · " + seasonName( static_cast<int>( d.m_season ) ) );
    y += S( 8 );
    const int best = dailyBest( st, today );
    ui.text( L( "Bestwert heute", "Today's best" ), x, y, S( 18 ), Soft, AlignE::LEFT, false );
    ui.text( best > 0
                 ? TextFormat( L( "%d Schläge (%s)", "%d strokes (%s)" ), best, relText( best - hole.m_par ).c_str() )
                 : L( "noch offen", "still open" ),
             x, y + S( 20 ), S( 34 ), best > 0 ? Leaf : Ink, AlignE::LEFT, false );
    y += S( 72 );
    const EventResultS &res = eventResult();
    if ( res.m_valid && res.m_kind == EventKindE::TRAINING && res.m_drill.m_drill == DrillE::DAILY &&
         res.m_drill.m_daily.m_date == today && res.m_drill.m_score > 0 )
    {
        ui.text( TextFormat( L( "Gerade eben: %d Schläge", "Just now: %d strokes" ), res.m_drill.m_score ), x, y,
                 S( 21 ), Ink, AlignE::LEFT, false );
        y += S( 28 );
        if ( res.m_record )
            ui.text( L( "Dein neuer Tagesbestwert!", "Your new best of the day!" ), x, y, S( 21 ), Leaf, AlignE::LEFT,
                     false );
    }
}

}   // namespace evergreen
