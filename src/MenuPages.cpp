/**
 * @file MenuPages.cpp
 * @brief Drawing the menu's pages.
 * @author Rene Weller
 */
#include "Menu.h"

#include "Achievements.h"
#include "Album.h"
#include "Characters.h"
#include "Course.h"
#include "CritterAlbum.h"
#include "Favourite.h"
#include "Feasts.h"
#include "Lang.h"
#include "MathUtil.h"
#include "MenuUtil.h"
#include "Records.h"
#include "Scorecard.h"
#include "Stickers.h"
#include "TeamHud.h"
#include "TeamPlay.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

using namespace menu;

void Menu::listDraw( const MenuEnvS &env, const std::vector<RowS> &rs, Rectangle area, float rowH ) const
{
    const Ui &ui = *env.m_ui;
    ui.panel( area, Paper );
    const int pg = static_cast<int>( page() );
    const int n = static_cast<int>( rs.size() );
    const int visible = std::max( 1, static_cast<int>( ( area.height - S( 28 ) ) / rowH + 0.02f ) );
    const int scroll = std::clamp( m_scroll[pg], 0, std::max( 0, n - visible ) ), sel = m_sel[pg];
    for ( int i = scroll; i < std::min( n, scroll + visible ); ++i )
    {
        const RowS     &row = rs[i];
        const Rectangle rr = { area.x + S( 12 ), area.y + S( 14 ) + ( i - scroll ) * rowH, area.width - S( 24 ), rowH - S( 4 ) };
        const bool      selected = i == sel && row.m_selectable;
        const float     ty = rr.y + ( rr.height - S( 26 ) ) * 0.5f;
        if ( row.m_header )
        {
            ui.text( row.m_label, rr.x + S( 12 ), rr.y + rr.height - S( 26 ), S( 18 ), Soft, AlignE::LEFT, false );
            DrawLineEx( { rr.x + S( 12 ) + ui.width( row.m_label, S( 18 ) ) + S( 10 ), rr.y + rr.height - S( 16 ) },
                        { rr.x + rr.width - S( 12 ), rr.y + rr.height - S( 16 ) }, S( 1.5f ), { 226, 216, 198, 255 } );
            continue;
        }
        if ( row.m_primary )
            DrawRectangleRounded( rr, 0.4f, 8, selected ? Color{ 96, 168, 84, 255 } : Color{ 150, 200, 130, 255 } );
        else if ( selected )
            DrawRectangleRounded( rr, 0.4f, 8, Pick );
        const Color col = row.m_primary ? Color{ 255, 255, 255, 255 }
                          : selected    ? Ink
                          : row.m_selectable ? Soft
                          : row.m_act   ? Color{ 196, 184, 168, 255 }
                                        : Color{ 90, 80, 70, 255 };
        float       lx = rr.x + S( 18 );
        if ( row.m_chip.a > 0 )
        {
            DrawCircleV( { lx + S( 8 ), rr.y + rr.height * 0.5f }, S( 8 ), row.m_chip );
            DrawCircleLinesV( { lx + S( 8 ), rr.y + rr.height * 0.5f }, S( 8 ), { 120, 108, 96, 120 } );
            lx += S( 26 );
        }
        if ( row.m_center )
            ui.text( row.m_label, rr.x + rr.width * 0.5f, ty, S( 26 ), col, AlignE::CENTER, false );
        else
            ui.text( row.m_label, lx, ty, S( 24 ), col, AlignE::LEFT, false );
        if ( !row.m_value.empty() )
        {
            const float right = rr.x + rr.width - S( 18 );
            const Color vc = row.m_primary ? col : selected ? Color{ 70, 130, 60, 255 } : Soft;
            if ( row.m_arrows )
            {
                const float vw = ui.width( row.m_value, S( 24 ) );
                const float cy = rr.y + rr.height * 0.5f;
                const Color ac = selected ? Leaf : Color{ 190, 178, 160, 255 };
                DrawTriangle( { right - vw - S( 40 ), cy }, { right - vw - S( 28 ), cy + S( 9 ) }, { right - vw - S( 28 ), cy - S( 9 ) }, ac );
                DrawTriangle( { right + S( 2 ), cy - S( 9 ) }, { right + S( 2 ), cy + S( 9 ) }, { right + S( 14 ), cy }, ac );
                ui.text( row.m_value, right - S( 6 ) - vw, ty, S( 24 ), vc, AlignE::LEFT, false );
            }
            else
                ui.text( row.m_value, right, ty, S( 22 ), vc, AlignE::RIGHT, false );
        }
        if ( row.m_bar >= 0.0f ) bar( rr.x + rr.width * 0.45f, rr.y + rr.height - S( 6 ), rr.width * 0.55f - S( 40 ), S( 5 ), row.m_bar, Leaf );
    }
    if ( m_touchUi && n > visible )
    {
        // A slim scroll bar at the right edge: the finger drags the list, and sees how much more there is.
        const float track = area.height - S( 36 ), th = std::max( S( 36 ), track * visible / n );
        const float ty = area.y + S( 18 ) + ( track - th ) * ( n > visible ? static_cast<float>( scroll ) / ( n - visible ) : 0.0f );
        DrawRectangleRounded( { area.x + area.width - S( 9 ), area.y + S( 18 ), S( 4 ), track }, 0.5f, 4, { 226, 216, 198, 200 } );
        DrawRectangleRounded( { area.x + area.width - S( 9 ), ty, S( 4 ), th }, 0.5f, 4, { 150, 138, 124, 230 } );
    }
    const float cx = area.x + area.width * 0.5f;
    if ( scroll > 0 ) DrawTriangle( { cx, area.y + S( 5 ) }, { cx - S( 8 ), area.y + S( 13 ) }, { cx + S( 8 ), area.y + S( 13 ) }, Soft );
    if ( scroll + visible < n )
        DrawTriangle( { cx - S( 8 ), area.y + area.height - S( 13 ) }, { cx, area.y + area.height - S( 5 ) }, { cx + S( 8 ), area.y + area.height - S( 13 ) },
                      Soft );
}

void Menu::drawStub( const MenuEnvS &env, const char *title, const char *line ) const
{
    const Ui   &ui = *env.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    veil( 0.28f );
    ui.panel( { W * 0.5f - S( 330 ), H * 0.5f - S( 150 ), S( 660 ), S( 300 ) }, Paper );
    ui.text( title, W * 0.5f, H * 0.5f - S( 112 ), S( 44 ), Ink, AlignE::CENTER, false );
    const auto lines = wrap( ui, line, S( 24 ), S( 580 ) );
    for ( size_t i = 0; i < lines.size(); ++i ) ui.text( lines[i], W * 0.5f, H * 0.5f - S( 40 ) + i * S( 32 ), S( 24 ), Soft, AlignE::CENTER, false );
    DrawCircleV( { W * 0.5f - S( 24 ), H * 0.5f + S( 100 ) }, S( 8 ), Leaf );
    DrawCircleV( { W * 0.5f, H * 0.5f + S( 100 ) }, S( 8 ), Sun );
    DrawCircleV( { W * 0.5f + S( 24 ), H * 0.5f + S( 100 ) }, S( 8 ), { 222, 98, 86, 255 } );
    ui.text( L( "Zurück: Esc / B / Leertaste", "Back: Esc / B / Space" ), W * 0.5f, H - S( 40 ), S( 18 ), { 255, 255, 255, 210 }, AlignE::CENTER );
}

void Menu::drawSetupSide( const MenuEnvS &env, Rectangle r ) const
{
    const Ui          &ui = *env.m_ui;
    const SettingsS   &st = *env.m_settings;
    const CourseSpecS &c = course( st.m_course );
    ui.panel( r, Paper );
    float y = r.y + S( 20 );
    ui.text( courseName( c ), r.x + S( 28 ), y, S( 40 ), Ink, AlignE::LEFT, false );
    y += S( 56 );
    for ( const std::string &l : wrap( ui, L( c.m_blurbDe.c_str(), c.m_blurbEn.c_str() ), S( 21 ), r.width - S( 56 ) ) )
    {
        ui.text( l, r.x + S( 28 ), y, S( 21 ), Soft, AlignE::LEFT, false );
        y += S( 28 );
    }
    y += S( 16 );
    const RoundS round = gameMode( st.m_mode ).m_setup( st.m_course );
    int          par = 0;
    float        length = 0.0f;
    for ( int h : round.m_holes )
    {
        par += c.m_holes[h].m_par;
        length += holeLength( c.m_holes[h] );
    }
    const int best = bestOf( st, roundKey( c.m_id, roundLength( round ) ) );
    // The first hole from above, and the facts beside it.
    float mapW = S( 150 );
    if ( env.m_minimap && env.m_minimap->id > 0 )
    {
        const float mapH = std::min( S( 270 ), r.y + r.height - y - S( 50 ) );
        mapW = std::min( S( 220 ), mapH * env.m_minimap->width / std::max( 1, env.m_minimap->height ) );
        const Rectangle mr = { r.x + S( 34 ), y, mapW, mapH };
        DrawRectangleRounded( { mr.x - S( 5 ), mr.y - S( 5 ), mr.width + S( 10 ), mr.height + S( 10 ) }, 0.1f, 6, { 236, 228, 214, 255 } );
        DrawTexturePro( *env.m_minimap, { 0, 0, static_cast<float>( env.m_minimap->width ), static_cast<float>( env.m_minimap->height ) }, mr, { 0, 0 },
                        0.0f, WHITE );
        ui.text( L( "Loch 1", "Hole 1" ), mr.x + mr.width * 0.5f, mr.y + mr.height + S( 10 ), S( 18 ), Soft, AlignE::CENTER, false );
    }
    const float fx = r.x + S( 34 ) + mapW + S( 40 );
    auto        fact = [&]( const char *label, const std::string &value )
    {
        ui.text( label, fx, y, S( 18 ), Soft, AlignE::LEFT, false );
        ui.text( value, fx, y + S( 20 ), S( 28 ), Ink, AlignE::LEFT, false );
        y += S( 62 );
    };
    fact( L( "Löcher", "Holes" ), TextFormat( "%d", static_cast<int>( round.m_holes.size() ) ) );
    fact( "Par", TextFormat( "%d", par ) );
    fact( L( "Länge", "Length" ), TextFormat( "%s m", number( length, 0 ).c_str() ) );
    if ( teamWished( st ) ) fact( L( "Teamrekord", "Team record" ), teamBestText( st, round, par ) );   // (MenuTeam.cpp)
    else fact( L( "Beste Runde", "Best round" ), best > 0 ? std::string( TextFormat( "%d (%s)", best, relText( best - par ).c_str() ) ) : std::string( "–" ) );
}

void Menu::drawCharacterSide( const MenuEnvS &env, Rectangle r, int index ) const
{
    const Ui         &ui = *env.m_ui;
    const CharacterS &g = character( index );
    ui.panel( r, Paper );
    float y = r.y + S( 22 );
    DrawCircleV( { r.x + S( 40 ), y + S( 24 ) }, S( 14 ), g.m_shirt );
    ui.text( g.m_name, r.x + S( 66 ), y, S( 42 ), Ink, AlignE::LEFT, false );
    y += S( 66 );
    for ( const std::string &l : wrap( ui, L( g.m_blurbDe.c_str(), g.m_blurbEn.c_str() ), S( 21 ), r.width - S( 52 ) ) )
    {
        ui.text( l, r.x + S( 26 ), y, S( 21 ), Soft, AlignE::LEFT, false );
        y += S( 28 );
    }
    y += S( 18 );
    const struct
    {
        const char *m_de, *m_en;
        float       m_v;
        Color       m_c;
    } stats[4] = { { "Weite", "Power", g.m_power, { 232, 150, 80, 255 } },
                   { "Präzision", "Accuracy", g.m_accuracy, { 96, 168, 84, 255 } },
                   { "Spin", "Spin", g.m_spin, { 120, 150, 220, 255 } },
                   { "Putten", "Putting", g.m_putting, { 200, 120, 180, 255 } } };
    for ( const auto &s : stats )
    {
        ui.text( L( s.m_de, s.m_en ), r.x + S( 26 ), y, S( 22 ), Ink, AlignE::LEFT, false );
        bar( r.x + S( 150 ), y + S( 6 ), r.width - S( 180 ), S( 16 ), s.m_v, s.m_c );
        y += S( 44 );
    }
    // The favourite shot (Favourite.h): its name and one sentence.
    if ( g.m_favourite != FavouriteE::NONE )
    {
        for ( int k = 0; k < 5; ++k )   // a star: five kites round its middle
        {
            const Vector2 c = { r.x + S( 34 ), y + S( 13 ) };
            auto          at = [&]( float turn, float far ) { const float a = 2.0f * Pi * turn / 5.0f; return Vector2{ c.x + std::sin( a ) * S( far ), c.y - std::cos( a ) * S( far ) }; };
            const float   t = static_cast<float>( k );
            DrawTriangle( c, at( t, 10.5f ), at( t - 0.5f, 4.8f ), Sun );
            DrawTriangle( c, at( t + 0.5f, 4.8f ), at( t, 10.5f ), Sun );
        }
        ui.text( favouriteName( g.m_favourite ), r.x + S( 50 ), y, S( 22 ), Ink, AlignE::LEFT, false );
        y += S( 29 );
        for ( const std::string &l : wrap( ui, favouriteLine( g.m_favourite ), S( 18 ), r.width - S( 76 ) ) )
        {
            ui.text( l, r.x + S( 50 ), y, S( 18 ), Soft, AlignE::LEFT, false );
            y += S( 23 );
        }
        y += S( 9 );
    }
    // An album reward's outfit is marked (the reward from a course's animals, CritterAlbum.h).
    const int reward = outfitReward( index, characterOutfit( index ) );
    if ( reward >= 0 )
    {
        DrawCircleV( { r.x + S( 34 ), y + S( 12 ) }, S( 8 ), Sun );
        ui.text( L( "Album-Belohnung", "Album reward" ), r.x + S( 50 ), y, S( 22 ), { 180, 130, 40, 255 }, AlignE::LEFT, false );
        y += S( 30 );
        ui.text( albumRewardEarned( reward ) ? ( stickerRewardPage( reward ).empty() ? L( "verdient – alle Tiere gefunden", "earned – every animal found" )
                                                                                    : L( "verdient – Stickerseite voll", "earned – sticker page full" ) )
                                              : L( "mit „Alles freigeschaltet“ schon tragbar", "wearable now (everything unlocked)" ),
                 r.x + S( 50 ), y, S( 18 ), Soft, AlignE::LEFT, false );
    }
}

void Menu::drawRecords( const MenuEnvS &env, Rectangle r ) const
{
    const Ui          &ui = *env.m_ui;
    const SettingsS   &st = *env.m_settings;
    const CourseSpecS &c = course( st.m_course );
    ui.panel( r, Paper );
    // The page is laid out for 560 units of height: with large text on a low panel only as large as still fits.
    const float textScale = Ui::textScale();
    Ui::setTextScale( textScale * std::min( 1.0f, std::max( r.height / S( 560 ), 1.0f / textScale ) ) );
    const float half = r.width * 0.5f;
    float       x = r.x + S( 30 ), y = r.y + S( 20 );
    DrawTriangle( { x, y + S( 20 ) }, { x + S( 12 ), y + S( 8 ) }, { x + S( 12 ), y + S( 32 ) }, Leaf );
    ui.text( courseName( c ), x + S( 24 ), y, S( 34 ), Ink, AlignE::LEFT, false );
    ui.text( env.m_touch ? L( "Hier tippen wechselt den Platz", "Tap here to change the course" ) : L( "Hoch/Runter wechselt den Platz", "Up/Down changes the course" ), x + S( 24 ),
             y + S( 41 ), S( 18 ), Soft, AlignE::LEFT, false );
    y += S( 76 );
    const char *lens[4] = { "3", "9", "9b", "18" };
    const char *lensName[4] = { L( "3 Loch", "3 holes" ), L( "Vordere 9", "Front 9" ), L( "Hintere 9", "Back 9" ), L( "18 Loch", "18 holes" ) };
    ui.text( L( "Beste Runden", "Best rounds" ), x, y, S( 20 ), Soft, AlignE::LEFT, false );
    y += S( 30 );
    for ( int i = 0; i < 4; ++i )
    {
        const int b = bestOf( st, roundKey( c.m_id, lens[i] ) );
        ui.text( lensName[i], x, y, S( 24 ), Ink, AlignE::LEFT, false );
        ui.text( b > 0 ? TextFormat( "%d", b ) : "–", x + half - S( 80 ), y, S( 24 ), b > 0 ? Leaf : Soft, AlignE::RIGHT, false );
        y += S( 34 );
    }
    y += S( 14 );
    const int ace = bestOf( st, "ace:" + c.m_id ), drive = bestOf( st, "drive:" + c.m_id ), putt = bestOf( st, "putt:" + c.m_id );
    const struct
    {
        const char *m_de, *m_en;
        std::string m_v;
    } recs[3] = { { "Asse", "Holes in one", ace > 0 ? TextFormat( "%d", ace ) : "–" },
                  { "Weitester Abschlag", "Longest drive", drive > 0 ? TextFormat( "%s m", number( drive / 10.0f, 0 ).c_str() ) : "–" },
                  { "Längster Putt", "Longest putt", putt > 0 ? TextFormat( "%s m", number( putt / 10.0f, 1 ).c_str() ) : "–" } };
    for ( const auto &rc : recs )
    {
        ui.text( L( rc.m_de, rc.m_en ), x, y, S( 24 ), Ink, AlignE::LEFT, false );
        ui.text( rc.m_v, x + half - S( 80 ), y, S( 24 ), rc.m_v == "–" ? Soft : Leaf, AlignE::RIGHT, false );
        y += S( 34 );
    }
    y += S( 14 );
    ui.text( L( "Bestleistung je Loch", "Best on each hole" ), x, y, S( 20 ), Soft, AlignE::LEFT, false );
    y += S( 28 );
    const int   holes = static_cast<int>( c.m_holes.size() );
    const float cell = std::min( S( 44 ), ( half - S( 60 ) ) / 9.0f );
    for ( int i = 0; i < holes; ++i )
    {
        const int   col = i % 9, rowi = i / 9;
        const float cx = x + col * cell, cy = y + rowi * S( 56 );
        const int   b = bestOf( st, "hole:" + c.m_id + ":" + std::to_string( i + 1 ) );
        ui.text( TextFormat( "%d", i + 1 ), cx + cell * 0.5f, cy, S( 18 ), Soft, AlignE::CENTER, false );
        ui.text( b > 0 ? TextFormat( "%d", b ) : "–", cx + cell * 0.5f, cy + S( 17 ), S( 22 ), b > 0 && b < c.m_holes[i].m_par ? Leaf : b > 0 ? Ink : Soft,
                 AlignE::CENTER, false );
    }
    // Right: the statistics.
    const StatsViewS v = statsView( st );
    x = r.x + half + S( 24 );
    y = r.y + S( 20 );
    DrawLineEx( { r.x + half, r.y + S( 24 ) }, { r.x + half, r.y + r.height - S( 24 ) }, S( 1.5f ), { 226, 216, 198, 255 } );
    ui.text( L( "Statistik", "Statistics" ), x, y, S( 34 ), Ink, AlignE::LEFT, false );
    {   // Confirming opens the whole of it: per course, with the medals (MenuStats.cpp).
        const std::string more = env.m_touch ? L( "Tippen: je Platz", "Tap: per course" )
                                 : env.m_in && env.m_in->m_gamepad ? L( "A: je Platz, Medaillen", "A: per course, medals" )
                                                                   : L( "Leertaste: je Platz, Medaillen", "Space: per course, medals" );
        const float       mw = ui.width( more, S( 18 ) ) + S( 28 );
        const Rectangle   mr = { r.x + r.width - S( 26 ) - mw, y + S( 6 ), mw, S( 32 ) };
        DrawRectangleRounded( mr, 0.5f, 8, Leaf );
        ui.text( more, mr.x + mw * 0.5f, mr.y + S( 6 ), S( 18 ), White, AlignE::CENTER, false );
    }
    y += S( 66 );
    const struct
    {
        const char *m_de, *m_en;
        std::string m_v;
        float       m_bar;
    } lines[] = { { "Runden gespielt", "Rounds played", TextFormat( "%d", v.m_rounds ), -1 },
                  { "Löcher gespielt", "Holes played", TextFormat( "%d", v.m_holes ), -1 },
                  { "Fairways getroffen", "Fairways hit", TextFormat( "%s %%", number( v.m_fairwayPct, 0 ).c_str() ), v.m_fairwayPct / 100.0f },
                  { "Grüns in Regulation", "Greens in regulation", TextFormat( "%s %%", number( v.m_girPct, 0 ).c_str() ), v.m_girPct / 100.0f },
                  { "Putts pro Runde", "Putts per round", v.m_holes > 0 ? number( v.m_puttsPerRound, 1 ) : "–", -1 },
                  { "Schläge pro Loch", "Strokes per hole", v.m_holes > 0 ? number( v.m_strokesPerHole, 2 ) : "–", -1 },
                  { "Birdies und besser", "Birdies or better", TextFormat( "%d", v.m_birdies ), -1 },
                  { "Pars", "Pars", TextFormat( "%d", v.m_pars ), -1 },
                  { "Asse", "Holes in one", TextFormat( "%d", v.m_aces ), -1 } };
    const float rw = r.x + r.width - S( 30 ) - x;
    for ( const auto &l : lines )
    {
        ui.text( L( l.m_de, l.m_en ), x, y, S( 22 ), Ink, AlignE::LEFT, false );
        ui.text( l.m_v, x + rw, y, S( 22 ), Leaf, AlignE::RIGHT, false );
        if ( l.m_bar >= 0.0f ) bar( x, y + S( 30 ), rw, S( 7 ), l.m_bar, Leaf );
        y += l.m_bar >= 0.0f ? S( 54 ) : S( 40 );
    }
    Ui::setTextScale( textScale );
}

void Menu::drawTutorial( const MenuEnvS &env ) const
{
    const Ui   &ui = *env.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    const bool  pad = env.m_in && env.m_in->m_gamepad;
    struct Card
    {
        const char *m_titleDe, *m_titleEn, *m_de, *m_en, *m_padDe, *m_padEn;
    };
    static const Card cards[4] = {
        { "1 · Zielen", "1 · Aim",
          "Mit links und rechts drehst du die Schlagrichtung. Die Vorschau zeigt, wo der Ball landet und ausrollt.",
          "Left and right turn your aim. The preview shows where the ball lands and rolls.",
          "Mit dem linken Stick drehst du die Schlagrichtung. Die Vorschau zeigt, wo der Ball landet und ausrollt.",
          "The left stick turns your aim. The preview shows where the ball lands and rolls." },
        { "2 · Schläger", "2 · Club",
          "Hoch und runter wählt den Schläger – meist schlägt das Spiel schon den passenden vor. Tab wechselt die Schlagart.",
          "Up and down choose the club – the game usually suggests a good one. Tab changes the shot type.",
          "Das Steuerkreuz wählt den Schläger – meist schlägt das Spiel schon den passenden vor. X wechselt die Schlagart.",
          "The d-pad chooses the club – the game usually suggests a good one. X changes the shot type." },
        { "3 · Drei Klicks", "3 · Three clicks",
          "Klick 1 startet den Balken, Klick 2 setzt die Kraft, Klick 3 trifft das grüne Fenster. Kein Hetzen – es zählt der Rhythmus!",
          "Click 1 starts the bar, click 2 sets the power, click 3 hits the green window. No rushing – rhythm is what counts!",
          "A startet den Balken, A setzt die Kraft, A trifft das grüne Fenster. Kein Hetzen – es zählt der Rhythmus!",
          "A starts the bar, A sets the power, A hits the green window. No rushing – rhythm is what counts!" },
        { "4 · Putten", "4 · Putting",
          "Auf dem Grün zeigen wandernde Punkte das Gefälle: sie rollen bergab. Ein Klick für die Kraft, einer für die Präzision. Viel Spaß!",
          "On the green wandering dots show the slope: they roll downhill. One click for power, one for accuracy. Have fun!",
          "Auf dem Grün zeigen wandernde Punkte das Gefälle: sie rollen bergab. Ein Klick für die Kraft, einer für die Präzision. Viel Spaß!",
          "On the green wandering dots show the slope: they roll downhill. One click for power, one for accuracy. Have fun!" } };
    // With "Schwung: ziehen" chosen the third and the fourth card tell of the drawn swing (SwingStick.h).
    static const Card drawn[2] = {
        { "3 · Ziehen", "3 · Drag",
          "Maustaste halten und zurückziehen, bis die Marke stimmt, dann ruhig nach vorn durchschwingen. Langsam zurückführen bricht ab.",
          "Hold the mouse button and drag back to the mark, then swing calmly forward and through. Leading it back slowly cancels.",
          "Rechten Stick zurückziehen, bis die Marke stimmt, dann ruhig nach vorn durchschwingen. Langsam zurückführen bricht ab.",
          "Drag the right stick back to the mark, then swing calmly forward and through. Leading it back slowly cancels." },
        { "4 · Putten", "4 · Putting",
          "Auf dem Grün zeigen wandernde Punkte das Gefälle: sie rollen bergab. Der Putt geht genauso: zurückziehen, ruhig durch. Viel Spaß!",
          "On the green wandering dots show the slope: they roll downhill. A putt works the same way: drag back, and calmly through. Have fun!",
          "Auf dem Grün zeigen wandernde Punkte das Gefälle: sie rollen bergab. Der Putt geht genauso: zurückziehen, ruhig durch. Viel Spaß!",
          "On the green wandering dots show the slope: they roll downhill. A putt works the same way: drag back, and calmly through. Have fun!" } };
    const int   number = std::clamp( m_tutorial, 0, 3 );
    const Card &c = number >= 2 && env.m_settings->m_swingMode != 0 ? drawn[number - 2] : cards[number];
    const float pw = std::min( S( 900 ), W - S( 60 ) ), ph = S( 220 ), px = W * 0.5f - pw * 0.5f, py = H * 0.28f;
    ui.panel( { px, py, pw, ph }, Paper );
    ui.text( L( c.m_titleDe, c.m_titleEn ), px + S( 30 ), py + S( 18 ), S( 36 ), Ink, AlignE::LEFT, false );
    ui.text( TextFormat( "%d / 4", m_tutorial + 1 ), px + pw - S( 30 ), py + S( 24 ), S( 22 ), Soft, AlignE::RIGHT, false );
    float y = py + S( 70 );
    const bool  finger = env.m_touch && number == 2 && env.m_settings->m_swingMode != 0;
    const char *draw = L( "Finger auf den Knopf „Ziehen“, nach unten ziehen, bis die Marke stimmt, dann ruhig nach oben durch. Langsam zurückführen bricht ab.",
                          "Finger on the button \"Drag\", down to the mark, then calmly up and through. Leading it back slowly cancels." );
    for ( const std::string &l : wrap( ui, finger ? draw : pad ? L( c.m_padDe, c.m_padEn ) : L( c.m_de, c.m_en ), S( 23 ), pw - S( 60 ) ) )
    {
        ui.text( l, px + S( 30 ), y, S( 23 ), Soft, AlignE::LEFT, false );
        y += S( 31 );
    }
    if ( m_tutorial == 2 )
    {
        const float bx = px + S( 30 ), bw = pw - S( 60 ), by = py + ph - S( 78 );
        DrawRectangleRounded( { bx, by, bw, S( 14 ) }, 0.5f, 6, { 236, 228, 214, 255 } );
        DrawRectangle( static_cast<int>( bx + bw * 0.22f ), static_cast<int>( by ), static_cast<int>( bw * 0.06f ), static_cast<int>( S( 14 ) ), Leaf );
        const float t = std::fmod( env.m_time * 0.5f, 1.0f );
        DrawCircleV( { bx + bw * ( t < 0.6f ? t / 0.6f * 0.9f : 0.9f - ( t - 0.6f ) / 0.4f * 0.65f ), by + S( 7 ) }, S( 9 ), Ink );
    }
    ui.text( env.m_touch ? L( "Tippen: weiter", "Tap: next" )
             : pad       ? L( "A: weiter · B: überspringen", "A: next · B: skip" )
                         : L( "Leertaste: weiter · Esc: überspringen", "Space: next · Esc: skip" ),
             W * 0.5f, py + ph - S( 36 ), S( 19 ), Soft, AlignE::CENTER, false );
}

void Menu::drawPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui       &ui = *env.m_ui;
    const float     W = Ui::viewW(), H = Ui::viewH();
    const PageE     pg = page();
    const int       pgi = static_cast<int>( pg );
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const Rectangle area = listArea( env );
    const float     rowH = rowHeight();
    auto            hintAt = [&]( const std::string &t )
    {
        if ( !t.empty() ) ui.text( t, W * 0.5f, H - S( 70 ), S( 21 ), { 255, 252, 240, 245 }, AlignE::CENTER );
    };
    const RowS *selRow = !rs.empty() && m_sel[pgi] < static_cast<int>( rs.size() ) ? &rs[m_sel[pgi]] : nullptr;
    const std::string navHint = env.m_in && env.m_in->m_gamepad
                                    ? L( "Stick wählen · A bestätigen · B zurück", "Stick choose · A confirm · B back" )
                                    : L( "Hoch/Runter wählen · Links/Rechts ändern · Leertaste bestätigt · Esc zurück", "Up/Down choose · Left/Right change · Space confirms · Esc back" );
    const char *hello = feastGreeting() ? feastGreeting() : L( "Ein gemütliches Golfspiel", "A cosy golf game" );   // a feast greets
    switch ( pg )
    {
    case PageE::TITLE:
    {
        // The clubhouse's terrace on the left (Clubhouse.h): the name over the view on the right.
        const float pulse = 0.75f + 0.25f * std::sin( env.m_time * 3.0f );
        const float cx = W - S( 36 ) - S( 225 );
        ui.panel( { cx - S( 240 ), H * 0.16f, S( 480 ), S( 370 ) }, { 40, 60, 48, 140 } );
        ui.text( "Evergreen", cx, H * 0.16f + S( 20 ), S( 96 ), White, AlignE::CENTER );
        ui.text( "Open", cx, H * 0.16f + S( 112 ), S( 96 ), White, AlignE::CENTER );
        ui.text( hello, cx, H * 0.16f + S( 226 ), S( 28 ), { 255, 250, 235, 235 }, AlignE::CENTER );
        const std::string go = env.m_touch ? L( "Zum Starten tippen", "Tap to start" ) : env.m_in && env.m_in->m_gamepad ? L( "A drücken", "Press A" ) : L( "Leertaste oder Klick", "Press Space or click" );
        ui.text( go, cx, H * 0.16f + S( 292 ), S( 30 ), { 255, 252, 240, static_cast<unsigned char>( 255 * pulse ) }, AlignE::CENTER );
        ui.text( "v" EVERGREEN_VERSION, W * 0.5f, H - S( 34 ), S( 18 ), { 255, 252, 240, 150 }, AlignE::CENTER );   // CMake's project version
        return;
    }
    case PageE::MAIN:
        // The clubhouse's terrace is the scene on the left; the title and the list on the right.
        ui.text( "Evergreen Open", area.x + area.width * 0.5f, S( 30 ), S( 72 ), White, AlignE::CENTER );
        ui.text( hello, area.x + area.width * 0.5f, S( 108 ), S( 23 ), { 255, 250, 235, 230 }, AlignE::CENTER );
        listDraw( env, rs, area, rowH );
        break;
    case PageE::CLUBHOUSE: drawClubhousePage( env ); return;
    case PageE::SETUP:
        veil( 0.12f );
        listDraw( env, rs, area, rowH );
        drawSetupSide( env, { x0 + S( 580 ), area.y, cw - S( 580 ), area.height } );
        hintAt( selRow ? selRow->m_hint : "" );
        break;
    case PageE::CHARACTERS:
        listDraw( env, rs, area, rowH );
        drawCharacterSide( env, { x0 + cw - S( 380 ), area.y, S( 380 ), S( 440 ) }, previewCharacter() );
        break;
    case PageE::ALBUM:
    {
        veil( 0.2f );
        const char *tabs[3] = { L( "Stickerheft", "Sticker book" ), L( "Erfolge", "Achievements" ), L( "Rekorde & Statistik", "Records & statistics" ) };
        for ( int t = 0; t < 3; ++t )
        {
            const Rectangle tr = { W * 0.5f - S( 390 ) + t * S( 264 ), S( 22 ), S( 252 ), S( 56 ) };
            ui.panel( tr, t == m_tab ? Color{ 252, 247, 236, 245 } : Color{ 252, 247, 236, 120 } );
            ui.text( tabs[t], tr.x + tr.width * 0.5f, tr.y + S( 14 ), S( 22 ), t == m_tab ? Ink : Soft, AlignE::CENTER, false );
        }
        const Rectangle side = { x0 + S( 490 ), S( 100 ), cw - S( 490 ), H - S( 180 ) };
        if ( m_tab == 0 )
        {
            drawBook( env );   // MenuStickers.cpp
            ui.text( env.m_touch ? L( "Ecke tippen: blättern · Sticker tippen: ansehen · Reiter oben", "Tap a corner to turn · tap a sticker to look · tabs on top" )
                     : env.m_in && env.m_in->m_gamepad ? L( "Links/Rechts blättert · Hoch/Runter wählt · X: nächster Reiter · B zurück", "Left/Right turns the page · Up/Down chooses · X: next tab · B back" )
                                                     : L( "Links/Rechts blättert · Hoch/Runter wählt · Tab: nächster Reiter · Esc zurück", "Left/Right turns the page · Up/Down chooses · Tab: next tab · Esc back" ),
                     W * 0.5f, H - S( 40 ), S( 18 ), { 255, 255, 255, 210 }, AlignE::CENTER );
            return;
        }
        if ( m_tab == 2 )
            drawRecords( env, { x0, S( 100 ), cw, H - S( 180 ) } );
        else
        {
            listDraw( env, rs, area, rowH );
            ui.panel( side, Paper );
            const int id = selRow ? selRow->m_id : -1;
            float     y = side.y + S( 24 );
            if ( m_tab == 0 )
            {
                ui.text( TextFormat( "%d / %d", albumFoundCount(), albumCount() ), side.x + side.width - S( 24 ), side.y + S( 20 ), S( 22 ), Soft,
                         AlignE::RIGHT, false );
                if ( drawRewardSide( env, side, id ) ) {}   // a course's animals and its reward (MenuEditor.cpp)
                else if ( id >= 0 )
                {
                    const AlbumEntryS e = albumEntry( id );
                    const bool        found = albumFound( e.m_id );
                    ui.text( found ? L( e.m_nameDe.c_str(), e.m_nameEn.c_str() ) : "???", side.x + S( 28 ), y, S( 42 ), Ink, AlignE::LEFT, false );
                    y += S( 70 );
                    const std::string t = found ? L( e.m_blurbDe.c_str(), e.m_blurbEn.c_str() )
                                                : L( "Noch nicht entdeckt – halte die Augen offen!", "Not found yet – keep your eyes open!" );
                    for ( const std::string &l : wrap( ui, t, S( 23 ), side.width - S( 56 ) ) )
                    {
                        ui.text( l, side.x + S( 28 ), y, S( 23 ), Soft, AlignE::LEFT, false );
                        y += S( 31 );
                    }
                }
                else if ( albumCount() == 0 )
                    ui.text( L( "Hier sammelt sich bald alles, was du entdeckst.", "Everything you discover will gather here." ), side.x + S( 28 ), y, S( 23 ),
                             Soft, AlignE::LEFT, false );
            }
            else
            {
                ui.text( TextFormat( "%d / %d", achievementsUnlocked(), achievementCount() ), side.x + side.width - S( 24 ), side.y + S( 20 ), S( 22 ), Soft,
                         AlignE::RIGHT, false );
                if ( id >= 0 )
                {
                    const AchievementS &a = achievement( id );
                    ui.text( L( a.m_nameDe, a.m_nameEn ), side.x + S( 28 ), y, S( 40 ), Ink, AlignE::LEFT, false );
                    y += S( 68 );
                    for ( const std::string &l : wrap( ui, L( a.m_descDe, a.m_descEn ), S( 23 ), side.width - S( 56 ) ) )
                    {
                        ui.text( l, side.x + S( 28 ), y, S( 23 ), Soft, AlignE::LEFT, false );
                        y += S( 31 );
                    }
                    y += S( 14 );
                    ui.text( achievementDone( a.m_id ) ? L( "Geschafft – schön!", "Done – lovely!" ) : L( "Noch offen", "Still to do" ), side.x + S( 28 ), y, S( 24 ),
                             achievementDone( a.m_id ) ? Leaf : Soft, AlignE::LEFT, false );
                }
            }
        }
        ui.text( env.m_touch ? L( "Reiter oben tippen · Liste ziehen: blättern", "Tap a tab on top · drag the list to scroll" )
                             : L( "Links/Rechts wechselt die Seite · Hoch/Runter wählt · Esc zurück", "Left/Right changes the tab · Up/Down chooses · Esc back" ),
                 W * 0.5f, H - S( 40 ), S( 18 ), { 255, 255, 255, 210 }, AlignE::CENTER );
        return;
    }
    case PageE::OPTIONS:
        veil( 0.2f );
        ui.text( L( "Optionen", "Options" ), W * 0.5f, S( 70 ), S( 56 ), White, AlignE::CENTER );
        listDraw( env, rs, area, rowH );
        break;
    case PageE::OPT_ASSISTS:
    case PageE::OPT_DISPLAY:
    case PageE::OPT_SOUND:
    case PageE::OPT_CONTROLS:
    {
        veil( 0.25f );
        if ( pg == PageE::OPT_DISPLAY ) ui.text( L( "Anzeige & Sprache", "Display & language" ), W * 0.5f, S( 44 ), S( 52 ), White, AlignE::CENTER );
        if ( pg == PageE::OPT_SOUND ) ui.text( L( "Ton", "Sound" ), W * 0.5f, S( 60 ), S( 52 ), White, AlignE::CENTER );
        listDraw( env, rs, area, rowH );
        hintAt( selRow ? selRow->m_hint : "" );
        break;
    }
    case PageE::PAUSE:
        veil( 0.35f );
        ui.text( L( "Pause", "Paused" ), W * 0.5f, S( 126 ), S( 44 ), White, AlignE::CENTER );   // under the HUD's wind panel (it ends at 118)
        listDraw( env, rs, area, rowH );
        hintAt( selRow ? selRow->m_hint : "" );
        break;
    case PageE::CARD:
    {
        CardViewS v;
        v.m_title = L( "Scorekarte", "Scorecard" );
        v.m_hint = env.m_touch ? L( "Tippen: zurück", "Tap: back" ) : L( "Leertaste oder Esc: zurück", "Space or Esc: back" );
        if ( env.m_round ) teamCardView( *env.m_round, v ), drawScorecard( ui, v.m_teams ? teamCards( teamRound(), *env.m_round ) : *env.m_round, v );
        return;
    }
    case PageE::TOURNAMENT:
    case PageE::TRAINING:
    case PageE::CAREER:
    case PageE::TOURNEY_SETUP:
    case PageE::MATCH_SETUP:
    case PageE::STANDINGS:
    case PageE::PRIZES:
    case PageE::TRAINING_DONE: drawEventPage( env, rs ); break;
    case PageE::COSY: drawCosyPage( env, rs ); break;
    case PageE::DAILY: drawDailyPage( env, rs ); break;
    case PageE::GHOSTS: drawGhostPage( env, rs ); break;
    case PageE::STATS: drawStatsPage( env, rs ); break;
    case PageE::TOUR_FRIENDS: drawFriendPage( env, rs ); break;   // StoryPage.cpp
    case PageE::TERRACE: drawTerracePage( env, rs ); break;   // MenuTerrace.cpp
    case PageE::COMPANIONS: drawCompanionPage( env, rs ); break;
    case PageE::OPT_ACCESS:
    case PageE::OPT_SAVE:
    case PageE::OPT_RESTORE: drawAccessPage( env, rs ); break;
    case PageE::OPT_FEASTS: drawFeastPage( env, rs ); break;
    case PageE::ABOUT:
    case PageE::LICENCE: drawAboutPage( env, rs ); break;   // MenuAbout.cpp
    case PageE::TUTORIAL: drawTutorial( env ); return;
    case PageE::EDITOR: drawEditorPage( env, rs ); return;
    case PageE::EDITOR_NAME: drawNamePage( env ); return;
    default: break;
    }
    std::string tip = navHint;
    if ( env.m_touch )
    {
        // On a touch screen the keys' hint gives way to what a finger does: only where the page has something to tell.
        bool arrows = false;
        for ( const RowS &row : rs ) arrows = arrows || row.m_arrows;
        const int visible = std::max( 1, static_cast<int>( ( area.height - S( 28 ) ) / rowH + 0.02f ) );
        const bool scrolls = static_cast<int>( rs.size() ) > visible;
        tip = arrows && scrolls ? L( "Pfeile tippen: ändern · Liste ziehen: blättern", "Tap the arrows to change · drag the list to scroll" )
              : arrows          ? L( "Pfeile tippen: ändern", "Tap the arrows to change" )
              : scrolls         ? L( "Liste ziehen: blättern", "Drag the list to scroll" )
                                : "";
    }
    const float middle = pg == PageE::MAIN ? area.x * 0.5f : W * 0.5f;   // the main menu's card reaches down to the foot: beside it
    if ( !tip.empty() ) ui.text( tip, middle, H - S( 36 ), S( 18 ), { 255, 255, 255, 200 }, AlignE::CENTER );
}

void Menu::draw( const MenuEnvS &env )
{
    if ( m_stack.empty() ) return;
    touchBegin( env );
    MenuOutS          dummy;
    std::vector<RowS> rs;
    const PageE       pg = page();
    if ( pg != PageE::TITLE && pg != PageE::CARD && pg != PageE::TUTORIAL && pg != PageE::CLUBHOUSE ) rs = rows( env, dummy );
    if ( !rs.empty() ) m_sel[static_cast<int>( pg )] = std::clamp( m_sel[static_cast<int>( pg )], 0, static_cast<int>( rs.size() ) - 1 );
    drawPage( env, rs );
}

}   // namespace evergreen
