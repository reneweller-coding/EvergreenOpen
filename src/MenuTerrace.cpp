/**
 * @file MenuTerrace.cpp
 * @brief The pages "Terrasse einrichten" (a place, a piece for it, turned: seen at once on the terrace, Clubhouse.h; the
 *        acorns and the squirrel) and "Begleiter" (hearts and tricks, shown by the companion itself). Both keep the list at
 *        the right and the terrace in view at the left.
 * @author Rene Weller
 */
#include "Companion.h"
#include "Friends.h"
#include "Lang.h"
#include "Menu.h"
#include "MenuUtil.h"
#include "Samples.h"
#include "Terrace.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

using namespace menu;

namespace
{

const Color Rose = { 226, 92, 96, 255 };       ///< a heart
const Color Hollow = { 222, 210, 192, 255 };   ///< a heart still to come

/** @return "1 Eichel", "12 Eicheln" */
std::string acorns( int n )
{
    return n == 1 ? L( "1 Eichel", "1 acorn" ) : TextFormat( L( "%d Eicheln", "%d acorns" ), n );
}

/**
 * @brief A small drawn acorn.
 * @param[in] x  its middle (pixels)
 * @param[in] y  its middle
 * @param[in] r  half its width
 */
void drawAcorn( float x, float y, float r )
{
    DrawEllipse( static_cast<int>( x ), static_cast<int>( y + 0.25f * r ), r * 0.78f, r * 1.05f,
                 { 196, 138, 74, 255 } );
    DrawEllipse( static_cast<int>( x - 0.25f * r ), static_cast<int>( y + 0.25f * r ), r * 0.2f, r * 0.55f,
                 { 222, 172, 108, 255 } );
    DrawCircleSector( { x, y - 0.1f * r }, r, 180.0f, 360.0f, 20, { 128, 88, 52, 255 } );
    DrawLineEx( { x, y - r }, { x + 0.2f * r, y - 1.45f * r }, std::max( 2.0f, 0.24f * r ), { 128, 88, 52, 255 } );
}

/**
 * @brief A drawn heart.
 * @param[in] x  its middle (pixels)
 * @param[in] y  its middle
 * @param[in] r  half its width
 * @param[in] c  colour
 */
void drawHeart( float x, float y, float r, Color c )
{
    const float k = 0.54f * r, top = y - 0.3f * r;
    DrawCircleV( { x - 0.47f * r, top }, k, c );
    DrawCircleV( { x + 0.47f * r, top }, k, c );
    const float   s = 0.7071f * k;   // where the straight sides leave the circles
    const Vector2 a = { x - 0.47f * r - s, top + s }, b = { x + 0.47f * r + s, top + s }, t = { x, y + 0.88f * r };
    DrawTriangle( a, t, b, c );
    DrawTriangle( { x - 0.47f * r, top }, a, b, c );
    DrawTriangle( { x - 0.47f * r, top }, b, { x + 0.47f * r, top }, c );
}

}   // namespace

Rectangle Menu::terraceListArea() const
{
    const float W = Ui::viewW(), H = Ui::viewH();
    float       cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    return touchFit( { W - S( 36 ) - S( 470 ), S( 112 ), S( 470 ), std::min( S( 9 * 44 + 28 ), H - S( 176 ) ) } );
}

TerraceShowS Menu::terraceShow( const SettingsS &st ) const
{
    TerraceShowS v;
    if ( !isOpen() ) return v;
    if ( page() == PageE::TERRACE )
    {
        v.m_place = std::clamp( m_trPlace, 0, TerracePlaces - 1 );
        if ( m_trItem >= 0 && terraceFits( m_trItem, v.m_place ) ) v.m_item = m_trItem, v.m_turn = m_trTurn;
    }
    if ( page() == PageE::COMPANIONS )
    {
        v.m_companion = std::clamp( m_mate, 0, companionCount() - 1 );
        const int trick = m_sel[static_cast<int>( PageE::COMPANIONS )] - 2;
        if ( trick >= 0 && trick < FriendHearts && trick < friendHearts( st, v.m_companion ) ) v.m_trick = trick;
    }
    return v;
}

std::vector<Menu::RowS> Menu::terraceRows( const MenuEnvS &env, MenuOutS &out )
{
    std::vector<RowS> r;
    SettingsS        &st = *env.m_settings;
    auto              add =
        [&]( const std::string &label, const std::string &value, std::function<void( int )> act, bool arrows = false )
    {
        RowS row;
        row.m_label = label;
        row.m_value = value;
        row.m_act = std::move( act );
        row.m_arrows = arrows;
        r.push_back( row );
        return static_cast<int>( r.size() ) - 1;
    };
    m_trPlace = std::clamp( m_trPlace, 0, TerracePlaces - 1 );
    const int            place = m_trPlace;
    const TerracePlaceS &spot = terracePlace( place );
    const TerraceLayoutS now = terraceLayout( st );
    if ( m_trItem >= 0 && ( !terraceFits( m_trItem, place ) || m_trItem == now.m_item[place] ) ) m_trItem = -1;
    const bool          look = m_trItem >= 0;   // only looked at so far
    const int           item = look ? m_trItem : now.m_item[place], turn = look ? m_trTurn : now.m_turn[place];
    const TerraceItemS &piece = terraceItem( item );
    const bool          none = item == static_cast<int>( TerraceItemE::NONE );

    add(
        L( "Platz", "Place" ), L( spot.m_nameDe, spot.m_nameEn ),
        [this, place]( int d )
        {
            m_trPlace = cyc( place, d, TerracePlaces );
            m_trItem = -1;   // what was only looked at goes back to the squirrel
        },
        true );
    add(
        L( "Stück", "Piece" ), L( piece.m_nameDe, piece.m_nameEn ),
        [this, &st, place, item, turn, now]( int d )
        {
            const std::vector<int> all = terraceChoices( st, place );
            const auto             it = std::find( all.begin(), all.end(), item );
            const int              next = all[static_cast<size_t>(
                cyc( it == all.end() ? 0 : static_cast<int>( it - all.begin() ), d, static_cast<int>( all.size() ) ) )];
            m_trItem = -1;
            if ( next == static_cast<int>( TerraceItemE::NONE ) || terraceOpen( st, next ) )
                terraceSet( st, place, next, turn );
            else if ( next != now.m_item[place] )
                m_trItem = next, m_trTurn = turn;
        },
        true );
    const int turns = std::max( 1, spot.m_turns );
    const int k = add(
        L( "Drehen", "Turn" ),
        none || turns < 2 ? L( "steht richtig", "just right" ) : TextFormat( "%d / %d", turn % turns + 1, turns ),
        [this, &st, place, item, turn, turns, look, none]( int d )
        {
            if ( none || turns < 2 ) return;
            const int next = cyc( turn, d, turns );
            if ( look )
                m_trTurn = next;
            else
                terraceSet( st, place, item, next );
        },
        !none && turns > 1 );
    if ( none || turns < 2 ) r[k].m_selectable = false;
    const int  have = terraceAcorns( st );
    const bool mine = none || terraceOwned( st, item );
    if ( !mine && !terraceAll( st ) && have >= piece.m_cost )
    {
        const int b = add( L( "Beim Eichhörnchen tauschen", "Trade with the squirrel" ), acorns( piece.m_cost ),
                           [this, &st, &out, place, item, turn]( int d )
                           {
                               if ( d != 0 || !terraceTrade( st, item ) ) return;
                               terraceSet( st, place, item, turn );
                               m_trItem = -1;
                               out.sound( static_cast<int>( SoundE::STICKER_STICK ) );
                           } );
        r[b].m_primary = true;
    }
    else
    {
        const int b = add( mine               ? L( "Gehört dir", "It's yours" )
                           : terraceAll( st ) ? L( "Darf hier stehen", "Free to use" )
                                              : L( "Beim Eichhörnchen", "At the squirrel's" ),
                           mine || terraceAll( st )
                               ? ""
                               : TextFormat( L( "noch %s", "%s to go" ), acorns( piece.m_cost - have ).c_str() ),
                           []( int ) {} );
        r[b].m_selectable = false;
    }
    add(
        L( "Alle Stücke sofort", "All pieces at once" ), terraceAll( st ) ? L( "an", "on" ) : L( "aus", "off" ),
        [this, &st, place, item, turn, look]( int )
        {
            setTerraceAll( st, !terraceAll( st ) );
            if ( terraceAll( st ) && look ) terraceSet( st, place, item, turn ), m_trItem = -1;
        },
        true );
    const bool back = terraceHasMine( st );
    const int  w = add( back ? L( "Wieder wie bei mir", "Back to my own" ) : L( "Wie es war", "As it was" ), "",
                        [this, &st, &out, back]( int d )
                        {
                           if ( d != 0 ) return;
                           m_trItem = -1;
                           if ( back )
                               terraceMine( st );
                           else
                               terraceReset( st );
                           out.sound( static_cast<int>( SoundE::PAGE_TURN ) );
                        } );
    if ( !back && terraceIsDefault( st ) ) r[w].m_selectable = false;
    add( L( "Begleiter & Kunststücke", "Companions & tricks" ), "",
         [this, &st]( int d )
         {
             if ( d != 0 ) return;
             m_trItem = -1;
             m_mate = companionOf(
                 st, character( std::clamp( st.m_playerChar[0], 0, std::max( 0, characterCount() - 1 ) ) ).m_id );
             push( PageE::COMPANIONS );
         } );
    const int b = add( L( "Fertig", "Done" ), "", [this]( int ) { pop(); } );
    r[b].m_center = true;
    return r;
}

void Menu::drawTerracePage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui        &ui = *env.m_ui;
    const SettingsS &st = *env.m_settings;
    const Rectangle  area = terraceListArea();
    const float      W = Ui::viewW(), H = Ui::viewH();
    float            cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    ui.text( L( "Terrasse einrichten", "Furnish the terrace" ), area.x + area.width * 0.5f, S( 44 ), S( 46 ), White,
             AlignE::CENTER );
    listDraw( env, rs, area, rowHeight() );
    // The acorns.
    const std::string have = acorns( terraceAcorns( st ) ),
                      own = TextFormat( L( "%d von %d Stücken", "%d of %d pieces" ), terraceOwnedCount( st ),
                                        TerraceItems - 1 );
    const float       pw = std::max( ui.width( have, S( 28 ) ), ui.width( own, S( 18 ) ) ) + S( 92 );
    ui.panel( { x0, S( 40 ), pw, S( 74 ) }, Paper );
    drawAcorn( x0 + S( 38 ), S( 40 ) + S( 38 ), S( 17 ) );
    ui.text( have, x0 + S( 68 ), S( 40 ) + S( 11 ), S( 28 ), Ink, AlignE::LEFT, false );
    ui.text( own, x0 + S( 68 ), S( 40 ) + S( 43 ), S( 18 ), Soft, AlignE::LEFT, false );
    // The piece.
    const TerraceShowS  v = terraceShow( st );
    const int           item = v.m_item >= 0 ? v.m_item : terraceLayout( st ).m_item[std::max( 0, v.m_place )];
    const TerraceItemS &piece = terraceItem( item );
    const float         room = area.x - S( 20 ) - x0;
    const std::string   name = L( piece.m_nameDe, piece.m_nameEn ), line = L( piece.m_lineDe, piece.m_lineEn );
    const std::string more = piece.m_companion >= 0
                                 ? TextFormat( L( "%s macht es sich darin bequem.", "%s makes itself at home in it." ),
                                               L( companionInfo( piece.m_companion ).m_nameDe,
                                                  companionInfo( piece.m_companion ).m_nameEn ) )
                             : v.m_item >= 0 ? L( "Zum Anschauen hingestellt.", "Put there to look at." )
                                             : "";
    const std::vector<std::string> text = wrap( ui, more.empty() ? line : line + " " + more, S( 20 ), room - S( 48 ) );
    const float                    ph = S( 58 ) + S( 26 ) * static_cast<float>( text.size() );
    const Rectangle                card = { x0, H - S( 60 ) - ph, room, ph };
    ui.panel( card, Paper );
    ui.text( name, card.x + S( 24 ), card.y + S( 12 ), S( 28 ), Ink, AlignE::LEFT, false );
    for ( size_t i = 0; i < text.size(); ++i )
        ui.text( text[i], card.x + S( 24 ), card.y + S( 46 ) + S( 26 ) * static_cast<float>( i ), S( 20 ), Soft,
                 AlignE::LEFT, false );
}

std::vector<Menu::RowS> Menu::companionRows( const MenuEnvS &env )
{
    std::vector<RowS> r;
    const SettingsS  &st = *env.m_settings;
    m_mate = std::clamp( m_mate, 0, companionCount() - 1 );
    const int hearts = friendHearts( st, m_mate );
    {
        RowS row;
        row.m_label = L( "Begleiter", "Companion" );
        row.m_value = L( companionInfo( m_mate ).m_nameDe, companionInfo( m_mate ).m_nameEn );
        row.m_act = [this]( int d ) { m_mate = cyc( m_mate, d, companionCount() ); };
        row.m_arrows = true;
        r.push_back( row );
        RowS head;
        head.m_label = L( "Kunststücke – auswählen und zuschauen", "Tricks – choose one and watch" );
        head.m_header = true;
        head.m_selectable = false;
        r.push_back( head );
    }
    for ( int i = 0; i < FriendHearts; ++i )
    {
        const FriendTrickS &t = friendTrick( m_mate, i );
        RowS                row;
        row.m_label = L( t.m_nameDe, t.m_nameEn );
        row.m_value = i < hearts ? "" : TextFormat( L( "mit dem %d. Herz", "with heart %d" ), i + 1 );
        row.m_chip = i < hearts ? Rose : Hollow;
        row.m_act = []( int ) {};   // choosing the row shows it
        r.push_back( row );
    }
    RowS b;
    b.m_label = L( "Zurück", "Back" );
    b.m_center = true;
    b.m_act = [this]( int ) { pop(); };
    r.push_back( b );
    return r;
}

void Menu::drawCompanionPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui        &ui = *env.m_ui;
    const SettingsS &st = *env.m_settings;
    const Rectangle  area = terraceListArea();
    const float      W = Ui::viewW(), H = Ui::viewH();
    float            cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const int             mate = std::clamp( m_mate, 0, companionCount() - 1 ), hearts = friendHearts( st, mate );
    const CompanionInfoS &info = companionInfo( mate );
    ui.text( L( "Begleiter", "Companions" ), area.x + area.width * 0.5f, S( 44 ), S( 46 ), White, AlignE::CENTER );
    listDraw( env, rs, area, rowHeight() );
    // The hearts, and how far it is to the next.
    const std::string name = L( info.m_nameDe, info.m_nameEn );
    ui.panel( { x0, S( 40 ), S( 330 ), S( 108 ) }, Paper );
    ui.text( name, x0 + S( 24 ), S( 50 ), S( 28 ), Ink, AlignE::LEFT, false );
    for ( int i = 0; i < FriendHearts; ++i )
        drawHeart( x0 + S( 42 + 44 * i ), S( 103 ), S( 16 ), i < hearts ? Rose : Hollow );
    bar( x0 + S( 24 ), S( 129 ), S( 282 ), S( 7 ), friendProgress( st, mate ), Rose );
    // The trick, or how it goes.
    const int   sel = m_sel[static_cast<int>( PageE::COMPANIONS )] - 2;
    std::string head = name,
                line = hearts >= FriendHearts
                           ? L( "Beste Freunde. Mehr Herzen gibt es gar nicht.",
                                "Best friends. There are no more hearts than these." )
                           : L( "Jedes Loch zu zweit und jedes Streicheln bringt euch näher. Weniger wird es nie.",
                                "Every hole together and every pat brings you closer. It never grows less." );
    if ( !companionUnlocked( st, mate ) )
        line = L( "Ihr habt euch noch nicht getroffen. Halte auf den Plätzen die Augen offen!",
                  "You have not met yet. Keep your eyes open on the courses!" );
    else if ( sel >= 0 && sel < FriendHearts )
    {
        const FriendTrickS &t = friendTrick( mate, sel );
        head = L( t.m_nameDe, t.m_nameEn );
        line = L( t.m_lineDe, t.m_lineEn );
        if ( sel >= hearts )
            line += std::string( " " ) +
                    TextFormat( L( "Das gibt es mit dem %d. Herz.", "You will see it with heart %d." ), sel + 1 );
    }
    const float                    room = area.x - S( 20 ) - x0;
    const std::vector<std::string> text = wrap( ui, line, S( 20 ), room - S( 48 ) );
    const float                    ph = S( 58 ) + S( 26 ) * static_cast<float>( text.size() );
    const Rectangle                card = { x0, H - S( 60 ) - ph, room, ph };
    ui.panel( card, Paper );
    ui.text( head, card.x + S( 24 ), card.y + S( 12 ), S( 28 ), Ink, AlignE::LEFT, false );
    for ( size_t i = 0; i < text.size(); ++i )
        ui.text( text[i], card.x + S( 24 ), card.y + S( 46 ) + S( 26 ) * static_cast<float>( i ), S( 20 ), Soft,
                 AlignE::LEFT, false );
}

}   // namespace evergreen
