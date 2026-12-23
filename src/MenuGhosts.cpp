/**
 * @file MenuGhosts.cpp
 * @brief The page "Geister von Freunden" / "Friends' ghosts" (GhostShare.h): the own best rounds written as files to
 *        send, the files that friends have sent, playing against one of them.
 * @author Rene Weller
 */
#include "CharacterEditor.h"
#include "Career.h"
#include "Course.h"
#include "Daily.h"
#include "Events.h"
#include "GhostPlay.h"
#include "GhostShare.h"
#include "Lang.h"
#include "Menu.h"
#include "MenuUtil.h"
#include "Platform.h"
#include "Round.h"
#include "SaveBackup.h"

#include <algorithm>
#include <filesystem>

namespace evergreen
{

using namespace menu;

namespace
{

/** @brief What the page has found. */
struct GhostPageS
{
    std::vector<ShareFileS> m_files;            ///< the files in the folder
    std::vector<GhostRunS>  m_own;              ///< the player's own ghosts
    int                     m_pick = 0;         ///< the own one to send
    bool                    m_stale = true;     ///< look again
    bool                    m_focused = true;   ///< the window had the focus last time: coming back looks again
    std::string             m_note;             ///< what the last export said
    std::filesystem::path   m_written;          ///< the file it wrote
};

GhostPageS g_page;   ///< the page

constexpr int   FileRow = 1000;   ///< RowS::m_id of the first file's row
constexpr float SideW = 440.0f;   ///< the width the panel beside the list is laid out for (design units)

/** @return a path as UTF-8 text for the screen */
std::string utf8( const std::filesystem::path &p )
{
    const std::u8string u = std::filesystem::path( p ).make_preferred().u8string();
    return std::string( u.begin(), u.end() );
}

/** @return only characters that the font has (a file's name can hold anything) */
std::string showable( const std::string &s )
{
    std::string out;
    for ( size_t i = 0; i < s.size(); )
    {
        const unsigned char c = static_cast<unsigned char>( s[i] );
        const size_t        len = c < 0x80               ? 1
                                  : ( c & 0xE0 ) == 0xC0 ? 2
                                  : ( c & 0xF0 ) == 0xE0 ? 3
                                  : ( c & 0xF8 ) == 0xF0 ? 4
                                                         : 1;
        if ( len == 1 )
            out += c >= 32 && c < 127 ? static_cast<char>( c ) : '_';
        else
            out += len == 2 && c >= 0xC3 && c <= 0xC5 && i + 2 <= s.size() ? s.substr( i, 2 ) : std::string( "_" );
        i += len;
    }
    return out;
}

/** @return a text cut to a width, with "…" */
std::string shortened( const Ui &ui, std::string s, float size, float room )
{
    if ( ui.width( s, size ) <= room ) return s;
    while ( !s.empty() && ui.width( s + "…", size ) > room )
    {
        while ( s.size() > 1 && ( static_cast<unsigned char>( s.back() ) & 0xC0 ) == 0x80 ) s.pop_back();
        s.pop_back();
    }
    return s + "…";
}

/** @brief Looks through the folder and the own ghosts when something may have changed. */
void lookAgain( const SettingsS &st )
{
    const bool focused = IsWindowFocused();
    if ( focused && !g_page.m_focused ) g_page.m_stale = true;   // back from the file manager
    g_page.m_focused = focused;
    if ( !g_page.m_stale ) return;
    g_page.m_stale = false;
    g_page.m_files = shareList( static_cast<std::uint32_t>( st.m_shareId ) );
    g_page.m_own = shareOwn();
    g_page.m_pick = std::clamp( g_page.m_pick, 0, std::max( 0, static_cast<int>( g_page.m_own.size() ) - 1 ) );
}

/** @return the game mode of a ghost's length (-1: a daily hole) */
int modeOf( const GhostRunS &run )
{
    const size_t      cut = run.m_key.rfind( '_' );
    const std::string l = cut == std::string::npos ? "" : run.m_key.substr( cut + 1 );
    return l == "3"    ? gameModeIndex( "quick" )
           : l == "9"  ? gameModeIndex( "front9" )
           : l == "9b" ? gameModeIndex( "back9" )
           : l == "18" ? gameModeIndex( "full18" )
                       : -1;
}

}   // namespace

void Menu::openGhosts()
{
    g_page.m_stale = true;
    g_page.m_note.clear();
    push( PageE::GHOSTS );
}

void Menu::openShareName( const SettingsS &st )
{
    m_nameEdit = shareOwnName( st );
    m_nameShare = true;
    m_nameKey = 0;
    m_nameUpper = false;
    while ( GetCharPressed() != 0 )
    {
    }   // the key that opened the page
    push( PageE::EDITOR_NAME );
}

std::vector<Menu::RowS> Menu::ghostRows( const MenuEnvS &env, MenuOutS &out )
{
    std::vector<RowS> r;
    SettingsS        &st = *env.m_settings;
    lookAgain( st );
    auto add = [&]( const std::string &label, const std::string &value, std::function<void( int )> act,
                    bool arrows = false, const std::string &hint = "" )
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
    head( L( "Deinen Geist verschicken", "Send your ghost" ) );
    if ( g_page.m_own.empty() )
        r[static_cast<size_t>( add(
              L( "Noch kein Geist – spiel eine Runde zu Ende.", "No ghost yet – finish a round." ), "", nullptr ) )]
            .m_selectable = false;
    else
    {
        const GhostRunS &own = g_page.m_own[static_cast<size_t>( g_page.m_pick )];
        add(
            shareRoundText( own ), shareScoreText( own ),
            []( int d ) { g_page.m_pick = cyc( g_page.m_pick, d, static_cast<int>( g_page.m_own.size() ) ); },
            g_page.m_own.size() > 1,
            L( "Deine beste Runde auf jedem Platz und dein bester Versuch am Tagesloch.",
               "Your best round on every course and your best try at the daily hole." ) );
        add(
            L( "Dein Name am Ball", "Your name at the ball" ), shareOwnName( st ),
            [this, &st]( int d )
            {
                if ( d == 0 ) openShareName( st );
            },
            false, L( "So heißt dein Ball bei deinen Freunden.", "What your ball is called at your friends'." ) );
        const int e = add(
            L( "Als Datei speichern", "Save as a file" ), "",
            [&st]( int d )
            {
                if ( d != 0 || g_page.m_own.empty() ) return;
                const ShareGhostS g = { shareOwnName( st ), shareOwnId( st ),
                                        g_page.m_own[static_cast<size_t>( g_page.m_pick )] };
                const ShareErrorE err = shareExport( g, shareFolders(), g_page.m_written );
                g_page.m_note = err == ShareErrorE::NONE ? std::string( L( "Gespeichert: ", "Saved: " ) ) +
                                                               utf8( g_page.m_written.filename() )
                                                         : shareErrorText( err );
                g_page.m_stale = true;
            },
            false,
            L( "Schreibt eine kleine .evghost-Datei in den Ordner. Die schickst du, wie du magst.",
               "Writes a small .evghost file into the folder. Send it any way you like." ) );
        r[static_cast<size_t>( e )].m_center = r[static_cast<size_t>( e )].m_primary = true;
    }
    head( L( "Gegen Freunde spielen", "Play against friends" ) );
    for ( size_t i = 0; i < g_page.m_files.size(); ++i )
    {
        const ShareFileS &f = g_page.m_files[i];
        int               row = 0;
        if ( f.m_error != ShareErrorE::NONE )
            row = add( showable( utf8( f.m_path.filename() ) ), "?", nullptr, false, shareErrorText( f.m_error ) );
        else
        {
            const GhostRunS &run = f.m_ghost.m_run;
            const int        c = shareCourse( run ), mode = modeOf( run );
            const bool       open = mode < 0 || courseUnlocked( st, c );
            row = add(
                f.m_own ? f.m_ghost.m_name + L( " (du)", " (you)" ) : f.m_ghost.m_name,
                shareRoundText( run ) + " · " + shareScoreText( run ),
                [&st, &out, g = f.m_ghost, c, mode, open]( int d )
                {
                    if ( d != 0 || !open ) return;
                    ghostChallenge( g );
                    if ( mode < 0 )
                        eventRequestDrill( DrillE::DAILY, 0, static_cast<unsigned>( g.m_run.m_date ) );
                    else
                        st.m_course = c, st.m_mode = mode;
                    out.m_event = MenuEventE::START_ROUND;
                },
                false,
                open ? L( "Spielen: der Ball deines Freundes fliegt mit, sein Name darüber.",
                          "Play: your friend's ball flies along, the name over it." )
                     : L( "Diesen Platz schaltest du in der Evergreen Tour frei.",
                          "The Evergreen Tour unlocks this course." ) );
        }
        r[static_cast<size_t>( row )].m_id = FileRow + static_cast<int>( i );
    }
    if ( g_page.m_files.empty() )
        r[static_cast<size_t>( add( L( "Noch keine Datei im Ordner.", "No file in the folder yet." ), "", nullptr ) )]
            .m_selectable = false;
    if ( canOpenFolder() )
        add(
            L( "Ordner öffnen", "Open the folder" ), "",
            []( int d )
            {
                if ( d == 0 && !shareTesting() ) openFolder( shareFolders().front() );
            },
            false,
            L( "Lege die Dateien deiner Freunde hier hinein; beim Zurückkommen stehen sie in der Liste.",
               "Put your friends' files in here; they are in the list when you come back." ) );
    const int b = add( L( "Zurück", "Back" ), "", [this]( int ) { pop(); } );
    r[static_cast<size_t>( b )].m_center = true;
    return r;
}

Rectangle Menu::ghostListArea() const
{
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( Ui::viewW(), x0, cw );
    return touchFit( { x0, S( 40 ), listWidthBeside( 660, cw, SideW ), Ui::viewH() - S( 130 ) } );
}

void Menu::drawGhostPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui   &ui = *env.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    float       cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const Rectangle area = ghostListArea();
    const int       pgi = static_cast<int>( PageE::GHOSTS );
    const RowS     *sel =
        !rs.empty() && m_sel[pgi] < static_cast<int>( rs.size() ) ? &rs[static_cast<size_t>( m_sel[pgi] )] : nullptr;
    veil( 0.15f );
    listDraw( env, rs, area, rowHeight() );
    const float     left = area.width + S( 20 );
    const Rectangle side = { x0 + left, area.y, cw - left, area.height };
    ui.panel( side, Paper );
    const TextFit fit( side, SideW, 560.0f );
    const float   x = side.x + S( 26 ), room = side.width - S( 52 );
    float         y = side.y + S( 20 );
    auto          text = [&]( const std::string &t, float size, Color col, float gap )
    {
        for ( const std::string &l : wrap( ui, t, size, room ) )
        {
            ui.text( shortened( ui, l, size, room ), x, y, size, col, AlignE::LEFT, false );
            y += size * 1.28f;
        }
        y += gap;
    };
    const int         at = sel ? sel->m_id - FileRow : -1;
    const ShareFileS *file = at >= 0 && at < static_cast<int>( g_page.m_files.size() )
                                 ? &g_page.m_files[static_cast<size_t>( at )]
                                 : nullptr;
    if ( file && file->m_error == ShareErrorE::NONE )
    {
        // A friend's round: whose, which, how it went hole by hole, beside the player's own.
        static const char *levels[3] = { nullptr, nullptr, nullptr };
        levels[0] = L( "leicht", "easy" ), levels[1] = L( "normal", "medium" ), levels[2] = L( "schwer", "hard" );
        const GhostRunS &run = file->m_ghost.m_run;
        ui.text( file->m_ghost.m_name, x, y, S( 42 ), Ink, AlignE::LEFT, false );
        y += S( 52 );
        text( shareRoundText( run ), S( 23 ), Ink, S( 2 ) );
        text( TextFormat( "%s · %s", dateText( run.m_date ).c_str(), levels[std::clamp( run.m_difficulty, 0, 2 )] ),
              S( 18 ), Soft, S( 14 ) );
        ui.text( shareScoreText( run ), x, y, S( 40 ), Leaf, AlignE::LEFT, false );
        y += S( 58 );
        const int        n = static_cast<int>( run.m_holes.size() ), cols = std::min( 9, n );
        const float      cell = std::min( S( 44 ), room / std::max( 1, cols ) );
        const GhostRunS *own = nullptr;
        for ( const GhostRunS &o : g_page.m_own )
            if ( o.m_key == run.m_key && ( run.m_key != "daily" || o.m_date == run.m_date ) ) own = &o;
        for ( int i = 0; i < n; ++i )
        {
            const GhostHoleS &h = run.m_holes[static_cast<size_t>( i )];
            const float       cx = x + cell * ( static_cast<float>( i % 9 ) + 0.5f ),
                              cy = y + S( 76 ) * static_cast<float>( i / 9 );
            const int         d = h.m_strokes - h.m_par;
            ui.text( TextFormat( "%d", h.m_hole + 1 ), cx, cy, S( 15 ), Soft, AlignE::CENTER, false );
            if ( d < 0 )
                DrawCircleV( { cx, cy + S( 33 ) }, S( 14 ), Leaf );
            else
                DrawRectangleRounded( { cx - S( 14 ), cy + S( 19 ), S( 28 ), S( 28 ) }, 0.3f, 4,
                                      d == 0 ? Color{ 236, 228, 210, 255 } : Color{ 240, 214, 190, 255 } );
            ui.text( TextFormat( "%d", h.m_strokes ), cx, cy + S( 22 ), S( 20 ), d < 0 ? White : Ink, AlignE::CENTER,
                     false );
        }
        y += S( 76 ) * static_cast<float>( ( n + 8 ) / 9 ) + S( 6 );
        text( own ? std::string( L( "Dein Geist hier: ", "Your ghost here: " ) ) + shareScoreText( *own )
                  : std::string( L( "Hier hast du noch keinen Geist.", "You have no ghost here yet." ) ),
              S( 20 ), Ink, 0.0f );
    }
    else if ( file )
    {
        text( L( "Diese Datei geht nicht", "This file does not work" ), S( 30 ), Ink, S( 8 ) );
        text( showable( utf8( file->m_path.filename() ) ), S( 19 ), Soft, S( 10 ) );
        text( shareErrorText( file->m_error ), S( 21 ), Ink, 0.0f );
    }
    else
    {
        text( L( "Geister verschicken", "Sending ghosts" ), S( 32 ), Ink, S( 8 ) );
        text( L( "1. Speichere deinen Geist als Datei.", "1. Save your ghost as a file." ), S( 20 ), Ink, S( 4 ) );
        text( L( "2. Schick sie deinen Freunden, per Mail oder Messenger.",
                 "2. Send it to your friends, by mail or messenger." ),
              S( 20 ), Ink, S( 4 ) );
        text( L( "3. Lege ihre Dateien in denselben Ordner und spiel gegen ihren Ball.",
                 "3. Put their files into the same folder and play against their ball." ),
              S( 20 ), Ink, S( 12 ) );
        text( L( "Der Ordner:", "The folder:" ), S( 18 ), Soft, 0.0f );
        // A path breaks at its slashes.
        std::string path = showable( utf8( shareFolders().front() ) );
        while ( !path.empty() )
        {
            size_t n = path.size();
            while ( n > 4 && ui.width( path.substr( 0, n ), S( 18 ) ) > room )
            {
                const size_t cut = path.find_last_of( "/\\", n - 2 );
                n = cut == std::string::npos || cut < 4 ? n - 1 : cut + 1;
                while ( n < path.size() && n > 1 && ( static_cast<unsigned char>( path[n] ) & 0xC0 ) == 0x80 ) --n;
            }
            ui.text( path.substr( 0, n ), x, y, S( 18 ), Ink, AlignE::LEFT, false );
            y += S( 23 );
            path.erase( 0, n );
        }
        y += S( 10 );
        if ( onAndroid() )
            text( L( "Am Telefon kommst du per USB-Kabel an den Ordner.",
                     "On a phone the folder is reached with a USB cable." ),
                  S( 17 ), Soft, S( 4 ) );
        if ( !g_page.m_note.empty() ) text( g_page.m_note, S( 20 ), Leaf, 0.0f );
    }
    if ( sel && !sel->m_hint.empty() )
    {
        const float size =
            std::min( S( 20 ), S( 20 ) * ( W - S( 40 ) ) / std::max( 1.0f, ui.width( sel->m_hint, S( 20 ) ) ) );
        ui.text( sel->m_hint, W * 0.5f, H - S( 68 ), size, { 255, 252, 240, 245 }, AlignE::CENTER );
    }
}

}   // namespace evergreen
