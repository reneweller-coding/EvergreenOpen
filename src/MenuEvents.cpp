/**
 * @file MenuEvents.cpp
 * @brief The competition and training pages: the hub (Evergreen Tour, tournament, match play, "everything
 *        unlocked"), the tour's season and points table, the tournament's and the match's setup, the prize-giving,
 *        the drills and a drill's result. Rows in eventRows(), drawing in drawEventPage().
 * @author Rene Weller
 */
#include "Menu.h"

#include "Career.h"
#include "Characters.h"
#include "Course.h"
#include "Events.h"
#include "Lang.h"
#include "MenuUtil.h"
#include "Rivals.h"
#include "Story.h"
#include "StoryGame.h"
#include "Training.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

using namespace menu;

namespace
{

/** @return the next unlocked course from c in direction d */
int cycleCourse( const SettingsS &s, int c, int d )
{
    const int n = std::max( 1, courseCount() );
    for ( int k = 0; k < n; ++k )
    {
        c = cyc( c, d, n );
        if ( courseUnlocked( s, c ) ) return c;
    }
    return 0;
}

/** @return the rivals that may be chosen as opponents */
std::vector<int> openRivals( const SettingsS &s )
{
    std::vector<int> v;
    for ( int i = 0; i < rivalCount(); ++i )
        if ( static_cast<int>( rival( i ).m_level ) <= tierUnlocked( s ) ) v.push_back( i );
    return v;
}

/** @return a new seed for an event (kept in the settings, so a run is repeatable from the same settings) */
unsigned nextSeed( SettingsS &s )
{
    const int n = menuChoice( s, "seed", 1 ) + 1;
    setMenuChoice( s, "seed", n );
    return static_cast<unsigned>( n ) * 2654435761u;
}

/** @return the field's strength as words */
const char *fieldName( int d )
{
    switch ( d )
    {
    case 0: return L( "gemütlich", "relaxed" );
    case 1: return L( "ambitioniert", "keen" );
    default: return L( "Spitzenfeld", "top field" );
    }
}

/** @return the colour of a rival level */
Color levelColor( SkillLevelE l )
{
    switch ( l )
    {
    case SkillLevelE::BEGINNER: return { 150, 200, 130, 255 };
    case SkillLevelE::CLUB: return { 120, 170, 220, 255 };
    case SkillLevelE::GOOD: return { 236, 170, 80, 255 };
    default: return { 210, 100, 90, 255 };
    }
}

}   // namespace

std::vector<Menu::RowS> Menu::eventRows( const MenuEnvS &env, MenuOutS &out )
{
    std::vector<RowS> r;
    SettingsS        &st = *env.m_settings;
    auto              add = [&]( const std::string &label, const std::string &value, std::function<void( int )> act, bool arrows = false,
                    const std::string &hint = "" )
    {
        RowS row;
        row.m_label = label;
        row.m_value = value;
        row.m_act = std::move( act );
        row.m_arrows = arrows;
        row.m_hint = hint;
        r.push_back( row );
        return static_cast<int>( r.size() ) - 1;
    };
    auto head = [&]( const std::string &label )
    {
        RowS row;
        row.m_label = label;
        row.m_header = true;
        row.m_selectable = false;
        r.push_back( row );
    };
    auto button = [&]( const std::string &label, std::function<void( int )> act, bool primary = false )
    {
        const int i = add( label, "", std::move( act ) );
        r[i].m_center = true;
        r[i].m_primary = primary;
    };
    auto back = [&]() { button( L( "Zurück", "Back" ), [this]( int ) { pop(); } ); };
    auto onOff = []( bool v ) { return std::string( v ? L( "an", "on" ) : L( "aus", "off" ) ); };
    auto start = [&]() { out.m_event = MenuEventE::START_ROUND; };

    switch ( page() )
    {
    case PageE::TOURNAMENT:
    {
        const int next = careerNext( st );
        add( "Evergreen Tour",
             next < tourEventCount() ? std::string( TextFormat( L( "Turnier %d von %d", "Event %d of %d" ), next + 1, tourEventCount() ) )
                                     : std::string( L( "Saison beendet", "Season over" ) ),
             [this]( int ) { push( PageE::CAREER ); }, false,
             L( "Eine Saison über alle acht Plätze – mit Punktetabelle und Freischaltungen.",
                "A season over all eight courses – with a points table and unlocks." ) );
        add( L( "Turnier", "Tournament" ), L( "Zählspiel", "Stroke play" ), [this]( int ) { push( PageE::TOURNEY_SETUP ); }, false,
             L( "Du gegen ein ganzes Feld, mit Zwischenstand nach jedem Loch.", "You against a whole field, with a leaderboard after every hole." ) );
        add( L( "Lochspiel", "Match play" ), L( "1 gegen 1", "1 on 1" ), [this]( int ) { push( PageE::MATCH_SETUP ); }, false,
             L( "Loch für Loch gegen einen Gegner, der wirklich mitspielt.", "Hole by hole against a rival who really plays along." ) );
        {
            const int fresh = storyUnreadCount( st );
            int       met = 0;
            for ( int i = 0; i < rivalCount(); ++i ) met += storyMet( st, i ) > 0 ? 1 : 0;
            const int i = add( L( "Freunde auf der Tour", "Friends on the tour" ),
                               fresh > 0 ? std::string( TextFormat( L( "%d neu", "%d new" ), fresh ) ) : std::string( TextFormat( L( "%d von %d", "%d of %d" ), met, rivalCount() ) ),
                               [this]( int ) { push( PageE::TOUR_FRIENDS ); }, false,
                               L( "Wen du getroffen hast, und was sie nach der Runde erzählen.", "Whom you've met, and what they tell you after a round." ) );
            if ( fresh > 0 ) r[i].m_chip = Sun;
        }
        add( L( "Freischalten durch Spielen", "Unlock by playing" ), onOff( !unlockAll( st ) ), [&st]( int ) { setUnlockAll( st, !unlockAll( st ) ); }, true,
             L( "An: Plätze, Figuren und Gegner kommen nach und nach über die Tour. Aus: alles sofort.",
                "On: courses, characters and rivals arrive one by one through the tour. Off: everything right away." ) );
        for ( RowS &row : r ) row.m_center = false;
        back();
        break;
    }
    case PageE::CAREER:
    {
        const int next = careerNext( st );
        head( TextFormat( L( "Saison %d", "Season %d" ), careerSeasons( st ) + 1 ) );
        for ( int e = 0; e < tourEventCount(); ++e )
        {
            const TourEventS &ev = tourEvent( e );
            const std::string fmt = ev.m_match ? TextFormat( L( "Lochspiel, %d Loch", "Match, %d holes" ), ev.m_holes ) : TextFormat( L( "%d Loch", "%d holes" ), ev.m_holes );
            RowS              row;
            row.m_label = tourEventName( e );
            row.m_value = e < next ? std::string( L( "gespielt", "played" ) ) : e == next ? std::string( L( "als Nächstes", "up next" ) ) : fmt;
            row.m_selectable = false;
            row.m_chip = e < next ? Leaf : e == next ? Sun : Color{ 214, 204, 188, 255 };
            r.push_back( row );
        }
        if ( next < tourEventCount() )
            button( TextFormat( L( "Los geht's: %s", "Let's go: %s" ), tourEventName( next ) ),
                    [&st, start]( int )
                    {
                        if ( eventRequestCareer( st, nextSeed( st ) ) ) start();
                    },
                    true );
        else
            button( L( "Neue Saison beginnen", "Start a new season" ), [&st]( int ) { careerNewSeason( st ); }, true );
        add( L( "Punktetabelle", "Points table" ), "", [this]( int ) { push( PageE::STANDINGS ); } );
        r.back().m_center = true;
        back();
        break;
    }
    case PageE::STANDINGS:
    {
        for ( const StandingS &s : careerStandings( st ) )
        {
            const int ri = rivalIndex( s.m_who );
            // Selectable (without an action), so the table can be scrolled from its top.
            const int i = add( s.m_points > 0 ? std::string( TextFormat( "%d.  %s", s.m_pos, s.m_name.c_str() ) ) : "–  " + s.m_name,
                               TextFormat( L( "%d Pkt.", "%d pts" ), s.m_points ), []( int ) {} );
            r[i].m_chip = ri >= 0 ? rival( ri ).m_shirt : Sun;
        }
        back();
        break;
    }
    case PageE::TOURNEY_SETUP:
    case PageE::MATCH_SETUP:
    {
        const bool match = page() == PageE::MATCH_SETUP;
        const std::string pre = match ? "match:" : "tourney:";
        int        c = std::clamp( menuChoice( st, pre + "course", 0 ), 0, std::max( 0, courseCount() - 1 ) );
        if ( !courseUnlocked( st, c ) ) c = 0, setMenuChoice( st, pre + "course", 0 );
        add( L( "Platz", "Course" ), courseName( course( c ) ), [&st, pre, c]( int d ) { setMenuChoice( st, pre + "course", cycleCourse( st, c, d ) ); }, true,
             unlockAll( st ) ? L( "Jeder Platz hat seine eigene Stimmung.", "Every course has a mood of its own." )
                             : L( "Weitere Plätze schaltet die Evergreen Tour frei.", "The Evergreen Tour unlocks more courses." ) );
        const int   len = std::clamp( menuChoice( st, pre + "length", match ? 1 : 2 ), 0, 2 );
        const char *lens[3] = { L( "Vordere 9", "Front 9" ), L( "Hintere 9", "Back 9" ), L( "18 Loch", "18 holes" ) };
        add( L( "Länge", "Length" ), lens[len], [&st, pre, len]( int d ) { setMenuChoice( st, pre + "length", cyc( len, d, 3 ) ); }, true );
        if ( !match )
        {
            const int rounds = std::clamp( menuChoice( st, "tourney:rounds", 1 ), 1, 2 );
            add( L( "Runden", "Rounds" ), TextFormat( "%d", rounds ), [&st, rounds]( int ) { setMenuChoice( st, "tourney:rounds", 3 - rounds ); }, true,
                 L( "Zwei Runden: das Feld spielt alles doppelt.", "Two rounds: everybody plays the holes twice." ) );
            const int maxD = std::clamp( tierUnlocked( st ) - 1, 0, 2 );
            const int diff = std::clamp( menuChoice( st, "tourney:field", 1 ), 0, maxD );
            add( L( "Feld", "Field" ), fieldName( diff ), [&st, diff, maxD]( int d ) { setMenuChoice( st, "tourney:field", cyc( diff, d, maxD + 1 ) ); }, true,
                 maxD < 2 ? L( "Stärkere Felder schaltet die Evergreen Tour frei.", "The Evergreen Tour unlocks stronger fields." )
                          : L( "Wie stark die Gegner spielen.", "How well the rivals play." ) );
            button( L( "Los geht's!", "Let's go!" ),
                    [&st, c, len, rounds, diff, start]( int )
                    {
                        eventRequestTournament( c, len == 2 ? 18 : 9, len == 1, rounds, diff, 11, nextSeed( st ) );
                        start();
                    },
                    true );
        }
        else
        {
            const std::vector<int> open = openRivals( st );
            int                    k = std::clamp( menuChoice( st, "match:rival", 0 ), 0, std::max( 0, static_cast<int>( open.size() ) - 1 ) );
            const int              ri = open.empty() ? 0 : open[k];
            const int              i = add( L( "Gegner", "Rival" ), rivalName( ri ),
                                            [&st, k, n = static_cast<int>( open.size() )]( int d ) { setMenuChoice( st, "match:rival", cyc( k, d, n ) ); }, true,
                                            L( rival( ri ).m_lineDe.c_str(), rival( ri ).m_lineEn.c_str() ) );
            r[i].m_chip = rival( ri ).m_shirt;
            button( L( "Los geht's!", "Let's go!" ),
                    [&st, c, len, ri, start]( int )
                    {
                        eventRequestMatch( c, len == 2 ? 18 : 9, len == 1, ri, nextSeed( st ) );
                        start();
                    },
                    true );
        }
        back();
        break;
    }
    case PageE::PRIZES:
    {
        button( L( "Weiter", "Continue" ), [this]( int ) { pop(); }, true );
        break;
    }
    case PageE::TRAINING:
    {
        int c = std::clamp( menuChoice( st, "train:course", 0 ), 0, std::max( 0, courseCount() - 1 ) );
        if ( !courseUnlocked( st, c ) ) c = 0;
        add( L( "Platz", "Course" ), courseName( course( c ) ), [&st, c]( int d ) { setMenuChoice( st, "train:course", cycleCourse( st, c, d ) ); }, true,
             L( "Auf welchem Platz geübt wird (nicht für die Tagesrunde).", "Where you practise (not for the daily round)." ) );
        head( L( "Üben", "Practice" ) );
        for ( DrillE d : { DrillE::RANGE, DrillE::PUTTING, DrillE::APPROACH } )
            add( drillName( d ), drillRecordText( st, d, c ),
                 [&st, d, c, start]( int )
                 {
                     eventRequestDrill( d, c, nextSeed( st ) );
                     start();
                 },
                 false, drillLine( d ) );
        head( L( "Herausforderungen", "Challenges" ) );
        for ( DrillE d : { DrillE::LONGEST, DrillE::NEAREST } )
            add( drillName( d ), drillRecordText( st, d, c ),
                 [&st, d, c, start]( int )
                 {
                     eventRequestDrill( d, c, nextSeed( st ) );
                     start();
                 },
                 false, drillLine( d ) );
        const int today = dailyBest( st, todayDate() );
        add( drillName( DrillE::DAILY ), today > 0 ? TextFormat( L( "heute: %d Schläge", "today: %d strokes" ), today ) : L( "heute noch offen", "still open today" ),
             [this]( int d )
             {
                 if ( d == 0 ) push( PageE::DAILY );
             },
             false, drillLine( DrillE::DAILY ) );
        back();
        break;
    }
    case PageE::TRAINING_DONE:
    {
        const EventResultS &res = eventResult();
        const DrillE        d = res.m_drill.m_drill;
        const int           c = res.m_drill.m_course;
        button( L( "Nochmal", "Again" ),
                [&st, d, c, start]( int )
                {
                    eventRequestDrill( d, c, nextSeed( st ) );
                    start();
                },
                true );
        button( L( "Weiter", "Continue" ), [this]( int ) { pop(); } );
        break;
    }
    default: break;
    }
    return r;
}

Rectangle Menu::eventListArea() const
{
    const float W = Ui::viewW(), H = Ui::viewH();
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    switch ( page() )
    {
    case PageE::TOURNAMENT: return touchFit( { W * 0.5f - S( 300 ), S( 160 ), S( 600 ), S( 6 * 52 + 28 ) } );
    case PageE::CAREER: return touchFit( { x0, S( 40 ), S( 560 ), H - S( 120 ) } );
    case PageE::STANDINGS: return touchFit( { W * 0.5f - S( 300 ), S( 110 ), S( 600 ), H - S( 190 ) } );
    case PageE::TOURNEY_SETUP:
    case PageE::MATCH_SETUP: return touchFit( { x0, S( 40 ), S( 560 ), S( 6 * 52 + 28 ) } );
    case PageE::PRIZES: return touchFit( { W * 0.5f - S( 160 ), H - S( 118 ), S( 320 ), S( 52 + 28 ) } );
    case PageE::TRAINING: return touchFit( { x0, S( 40 ), S( 560 ), H - S( 120 ) } );
    case PageE::TRAINING_DONE: return touchFit( { W * 0.5f - S( 200 ), H - S( 170 ), S( 400 ), S( 2 * 52 + 28 ) } );
    default: return { 0, 0, 0, 0 };
    }
}

void Menu::drawEventPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui         &ui = *env.m_ui;
    const SettingsS  &st = *env.m_settings;
    const float       W = Ui::viewW(), H = Ui::viewH();
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const Rectangle   area = eventListArea();
    const PageE       pg = page();
    const int         pgi = static_cast<int>( pg );
    const RowS       *selRow = !rs.empty() && m_sel[pgi] < static_cast<int>( rs.size() ) ? &rs[m_sel[pgi]] : nullptr;
    auto              hintAt = [&]( const std::string &t )
    {
        if ( !t.empty() ) ui.text( t, W * 0.5f, H - S( 70 ), S( 21 ), { 255, 252, 240, 245 }, AlignE::CENTER );
    };
    auto title = [&]( const std::string &t, float y ) { ui.text( t, W * 0.5f, y, S( 52 ), White, AlignE::CENTER ); };
    const Rectangle side = { x0 + S( 580 ), area.y, cw - S( 580 ), area.height };
    auto            lines = [&]( const std::string &t, float x, float y, float w, float size, Color c )
    {
        for ( const std::string &l : wrap( ui, t, size, w ) )
        {
            ui.text( l, x, y, size, c, AlignE::LEFT, false );
            y += size * 1.32f;
        }
        return y;
    };
    switch ( pg )
    {
    case PageE::TOURNAMENT:
        veil( 0.2f );
        title( L( "Wettspiele", "Competitions" ), S( 70 ) );
        listDraw( env, rs, area, rowHeight() );
        hintAt( selRow ? selRow->m_hint : "" );
        break;
    case PageE::CAREER:
    {
        veil( 0.15f );
        listDraw( env, rs, area, rowHeight() );
        ui.panel( side, Paper );
        const int next = careerNext( st );
        float     y = side.y + S( 22 );
        const float x = side.x + S( 28 ), w = side.width - S( 56 );
        ui.text( "Evergreen Tour", x, y, S( 40 ), Ink, AlignE::LEFT, false );
        y += S( 58 );
        if ( next < tourEventCount() )
        {
            const TourEventS &ev = tourEvent( next );
            ui.text( L( "Als Nächstes", "Up next" ), x, y, S( 18 ), Soft, AlignE::LEFT, false );
            ui.text( tourEventName( next ), x, y + S( 22 ), S( 30 ), Ink, AlignE::LEFT, false );
            y += S( 64 );
            int ci = 0;
            for ( int i = 0; i < courseCount(); ++i )
                if ( course( i ).m_id == ev.m_course ) ci = i;
            const std::string what = ev.m_match ? std::string( TextFormat( L( "%s · Lochspiel über %d Loch gegen %s", "%s · match play over %d holes against %s" ),
                                                                           courseName( course( ci ) ), ev.m_holes, rivalName( std::max( 0, rivalIndex( ev.m_opponent ) ) ) ) )
                                                : std::string( TextFormat( L( "%s · %d Loch Zählspiel · %d Gegner (%s)", "%s · %d holes stroke play · %d rivals (%s)" ),
                                                                           courseName( course( ci ) ), ev.m_holes, ev.m_fieldSize, fieldName( ev.m_difficulty ) ) );
            y = lines( what, x, y, w, S( 21 ), Soft ) + S( 12 );
            const std::vector<UnlockS> u = tourUnlocksAfter( next );
            if ( !u.empty() )
            {
                ui.text( L( "Danach freigeschaltet", "Unlocked afterwards" ), x, y, S( 18 ), Soft, AlignE::LEFT, false );
                y += S( 26 );
                for ( const UnlockS &k : u )
                {
                    const bool have = k.m_key.compare( 0, 5, "tier:" ) == 0 ? tierUnlocked( st ) >= std::atoi( k.m_key.c_str() + 5 ) : isUnlocked( st, k.m_key );
                    DrawCircleV( { x + S( 8 ), y + S( 12 ) }, S( 7 ), have ? Leaf : Sun );
                    ui.text( L( k.m_nameDe.c_str(), k.m_nameEn.c_str() ), x + S( 24 ), y, S( 21 ), Ink, AlignE::LEFT, false );
                    y += S( 30 );
                }
                y += S( 8 );
            }
        }
        else
        {
            y = lines( L( "Die Saison ist gespielt – danke fürs Mitmachen! Eine neue Saison beginnt mit frischen Punkten; alles Freigeschaltete bleibt.",
                          "The season is played – thanks for joining in! A new season starts with fresh points; everything unlocked stays." ),
                       x, y, w, S( 21 ), Soft ) +
                S( 12 );
        }
        // The top of the points table.
        ui.text( L( "Punktetabelle", "Points table" ), x, y, S( 18 ), Soft, AlignE::LEFT, false );
        y += S( 28 );
        const std::vector<StandingS> t = careerStandings( st );
        int                          shown = 0;
        for ( const StandingS &s : t )
        {
            if ( shown >= 5 && s.m_who != "you" ) continue;
            if ( y > side.y + side.height - S( 36 ) ) break;
            const bool me = s.m_who == "you";
            if ( me ) DrawRectangleRounded( { x - S( 8 ), y - S( 3 ), w + S( 16 ), S( 30 ) }, 0.4f, 8, Pick );
            ui.text( TextFormat( "%d.", s.m_pos ), x, y, S( 21 ), Soft, AlignE::LEFT, false );
            ui.text( s.m_name, x + S( 44 ), y, S( 21 ), Ink, AlignE::LEFT, false );
            ui.text( TextFormat( "%d", s.m_points ), x + w, y, S( 21 ), Leaf, AlignE::RIGHT, false );
            y += S( 32 );
            ++shown;
        }
        break;
    }
    case PageE::STANDINGS:
        veil( 0.25f );
        title( L( "Punktetabelle", "Points table" ), S( 40 ) );
        listDraw( env, rs, area, rowHeight() );
        break;
    case PageE::TOURNEY_SETUP:
    case PageE::MATCH_SETUP:
    {
        veil( 0.15f );
        listDraw( env, rs, area, rowHeight() );
        const Rectangle sd = { side.x, side.y, side.width, H - S( 120 ) };
        ui.panel( sd, Paper );
        const float x = sd.x + S( 28 ), w = sd.width - S( 56 );
        float       y = sd.y + S( 22 );
        if ( pg == PageE::MATCH_SETUP )
        {
            const std::vector<int> open = openRivals( st );
            const int              k = std::clamp( menuChoice( st, "match:rival", 0 ), 0, std::max( 0, static_cast<int>( open.size() ) - 1 ) );
            const int              ri = open.empty() ? 0 : open[k];
            const RivalS          &rv = rival( ri );
            DrawCircleV( { x + S( 14 ), y + S( 24 ) }, S( 14 ), rv.m_shirt );
            ui.text( rivalName( ri ), x + S( 40 ), y, S( 42 ), Ink, AlignE::LEFT, false );
            y += S( 64 );
            y = lines( L( rv.m_lineDe.c_str(), rv.m_lineEn.c_str() ), x, y, w, S( 22 ), Soft ) + S( 18 );
            ui.text( L( "Spielstärke", "Level" ), x, y, S( 18 ), Soft, AlignE::LEFT, false );
            ui.text( skillLevelName( rv.m_level ), x + S( 160 ), y - S( 3 ), S( 24 ), levelColor( rv.m_level ), AlignE::LEFT, false );
            y += S( 36 );
            ui.text( L( "Spielweise", "Style" ), x, y, S( 18 ), Soft, AlignE::LEFT, false );
            ui.text( rivalStyleName( rv.m_style ), x + S( 160 ), y - S( 3 ), S( 24 ), Ink, AlignE::LEFT, false );
            y += S( 36 );
            ui.text( L( "Geschichte", "Story" ), x, y, S( 18 ), Soft, AlignE::LEFT, false );
            ui.text( TextFormat( L( "%d von %d Kapiteln", "%d of %d chapters" ), storyTold( st, ri ), StorySteps ), x + S( 160 ), y - S( 3 ), S( 24 ), Ink, AlignE::LEFT, false );
            y += S( 50 );
            y = lines( L( "Im Lochspiel zählt jedes Loch für sich: gewonnen, verloren oder geteilt. Kurze Putts werden gern geschenkt.",
                          "In match play every hole counts on its own: won, lost or halved. Short putts are gladly conceded." ),
                       x, y, w, S( 20 ), Soft );
        }
        else
        {
            const int maxD = std::clamp( tierUnlocked( st ) - 1, 0, 2 );
            const int diff = std::clamp( menuChoice( st, "tourney:field", 1 ), 0, maxD );
            ui.text( L( "Das Feld", "The field" ), x, y, S( 34 ), Ink, AlignE::LEFT, false );
            y += S( 52 );
            const std::vector<int> f = pickField( diff, 11, 7, unlockAll( st ) ? 3 : tierUnlocked( st ) );
            for ( int ri : f )
            {
                if ( y > sd.y + sd.height - S( 30 ) ) break;
                DrawCircleV( { x + S( 9 ), y + S( 12 ) }, S( 8 ), rival( ri ).m_shirt );
                ui.text( rivalName( ri ), x + S( 28 ), y, S( 22 ), Ink, AlignE::LEFT, false );
                ui.text( skillLevelName( rival( ri ).m_level ), x + w, y + S( 2 ), S( 18 ), levelColor( rival( ri ).m_level ), AlignE::RIGHT, false );
                y += S( 31 );
            }
        }
        hintAt( selRow ? selRow->m_hint : "" );
        break;
    }
    case PageE::PRIZES:
    {
        veil( 0.3f );
        const EventResultS &res = eventResult();
        title( L( "Siegerehrung", "Prize-giving" ), S( 24 ) );
        // A tournament's points stand by its name: its left column is full.
        const bool        above = res.m_career >= 0 && res.m_kind == EventKindE::TOURNAMENT;
        ui.text( above ? std::string( TextFormat( L( "%s  ·  +%d Tour-Punkte", "%s  ·  +%d tour points" ), res.m_title.c_str(), res.m_points ) ) : res.m_title,
                 W * 0.5f, S( 86 ), S( 24 ), { 255, 250, 235, 235 }, AlignE::CENTER );
        const Rectangle p = { x0, S( 124 ), cw, H - S( 260 ) };
        ui.panel( p, Paper );
        float y = p.y + S( 24 );
        const float lx = p.x + S( 30 ), lw = p.width * 0.48f - S( 40 );
        if ( res.m_kind == EventKindE::TOURNAMENT && res.m_board.size() >= 3 )
        {
            // The podium: second, first, third.
            const float bw = S( 120 ), base = y + S( 170 ), cx = lx + lw * 0.5f;
            const struct
            {
                int   m_place;
                float m_dx, m_h;
                Color m_c;
            } steps[3] = { { 2, -bw, S( 70 ), { 200, 204, 212, 255 } }, { 1, 0.0f, S( 100 ), { 246, 196, 90, 255 } }, { 3, bw, S( 46 ), { 214, 160, 110, 255 } } };
            for ( const auto &s : steps )
            {
                const Rectangle b = { cx + s.m_dx - bw * 0.5f + S( 4 ), base - s.m_h, bw - S( 8 ), s.m_h };
                DrawRectangleRounded( b, 0.12f, 6, s.m_c );
                ui.text( TextFormat( "%d", s.m_place ), b.x + b.width * 0.5f, b.y + S( 8 ), S( 30 ), White, AlignE::CENTER, false );
                // A shared second place pushes the next one down: the third step shows whoever comes next.
                int place = s.m_place;
                if ( s.m_place == 3 )
                {
                    place = 999;
                    for ( const LeaderRowS &row : res.m_board )
                        if ( row.m_pos >= 3 ) place = std::min( place, row.m_pos );
                }
                std::string names;
                for ( const LeaderRowS &row : res.m_board )
                    if ( row.m_pos == place ) names += ( names.empty() ? "" : " · " ) + row.m_name;
                if ( names.empty() ) continue;
                const float nw = ui.width( names, S( 20 ) );
                ui.text( names, b.x + b.width * 0.5f, b.y - S( 30 ), nw > bw + S( 20 ) ? S( 18 ) : S( 20 ), Ink, AlignE::CENTER, false );
            }
            y = base + S( 20 );
            drawLeaderboard( ui, { p.x + p.width * 0.52f, p.y + S( 22 ), p.width * 0.48f - S( 30 ), p.height - S( 44 ) }, res.m_board,
                             std::max( 4, static_cast<int>( ( p.height - S( 70 ) ) / S( 34 ) ) ) );
        }
        else if ( res.m_kind == EventKindE::MATCH )
        {
            const std::string rn = rivalName( std::max( 0, res.m_rival ) );
            ui.text( matchResultText( res.m_match ), lx + lw * 0.5f, y + S( 10 ), S( 64 ), res.m_match.m_up > 0 ? Leaf : Ink, AlignE::CENTER, false );
            y += S( 100 );
            const float rx = p.x + p.width * 0.52f;
            float       ry = p.y + S( 30 );
            ui.text( L( "Loch für Loch", "Hole by hole" ), rx, ry, S( 20 ), Soft, AlignE::LEFT, false );
            ry += S( 40 );
            // The rival's holes in their shirt colour, unless it is too close to the green of the player's holes.
            const Color shirt = rival( std::max( 0, res.m_rival ) ).m_shirt;
            const int   near = std::abs( shirt.r - Leaf.r ) + std::abs( shirt.g - Leaf.g ) + std::abs( shirt.b - Leaf.b );
            const Color rc = near < 150 ? Color{ 214, 120, 80, 255 } : shirt;
            const float cell = std::min( S( 34 ), ( p.x + p.width - S( 30 ) - rx ) / std::max( 1, res.m_match.m_total ) );
            for ( int i = 0; i < res.m_match.m_total; ++i )
            {
                const Vector2 c = { rx + cell * ( i + 0.5f ), ry + S( 30 ) };
                ui.text( TextFormat( "%d", i + 1 ), c.x, ry, S( 18 ), Soft, AlignE::CENTER, false );
                if ( i >= static_cast<int>( res.m_match.m_results.size() ) )
                    DrawCircleLinesV( c, cell * 0.3f, { 190, 178, 160, 255 } );
                else
                {
                    const int v = res.m_match.m_results[i];
                    DrawCircleV( c, cell * 0.33f, v > 0 ? Leaf : v < 0 ? rc : Color{ 226, 212, 180, 255 } );
                }
            }
            ry += S( 70 );
            auto holes = []( int n ) { return n == 1 ? std::string( L( "1 Loch", "1 hole" ) ) : std::string( TextFormat( L( "%d Löcher", "%d holes" ), n ) ); };
            ui.text( TextFormat( L( "Du hast %s gewonnen", "You won %s" ), holes( res.m_match.m_wonA ).c_str() ), rx, ry, S( 24 ), Ink, AlignE::LEFT, false );
            ry += S( 36 );
            ui.text( TextFormat( L( "%s hat %s gewonnen", "%s won %s" ), rn.c_str(), holes( res.m_match.m_wonB ).c_str() ), rx, ry, S( 24 ), Ink, AlignE::LEFT, false );
            ry += S( 36 );
            ui.text( TextFormat( L( "Geteilt: %d", "Halved: %d" ), res.m_match.m_played - res.m_match.m_wonA - res.m_match.m_wonB ), rx, ry, S( 24 ), Ink, AlignE::LEFT, false );
            ry += S( 36 );
            if ( res.m_match.m_played < res.m_match.m_total )
                ui.text( TextFormat( L( "Entschieden nach Loch %d", "Decided after hole %d" ), res.m_match.m_played ), rx, ry, S( 21 ), Soft, AlignE::LEFT, false );
        }
        for ( const std::string &l : res.m_lines )
        {
            if ( y > p.y + p.height - S( 40 ) ) break;
            y = lines( l, lx, y, lw, S( 21 ), Soft ) + S( 4 );
        }
        if ( res.m_sayer >= 0 && !res.m_says.empty() )
        {
            // A rival has something to say about it: their portrait beside the words.
            const float              rim = S( 27 ), tx = lx + 2.0f * rim + S( 16 );
            const float              below = above ? S( 34 ) * static_cast<float>( res.m_unlocks.size() ) : S( 44 );   // what still comes
            float                    size = S( 21 ), step = 0.0f, high = 0.0f;
            std::vector<std::string> said;
            y += S( 6 );
            for ( ; size >= S( 18 ); size -= S( 1 ) )
            {
                said = wrap( ui, res.m_says, size, lx + lw - tx );
                step = size * 1.28f, high = std::max( 2.0f * rim, step * static_cast<float>( said.size() ) );
                if ( y + high < p.y + p.height - S( 12 ) - below ) break;
            }
            if ( size >= S( 18 ) )
            {
                storyPortrait( { lx + rim, y + high * 0.5f }, rim, res.m_sayer );
                float ty = y + ( high - step * static_cast<float>( said.size() ) ) * 0.5f;
                for ( const std::string &l : said )
                {
                    ui.text( l, tx, ty, size, Ink, AlignE::LEFT, false );
                    ty += step;
                }
                y += high + S( 8 );
            }
        }
        if ( res.m_career >= 0 )
        {
            y += S( 6 );
            if ( !above )
            {
                ui.text( TextFormat( L( "+%d Tour-Punkte", "+%d tour points" ), res.m_points ), lx, y, S( 24 ), Leaf, AlignE::LEFT, false );
                y += S( 34 );
            }
            for ( const UnlockS &u : res.m_unlocks )
            {
                if ( y > p.y + p.height - S( 30 ) ) break;
                DrawCircleV( { lx + S( 8 ), y + S( 12 ) }, S( 7 ), Sun );
                ui.text( TextFormat( L( "Neu: %s", "New: %s" ), L( u.m_nameDe.c_str(), u.m_nameEn.c_str() ) ), lx + S( 24 ), y, S( 21 ), Ink, AlignE::LEFT, false );
                y += S( 30 );
            }
        }
        listDraw( env, rs, area, rowHeight() );
        break;
    }
    case PageE::TRAINING:
    {
        veil( 0.15f );
        listDraw( env, rs, area, rowHeight() );
        ui.panel( side, Paper );
        float       y = side.y + S( 22 );
        const float x = side.x + S( 28 ), w = side.width - S( 56 );
        ui.text( L( "Training", "Training" ), x, y, S( 40 ), Ink, AlignE::LEFT, false );
        y += S( 60 );
        y = lines( L( "Ganz in Ruhe üben: Ziele auf der Range, Putts in Serie, Annäherungen an die Fahne. Dazu kleine Herausforderungen und jeden Tag ein anderes Loch als Tagesrunde.",
                      "Practise at your own pace: targets on the range, putts in a row, approaches to the pin. Plus little challenges and another hole every day as the daily round." ),
                   x, y, w, S( 21 ), Soft ) +
            S( 18 );
        const DailyS daily = dailyReady( todayDate() ) ? dailyOf( todayDate() ) : DailyS{};
        ui.text( L( "Tagesrunde heute", "Today's daily round" ), x, y, S( 18 ), Soft, AlignE::LEFT, false );
        y += S( 24 );
        if ( daily.m_date == 0 )
        {
            ui.text( L( "Wird gerade abgesteckt …", "Being set up …" ), x, y, S( 26 ), Ink, AlignE::LEFT, false );
            hintAt( selRow ? selRow->m_hint : "" );
            break;
        }
        const HoleSpecS h = dailyHole( daily );
        ui.text( TextFormat( L( "%s, Loch %d", "%s, hole %d" ), courseName( course( daily.m_course ) ), daily.m_hole + 1 ), x, y, S( 26 ), Ink, AlignE::LEFT, false );
        y += S( 34 );
        ui.text( TextFormat( "%s · Par %d · %.0f m", holeName( h ), h.m_par, holeLength( h ) ), x, y, S( 21 ), Soft, AlignE::LEFT, false );
        hintAt( selRow ? selRow->m_hint : "" );
        break;
    }
    case PageE::TRAINING_DONE:
    {
        veil( 0.3f );
        const EventResultS &res = eventResult();
        const DrillSessionS &d = res.m_drill;
        title( drillName( d.m_drill ), S( 40 ) );
        const Rectangle p = { W * 0.5f - S( 420 ), S( 120 ), S( 840 ), std::min( H - S( 310 ), S( 400 ) ) };
        ui.panel( p, Paper );
        const float x = p.x + S( 36 );
        float       y = p.y + S( 26 );
        std::string big;
        switch ( d.m_drill )
        {
        case DrillE::PUTTING: big = TextFormat( L( "%d von %d eingelocht", "%d of %d holed" ), d.m_score, d.m_balls ); break;
        case DrillE::LONGEST: big = TextFormat( L( "Weitester Drive: %d m", "Longest drive: %d m" ), d.m_score ); break;
        default: big = TextFormat( L( "%d Punkte", "%d points" ), d.m_score ); break;
        }
        ui.text( big, x, y, S( 44 ), Ink, AlignE::LEFT, false );
        y += S( 66 );
        if ( d.m_drill == DrillE::PUTTING )
        {
            ui.text( TextFormat( L( "Längste Serie: %d", "Longest streak: %d" ), d.m_bestStreak ), x, y, S( 24 ), Soft, AlignE::LEFT, false );
            y += S( 40 );
        }
        if ( res.m_record )
        {
            ui.text( L( "Neuer Rekord – wunderbar!", "A new record – wonderful!" ), x, y, S( 26 ), Leaf, AlignE::LEFT, false );
            y += S( 42 );
        }
        for ( size_t i = 0; i < res.m_lines.size(); ++i ) y = lines( res.m_lines[i], x, y, S( 440 ), S( 21 ), Soft ) + S( 4 );
        if ( d.m_drill != DrillE::DAILY )
        {
            y = lines( drillRecordText( st, d.m_drill, d.m_course ), x, y + S( 8 ), S( 440 ), S( 21 ), Soft ) + S( 18 );
            y = lines( drillLine( d.m_drill ), x, y, S( 420 ), S( 20 ), Soft ) + S( 8 );
            if ( d.m_drill == DrillE::RANGE || d.m_drill == DrillE::APPROACH || d.m_drill == DrillE::NEAREST )
                lines( d.m_drill == DrillE::RANGE ? L( "Im inneren Ring 10 Punkte, im Ring 6, knapp daneben 3.", "Inner ring 10 points, ring 6, just outside 3." )
                                                  : L( "Eingelocht 25, bis 1 m 10, bis 3 m 6, bis 6 m 4, bis 10 m 2, auf dem Grün 1.",
                                                       "Holed 25, within 1 m 10, 3 m 6, 6 m 4, 10 m 2, on the green 1." ),
                       x, y, S( 420 ), S( 20 ), Soft );
        }
        // The balls as a row of little bars (their points or metres).
        if ( !d.m_shots.empty() && d.m_drill != DrillE::DAILY )
        {
            const float bx = p.x + p.width - S( 330 ), by = p.y + S( 300 ), bw = S( 290 );
            const float cell = bw / std::max<size_t>( 1, d.m_shots.size() );
            float       top = 1.0f;
            for ( const DrillShotS &s : d.m_shots ) top = std::max( top, static_cast<float>( d.m_drill == DrillE::PUTTING ? 1 : s.m_points ) );
            ui.text( L( "Ball für Ball", "Ball by ball" ), bx, p.y + S( 30 ), S( 18 ), Soft, AlignE::LEFT, false );
            for ( size_t i = 0; i < d.m_shots.size(); ++i )
            {
                const float v = d.m_drill == DrillE::PUTTING ? ( d.m_shots[i].m_holed ? 1.0f : 0.08f ) : std::max( 0.05f, d.m_shots[i].m_points / top );
                const float h = v * S( 240 );
                DrawRectangleRounded( { bx + cell * i + S( 3 ), by - h, cell - S( 6 ), h }, 0.3f, 4, v > 0.5f ? Leaf : Color{ 190, 210, 170, 255 } );
            }
        }
        listDraw( env, rs, area, rowHeight() );
        break;
    }
    default: break;
    }
}

}   // namespace evergreen
