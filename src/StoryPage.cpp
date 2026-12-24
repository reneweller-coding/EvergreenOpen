/**
 * @file StoryPage.cpp
 * @brief The page "Freunde auf der Tour" / "Friends on the tour": the sixteen rivals, the one chosen standing beside the list,
 *        and their story as far as it is told, a chapter at a time (Story.h).
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Lang.h"
#include "Menu.h"
#include "MenuUtil.h"
#include "Rivals.h"
#include "Story.h"
#include "StoryGame.h"

#include <raylib.h>

#include <algorithm>
#include <cstdlib>

namespace evergreen
{

using namespace menu;

namespace
{

constexpr float PanelW = 590.0f;    ///< the width the story's panel is laid out for (design units)
constexpr float ListW = 296.0f;     ///< the list's width
constexpr float FigureW = 230.0f;   ///< the room between them, where the rival stands

/** @return "3 gemeinsame Runden · 2-mal lagst du vorn" */
std::string togetherText( const SettingsS &st, int r )
{
    const int met = storyMet( st, r ), ahead = storyAhead( st, r );
    if ( met == 0 ) return L( "Ihr habt noch nicht zusammen gespielt.", "You haven't played together yet." );
    std::string t = met == 1 ? std::string( L( "Eine gemeinsame Runde", "One round together" ) )
                             : std::string( TextFormat( L( "%d gemeinsame Runden", "%d rounds together" ), met ) );
    if ( ahead == 1 )
        t += met == 1 ? L( ", und du lagst vorn", ", and you were ahead" )
                      : L( ", einmal lagst du vorn", ", you were ahead once" );
    else if ( ahead > 1 )
        t += TextFormat( L( ", %d-mal lagst du vorn", ", you were ahead %d times" ), ahead );
    return t;
}

}   // namespace

void Menu::openFriends( int who, int chapter )
{
    m_sel[static_cast<int>( PageE::TOUR_FRIENDS )] = std::clamp( who, 0, std::max( 0, rivalCount() - 1 ) );
    m_friendOf = -1;
    m_friendWish = chapter;
}

std::vector<Menu::RowS> Menu::friendRows( const MenuEnvS &env )
{
    SettingsS &st = *env.m_settings;
    int       &sel = m_sel[static_cast<int>( PageE::TOUR_FRIENDS )];
    if ( storyNews() )
        openFriends( storyTakeNews(), -1 );   // straight from the prize-giving: whoever has just told a chapter
    if ( sel < rivalCount() && sel != m_friendOf )
    {
        // Somebody else: their latest news, or the last chapter told.
        const int told = storyTold( st, sel );
        m_friendOf = sel;
        m_friendNew = storyUnread( st, sel );
        m_friendChapter =
            m_friendWish >= 0 ? std::min( m_friendWish, std::max( 0, told - 1 ) ) : std::max( 0, told - 1 );
        m_friendWish = -1;
        m_friendLook = rivalCharacter( sel );
        m_friendSince = GetTime();
        storyMarkRead( st, sel );
    }
    std::vector<RowS> r;
    for ( int i = 0; i < rivalCount(); ++i )
    {
        const int  told = storyTold( st, i );
        const bool fresh = storyUnread( st, i ) || ( i == m_friendOf && m_friendNew );
        RowS       row;
        row.m_label = rivalName( i );
        row.m_value = fresh      ? std::string( L( "neu", "new" ) )
                      : told > 0 ? std::string( TextFormat( "%d/%d", told, StorySteps ) )
                                 : "–";
        row.m_chip = fresh ? Sun : rival( i ).m_shirt;
        row.m_id = i;
        row.m_arrows = i == m_friendOf && told > 1;
        row.m_act = [this, told]( int d )
        {
            if ( told > 1 ) m_friendChapter = cyc( std::min( m_friendChapter, told - 1 ), d, told );
        };
        if ( row.m_arrows ) row.m_value = std::to_string( m_friendChapter + 1 ) + "/" + std::to_string( StorySteps );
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

Rectangle Menu::friendListArea() const
{
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( Ui::viewW(), x0, cw );
    return touchFit( { x0, S( 40 ), listWidthBeside( ListW, cw, PanelW + FigureW ), Ui::viewH() - S( 100 ) } );
}

float Menu::previewShift() const
{
    if ( page() != PageE::TOUR_FRIENDS ) return 0.0f;
    // The middle between the list and the panel, over the whole picture's width (-1 .. 1).
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( Ui::viewW(), x0, cw );
    const Rectangle a = friendListArea();
    const float     right = x0 + cw - std::min( S( PanelW ), cw - a.width - S( 120 ) );
    const float     middle = 0.5f * ( a.x + a.width + right ) + Ui::inset().m_left;
    return 2.0f * middle / std::max( 1.0f, static_cast<float>( GetScreenWidth() ) ) - 1.0f;
}

void Menu::drawFriendPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui        &ui = *env.m_ui;
    const SettingsS &st = *env.m_settings;
    const float      W = Ui::viewW(), H = Ui::viewH();
    float            cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    const Rectangle area = friendListArea();
    listDraw( env, rs, area, rowHeight() );
    const int          who = std::clamp( m_friendOf, 0, std::max( 0, rivalCount() - 1 ) );
    const RivalStoryS *story = storyTextOf( rival( who ).m_id.c_str() );
    if ( !story ) return;

    const float     pw = std::min( S( PanelW ), cw - area.width - S( 120 ) );
    const Rectangle side = { x0 + cw - pw, area.y, pw, std::min( S( 560 ), H - S( 80 ) - area.y ) };
    ui.panel( side, Paper );
    const TextFit fit( side, PanelW, 556.0f );
    const float   x = side.x + S( 30 ), w = side.width - S( 60 );
    float         y = side.y + S( 18 );
    auto          lines = [&]( const std::string &t, float size, Color c, float step )
    {
        for ( const std::string &l : wrap( ui, t, size, w ) )
        {
            ui.text( l, x, y, size, c, AlignE::LEFT, false );
            y += size * step;
        }
    };
    // Who it is.
    ui.text( rivalName( who ), x, y, S( 40 ), Ink, AlignE::LEFT, false );
    ui.text( skillLevelName( rival( who ).m_level ), x + w, y + S( 6 ), S( 19 ), Soft, AlignE::RIGHT, false );
    ui.text( rivalStyleName( rival( who ).m_style ), x + w, y + S( 27 ), S( 19 ), Soft, AlignE::RIGHT, false );
    y += S( 52 );
    lines( L( rival( who ).m_lineDe.c_str(), rival( who ).m_lineEn.c_str() ), S( 21 ), Soft, 1.25f );
    y += S( 10 );
    const Color shirt = rival( who ).m_shirt;
    DrawRectangleRounded( { x, y, w, S( 4 ) }, 1.0f, 4, shirt );
    y += S( 18 );
    // The story.
    const int   told = storyTold( st, who );
    const float foot = side.y + side.height;
    if ( told == 0 )
    {
        ui.text( L( "Noch unbekannt", "Still a stranger" ), x, y, S( 28 ), Ink, AlignE::LEFT, false );
        y += S( 44 );
        lines(
            L( "Spielt zusammen, im Turnier oder im Lochspiel. Danach gibt es immer etwas zu erzählen, ganz egal, wer vorn liegt.",
               "Play together, in a tournament or a match. There's always a story afterwards, no matter who comes out ahead." ),
            S( 23 ), Soft, 1.34f );
    }
    else
    {
        const int chapter = std::clamp( m_friendChapter, 0, told - 1 );
        ui.text( story->m_title.text(), x, y, S( 29 ), Ink, AlignE::LEFT, false );
        y += S( 38 );
        ui.text( TextFormat( L( "Kapitel %d von %d", "Chapter %d of %d" ), chapter + 1, StorySteps ), x, y, S( 19 ),
                 Soft, AlignE::LEFT, false );
        if ( m_friendNew && chapter == told - 1 )
        {
            const float at =
                x +
                ui.width( TextFormat( L( "Kapitel %d von %d", "Chapter %d of %d" ), chapter + 1, StorySteps ),
                          S( 19 ) ) +
                S( 12 );
            const char     *t = L( "neu", "new" );
            const Rectangle tag = { at, y - S( 1 ), ui.width( t, S( 18 ) ) + S( 18 ), S( 24 ) };
            DrawRectangleRounded( tag, 1.0f, 8, Sun );
            ui.text( t, tag.x + tag.width * 0.5f, tag.y + S( 3 ), S( 18 ), White, AlignE::CENTER, false );
        }
        y += S( 34 );
        lines( story->m_step[chapter].text(), S( 25 ), Ink, 1.36f );
    }
    // The chapters as dots, what comes next, and who they get on with.
    float fy = foot - S( 128 );
    for ( int i = 0; i < StorySteps; ++i )
    {
        const Vector2 c = { x + S( 9 ) + static_cast<float>( i ) * S( 30 ), fy };
        const bool    now = told > 0 && i == std::clamp( m_friendChapter, 0, told - 1 );
        if ( now ) DrawCircleV( c, S( 12 ), Color{ Ink.r, Ink.g, Ink.b, 60 } );
        if ( i < told )
            DrawCircleV( c, S( 8 ), shirt );
        else
            DrawRing( c, S( 6 ), S( 8 ), 0.0f, 360.0f, 24, Color{ 206, 194, 176, 255 } );
    }
    const std::string next = told >= StorySteps ? std::string( L( "Zu Ende erzählt. Auf die nächste Runde!",
                                                                  "Told to the end. Here's to the next round!" ) )
                             : told > 0         ? std::string( L( "Weiter geht es nach eurer nächsten Runde.",
                                                                  "It goes on after your next round together." ) )
                                                : std::string();
    if ( !next.empty() )
    {
        const float at = x + S( 5 * 30 + 8 ), room = x + w - at, full = ui.width( next, S( 19 ) );
        const float size = full > room ? S( 19 ) * room / full : S( 19 );
        ui.text( next, at, fy - size * 0.58f, size, Soft, AlignE::LEFT, false );
    }
    fy += S( 26 );
    ui.text( togetherText( st, who ), x, fy, S( 20 ), Soft, AlignE::LEFT, false );
    fy += S( 34 );
    if ( const int f = storyFriend( who ); f >= 0 )
    {
        storyPortrait( { x + S( 18 ), fy + S( 13 ) }, S( 18 ), f );
        ui.text(
            TextFormat( L( "Versteht sich besonders gut mit %s", "Gets on especially well with %s" ), rivalName( f ) ),
            x + S( 48 ), fy + S( 2 ), S( 20 ), Ink, AlignE::LEFT, false );
    }
}

}   // namespace evergreen
