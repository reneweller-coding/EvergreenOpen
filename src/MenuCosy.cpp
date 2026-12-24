/**
 * @file MenuCosy.cpp
 * @brief The page "Gemütlich spielen" / "Cosy play": the way to the daily round (MenuDaily.cpp), minigolf in the clubhouse garden (with the hot seat's players),
 *        the walk on a course, the target games (the course's "Triff …" and nearest to the pin on its par 3s) with
 *        their records.
 * @author Rene Weller
 */
#include "Career.h"
#include "Cosy.h"
#include "Events.h"
#include "Fishing.h"
#include "Lang.h"
#include "Menu.h"
#include "MenuUtil.h"

#include <algorithm>

namespace evergreen
{

using namespace menu;

namespace
{

/** @return the next unlocked course from c in direction d */
int nextCourse( const SettingsS &s, int c, int d )
{
    const int n = std::max( 1, courseCount() );
    for ( int k = 0; k < n; ++k )
    {
        c = cyc( c, d, n );
        if ( courseUnlocked( s, c ) ) return c;
    }
    return 0;
}

/** @return a new seed for a target game (kept in the settings like the events') */
unsigned cosySeed( SettingsS &s )
{
    const int n = menuChoice( s, "seed", 1 ) + 1;
    setMenuChoice( s, "seed", n );
    return static_cast<unsigned>( n ) * 2654435761u;
}

/** @return a counter of the settings */
int statOf( const SettingsS &s, const char *k )
{
    const auto it = s.m_stats.find( k );
    return it == s.m_stats.end() ? 0 : static_cast<int>( it->second );
}

}   // namespace

std::vector<Menu::RowS> Menu::cosyRows( const MenuEnvS &env, MenuOutS &out )
{
    std::vector<RowS> r;
    SettingsS        &st = *env.m_settings;
    auto              add = [&]( const std::string &label, const std::string &value, std::function<void( int )> act, bool arrows = false, const std::string &hint = "" )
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
    int c = std::clamp( menuChoice( st, "cosy:course", st.m_course ), 0, std::max( 0, courseCount() - 1 ) );
    if ( !courseUnlocked( st, c ) ) c = 0;

    const int today = dailyBest( st, todayDate() );
    add( L( "Tagesrunde", "Daily round" ), today > 0 ? TextFormat( L( "heute: %d Schläge", "today: %d strokes" ), today ) : L( "heute noch offen", "still open today" ),
         [this]( int d )
         {
             if ( d == 0 ) push( PageE::DAILY );
         },
         false, drillLine( DrillE::DAILY ) );
    add( L( "Geister von Freunden", "Friends' ghosts" ), "",
         [this]( int d )
         {
             if ( d == 0 ) openGhosts();
         },
         false, L( "Deine beste Runde als Datei verschicken und gegen die Bälle deiner Freunde spielen.", "Send your best round as a file and play against your friends' balls." ) );
    head( L( "Minigolf im Clubgarten", "Minigolf in the clubhouse garden" ) );
    add( L( "Spieler", "Players" ), TextFormat( "%d", std::clamp( st.m_players, 1, 4 ) ), [&st]( int d ) { st.m_players = d == 0 ? std::clamp( st.m_players, 1, 4 ) % 4 + 1 : std::clamp( st.m_players + d, 1, 4 ); }, true,
         L( "Abwechselnd an einem Gerät; die Figuren wie unter „Spielen“ gewählt.", "Taking turns on one device; the golfers as chosen under \"Play\"." ) );
    const int sel = add( L( "Minigolf spielen", "Play minigolf" ), minigolfRecordText( st ),
                         [&out, c]( int d )
                         {
                             if ( d != 0 ) return;
                             cosyRequest( CosyModeE::MINIGOLF, c );
                             out.m_event = MenuEventE::START_COSY;
                         },
                         false,
                         L( "Neun Bahnen aus Holz und Hecken: Welle, Brücke, Schnecke, Tunnel, Slalom, Rampe, Bande, Teich und die Windmühle.",
                            "Nine lanes of timber and hedges: wave, bridge, snail, tunnel, slalom, ramp, bank, pond and the windmill." ) );
    r[sel].m_primary = true;
    head( L( "Am Platz", "On the course" ) );
    add( L( "Platz", "Course" ), courseName( course( c ) ), [&st, c]( int d ) { setMenuChoice( st, "cosy:course", nextCourse( st, c, d == 0 ? 1 : d ) ); }, true,
         L( "Wo spaziert und auf Ziele gespielt wird.", "Where you walk and play the target games." ) );
    const int fish = fishFound( st );
    add( L( "Spaziergang", "A walk" ), fish > 0 ? TextFormat( L( "Am Wasser: %d von 12", "By the water: %d of 12" ), fish ) : "",
         [&out, c]( int d )
         {
             if ( d != 0 ) return;
             cosyRequest( CosyModeE::WALK, c );
             out.m_event = MenuEventE::START_COSY;
         },
         false,
         L( "Ohne Zählen über den Platz: Tiere beobachten, auf Bänken rasten, am Wasser angeln, Bälle schlagen, Fotos machen.",
            "Round the course without counting: watch the animals, rest on benches, fish by the water, hit balls, take photos." ) );
    add( targetTitle( c ), drillRecordText( st, DrillE::TARGET, c ),
         [&st, &out, c]( int d )
         {
             if ( d != 0 ) return;
             eventRequestDrill( DrillE::TARGET, c, cosySeed( st ) );
             cosySetReturn( true );
             out.m_event = MenuEventE::START_ROUND;
         },
         false, drillLine( DrillE::TARGET ) );
    add( drillName( DrillE::NEAREST ), drillRecordText( st, DrillE::NEAREST, c ),
         [&st, &out, c]( int d )
         {
             if ( d != 0 ) return;
             eventRequestDrill( DrillE::NEAREST, c, cosySeed( st ) );
             cosySetReturn( true );
             out.m_event = MenuEventE::START_ROUND;
         },
         false, drillLine( DrillE::NEAREST ) );
    const int b = add( L( "Zurück", "Back" ), "", [this]( int ) { pop(); } );
    r[b].m_center = true;
    return r;
}

Rectangle Menu::cosyListArea() const
{
    const float W = Ui::viewW(), H = Ui::viewH();
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    return touchFit( { x0, S( 40 ), S( 560 ), H - S( 120 ) } );
}

void Menu::drawCosyPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui        &ui = *env.m_ui;
    const SettingsS &st = *env.m_settings;
    const float      W = Ui::viewW(), H = Ui::viewH();
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const Rectangle  area = cosyListArea();
    const int        pgi = static_cast<int>( PageE::COSY );
    const RowS      *selRow = !rs.empty() && m_sel[pgi] < static_cast<int>( rs.size() ) ? &rs[m_sel[pgi]] : nullptr;
    veil( 0.15f );
    listDraw( env, rs, area, rowHeight() );
    const Rectangle side = { x0 + S( 580 ), area.y, cw - S( 580 ), std::min( area.height, S( 420 ) ) };
    ui.panel( side, Paper );
    float       y = side.y + S( 22 );
    const float x = side.x + S( 28 ), w = side.width - S( 56 );
    ui.text( L( "Gemütlich spielen", "Cosy play" ), x, y, S( 40 ), Ink, AlignE::LEFT, false );
    y += S( 60 );
    for ( const std::string &l : wrap( ui, L( "Zwischen den Runden: Minigolf im Garten hinter dem Clubhaus, ein Spaziergang mit dem Begleiter, kleine Zielspiele für zwischendurch.",
                                              "Between the rounds: minigolf in the garden behind the clubhouse, a walk with your companion, little target games for in between." ),
                                       S( 21 ), w ) )
    {
        ui.text( l, x, y, S( 21 ), Soft, AlignE::LEFT, false );
        y += S( 28 );
    }
    y += S( 16 );
    const int rounds = statOf( st, "mini:rounds" ), aces = statOf( st, "mini:aces" );
    if ( rounds > 0 )
    {
        ui.text( TextFormat( L( "Minigolf: %d Runden gespielt", "Minigolf: %d rounds played" ), rounds ), x, y, S( 21 ), Ink, AlignE::LEFT, false );
        y += S( 30 );
        if ( aces > 0 ) ui.text( TextFormat( L( "Asse auf den Bahnen: %d", "Holes in one on the lanes: %d" ), aces ), x, y, S( 21 ), Leaf, AlignE::LEFT, false );
    }
    if ( selRow && !selRow->m_hint.empty() ) ui.text( selRow->m_hint, W * 0.5f, H - S( 70 ), S( 21 ), { 255, 252, 240, 245 }, AlignE::CENTER, false );
}

}   // namespace evergreen
