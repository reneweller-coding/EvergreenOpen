/**
 * @file TeamHud.cpp
 * @brief The team round's part of the screen.
 * @author Rene Weller
 */
#include "TeamHud.h"

#include "Characters.h"
#include "HudStyle.h"
#include "Lang.h"
#include "Palette.h"
#include "Showcase.h"
#include "TeamPlay.h"
#include "Ui.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

const Color Ink = { 52, 46, 40, 255 };
const Color Paper = { 252, 247, 236, 225 };
const Color Soft = { 120, 108, 96, 255 };
const Color Leaf = { 96, 168, 84, 255 };
const Color Sun = { 246, 186, 72, 255 };

TeamHudS g_hud;

/// How long the partner's words stay (s).
constexpr float WordsTime = 2.8f;

/** @return pixels for design pixels */
float S( float v )
{
    return v * Ui::scale();
}

/** @return a player's name */
const std::string &nameOf( const RoundS &r, int p )
{
    return r.m_hasLook[p] ? r.m_look[p].m_name : character( r.m_character[p] ).m_name;
}

/** @return a player's colour */
Color shirtOf( const RoundS &r, int p )
{
    return r.m_hasLook[p] ? r.m_look[p].m_shirt : character( r.m_character[p] ).m_shirt;
}

/** @return "Mira + Tom" */
std::string membersText( const RoundS &r, int team )
{
    std::string s;
    for ( int p : teamRound().m_members[team] ) s += ( s.empty() ? "" : " + " ) + nameOf( r, p );
    return s;
}

/** @return a text that fits a width: the size it needs (never more than the wished one) */
float fitting( const Ui &ui, const std::string &t, float size, float width )
{
    const float w = ui.width( t, size );
    return w > width ? size * width / w : size;
}

/** @brief The team's line under the hole's panel. */
void teamLine( const HudContextS &h )
{
    const TeamRoundS &t = teamRound();
    if ( !t.active() || !h.m_hole || !h.m_round || h.m_intro >= 0.0f || ( h.m_show && h.m_show->replaying() ) || h.m_photo ) return;
    const Ui &ui = *h.m_ui;
    const int player = std::clamp( h.m_player, 0, t.m_players - 1 ), team = t.m_teamOf[player];
    const int size = static_cast<int>( t.m_members[team].size() );
    const std::string head = teamName( team ) + "  ·  " + teamModeName( t.m_mode );
    // A pennant in the team's colour (its name says the same).
    auto pennant = [&]( float px, float py, Color pole )
    {
        const Vector2 p = { px, py };
        DrawTriangle( p, { p.x, p.y + S( 13 ) }, { p.x + S( 17 ), p.y + S( 6.5f ) }, teamColor( team ) );
        DrawLineEx( p, { p.x, p.y + S( 20 ) }, S( 2.5f ), pole );
    };
    // What counts now, or what the partner says.
    std::string line;
    Color       c = Soft;
    if ( g_hud.m_wordsAge < WordsTime && !g_hud.m_words.empty() && g_hud.m_speaker >= 0 )
        line = nameOf( *h.m_round, g_hud.m_speaker ) + ": " + L( "„", "“" ) + g_hud.m_words + L( "“", "”" ), c = { 70, 128, 62, 255 };
    else if ( g_hud.m_choosing ) line = L( "Welcher Ball zählt?", "Which ball counts?" );
    else if ( h.m_round->m_computer[player] && !h.m_demo )
        line = h.m_touch     ? h.m_flying ? L( "Finger halten: schneller", "Hold a finger: faster" ) : L( "Dein Partner schlägt.", "Your partner plays." )
               : h.m_gamepad ? L( "LB halten: schneller", "Hold LB: faster" )
                             : L( "X halten: schneller", "Hold X: faster" );
    else if ( t.shared() )
    {
        line = TextFormat( L( "Ein Ball · danach %s", "One ball · then %s" ), nameOf( *h.m_round, t.turnAfter( team, 1 ) ).c_str() );
    }
    else line = TextFormat( L( "Schlag %d von %d · der beste zählt", "Shot %d of %d · the best counts" ), std::min( t.m_shots[team] + 1, size ), size );
    if ( h.m_slim )
    {
        const bool      many = t.m_teams > 1;
        const Rectangle r = hud::slip( h, { { head, hud::Cream, 20.0f }, { line, c.g > c.r ? hud::Meadow : hud::Mist, 18.0f } }, many ? 26.0f : 0.0f );
        if ( many ) pennant( r.x + S( 15 ), r.y + S( 10 ), hud::Cream );
        return;
    }
    const Rectangle r = holeLineRect( h, S( 168 ), S( 300 ), S( teamHudHeight() - 6.0f ), S( 270 ) );
    if ( h.m_touch && !clearOfTouch( h, r, -S( 4 ) ) ) return;   // a button is there: the hole's panel says it (teamTurnText())
    ui.panel( r, Paper );
    // Which team, and how they play.
    const float x = r.x + S( 14 ), inner = r.width - S( 28 ), lead = t.m_teams > 1 ? S( 26 ) : 0.0f;
    if ( t.m_teams > 1 ) pennant( x + S( 3 ), r.y + S( 9 ), Ink );
    ui.text( head, x + lead, r.y + S( 7 ), fitting( ui, head, S( 20 ), inner - lead ), Ink, AlignE::LEFT, false );
    ui.text( line, x, r.y + S( 32 ), fitting( ui, line, S( 18 ), inner ), c, AlignE::LEFT, false );
}

const HudRegistrarS g_team( "team", 14, &teamLine );   ///< after the hole's panel

/** @brief A name tag over a ball: a pill with the player's mark, a small tip pointing down to it. */
void ballTag( const Ui &ui, Vector2 at, int player, const std::string &name, Color shirt, bool marked, float bob )
{
    const float size = S( marked ? 24 : 19 ), tw = ui.width( name, size ), hh = size * 1.45f, w = tw + S( 46 );
    const float y = at.y - S( marked ? 34 : 24 ) - hh - bob;
    const Rectangle r = { at.x - w * 0.5f, y, w, hh };
    const Color fill = marked ? Color{ 255, 250, 238, 250 } : Color{ 252, 247, 236, 205 };
    DrawTriangle( { at.x - S( 7 ), y + hh - S( 1 ) }, { at.x, y + hh + S( 10 ) }, { at.x + S( 7 ), y + hh - S( 1 ) }, fill );
    DrawRectangleRounded( r, 0.6f, 10, fill );
    if ( marked ) DrawRectangleRoundedLinesEx( r, 0.6f, 10, S( 3 ), Sun );
    drawPlayerMark( { r.x + S( 19 ), y + hh * 0.5f }, player, shirt, 1.6f );
    ui.text( name, r.x + S( 33 ), y + ( hh - size ) * 0.5f - S( 1 ), size, Ink, AlignE::LEFT, false );
}

}   // namespace

TeamHudS &teamHud()
{
    return g_hud;
}

std::string teamTurnText( const RoundS &r, int player )
{
    const TeamRoundS &t = teamRound();
    if ( !t.active() ) return "";
    const int   team = t.m_teamOf[player & 3], size = static_cast<int>( t.m_members[team].size() );
    std::string s = nameOf( r, player );
    if ( t.m_teams > 1 ) s = teamName( team ) + ": " + s;
    if ( t.shared() ) return s + TextFormat( L( ", danach %s", ", then %s" ), nameOf( r, t.turnAfter( team, 1 ) ).c_str() );
    return s + TextFormat( L( " · Schlag %d von %d", " · shot %d of %d" ), std::min( t.m_shots[team] + 1, size ), size );
}

float teamHudHeight()
{
    return teamRound().active() ? 66.0f : 0.0f;
}

void drawTeamChoice( const ChoiceViewS &v, TeamChoiceS &c )
{
    if ( c.m_cards.empty() || !v.m_ui || !v.m_plays || !v.m_round ) return;
    const Ui    &ui = *v.m_ui;
    const float  W = Ui::viewW(), H = Ui::viewH();
    const int    n = static_cast<int>( c.m_cards.size() );
    const InsetS in = Ui::inset();
    // The tags over the balls; the marked one last, so that it lies on top.
    const Vector3 fwd = Vector3Normalize( v.m_camera.target - v.m_camera.position );
    for ( int pass = 0; pass < 2; ++pass )
        for ( int i = 0; i < n; ++i )
        {
            if ( ( i == c.m_pick ) != ( pass == 1 ) ) continue;
            const int     p = c.m_cards[static_cast<size_t>( i )].m_player;
            const Vector3 b = v.m_plays[p].ballPos();
            if ( Vector3DotProduct( b - v.m_camera.position, fwd ) < 0.4f ) continue;
            const Vector2 s = GetWorldToScreen( b, v.m_camera );
            if ( s.x < 0 || s.y < S( 90 ) || s.x > W + in.m_left || s.y > H - S( 190 ) ) continue;
            ballTag( ui, { s.x - in.m_left, s.y - in.m_top }, p, v.m_names[p], v.m_shirts[p], pass == 1, pass == 1 ? S( 4 ) * std::fabs( std::sin( c.m_time * 3.2f ) ) : 0.0f );
        }
    // The cards at the bottom: paper, or the slim display's glass.
    const bool  slim = v.m_slim;
    const Color ink = slim ? hud::Cream : Ink, soft = slim ? hud::Mist : Soft, bad = slim ? Color{ 255, 170, 140, 255 } : Color{ 178, 92, 72, 255 };
    const float gap = S( 14 ), cw = std::min( S( 236 ), ( W - S( 48 ) - gap * static_cast<float>( n - 1 ) ) / static_cast<float>( n ) ), ch = S( 112 );
    const float in01 = smooth01( c.m_time / 0.22f );
    const float y = H - S( 46 ) - ch + ( 1.0f - in01 ) * S( 60 );
    float       x = W * 0.5f - ( cw * static_cast<float>( n ) + gap * static_cast<float>( n - 1 ) ) * 0.5f;
    const std::string title = L( "Welchen Ball spielen wir weiter?", "Which ball do we play on?" );
    const float       tw = ui.width( title, S( 26 ) ) + S( 48 );
    if ( slim )
        hud::glass( { W * 0.5f - tw * 0.5f, y - S( 58 ), tw, S( 40 ) }, in01 );
    else
        ui.panel( { W * 0.5f - tw * 0.5f, y - S( 58 ), tw, S( 40 ) }, { 252, 247, 236, 235 } );
    ui.text( title, W * 0.5f, y - S( 52 ), S( 26 ), ink, AlignE::CENTER, false );
    for ( int i = 0; i < n; ++i, x += cw + gap )
    {
        TeamCardS      &card = c.m_cards[static_cast<size_t>( i )];
        const HolePlay &b = v.m_plays[card.m_player];
        const bool      on = i == c.m_pick;
        card.m_at = { x, y - ( on ? S( 6 ) : 0.0f ), cw, ch };
        const Rectangle r = card.m_at;
        if ( slim )
            hud::glass( r, in01, S( 9 ), on ? Color{ 38, 60, 48, 232 } : hud::Glass );
        else
        {
            DrawRectangleRounded( { r.x + S( 3 ), r.y + S( 5 ), r.width, r.height }, 0.16f, 8, { 0, 0, 0, 60 } );
            DrawRectangleRounded( r, 0.16f, 8, on ? Color{ 255, 250, 238, 252 } : Color{ 244, 236, 220, 232 } );
        }
        if ( on ) DrawRectangleRoundedLinesEx( r, 0.16f, 8, S( 4 ), Sun );
        const float inner = cw - S( 28 );
        drawPlayerMark( { r.x + S( 24 ), r.y + S( 26 ) }, card.m_player, v.m_shirts[card.m_player], 2.0f );
        const std::string name = v.m_names[card.m_player];
        ui.text( name, r.x + S( 42 ), r.y + S( 11 ), fitting( ui, name, S( 26 ), inner - S( 30 ) ), ink, AlignE::LEFT, false );
        const float       d = b.distanceToPin();
        const std::string to = TextFormat( L( "noch %s m", "%s m to go" ), number( d, d < 20.0f ? 1 : 0 ).c_str() );
        ui.text( to, r.x + S( 14 ), r.y + S( 42 ), fitting( ui, to, S( 23 ), inner ), ink, AlignE::LEFT, false );
        // Where it lies, and how often it was struck when that differs (a penalty).
        std::string where = surfaceName( b.lie() );
        int         least = b.strokes();
        for ( const TeamCardS &k : c.m_cards ) least = std::min( least, v.m_plays[k.m_player].strokes() );
        if ( b.strokes() > least ) where += TextFormat( L( " · +%d Strafe", " · +%d penalty" ), b.strokes() - least );
        ui.text( where, r.x + S( 14 ), r.y + S( 70 ), fitting( ui, where, S( 19 ), inner ), b.strokes() > least ? bad : soft, AlignE::LEFT, false );
        if ( i == c.m_best )
        {
            // The game's own advice: a small ribbon on the card's upper edge.
            const std::string tip = L( "Vorschlag", "Suggested" );
            const float       w = ui.width( tip, S( 18 ) ) + S( 20 );
            const Rectangle   k = { r.x + r.width - w - S( 10 ), r.y - S( 12 ), w, S( 24 ) };
            DrawRectangleRounded( k, 0.5f, 8, Leaf );
            ui.text( tip, k.x + w * 0.5f, k.y + S( 2.5f ), S( 18 ), WHITE, AlignE::CENTER, false );
        }
    }
    std::string hint = v.m_touch ? L( "Tippen: ansehen, noch einmal tippen: nehmen", "Tap: look, tap again: take it" )
                       : v.m_gamepad ? L( "Links/Rechts: anderer Ball  ·  A: nehmen", "Left/right: another ball  ·  A: take it" )
                                     : L( "Links/Rechts: anderer Ball  ·  Leertaste: nehmen", "Left/right: another ball  ·  Space: take it" );
    if ( v.m_takeBack && !v.m_touch )
        hint += TextFormat( v.m_gamepad ? L( "  ·  L3: Schlag zurück (%d)", "  ·  L3: take back (%d)" ) : L( "  ·  M: Schlag zurück (%d)", "  ·  M: take back (%d)" ),
                            v.m_mulligans );
    const float size = fitting( ui, hint, S( 20 ), W - S( 72 ) ), hw = ui.width( hint, size ) + S( 32 );
    if ( slim )
        hud::glass( { W * 0.5f - hw * 0.5f, H - S( 40 ), hw, S( 32 ) }, in01 );
    else
        DrawRectangleRounded( { W * 0.5f - hw * 0.5f, H - S( 40 ), hw, S( 32 ) }, 0.5f, 8, { 24, 44, 30, 150 } );
    ui.text( hint, W * 0.5f, H - S( 35 ), size, { 255, 252, 244, 255 }, AlignE::CENTER, false );
}

void teamCardView( const RoundS &r, CardViewS &v )
{
    const TeamRoundS &t = teamRound();
    if ( !t.active() ) return;
    for ( int k = 0; k < t.m_teams; ++k )
    {
        v.m_names[k] = teamName( k );
        v.m_long[k] = t.m_teams > 1 ? teamName( k ) + " (" + membersText( r, k ) + ")" : teamName( k );
        v.m_colors[k] = teamColor( k );
    }
    v.m_teams = true;
    if ( t.m_teams == 1 ) v.m_extra = std::string( teamModeName( t.m_mode ) ) + ": " + membersText( r, 0 );
    if ( t.m_mode == TeamModeE::BEST_BALL && t.m_taken[0] + t.m_taken[1] + t.m_taken[2] + t.m_taken[3] > 0 )
    {
        // Whose ball was played on, how often (never a ranking: just the numbers in the order they strike).
        std::string s;
        for ( int p = 0; p < t.m_players; ++p )
        {
            s += TextFormat( "%s%s %d×", s.empty() ? "" : "  ·  ", nameOf( r, p ).c_str(), t.m_taken[p] );
        }
        v.m_extra = std::string( L( "Gewählte Bälle: ", "Balls played on: " ) ) + s;
    }
}

}   // namespace evergreen
