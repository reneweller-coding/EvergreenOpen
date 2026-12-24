/**
 * @file MenuDaily.cpp
 * @brief The page "Tagesrunde" / "Daily round" (Daily.h): a day's hole with its picture, wind, weather and tee time,
 *        its best, the last try; the week's seven days as fields that add up to the weekly cup (WeekCup.h), the weeks
 *        before, the streak. An earlier day of the week can be picked and caught up.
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
#include "WeekCup.h"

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

/** @brief The day the page shows. */
struct PickedS
{
    int m_day = 0;   ///< the day picked (0: today)
    int m_on = 0;    ///< the day it was picked on: the next day begins with its own hole again
};

PickedS g_picked;   ///< the page's day

/** @return the day the page shows: today, or an earlier one of this week */
int shownDay()
{
    const int today = todayDate();
    return g_picked.m_on == today ? cupPlayDay( g_picked.m_day, today ) : today;
}

/** @brief Shows another day (one that cannot be played: today). */
void showDay( int day )
{
    g_picked = { day, todayDate() };
}

/** @return the day's date as "23.12." / "23 Dec" with its weekday before it */
std::string shortDay( int date )
{
    static const char *en[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    const std::string  name = cupDayName( ( daysOfDate( date ) + 3 ) % 7 );
    return name + ( language() == LangE::DE
                        ? TextFormat( " %d.%d.", date % 100, date / 100 % 100 )
                        : TextFormat( " %d %s", date % 100, en[std::clamp( date / 100 % 100, 1, 12 ) - 1] ) );
}

/** @return a day's field in the week's panel */
Rectangle dayField( Rectangle panel, int k )
{
    const float w = ( panel.width - S( 32 ) ) / 7.0f;
    return { panel.x + S( 16 ) + w * k + S( 2 ), panel.y + S( 80 ), w - S( 4 ), S( 86 ) };
}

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
    const DailyS d = dailyOf( shownDay() );
    dailyReady( d.m_date );
    dailyPicture( d, true );
}

std::vector<Menu::RowS> Menu::dailyRows( const MenuEnvS &env, MenuOutS &out )
{
    std::vector<RowS> r;
    SettingsS        &st = *env.m_settings;
    const int         day = shownDay(), today = todayDate();
    RowS              play;
    play.m_label = cupBest( st, day ) > 0 ? L( "Noch ein Versuch", "Another try" )
                   : day == today         ? L( "Loch spielen", "Play the hole" )
                                          : L( "Loch nachholen", "Catch up on this hole" );
    play.m_center = play.m_primary = true;
    play.m_hint = day == today
                      ? drillLine( DrillE::DAILY )
                      : L( "Zählt für den Wochenpokal. Die Serie zählt nur, was am Tag selbst gespielt wurde.",
                           "Counts for the weekly cup. The streak only counts what was played on the day itself." );
    play.m_act = [this, &out, day]( int d )
    {
        if ( d != 0 ) return;
        eventRequestDrill( DrillE::DAILY, 0, static_cast<unsigned>( day ) );
        cosySetReturn( std::find( m_stack.begin(), m_stack.end(), PageE::COSY ) != m_stack.end() );
        out.m_event = MenuEventE::START_ROUND;
    };
    r.push_back( play );
    RowS pick;
    pick.m_label = L( "Tag", "Day" );
    pick.m_value = day == today ? std::string( L( "heute, ", "today, " ) ) + shortDay( day ) : shortDay( day );
    pick.m_arrows = true;
    pick.m_hint = L( "Verpasste Tage lassen sich bis Sonntag nachholen, in Ruhe und so oft du magst.",
                     "Days you missed can be caught up until Sunday, at your ease and as often as you like." );
    pick.m_act = [day, today]( int d )
    {
        const int first = daysOfDate( cupMonday( today ) ), n = daysOfDate( today ) - first + 1;
        showDay( dateOfDays( first + cyc( daysOfDate( day ) - first, d, n ) ) );
    };
    r.push_back( pick );
    RowS ghost;
    ghost.m_label = L( "Geist", "Ghost" );
    ghost.m_value = st.m_ghost ? L( "an", "on" ) : L( "aus", "off" );
    ghost.m_arrows = true;
    ghost.m_hint = L( "Dein bester Versuch an diesem Loch fliegt als durchscheinender Ball mit.",
                      "Your best try at this hole flies along as a translucent ball." );
    ghost.m_act = [&st]( int ) { st.m_ghost = !st.m_ghost; };
    r.push_back( ghost );
    RowS friends;
    friends.m_label = L( "Geister von Freunden …", "Friends' ghosts …" );
    friends.m_hint = L( "Deinen Geist als Datei verschicken und gegen die Bälle deiner Freunde spielen.",
                        "Send your ghost as a file and play against your friends' balls." );
    friends.m_act = [this]( int d )
    {
        if ( d == 0 ) openGhosts();
    };
    r.push_back( friends );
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
    // On a phone three rows show and the rest is a pull away: the week needs the room, and Back has its circle.
    return touchFit( { x0, S( 40 ), listWidthBeside( 500, cw, PanelW ), S( ( m_touchUi ? 3 : 5 ) * 52 + 28 ) } );
}

Rectangle Menu::dailyWeekArea() const
{
    const Rectangle area = dailyListArea();
    const float     top = area.y + area.height + S( 14 );
    return { area.x, top, area.width, std::min( S( 372 ), Ui::viewH() - S( 84 ) - top ) };
}

bool Menu::dailyTap() const
{
    if ( !IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) return false;
    const Rectangle p = dailyWeekArea();
    const TextFit   fit( p, 440.0f, 262.0f );
    const int       today = todayDate(), first = daysOfDate( cupMonday( today ) );
    for ( int k = 0; k < 7; ++k )
        if ( CheckCollisionPointRec( Ui::mouse(), dayField( p, k ) ) && dateOfDays( first + k ) <= today &&
             dateOfDays( first + k ) != shownDay() )
        {
            showDay( dateOfDays( first + k ) );
            return true;
        }
    return false;
}

void Menu::drawDailyWeek( const MenuEnvS &env, Rectangle p ) const
{
    const Ui        &ui = *env.m_ui;
    const SettingsS &st = *env.m_settings;
    const int        today = todayDate(), shown = shownDay();
    const CupWeekS   week = cupWeek( st, today, today );
    ui.panel( p, Paper );
    const TextFit fit( p, 440.0f, 262.0f );
    const float   x = p.x + S( 24 ), right = p.x + p.width - S( 24 ), bottom = p.y + p.height - S( 14 );
    ui.text( L( "Wochenpokal", "Weekly cup" ), x, p.y + S( 14 ), S( 19 ), Soft, AlignE::LEFT, false );
    ui.text( cupWeekText( week ), right, p.y + S( 14 ), S( 19 ), Soft, AlignE::RIGHT, false );
    const std::string sum = week.m_played == 0
                                ? std::string( L( "Sieben Löcher bis Sonntag", "Seven holes until Sunday" ) )
                                : std::string( TextFormat( L( "%d von 7 gespielt · %s", "%d of 7 played · %s" ),
                                                           week.m_played, relText( week.m_toPar ).c_str() ) );
    ui.text( sum, x, p.y + S( 37 ), S( 29 ), week.m_played > 0 ? Leaf : Ink, AlignE::LEFT, false );
    if ( week.m_medal != MedalE::NONE ) drawCupIcon( { right - S( 16 ), p.y + S( 54 ) }, S( 36 ), week.m_medal );
    // The seven days: a full disc was played on its day, a ring was caught up, a plus waits, the pale ones are to come.
    for ( int k = 0; k < 7; ++k )
    {
        const CupDayS  &d = week.m_days[k];
        const Rectangle f = dayField( p, k );
        const bool      hot = d.m_open && CheckCollisionPointRec( Ui::mouse(), f ) && !env.m_touch;
        if ( d.m_date == shown )
            DrawRectangleRounded( f, 0.25f, 6, Pick );
        else if ( hot )
            DrawRectangleRounded( f, 0.25f, 6, { 238, 240, 220, 255 } );
        if ( d.m_date == today ) DrawRectangleRoundedLinesEx( f, 0.25f, 6, S( 2 ), Sun );
        const float   cx = f.x + f.width * 0.5f;
        const Vector2 c = { cx, f.y + S( 43 ) };
        const float   rad = S( 16 );
        ui.text( TextFormat( "%s %d", cupDayName( k ), d.m_date % 100 ), cx, f.y + S( 4 ), S( 18 ),
                 d.m_open || d.m_strokes > 0 ? Ink : Color{ 176, 166, 152, 255 }, AlignE::CENTER, false );
        if ( d.m_strokes > 0 )
        {
            if ( d.m_late )
                DrawRing( c, rad - S( 3 ), rad, 0.0f, 360.0f, 36, Leaf );
            else
                DrawCircleV( c, rad, Leaf );
            ui.text( TextFormat( "%d", d.m_strokes ), c.x, c.y - S( 11 ), S( 21 ), d.m_late ? Leaf : White,
                     AlignE::CENTER, false );
            ui.text( relText( d.m_strokes - d.m_par ), cx, f.y + S( 63 ), S( 18 ), d.m_strokes <= d.m_par ? Leaf : Soft,
                     AlignE::CENTER, false );
        }
        else
        {
            DrawCircleV( c, rad, d.m_open ? Color{ 234, 224, 204, 255 } : Color{ 243, 237, 224, 255 } );
            if ( d.m_open )
                for ( Vector2 h : { Vector2{ S( 6.5f ), S( 1.6f ) }, Vector2{ S( 1.6f ), S( 6.5f ) } } )
                    DrawRectangleRec( { c.x - h.x, c.y - h.y, h.x * 2.0f, h.y * 2.0f }, Soft );
            ui.text( TextFormat( "Par %d", d.m_par ), cx, f.y + S( 63 ), S( 18 ),
                     d.m_open ? Soft : Color{ 190, 181, 167, 255 }, AlignE::CENTER, false );
        }
    }
    // What the cups ask for.
    float y = p.y + S( 176 );
    {
        const struct
        {
            MedalE      m_medal;
            std::string m_text;
        } goals[3] = { { MedalE::BRONZE, L( "alle sieben", "all seven" ) },
                       { MedalE::SILVER, L( "Par", "par" ) },
                       { MedalE::GOLDEN, TextFormat( L( "%d unter Par", "%d under par" ), -CupGoldToPar ) } };
        float gx = x;
        for ( const auto &g : goals )
        {
            drawCupIcon( { gx + S( 11 ), y + S( 11 ) }, S( 22 ), g.m_medal );
            ui.text( g.m_text, gx + S( 28 ), y + S( 1 ), S( 18 ), Soft, AlignE::LEFT, false );
            gx += S( 28 + 22 ) + ui.width( g.m_text, S( 18 ) );
        }
        y += S( 34 );
    }
    // The weeks before, as many as there is room for, and the streak.
    const float foot = bottom - S( 22 );
    const int   room = std::clamp( static_cast<int>( ( foot - S( 4 ) - y ) / S( 27 ) ), 0, 4 );
    for ( const CupWeekS &w : cupPast( st, today, room ) )
    {
        ui.text( cupWeekText( w ), x, y, S( 19 ), Ink, AlignE::LEFT, false );
        ui.text( TextFormat( L( "%d von 7", "%d of 7" ), w.m_played ), x + S( 168 ), y, S( 19 ), Soft, AlignE::LEFT,
                 false );
        ui.text( relText( w.m_toPar ), x + S( 280 ), y, S( 19 ), w.m_toPar <= 0 ? Leaf : Soft, AlignE::LEFT, false );
        if ( w.m_medal != MedalE::NONE )
        {
            drawCupIcon( { x + S( 340 ), y + S( 11 ) }, S( 22 ), w.m_medal );
            ui.text( medalName( w.m_medal ), x + S( 358 ), y, S( 19 ), Ink, AlignE::LEFT, false );
        }
        y += S( 27 );
    }
    const DailyStreakS streak = dailyStreak( st, today );
    const std::string  run =
        streak.m_current > 0
            ? std::string( TextFormat( streak.m_current == 1 ? L( "Serie: %d Tag · längste %d · gespielte Tage %d",
                                                                  "Streak: %d day · longest %d · days played %d" )
                                                             : L( "Serie: %d Tage · längste %d · gespielte Tage %d",
                                                                  "Streak: %d days · longest %d · days played %d" ),
                                       streak.m_current, streak.m_longest, streak.m_days ) )
            : std::string( TextFormat(
                  L( "Serie: heute ist ein guter Anfang · längste %d", "Streak: today is a good start · longest %d" ),
                  streak.m_longest ) );
    ui.text( run, x, foot, S( 18 ), Soft, AlignE::LEFT, false );
}

void Menu::drawDailyPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui   &ui = *env.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    float       cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const Rectangle area = dailyListArea();
    const int       pgi = static_cast<int>( PageE::DAILY );
    const RowS     *sel = !rs.empty() && m_sel[pgi] < static_cast<int>( rs.size() ) ? &rs[m_sel[pgi]] : nullptr;
    veil( 0.15f );
    listDraw( env, rs, area, rowHeight() );
    drawDailyWeek( env, dailyWeekArea() );

    // The day's hole.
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
    const int        today = todayDate(), day = shownDay();
    const TextFit    fit( side, PanelW, 470.0f );
    const float      x = side.x + S( 30 );
    float            y = side.y + S( 20 );
    ui.text( dateText( day ), x, y, S( 21 ), Soft, AlignE::LEFT, false );
    y += S( 28 );
    if ( !dailyReady( day ) )
    {
        ui.text( L( "Wird gerade abgesteckt …", "Being set up …" ), x, y, S( 38 ), Ink, AlignE::LEFT, false );
        return;
    }
    const DailyS    d = dailyOf( day );
    const HoleSpecS hole = dailyHole( d );
    ui.text( TextFormat( L( "%s, Loch %d", "%s, hole %d" ), courseName( course( d.m_course ) ), d.m_hole + 1 ), x, y,
             S( 38 ), Ink, AlignE::LEFT, false );
    y += S( 48 );
    ui.text( TextFormat( "%s · Par %d · %s m", holeName( hole ), hole.m_par, number( holeLength( hole ), 0 ).c_str() ),
             x, y, S( 22 ), Soft, AlignE::LEFT, false );
    y += S( 44 );
    const Texture2D *pic = dailyPicture( d );
    const float      fw = std::min( S( 210 ), side.width * 0.38f );   // the picture; a phone's panel is narrow
    const float      room = side.width - S( 30 + 26 + 14 ) - fw;      // the facts beside it
    {
        // The hole's picture keeps its shape inside its frame, at the panel's right.
        const float     fh = side.y + side.height - S( 26 ) - y;
        const Rectangle fr = { side.x + side.width - fw - S( 26 ), y, fw, fh };
        DrawRectangleRounded( fr, 0.08f, 6, { 60, 96, 46, 255 } );
        if ( pic && pic->id > 0 )
        {
            const float     k = std::min( ( fw - S( 12 ) ) / pic->width, ( fh - S( 12 ) ) / pic->height ),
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
        ui.text( value, x, y + S( 19 ), S( 25 ) * std::min( 1.0f, room / std::max( 1.0f, ui.width( value, S( 25 ) ) ) ),
                 Ink, AlignE::LEFT, false );
        y += S( 57 );
    };
    fact( L( "Wind", "Wind" ), TextFormat( "%s m/s", number( d.m_wind.m_speed, 1 ).c_str() ) );
    fact( L( "Wetter", "Weather" ), weatherShownName( static_cast<int>( d.m_weather ), d.m_season ) );
    fact( L( "Tageszeit", "Tee time" ),
          std::string( moodText( d.m_mood ) ) + " · " + seasonName( static_cast<int>( d.m_season ) ) );
    y += S( 8 );
    const int best = cupBest( st, day );
    ui.text( day == today ? L( "Bestwert heute", "Today's best" ) : L( "Dein Bestwert", "Your best" ), x, y, S( 18 ),
             Soft, AlignE::LEFT, false );
    const std::string score =
        best > 0 ? TextFormat( L( "%d Schläge (%s)", "%d strokes (%s)" ), best, relText( best - hole.m_par ).c_str() )
                 : L( "noch offen", "still open" );
    ui.text( score, x, y + S( 20 ), S( 34 ) * std::min( 1.0f, room / std::max( 1.0f, ui.width( score, S( 34 ) ) ) ),
             best > 0 ? Leaf : Ink, AlignE::LEFT, false );
    y += S( 72 );
    const EventResultS &res = eventResult();
    if ( res.m_valid && res.m_kind == EventKindE::TRAINING && res.m_drill.m_drill == DrillE::DAILY &&
         res.m_drill.m_daily.m_date == day && res.m_drill.m_score > 0 )
    {
        ui.text( TextFormat( L( "Gerade eben: %d Schläge", "Just now: %d strokes" ), res.m_drill.m_score ), x, y,
                 S( 21 ), Ink, AlignE::LEFT, false );
        y += S( 28 );
        if ( res.m_record )
            ui.text( L( "Dein neuer Bestwert!", "Your new best!" ), x, y, S( 21 ), Leaf, AlignE::LEFT, false );
    }
}

}   // namespace evergreen
