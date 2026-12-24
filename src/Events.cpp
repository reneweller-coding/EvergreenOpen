/**
 * @file Events.cpp
 * @brief The running event (tournament, match, drill, the career's event), the hooks the game calls, the cards
 *        between holes and the event's HUD line.
 * @author Rene Weller
 */
#include "Events.h"

#include "Cosy.h"

#include "Achievements.h"
#include "Clubhouse.h"
#include "Course.h"
#include "GameHud.h"
#include "GhostPlay.h"
#include "HudStyle.h"
#include "Lang.h"
#include "MenuUtil.h"
#include "Rivals.h"
#include "Steam.h"
#include "StoryGame.h"
#include "WeekCup.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

namespace evergreen
{

namespace
{

using namespace menu;

/** @brief What is asked for and what runs. */
struct SessionS
{
    EventKindE    m_kind = EventKindE::NONE;
    bool          m_pending = false;      ///< asked for, not started
    bool          m_running = false;      ///< being played
    int           m_career = -1;          ///< the tour event, or -1
    int           m_course = 0;
    int           m_holes = 18;
    bool          m_back9 = false;
    int           m_rounds = 1;
    int           m_difficulty = 1;
    int           m_fieldSize = 11;
    unsigned      m_seed = 1;
    int           m_rival = -1;
    DrillE        m_drill = DrillE::RANGE;
    TournamentS   m_tour;
    MatchS        m_match;
    DrillSessionS m_session;
    std::unique_ptr<Autopilot> m_pilot;   ///< the match's rival
    std::string   m_title;
};

SessionS     g_s;        ///< the session
/// The field's rounds. Never destroyed: eventShutdown() stops its thread before the program ends, so no static
/// destructor (of the course or rival registries it reads) can race a running worker.
FieldSim    &g_sim = *new FieldSim;
EventResultS g_result;   ///< the last result

/** @return a stretch of holes (the front or the back nine, or all) */
std::vector<int> holesOf( int c, int holes, bool back9 )
{
    const int        n = static_cast<int>( course( c ).m_holes.size() );
    const int        len = std::min( holes, n );
    const int        from = back9 ? std::max( 0, n - len ) : 0;
    std::vector<int> h;
    for ( int i = 0; i < len; ++i ) h.push_back( from + i );
    return h;
}

/** @return a course's index by id (0 if unknown) */
int courseByID( const std::string &id )
{
    for ( int i = 0; i < courseCount(); ++i )
        if ( course( i ).m_id == id ) return i;
    return 0;
}

const Color Gold = { 246, 186, 72, 255 };

}   // namespace

void eventRequestTournament( int c, int holes, bool back9, int rounds, int difficulty, int fieldSize, unsigned seed, int career )
{
    g_s.m_kind = EventKindE::TOURNAMENT;
    g_s.m_pending = true;
    g_s.m_course = std::clamp( c, 0, std::max( 0, courseCount() - 1 ) );
    g_s.m_holes = holes;
    g_s.m_back9 = back9;
    g_s.m_rounds = std::clamp( rounds, 1, 2 );
    g_s.m_difficulty = std::clamp( difficulty, 0, 2 );
    g_s.m_fieldSize = std::clamp( fieldSize, 1, 15 );
    g_s.m_seed = seed;
    g_s.m_career = career;
    g_s.m_title = career >= 0 ? tourEventName( career ) : L( "Turnier", "Tournament" );
}

void eventRequestMatch( int c, int holes, bool back9, int rivalIdx, unsigned seed, int career )
{
    g_s.m_kind = EventKindE::MATCH;
    g_s.m_pending = true;
    g_s.m_course = std::clamp( c, 0, std::max( 0, courseCount() - 1 ) );
    g_s.m_holes = holes;
    g_s.m_back9 = back9;
    g_s.m_rival = std::clamp( rivalIdx, 0, std::max( 0, rivalCount() - 1 ) );
    g_s.m_seed = seed;
    g_s.m_career = career;
    g_s.m_title = career >= 0 ? tourEventName( career ) : L( "Lochspiel", "Match play" );
}

void eventRequestDrill( DrillE drill, int c, unsigned seed )
{
    g_s.m_kind = EventKindE::TRAINING;
    g_s.m_pending = true;
    g_s.m_drill = drill;
    g_s.m_course = std::clamp( c, 0, std::max( 0, courseCount() - 1 ) );
    g_s.m_seed = seed;
    g_s.m_career = -1;
    g_s.m_title = drillName( drill );
}

bool eventRequestCareer( const SettingsS &s, unsigned seed )
{
    const int e = careerNext( s );
    if ( e >= tourEventCount() ) return false;
    const TourEventS &ev = tourEvent( e );
    const int         c = courseByID( ev.m_course );
    const unsigned    sd = seed * 131u + static_cast<unsigned>( e ) * 977u + static_cast<unsigned>( careerSeasons( s ) ) * 7u;
    if ( ev.m_match )
        eventRequestMatch( c, ev.m_holes, ev.m_back9, std::max( 0, rivalIndex( ev.m_opponent ) ), sd, e );
    else
        eventRequestTournament( c, ev.m_holes, ev.m_back9, 1, ev.m_difficulty, ev.m_fieldSize, sd, e );
    return true;
}

bool eventRequestFromEnv( const SettingsS &s, int c )
{
    const char *e = std::getenv( "EVERGREEN_EVENT" );
    if ( !e || !*e ) return false;
    const std::string n = e;
    const int         cr = c >= 0 ? c : s.m_course;
    if ( n == "tournament" ) eventRequestTournament( cr, 18, false, 1, 1, 11, 7 );
    else if ( n == "tournament9" ) eventRequestTournament( cr, 9, false, 1, 1, 11, 7 );
    else if ( n == "tournament3" ) eventRequestTournament( cr, 3, true, 1, 1, 11, 7 );   // the last three holes: soon at the end
    else if ( n == "match3" ) eventRequestMatch( cr, 3, true, std::max( 0, rivalIndex( "greta" ) ), 7 );
    else if ( n == "match9" ) eventRequestMatch( cr, 9, false, std::max( 0, rivalIndex( "greta" ) ), 7 );
    else if ( n == "match" ) eventRequestMatch( cr, 18, false, std::max( 0, rivalIndex( "greta" ) ), 7 );
    else if ( n == "career" ) return eventRequestCareer( s, 7 );
    else if ( n == "range" ) eventRequestDrill( DrillE::RANGE, cr, 7 );
    else if ( n == "putting" ) eventRequestDrill( DrillE::PUTTING, cr, 7 );
    else if ( n == "approach" ) eventRequestDrill( DrillE::APPROACH, cr, 7 );
    else if ( n == "longest" ) eventRequestDrill( DrillE::LONGEST, cr, 7 );
    else if ( n == "nearest" ) eventRequestDrill( DrillE::NEAREST, cr, 7 );
    else if ( n == "daily" ) eventRequestDrill( DrillE::DAILY, cr, 7 );
    else if ( n == "target" ) eventRequestDrill( DrillE::TARGET, cr, 7 );
    else return false;
    return true;
}

bool eventPending()
{
    return g_s.m_pending;
}

EventKindE eventKind()
{
    return g_s.m_running ? g_s.m_kind : EventKindE::NONE;
}

const EventResultS &eventResult()
{
    return g_result;
}

const DrillSessionS *eventDrill()
{
    return g_s.m_running && g_s.m_kind == EventKindE::TRAINING ? &g_s.m_session : nullptr;
}

const TournamentS *eventTournament()
{
    if ( !g_s.m_running || g_s.m_kind != EventKindE::TOURNAMENT ) return nullptr;
    g_sim.copyInto( g_s.m_tour );
    return &g_s.m_tour;
}

const MatchS *eventMatch()
{
    return g_s.m_running && g_s.m_kind == EventKindE::MATCH ? &g_s.m_match : nullptr;
}

int eventRival()
{
    return g_s.m_kind == EventKindE::MATCH ? g_s.m_rival : -1;
}

bool eventSetupRound( RoundS &round, const SettingsS &s )
{
    if ( !g_s.m_pending )
    {
        // Free play: whatever ran before is over.
        g_sim.stop();
        setActiveDrill( nullptr );
        g_s.m_running = false;
        g_s.m_kind = EventKindE::NONE;
        storyEventQuit();
        return false;
    }
    g_s.m_pending = false;
    g_s.m_running = true;
    g_result = EventResultS{};
    RoundS r;
    r.m_course = g_s.m_course;
    r.m_holes = holesOf( g_s.m_course, g_s.m_holes, g_s.m_back9 );
    r.m_players = 1;
    for ( int p = 0; p < 4; ++p ) r.m_character[p] = round.m_character[p];
    r.m_character[0] = std::clamp( s.m_playerChar[0], 0, std::max( 0, characterCount() - 1 ) );
    switch ( g_s.m_kind )
    {
    case EventKindE::TOURNAMENT:
    {
        TournamentS &t = g_s.m_tour;
        t = TournamentS{};
        t.m_course = g_s.m_course;
        t.m_holes = r.m_holes;
        t.m_rounds = g_s.m_rounds;
        t.m_seed = g_s.m_seed;
        t.m_difficulty = g_s.m_difficulty;
        t.m_windScale = difficultyFor( s.m_difficulty ).m_wind;
        t.m_field = pickField( g_s.m_difficulty, g_s.m_fieldSize, g_s.m_seed, unlockAll( s ) || g_s.m_career >= 0 ? 3 : tierUnlocked( s ) );
        t.m_playerName = L( "Du", "You" );
        for ( int k = 1; k < t.m_rounds; ++k )
            for ( int h : t.m_holes ) r.m_holes.push_back( h );
        g_sim.start( t );
        break;
    }
    case EventKindE::MATCH:
    {
        r.m_players = 2;
        r.m_computer[1] = true;
        r.m_hasLook[1] = true;
        r.m_look[1] = rivalCharacter( g_s.m_rival );
        r.m_character[1] = std::max( 0, characterIndexOf( rival( g_s.m_rival ).m_look ) );
        g_s.m_pilot = std::make_unique<Autopilot>( rivalPilot( g_s.m_rival, g_s.m_seed ) );
        g_s.m_match = MatchS{};
        g_s.m_match.m_total = static_cast<int>( r.m_holes.size() );
        break;
    }
    case EventKindE::TRAINING:
    {
        // The daily round's seed may name the day (yyyymmdd: a day of the week caught up, a friend's ghost's day).
        const int day = g_s.m_drill == DrillE::DAILY ? parseDate( std::to_string( g_s.m_seed ) ) : 0;
        g_s.m_session = drillSetup( g_s.m_drill, g_s.m_course, g_s.m_seed, day > 0 ? day : todayDate() );
        g_s.m_session.m_started = todayDate();
        r.m_course = g_s.m_session.m_course;
        r.m_holes = g_s.m_session.m_holes;
        r.m_practice = true;
        setActiveDrill( &g_s.m_session );
        break;
    }
    default: break;
    }
    r.begin( s.m_assists.m_mulligans );
    round = r;
    if ( g_s.m_kind == EventKindE::TRAINING ) storyEventQuit();
    else storyEventStart( s, g_s.m_kind == EventKindE::MATCH ? std::vector<int>{ g_s.m_rival } : g_s.m_tour.m_field, g_s.m_seed );   // somebody says hello
    return true;
}

Autopilot *eventPilot( const RoundS &round, int player )
{
    if ( !g_s.m_running || g_s.m_kind != EventKindE::MATCH || player < 0 || player > 3 || !round.m_computer[player] ) return nullptr;
    return g_s.m_pilot.get();
}

HoleSpecS eventHoleSpec( const HoleSpecS &h )
{
    const DailyS *d = eventDaily();
    return d ? dailyHole( *d ) : h;
}

unsigned eventHoleSeed( unsigned seed )
{
    const DailyS *d = eventDaily();
    return d ? d->m_seed : seed;
}

const DailyS *eventDaily()
{
    return g_s.m_running && g_s.m_kind == EventKindE::TRAINING && g_s.m_session.m_drill == DrillE::DAILY ? &g_s.m_session.m_daily : nullptr;
}

float eventWindScale( float factor )
{
    return eventDaily() ? difficultyFor( 1 ).m_wind : factor;
}

int eventSeason( int wish )
{
    const DailyS *d = eventDaily();
    return d ? static_cast<int>( d->m_season ) : wish;
}

int eventWeather( int wish )
{
    const DailyS *d = eventDaily();
    return d ? static_cast<int>( d->m_weather ) : wish;
}

int eventMood()
{
    const DailyS *d = eventDaily();
    return d ? static_cast<int>( d->m_mood ) : -1;
}

void eventHoleStart( HolePlay &play, unsigned seed, float wind )
{
    if ( !g_s.m_running || g_s.m_kind != EventKindE::TRAINING || g_s.m_session.m_drill == DrillE::DAILY ) return;
    drillPlaceBall( g_s.m_session, play, seed, wind );
}

DrillStepE eventShotDone( HolePlay &play, OutcomeE outcome, unsigned seed, float wind )
{
    if ( !g_s.m_running || g_s.m_kind != EventKindE::TRAINING || g_s.m_session.m_drill == DrillE::DAILY ) return DrillStepE::NONE;
    DrillSessionS &s = g_s.m_session;
    drillScoreShot( s, play, outcome );
    if ( s.over() ) return DrillStepE::DONE;
    if ( s.m_drill == DrillE::NEAREST ) return DrillStepE::NEXT_HOLE;
    drillPlaceBall( s, play, seed, wind );
    return DrillStepE::NEXT_BALL;
}

bool eventConcedes( const RoundS &round, int player, const HolePlay &play, const HolePlay &other, std::string *giver )
{
    if ( !g_s.m_running || g_s.m_kind != EventKindE::MATCH || round.m_computer[player] || play.finished() ) return false;
    if ( play.lie() != SurfaceE::PUTTING_GREEN || play.onTee() ) return false;
    if ( !matchConcedes( play.distanceToPin(), -g_s.m_match.m_up, other.strokes(), play.strokes(), other.finished() ) ) return false;
    if ( giver ) *giver = rivalName( g_s.m_rival );
    return true;
}

bool eventCanConcede( const RoundS &round, int player, const HolePlay &play )
{
    return g_s.m_running && g_s.m_kind == EventKindE::MATCH && round.m_computer[player] && !play.finished() &&
           play.lie() == SurfaceE::PUTTING_GREEN;
}

void eventHoleDone( RoundS &round, std::string &banner, std::string &sub )
{
    banner.clear();
    sub.clear();
    if ( !g_s.m_running ) return;
    if ( g_s.m_kind == EventKindE::TOURNAMENT && !round.m_card[0].empty() )
        g_s.m_tour.m_player.push_back( round.m_card[0].back().m_strokes );
    if ( g_s.m_kind == EventKindE::MATCH && !round.m_card[0].empty() && !round.m_card[1].empty() )
    {
        MatchS &m = g_s.m_match;
        matchAddHole( m, round.m_card[0].back().m_strokes, round.m_card[1].back().m_strokes );
        const std::string rn = rivalName( g_s.m_rival );
        banner = m.m_lastResult > 0 ? L( "Loch an dich!", "Your hole!" )
                 : m.m_lastResult < 0 ? TextFormat( L( "Loch an %s", "%s takes the hole" ), rn.c_str() )
                                      : L( "Loch geteilt", "Hole halved" );
        sub = matchStatusText( m, L( "Du", "You" ), rn );
        if ( matchDecided( m ) )
        {
            round.m_current = static_cast<int>( round.m_holes.size() );   // the match is over: no more holes
            banner = m.m_up > 0 ? L( "Match gewonnen!", "Match won!" ) : m.m_up < 0 ? TextFormat( L( "%s gewinnt", "%s wins" ), rn.c_str() ) : L( "Geteilt!", "Halved!" );
            sub = matchResultText( m );
        }
        // Nerves: the closing holes of a tight match.
        const int left = matchHolesLeft( m );
        if ( g_s.m_pilot ) g_s.m_pilot->setPressure( left <= 3 && std::abs( m.m_up ) <= 1 ? 0.7f : left <= 6 && std::abs( m.m_up ) <= 2 ? 0.3f : 0.0f );
    }
}

void drawLeaderboard( const Ui &ui, Rectangle r, const std::vector<LeaderRowS> &board, int maxRows )
{
    const float rowH = S( 34 );
    float       y = r.y;
    ui.text( L( "Platz", "Pos" ), r.x + S( 14 ), y, S( 18 ), Soft, AlignE::LEFT, false );
    ui.text( L( "Name", "Name" ), r.x + S( 90 ), y, S( 18 ), Soft, AlignE::LEFT, false );
    ui.text( L( "Gesamt", "Score" ), r.x + r.width - S( 150 ), y, S( 18 ), Soft, AlignE::RIGHT, false );
    ui.text( L( "Loch", "Thru" ), r.x + r.width - S( 20 ), y, S( 18 ), Soft, AlignE::RIGHT, false );
    y += S( 26 );
    int meAt = -1;
    for ( size_t i = 0; i < board.size(); ++i )
        if ( board[i].m_who < 0 ) meAt = static_cast<int>( i );
    std::vector<int> show;
    for ( int i = 0; i < static_cast<int>( board.size() ) && static_cast<int>( show.size() ) < maxRows; ++i ) show.push_back( i );
    if ( meAt >= maxRows && !show.empty() ) show.back() = meAt;
    for ( size_t k = 0; k < show.size(); ++k )
    {
        const LeaderRowS &row = board[show[k]];
        const bool        me = row.m_who < 0;
        if ( k > 0 && show[k] != show[k - 1] + 1 )
        {
            ui.text( "···", r.x + r.width * 0.5f, y - S( 6 ), S( 18 ), Soft, AlignE::CENTER, false );
            y += S( 12 );
        }
        if ( me ) DrawRectangleRounded( { r.x, y - S( 3 ), r.width, rowH - S( 2 ) }, 0.4f, 8, Pick );
        const Color nameC = me ? Ink : Color{ 80, 72, 64, 255 };
        if ( row.m_pos <= 3 ) DrawCircleV( { r.x + S( 22 ), y + S( 13 ) }, S( 13 ), row.m_pos == 1 ? Gold : row.m_pos == 2 ? Color{ 200, 204, 212, 255 } : Color{ 214, 160, 110, 255 } );
        ui.text( placeText( row ), r.x + S( 22 ), y + S( 2 ), S( 20 ), row.m_pos <= 3 ? Color{ 255, 255, 255, 255 } : Soft, AlignE::CENTER, false );
        ui.text( row.m_name, r.x + S( 90 ), y, S( 23 ), nameC, AlignE::LEFT, false );
        const Color sc = row.m_toPar < 0 ? Color{ 200, 70, 60, 255 } : row.m_toPar == 0 ? Ink : Color{ 70, 100, 150, 255 };
        ui.text( toParText( row.m_toPar ), r.x + r.width - S( 150 ), y, S( 23 ), sc, AlignE::RIGHT, false );
        ui.text( TextFormat( "%d", row.m_thru ), r.x + r.width - S( 20 ), y, S( 21 ), Soft, AlignE::RIGHT, false );
        // The last hole: a little dot (birdie or better: red, bogey or worse: blue).
        if ( row.m_thru > 0 && row.m_last != 0 )
            DrawCircleV( { r.x + r.width - S( 92 ), y + S( 13 ) }, S( 5 ), row.m_last < 0 ? Color{ 200, 70, 60, 255 } : Color{ 110, 140, 190, 255 } );
        y += rowH;
    }
}

bool eventDrawBetween( const Ui &ui, const RoundS &round, float time )
{
    (void)time;
    if ( !g_s.m_running ) return false;
    const float W = Ui::viewW(), H = Ui::viewH();
    const int   done = static_cast<int>( round.m_card[0].size() );
    if ( g_s.m_kind == EventKindE::TOURNAMENT )
    {
        g_sim.copyInto( g_s.m_tour );
        const int       ready = g_sim.ready();
        const Rectangle p = { W * 0.5f - S( 330 ), S( 70 ), S( 660 ), std::min( H - S( 120 ), S( 560 ) ) };
        ui.panel( p, Paper );
        ui.text( TextFormat( L( "Zwischenstand nach Loch %d", "Leaderboard after hole %d" ), done ), p.x + p.width * 0.5f, p.y + S( 16 ), S( 34 ), Ink, AlignE::CENTER, false );
        ui.text( g_s.m_title, p.x + p.width * 0.5f, p.y + S( 56 ), S( 19 ), Soft, AlignE::CENTER, false );
        const std::vector<LeaderRowS> board = leaderboard( g_s.m_tour, done );
        drawLeaderboard( ui, { p.x + S( 30 ), p.y + S( 92 ), p.width - S( 60 ), p.height - S( 140 ) }, board,
                         std::max( 4, static_cast<int>( ( p.height - S( 160 ) ) / S( 34 ) ) ) );
        const std::string foot = ready < done ? L( "Das Feld ist noch unterwegs …", "The field is still out on the course …" )
                                              : Ui::touch() ? L( "Tippen: weiter", "Tap: continue" ) : L( "Leertaste: weiter", "Space: continue" );
        ui.text( foot, p.x + p.width * 0.5f, p.y + p.height - S( 36 ), S( 19 ), Soft, AlignE::CENTER, false );
        return true;
    }
    if ( g_s.m_kind == EventKindE::MATCH )
    {
        const MatchS     &m = g_s.m_match;
        const std::string rn = rivalName( g_s.m_rival );
        const Rectangle   p = { W * 0.5f - S( 360 ), std::max( S( 330 ), H * 0.5f - S( 70 ) ), S( 720 ), S( 290 ) };   // below the banner
        ui.panel( p, Paper );
        ui.text( TextFormat( L( "Lochspiel gegen %s", "Match against %s" ), rn.c_str() ), p.x + p.width * 0.5f, p.y + S( 16 ), S( 30 ), Ink, AlignE::CENTER, false );
        ui.text( matchDecided( m ) ? std::string( matchResultText( m ) ) : matchStatusText( m, L( "Du", "You" ), rn ), p.x + p.width * 0.5f, p.y + S( 62 ),
                 S( 40 ), m.m_up > 0 ? Leaf : m.m_up < 0 ? Color{ 200, 110, 70, 255 } : Ink, AlignE::CENTER, false );
        // One dot per hole: won (green), lost (the rival's colour), halved (sand), to play (an empty ring).
        const int   n = m.m_total;
        const float cell = std::min( S( 36 ), ( p.width - S( 60 ) ) / std::max( 1, n ) );
        const float x0 = p.x + p.width * 0.5f - cell * n * 0.5f, cy = p.y + S( 150 );
        // The rival's holes in their shirt colour, unless it is too close to the green of the player's holes.
        const Color shirt = rival( g_s.m_rival ).m_shirt;
        const int   near = std::abs( shirt.r - Leaf.r ) + std::abs( shirt.g - Leaf.g ) + std::abs( shirt.b - Leaf.b );
        const Color rc = near < 150 ? Color{ 214, 120, 80, 255 } : shirt;
        for ( int i = 0; i < n; ++i )
        {
            const Vector2 c = { x0 + cell * ( i + 0.5f ), cy };
            ui.text( TextFormat( "%d", i + 1 ), c.x, cy - S( 36 ), S( 18 ), Soft, AlignE::CENTER, false );
            if ( i >= static_cast<int>( round.m_card[0].size() ) || i >= static_cast<int>( round.m_card[1].size() ) )
            {
                DrawCircleLinesV( c, cell * 0.32f, { 190, 178, 160, 255 } );
                continue;
            }
            const int res = matchHoleResult( round.m_card[0][i].m_strokes, round.m_card[1][i].m_strokes );
            DrawCircleV( c, cell * 0.34f, res > 0 ? Leaf : res < 0 ? rc : Color{ 226, 212, 180, 255 } );
        }
        ui.text( TextFormat( L( "Gewonnen %d · verloren %d · geteilt %d", "Won %d · lost %d · halved %d" ), m.m_wonA, m.m_wonB, m.m_played - m.m_wonA - m.m_wonB ),
                 p.x + p.width * 0.5f, p.y + S( 196 ), S( 21 ), Soft, AlignE::CENTER, false );
        ui.text( Ui::touch() ? L( "Tippen: weiter", "Tap: continue" ) : L( "Leertaste: weiter", "Space: continue" ), p.x + p.width * 0.5f, p.y + p.height - S( 40 ), S( 19 ), Soft,
                 AlignE::CENTER, false );
        return true;
    }
    if ( g_s.m_kind == EventKindE::TRAINING && g_s.m_session.m_drill == DrillE::NEAREST && !g_s.m_session.m_shots.empty() )
    {
        const DrillShotS &sh = g_s.m_session.m_shots.back();
        const Rectangle   p = { W * 0.5f - S( 300 ), H * 0.5f - S( 110 ), S( 600 ), S( 200 ) };
        ui.panel( p, Paper );
        ui.text( drillName( DrillE::NEAREST ), p.x + p.width * 0.5f, p.y + S( 16 ), S( 30 ), Ink, AlignE::CENTER, false );
        ui.text( sh.m_holed ? std::string( L( "Eingelocht – ein Ass!", "Holed – an ace!" ) )
                 : sh.m_counts ? std::string( TextFormat( L( "%s m zur Fahne · %d Punkte", "%s m from the pin · %d points" ), number( sh.m_dist, 1 ).c_str(), sh.m_points ) )
                               : std::string( L( "Leider im Wasser – der nächste wird besser.", "In the water, sadly – the next one will be better." ) ),
                 p.x + p.width * 0.5f, p.y + S( 70 ), S( 28 ), Leaf, AlignE::CENTER, false );
        ui.text( TextFormat( L( "Punkte gesamt %d", "Points so far %d" ), g_s.m_session.m_score ), p.x + p.width * 0.5f, p.y + S( 116 ), S( 21 ), Soft, AlignE::CENTER, false );
        ui.text( Ui::touch() ? L( "Tippen: weiter", "Tap: continue" ) : L( "Leertaste: weiter", "Space: continue" ), p.x + p.width * 0.5f, p.y + p.height - S( 38 ), S( 19 ), Soft,
                 AlignE::CENTER, false );
        return true;
    }
    return false;
}

void eventRoundOver( const RoundS &round, SettingsS &s, bool recording )
{
    if ( !g_s.m_running ) return;
    g_s.m_running = false;
    EventResultS &res = g_result;
    res = EventResultS{};
    res.m_kind = g_s.m_kind;
    res.m_career = g_s.m_career;
    res.m_title = g_s.m_title;
    const float factor = g_s.m_career >= 0 ? tourEvent( g_s.m_career ).m_points : 1.0f;
    std::vector<std::pair<std::string, int>> places;
    switch ( g_s.m_kind )
    {
    case EventKindE::TOURNAMENT:
    {
        TournamentS &t = g_s.m_tour;
        g_sim.waitFor( t.holesTotal() );
        g_sim.copyInto( t );
        // Holes the player did not finish (a quit) count as nothing: the board uses what was played.
        res.m_board = leaderboard( t, t.holesTotal() );
        res.m_lines = podiumLines( res.m_board, false );   // the page draws the podium
        for ( const LeaderRowS &row : res.m_board )
        {
            int tied = 0;
            for ( const LeaderRowS &o : res.m_board ) tied += o.m_pos == row.m_pos;
            const int pts = tourPoints( row.m_pos, tied, factor );
            places.push_back( { row.m_who < 0 ? std::string( "you" ) : rival( t.m_field[row.m_who] ).m_id, pts } );
            if ( row.m_who < 0 )
            {
                res.m_points = pts;
                if ( recording && row.m_pos == 1 ) achievementUnlock( "tour_win" ), clubhouseCountWin( s, false );   // a cup on the shelf
            }
        }
        storyTournamentOver( t, round, s, recording, res );
        break;
    }
    case EventKindE::MATCH:
    {
        const MatchS     &m = g_s.m_match;
        const std::string rn = rivalName( g_s.m_rival );
        res.m_match = m;
        res.m_rival = g_s.m_rival;
        const int won = m.m_up > 0 ? 1 : m.m_up < 0 ? -1 : 0;
        if ( won > 0 )
            res.m_lines.push_back( TextFormat( L( "Du gewinnst %s gegen %s – stark gespielt!", "You beat %s %s – well played!" ),
                                               language() == LangE::DE ? matchResultText( m ).c_str() : rn.c_str(),
                                               language() == LangE::DE ? rn.c_str() : matchResultText( m ).c_str() ) );
        else if ( won < 0 )
            res.m_lines.push_back( TextFormat( L( "%s gewinnt %s – Revanche beim nächsten Mal?", "%s wins %s – a rematch next time?" ), rn.c_str(), matchResultText( m ).c_str() ) );
        else
            res.m_lines.push_back( L( "Geteilt – ein faires Ende für beide.", "Halved – a fair end for both." ) );
        storyMatchOver( m, g_s.m_rival, round, s, recording, res );
        res.m_points = matchPoints( won, factor );
        places.push_back( { "you", res.m_points } );
        places.push_back( { rival( g_s.m_rival ).m_id, matchPoints( -won, factor ) } );
        if ( recording && won > 0 ) achievementUnlock( "match_win" ), clubhouseCountWin( s, true );
        break;
    }
    case EventKindE::TRAINING:
    {
        DrillSessionS &d = g_s.m_session;
        res.m_drill = d;
        if ( d.m_drill == DrillE::DAILY )
        {
            const int strokes = round.m_card[0].empty() ? 0 : round.m_card[0][0].m_strokes;
            res.m_drill.m_score = strokes;   // the daily page shows it (MenuDaily.cpp)
            if ( recording && strokes > 0 )
            {
                const CupTryS t = cupRecord( s, d.m_daily.m_date, d.m_started, strokes );   // the day's best, the weekly cup (WeekCup.h)
                res.m_record = t.m_better;
                achievementUnlock( "daily_done" );
                if ( t.m_onDay && t.m_kept ) steamDaily( d.m_daily.m_date, strokes );
                if ( t.m_won != MedalE::NONE )
                    toastShow( TextFormat( L( "Wochenpokal: %s!", "Weekly cup: %s!" ), medalName( t.m_won ) ),
                               L( "Er steht jetzt im Regal am Clubhaus.", "It stands on the clubhouse's shelf now." ), Gold );
            }
        }
        else if ( recording )
            res.m_record = drillRecord( s, d );
        break;
    }
    default: break;
    }
    if ( g_s.m_career >= 0 && recording )
    {
        res.m_unlocks = careerFinishEvent( s, g_s.m_career, places );
        achievementUnlock( "tour_event" );
        for ( const UnlockS &u : res.m_unlocks )
            toastShow( L( "Freigeschaltet!", "Unlocked!" ), L( u.m_nameDe.c_str(), u.m_nameEn.c_str() ), Gold );
    }
    g_sim.stop();
    setActiveDrill( nullptr );
    res.m_valid = true;
}

bool eventSkipScorecard()
{
    if ( g_s.m_kind == EventKindE::TRAINING ) return g_s.m_session.m_drill != DrillE::DAILY;
    return g_s.m_kind == EventKindE::TOURNAMENT && g_s.m_rounds > 1;
}

std::vector<PageE> eventAfterPages()
{
    std::vector<PageE> p = { PageE::MAIN };
    const EventKindE   k = g_s.m_kind;
    if ( k == EventKindE::TOURNAMENT || k == EventKindE::MATCH )
    {
        p.push_back( PageE::TOURNAMENT );
        if ( g_s.m_career >= 0 ) p.push_back( PageE::CAREER );
        if ( storyNews() ) p.push_back( PageE::TOUR_FRIENDS );   // after the prize-giving: the chapter just told
        if ( g_result.m_valid ) p.push_back( PageE::PRIZES );
    }
    else if ( k == EventKindE::TRAINING )
    {
        // A target game (or a nearest-to-the-pin asked for from the cosy page) goes back to "Gemütlich spielen".
        // The daily round goes back to its own page, which shows how it went.
        const bool cosy = cosyTakeReturn() || g_s.m_drill == DrillE::TARGET;
        p.push_back( cosy ? PageE::COSY : PageE::TRAINING );
        if ( g_s.m_drill == DrillE::DAILY ) p.push_back( PageE::DAILY );
        else if ( g_result.m_valid ) p.push_back( PageE::TRAINING_DONE );
    }
    g_s.m_kind = EventKindE::NONE;
    g_s.m_running = false;
    g_s.m_pending = false;
    return p;
}

void eventShutdown()
{
    g_sim.stop();
    setActiveDrill( nullptr );
    g_s.m_pilot.reset();
    g_s.m_running = false;
    g_s.m_pending = false;
}

bool eventFinished()
{
    return g_result.m_valid && g_s.m_kind != EventKindE::NONE && !g_s.m_running;
}

void eventAbandon()
{
    storyEventQuit();
    g_sim.stop();
    setActiveDrill( nullptr );
    g_s.m_running = false;
    g_s.m_pending = false;
}

void eventSampleResults( EventKindE kind )
{
    EventResultS &res = g_result;
    res = EventResultS{};
    res.m_kind = kind;
    res.m_valid = true;
    g_s.m_kind = kind;
    if ( kind == EventKindE::TOURNAMENT )
    {
        TournamentS t;
        t.m_course = 0;
        for ( int i = 0; i < std::min( 18, static_cast<int>( course( 0 ).m_holes.size() ) ); ++i ) t.m_holes.push_back( i );
        t.m_field = pickField( 1, 11, 7 );
        t.m_playerName = L( "Du", "You" );
        Rng rng( 11 );
        auto card = [&]( float skill )
        {
            std::vector<int> v;
            for ( int k = 0; k < t.holesTotal(); ++k )
            {
                const float u = rng.uniform() + ( 0.65f - skill ) * 0.9f;
                v.push_back( t.parAt( k ) + ( u < 0.18f ? -1 : u < 0.72f ? 0 : u < 1.05f ? 1 : 2 ) );
            }
            return v;
        };
        for ( int r : t.m_field ) t.m_fieldStrokes.push_back( card( rivalSkill( r ) ) );
        t.m_player = card( 0.8f );
        res.m_title = L( "Dünenkamm Open", "Dune Ridge Open" );
        res.m_board = leaderboard( t, t.holesTotal() );
        res.m_lines = podiumLines( res.m_board, false );
        res.m_sayer = t.m_field[2];
        res.m_says = storySample( res.m_sayer, res.m_board, 2 );
        res.m_career = 2;
        res.m_points = 15;
        res.m_unlocks = tourUnlocksAfter( 2 );
    }
    else if ( kind == EventKindE::MATCH )
    {
        res.m_rival = std::max( 0, rivalIndex( "kalle" ) );
        res.m_match.m_total = 9;
        for ( int i = 0; i < 8; ++i ) matchAddHole( res.m_match, 4, i == 1 || i == 4 || i == 6 ? 5 : i == 3 ? 3 : 4 );
        res.m_title = L( "Goldbuchen-Lochspielpokal", "Golden Beech Match Cup" );
        const std::string rn = rivalName( res.m_rival );
        res.m_lines.push_back( TextFormat( L( "Du gewinnst %s gegen %s – stark gespielt!", "You beat %s %s – well played!" ),
                                           language() == LangE::DE ? matchResultText( res.m_match ).c_str() : rn.c_str(),
                                           language() == LangE::DE ? rn.c_str() : matchResultText( res.m_match ).c_str() ) );
        res.m_sayer = res.m_rival;
        res.m_says = storySample( res.m_rival, res.m_match );
        res.m_career = 3;
        res.m_points = 20;
    }
    else
    {
        DrillSessionS d = drillSetup( DrillE::RANGE, 0, 3, 20261211 );
        Rng           rng( 5 );
        for ( int i = 0; i < 10; ++i )
        {
            DrillShotS sh;
            sh.m_rel = { rng.range( -14.0f, 14.0f ), 90.0f + i * 17.0f + rng.range( -8.0f, 8.0f ) };
            sh.m_dist = sh.m_rel.y;
            sh.m_points = i % 3 == 0 ? 10 : i % 3 == 1 ? 6 : 3;
            d.m_score += sh.m_points;
            d.m_shots.push_back( sh );
        }
        res.m_drill = d;
        res.m_record = true;
        res.m_title = drillName( DrillE::RANGE );
    }
}

namespace
{

/** @brief The event's line at the top while playing: the place in the field, or the match's state. */
void drawEventHud( const HudContextS &h )
{
    if ( !g_s.m_running || !h.m_round ) return;
    const Ui   &ui = *h.m_ui;
    const float W = Ui::viewW();
    std::string line, hint;
    if ( g_s.m_kind == EventKindE::TOURNAMENT )
    {
        const int done = static_cast<int>( h.m_round->m_card[0].size() );
        if ( done == 0 ) return;
        g_sim.copyInto( g_s.m_tour );
        const std::vector<LeaderRowS> board = leaderboard( g_s.m_tour, done );
        for ( const LeaderRowS &r : board )
            if ( r.m_who < 0 )
                line = TextFormat( L( "Platz %s · %s", "Place %s · %s" ), placeText( r ).c_str(), toParText( r.m_toPar ).c_str() );
        if ( done == g_s.m_tour.holesTotal() - 1 ) hint = storyGapLine( g_s.m_tour, board );   // the last hole: who is closest
    }
    else if ( g_s.m_kind == EventKindE::MATCH )
    {
        line = matchStatusText( g_s.m_match, L( "Du", "You" ), rivalName( g_s.m_rival ) );
        const int left = matchHolesLeft( g_s.m_match );
        if ( left == 1 ) line += L( " · letztes Loch", " · last hole" );
        else if ( g_s.m_match.m_played > 0 ) line += TextFormat( L( " · noch %d", " · %d to play" ), left );
        if ( h.m_round->m_computer[std::clamp( h.m_player, 0, 3 )] && h.m_lie == SurfaceE::PUTTING_GREEN && h.m_aiming && !h.m_demo )
            hint = h.m_touch     ? ""   // a button of its own (ControlE::CONCEDE)
                   : h.m_gamepad ? L( "X: Putt schenken", "X: concede the putt" )
                                 : L( "Tab: Putt schenken", "Tab: concede the putt" );
        if ( h.m_round->m_computer[std::clamp( h.m_player, 0, 3 )] && !h.m_demo && hint.empty() )
            hint = h.m_touch     ? L( "Finger halten: schneller", "Hold a finger: faster" )
                   : h.m_gamepad ? L( "LB halten: schneller", "Hold LB: faster" )
                                 : L( "X halten: schneller", "Hold X: faster" );
    }
    else if ( const DailyS *d = eventDaily() )
    {
        const int best = h.m_settings ? cupBest( *h.m_settings, d->m_date ) : 0;
        if ( d->m_date != g_s.m_session.m_started )   // a day of the week caught up, or a friend's
            line = std::string( L( "Tagesrunde vom ", "Daily round of " ) ) + cupDayName( ( daysOfDate( d->m_date ) + 3 ) % 7 ) + ( best > 0 ? TextFormat( L( " · Bestwert %d", " · best %d" ), best ) : "" );
        else
            line = best > 0 ? TextFormat( L( "Tagesrunde · Bestwert heute %d", "Daily round · today's best %d" ), best ) : std::string( L( "Tagesrunde", "Daily round" ) );
        if ( const std::string against = ghostFriendLine( *h.m_round ); !against.empty() ) line = against;   // a friend's ghost (GhostPlay.h)
    }
    else
        return;
    if ( line.empty() ) return;
    if ( h.m_slim )
    {
        std::vector<hud::SlipRowS> rows = { { line, hud::Cream, 20.0f } };
        if ( !hint.empty() ) rows.push_back( { hint, hud::Mist, 18.0f } );
        hud::slip( h, rows );
        return;
    }
    // Under the hole's panel (top left; the wind sits at the top in the middle).
    (void)W;
    const float     least = std::max( ui.width( line, S( 22 ) ), hint.empty() ? 0.0f : ui.width( hint, S( 18 ) ) ) + S( 32 );
    const Rectangle r = holeLineRect( h, h.m_playerCount > 1 ? S( 196 ) : S( 142 ), std::max( S( 300 ), least ), hint.empty() ? S( 42 ) : S( 68 ), least );
    ui.panel( r, { 252, 247, 236, 215 } );
    ui.text( line, r.x + S( 16 ), r.y + S( 8 ), S( 22 ), Ink, AlignE::LEFT, false );
    if ( !hint.empty() ) ui.text( hint, r.x + S( 16 ), r.y + S( 38 ), S( 18 ), Soft, AlignE::LEFT, false );
}

const HudRegistrarS g_eventHud( "event", 16, &drawEventHud );   ///< registers the line

}   // namespace

}   // namespace evergreen
