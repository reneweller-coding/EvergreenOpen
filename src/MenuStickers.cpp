/**
 * @file MenuStickers.cpp
 * @brief The album's sticker book (the album's first tab): a spiral-bound book with a page per course and three of
 *        moments, the stickers drawn in code, new ones peeled off their sheet and pressed onto their place with a
 *        sound, the page turned with left and right (past the last page the achievements, before the first the
 *        records), the rewards' page at the end. And the clubhouse's notice board up close (PageE::CLUBHOUSE).
 * @author Rene Weller
 */
#include "Menu.h"

#include "Achievements.h"
#include "Audio.h"
#include "Clubhouse.h"
#include "Course.h"
#include "CritterAlbum.h"
#include "Fishing.h"
#include "Lang.h"
#include "MenuUtil.h"
#include "StickerArt.h"
#include "Stats.h"
#include "Stickers.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

using namespace menu;

namespace
{

constexpr float FlipTime = 0.34f;      ///< a page turned (s)
constexpr float PeelTime = 0.45f;      ///< a sticker peeled off its sheet (s)
constexpr float PressAt = 1.0f;        ///< ... pressed onto its place (s into its arrival)
constexpr float ArriveTime = 1.55f;    ///< ... and settled
constexpr int   MaxAnimated = 4;       ///< at most this many arrive one by one on a page; more are stuck at once

/** @return 0..1 eased in and out */
float ease( float t )
{
    t = std::clamp( t, 0.0f, 1.0f );
    return t * t * ( 3.0f - 2.0f * t );
}

/** @return a sticker's little tilt on its page (the same each time) */
float tiltOf( const std::string &id )
{
    unsigned h = 2166136261u;
    for ( char ch : id ) h = ( h ^ static_cast<unsigned char>( ch ) ) * 16777619u;
    return ( static_cast<float>( h % 1000u ) / 1000.0f - 0.5f ) * 0.22f;
}

/** @return the rewards' list on their page */
Rectangle rewardsList( Rectangle page )
{
    return { page.x + S( 40 ), page.y + S( 90 ), page.width - S( 50 ), page.height - S( 130 ) };
}

/** @return the sticker sheet's place on the page (the new stickers wait there) */
Vector2 sheetAt( Rectangle page )
{
    return { page.x + page.width - S( 86 ), page.y + page.height - S( 70 ) };
}

}   // namespace

void Menu::openStickerBook( const SettingsS &st, int page )
{
    m_tab = 0;
    const int n = stickerPageCount();
    if ( page < 0 )
    {
        page = -1;
        for ( int p = 0; p < n && page < 0; ++p )
            if ( !stickerPageArrivals( p ).empty() ) page = p;
        if ( page < 0 ) page = std::max( 0, stickerPageIndex( "page:" + course( st.m_course ).m_id ) );
    }
    m_book = std::clamp( page, 0, n );
    m_bookSel = 0;
    m_flip = 99.0f;
    m_fullAge = 99.0f;
    bookArrivals();
}

void Menu::bookArrivals()
{
    m_arrivals.clear();
    m_arriving = -1;
    m_arriveT = 0.0f;
    if ( m_book >= stickerPageCount() ) return;
    const std::vector<int> a = stickerPageArrivals( m_book );
    const StickerPageS    &pg = stickerPage( m_book );
    for ( size_t i = 0; i < a.size(); ++i )
    {
        if ( i < static_cast<size_t>( MaxAnimated ) ) m_arrivals.push_back( a[i] );
        else stickerMarkStuck( pg.m_stickers[static_cast<size_t>( a[i] )].m_id );   // more than a handful: the rest is already in
    }
}

void Menu::bookTurn( int dir, MenuOutS &out )
{
    // Whatever was still arriving is in when the page is turned.
    if ( m_book < stickerPageCount() )
    {
        const StickerPageS &pg = stickerPage( m_book );
        if ( m_arriving >= 0 ) stickerMarkStuck( pg.m_stickers[static_cast<size_t>( m_arriving )].m_id );
        for ( int s : m_arrivals ) stickerMarkStuck( pg.m_stickers[static_cast<size_t>( s )].m_id );
    }
    const int n = stickerPageCount();
    const int to = m_book + dir;
    out.sound( static_cast<int>( SoundE::PAGE_TURN ) );
    if ( to < 0 || to > n )
    {
        // Past the end: the album's other tabs (the achievements after the rewards, the records before the first page).
        m_tab = to < 0 ? 2 : 1;
        m_sel[static_cast<int>( PageE::ALBUM )] = 0;
        m_scroll[static_cast<int>( PageE::ALBUM )] = 0;
        m_arrivals.clear();
        m_arriving = -1;
        return;
    }
    m_flipFrom = m_book;
    m_book = to;
    m_flip = 0.0f;
    m_flipDir = dir;
    m_bookSel = 0;
    m_fullAge = 99.0f;
    m_sel[static_cast<int>( PageE::ALBUM )] = 0;
    m_scroll[static_cast<int>( PageE::ALBUM )] = 0;
    bookArrivals();
}

Rectangle Menu::bookPageRect() const
{
    const float W = Ui::viewW(), H = Ui::viewH();
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const float left = S( 26 );   // (the touch layer's Back button: pageSpan() keeps x0 right of it)
    return { x0 + left, S( 100 ), cw * 0.6f - left, H - S( 176 ) };
}

Vector2 Menu::bookSlot( int slot, int count, float *radius ) const
{
    const Rectangle r = bookPageRect();
    const int       cols = count <= 4 ? std::max( 1, count ) : count <= 6 ? 3 : count <= 9 ? 3 : 4;
    const int       rows = ( count + cols - 1 ) / std::max( 1, cols );
    const float     top = r.y + S( 96 ), bottom = r.y + r.height - S( 40 );
    const float     cellW = ( r.width - S( 70 ) ) / cols, cellH = ( bottom - top ) / std::max( 1, rows );
    const int       c = slot % cols, row = slot / cols;
    // A row with fewer stickers is centred.
    const int   inRow = std::min( cols, count - row * cols );
    const float x = r.x + S( 50 ) + ( c + 0.5f + ( cols - inRow ) * 0.5f ) * cellW;
    if ( radius ) *radius = std::min( cellW * 0.36f, cellH * 0.34f );
    return { x, top + ( row + 0.42f ) * cellH };
}

void Menu::bookUpdate( const MenuEnvS &env, MenuOutS &out )
{
    const float   dt = 1.0f / 60.0f;
    const InputS &in = *env.m_in;
    m_touchUi = env.m_touch;
    const int     n = stickerPageCount();
    m_bookTime += dt;
    m_flip += dt;
    m_fullAge += dt;
    // The arrivals: one after the other once the page lies still.
    if ( m_book < n )
    {
        const StickerPageS &pg = stickerPage( m_book );
        if ( m_arriving < 0 && !m_arrivals.empty() && m_flip > FlipTime + 0.25f && m_arriveT <= 0.0f )
        {
            m_arriving = m_arrivals.front();
            m_arrivals.erase( m_arrivals.begin() );
            m_arriveT = 0.0f;
            m_peeled = m_stuck = false;
            m_bookSel = m_arriving;
        }
        if ( m_arriving >= 0 )
        {
            if ( !m_peeled ) out.sound( static_cast<int>( SoundE::STICKER_PEEL ) ), m_peeled = true;
            m_arriveT += dt;
            if ( m_arriveT >= PressAt && !m_stuck )
            {
                m_stuck = true;
                out.sound( static_cast<int>( SoundE::STICKER_STICK ) );
                stickerMarkStuck( pg.m_stickers[static_cast<size_t>( m_arriving )].m_id );
                if ( stickerPageComplete( m_book ) && m_arrivals.empty() )
                {
                    m_fullAge = 0.0f;
                    out.sound( static_cast<int>( SoundE::TOAST ) );
                }
            }
            if ( m_arriveT >= ArriveTime ) m_arriving = -1, m_arriveT = -0.25f;   // a breath before the next
        }
        else if ( m_arriveT < 0.0f )
            m_arriveT = std::min( 0.0f, m_arriveT + dt );
    }
    if ( in.pressed( ActionE::AIM_LEFT ) )
    {
        bookTurn( -1, out );
        return;
    }
    if ( in.pressed( ActionE::AIM_RIGHT ) )
    {
        bookTurn( 1, out );
        return;
    }
    const Rectangle page = bookPageRect();
    const Vector2   mp = Ui::mouse();
    const bool      click = IsMouseButtonPressed( MOUSE_BUTTON_LEFT );
    // The page's corners turn it (mouse, touch).
    if ( click && CheckCollisionPointRec( mp, { page.x - S( 26 ), page.y + page.height - S( 64 ), S( 90 ), S( 64 ) } ) )
    {
        bookTurn( -1, out );
        return;
    }
    if ( click && CheckCollisionPointRec( mp, { page.x + page.width - S( 64 ), page.y + page.height - S( 64 ), S( 64 ), S( 64 ) } ) && m_arrivals.empty() &&
         m_arriving < 0 )
    {
        bookTurn( 1, out );
        return;
    }
    if ( m_book >= n )
    {
        // The rewards' page: a list (the golden trail's switch on it).
        std::vector<RowS> rs = rows( env, out );
        for ( RowS &r : rs ) r.m_arrows = false;   // left and right turn the page here
        if ( !rs.empty() ) listUpdate( env, rs, rewardsList( page ), rowHeight(), out );
        return;
    }
    const int count = static_cast<int>( stickerPage( m_book ).m_stickers.size() );
    if ( count == 0 ) return;
    if ( in.pressed( ActionE::CLUB_UP ) ) m_bookSel = cyc( m_bookSel, -1, count ), out.m_moved = true;
    if ( in.pressed( ActionE::CLUB_DOWN ) ) m_bookSel = cyc( m_bookSel, 1, count ), out.m_moved = true;
    const bool moved = std::fabs( mp.x - m_mouse.x ) + std::fabs( mp.y - m_mouse.y ) > 1.0f;
    m_mouse = mp;
    for ( int i = 0; i < count; ++i )
    {
        float         r = 0.0f;
        const Vector2 c = bookSlot( i, count, &r );
        if ( ( moved || click ) && CheckCollisionPointCircle( mp, c, r * 1.1f ) && m_bookSel != i ) m_bookSel = i, out.m_moved = true;
    }
    m_bookSel = std::clamp( m_bookSel, 0, count - 1 );
}

void Menu::drawBook( const MenuEnvS &env )
{
    m_touchUi = env.m_touch;
    const Ui       &ui = *env.m_ui;
    const float     W = Ui::viewW();
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const Rectangle page = bookPageRect();
    const int       n = stickerPageCount();
    const Color     line = { 186, 200, 214, 120 };

    // One page of the book: paper, rules, the spiral, the title, the stickers.
    auto drawOne = [&]( int pi, bool live )
    {
        const bool  rewards = pi >= n;
        const Color paper = rewards ? Color{ 252, 246, 232, 255 } : stickerPage( pi ).m_paper;
        DrawRectangleRounded( page, 0.03f, 6, paper );
        for ( float y = page.y + S( 92 ); y < page.y + page.height - S( 14 ); y += S( 30 ) )
            DrawLineEx( { page.x + S( 34 ), y }, { page.x + page.width - S( 16 ), y }, S( 1 ), line );
        DrawLineEx( { page.x + S( 46 ), page.y + S( 8 ) }, { page.x + S( 46 ), page.y + page.height - S( 8 ) }, S( 1.5f ), { 230, 150, 150, 120 } );
        if ( rewards )
        {
            ui.text( L( "Belohnungen", "Rewards" ), page.x + S( 64 ), page.y + S( 22 ), S( 40 ), Ink, AlignE::LEFT, false );
            ui.text( L( "Volle Seiten schalten sie frei", "Full pages unlock them" ), page.x + S( 66 ), page.y + S( 66 ), S( 18 ), Soft, AlignE::LEFT, false );
            return;
        }
        const StickerPageS &pg = stickerPage( pi );
        const int           count = static_cast<int>( pg.m_stickers.size() ), found = stickerPageFound( pi );
        ui.text( L( pg.m_nameDe.c_str(), pg.m_nameEn.c_str() ), page.x + S( 64 ), page.y + S( 20 ), S( 40 ), Ink, AlignE::LEFT, false );
        ui.text( pg.m_kind == StickerPageKindE::COURSE ? L( "Die Tiere des Platzes", "The course's animals" ) : L( "Besondere Momente", "Special moments" ),
                 page.x + S( 66 ), page.y + S( 64 ), S( 18 ), Soft, AlignE::LEFT, false );
        ui.text( TextFormat( "%d / %d", found, count ), page.x + page.width - S( 24 ), page.y + S( 28 ), S( 24 ), Soft, AlignE::RIGHT, false );
        for ( int i = 0; i < count; ++i )
        {
            const StickerS &st = pg.m_stickers[static_cast<size_t>( i )];
            float           r = 0.0f;
            const Vector2   c = bookSlot( i, count, &r );
            const bool      queued = live && std::find( m_arrivals.begin(), m_arrivals.end(), i ) != m_arrivals.end();
            const bool      flying = live && i == m_arriving;                  // drawn by its arrival below
            const bool      waiting = queued || ( flying && m_arriveT < PressAt );
            const bool      selected = live && i == m_bookSel;
            if ( selected ) DrawCircleV( c, r * 1.16f, { 140, 200, 120, 90 } );
            if ( stickerFound( st.m_id ) && !queued && !flying )
            {
                StickerLookS l;
                l.m_centre = c;
                l.m_radius = r;
                l.m_rot = tiltOf( st.m_id );
                l.m_time = m_bookTime + i * 0.7f;
                drawSticker( ui, st, l );
            }
            else if ( !( flying && m_arriveT >= PressAt ) )
                drawStickerSlot( ui, c, r, { 150, 136, 120, 255 } );
            const std::string name = stickerFound( st.m_id ) && !waiting ? L( st.m_nameDe.c_str(), st.m_nameEn.c_str() ) : "???";
            const float       size = S( 18 );
            ui.text( name, c.x, c.y + r * 1.08f, std::min( size, size * ( r * 2.6f ) / std::max( 1.0f, ui.width( name, size ) ) ), selected ? Ink : Soft,
                     AlignE::CENTER, false );
        }
        // A full page: a stamp.
        if ( stickerPageComplete( pi ) && !( live && ( m_arriving >= 0 || !m_arrivals.empty() ) ) )
        {
            const float   pop = live ? 1.0f + 0.35f * std::max( 0.0f, 1.0f - m_fullAge / 0.35f ) : 1.0f;
            const Vector2 s = { page.x + page.width - S( 128 ), page.y + S( 50 ) };
            DrawCircleV( s, S( 34 ) * pop, { 224, 86, 96, 200 } );
            DrawCircleV( s, S( 28 ) * pop, { 252, 240, 236, 230 } );
            ui.text( L( "Voll!", "Full!" ), s.x, s.y - S( 11 ) * pop, S( 22 ) * pop, { 214, 70, 84, 255 }, AlignE::CENTER, false );
        }
    };

    // The cover behind, the spiral on the left.
    DrawRectangleRounded( { page.x - S( 14 ), page.y - S( 10 ), page.width + S( 26 ), page.height + S( 22 ) }, 0.04f, 6, { 70, 112, 84, 255 } );
    DrawRectangleRounded( { page.x - S( 8 ), page.y - S( 4 ), page.width + S( 14 ), page.height + S( 10 ) }, 0.04f, 6, { 236, 228, 210, 255 } );
    // The page turned: the old one folds away towards the spine (forwards) or the new one opens over it (backwards).
    const float e = ease( m_flip / FlipTime );
    if ( m_flip < FlipTime )
    {
        const InsetS in = Ui::inset();
        const int    under = m_flipDir > 0 ? m_book : m_flipFrom, over = m_flipDir > 0 ? m_flipFrom : m_book;
        const float  w = page.width * ( m_flipDir > 0 ? 1.0f - e : e );
        drawOne( under, under == m_book );
        BeginScissorMode( static_cast<int>( page.x + in.m_left ), static_cast<int>( page.y + in.m_top - S( 4 ) ), static_cast<int>( w ), static_cast<int>( page.height + S( 8 ) ) );
        drawOne( over, over == m_book );
        EndScissorMode();
        DrawRectangleGradientH( static_cast<int>( page.x + w - S( 18 ) ), static_cast<int>( page.y ), static_cast<int>( S( 18 ) ), static_cast<int>( page.height ), { 0, 0, 0, 0 },
                                { 0, 0, 0, 60 } );
    }
    else
        drawOne( m_book, true );
    for ( float y = page.y + S( 20 ); y < page.y + page.height - S( 10 ); y += S( 34 ) )
    {
        DrawCircleV( { page.x + S( 6 ), y }, S( 6 ), { 60, 60, 66, 255 } );
        DrawRing( { page.x - S( 4 ), y }, S( 7 ), S( 10 ), 90.0f, 270.0f, 10, { 170, 170, 180, 255 } );
    }
    // The page's corners and its number.
    ui.text( TextFormat( L( "Seite %d / %d", "Page %d / %d" ), m_book + 1, n + 1 ), page.x + page.width * 0.5f, page.y + page.height - S( 30 ), S( 18 ), Soft, AlignE::CENTER,
             false );
    const Color corner = { 120, 108, 96, 200 };
    DrawTriangle( { page.x + S( 30 ), page.y + page.height - S( 22 ) }, { page.x + S( 44 ), page.y + page.height - S( 12 ) },
                  { page.x + S( 44 ), page.y + page.height - S( 32 ) }, corner );
    DrawTriangle( { page.x + page.width - S( 18 ), page.y + page.height - S( 22 ) }, { page.x + page.width - S( 32 ), page.y + page.height - S( 32 ) },
                  { page.x + page.width - S( 32 ), page.y + page.height - S( 12 ) }, corner );

    // The side: the selected sticker up close, or the reward's story.
    const Rectangle side = { x0 + cw * 0.6f + S( 18 ), page.y - S( 10 ), cw * 0.4f - S( 18 ), page.height + S( 22 ) };
    if ( m_book >= n )
    {
        // The rewards' page is a list (its rows come from rewardRows()).
        MenuOutS          dummy;
        std::vector<RowS> rs = rows( env, dummy );
        for ( RowS &r : rs ) r.m_arrows = false;
        const Rectangle   list = rewardsList( page );
        if ( m_flip >= FlipTime ) listDraw( env, rs, list, rowHeight() );
        ui.panel( side, Paper );
        const int sel = m_sel[static_cast<int>( PageE::ALBUM )];
        if ( sel >= 0 && sel < static_cast<int>( rs.size() ) ) drawRewardSide( env, side, rs[static_cast<size_t>( sel )].m_id );
        return;
    }
    ui.panel( side, Paper );
    const StickerPageS &pg = stickerPage( m_book );
    if ( pg.m_stickers.empty() ) return;
    const int       si = std::clamp( m_bookSel, 0, static_cast<int>( pg.m_stickers.size() ) - 1 );
    const StickerS &st = pg.m_stickers[static_cast<size_t>( si )];
    const bool      fresh = si == m_arriving;   // shown at once, marked new
    const bool      arrived = stickerFound( st.m_id ) && std::find( m_arrivals.begin(), m_arrivals.end(), si ) == m_arrivals.end();
    float           y = side.y + S( 24 );
    const Vector2   big = { side.x + side.width * 0.5f, y + S( 74 ) };
    if ( arrived )
    {
        StickerLookS l;
        l.m_centre = big;
        l.m_radius = S( 72 );
        l.m_rot = tiltOf( st.m_id ) * 0.5f;
        l.m_time = m_bookTime;
        drawSticker( ui, st, l );
    }
    else
        drawStickerSlot( ui, big, S( 72 ), { 150, 136, 120, 255 } );
    if ( fresh )
    {
        const Vector2 tag = { big.x + S( 70 ), big.y - S( 56 ) };
        DrawCircleV( tag, S( 26 ), { 232, 90, 110, 255 } );
        ui.text( L( "Neu!", "New!" ), tag.x, tag.y - S( 10 ), S( 20 ), WHITE, AlignE::CENTER, false );
    }
    y += S( 164 );
    ui.text( arrived ? L( st.m_nameDe.c_str(), st.m_nameEn.c_str() ) : "???", side.x + side.width * 0.5f, y, S( 34 ), Ink, AlignE::CENTER, false );
    y += S( 50 );
    std::string about;
    if ( arrived ) about = L( st.m_howDe.c_str(), st.m_howEn.c_str() );
    else if ( pg.m_kind == StickerPageKindE::MOMENTS ) about = std::string( L( "Noch offen: ", "Still to come: " ) ) + L( st.m_howDe.c_str(), st.m_howEn.c_str() );
    else about = TextFormat( L( "Noch nicht entdeckt – halte auf %s die Augen offen!", "Not found yet – keep your eyes open on %s!" ), courseName( course( pg.m_course ) ) );
    for ( const std::string &l : wrap( ui, about, S( 21 ), side.width - S( 48 ) ) )
    {
        ui.text( l, side.x + S( 24 ), y, S( 21 ), Soft, AlignE::LEFT, false );
        y += S( 28 );
    }
    if ( const SettingsS *book = achievementsSettings(); arrived && book )
        if ( const std::string caught = fishBookLine( st.m_id, *book ); !caught.empty() ) ui.text( caught, side.x + S( 24 ), y + S( 8 ), S( 21 ), Leaf, AlignE::LEFT, false );
    // The page's reward at the bottom of the side.
    if ( pg.m_reward >= 0 )
    {
        const float         by = side.y + side.height - S( 118 );
        const AlbumRewardS &rw = albumReward( pg.m_reward );
        const bool          earned = albumRewardEarned( pg.m_reward );
        DrawLineEx( { side.x + S( 20 ), by - S( 10 ) }, { side.x + side.width - S( 20 ), by - S( 10 ) }, S( 1.5f ), { 226, 216, 198, 255 } );
        ui.text( L( "Volle Seite:", "A full page:" ), side.x + S( 24 ), by, S( 18 ), Soft, AlignE::LEFT, false );
        ui.text( L( rw.m_nameDe, rw.m_nameEn ), side.x + S( 24 ), by + S( 24 ), S( 26 ), earned ? Color{ 180, 130, 40, 255 } : Ink, AlignE::LEFT, false );
        const int found = stickerPageFound( m_book ), count = static_cast<int>( pg.m_stickers.size() );
        bar( side.x + S( 24 ), by + S( 64 ), side.width - S( 48 ), S( 10 ), count > 0 ? static_cast<float>( found ) / count : 0.0f, earned ? Sun : Leaf );
        ui.text( earned ? L( "verdient – schön!", "earned – lovely!" ) : TextFormat( L( "noch %d Sticker", "%d stickers to go" ), count - found ), side.x + S( 24 ),
                 by + S( 80 ), S( 18 ), earned ? Leaf : Soft, AlignE::LEFT, false );
    }

    // The arriving sticker over everything: peeled off the sheet, carried over, pressed onto its place.
    if ( m_flip >= FlipTime )
    {
        const Vector2 sheet = sheetAt( page );
        if ( !m_arrivals.empty() || m_arriving >= 0 )
        {
            // The sheet: a silvery backing with the waiting stickers' outlines.
            DrawRectangleRounded( { sheet.x - S( 58 ), sheet.y - S( 46 ), S( 116 ), S( 92 ) }, 0.18f, 6, { 236, 236, 240, 245 } );
            DrawRectangleRoundedLines( { sheet.x - S( 58 ), sheet.y - S( 46 ), S( 116 ), S( 92 ) }, 0.18f, 6, { 190, 190, 200, 255 } );
            for ( size_t k = 0; k < m_arrivals.size() && k < 3; ++k )
            {
                StickerLookS l;
                l.m_centre = { sheet.x - S( 24 ) + S( 24 ) * static_cast<float>( k ), sheet.y + S( 12 ) };
                l.m_radius = S( 20 );
                l.m_rot = tiltOf( pg.m_stickers[static_cast<size_t>( m_arrivals[k] )].m_id );
                drawSticker( ui, pg.m_stickers[static_cast<size_t>( m_arrivals[k] )], l );
            }
        }
        if ( m_arriving >= 0 )
        {
            const StickerS &a = pg.m_stickers[static_cast<size_t>( m_arriving )];
            float           r = 0.0f;
            const Vector2   to = bookSlot( m_arriving, static_cast<int>( pg.m_stickers.size() ), &r );
            const float     t = std::max( 0.0f, m_arriveT );
            StickerLookS    l;
            l.m_time = m_bookTime;
            if ( t < PeelTime )
            {
                const float k = t / PeelTime;
                l.m_centre = { sheet.x, sheet.y - S( 6 ) * k };
                l.m_radius = r * ( 0.8f + 0.2f * k );
                l.m_peel = std::sin( k * Pi ) * 0.55f + k * 0.1f;
                l.m_lift = 0.3f * k;
                l.m_rot = -0.15f * k;
            }
            else if ( t < PressAt )
            {
                const float   k = ease( ( t - PeelTime ) / ( PressAt - PeelTime ) );
                const Vector2 mid = { ( sheet.x + to.x ) * 0.5f, std::min( sheet.y, to.y ) - S( 90 ) };
                // Along a little arc (a quadratic curve through mid).
                const float u = 1.0f - k;
                l.m_centre = { u * u * sheet.x + 2.0f * u * k * mid.x + k * k * to.x, u * u * sheet.y + 2.0f * u * k * mid.y + k * k * to.y };
                l.m_radius = r * ( 1.0f + 0.25f * std::sin( k * Pi ) + 0.0f * k );
                l.m_lift = 1.0f - 0.4f * k;
                l.m_rot = -0.15f * u + tiltOf( a.m_id ) * k + 0.12f * std::sin( k * Pi * 2.0f );
            }
            else
            {
                const float k = std::clamp( ( t - PressAt ) / 0.22f, 0.0f, 1.0f );
                l.m_centre = to;
                l.m_radius = r * ( 1.0f - 0.08f * std::sin( k * Pi ) );
                l.m_lift = std::max( 0.0f, 0.6f * ( 1.0f - k * 2.0f ) );
                l.m_rot = tiltOf( a.m_id );
                // A few sparkles round the place.
                const float s = ( t - PressAt ) / ( ArriveTime - PressAt );
                for ( int i = 0; i < 8; ++i )
                {
                    const float ang = i * Pi / 4.0f + 0.3f;
                    const float d = r * ( 1.15f + 0.6f * s );
                    DrawCircleV( { to.x + std::cos( ang ) * d, to.y + std::sin( ang ) * d }, S( 5 ) * ( 1.0f - s ), { 255, 214, 90, static_cast<unsigned char>( 230 * ( 1.0f - s ) ) } );
                }
            }
            drawSticker( ui, a, l );
        }
    }
}

void Menu::drawClubhousePage( const MenuEnvS &env ) const
{
    const Ui   &ui = *env.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    veil( 0.3f );
    // The cork board: a wooden frame, the cork, the notes pinned on, the polaroids.
    const float     bw = std::min( W - S( 60 ), S( 1160 ) ), bh = H - S( 130 );
    const Rectangle frame = { W * 0.5f - bw * 0.5f, S( 34 ), bw, bh };
    DrawRectangleRounded( frame, 0.02f, 6, { 150, 102, 66, 255 } );
    const Rectangle cork = { frame.x + S( 16 ), frame.y + S( 16 ), frame.width - S( 32 ), frame.height - S( 32 ) };
    DrawRectangleRec( cork, { 206, 166, 116, 255 } );
    for ( int i = 0; i < 260; ++i )   // the cork's grain
    {
        const float fx = std::fmod( i * 0.6180339f, 1.0f ), fy = std::fmod( i * 0.4142135f + i * i * 0.0013f, 1.0f );
        DrawCircleV( { cork.x + fx * cork.width, cork.y + fy * cork.height }, S( 2.2f ), { 176, 134, 88, 150 } );
    }
    ui.text( L( "Pinnwand im Clubhaus", "The clubhouse's notice board" ), cork.x + S( 24 ), cork.y + S( 14 ), S( 34 ), { 70, 46, 30, 255 }, AlignE::LEFT, false );
    const SettingsS             &st = *env.m_settings;
    const std::vector<ClubNoteS> notes = clubhouseNotes( st );
    const float                  nw = std::min( S( 300 ), ( cork.width - S( 60 ) ) * 0.25f );
    auto                         pin = [&]( Vector2 at, Color c )
    {
        DrawCircleV( { at.x + S( 2 ), at.y + S( 3 ) }, S( 8 ), { 60, 40, 30, 90 } );
        DrawCircleV( at, S( 8 ), c );
        DrawCircleV( { at.x - S( 2.5f ), at.y - S( 2.5f ) }, S( 3 ), { 255, 255, 255, 180 } );
    };
    for ( size_t i = 0; i < notes.size() && i < 3; ++i )
    {
        const ClubNoteS &n = notes[i];
        const float      x = cork.x + S( 24 ) + i * ( nw + S( 14 ) ), y = cork.y + S( 70 ) + ( i % 2 ) * S( 14 );
        const float      nh = S( 56 ) + n.m_lines.size() * S( 28 ) + S( 18 );
        DrawRectangleRec( { x + S( 4 ), y + S( 6 ), nw, nh }, { 60, 40, 30, 60 } );
        DrawRectangleRec( { x, y, nw, nh }, n.m_paper );
        ui.text( n.m_title, x + S( 16 ), y + S( 16 ), S( 24 ), { 60, 50, 44, 255 }, AlignE::LEFT, false );
        float ly = y + S( 54 );
        for ( const std::string &l : n.m_lines )
        {
            ui.text( l, x + S( 16 ), ly, S( 19 ), { 90, 80, 72, 255 }, AlignE::LEFT, false );
            ly += S( 28 );
        }
        pin( { x + nw * 0.5f, y + S( 6 ) }, i == 0 ? Color{ 220, 80, 80, 255 } : i == 1 ? Color{ 80, 140, 220, 255 } : Color{ 90, 180, 100, 255 } );
    }
    // The polaroids, the newest first.
    const float py = cork.y + cork.height - S( 220 ), pw = S( 190 ), ph = S( 196 );
    if ( env.m_photoCount == 0 )
        ui.text( env.m_touch ? L( "Noch keine Fotos – im Spiel im Pause-Menü den Fotomodus öffnen.", "No photos yet – open the photo mode from the pause menu during a round." )
                             : L( "Noch keine Fotos – im Spiel mit F12 oder Select den Fotomodus öffnen.", "No photos yet – open the photo mode with F12 or Select during a round." ),
                 cork.x + S( 28 ), py + S( 80 ), S( 20 ), { 90, 64, 44, 255 }, AlignE::LEFT, false );
    for ( int i = 0; i < env.m_photoCount && i < 5; ++i )
    {
        const Texture2D &t = env.m_photos[i];
        const float      x = cork.x + S( 28 ) + i * ( pw + S( 22 ) ), rot = ( i % 2 ? 3.0f : -2.5f );
        Rectangle        card = { x + pw * 0.5f, py + ph * 0.5f, pw, ph };
        DrawRectanglePro( { card.x + S( 4 ), card.y + S( 6 ), pw, ph }, { pw * 0.5f, ph * 0.5f }, rot, { 60, 40, 30, 70 } );
        DrawRectanglePro( card, { pw * 0.5f, ph * 0.5f }, rot, { 252, 252, 246, 255 } );
        if ( t.id > 0 )
        {
            const float iw = pw - S( 20 ), ih = iw * 0.75f;
            const float srcW = std::min( static_cast<float>( t.width ), t.height / 0.75f ), srcH = srcW * 0.75f;
            DrawTexturePro( t, { ( t.width - srcW ) * 0.5f, ( t.height - srcH ) * 0.5f, srcW, srcH }, { card.x, card.y - S( 14 ), iw, ih }, { iw * 0.5f, ih * 0.5f }, rot,
                            WHITE );
        }
        pin( { card.x, card.y - ph * 0.5f + S( 6 ) }, { 240, 200, 70, 255 } );
    }
    // The trophy shelf, by name.
    const ClubTrophiesS tr = clubhouseTrophies( st );
    float               ty = cork.y + S( 70 );
    const float         tx = cork.x + 3 * ( nw + S( 14 ) ) + S( 34 );
    if ( tx < cork.x + cork.width - S( 160 ) )
    {
        ui.text( L( "Pokalregal", "Trophy shelf" ), tx, ty, S( 24 ), { 70, 46, 30, 255 }, AlignE::LEFT, false );
        ty += S( 36 );
        auto item = [&]( const std::string &s )
        {
            if ( ty > py - S( 30 ) ) return;
            DrawCircleV( { tx + S( 7 ), ty + S( 10 ) }, S( 5 ), Sun );
            ui.text( s, tx + S( 20 ), ty, S( 18 ), { 70, 56, 46, 255 }, AlignE::LEFT, false );
            ty += S( 25 );
        };
        if ( tr.m_champion ) item( L( "Evergreen-Meisterpokal", "Evergreen champion's cup" ) );
        if ( tr.m_tournaments > 0 ) item( TextFormat( L( "Turniersiege: %d", "Tournament wins: %d" ), tr.m_tournaments ) );
        if ( tr.m_matches > 0 ) item( TextFormat( L( "Lochspielsiege: %d", "Matches won: %d" ), tr.m_matches ) );
        if ( tr.m_tourEvent ) item( L( "Tour-Plakette", "Tour plaque" ) );
        for ( int m = 3; m >= 1; --m )
            if ( const int n = static_cast<int>( std::count( tr.m_medals.begin(), tr.m_medals.end(), m ) ); n > 0 )
                item( TextFormat( L( "Medaillen, %s: %d", "Medals, %s: %d" ), medalName( static_cast<MedalE>( m ) ), n ) );
        if ( tr.m_daily ) item( L( "Rosette der Tagesrunde", "Daily round rosette" ) );
        for ( int m = 2; m >= 0; --m )
            if ( tr.m_weekCups & ( 1 << m ) ) item( TextFormat( L( "Wochenpokal, %s", "Weekly cup, %s" ), medalName( static_cast<MedalE>( m + 1 ) ) ) );
        for ( int r : tr.m_rewards ) item( L( albumReward( r ).m_nameDe, albumReward( r ).m_nameEn ) );
        if ( !tr.m_champion && tr.m_tournaments == 0 && tr.m_matches == 0 && !tr.m_tourEvent && !tr.m_daily && tr.m_rewards.empty() && tr.m_medals.empty() )
            item( L( "Noch leer – das wird schon!", "Empty yet – it will fill up!" ) );
    }
    ui.text( env.m_touch ? L( "Tippen: zurück", "Tap: back" ) : L( "Esc / B: zurück", "Esc / B: back" ), W * 0.5f, H - S( 40 ), S( 18 ), { 255, 255, 255, 210 }, AlignE::CENTER );
}

}   // namespace evergreen
