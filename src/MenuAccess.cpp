/**
 * @file MenuAccess.cpp
 * @brief The pages "Barrierefreiheit" / "Accessibility" (colours, text size, the touch controls' side) and
 *        "Spielstand sichern" / "Back up your game" with its question before restoring.
 * @author Rene Weller
 */
#include "Lang.h"
#include "Menu.h"
#include "MenuUtil.h"
#include "Palette.h"
#include "Platform.h"

#include <algorithm>
#include <ctime>

namespace evergreen
{

using namespace menu;

namespace
{

constexpr int ListedSaves = 8;   ///< how many backups the page offers

/** @return a path as UTF-8 text for the screen */
std::string utf8( const std::filesystem::path &p )
{
    const std::u8string u = std::filesystem::path( p ).make_preferred().u8string();   // one kind of slash on the screen
    return std::string( u.begin(), u.end() );
}

/** @return the newest "before restoring" copy, or an empty path */
std::filesystem::path lastBefore()
{
    const std::string     d = dataDir();
    const auto            dir = std::filesystem::path( std::u8string( d.begin(), d.end() ) ) / "backup";
    std::filesystem::path best;
    std::error_code       ec;
    for ( std::filesystem::directory_iterator it( dir, ec ), end; !ec && it != end; it.increment( ec ) )
        if ( it->path().extension() == ".bak" && it->path().filename() > best.filename() ) best = it->path();
    return best;
}

/** @brief Text broken to the width; a path also at its slashes. @return the lines */
std::vector<std::string> wrapPath( const Ui &ui, std::string text, float size, float maxW )
{
    std::vector<std::string> out;
    while ( !text.empty() )
    {
        size_t n = text.size();
        while ( n > 8 && ui.width( text.substr( 0, n ), size ) > maxW )
        {
            const size_t cut = text.find_last_of( "/\\ ", n - 2 );
            n = cut == std::string::npos || cut < 8 ? n - 1 : cut + 1;
            while ( n < text.size() && ( static_cast<unsigned char>( text[n] ) & 0xC0 ) == 0x80 ) --n;   // whole characters
        }
        out.push_back( text.substr( 0, n ) );
        text.erase( 0, n );
    }
    return out;
}

}   // namespace

std::vector<Menu::RowS> Menu::accessRows( const MenuEnvS &env, MenuOutS &out )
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
    auto back = [&]()
    {
        const int b = add( L( "Zurück", "Back" ), "", [this]( int ) { pop(); } );
        r[b].m_center = true;
    };

    if ( page() == PageE::OPT_ACCESS )
    {
        const char *vision[3] = { L( "Aus", "Off" ), L( "Rot-Grün", "Red-green" ), L( "Blau-Gelb", "Blue-yellow" ) };
        add( L( "Farbenblind-Modus", "Colour-blind mode" ), vision[std::clamp( st.m_colorBlind, 0, 2 )],
             [&]( int d )
             {
                 st.m_colorBlind = cyc( st.m_colorBlind, d, 3 );
                 out.m_changed |= CH_COLORBLIND;
             },
             true, L( "Unterscheidbare Farben, dazu Formen und Zeichen (Protanopie/Deuteranopie oder Tritanopie).",
                      "Colours that tell apart, with shapes and signs besides (protanopia/deuteranopia or tritanopia)." ) );
        const char *size[3] = { L( "Normal", "Normal" ), L( "Groß", "Large" ), L( "Sehr groß", "Very large" ) };
        add( L( "Schriftgröße", "Text size" ), size[std::clamp( st.m_textSize, 0, 2 )], [&]( int d ) { st.m_textSize = cyc( st.m_textSize, d, 3 ); }, true,
             L( "Größere Anzeigen und Menüs.", "A bigger display and bigger menus." ) );
        add( L( "Schwungknopf (Touch)", "Swing button (touch)" ), st.m_touchMirror ? L( "links", "left" ) : L( "rechts", "right" ),
             [&]( int ) { st.m_touchMirror = !st.m_touchMirror; }, true,
             L( "Für den linken Daumen. Linkshänder-Figuren wählst du je Spieler unter „Spielen“.",
                "For the left thumb. Left-handed golfers are chosen per player under \"Play\"." ) );
        back();
        return r;
    }

    if ( page() == PageE::OPT_SAVE )
    {
        if ( m_savesStale )
        {
            m_saves = saveList();
            m_savesStale = false;
        }
        const int e = add( L( "Jetzt sichern", "Back up now" ), "",
                           [this, &st]( int d )
                           {
                               if ( d != 0 ) return;
                               std::filesystem::path file;
                               const SaveErrorE      err = saveExport( st, saveFolders(), file );
                               m_saveNote = err == SaveErrorE::NONE ? std::string( L( "Gesichert: ", "Saved: " ) ) + utf8( file ) : saveErrorText( err );
                               m_savesStale = true;
                           },
                           false,
                           L( "Einstellungen, Fortschritt, Stickerheft, Rekorde, Geister und Fotos in einer Datei. Grafik und Tastenbelegung bleiben beim Gerät.",
                              "Settings, progress, sticker book, records, ghosts and photos in one file. Graphics and key bindings stay with the device." ) );
        r[e].m_center = true;
        r[e].m_primary = true;
        {
            RowS head;
            head.m_label = m_saves.empty() ? L( "Noch keine Sicherung gefunden", "No backup found yet" ) : L( "Wiederherstellen", "Restore" );
            head.m_header = true;
            head.m_selectable = false;
            r.push_back( head );
        }
        auto ask = [this]( const std::filesystem::path &file, std::int64_t written )
        {
            m_restoreFile = file;
            m_restoreWritten = written;
            m_saveNote.clear();
            push( PageE::OPT_RESTORE );
            m_sel[static_cast<int>( PageE::OPT_RESTORE )] = 0;   // "cancel" first
        };
        for ( int i = 0; i < std::min<int>( ListedSaves, static_cast<int>( m_saves.size() ) ); ++i )
        {
            const SaveListS s = m_saves[i];
            add( saveDateText( s.m_written ), utf8( s.m_path.filename() ), [ask, s]( int d ) { if ( d == 0 ) ask( s.m_path, s.m_written ); }, false, utf8( s.m_path ) );
        }
        if ( const std::filesystem::path before = lastBefore(); !before.empty() )
            add( L( "Letzte Wiederherstellung zurücknehmen", "Undo the last restore" ), "",
                 [ask, before]( int d )
                 {
                     SaveArchiveS a;
                     if ( d == 0 && saveRead( before, a ) == SaveErrorE::NONE ) ask( before, a.m_written );
                 },
                 false, L( "Der Stand von vor dem Wiederherstellen.", "The state from before restoring." ) );
        back();
        return r;
    }

    // The question before restoring.
    const int c = add( L( "Abbrechen", "Cancel" ), "", [this]( int d ) { if ( d == 0 ) pop(); } );
    const int ok = add( L( "Ja, wiederherstellen", "Yes, restore" ), "",
                        [this, &st, &out]( int d )
                        {
                            if ( d != 0 ) return;
                            const std::string     dir = dataDir();
                            std::filesystem::path before;
                            const SaveErrorE      err = saveRestore( m_restoreFile, st, std::filesystem::path( std::u8string( dir.begin(), dir.end() ) ), before );
                            if ( err == SaveErrorE::NONE ) setLanguage( st.m_language == 1 ? LangE::EN : LangE::DE );   // the message in the restored language
                            m_saveNote = err == SaveErrorE::NONE
                                             ? std::string( L( "Wiederhergestellt. Der bisherige Stand liegt hier: ", "Restored. The previous state is here: " ) ) + utf8( before )
                                             : saveErrorText( err );
                            if ( err == SaveErrorE::NONE ) out.m_changed |= CH_RESTORED;
                            m_savesStale = true;
                            pop();
                        } );
    r[c].m_center = r[ok].m_center = true;
    return r;
}

Rectangle Menu::accessListArea() const
{
    const float W = Ui::viewW(), H = Ui::viewH();
    float       cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const float w = std::min( cw, S( 760 ) );
    if ( page() == PageE::OPT_ACCESS ) return touchFit( { W * 0.5f - w * 0.5f, S( 150 ), w, S( 4 * 52 + 28 ) } );
    if ( page() == PageE::OPT_RESTORE ) return touchFit( { W * 0.5f - S( 260 ), H * 0.5f, S( 520 ), S( 2 * 52 + 28 ) } );
    return touchFit( { W * 0.5f - w * 0.5f, S( 136 ), w, std::min( S( 7 * 52 + 28 ), H - S( 300 ) ) } );
}

void Menu::drawAccessPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui        &ui = *env.m_ui;
    const float      W = Ui::viewW(), H = Ui::viewH();
    float            cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const Rectangle  area = accessListArea();
    const PageE      pg = page();
    const int        pgi = static_cast<int>( pg );
    const RowS      *selRow = !rs.empty() && m_sel[pgi] < static_cast<int>( rs.size() ) ? &rs[m_sel[pgi]] : nullptr;
    const float      textW = std::min( cw, S( 900 ) );
    const Color      light = { 255, 252, 240, 245 };
    veil( 0.3f );
    auto lines = [&]( const std::string &t, float y, float size, Color col )
    {
        for ( const std::string &l : wrapPath( ui, t, size, textW ) )
        {
            ui.text( l, W * 0.5f, y, size, col, AlignE::CENTER );
            y += size * 1.3f;
        }
        return y;
    };
    if ( pg == PageE::OPT_ACCESS )
    {
        ui.text( L( "Barrierefreiheit", "Accessibility" ), W * 0.5f, S( 60 ), S( 52 ), White, AlignE::CENTER );
        listDraw( env, rs, area, rowHeight() );
        if ( selRow && !selRow->m_hint.empty() ) lines( selRow->m_hint, std::max( area.y + area.height + S( 24 ), H - S( 130 ) ), S( 21 ), light );
        return;
    }
    if ( pg == PageE::OPT_RESTORE )
    {
        ui.text( L( "Wirklich wiederherstellen?", "Really restore?" ), W * 0.5f, H * 0.5f - S( 190 ), S( 48 ), White, AlignE::CENTER );
        const std::int64_t when = m_restoreWritten > 0 ? m_restoreWritten : static_cast<std::int64_t>( std::time( nullptr ) );   // --page: a sample
        float y = lines( std::string( L( "Sicherung: ", "Backup: " ) ) + saveDateText( when ), H * 0.5f - S( 112 ), S( 28 ), light );
        lines( L( "Sie ersetzt deinen jetzigen Spielstand. Der wird vorher gesichert.", "It replaces your game as it is now, which is saved first." ), y + S( 8 ),
               S( 21 ), light );
        listDraw( env, rs, area, rowHeight() );
        return;
    }
    ui.text( L( "Spielstand sichern", "Back up your game" ), W * 0.5f, S( 44 ), S( 48 ), White, AlignE::CENTER );
    const std::vector<std::filesystem::path> folders = saveFolders();
    lines( std::string( L( "Ordner: ", "Folder: " ) ) + utf8( folders.front() ), S( 102 ), S( 18 ), light );
    listDraw( env, rs, area, rowHeight() );
    float y = area.y + area.height + S( 14 );
    if ( !m_saveNote.empty() ) y = lines( m_saveNote, y, S( 19 ), Sun );
    if ( selRow && !selRow->m_hint.empty() ) y = lines( selRow->m_hint, y, S( 19 ), light );
    if ( onAndroid() && y < H - S( 90 ) )
        lines( L( "Der App-Ordner wird beim Deinstallieren gelöscht: kopiere die Datei vorher.", "The app's folder goes when it is uninstalled: copy the file first." ),
               y, S( 17 ), light );
}

}   // namespace evergreen
