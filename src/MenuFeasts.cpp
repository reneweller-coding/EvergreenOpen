/**
 * @file MenuFeasts.cpp
 * @brief The options page "Feste" / "Feasts": automatic or off, one switched on by hand, Christmas time, the birthday
 *        (Feasts.h, Xmas.h).
 * @author Rene Weller
 */
#include "Feasts.h"
#include "Lang.h"
#include "Menu.h"
#include "MenuUtil.h"
#include "Xmas.h"

#include <algorithm>

namespace evergreen
{

using namespace menu;

std::vector<Menu::RowS> Menu::feastRows( const MenuEnvS &env, MenuOutS &out )
{
    std::vector<RowS> r;
    SettingsS        &st = *env.m_settings;
    auto add = [&]( const std::string &label, const std::string &value, std::function<void( int )> act, bool arrows,
                    const std::string &hint )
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
    const int         count = static_cast<int>( FeastE::COUNT );
    const DayS        now = today();
    const std::string later = env.m_inRound ? L( " Ab dem nächsten Loch.", " From the next hole on." ) : "";
    add(
        L( "Feste", "Feasts" ), st.m_feastAuto == 0 ? L( "Automatisch", "Automatic" ) : L( "Aus", "Off" ),
        [&]( int )
        {
            st.m_feastAuto = 1 - st.m_feastAuto;
            out.m_changed |= CH_COURSE;
        },
        true,
        std::string( feastName( FeastE::NEW_YEAR ) ) + ": " + feastWhen( FeastE::NEW_YEAR, now, 0, 0 ) + " · " +
            feastName( FeastE::EASTER ) + ": " + feastWhen( FeastE::EASTER, now, 0, 0 ) + " · " +
            feastName( FeastE::LANTERN ) + ": " + feastWhen( FeastE::LANTERN, now, 0, 0 ) + "." + later );
    static const char *const what[4][2] = {
        { "Feuerwerk nach dem letzten Loch und über der Terrasse, ein Glücksschwein am Abschlag.",
          "Fireworks after the last hole and over the terrace, a lucky pig by the tee." },
        { "Bemalte Eier auf jedem Loch: Wer mit dem Ball oder zu Fuß vorbeikommt, sammelt sie ins Körbchen.",
          "Painted eggs on every hole: pass by with the ball or on foot and they go into the basket." },
        { "Papierlaternen am Weg und am Grün, auch der Begleiter trägt eine. „Wie der Platz“ ist dann Herbst am Abend.",
          "Paper lanterns by the tee and the green, your companion carries one too. \"As the course\" is then an autumn evening." },
        { "Kuchen, Ballons und Partyhüte auf der Terrasse.", "A cake, balloons and party hats on the terrace." }
    };
    const int pick = std::clamp( st.m_feastPick, 0, count );
    add(
        L( "Jetzt feiern", "Celebrate now" ), pick == 0 ? "–" : feastName( static_cast<FeastE>( pick - 1 ) ),
        [&, count]( int d )
        {
            st.m_feastPick = cyc( std::clamp( st.m_feastPick, 0, count ), d, count + 1 );
            out.m_changed |= CH_COURSE;
        },
        true,
        ( pick == 0 ? std::string( L( "Ein Fest selbst einschalten, an jedem Tag des Jahres.",
                                      "Switch a feast on yourself, on any day of the year." ) )
                    : std::string( L( what[pick - 1][0], what[pick - 1][1] ) ) ) +
            later );
    add(
        L( "Weihnachtszeit", "Christmas time" ), xmasWishName( st.m_xmas ),
        [&]( int d )
        {
            st.m_xmas = cyc( st.m_xmas, d, static_cast<int>( XmasWishE::COUNT ) );
            out.m_changed |= CH_COURSE;
        },
        true,
        std::string(
            L( "Automatisch: vom 20. Dezember bis 6. Januar.", "Automatic: from 20 December to 6 January." ) ) +
            later );
    static const char *const de[13] = { "–",    "Januar", "Februar",   "März",    "April",    "Mai",     "Juni",
                                        "Juli", "August", "September", "Oktober", "November", "Dezember" };
    static const char *const en[13] = { "–",    "January", "February",  "March",   "April",    "May",     "June",
                                        "July", "August",  "September", "October", "November", "December" };
    const std::string whose = L( "Dein Geburtstag, nur für die Feier auf der Terrasse. Er bleibt in deinem Spielstand.",
                                 "Your birthday, only for the party on the terrace. It stays in your save." );
    // The day goes no further than the month has days (29 February counts; then the 28th is the day in the other years).
    auto fit = [&]()
    {
        if ( st.m_birthMonth > 0 ) st.m_birthDay = std::min( st.m_birthDay, daysInMonth( 2024, st.m_birthMonth ) );
    };
    add(
        L( "Geburtstag: Tag", "Birthday: day" ), st.m_birthDay == 0 ? "–" : std::to_string( st.m_birthDay ),
        [&, fit]( int d )
        {
            const int most = st.m_birthMonth > 0 ? daysInMonth( 2024, st.m_birthMonth ) : 31;
            st.m_birthDay = cyc( std::min( st.m_birthDay, most ), d, most + 1 );
            fit();
            out.m_changed |= CH_COURSE;
        },
        true, whose );
    add(
        L( "Geburtstag: Monat", "Birthday: month" ),
        language() == LangE::DE ? de[std::clamp( st.m_birthMonth, 0, 12 )] : en[std::clamp( st.m_birthMonth, 0, 12 )],
        [&, fit]( int d )
        {
            st.m_birthMonth = cyc( st.m_birthMonth, d, 13 );
            fit();
            out.m_changed |= CH_COURSE;
        },
        true, whose );
    r[static_cast<size_t>( add( L( "Zurück", "Back" ), "", [this]( int ) { pop(); }, false, "" ) )].m_center = true;
    return r;
}

Rectangle Menu::feastListArea() const
{
    const float W = Ui::viewW();
    float       cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const float w = std::min( cw, S( 760 ) );
    Rectangle   r = touchFit( { W * 0.5f - w * 0.5f, S( 150 ), w, S( 6 * 52 + 28 ) } );
    r.height = std::min( r.height, Ui::viewH() - S( 146 ) - r.y );   // the hint's lines stay clear of the foot's
    return r;
}

void Menu::drawFeastPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui   &ui = *env.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    float       cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const Rectangle area = feastListArea();
    const int       sel = m_sel[static_cast<int>( PageE::OPT_FEASTS )];
    veil( 0.3f );
    ui.text( L( "Feste", "Feasts" ), W * 0.5f, S( 60 ), S( 52 ), White, AlignE::CENTER );
    listDraw( env, rs, area, rowHeight() );
    if ( sel < 0 || sel >= static_cast<int>( rs.size() ) ) return;
    float y = std::max( area.y + area.height + S( 18 ), H - S( 170 ) );
    for ( const std::string &l : wrap( ui, rs[static_cast<size_t>( sel )].m_hint, S( 21 ), std::min( cw, S( 900 ) ) ) )
    {
        ui.text( l, W * 0.5f, y, S( 21 ), { 255, 252, 240, 245 }, AlignE::CENTER );
        y += S( 21 ) * 1.3f;
    }
}

}   // namespace evergreen
