/**
 * @file StoryGame.cpp
 * @brief The stories in a competition (StoryGame.h).
 * @author Rene Weller
 */
#include "StoryGame.h"

#include "Achievements.h"
#include "Characters.h"
#include "Course.h"
#include "Crowd.h"
#include "Events.h"
#include "GameHud.h"
#include "HudStyle.h"
#include "Lang.h"
#include "MathUtil.h"
#include "MenuUtil.h"
#include "Rivals.h"
#include "Round.h"
#include "Story.h"
#include "StoryStickers.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace evergreen
{

namespace
{

using menu::Ink;
using menu::Paper;
using menu::S;
using menu::Soft;

/** @brief What is being said. */
struct SayingS
{
    int         m_host = -1;        ///< who greeted (they tell a chapter after the round)
    std::string m_greeting;         ///< what they say
    double      m_since = -1.0;     ///< when it came up on the screen (< 0: not yet)
    int         m_news = -1;        ///< a chapter was told: whose
    int         m_standHole = -1;   ///< the hole the state of play is written for
    std::string m_stand;            ///< ... and how it stands
    std::string m_standHead;        ///< ... its heading
    int         m_standWho = -1;    ///< ... whose portrait
};

SayingS g_say;   ///< what is being said

constexpr double GreetingTime = 7.5;   ///< seconds a greeting stays

/** @return a player finished the k-th hole of the round under par */
bool underPar( const RoundS &round, int player, size_t k )
{
    const std::vector<HoleSpecS> &holes = course( round.m_course ).m_holes;
    if ( k >= round.m_card[player].size() || k >= round.m_holes.size() || round.m_holes[k] < 0 ||
         round.m_holes[k] >= static_cast<int>( holes.size() ) )
        return false;
    const int strokes = round.m_card[player][k].m_strokes;
    return strokes > 0 && strokes < holes[static_cast<size_t>( round.m_holes[k] )].m_par;
}

/** @return the holes a player finished under par */
int birdiesOf( const RoundS &round, int player )
{
    int n = 0;
    for ( size_t k = 0; k < round.m_card[player].size(); ++k ) n += underPar( round, player, k ) ? 1 : 0;
    return n;
}

/** @return a colour with its alpha scaled */
Color faded( Color c, float a )
{
    c.a = static_cast<unsigned char>( std::clamp( static_cast<float>( c.a ) * a, 0.0f, 255.0f ) );
    return c;
}

/** @return what a rival says after a round, with their name before it */
std::string spoken( int who, const StoryRoundS &f )
{
    return std::string( rivalName( who ) ) + L( ": „", ": \"" ) + storyAfter( who, f ) + L( "“", "\"" );
}

/** @brief What a chapter told sets off: the page's news, the stickers. */
void chapterTold( const SettingsS &s, int who, int chapter, bool news )
{
    if ( chapter < 0 ) return;
    if ( news ) g_say.m_news = who;
    tourMoment( TourStickerE::STORY );
    if ( chapter == StorySteps - 1 ) tourMoment( TourStickerE::FRIEND );
    int met = 0;
    for ( int r = 0; r < rivalCount(); ++r ) met += storyMet( s, r ) > 0 ? 1 : 0;
    if ( met >= 8 ) tourMoment( TourStickerE::EIGHT );
    if ( const int f = storyFriend( who ); f >= 0 && storyMet( s, f ) > 0 ) tourMoment( TourStickerE::PAIR );
}

/** @return how it stands before a hole that can end the event: g_say's card is written anew for each hole */
void writeStand( const RoundS &round )
{
    if ( g_say.m_standHole == round.m_current ) return;
    g_say.m_standHole = round.m_current;
    g_say.m_stand.clear();
    const bool last = round.m_current == static_cast<int>( round.m_holes.size() ) - 1;
    g_say.m_standHead =
        last ? L( "Das letzte Loch", "The last hole" ) : L( "Es geht ums Ganze", "It's all to play for" );
    const int watcher = crowdRival();
    if ( const MatchS *m = eventMatch() )
    {
        g_say.m_stand = storyStandMatch( m->m_up, matchHolesLeft( *m ), eventRival() );
        g_say.m_standWho = eventRival();
    }
    else if ( const TournamentS *t = last ? eventTournament() : nullptr )
    {
        const std::vector<LeaderRowS> rows = leaderboard( *t, static_cast<int>( t->m_player.size() ) );
        const int                     k = storyClosestRow( rows );
        if ( k < 0 ) return;
        int own = 0, pos = 1;
        for ( const LeaderRowS &r : rows )
            if ( r.m_who < 0 ) own = r.m_toPar, pos = r.m_pos;
        const LeaderRowS &closest = rows[static_cast<size_t>( k )];
        g_say.m_standWho = t->m_field[static_cast<size_t>( closest.m_who )];
        g_say.m_stand = storyStandTour( pos, closest.m_toPar - own, g_say.m_standWho, own - rows.front().m_toPar );
    }
    if ( !g_say.m_stand.empty() && watcher >= 0 )
        g_say.m_stand += std::string( " " ) + TextFormat( L( "%s schaut am Grün zu.", "%s is watching at the green." ),
                                                          rivalName( watcher ) );
}

/** @brief The greeting before the first hole, the state of play before the last one. */
void drawStoryHud( const HudContextS &h )
{
    if ( !h.m_round || h.m_paused || h.m_photo ) return;
    const EventKindE k = eventKind();
    if ( k != EventKindE::TOURNAMENT && k != EventKindE::MATCH ) return;
    const Ui   &ui = *h.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    const bool  intro = h.m_intro >= 0.0f;
    const float width = std::min( S( h.m_slim ? 520 : 590 ), W * 0.5f - S( 40 ) );
    // In the flyover at the lower right, over the line about skipping it.
    const float right = h.m_slim ? W - S( hud::Edge ) : W - S( 30 ), foot = H - S( h.m_slim ? hud::Edge + 34.0f + hud::Gap : 62.0f );
    const float in =
        intro ? smooth01( ( h.m_intro - 0.06f ) / 0.12f ) * ( 1.0f - smooth01( ( h.m_intro - 0.86f ) / 0.12f ) ) : 1.0f;
    if ( h.m_round->m_current == 0 && h.m_strokes == 0 && !g_say.m_greeting.empty() )
    {
        const double now = GetTime();
        if ( g_say.m_since < 0.0 ) g_say.m_since = now;
        const float age = static_cast<float>( now - g_say.m_since );
        const float out = 1.0f - smooth01( ( age - static_cast<float>( GreetingTime ) ) / 0.5f );
        if ( intro )
            storyCard( ui, right - width, foot, true, width, g_say.m_host, rivalName( g_say.m_host ), g_say.m_greeting, in,
                       h.m_slim );
        else if ( h.m_slim )
            return;   // slimGreeting(): under the hole's line, after the match's or the tournament's own line
        else if ( h.m_aiming && out > 0.0f && toastsPending() == 0 )
            // At the right under the map and the weather (with large text beside them), clear of the golfer and the pin; between the buttons on a phone.
            storyCard( ui, h.m_touch ? ( h.m_toastX >= 0.0f ? h.m_toastX : W * 0.5f - S( 215 ) ) : W - S( 20 + 430 ) - ( H < S( 710 ) ? S( 150 ) : 0.0f ),
                       h.m_touch ? std::max( h.m_toastY, S( 128 ) ) : H - S( 234 ), !h.m_touch, S( 430 ), g_say.m_host, rivalName( g_say.m_host ), g_say.m_greeting,
                       out * smooth01( age / 0.4f ) );
        return;
    }
    if ( !intro ) return;
    writeStand( *h.m_round );
    if ( !g_say.m_stand.empty() )
        storyCard( ui, right - width, foot, true, width, g_say.m_standWho, g_say.m_standHead, g_say.m_stand, in,
                   h.m_slim );
}

/** @brief The slim display's greeting while aiming: a small portrait and the words in the column under the hole's line. */
void slimGreeting( const HudContextS &h )
{
    if ( !h.m_slim || !h.m_round || h.m_paused || h.m_photo || h.m_intro >= 0.0f || !h.m_aiming ) return;
    if ( h.m_round->m_current != 0 || h.m_strokes != 0 || g_say.m_greeting.empty() || g_say.m_since < 0.0 ) return;
    if ( toastsPending() > 0 ) return;
    using namespace hud;
    const float age = static_cast<float>( GetTime() - g_say.m_since ),
                a = smooth01( age / 0.4f ) * ( 1.0f - smooth01( ( age - static_cast<float>( GreetingTime ) ) / 0.5f ) );
    if ( a <= 0.0f ) return;
    const Ui             &ui = *h.m_ui;
    const float           rim = px( 27 ), lead = px( 14 ) + 2.0f * rim + px( 12 );
    std::vector<SlipRowS> rows = { { rivalName( g_say.m_host ), Mist, 18.0f } };
    for ( const SlipRowS &row : slipRows( ui, g_say.m_greeting, 19.0f, px( 250 ), Cream ) ) rows.push_back( row );
    float w = 0.0f, high = px( 14 );
    for ( const SlipRowS &row : rows )
        w = std::max( w, ui.width( row.m_text, pt( row.m_size ) ) ), high += pt( row.m_size ) * 1.28f;
    const Rectangle r = underHole( h, lead + w + px( 16 ), std::max( high, 2.0f * rim + px( 20 ) ) );
    glass( r, a );
    storyPortrait( { r.x + px( 14 ) + rim, r.y + r.height * 0.5f }, rim, g_say.m_host, a );
    float y = r.y + ( r.height - high ) * 0.5f + px( 7 );
    for ( const SlipRowS &row : rows )
    {
        const float line = pt( row.m_size ) * 1.28f;
        textAt( ui, row.m_text, r.x + lead, y + line * 0.5f, pt( row.m_size ), hud::faded( row.m_color, a ) );
        y += line;
    }
}

const HudRegistrarS g_storyHud( "story", 13, &drawStoryHud );      ///< registers the card
const HudRegistrarS g_greetHud( "greeting", 27, &slimGreeting );   ///< ... and the slim display's greeting, after the other lines

/** @return the shoulders' upper edge at x (both in radii of the frame) */
float shoulder( float x )
{
    const float k = std::clamp( std::fabs( x ) / 0.72f, 0.0f, 1.0f );
    return 0.50f + 0.34f * k * k * k;
}

}   // namespace

void storyEventStart( const SettingsS &s, const std::vector<int> &field, unsigned seed )
{
    g_say = SayingS{};
    g_say.m_host = storyHost( s, field, seed );
    g_say.m_greeting = storyGreeting( s, g_say.m_host );
}

void storyEventQuit()
{
    g_say = SayingS{};
}

void storyTournamentOver( const TournamentS &t, const RoundS &round, SettingsS &s, bool recording, EventResultS &res )
{
    const int host = g_say.m_host;
    g_say.m_greeting.clear();
    // Who stood at the last green: the closest rival before it was played.
    const std::vector<LeaderRowS> before = leaderboard( t, std::max( 0, t.holesTotal() - 1 ) );
    const int                     k = storyClosestRow( before );
    const int watcher = k >= 0 ? t.m_field[static_cast<size_t>( before[static_cast<size_t>( k )].m_who )] : -1;
    int       own = 0;
    bool      cup = false;
    for ( const LeaderRowS &r : res.m_board )
        if ( r.m_who < 0 ) own = r.m_toPar, cup = r.m_pos == 1;
    auto marginOf = [&]( int who )
    {
        for ( const LeaderRowS &r : res.m_board )
            if ( r.m_who >= 0 && r.m_who < static_cast<int>( t.m_field.size() ) &&
                 t.m_field[static_cast<size_t>( r.m_who )] == who )
                return r.m_toPar - own;
        return 0;
    };
    if ( host >= 0 )
    {
        StoryRoundS f;
        f.m_margin = marginOf( host );
        f.m_birdies = birdiesOf( round, 0 );
        f.m_cup = cup;
        res.m_sayer = host;
        res.m_says = spoken( host, f );
    }
    if ( !recording ) return;
    if ( watcher >= 0 && watcher != host )
        chapterTold( s, watcher, storyTell( s, watcher, marginOf( watcher ) > 0 ), true );
    if ( host >= 0 )
        chapterTold( s, host, storyTell( s, host, marginOf( host ) > 0 ), true );   // last: the page opens on them
    if ( watcher >= 0 ) tourMoment( TourStickerE::LAST_GREEN );
    if ( !round.m_card[0].empty() && underPar( round, 0, round.m_card[0].size() - 1 ) )
        tourMoment( TourStickerE::APPLAUSE );
}

void storyMatchOver( const MatchS &m, int who, const RoundS &round, SettingsS &s, bool recording, EventResultS &res )
{
    g_say.m_greeting.clear();
    StoryRoundS f;
    f.m_match = true;
    f.m_margin = m.m_up;
    f.m_result = matchResultText( m );
    f.m_birdies = birdiesOf( round, 0 );
    res.m_sayer = who;
    res.m_says = spoken( who, f );
    if ( !recording ) return;
    chapterTold( s, who, storyTell( s, who, m.m_up > 0 ), true );
    if ( m.m_played == m.m_total ) tourMoment( TourStickerE::DISTANCE );
    int up = 0, lowest = 0;
    for ( int v : m.m_results ) up += v, lowest = std::min( lowest, up );
    if ( m.m_up > 0 && lowest <= -2 ) tourMoment( TourStickerE::COMEBACK );
    if ( !round.m_card[0].empty() && underPar( round, 0, round.m_card[0].size() - 1 ) )
        tourMoment( TourStickerE::APPLAUSE );
}

std::string storySample( int who, const MatchS &m )
{
    StoryRoundS f;
    f.m_match = true;
    f.m_margin = m.m_up;
    f.m_result = matchResultText( m );
    f.m_birdies = 1;
    return spoken( who, f );
}

std::string storySample( int who, const std::vector<LeaderRowS> &board, int entry )
{
    StoryRoundS f;
    int         own = 0, theirs = 0;
    for ( const LeaderRowS &r : board )
    {
        if ( r.m_who < 0 ) own = r.m_toPar, f.m_cup = r.m_pos == 1;
        if ( r.m_who == entry ) theirs = r.m_toPar;
    }
    f.m_margin = theirs - own;
    f.m_birdies = 2;
    return spoken( who, f );
}

int storyTakeNews()
{
    const int n = g_say.m_news;
    g_say.m_news = -1;
    return n;
}

bool storyNews()
{
    return g_say.m_news >= 0;
}

int storyClosestRow( const std::vector<LeaderRowS> &rows )
{
    int own = 0;
    for ( const LeaderRowS &r : rows )
        if ( r.m_who < 0 ) own = r.m_toPar;
    int best = -1, gap = 1000000;
    for ( size_t i = 0; i < rows.size(); ++i )
    {
        if ( rows[i].m_who < 0 ) continue;
        const int d =
            2 * std::abs( rows[i].m_toPar - own ) + ( rows[i].m_toPar > own ? 1 : 0 );   // ahead rather than behind
        if ( d < gap ) gap = d, best = static_cast<int>( i );
    }
    return best;
}

std::string storyGapLine( const TournamentS &t, const std::vector<LeaderRowS> &rows )
{
    const int k = storyClosestRow( rows );
    if ( k < 0 || rows[static_cast<size_t>( k )].m_who >= static_cast<int>( t.m_field.size() ) ) return "";
    const LeaderRowS &r = rows[static_cast<size_t>( k )];
    int               own = 0;
    for ( const LeaderRowS &o : rows )
        if ( o.m_who < 0 ) own = o.m_toPar;
    const int         gap = r.m_toPar - own;
    const char *const who = rivalName( t.m_field[static_cast<size_t>( r.m_who )] );
    if ( gap == 0 ) return TextFormat( L( "Letztes Loch · gleichauf mit %s", "Last hole · level with %s" ), who );
    if ( std::abs( gap ) == 1 )
        return TextFormat( gap > 0 ? L( "Letztes Loch · 1 Schlag vor %s", "Last hole · 1 stroke ahead of %s" )
                                   : L( "Letztes Loch · 1 Schlag hinter %s", "Last hole · 1 stroke behind %s" ),
                           who );
    return TextFormat( gap > 0 ? L( "Letztes Loch · %d Schläge vor %s", "Last hole · %d strokes ahead of %s" )
                               : L( "Letztes Loch · %d Schläge hinter %s", "Last hole · %d strokes behind %s" ),
                       std::abs( gap ), who );
}

void storyPortrait( Vector2 c, float r, int who, float alpha )
{
    const CharacterS p = rivalCharacter( who );
    const FigureS   &f = p.m_figure;
    auto             tint = [&]( Color k ) { return faded( k, alpha ); };
    auto             at = [&]( float x, float y ) { return Vector2{ c.x + x * r, c.y + y * r }; };
    auto             shade = []( Color k, float m )
    {
        return Color{ static_cast<unsigned char>( k.r * m ), static_cast<unsigned char>( k.g * m ),
                      static_cast<unsigned char>( k.b * m ), k.a };
    };
    auto oval = [&]( float x, float y, float rx, float ry, Color k )
    {
        const Vector2 v = at( x, y );
        DrawEllipse( static_cast<int>( v.x ), static_cast<int>( v.y ), rx * r, ry * r, tint( k ) );
    };
    DrawCircleV( c, r, tint( { 206, 230, 238, 255 } ) );
    // Hair that falls behind the head.
    const Color hair = f.m_hairColor, skin = p.m_skin;
    if ( f.m_hair == HairE::LONG ) oval( 0.0f, 0.06f, 0.52f, 0.52f, hair );
    if ( f.m_hair == HairE::PONYTAIL ) oval( 0.46f, 0.12f, 0.17f, 0.34f, hair );
    if ( f.m_hair == HairE::BUNS )
        oval( -0.40f, -0.44f, 0.19f, 0.19f, hair ), oval( 0.40f, -0.44f, 0.19f, 0.19f, hair );
    // The shoulders, cut off by the frame.
    constexpr int Steps = 20;
    for ( int i = 0; i < Steps; ++i )
    {
        const float x0 = -0.72f + 1.44f * static_cast<float>( i ) / Steps,
                    x1 = -0.72f + 1.44f * static_cast<float>( i + 1 ) / Steps;
        const float b0 = std::sqrt( std::max( 0.0f, 0.985f - x0 * x0 ) ),
                    b1 = std::sqrt( std::max( 0.0f, 0.985f - x1 * x1 ) );
        const float t0 = std::min( shoulder( x0 ), b0 ), t1 = std::min( shoulder( x1 ), b1 );
        DrawTriangle( at( x0, t0 ), at( x0, b0 ), at( x1, b1 ), tint( p.m_shirt ) );
        DrawTriangle( at( x0, t0 ), at( x1, b1 ), at( x1, t1 ), tint( p.m_shirt ) );
    }
    oval( 0.0f, 0.50f, 0.20f, 0.10f, f.m_top2 );   // the collar
    // The head: big and round as the figures' are.
    oval( -0.46f, 0.02f, 0.08f, 0.11f, shade( skin, 0.94f ) );
    oval( 0.46f, 0.02f, 0.08f, 0.11f, shade( skin, 0.94f ) );
    oval( 0.0f, 0.0f, 0.46f, 0.47f, skin );
    if ( f.m_beard > 0.0f )
    {
        oval( 0.0f, 0.24f, 0.36f + 0.05f * f.m_beard, 0.16f + 0.08f * f.m_beard, hair );
        oval( 0.0f, 0.10f, 0.30f, 0.14f, skin );
    }
    // The hair on top, then the hat.
    const bool bare = f.m_headwear == HeadwearE::NONE || f.m_headwear == HeadwearE::VISOR;
    if ( f.m_hair != HairE::NONE )
    {
        DrawCircleSector( at( 0.0f, -0.04f ), 0.49f * r, 188.0f, 352.0f, 24, tint( hair ) );
        if ( f.m_hair == HairE::PARTED ) oval( -0.16f, -0.24f, 0.26f, 0.12f, hair );
        if ( f.m_hair == HairE::LONG || f.m_hair == HairE::PONYTAIL ) oval( 0.18f, -0.22f, 0.26f, 0.12f, hair );
        oval( 0.0f, -0.10f, 0.36f, 0.10f, skin );
    }
    const Color cap = p.m_cap, cap2 = f.m_headwear2;
    if ( !bare )
    {
        const float top = f.m_headwear == HeadwearE::BOBBLE ? 0.56f : 0.52f;
        DrawCircleSector( at( 0.0f, -0.12f ), top * r, 180.0f, 360.0f, 28, tint( cap ) );
        if ( f.m_headwear == HeadwearE::BOBBLE )
        {
            DrawRectangleRounded( { c.x - 0.56f * r, c.y - 0.24f * r, 1.12f * r, 0.16f * r }, 0.6f, 6, tint( cap2 ) );
            oval( 0.0f, -0.70f, 0.15f, 0.15f, cap2 );
        }
        else if ( f.m_headwear == HeadwearE::BUCKET )
        {
            DrawRectangleRounded( { c.x - 0.50f * r, c.y - 0.32f * r, 1.00f * r, 0.13f * r }, 0.4f, 6, tint( cap2 ) );
            oval( 0.0f, -0.16f, 0.70f, 0.11f, shade( cap, 0.93f ) );
        }
        else if ( f.m_headwear == HeadwearE::CAPBACK )
            DrawRectangleRounded( { c.x - 0.52f * r, c.y - 0.22f * r, 1.04f * r, 0.12f * r }, 0.6f, 6,
                                  tint( shade( cap, 0.85f ) ) );
        else
            oval( 0.0f, -0.15f, 0.44f, 0.09f, f.m_headwear == HeadwearE::FLATCAP ? shade( cap, 0.82f ) : cap2 );
    }
    if ( f.m_headwear == HeadwearE::VISOR )
    {
        DrawRectangleRounded( { c.x - 0.50f * r, c.y - 0.30f * r, 1.00f * r, 0.13f * r }, 0.5f, 6, tint( cap ) );
        oval( 0.0f, -0.16f, 0.46f, 0.09f, cap2 );
    }
    // The face: two bright eyes, cheeks, a smile.
    const Color dark = { 52, 42, 38, 255 };
    for ( float side : { -1.0f, 1.0f } )
    {
        oval( side * 0.17f, 0.05f, 0.060f * f.m_eyes, 0.080f * f.m_eyes, dark );
        oval( side * 0.17f + 0.02f, 0.02f, 0.020f, 0.024f, { 255, 255, 255, 255 } );
        oval( side * 0.29f, 0.17f, 0.075f, 0.050f, { 240, 128, 112, 110 } );
        if ( f.m_glasses )
            DrawRing( at( side * 0.17f, 0.05f ), 0.125f * r, 0.155f * r, 0.0f, 360.0f, 24, tint( dark ) );
    }
    if ( f.m_glasses ) DrawLineEx( at( -0.04f, 0.04f ), at( 0.04f, 0.04f ), 0.03f * r, tint( dark ) );
    oval( 0.0f, 0.13f, 0.040f, 0.032f, shade( skin, 0.86f ) );
    DrawRing( at( 0.0f, 0.14f ), 0.115f * r, 0.150f * r, 25.0f, 155.0f, 16, tint( { 176, 74, 66, 255 } ) );
    DrawRing( c, 0.955f * r, 1.06f * r, 0.0f, 360.0f, 48, tint( { 255, 252, 244, 255 } ) );
}

void storyCard( const Ui &ui, float left, float edge, bool below, float width, int who, const std::string &head,
                const std::string &text, float alpha, bool slim )
{
    if ( alpha <= 0.0f ) return;
    const float                    rim = S( slim ? 36 : 40 ), pad = S( 16 ), size = S( 23 );
    const float                    x = left + pad + 2.0f * rim + S( 16 );
    const std::vector<std::string> rows = menu::wrap( ui, text, size, left + width - S( 20 ) - x );
    const float     high = std::max( 2.0f * rim + 2.0f * pad - S( 6 ),
                                     S( 42 ) + static_cast<float>( rows.size() ) * size * 1.22f + S( 12 ) );
    const Rectangle r = { left, below ? edge - high : edge, width, high };
    if ( slim )
        hud::glass( r, alpha, S( 20 ), { 22, 34, 29, 200 } );
    else
    {
        DrawRectangleRounded( { r.x + S( 4 ), r.y + S( 6 ), r.width, r.height }, 0.22f, 10,
                              faded( { 0, 0, 0, 70 }, alpha ) );
        DrawRectangleRounded( r, 0.22f, 10, faded( { Paper.r, Paper.g, Paper.b, 244 }, alpha ) );
    }
    storyPortrait( { r.x + pad + rim, r.y + r.height * 0.5f }, rim, who, alpha );
    ui.text( head, x, r.y + S( 11 ), S( 20 ), faded( slim ? hud::Mist : Soft, alpha ), AlignE::LEFT, false );
    float y = r.y + S( 36 );
    for ( const std::string &row : rows )
    {
        ui.text( row, x, y, size, faded( slim ? hud::Cream : Ink, alpha ), AlignE::LEFT, false );
        y += size * 1.22f;
    }
}

}   // namespace evergreen
