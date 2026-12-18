/**
 * @file Training.cpp
 * @brief The drills: setting them up, placing the balls, scoring, records, the daily challenge; their HUD panel and
 *        the driving range's target rings.
 * @author Rene Weller
 */
#include "Training.h"

#include "Achievements.h"
#include "Decor.h"
#include "GameHud.h"
#include "Lang.h"
#include "Renderer.h"
#include "Terrain.h"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace evergreen
{

namespace
{

DrillSessionS *g_active = nullptr;   ///< the running session

/** @return the hole of a course with the longest length among those of a par (or any, par 0) */
int longestHole( const CourseSpecS &c, int par )
{
    int   best = 0;
    float len = -1.0f;
    for ( size_t i = 0; i < c.m_holes.size(); ++i )
        if ( ( par == 0 || c.m_holes[i].m_par == par ) && holeLength( c.m_holes[i] ) > len )
        {
            len = holeLength( c.m_holes[i] );
            best = static_cast<int>( i );
        }
    return best;
}

/** @return the line's forward and left vectors */
void lineVectors( float yaw, Vector2 &f, Vector2 &left )
{
    f = { std::sin( yaw ), std::cos( yaw ) };
    left = { std::cos( yaw ), -std::sin( yaw ) };
}

/** @return points for finishing this far from the pin */
int pinPoints( float d, bool holed, bool green )
{
    if ( holed ) return 25;
    if ( d <= 1.0f ) return 10;
    if ( d <= 3.0f ) return 6;
    if ( d <= 6.0f ) return 4;
    if ( d <= 10.0f ) return 2;
    return green ? 1 : 0;
}

/** @return a counter of the settings */
float stat( const SettingsS &s, const std::string &k )
{
    auto it = s.m_stats.find( k );
    return it == s.m_stats.end() ? 0.0f : it->second;
}

/** @return a record, 0 when there is none */
int best( const SettingsS &s, const std::string &k )
{
    auto it = s.m_best.find( k );
    return it == s.m_best.end() ? 0 : it->second;
}

}   // namespace

const char *drillName( DrillE d )
{
    switch ( d )
    {
    case DrillE::RANGE: return L( "Driving Range", "Driving range" );
    case DrillE::PUTTING: return L( "Putting-Grün", "Putting green" );
    case DrillE::APPROACH: return L( "Annäherung", "Approach" );
    case DrillE::LONGEST: return L( "Longest Drive", "Longest drive" );
    case DrillE::NEAREST: return L( "Nearest to the Pin", "Nearest to the pin" );
    case DrillE::DAILY: return L( "Tagesaufgabe", "Daily challenge" );
    case DrillE::TARGET: return L( "Zielspiel", "Target game" );
    default: return "";
    }
}

const char *drillLine( DrillE d )
{
    switch ( d )
    {
    case DrillE::RANGE: return L( "Zehn Bälle auf Ziele in 100, 150, 200 und 250 m. Die Punkte zeigen, wie nah.",
                                  "Ten balls at targets at 100, 150, 200 and 250 m. Points show how close." );
    case DrillE::PUTTING: return L( "Fünfzehn Putts von 2 bis 12 m. Wie viele fallen nacheinander?",
                                    "Fifteen putts from 2 to 12 m. How many drop in a row?" );
    case DrillE::APPROACH: return L( "Zehn Schläge aus 60 bis 150 m – so nah an die Fahne wie möglich.",
                                     "Ten shots from 60 to 150 m – as close to the pin as you can." );
    case DrillE::LONGEST: return L( "Sechs Drives. Es zählt der längste, der auf dem Fairway liegen bleibt.",
                                    "Six drives. The longest one that stays on the fairway counts." );
    case DrillE::NEAREST: return L( "Ein Ball auf jedem Par 3 des Platzes. Wer kommt am nächsten?",
                                    "One ball on each par 3 of the course. Who gets closest?" );
    case DrillE::DAILY: return L( "Jeden Tag ein neues Loch mit eigenem Wind und eigener Fahne. Der erste Versuch zählt.",
                                  "A new hole every day with its own wind and pin. The first attempt counts." );
    case DrillE::TARGET: return L( "Fünf Bälle auf ein Ziel am Platz. Je näher, desto mehr Punkte.",
                                   "Five balls at something on the course. The closer, the more points." );
    default: return "";
    }
}

bool DrillSessionS::over() const
{
    return m_drill != DrillE::DAILY && static_cast<int>( m_shots.size() ) >= m_balls;
}

int todayDate()
{
    const std::time_t now = std::time( nullptr );
    std::tm           t{};
#ifdef _WIN32
    localtime_s( &t, &now );
#else
    localtime_r( &now, &t );
#endif
    return ( t.tm_year + 1900 ) * 10000 + ( t.tm_mon + 1 ) * 100 + t.tm_mday;
}

namespace
{

/** @brief The daily challenge worked out (dailyChallenge() remembers the last one). */
void dailyWorkedOut( int date, int &courseIdx, int &hole, unsigned &wind, Vector2 &pin )
{
    Rng rng( static_cast<uint64_t>( date ) * 2654435761ull + 97ull );
    courseIdx = rng.below( std::max( 1, courseCount() ) );
    const CourseSpecS &c = course( courseIdx );
    hole = rng.below( std::max( 1, static_cast<int>( c.m_holes.size() ) ) );
    wind = static_cast<unsigned>( rng.next() >> 20 ) | 1u;
    const HoleSpecS &h = c.m_holes[hole];
    pin = h.m_green.m_pin;
    // A pin elsewhere on the green: a few candidates, the first on a puttable spot wins.
    for ( int k = 0; k < 4; ++k )
    {
        const float   r = std::min( h.m_green.m_radii.x, h.m_green.m_radii.y ) * rng.range( 0.2f, 0.45f );
        const float   a = rng.range( 0.0f, 6.2831853f );
        const Vector2 p = h.m_green.m_centre + Vector2{ std::cos( a ) * r, std::sin( a ) * r };
        HoleSpecS     test = h;
        test.m_green.m_pin = p;
        Terrain t;
        t.build( test );
        bool  ok = t.surfaceAt( p.x, p.y ) == SurfaceE::PUTTING_GREEN;
        for ( float dx = -3.0f; dx <= 3.0f && ok; dx += 1.0f )
            for ( float dz = -3.0f; dz <= 3.0f && ok; dz += 1.0f )
            {
                const Vector3 n = t.normalAt( p.x + dx, p.y + dz );
                ok = std::sqrt( n.x * n.x + n.z * n.z ) / n.y < 0.045f && t.surfaceAt( p.x + dx, p.y + dz ) == SurfaceE::PUTTING_GREEN;
            }
        if ( ok )
        {
            pin = p;
            return;
        }
    }
}

}   // namespace

void dailyChallenge( int date, int &courseIdx, int &hole, unsigned &wind, Vector2 &pin )
{
    // The pin's check builds the hole: the last answer is kept (the training page asks every frame).
    static int      cDate = 0, cCourse = 0, cHole = 0;
    static unsigned cWind = 0;
    static Vector2  cPin{};
    if ( date != cDate )
    {
        dailyWorkedOut( date, cCourse, cHole, cWind, cPin );
        cDate = date;
    }
    courseIdx = cCourse, hole = cHole, wind = cWind, pin = cPin;
}

DrillSessionS drillSetup( DrillE drill, int courseIdx, unsigned seed, int date )
{
    DrillSessionS s;
    s.m_drill = drill;
    s.m_course = std::clamp( courseIdx, 0, std::max( 0, courseCount() - 1 ) );
    s.m_seed = seed;
    const CourseSpecS &c = course( s.m_course );
    switch ( drill )
    {
    case DrillE::RANGE: s.m_holes = { longestHole( c, 5 ) }, s.m_balls = 10; break;
    case DrillE::PUTTING: s.m_holes = { longestHole( c, 4 ) }, s.m_balls = 15; break;
    case DrillE::APPROACH: s.m_holes = { longestHole( c, 4 ) }, s.m_balls = 10; break;
    case DrillE::LONGEST: s.m_holes = { longestHole( c, 0 ) }, s.m_balls = 6; break;
    case DrillE::NEAREST:
        for ( size_t i = 0; i < c.m_holes.size(); ++i )
            if ( c.m_holes[i].m_par == 3 ) s.m_holes.push_back( static_cast<int>( i ) );
        if ( s.m_holes.empty() ) s.m_holes.push_back( 0 );
        s.m_balls = static_cast<int>( s.m_holes.size() );
        break;
    case DrillE::TARGET: s.m_holes = { targetHole( s.m_course ) }, s.m_balls = 5; break;
    case DrillE::DAILY:
    {
        int      hole = 0;
        unsigned wind = 1;
        dailyChallenge( date, s.m_course, hole, wind, s.m_pin );
        s.m_holes = { hole };
        s.m_seed = wind;
        s.m_hasPin = true;
        s.m_dailyDate = date;
        s.m_balls = 1;
        break;
    }
    default: break;
    }
    return s;
}

void drillPlaceBall( DrillSessionS &s, HolePlay &play, unsigned seed, float wind )
{
    const Terrain &t = play.terrain();
    const int      n = static_cast<int>( s.m_shots.size() );
    play.start( t, seed, wind );
    const Vector3 pin = t.pin(), tee = t.tee();
    Rng           rng( s.m_seed * 7919u + static_cast<unsigned>( n ) * 104729u + 3u );
    switch ( s.m_drill )
    {
    case DrillE::PUTTING:
    {
        for ( int k = 0; k < 60; ++k )
        {
            const float   d = rng.range( 2.0f, 12.0f ) * ( 1.0f - k / 80.0f );
            const float   a = rng.range( 0.0f, 6.2831853f );
            const Vector2 p = { pin.x + std::cos( a ) * d, pin.z + std::sin( a ) * d };
            bool          ok = true;
            for ( float dx = -0.6f; dx <= 0.6f && ok; dx += 0.6f )
                for ( float dz = -0.6f; dz <= 0.6f && ok; dz += 0.6f ) ok = t.surfaceAt( p.x + dx, p.y + dz ) == SurfaceE::PUTTING_GREEN;
            if ( ok )
            {
                play.placeBall( p );
                break;
            }
        }
        break;
    }
    case DrillE::APPROACH:
    {
        const float pinAlong = t.alongOf( { pin.x, pin.z } );
        for ( int k = 0; k < 60; ++k )
        {
            const float   d = rng.range( 60.0f, 150.0f );
            const Vector2 c = t.centreAt( std::max( 0.0f, pinAlong - d ) );
            const Vector2 ahead = t.centreAt( std::max( 0.0f, pinAlong - d ) + 2.0f );
            Vector2       side = Vector2Normalize( Vector2{ ahead.y - c.y, -( ahead.x - c.x ) } );
            const Vector2 p = c + side * rng.range( -6.0f, 6.0f );
            const SurfaceE l = t.surfaceAt( p.x, p.y );
            const float    dd = Vector2Distance( p, { pin.x, pin.z } );
            if ( ( l == SurfaceE::FAIRWAY || l == SurfaceE::SEMIROUGH ) && dd >= 55.0f && dd <= 160.0f )
            {
                play.placeBall( p );
                break;
            }
        }
        break;
    }
    default: break;
    }
    if ( s.m_drill == DrillE::TARGET && !s.m_hasTarget ) targetPlace( s, t );
    s.m_from = play.ballPos();
    // The drill's line: down the fairway for the range and the drives, at the pin (the target game's object) otherwise.
    if ( s.m_drill == DrillE::RANGE || s.m_drill == DrillE::LONGEST )
    {
        const Vector2 q = t.centreAt( t.alongOf( { tee.x, tee.z } ) + 200.0f );
        s.m_aimYaw = std::atan2( q.x - tee.x, q.y - tee.z );
    }
    else
    {
        const Vector3 at = s.m_hasTarget ? s.m_target : pin;
        s.m_aimYaw = std::atan2( at.x - s.m_from.x, at.z - s.m_from.z );
    }
}

std::vector<Vector2> rangeTargets( const DrillSessionS &s )
{
    (void)s;
    return { { 100.0f, 6.0f }, { 150.0f, 8.0f }, { 200.0f, 10.0f }, { 250.0f, 12.0f } };
}

DrillShotS drillScoreShot( DrillSessionS &s, const HolePlay &play, OutcomeE outcome )
{
    DrillShotS     r;
    const Vector3  o = s.m_from, b = play.ballPos();
    Vector2        f, left;
    lineVectors( s.m_aimYaw, f, left );
    const Vector2  d = { b.x - o.x, b.z - o.z };
    const bool     lost = outcome == OutcomeE::WATER || outcome == OutcomeE::OB;
    const SurfaceE lie = play.lie();
    r.m_rel = { d.x * left.x + d.y * left.y, d.x * f.x + d.y * f.y };
    r.m_holed = outcome == OutcomeE::HOLED;
    switch ( s.m_drill )
    {
    case DrillE::RANGE:
    {
        r.m_dist = r.m_rel.y;
        if ( lost ) break;
        for ( const Vector2 &tg : rangeTargets( s ) )
        {
            const float e = Vector2Distance( r.m_rel, { 0.0f, tg.x } );
            const int   p = e <= tg.y * 0.5f ? 10 : e <= tg.y ? 6 : e <= tg.y * 2.0f ? 3 : 0;
            r.m_points = std::max( r.m_points, p );
        }
        break;
    }
    case DrillE::LONGEST:
        r.m_dist = Vector2Length( d );
        r.m_counts = !lost && ( lie == SurfaceE::FAIRWAY || lie == SurfaceE::SEMIROUGH || lie == SurfaceE::FRINGE || lie == SurfaceE::PUTTING_GREEN );
        r.m_points = r.m_counts ? static_cast<int>( r.m_dist + 0.5f ) : 0;
        break;
    case DrillE::APPROACH:
    case DrillE::NEAREST:
        r.m_dist = r.m_holed ? 0.0f : play.distanceToPin();
        r.m_counts = !lost;
        r.m_points = lost ? 0 : pinPoints( r.m_dist, r.m_holed, lie == SurfaceE::PUTTING_GREEN );
        {
            const Vector3 pin = play.terrain().pin();
            const Vector2 q = { b.x - pin.x, b.z - pin.z };
            r.m_pinRel = r.m_holed ? Vector2{ 0.0f, 0.0f } : Vector2{ q.x * left.x + q.y * left.y, q.x * f.x + q.y * f.y };
        }
        break;
    case DrillE::TARGET:
    {
        // Points by the rest's distance from the object; a lost ball none.
        const Vector2 q = { b.x - s.m_target.x, b.z - s.m_target.z };
        r.m_dist = Vector2Length( q );
        r.m_counts = !lost && !r.m_holed;
        r.m_pinRel = { q.x * left.x + q.y * left.y, q.x * f.x + q.y * f.y };
        if ( r.m_counts )
            for ( const auto &ring : targetRings() )
                if ( r.m_dist <= ring.first )
                {
                    r.m_points = ring.second;
                    break;
                }
        break;
    }
    case DrillE::PUTTING:
        r.m_dist = Vector2Distance( { o.x, o.z }, { play.terrain().pin().x, play.terrain().pin().z } );
        r.m_points = r.m_holed ? 1 : 0;
        s.m_streak = r.m_holed ? s.m_streak + 1 : 0;
        s.m_bestStreak = std::max( s.m_bestStreak, s.m_streak );
        break;
    default: break;
    }
    if ( s.m_drill == DrillE::LONGEST )
        s.m_score = std::max( s.m_score, r.m_points );
    else
        s.m_score += r.m_points;
    s.m_shots.push_back( r );
    return r;
}

std::string drillRecordText( const SettingsS &s, DrillE d, int courseIdx )
{
    const std::string cid = course( courseIdx ).m_id;
    switch ( d )
    {
    case DrillE::RANGE: return best( s, "train:range" ) > 0 ? TextFormat( L( "Rekord %d Punkte", "Record %d points" ), best( s, "train:range" ) ) : "";
    case DrillE::PUTTING:
        return best( s, "train:putting" ) > 0
                   ? TextFormat( L( "Rekord %d · Serie %d", "Record %d · streak %d" ), best( s, "train:putting" ), best( s, "train:streak" ) )
                   : "";
    case DrillE::APPROACH:
        return best( s, "train:approach" ) > 0 ? TextFormat( L( "Rekord %d Punkte", "Record %d points" ), best( s, "train:approach" ) ) : "";
    case DrillE::LONGEST: return best( s, "ld:" + cid ) > 0 ? TextFormat( L( "Rekord %d m", "Record %d m" ), best( s, "ld:" + cid ) ) : "";
    case DrillE::NEAREST:
        return best( s, "ntp:" + cid ) > 0 ? TextFormat( L( "Rekord %.1f m", "Record %.1f m" ), best( s, "ntp:" + cid ) / 100.0f ) : "";
    case DrillE::TARGET: return best( s, "tgt:" + cid ) > 0 ? TextFormat( L( "Rekord %d Punkte", "Record %d points" ), best( s, "tgt:" + cid ) ) : "";
    case DrillE::DAILY:
    {
        const int days = static_cast<int>( stat( s, "daily:days" ) );
        return days > 0 ? TextFormat( L( "%d Tage gespielt", "%d days played" ), days ) : "";
    }
    default: return "";
    }
}

bool drillRecord( SettingsS &s, const DrillSessionS &session )
{
    const std::string cid = course( session.m_course ).m_id;
    auto              higher = [&]( const std::string &k, int v )
    {
        int &cur = s.m_best[k];
        if ( v > cur )
        {
            const bool beaten = cur > 0;
            cur = v;
            return beaten || v > 0;
        }
        return false;
    };
    bool rec = false;
    switch ( session.m_drill )
    {
    case DrillE::RANGE: rec = higher( "train:range", session.m_score ); break;
    case DrillE::PUTTING:
        rec = higher( "train:putting", session.m_score );
        rec = higher( "train:streak", session.m_bestStreak ) || rec;
        if ( session.m_bestStreak >= 5 ) achievementUnlock( "putting_streak" );
        break;
    case DrillE::APPROACH: rec = higher( "train:approach", session.m_score ); break;
    case DrillE::LONGEST: rec = higher( "ld:" + cid, session.m_score ); break;
    case DrillE::TARGET: rec = higher( "tgt:" + cid, session.m_score ); break;
    case DrillE::NEAREST:
    {
        // Lower is better: the nearest ball, in centimetres.
        for ( size_t i = 0; i < session.m_shots.size() && i < session.m_holes.size(); ++i )
        {
            const DrillShotS &sh = session.m_shots[i];
            if ( !sh.m_counts ) continue;
            const int cm = std::max( 1, static_cast<int>( sh.m_dist * 100.0f + 0.5f ) );
            for ( const std::string &k : { "ntp:" + cid, "ntp:" + cid + ":" + std::to_string( session.m_holes[i] + 1 ) } )
            {
                int &cur = s.m_best[k];
                if ( cur == 0 || cm < cur )
                {
                    rec = rec || cur > 0;
                    cur = cm;
                }
            }
        }
        break;
    }
    default: break;
    }
    s.count( "train:sessions" );
    if ( session.m_drill != DrillE::DAILY ) achievementUnlock( "practice" );
    return rec;
}

const DrillSessionS *activeDrill()
{
    return g_active;
}

Vector3 drillAimPoint( Vector3 pin )
{
    return drillHasTarget() ? g_active->m_target : pin;
}

bool drillHasTarget()
{
    return g_active && g_active->m_drill == DrillE::TARGET && g_active->m_hasTarget;
}

void setActiveDrill( DrillSessionS *s )
{
    g_active = s;
}

namespace
{

/** @brief The drill's panel at the top: what, which ball, the points, the last ball; the range's dispersion plot. */
void drawDrillHud( const HudContextS &h )
{
    const DrillSessionS *s = activeDrill();
    if ( !s || s->m_drill == DrillE::DAILY ) return;
    const Ui   &ui = *h.m_ui;
    const float k = Ui::scale(), W = Ui::viewW();
    (void)W;
    const Rectangle r = { 20 * k, 142 * k, 300 * k, 112 * k };   // under the hole's panel
    ui.panel( r, { 252, 247, 236, 225 } );
    const Color ink = { 52, 46, 40, 255 }, soft = { 120, 108, 96, 255 }, leaf = { 96, 168, 84, 255 };
    const int   n = static_cast<int>( s->m_shots.size() );
    ui.text( s->m_drill == DrillE::TARGET ? targetTitle( s->m_course ) : std::string( drillName( s->m_drill ) ), r.x + 16 * k, r.y + 8 * k, 24 * k, ink,
             AlignE::LEFT, false );
    ui.text( TextFormat( L( "Ball %d / %d", "Ball %d / %d" ), std::min( n + 1, s->m_balls ), s->m_balls ), r.x + r.width - 16 * k, r.y + 12 * k,
             19 * k, soft, AlignE::RIGHT, false );
    std::string score, last;
    switch ( s->m_drill )
    {
    case DrillE::PUTTING:
        score = TextFormat( L( "Eingelocht %d · Serie %d", "Holed %d · streak %d" ), s->m_score, s->m_streak );
        if ( n > 0 ) last = s->m_shots.back().m_holed ? L( "Drin!", "In!" ) : L( "Knapp vorbei", "Just missed" );
        break;
    case DrillE::LONGEST:
        score = TextFormat( L( "Weitester: %d m", "Longest: %d m" ), s->m_score );
        if ( n > 0 )
            last = s->m_shots.back().m_counts ? TextFormat( L( "Letzter: %.0f m", "Last: %.0f m" ), s->m_shots.back().m_dist )
                                               : L( "Letzter: nicht auf dem Fairway", "Last: off the fairway" );
        break;
    case DrillE::TARGET:
        score = TextFormat( L( "Punkte %d", "Points %d" ), s->m_score );
        if ( n > 0 )
            last = !s->m_shots.back().m_counts ? L( "Letzter: verloren", "Last: lost" )
                   : s->m_shots.back().m_points >= 10
                       ? TextFormat( L( "Getroffen! %.1f m · %d Punkte", "A hit! %.1f m · %d points" ), s->m_shots.back().m_dist, s->m_shots.back().m_points )
                       : TextFormat( L( "Letzter: %.1f m · %d Punkte", "Last: %.1f m · %d points" ), s->m_shots.back().m_dist, s->m_shots.back().m_points );
        break;
    case DrillE::APPROACH:
    case DrillE::NEAREST:
        score = TextFormat( L( "Punkte %d", "Points %d" ), s->m_score );
        if ( n > 0 ) last = s->m_shots.back().m_holed ? L( "Eingelocht!", "Holed!" ) : TextFormat( L( "Letzter: %.1f m zur Fahne", "Last: %.1f m from the pin" ), s->m_shots.back().m_dist );
        break;
    default:
        score = TextFormat( L( "Punkte %d", "Points %d" ), s->m_score );
        if ( n > 0 ) last = TextFormat( L( "Letzter: %.0f m · %d Punkte", "Last: %.0f m · %d points" ), s->m_shots.back().m_dist, s->m_shots.back().m_points );
        break;
    }
    ui.text( score, r.x + 16 * k, r.y + 44 * k, 22 * k, leaf, AlignE::LEFT, false );
    ui.text( last, r.x + 16 * k, r.y + 78 * k, 18 * k, soft, AlignE::LEFT, false );
    // The dispersion: every ball from above, the line up the middle, the targets as rings.
    if ( s->m_drill != DrillE::RANGE && s->m_drill != DrillE::LONGEST && s->m_drill != DrillE::APPROACH && s->m_drill != DrillE::TARGET ) return;
    const bool      pinned = s->m_drill == DrillE::APPROACH || s->m_drill == DrillE::TARGET;
    const Rectangle p = { 20 * k, 268 * k, 170 * k, 240 * k };
    ui.panel( p, { 252, 247, 236, 215 } );
    ui.text( L( "Streuung", "Dispersion" ), p.x + p.width * 0.5f, p.y + 8 * k, 18 * k, soft, AlignE::CENTER, false );
    const float  top = p.y + 34 * k, bottom = p.y + p.height - 14 * k, cx = p.x + p.width * 0.5f;
    const float  span = pinned ? 30.0f : 300.0f;                              // metres shown along the line
    const float  scale = ( bottom - top ) / span;
    const float  side = pinned ? scale : scale * 1.6f;                         // a wider sideways scale off the tee
    DrawLineEx( { cx, top }, { cx, bottom }, 1.5f * k, { 200, 190, 170, 255 } );
    if ( pinned )
    {
        const Vector2 c = { cx, ( top + bottom ) * 0.5f };
        if ( s->m_drill == DrillE::TARGET )
            for ( const auto &ring : targetRings() ) DrawCircleLinesV( c, std::min( ring.first, 14.5f ) * scale, { 190, 178, 160, 255 } );
        else
            for ( float rr : { 3.0f, 6.0f, 10.0f } ) DrawCircleLinesV( c, rr * scale, { 190, 178, 160, 255 } );
        DrawCircleV( c, 3 * k, { 222, 98, 86, 255 } );
        for ( size_t i = 0; i < s->m_shots.size(); ++i )
        {
            const Vector2 q = s->m_shots[i].m_pinRel;
            DrawCircleV( { c.x - clampf( q.x, -14.5f, 14.5f ) * scale, c.y - clampf( q.y, -14.5f, 14.5f ) * scale }, 4 * k,
                         i + 1 == s->m_shots.size() ? Color{ 246, 186, 72, 255 } : Color{ 96, 168, 84, 230 } );
        }
        return;
    }
    if ( s->m_drill == DrillE::RANGE )
        for ( const Vector2 &tg : rangeTargets( *s ) ) DrawCircleLinesV( { cx, bottom - tg.x * scale }, tg.y * side, { 190, 178, 160, 255 } );
    for ( size_t i = 0; i < s->m_shots.size(); ++i )
    {
        const DrillShotS &sh = s->m_shots[i];
        const Vector2     q = { cx - clampf( sh.m_rel.x * side, -p.width * 0.45f, p.width * 0.45f ), bottom - clampf( sh.m_rel.y, 0.0f, span ) * scale };
        DrawCircleV( q, 4 * k, i + 1 == s->m_shots.size() ? Color{ 246, 186, 72, 255 } : sh.m_counts ? Color{ 96, 168, 84, 230 } : Color{ 200, 150, 140, 220 } );
    }
}

const HudRegistrarS g_drillHud( "drill", 15, &drawDrillHud );   ///< registers the panel

/** @brief The driving range's target rings and the drive markers, lying on the ground. */
class DrillTargets : public DecorLayer
{
public:
    void loadHole( const Terrain &terrain ) override { m_terrain = &terrain; }
    void unloadHole() override { m_terrain = nullptr; }
    void draw( Renderer &r ) const override
    {
        const DrillSessionS *s = activeDrill();
        if ( !s || !m_terrain || r.inShadowPass() || ( s->m_drill != DrillE::RANGE && s->m_drill != DrillE::LONGEST ) ) return;
        Vector2       f, left;
        lineVectors( s->m_aimYaw, f, left );
        const Terrain *t = m_terrain;
        auto           height = [t]( float x, float z ) { return t->heightAt( x, z ); };
        const Vector3  tee = t->tee();
        std::vector<Vector2> rings = s->m_drill == DrillE::RANGE ? rangeTargets( *s ) : std::vector<Vector2>{ { 200.0f, 1.5f }, { 250.0f, 1.5f }, { 300.0f, 1.5f } };
        for ( const Vector2 &tg : rings )
        {
            const Vector2 c = Vector2{ tee.x, tee.z } + f * tg.x;
            const Vector3 p = { c.x, t->heightAt( c.x, c.y ), c.y };
            r.drawGroundRing( p, tg.y, 0.9f, { 255, 236, 170, 210 }, height );
            if ( s->m_drill == DrillE::RANGE ) r.drawGroundRing( p, tg.y * 0.5f, 0.6f, { 255, 250, 230, 200 }, height );
            r.drawSoftDot( p + Vector3{ 0, 0.1f, 0 }, 0.6f, { 255, 220, 120, 255 } );
        }
    }

private:
    const Terrain *m_terrain = nullptr;
};

std::unique_ptr<DecorLayer> makeDrillTargets()
{
    return std::make_unique<DrillTargets>();
}

const DecorRegistrarS g_drillTargets( &makeDrillTargets );   ///< registers the rings

}   // namespace

}   // namespace evergreen
