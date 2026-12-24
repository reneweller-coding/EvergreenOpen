/**
 * @file MenuAbout.cpp
 * @brief The pages "Über das Spiel" / "About the game": the version, who and what is in it, where the log lies; and the
 *        licence texts, page by page.
 *
 * The texts are assets/licenses/licenses.txt (tools/make_licenses.py writes it from the sources).
 *
 * @author Rene Weller
 */
#include "Config.h"
#include "CrashLog.h"
#include "GhostShare.h"
#include "Lang.h"
#include "Menu.h"
#include "MenuUtil.h"

#include <raylib.h>

#include <algorithm>
#include <sstream>

namespace evergreen
{

using namespace menu;

const std::vector<LicenceS> &licences()
{
    static const std::vector<LicenceS> all = []()
    {
        std::vector<LicenceS> out;
        char                 *text = LoadFileText( ( assetsDir() + "/licenses/licenses.txt" ).c_str() );
        if ( !text ) return out;
        std::istringstream in( text );
        UnloadFileText( text );
        std::string line;
        while ( std::getline( in, line ) )
        {
            if ( !line.empty() && line.back() == '\r' ) line.pop_back();
            if ( line.rfind( "=== ", 0 ) == 0 )
            {
                std::string        part[4];
                std::istringstream head( line.substr( 4 ) );
                for ( std::string &p : part )
                {
                    std::getline( head, p, '|' );
                    while ( !p.empty() && p.back() == ' ' ) p.pop_back();
                    while ( !p.empty() && p.front() == ' ' ) p.erase( 0, 1 );
                }
                out.push_back( { part[0], part[1], part[2], part[3], {} } );
            }
            else if ( !out.empty() && !( line.empty() && out.back().m_text.empty() ) )
                out.back().m_text.push_back( line );
        }
        for ( LicenceS &l : out )
            while ( !l.m_text.empty() && l.m_text.back().empty() ) l.m_text.pop_back();
        return out;
    }();
    return all;
}

namespace
{

constexpr float TextSize = 18.0f, LineStep = 23.0f;   ///< the licence page's text (design pixels)

/** @return the licence page's sheet */
Rectangle sheet()
{
    const float W = Ui::viewW(), H = Ui::viewH();
    float       cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const float w = std::min( cw, S( 900 ) );
    return { std::max( x0, W * 0.5f - w * 0.5f ), S( 100 ), w, H - S( 100 + 196 ) };
}

/** @return a licence's lines as they fit on the sheet, kept until the sheet or the licence changes */
const std::vector<std::string> &sheetLines( const Ui &ui, int which )
{
    static std::vector<std::string> lines;
    static int                      had = -1;
    static float                    hadW = 0.0f, hadS = 0.0f;
    const float                     w = sheet().width - S( 48 );
    if ( which == had && w == hadW && S( 1 ) == hadS ) return lines;
    had = which, hadW = w, hadS = S( 1 );
    lines.clear();
    for ( const std::string &l : licences()[static_cast<size_t>( which )].m_text )
    {
        const std::vector<std::string> parts = wrap( ui, l, S( TextSize ), w );
        if ( parts.empty() ) lines.emplace_back();
        lines.insert( lines.end(), parts.begin(), parts.end() );
    }
    return lines;
}

/** @return how many lines the sheet holds */
int sheetRows()
{
    return std::max( 1, static_cast<int>( ( sheet().height - S( 40 ) ) / S( LineStep ) ) );
}

}   // namespace

std::vector<Menu::RowS> Menu::aboutRows( const MenuEnvS &env )
{
    std::vector<RowS> r;
    auto              add = [&]( const std::string &label, const std::string &value, std::function<void( int )> act, bool arrows, const std::string &hint )
    {
        RowS row;
        row.m_label = label;
        row.m_value = value;
        row.m_act = std::move( act );
        row.m_arrows = arrows;
        row.m_hint = hint;
        r.push_back( row );
        return r.size() - 1;
    };
    const int count = static_cast<int>( licences().size() );
    if ( page() == PageE::LICENCE )
    {
        if ( count > 0 )
        {
            m_licence = std::clamp( m_licence, 0, count - 1 );
            const int lines = static_cast<int>( sheetLines( *env.m_ui, m_licence ).size() ), pages = std::max( 1, ( lines + sheetRows() - 1 ) / sheetRows() );
            m_licencePage = std::clamp( m_licencePage, 0, pages - 1 );
            add( L( "Seite", "Page" ), TextFormat( "%d / %d", m_licencePage + 1, pages ), [this, pages]( int d ) { m_licencePage = cyc( m_licencePage, d, pages ); }, true, "" );
        }
        r[add( L( "Zurück", "Back" ), "", [this]( int ) { pop(); }, false, "" )].m_center = true;
        return r;
    }
    for ( int i = 0; i < count; ++i )
    {
        const LicenceS &l = licences()[static_cast<size_t>( i )];
        add( l.m_name, l.m_licence,
             [this, i]( int d )
             {
                 if ( d != 0 ) return;
                 m_licence = i;
                 m_licencePage = 0;
                 push( PageE::LICENCE );
             },
             false, std::string( L( l.m_de.c_str(), l.m_en.c_str() ) ) + L( ". Bestätigen zeigt den Lizenztext.", ". Confirm shows the licence." ) );
    }
    {
        const std::string           dir = dataDir();
        const std::filesystem::path folder = logFolder().empty() ? std::filesystem::path( std::u8string( dir.begin(), dir.end() ) ) : logFolder();
        const std::u8string         shown = std::filesystem::path( folder ).make_preferred().u8string();
        r[add( canOpenFolder() ? L( "Ordner mit dem Protokoll öffnen", "Open the log's folder" ) : L( "Wo das Protokoll liegt", "Where the log is" ), "",
               [folder]( int d )
               {
                   if ( d == 0 && !shareTesting() ) openFolder( folder );
               },
               false,
               std::string( L( "evergreen.log, nach einem Absturz auch crash.log. Verschickt wird nichts. ", "evergreen.log and, after a crash, crash.log. Nothing is sent. " ) ) +
                   std::string( shown.begin(), shown.end() ) )]
            .m_center = true;
    }
    r[add( L( "Zurück", "Back" ), "", [this]( int ) { pop(); }, false, "" )].m_center = true;
    return r;
}

Rectangle Menu::aboutListArea() const
{
    const float W = Ui::viewW(), H = Ui::viewH();
    float       cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const float w = std::min( cw, S( 760 ) ), x = std::max( x0, W * 0.5f - w * 0.5f );
    if ( page() == PageE::LICENCE ) return { x, H - S( 184 ), w, S( 2 * 52 + 28 ) };
    return { x, S( 226 ), w, H - S( 226 + 112 ) };
}

void Menu::drawAboutPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui   &ui = *env.m_ui;
    const float W = Ui::viewW();
    const Color light = { 255, 252, 240, 245 };
    const int   sel = m_sel[static_cast<int>( page() )];
    veil( 0.3f );
    if ( page() == PageE::LICENCE )
    {
        const Rectangle s = sheet();
        ui.panel( s, Paper );
        if ( !licences().empty() )
        {
            const LicenceS                 &l = licences()[static_cast<size_t>( std::clamp( m_licence, 0, static_cast<int>( licences().size() ) - 1 ) )];
            const std::vector<std::string> &lines = sheetLines( ui, m_licence );
            ui.text( l.m_name, W * 0.5f, S( 34 ), S( 40 ), White, AlignE::CENTER );
            const size_t first = static_cast<size_t>( m_licencePage ) * sheetRows();
            for ( size_t i = first; i < std::min( lines.size(), first + sheetRows() ); ++i )
                ui.text( lines[i], s.x + S( 24 ), s.y + S( 20 ) + ( i - first ) * S( LineStep ), S( TextSize ), Ink, AlignE::LEFT, false );
        }
        listDraw( env, rs, aboutListArea(), rowHeight() );
        return;
    }
    const float cw = std::min( W - S( 60 ), S( 940 ) );
    ui.text( "Evergreen Open", W * 0.5f, S( 34 ), S( 52 ), White, AlignE::CENTER );
    ui.text( std::string( "Version " EVERGREEN_VERSION " · " ) + L( "ein Spiel von Rene Weller", "a game by Rene Weller" ), W * 0.5f, S( 96 ), S( 24 ), light, AlignE::CENTER );
    float y = S( 134 );
    for ( const std::string &l : wrap( ui, L( "Musik, Stimmen, einige Klänge und die Bodentexturen entstanden mit KI-Modellen auf dem eigenen Rechner (ACE-Step, Qwen3-TTS, Stable Audio, FLUX). Dazu diese freien Werke:",
                                              "Music, voices, some sounds and the ground's textures were made with AI models on the author's own computer (ACE-Step, Qwen3-TTS, Stable Audio, FLUX). Besides, these free works:" ),
                                       S( 20 ), cw ) )
    {
        ui.text( l, W * 0.5f, y, S( 20 ), light, AlignE::CENTER );
        y += S( 26 );
    }
    const Rectangle area = aboutListArea();
    listDraw( env, rs, area, rowHeight() );
    if ( sel < 0 || sel >= static_cast<int>( rs.size() ) ) return;
    y = area.y + area.height + S( 12 );
    for ( const std::string &l : wrap( ui, rs[static_cast<size_t>( sel )].m_hint, S( 20 ), cw ) )
    {
        ui.text( l, W * 0.5f, y, S( 20 ), light, AlignE::CENTER );
        y += S( 25 );
    }
}

}   // namespace evergreen
