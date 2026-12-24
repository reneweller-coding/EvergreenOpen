/**
 * @file Scorecard.cpp
 * @brief The card's sums, marks and drawing.
 * @author Rene Weller
 */
#include "Scorecard.h"

#include "Characters.h"
#include "Course.h"
#include "Lang.h"
#include "Palette.h"
#include "Platform.h"

#include <algorithm>

namespace evergreen
{

namespace
{

const Color Ink = { 52, 46, 40, 255 };
const Color Paper = { 252, 247, 236, 240 };
const Color Soft = { 120, 108, 96, 255 };
const Color Leaf = { 96, 168, 84, 255 };
const Color Berry = { 200, 110, 90, 255 };
const Color Line = { 226, 216, 198, 255 };
const Color Head = { 232, 240, 222, 255 };

/**
 * @param[in] v  design pixels
 * @return pixels
 */
float S( float v )
{
    return v * Ui::scale();
}

/**
 * @param[in] strokes  a score
 * @param[in] par      the par
 * @return "+2", "E", "-1"
 */
std::string relText( int d )
{
    return d == 0 ? "E" : TextFormat( "%+d", d );
}

}   // namespace

MarkE markFor( int strokes, int par )
{
    if ( strokes <= 0 ) return MarkE::NONE;
    if ( strokes == 1 && par > 2 ) return MarkE::EAGLE;
    const int d = strokes - par;
    if ( d <= -2 ) return MarkE::EAGLE;
    if ( d == -1 ) return MarkE::BIRDIE;
    if ( d == 1 ) return MarkE::BOGEY;
    if ( d >= 2 ) return MarkE::DOUBLE;
    return MarkE::NONE;
}

CardSumsS cardSums( const RoundS &r, int player, int first, int last )
{
    CardSumsS          s;
    const CourseSpecS &c = course( r.m_course );
    last = std::min( last, static_cast<int>( r.m_holes.size() ) );
    const std::vector<HoleScoreS> &card = r.m_card[std::clamp( player, 0, 3 )];
    for ( int i = std::max( 0, first ); i < last; ++i )
    {
        const int par = c.m_holes[r.m_holes[i]].m_par;
        s.m_par += par;
        if ( i < static_cast<int>( card.size() ) )
        {
            s.m_strokes += card[i].m_strokes;
            s.m_parPlayed += par;
            ++s.m_played;
        }
    }
    s.m_complete = s.m_played == std::max( 0, last - first );
    return s;
}

int roundWinner( const RoundS &r )
{
    if ( r.m_players <= 1 ) return 0;
    int best = -1, bestTotal = 1 << 20;
    bool tie = false;
    for ( int p = 0; p < r.m_players; ++p )
    {
        const int t = r.total( p );
        if ( t < bestTotal )
            best = p, bestTotal = t, tie = false;
        else if ( t == bestTotal )
            tie = true;
    }
    return tie ? -1 : best;
}

int cardWinner( const RoundS &r, const CardViewS &view )
{
    if ( view.m_match.empty() ) return roundWinner( r );
    return view.m_matchUp > 0 ? 0 : view.m_matchUp < 0 ? 1 : -1;
}

std::string verdictFor( int d, int holes )
{
    const float per = holes > 0 ? static_cast<float>( d ) / static_cast<float>( holes ) : 0.0f;
    if ( d <= -4 ) return L( "Eine Traumrunde – so schön kann Golf sein!", "A dream round – golf at its loveliest!" );
    if ( d < 0 ) return L( "Unter Par – wunderbar gespielt!", "Under par – lovely golf!" );
    if ( d == 0 ) return L( "Genau Par – sehr schön!", "Level par – very nice!" );
    if ( per < 0.7f ) return L( "Knapp daneben – das wird schon!", "So close – you'll get there!" );
    if ( per < 1.5f ) return L( "Eine gemütliche Runde – bis zum nächsten Mal!", "A cosy round – see you next time!" );
    return L( "Der Platz war launisch heute – morgen läuft es besser!", "The course was moody today – tomorrow will be better!" );
}

Rectangle drawScorecard( const Ui &ui, const RoundS &r, const CardViewS &view )
{
    const float        W = Ui::viewW(), H = Ui::viewH();
    const CourseSpecS &c = course( r.m_course );
    const int          n = static_cast<int>( r.m_holes.size() );
    const int          players = std::clamp( r.m_players, 1, 4 );
    const int          chunks = ( n + 8 ) / 9;
    const int          cols = std::max( 1, std::min( 9, n ) );
    const float        labelW = S( 150 ), cellW = S( 72 ), subW = S( 84 );
    const float        tableW = labelW + cols * cellW + subW + ( chunks > 1 ? subW : 0.0f );
    const float        pw = std::max( tableW + S( 60 ), S( 700 ) );
    const int          rowsPerChunk = 2 + players;
    const float        gap = S( 16 );
    const float        buttonH = view.m_button.empty() ? 0.0f : Ui::touch() ? std::max( S( 58 ), 9.0f * screenDpi() / 25.4f ) : S( 50 );
    float              footer = ( view.m_final ? S( 150 ) : S( 56 ) ) + ( buttonH > 0.0f ? buttonH + S( 14 ) : 0.0f );
    const float        head = S( view.m_extra.empty() ? 96 : 122 ), maxH = H * 0.94f;
    auto               look = [&]( int p ) -> const CharacterS & { return r.m_hasLook[p] ? r.m_look[p] : character( r.m_character[p] ); };   // a match's rival plays with another golfer's place
    auto               name = [&]( int p ) { return view.m_teams ? view.m_names[p] : look( p ).m_name; };
    auto               rowFor = [&]() { return std::min( S( 46 ), ( maxH - head - footer - gap * ( chunks - 1 ) - S( 10 ) ) / ( rowsPerChunk * chunks ) ); };
    const bool         tight = view.m_final && chunks > 1 && rowFor() < S( 32 );   // a full card in large text: the totals stand in the table alone
    if ( tight ) footer -= S( 30.0f * static_cast<float>( players > 2 ? ( players + 1 ) / 2 : players ) );
    const float        rowH = rowFor();
    const float        ph = std::min( maxH, head + rowsPerChunk * chunks * rowH + gap * ( chunks - 1 ) + footer + S( 10 ) );
    const float        px = W * 0.5f - pw * 0.5f, py = ( H - ph ) * 0.5f;
    ui.panel( { px, py, pw, ph }, Paper );
    ui.text( view.m_title, W * 0.5f, py + S( 14 ), S( 38 ), Ink, AlignE::CENTER, false );
    ui.text( TextFormat( "%s  ·  %d %s  ·  Par %d", courseName( c ), n, L( "Loch", "holes" ), cardSums( r, 0, 0, n ).m_par ), W * 0.5f,
             py + S( 58 ), S( 22 ), Soft, AlignE::CENTER, false );
    if ( !view.m_extra.empty() )
    {
        const float w = ui.width( view.m_extra, S( 20 ) ), room = pw - S( 40 );
        ui.text( view.m_extra, W * 0.5f, py + S( 86 ), w > room ? S( 20 ) * room / w : S( 20 ), Soft, AlignE::CENTER, false );
    }
    const float top = py + head;
    const float fs = std::min( S( 26 ), rowH * 0.62f );
    float       y = top;
    for ( int ch = 0; ch < chunks; ++ch )
    {
        const int   first = ch * 9, last = std::min( n, first + 9 );
        const float x0 = W * 0.5f - tableW * 0.5f;
        // The header band.
        DrawRectangleRounded( { x0, y, tableW, rowH * 2 }, 0.2f, 6, Head );
        ui.text( L( "Loch", "Hole" ), x0 + S( 12 ), y + ( rowH - fs ) * 0.5f, fs, Soft, AlignE::LEFT, false );
        ui.text( "Par", x0 + S( 12 ), y + rowH + ( rowH - fs ) * 0.5f, fs, Soft, AlignE::LEFT, false );
        for ( int i = first; i < first + cols; ++i )
        {
            const float cx = x0 + labelW + ( i - first + 0.5f ) * cellW;
            if ( i < last )
            {
                ui.text( TextFormat( "%d", r.m_holes[i] + 1 ), cx, y + ( rowH - fs ) * 0.5f, fs, Ink, AlignE::CENTER, false );
                ui.text( TextFormat( "%d", c.m_holes[r.m_holes[i]].m_par ), cx, y + rowH + ( rowH - fs ) * 0.5f, fs, Ink, AlignE::CENTER, false );
            }
        }
        const char *subName = chunks == 1 ? L( "Gesamt", "Total" ) : ch == 0 ? "Out" : "In";
        const float sx = x0 + labelW + cols * cellW + subW * 0.5f;
        const CardSumsS pc = cardSums( r, 0, first, last );
        ui.text( subName, sx, y + ( rowH - fs ) * 0.5f, fs * 0.9f, Soft, AlignE::CENTER, false );
        ui.text( TextFormat( "%d", pc.m_par ), sx, y + rowH + ( rowH - fs ) * 0.5f, fs, Ink, AlignE::CENTER, false );
        if ( chunks > 1 && ch == chunks - 1 )
        {
            const float tx = sx + subW;
            ui.text( L( "Gesamt", "Total" ), tx, y + ( rowH - fs ) * 0.5f, fs * 0.9f, Soft, AlignE::CENTER, false );
            ui.text( TextFormat( "%d", cardSums( r, 0, 0, n ).m_par ), tx, y + rowH + ( rowH - fs ) * 0.5f, fs, Ink, AlignE::CENTER, false );
        }
        for ( int p = 0; p < players; ++p )
        {
            const float ry = y + ( 2 + p ) * rowH;
            const CharacterS &g = look( p );
            if ( p % 2 == 1 ) DrawRectangleRec( { x0, ry, tableW, rowH }, { 245, 238, 224, 255 } );
            DrawCircleV( { x0 + S( 18 ), ry + rowH * 0.5f }, S( 8 ), view.m_teams ? view.m_colors[p] : g.m_shirt );
            ui.text( name( p ), x0 + S( 34 ), ry + ( rowH - fs ) * 0.5f, fs * ( view.m_teams ? 0.8f : 0.9f ), Ink, AlignE::LEFT, false );
            const std::vector<HoleScoreS> &card = r.m_card[p];
            for ( int i = first; i < last; ++i )
            {
                if ( i >= static_cast<int>( card.size() ) ) continue;
                const float cx = x0 + labelW + ( i - first + 0.5f ) * cellW, cy = ry + rowH * 0.5f;
                const int   st = card[i].m_strokes, par = c.m_holes[r.m_holes[i]].m_par;
                const MarkE m = markFor( st, par );
                const float rad = std::min( rowH * 0.42f, cellW * 0.36f );
                const Color col = m == MarkE::BIRDIE || m == MarkE::EAGLE ? paletteOr( PaletteE::READ_ON, Leaf )
                                  : m == MarkE::NONE                        ? Ink
                                                                            : paletteOr( PaletteE::OFF_PIN, Berry );
                if ( m == MarkE::BIRDIE || m == MarkE::EAGLE ) DrawRing( { cx, cy }, rad - S( 1.5f ), rad, 0, 360, 24, col );
                if ( m == MarkE::EAGLE ) DrawRing( { cx, cy }, rad - S( 6 ), rad - S( 4.5f ), 0, 360, 24, col );
                if ( m == MarkE::BOGEY || m == MarkE::DOUBLE )
                {
                    DrawRectangleLinesEx( { cx - rad, cy - rad, rad * 2, rad * 2 }, S( 1.5f ), col );
                    if ( m == MarkE::DOUBLE )
                        DrawRectangleLinesEx( { cx - rad + S( 4 ), cy - rad + S( 4 ), ( rad - S( 4 ) ) * 2, ( rad - S( 4 ) ) * 2 }, S( 1.5f ), col );
                }
                ui.text( TextFormat( "%d", st ), cx, cy - fs * 0.55f, fs, col, AlignE::CENTER, false );
            }
            const CardSumsS ps = cardSums( r, p, first, last );
            if ( ps.m_played > 0 ) ui.text( TextFormat( "%d", ps.m_strokes ), sx, ry + ( rowH - fs ) * 0.5f, fs, Ink, AlignE::CENTER, false );
            if ( chunks > 1 && ch == chunks - 1 && r.m_card[p].size() > 0 )
                ui.text( TextFormat( "%d", r.total( p ) ), sx + subW, ry + ( rowH - fs ) * 0.5f, fs, Ink, AlignE::CENTER, false );
        }
        DrawLineEx( { x0, y + ( 2 + players ) * rowH }, { x0 + tableW, y + ( 2 + players ) * rowH }, S( 1.5f ), Line );
        y += ( rowsPerChunk ) * rowH + gap;
    }
    // The footer: the totals against par, the verdict.
    const float fy = y - gap + S( 10 );
    if ( view.m_final )
    {
        const int winner = cardWinner( r, view );
        for ( int p = 0; p < ( tight ? 0 : players ); ++p )
        {
            const int         d = r.total( p ) - r.parSoFar( p );
            const std::string line = TextFormat( L( "%s: %d Schläge (%s)", "%s: %d strokes (%s)" ), ( view.m_teams ? view.m_long[p] : name( p ) ).c_str(), r.total( p ), relText( d ).c_str() );
            const float       lx = players > 2 ? px + pw * ( ( p % 2 ) ? 0.52f : 0.08f ) : W * 0.5f;
            const float       ly = fy + ( players > 2 ? ( p / 2 ) * S( 30 ) : p * S( 30 ) );
            ui.text( line, lx, ly, S( 22 ), p == winner && players > 1 ? Leaf : Ink, players > 2 ? AlignE::LEFT : AlignE::CENTER, false );
        }
        std::string verdict;
        if ( !view.m_match.empty() ) verdict = view.m_match;
        else if ( players == 1 ) verdict = verdictFor( r.total( 0 ) - r.parSoFar( 0 ), n );
        else if ( winner >= 0 )
            verdict = TextFormat( L( "%s gewinnt – schön gespielt, ihr alle!", "%s wins – lovely golf, all of you!" ), name( winner ).c_str() );
        else
            verdict = L( "Unentschieden – ein gerechter Ausgang!", "A tie – a fair result!" );
        ui.text( verdict, W * 0.5f, py + ph - S( 88 ) - ( buttonH > 0.0f ? buttonH + S( 14 ) : 0.0f ), S( 28 ), Leaf, AlignE::CENTER, false );
    }
    if ( buttonH > 0.0f )
    {
        const float     bw = std::min( pw - S( 60 ), ui.width( view.m_button, S( 24 ) ) + S( 70 ) );
        const Rectangle b = { W * 0.5f - bw * 0.5f, py + ph - S( 54 ) - buttonH, bw, buttonH };
        DrawRectangleRounded( b, 0.45f, 8, Leaf );
        ui.text( view.m_button, W * 0.5f, b.y + ( buttonH - S( 29 ) ) * 0.5f, S( 24 ), WHITE, AlignE::CENTER, false );
        if ( view.m_buttonAt ) *view.m_buttonAt = b;
    }
    if ( !view.m_hint.empty() ) ui.text( view.m_hint, W * 0.5f, py + ph - S( 44 ), S( 20 ), Soft, AlignE::CENTER, false );
    return { px, py, pw, ph };
}

}   // namespace evergreen
