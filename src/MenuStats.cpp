/**
 * @file MenuStats.cpp
 * @brief The page "Statistik" / "Statistics" (Stats.h): all courses together or one of them, its numbers, its best
 *        rounds and its medal. The records tab of the album opens it.
 * @author Rene Weller
 */
#include "Lang.h"
#include "Menu.h"
#include "MenuUtil.h"
#include "Stats.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

using namespace menu;

namespace
{

/** @return a medal's colour (none: a pale disc) */
Color medalColor( MedalE m )
{
    switch ( m )
    {
    case MedalE::BRONZE: return { 206, 140, 88, 255 };
    case MedalE::SILVER: return { 186, 194, 206, 255 };
    case MedalE::GOLDEN: return { 246, 196, 72, 255 };
    default: return { 232, 224, 208, 255 };
    }
}

/**
 * @brief A medal on its ribbon.
 * @param[in] c    the disc's middle
 * @param[in] r    its radius
 * @param[in] m    the metal
 * @param[in] won  won (else a pale place for it)
 */
void drawMedal( Vector2 c, float r, MedalE m, bool won )
{
    const Color ribbon = won ? Color{ 96, 150, 214, 255 } : Color{ 236, 230, 216, 255 },
                metal = won ? medalColor( m ) : medalColor( MedalE::NONE );
    DrawTriangle( { c.x - r * 0.75f, c.y - r * 1.9f }, { c.x - r * 0.1f, c.y - r * 0.6f },
                  { c.x + r * 0.35f, c.y - r * 0.9f }, ribbon );
    DrawTriangle( { c.x - r * 0.75f, c.y - r * 1.9f }, { c.x + r * 0.35f, c.y - r * 0.9f },
                  { c.x - r * 0.1f, c.y - r * 1.9f }, ribbon );
    const Color second = won ? scaleColor( ribbon, 0.86f ) : ribbon;
    DrawTriangle( { c.x + r * 0.75f, c.y - r * 1.9f }, { c.x - r * 0.35f, c.y - r * 0.9f },
                  { c.x + r * 0.1f, c.y - r * 0.6f }, second );
    DrawTriangle( { c.x + r * 0.75f, c.y - r * 1.9f }, { c.x + r * 0.1f, c.y - r * 1.9f },
                  { c.x - r * 0.35f, c.y - r * 0.9f }, second );
    DrawCircleV( c, r, won ? scaleColor( metal, 0.8f ) : scaleColor( metal, 0.94f ) );
    DrawCircleV( c, r * 0.84f, metal );
    // A little leaf in the middle, so that gold, silver and bronze are not told by colour alone: one, two, three.
    const int leaves = 4 - static_cast<int>( m );
    for ( int i = 0; won && i < leaves; ++i )
        DrawEllipse( static_cast<int>( c.x + ( i - ( leaves - 1 ) * 0.5f ) * r * 0.44f ), static_cast<int>( c.y ),
                     r * 0.16f, r * 0.38f, scaleColor( metal, 0.7f ) );
}

constexpr float PanelW = 520.0f;   ///< the width the numbers' panel is laid out for (design units)

/** @return "+3" or "Par" for a limit */
std::string limitText( int d )
{
    return d == 0 ? std::string( "Par" ) : std::string( TextFormat( "%+d", d ) );
}

}   // namespace

std::vector<Menu::RowS> Menu::statsRows( const MenuEnvS &env )
{
    std::vector<RowS> r;
    const SettingsS  &st = *env.m_settings;
    RowS              all;
    all.m_label = L( "Alle Plätze", "All courses" );
    all.m_act = []( int ) {};
    r.push_back( all );
    for ( int i = 0; i < courseCount(); ++i )
    {
        RowS         row;
        const MedalE m = medalOf( st, i );
        row.m_label = courseName( course( i ) );
        row.m_value = m == MedalE::NONE ? "" : medalName( m );
        row.m_chip = medalColor( m );
        row.m_id = i;
        row.m_act = []( int ) {};
        r.push_back( row );
    }
    RowS back;
    back.m_label = L( "Zurück", "Back" );
    back.m_center = true;
    back.m_act = [this]( int d )
    {
        if ( d == 0 ) pop();
    };
    r.push_back( back );
    return r;
}

Rectangle Menu::statsListArea() const
{
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( Ui::viewW(), x0, cw );
    return touchFit(
        { x0, S( 40 ), listWidthBeside( 400, cw, PanelW ), std::min( Ui::viewH() - S( 100 ), S( ( courseCount() + 2 ) * 44 + 28 ) ) } );
}

void Menu::drawStatsPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui        &ui = *env.m_ui;
    const SettingsS &st = *env.m_settings;
    const float      W = Ui::viewW(), H = Ui::viewH();
    float            cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const Rectangle area = statsListArea();
    const int       pgi = static_cast<int>( PageE::STATS );
    // "Back" keeps showing what was chosen before it: the last course.
    int which = !rs.empty() && m_sel[pgi] < static_cast<int>( rs.size() ) ? rs[m_sel[pgi]].m_id : -1;
    if ( m_sel[pgi] == static_cast<int>( rs.size() ) - 1 ) which = -1;
    veil( 0.2f );
    listDraw( env, rs, area, rowHeight() );

    const CourseStatsS t = courseStats( st, which );
    const float        left = area.width + S( 20 );
    const Rectangle    side = { x0 + left, area.y, cw - left, std::min( S( 590 ), H - S( 80 ) - area.y ) };
    ui.panel( side, Paper );
    const TextFit fit( side, PanelW, 520.0f );
    const float x = side.x + S( 30 ), w = side.width - S( 60 ), col = ( w - S( 40 ) ) * 0.5f;
    float       y = side.y + S( 18 );
    ui.text( which < 0 ? L( "Alle Plätze", "All courses" ) : courseName( course( which ) ), x, y, S( 38 ), Ink,
             AlignE::LEFT, false );
    y += S( 46 );
    ui.text( t.m_rounds == 0 && t.m_holes == 0
                 ? std::string( L( "Noch keine Runde gespielt", "No round played yet" ) )
                 : std::string(
                       TextFormat( L( "Runden: %d · Löcher: %d", "Rounds: %d · holes: %d" ), t.m_rounds, t.m_holes ) ),
             x, y, S( 21 ), Soft, AlignE::LEFT, false );
    y += S( 44 );
    // The numbers in two columns; what was never played shows a dash.
    const bool  any = t.m_holes > 0;
    const float step = S( 46 );
    auto        fact = [&]( int column, int row, const char *label, const std::string &value, float share )
    {
        const float fx = x + column * ( col + S( 40 ) ), fy = y + row * step;
        ui.text( label, fx, fy, S( 21 ), Ink, AlignE::LEFT, false );
        ui.text( value, fx + col, fy - S( 1 ), S( 23 ), value == "–" ? Soft : Leaf, AlignE::RIGHT, false );
        if ( share >= 0.0f ) bar( fx, fy + S( 28 ), col, S( 6 ), share, Leaf );
    };
    const auto count = [&]( int v ) { return any ? std::string( TextFormat( "%d", v ) ) : std::string( "–" ); };
    fact( 0, 0, L( "Fairways getroffen", "Fairways hit" ),
          t.m_fairwayHoles > 0 ? TextFormat( "%s %%", number( t.fairwayPct(), 0 ).c_str() ) : "–",
          t.fairwayPct() / 100.0f );
    fact( 0, 1, L( "Grüns in Regulation", "Greens in regulation" ),
          any ? TextFormat( "%s %%", number( t.greenPct(), 0 ).c_str() ) : "–", t.greenPct() / 100.0f );
    fact( 0, 2, L( "Putts pro Loch", "Putts per hole" ), any ? number( t.puttsPerHole(), 2 ) : "–", -1.0f );
    fact( 0, 3, L( "Schläge pro Loch", "Strokes per hole" ), any ? number( t.strokesPerHole(), 2 ) : "–", -1.0f );
    fact( 1, 0, L( "Birdies", "Birdies" ), count( t.m_birdies ), -1.0f );
    fact( 1, 1, L( "Eagles", "Eagles" ), count( t.m_eagles ), -1.0f );
    fact( 1, 2, L( "Asse", "Holes in one" ), any || t.m_aces > 0 ? TextFormat( "%d", t.m_aces ) : "–", -1.0f );
    fact( 1, 3, L( "Weitester Schlag", "Longest shot" ),
          t.m_longest > 0.0f ? TextFormat( "%s m", number( t.m_longest, 0 ).c_str() ) : "–", -1.0f );
    fact( 1, 4, L( "Längster Putt", "Longest putt" ),
          t.m_putt > 0.0f ? TextFormat( "%s m", number( t.m_putt, 1 ).c_str() ) : "–", -1.0f );
    if ( which >= 0 )
    {
        const int best = t.m_best[3] > 0 ? t.m_best[3] : 0;
        fact( 0, 4, L( "Beste Runde, 18 Loch", "Best round, 18 holes" ), best > 0 ? TextFormat( "%d", best ) : "–",
              -1.0f );
        fact( 0, 5, L( "Vordere / hintere 9", "Front / back 9" ),
              t.m_best[1] + t.m_best[2] > 0
                  ? std::string( t.m_best[1] > 0 ? TextFormat( "%d", t.m_best[1] ) : "–" ) + " / " +
                        std::string( t.m_best[2] > 0 ? TextFormat( "%d", t.m_best[2] ) : "–" )
                  : std::string( "–" ),
              -1.0f );
        fact( 1, 5, L( "3 Loch", "3 holes" ), t.m_best[0] > 0 ? TextFormat( "%d", t.m_best[0] ) : "–", -1.0f );
    }
    y += step * ( which >= 0 ? 6 : 5 ) + S( 6 );
    DrawLineEx( { x, y }, { x + w, y }, S( 1.5f ), { 226, 216, 198, 255 } );
    y += S( 14 );
    // The medals: a course's own with what each asks for; all courses: how many of each.
    const float third = w / 3.0f, r = S( 22 );
    const int   d = std::clamp( st.m_difficulty, 0, 2 );
    const char *level[3] = { L( "Leicht", "Easy" ), L( "Mittel", "Medium" ), L( "Schwer", "Hard" ) };
    ui.text( which < 0 ? std::string( L( "Medaillen", "Medals" ) )
                       : std::string( TextFormat(
                             L( "Medaille · Schläge gegen Par auf \"%s\"", "Medal · strokes against par on \"%s\"" ),
                             level[d] ) ),
             x, y, S( 19 ), Soft, AlignE::LEFT, false );
    y += S( 78 );
    const MedalE order[3] = { MedalE::BRONZE, MedalE::SILVER, MedalE::GOLDEN };
    for ( int i = 0; i < 3; ++i )
    {
        const float mx = x + third * i;
        int         have = 0;
        for ( int c = 0; which < 0 && c < courseCount(); ++c ) have += medalOf( st, c ) == order[i] ? 1 : 0;
        const bool won = which < 0 ? have > 0 : medalOf( st, which ) >= order[i];
        drawMedal( { mx + r, y }, r, order[i], won );
        ui.text( medalName( order[i] ), mx + r * 2.0f + S( 14 ), y - S( 38 ), S( 24 ), won ? Ink : Soft, AlignE::LEFT,
                 false );
        if ( which < 0 )
            ui.text( TextFormat( "%d ×", have ), mx + r * 2.0f + S( 14 ), y - S( 8 ), S( 24 ), won ? Leaf : Soft,
                     AlignE::LEFT, false );
        else
        {
            ui.text(
                TextFormat( L( "18 Loch: %s", "18 holes: %s" ), limitText( medalLimit( order[i], 18, d ) ).c_str() ),
                mx + r * 2.0f + S( 14 ), y - S( 8 ), S( 18 ), Soft, AlignE::LEFT, false );
            ui.text( TextFormat( L( "9 Loch: %s", "9 holes: %s" ), limitText( medalLimit( order[i], 9, d ) ).c_str() ),
                     mx + r * 2.0f + S( 14 ), y + S( 13 ), S( 18 ), Soft, AlignE::LEFT, false );
        }
    }
    y += S( 46 );
    if ( y + S( 24 ) < side.y + side.height )
        ui.text( L( "Gezählt werden deine gewerteten Runden. Die Medaillen hängen am Pokalregal.",
                    "Your counted rounds are in here. The medals hang by the trophy shelf." ),
                 x, y, S( 18 ), Soft, AlignE::LEFT, false );
}

}   // namespace evergreen
