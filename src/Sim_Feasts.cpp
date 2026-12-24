/**
 * @file Sim_Feasts.cpp
 * @brief The feasts' suite (Feasts.h, Obstacles.h, docs/PLAN_0.7.md B): Easter's date over the centuries, who decides what is
 *        celebrated, the fixed numbers; on every hole of every course that what stands there is out of play and never before
 *        the tee; that a ball met by any of it always comes free; that without obstacles nothing changes at all; that the
 *        eggs are found in ordinary play; the fireworks' calm pace.
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Ball.h"
#include "BallLook.h"
#include "Career.h"
#include "Characters.h"
#include "Clubs.h"
#include "Config.h"
#include "Course.h"
#include "CritterAlbum.h"
#include "FeastDecor.h"
#include "Feasts.h"
#include "Fireworks.h"
#include "MathUtil.h"
#include "Obstacles.h"
#include "Round.h"
#include "Season.h"
#include "Sim.h"
#include "Stickers.h"
#include "Terrain.h"
#include "Xmas.h"
#include "XmasDecor.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace evergreen
{

namespace
{

constexpr int FeastCount = static_cast<int>( FeastE::COUNT );

/** @return a point's distance from the segment a-b */
float offLine( Vector2 p, Vector2 a, Vector2 b )
{
    const Vector2 d = b - a;
    const float   k =
        std::clamp( Vector2DotProduct( p - a, d ) / std::max( Vector2DotProduct( d, d ), 1e-6f ), 0.0f, 1.0f );
    return Vector2Distance( p, a + d * k );
}

/** @brief Keeps a line for the log (TextFormat()'s buffers are not for several threads). */
template <typename... Args>
void note( std::vector<std::string> &notes, const char *fmt, Args... args )
{
    char line[256];
    std::snprintf( line, sizeof( line ), fmt, args... );
    notes.push_back( line );
}

/** @brief The dates. */
void whenSuite( SimLog &log )
{
    // Easter Sundays from the tables, the earliest and the latest possible ones among them.
    const DayS known[] = { { 1818, 3, 22 }, { 1943, 4, 25 }, { 1961, 4, 2 },  { 1981, 4, 19 }, { 2000, 4, 23 },
                           { 2008, 3, 23 }, { 2011, 4, 24 }, { 2024, 3, 31 }, { 2025, 4, 20 }, { 2026, 4, 5 },
                           { 2027, 3, 28 }, { 2028, 4, 16 }, { 2029, 4, 1 },  { 2030, 4, 21 }, { 2031, 4, 13 },
                           { 2035, 3, 25 }, { 2038, 4, 25 }, { 2049, 4, 18 }, { 2076, 4, 19 }, { 2100, 3, 28 },
                           { 2285, 3, 22 } };
    int        wrong = 0;
    for ( const DayS &k : known )
    {
        const DayS e = easterSunday( k.m_year );
        if ( e.m_month == k.m_month && e.m_day == k.m_day ) continue;
        ++wrong;
        log.info( "  %d: %d.%d. instead of %d.%d.", k.m_year, e.m_day, e.m_month, k.m_day, k.m_month );
    }
    log.check( wrong == 0, "Easter Sunday in %d known years",
               static_cast<int>( sizeof( known ) / sizeof( known[0] ) ) );
    int bad = 0;
    for ( int y = 1900; y <= 2199; ++y )
    {
        const DayS e = easterSunday( y );
        const int  since = daysBetween( { 2026, 4, 5 }, e );   // a Sunday
        bad +=
            ( ( since % 7 ) + 7 ) % 7 != 0 || daysBetween( { y, 3, 22 }, e ) < 0 || daysBetween( e, { y, 4, 25 } ) < 0
                ? 1
                : 0;
    }
    log.check( bad == 0, "1900 to 2199: always a Sunday from 22 March to 25 April (%d not)", bad );
    int days[FeastCount] = {}, leapBirth = 0;
    for ( int m = 1; m <= 12; ++m )
        for ( int d = 1; d <= daysInMonth( 2027, m ); ++d )
            for ( int f = 0; f < FeastCount; ++f )
                days[f] += feastDate( static_cast<FeastE>( f ), { 2027, m, d }, 14, 6 ) ? 1 : 0;
    log.check( days[0] == 3 && feastDate( FeastE::NEW_YEAR, { 2026, 12, 30 } ) &&
                   feastDate( FeastE::NEW_YEAR, { 2026, 12, 31 } ) && feastDate( FeastE::NEW_YEAR, { 2027, 1, 1 } ) &&
                   !feastDate( FeastE::NEW_YEAR, { 2026, 12, 29 } ) && !feastDate( FeastE::NEW_YEAR, { 2027, 1, 2 } ),
               "New Year's Eve is kept from 30 December to 1 January" );
    log.check( days[1] == 9 && feastDate( FeastE::EASTER, { 2027, 3, 21 } ) &&
                   feastDate( FeastE::EASTER, { 2027, 3, 29 } ) && !feastDate( FeastE::EASTER, { 2027, 3, 20 } ) &&
                   !feastDate( FeastE::EASTER, { 2027, 3, 30 } ),
               "Easter from a week before to Easter Monday (%d days)", days[1] );
    log.check( days[2] == 15 && days[3] == 1, "the lantern festival has %d days, the birthday %d", days[2], days[3] );
    leapBirth += feastDate( FeastE::BIRTHDAY, { 2027, 2, 28 }, 29, 2 ) ? 1 : 0;
    leapBirth +=
        feastDate( FeastE::BIRTHDAY, { 2028, 2, 29 }, 29, 2 ) && !feastDate( FeastE::BIRTHDAY, { 2028, 2, 28 }, 29, 2 )
            ? 1
            : 0;
    log.check( leapBirth == 2 && !feastDate( FeastE::BIRTHDAY, { 2027, 1, 1 }, 0, 0 ),
               "born on 29 February: the 28th in other years; not told: never" );
}

/** @brief Who decides. */
void rulesSuite( SimLog &log )
{
    const DayS eve = { 2026, 12, 31 }, easter = { 2027, 3, 28 }, summer = { 2027, 7, 14 }, november = { 2027, 11, 11 };
    const auto only = []( const FeastStateS &st, int f )
    {
        for ( int i = 0; i < FeastCount; ++i )
            if ( st.m_on[i] != ( i == f ) ) return false;
        return true;
    };
    const int ny = 0, ea = 1, la = 2, bi = 3, none = -1;
    SettingsS s;
    LaunchS   o;
    log.check( only( feastsDecide( s, o, false, eve ), ny ) && feastsDecide( s, o, false, eve ).m_xmas,
               "31 December: New Year's Eve on top of Christmas" );
    log.check( only( feastsDecide( s, o, false, easter ), ea ) && only( feastsDecide( s, o, false, november ), la ) &&
                   only( feastsDecide( s, o, false, summer ), none ),
               "automatic: by the date" );
    log.check( only( feastsDecide( s, o, true, eve ), none ) && !feastsDecide( s, o, true, eve ).m_xmas,
               "sims, demos and hidden runs never look at the date ..." );
    SettingsS picked = s;
    picked.m_feastPick = la + 1, picked.m_birthDay = 14, picked.m_birthMonth = 7;
    log.check( only( feastsDecide( picked, o, true, summer ), none ), "... nor at the settings" );
    FeastStateS st = feastsDecide( picked, o, false, summer );
    log.check( st.m_on[la] && st.m_on[bi] && !st.m_on[ny] && !st.m_on[ea],
               "a feast switched on by hand, the birthday stays with it" );
    picked.m_feastPick = ea + 1;
    st = feastsDecide( picked, o, false, eve );
    log.check( st.m_on[ea] && !st.m_on[ny] && !st.m_xmas, "Easter by hand in December: no eggs in the snow" );
    picked.m_xmas = static_cast<int>( XmasWishE::ON );
    log.check( feastsDecide( picked, o, false, eve ).m_xmas, "... unless Christmas is set to on" );
    picked = s, picked.m_feastPick = ny + 1;
    log.check( feastsDecide( picked, o, false, summer ).m_xmas && feastsDecide( picked, o, false, summer ).m_on[ny],
               "New Year's Eve by hand brings the snow along" );
    picked = s, picked.m_feastAuto = 1;
    log.check( only( feastsDecide( picked, o, false, eve ), none ) && feastsDecide( picked, o, false, eve ).m_xmas,
               "off: no feast by the date; Christmas has its own key" );
    LaunchS sw;
    sw.m_feast = "easter";
    log.check( only( feastsDecide( s, sw, true, eve ), ea ) && only( feastsDecide( s, sw, false, november ), ea ),
               "the switch --feast beats everything" );
    sw.m_feast = "none";
    log.check( only( feastsDecide( s, sw, false, eve ), none ) && feastsDecide( s, sw, false, eve ).m_xmas,
               "--feast none leaves Christmas alone" );

    const bool xmas = xmasActive();
    bool       was[FeastCount];
    for ( int f = 0; f < FeastCount; ++f )
        was[f] = feastActive( static_cast<FeastE>( f ) ), setFeastActive( static_cast<FeastE>( f ), false );
    setXmasActive( false );
    log.check( feastSeasonWish( -1 ) == -1 && feastMoodWish( false, -1 ) == -1 && feastMoodWish( true, -1 ) == -1,
               "without a feast season and light stay as they were" );
    setFeastActive( FeastE::EASTER, true );
    const bool spring = feastSeasonWish( -1 ) == static_cast<int>( SeasonE::SPRING ) &&
                        feastSeasonWish( static_cast<int>( SeasonE::AUTUMN ) ) == static_cast<int>( SeasonE::AUTUMN );
    setFeastActive( FeastE::EASTER, false );
    setFeastActive( FeastE::LANTERN, true );
    const bool evening = feastSeasonWish( -1 ) == static_cast<int>( SeasonE::AUTUMN ) &&
                         feastMoodWish( false, -1 ) == static_cast<int>( MoodE::EVENING ) &&
                         feastMoodWish( false, 0 ) != static_cast<int>( MoodE::EVENING );
    setFeastActive( FeastE::LANTERN, false );
    log.check(
        spring && evening,
        "\"As the course\": Easter in spring, the lantern festival on an autumn evening; a wish of the player's own stays" );
    for ( int f = 0; f < FeastCount; ++f ) setFeastActive( static_cast<FeastE>( f ), was[f] );
    setXmasActive( xmas );
}

/** @brief The settings' file. */
void keysSuite( SimLog &log )
{
    SettingsS s, back, old;
    s.m_feastAuto = 1, s.m_feastPick = 3, s.m_birthDay = 29, s.m_birthMonth = 2;
    std::stringstream io, was( "language=1\nxmas=2\n" );
    writeSettings( io, s );
    readSettings( io, back );
    readSettings( was, old );
    log.check( back.m_feastAuto == 1 && back.m_feastPick == 3 && back.m_birthDay == 29 && back.m_birthMonth == 2,
               "the feasts' settings survive a round trip" );
    log.check( old.m_feastAuto == 0 && old.m_feastPick == 0 && old.m_birthDay == 0 && old.m_xmas == 2,
               "a file from 0.6: automatic, no birthday, Christmas's key counts as before" );
}

/** @brief The numbers other branches rely on, the presents, the page. */
void presentsSuite( SimLog &log )
{
    log.check( REWARD_FEAST_BASKET == 15 && static_cast<int>( BallLookE::EASTER_EGG ) == 12 &&
                   static_cast<int>( BallLookE::LAMPION ) == 13 && static_cast<int>( BallTrailE::SPARKS ) == 9,
               "the fixed numbers of docs/PLAN_0.7.md" );
    const int page = stickerPageIndex( "page:feasts" );
    log.check( page >= 0 && stickerPage( page ).m_stickers.size() == 8 &&
                   stickerPage( page ).m_reward == REWARD_FEAST_BASKET,
               "the page \"Feste\" has eight stickers and gives the basket" );
    SettingsS s;
    setUnlockAll( s, false );
    const int egg = static_cast<int>( BallLookE::EASTER_EGG ), lamp = static_cast<int>( BallLookE::LAMPION ),
              sparks = static_cast<int>( BallTrailE::SPARKS );
    log.check( !ballLookOpen( egg, s ) && !ballLookOpen( lamp, s ) && !ballTrailOpen( sparks, s ),
               "the presents are wrapped at first" );
    bool was[FeastCount];
    for ( int f = 0; f < FeastCount; ++f )
        was[f] = feastActive( static_cast<FeastE>( f ) ), setFeastActive( static_cast<FeastE>( f ), false );
    HoleScoreS h;
    h.m_strokes = 4;
    feastHoleMoments( s, 4, h );
    log.check( !ballLookOpen( lamp, s ) && !ballTrailOpen( sparks, s ), "an ordinary hole gives none of them" );
    setFeastActive( FeastE::NEW_YEAR, true ), setFeastActive( FeastE::LANTERN, true );
    feastHoleMoments( s, 4, h );
    setFeastActive( FeastE::NEW_YEAR, false ), setFeastActive( FeastE::LANTERN, false );
    const BasketS basket = feastBasket();
    for ( int i = 0; i < FeastEggsForBall - 1; ++i ) feastEggFound( &s );
    const bool before = ballLookOpen( egg, s );
    feastEggFound( &s );
    log.check( ballLookOpen( lamp, s ) && ballTrailOpen( sparks, s ) && !before && ballLookOpen( egg, s ),
               "a hole at the feast gives its present, twelve eggs the ball; they stay afterwards" );
    feastBasket() = basket;
    for ( int f = 0; f < FeastCount; ++f ) setFeastActive( static_cast<FeastE>( f ), was[f] );
}

/** @brief The sums over every hole. */
struct PlacesS
{
    int m_holes = 0, m_bodies = 0, m_things = 0, m_pigs = 0, m_hares = 0, m_lanterns = 0, m_balloons = 0, m_eggs = 0,
        m_fewEggs = 0;
    int m_inPlay = 0, m_inLine = 0, m_atTee = 0, m_nearPin = 0, m_eggBad = 0, m_unstable = 0, m_ground = 0, m_view = 0;
    int m_thrown = 0, m_met = 0, m_stuck = 0, m_inside = 0, m_onTop = 0;
    float m_longest = 0.0f, m_nearTee = 1e9f, m_pinGap = 1e9f;
    int   m_rolled = 0, m_rolledMet = 0;
    int   m_reliefs = 0, m_badRelief = 0, m_noRelief = 0;
    int   m_far = 0, m_farOther = 0;
    int   m_plays = 0, m_playStuck = 0, m_strokes = 0, m_bare = 0, m_found = 0, m_none = 0, m_hits = 0, m_drops = 0,
          m_restIn = 0;

    /** @brief Adds another one. */
    void add( const PlacesS &o )
    {
        m_holes += o.m_holes, m_bodies += o.m_bodies, m_things += o.m_things, m_pigs += o.m_pigs, m_hares += o.m_hares,
            m_lanterns += o.m_lanterns, m_balloons += o.m_balloons;
        m_eggs += o.m_eggs, m_fewEggs += o.m_fewEggs, m_inPlay += o.m_inPlay, m_inLine += o.m_inLine,
            m_atTee += o.m_atTee, m_nearPin += o.m_nearPin, m_eggBad += o.m_eggBad;
        m_unstable += o.m_unstable, m_ground += o.m_ground, m_view += o.m_view, m_thrown += o.m_thrown,
            m_met += o.m_met, m_stuck += o.m_stuck, m_inside += o.m_inside, m_onTop += o.m_onTop;
        m_longest = std::max( m_longest, o.m_longest ), m_nearTee = std::min( m_nearTee, o.m_nearTee ),
        m_pinGap = std::min( m_pinGap, o.m_pinGap );
        m_rolled += o.m_rolled, m_rolledMet += o.m_rolledMet;
        m_reliefs += o.m_reliefs, m_badRelief += o.m_badRelief, m_noRelief += o.m_noRelief, m_far += o.m_far,
            m_farOther += o.m_farOther;
        m_plays += o.m_plays, m_playStuck += o.m_playStuck, m_strokes += o.m_strokes, m_bare += o.m_bare,
            m_found += o.m_found, m_none += o.m_none, m_hits += o.m_hits, m_drops += o.m_drops, m_restIn += o.m_restIn;
    }
};

/** @brief The feasts of one of the year's times. */
struct TimeS
{
    const char *m_name;     ///< for the messages
    FeastStateS m_on;       ///< what is kept
    SeasonE     m_season;   ///< when
};

/** @return the year's times the holes are decorated for */
std::vector<TimeS> yearsTimes()
{
    std::vector<TimeS> v( 4 );
    v[0].m_name = "New Year", v[0].m_on.m_xmas = v[0].m_on.m_on[0] = true, v[0].m_season = SeasonE::WINTER;
    v[1].m_name = "Easter", v[1].m_on.m_on[1] = true, v[1].m_season = SeasonE::SPRING;
    v[2].m_name = "lanterns", v[2].m_on.m_on[2] = true, v[2].m_season = SeasonE::AUTUMN;
    v[3].m_name = "birthday", v[3].m_on.m_on[3] = true, v[3].m_season = SeasonE::SUMMER;
    return v;
}

/** @brief Rolls or throws one ball at a body and looks where it ends. */
void throwAt( const Terrain &t, const ObstacleS &b, float yaw, int kind, PlacesS &sum )
{
    const Vector2 d = { std::sin( yaw ), std::cos( yaw ) };
    const float   away = b.reach() + ( kind == 0 ? 1.6f : kind == 1 ? 3.0f : 0.35f );
    BallWorldS    w;
    w.m_terrain = &t, w.m_pin = t.pin(), w.m_trees = false;
    BallS ball;
    if ( kind != 2 && obstacleDistance( t.obstacles(), b.m_at.x - d.x * away, b.m_at.z - d.y * away ) < 0.12f )
        return;   // another one stands there
    if ( kind == 2 )
    {
        // straight down on top of it
        const Vector3 p = { b.m_at.x + d.x * b.m_halfX * 0.6f, b.m_at.y + b.m_top + b.m_round + 3.0f,
                            b.m_at.z + d.y * b.m_halfZ * 0.6f };
        launchBall( ball, p, { d.x * 0.05f, -4.0f, d.y * 0.05f }, {} );
        ball.m_phase = BallPhaseE::FLIGHT;   // launchBall() takes a ball going down for a rolling one
    }
    else
    {
        const float   x = b.m_at.x - d.x * away, z = b.m_at.z - d.y * away;
        const Vector3 p = { x, t.heightAt( x, z ) + BallRadius, z };
        if ( kind == 0 )
            launchBall( ball, p, { d.x * 9.0f, 0.4f, d.y * 9.0f }, {} );   // rolled at it
        else
            launchBall( ball, p, { d.x * 38.0f, 5.0f, d.y * 38.0f },
                        spinVector( { d.x, 0, d.y }, 300.0f, 0.0f ) );   // a thin iron from three metres
    }
    ++sum.m_thrown, sum.m_rolled += kind == 0 ? 1 : 0;
    std::vector<BallEventS> events;
    float                   time = 0.0f;
    bool                    inside = false;
    while ( ( ball.m_phase == BallPhaseE::FLIGHT || ball.m_phase == BallPhaseE::ROLL ) && time < 40.0f )
    {
        stepBall( ball, w, PhysicsStep, &events );
        time += PhysicsStep;
        // inside a body: below its top and well within the skin
        int body = -1;
        if ( !inside && obstacleDistance( t.obstacles(), ball.m_pos.x, ball.m_pos.z, &body ) < -0.03f && body >= 0 )
            inside = ball.m_pos.y < t.obstacles()[static_cast<size_t>( body )].m_at.y +
                                        t.obstacles()[static_cast<size_t>( body )].m_top;
    }
    for ( const BallEventS &e : events )
        if ( e.m_kind == BallEventE::OBSTACLE )
        {
            ++sum.m_met, sum.m_rolledMet += kind == 0 ? 1 : 0;
            break;
        }
    sum.m_longest = std::max( sum.m_longest, time );
    sum.m_stuck += time >= 40.0f ? 1 : 0;
    sum.m_inside += inside ? 1 : 0;
    if ( ball.m_phase == BallPhaseE::REST )
        sum.m_onTop += obstacleDistance( t.obstacles(), ball.m_pos.x, ball.m_pos.z ) < 0.0f ? 1 : 0;
}

/** @brief The free drop beside a body. */
void reliefAt( const Terrain &t, const ObstacleS &b, float yaw, PlacesS &sum )
{
    const float   r = b.reach() + 0.1f, x = b.m_at.x + std::sin( yaw ) * r, z = b.m_at.z + std::cos( yaw ) * r;
    const Vector3 from = { x, t.heightAt( x, z ) + BallRadius, z };
    if ( t.surfaceAt( x, z ) == SurfaceE::WATER || t.surfaceAt( x, z ) == SurfaceE::OB ) return;
    Vector3 to{};
    if ( !obstacleRelief( t, from, to ) )
    {
        ++sum.m_noRelief;
        return;
    }
    ++sum.m_reliefs;
    const Vector2  pin = { t.pin().x, t.pin().z };
    const SurfaceE s = t.surfaceAt( to.x, to.z );
    const bool     nearer = Vector2Distance( { to.x, to.z }, pin ) < Vector2Distance( { x, z }, pin ) - 0.03f;
    sum.m_badRelief += nearer || obstacleDistance( t.obstacles(), to.x, to.z ) < ReliefTo - 0.02f ||
                               s == SurfaceE::WATER || s == SurfaceE::OB || s == SurfaceE::BUNKER ||
                               s == SurfaceE::PUTTING_GREEN
                           ? 1
                           : 0;
}

/** @brief One play of a hole by the computer golfer: as pilotPlayHole(), with an eye on the eggs and the bodies. */
int playHole( const Terrain &t, unsigned seed, const std::vector<Vector3> *eggs, PlacesS &sum, bool &stuck )
{
    HolePlay         play;
    const CharacterS golfer = averageCharacter();
    Autopilot        pilot( skillOf( static_cast<SkillLevelE>( 1 ) ), seed * 3u + 5u );
    play.start( t, seed, 1.0f );
    pilot.beginHole();
    const DifficultyS diff = difficultyFor( 1 );
    std::vector<bool> got( eggs ? eggs->size() : 0u, false );
    Vector3           feet = play.ballPos();
    stuck = false;
    while ( !play.finished() )
    {
        const ShotPlanS plan = pilot.plan( play, golfer );
        play.hit( computeLaunch( plan.m_setup,
                                 pilot.swing( plan, meterWindow( plan.m_setup, golfer, play.lie(), diff ) ), golfer,
                                 play.lie() ) );
        OutcomeE                o = OutcomeE::NONE;
        Vector3                 last = play.ballPos();
        std::vector<BallEventS> events;
        for ( int i = 0; i < 60 * 70 && o == OutcomeE::NONE; ++i )
        {
            o = play.update( 1.0f / 60.0f, &events );
            const Vector3 b = play.ballPos();
            if ( eggs && b.y - t.heightAt( b.x, b.z ) < 1.3f && Vector3Distance( b, last ) < 4.0f )
                for ( size_t e = 0; e < got.size(); ++e ) got[e] = got[e] || offWay( ( *eggs )[e], last, b ) < EggBall;
            last = b;
        }
        for ( const BallEventS &e : events ) sum.m_hits += e.m_kind == BallEventE::OBSTACLE ? 1 : 0;
        if ( o == OutcomeE::NONE )
        {
            stuck = true;
            break;
        }
        sum.m_drops += play.relieved() ? 1 : 0;
        if ( !play.finished() )
            sum.m_restIn += obstacleDistance( t.obstacles(), play.ballPos().x, play.ballPos().z ) < ReliefAt - 0.02f &&
                                    !play.onTee()
                                ? 1
                                : 0;
        const Vector3 next = play.ballPos();
        for ( size_t e = 0; e < got.size(); ++e ) got[e] = got[e] || offWay( ( *eggs )[e], feet, next ) < EggStand;
        feet = next;
    }
    if ( eggs )
    {
        const int n = static_cast<int>( std::count( got.begin(), got.end(), true ) );
        sum.m_found += n, sum.m_none += n == 0 ? 1 : 0;
    }
    return play.strokes();
}

/** @brief Everything about one hole. */
void holeChecks( const HoleSpecS &h, const std::vector<TimeS> &times, PlacesS &sum, std::vector<std::string> &notes )
{
    Terrain t;
    t.build( h );
    ++sum.m_holes;
    const Vector2 tee = { t.tee().x, t.tee().z }, pin = { t.pin().x, t.pin().z };
    // Ball paths on the bare hole, and with a body that nothing reaches: the same to the last bit.
    std::vector<ObstacleS> farAway( 1 );
    farAway[0].m_at = { t.gridMin().x - 400.0f, 0.0f, t.gridMin().y - 400.0f };
    for ( int k = 0; k < 6; ++k )
    {
        const float yaw = std::atan2( pin.x - tee.x, pin.y - tee.y ) + 0.12f * ( k - 2.5f );
        BallS       a, b;
        for ( int pass = 0; pass < 2; ++pass )
        {
            t.setObstacles( pass ? farAway : std::vector<ObstacleS>{} );
            Rng        rng( 77u + static_cast<unsigned>( k ) );
            BallWorldS w;
            w.m_terrain = &t, w.m_pin = t.pin(), w.m_rng = &rng;
            BallS      &x = pass ? b : a;
            const float v = 30.0f + 6.0f * k;
            launchBall( x, { t.tee().x, t.tee().y + BallRadius, t.tee().z },
                        { std::sin( yaw ) * v, 9.0f + k, std::cos( yaw ) * v },
                        spinVector( { std::sin( yaw ), 0, std::cos( yaw ) }, 260.0f, 12.0f * ( k - 2 ) ) );
            simulateBall( x, w, PhysicsStep, nullptr );
        }
        ++sum.m_far;
        sum.m_farOther += std::memcmp( &a.m_pos, &b.m_pos, sizeof( Vector3 ) ) != 0 || a.m_phase != b.m_phase ? 1 : 0;
    }
    t.setObstacles( {} );
    bool      stuck = false;
    PlacesS   ignore;
    const int bare = playHole( t, h.m_seed + 9u, nullptr, ignore, stuck );
    for ( size_t ti = 0; ti < times.size(); ++ti )
    {
        const TimeS     &time = times[ti];
        const FeastPlanS plan = feastPlan( t, time.m_on ), again = feastPlan( t, time.m_on );
        // The bodies as Game::loadHole() sets them.
        std::vector<ObstacleS> bodies;
        feastObstacles( plan, bodies );
        if ( time.m_on.m_xmas ) xmasObstacles( xmasPlan( t, 0 ), bodies );
        t.setObstacles( bodies );
        sum.m_things += static_cast<int>( plan.m_things.size() ), sum.m_bodies += static_cast<int>( bodies.size() );
        sum.m_unstable +=
            again.m_things.size() != plan.m_things.size() || again.m_eggs.size() != plan.m_eggs.size() ? 1 : 0;
        for ( const FeastPlaceS &p : plan.m_things )
        {
            sum.m_pigs += p.m_what == FeastThingE::PIG ? 1 : 0, sum.m_hares += p.m_what == FeastThingE::HARE ? 1 : 0;
            sum.m_balloons += p.m_what == FeastThingE::BALLOONS ? 1 : 0,
                sum.m_lanterns += p.m_what == FeastThingE::CROOK || p.m_what == FeastThingE::POST ? 1 : 0;
            sum.m_ground += std::fabs( p.m_at.y - t.heightAt( p.m_at.x, p.m_at.z ) ) > 0.03f ? 1 : 0;
        }
        for ( const ObstacleS &b : bodies )
        {
            const Vector2  at = { b.m_at.x, b.m_at.z };
            const SurfaceE s = t.surfaceAt( at.x, at.y );
            const bool     rough = s == SurfaceE::ROUGH || s == SurfaceE::SEMIROUGH || s == SurfaceE::FOREST;
            if ( ( !rough || t.fairwayEdgeAt( at.x, at.y ) < 0.5f ) && sum.m_inPlay++ < 2 )
                note( notes, "  %s, %s: a body on surface %d", h.m_nameEn.c_str(), time.m_name, static_cast<int>( s ) );
            if ( offLine( at, tee, pin ) - b.reach() < 2.2f && sum.m_inLine++ < 2 )
                note( notes, "  %s, %s: a body %.1f m from the line to the flag", h.m_nameEn.c_str(), time.m_name,
                      offLine( at, tee, pin ) );
            sum.m_nearPin += Vector2Distance( at, pin ) < 7.0f ? 1 : 0,
                sum.m_pinGap = std::min( sum.m_pinGap, Vector2Distance( at, pin ) );
            sum.m_nearTee = std::min( sum.m_nearTee, Vector2Distance( at, tee ) - b.reach() );
            for ( int k = 0; k < 6; ++k )
            {
                throwAt( t, b, k * Pi / 3.0f + 0.2f, k % 2, sum );
                if ( k < 3 ) reliefAt( t, b, k * 2.0f * Pi / 3.0f + 0.5f, sum );
            }
            throwAt( t, b, 0.4f, 2, sum ), throwAt( t, b, 3.7f, 2, sum );
        }
        // Tee shots: the way the hole goes and to the flag, ten degrees to both sides, off low as with a long club.
        for ( float along : { 60.0f, 150.0f, 230.0f, -1.0f } )
        {
            const Vector2 aim = along > 0.0f ? t.centreAt( along ) : pin;
            const float   yaw = std::atan2( aim.x - tee.x, aim.y - tee.y );
            for ( int k = -4; k <= 4; ++k )
            {
                const float a = yaw + k * 2.5f * DegToRad;
                BallWorldS  w;
                w.m_terrain = &t, w.m_pin = t.pin(), w.m_trees = false;
                BallS                   b;
                std::vector<BallEventS> ev;
                launchBall( b, { t.tee().x, t.tee().y + BallRadius + 0.02f, t.tee().z },
                            { std::sin( a ) * 55.0f, 8.0f, std::cos( a ) * 55.0f },
                            spinVector( { std::sin( a ), 0, std::cos( a ) }, 250.0f, 0.0f ) );
                for ( int i = 0; i < 400 && b.m_phase == BallPhaseE::FLIGHT &&
                                 Vector2Distance( { b.m_pos.x, b.m_pos.z }, tee ) < 45.0f;
                      ++i )
                    stepBall( b, w, PhysicsStep, &ev );
                for ( const BallEventS &e : ev ) sum.m_atTee += e.m_kind == BallEventE::OBSTACLE ? 1 : 0;
            }
        }
        // The eggs: on dry ground, off the lawns, never where they would lie under a body.
        if ( time.m_on.m_on[static_cast<int>( FeastE::EASTER )] )
        {
            sum.m_eggs += static_cast<int>( plan.m_eggs.size() ), sum.m_fewEggs += plan.m_eggs.size() < 6 ? 1 : 0;
            for ( const Vector3 &e : plan.m_eggs )
            {
                const SurfaceE s = t.surfaceAt( e.x, e.z );
                sum.m_eggBad += s == SurfaceE::PUTTING_GREEN || s == SurfaceE::FRINGE || s == SurfaceE::TEE ||
                                        s == SurfaceE::WATER || s == SurfaceE::OB || s == SurfaceE::BUNKER ||
                                        obstacleDistance( bodies, e.x, e.z ) < 0.1f
                                    ? 1
                                    : 0;
            }
        }
        // A round with it: nobody gets stuck, the score stays what it was. (The birthday has one thing only.)
        if ( time.m_on.m_on[static_cast<int>( FeastE::BIRTHDAY )] ) continue;
        const int strokes = playHole( t, h.m_seed + 9u, plan.m_eggs.empty() ? nullptr : &plan.m_eggs, sum, stuck );
        ++sum.m_plays, sum.m_strokes += strokes, sum.m_bare += bare, sum.m_playStuck += stuck ? 1 : 0;
    }
    // New Year's view: dry, off the trees, the flowers above the skyline.
    const FinaleStageS st = feastFinaleView( t, t.pin() + Vector3{ 1.5f, 0.0f, 1.0f } );
    bool ok = t.waterLevelAt( st.m_pos.x, st.m_pos.z ) == Terrain::NoWater &&
              st.m_pos.y > t.heightAt( st.m_pos.x, st.m_pos.z ) + 1.0f && st.m_centre.y > st.m_pos.y + 25.0f;
    for ( const TreeS &tr : t.trees() )
        ok = ok && Vector2Distance( { tr.m_pos.x, tr.m_pos.z }, { st.m_pos.x, st.m_pos.z } ) > 2.0f;
    if ( !ok && sum.m_view++ < 2 ) note( notes, "  %s: the finale's view", h.m_nameEn.c_str() );
}

/** @brief The feasts on every hole. */
void placesSuite( SimLog &log )
{
    (void)club( 0 );   // the club table is calibrated once, before the threads
    const std::vector<TimeS>       times = yearsTimes();
    std::vector<const HoleSpecS *> holes;
    for ( int c = 0; c < courseCount(); ++c )
        for ( const HoleSpecS &h : course( c ).m_holes ) holes.push_back( &h );
    std::vector<PlacesS>                  sums( holes.size() );
    std::vector<std::vector<std::string>> notes( holes.size() );
    std::atomic<size_t>                   next{ 0 };
    std::vector<std::thread>              pool;
    for ( int i = 0; i < 4; ++i )
        pool.emplace_back(
            [&]()
            {
                for ( size_t j = next++; j < holes.size(); j = next++ )
                    holeChecks( *holes[j], times, sums[j], notes[j] );
            } );
    for ( std::thread &th : pool ) th.join();
    PlacesS s;
    int     shown = 0;
    for ( size_t j = 0; j < holes.size(); ++j )
    {
        s.add( sums[j] );
        for ( const std::string &n : notes[j] )
            if ( shown++ < 12 ) log.info( "%s", n.c_str() );
    }
    log.info(
        "%d holes at four times of the year: %d bodies; %d pigs, %d hares, %d lantern stands, %d bunches of balloons, %d eggs",
        s.m_holes, s.m_bodies, s.m_pigs, s.m_hares, s.m_lanterns, s.m_balloons, s.m_eggs );
    log.check( s.m_farOther == 0,
               "without a body in reach every ball path is the same to the last bit (%d shots, %d differ)", s.m_far,
               s.m_farOther );
    log.check(
        s.m_inPlay == 0 && s.m_inLine == 0 && s.m_nearPin == 0,
        "nothing solid on tee, fairway, green, sand or water (%d), in the line to the flag (%d), near the pin (%d; the nearest %.1f m)",
        s.m_inPlay, s.m_inLine, s.m_nearPin, s.m_pinGap );
    log.check(
        s.m_atTee == 0 && s.m_nearTee > 1.5f,
        "no tee shot meets a thing within 45 m, ten degrees to both sides of every way (%d do; the nearest stands %.1f m from the tee)",
        s.m_atTee, s.m_nearTee );
    log.check( s.m_ground == 0 && s.m_unstable == 0, "everything stands on the ground, the same every time" );
    log.check( s.m_pigs == s.m_holes && s.m_hares == s.m_holes && s.m_lanterns >= 4 * s.m_holes &&
                   s.m_balloons >= s.m_holes,
               "every hole has its pig, its hare, its lanterns, its balloons" );
    log.check( s.m_eggBad == 0 && s.m_fewEggs == 0,
               "eggs lie off tees, greens, sand and water (%d not), six to eight a hole (%d holes with fewer)",
               s.m_eggBad, s.m_fewEggs );
    log.check(
        s.m_stuck == 0 && s.m_inside == 0 && s.m_onTop == 0,
        "%d balls rolled, shot and dropped at the bodies (%d met one): none stuck (%d), inside (%d) or left on top (%d); the longest took %.1f s",
        s.m_thrown, s.m_met, s.m_stuck, s.m_inside, s.m_onTop, s.m_longest );
    log.check( s.m_rolledMet * 100 > s.m_rolled * 93,
               "... and nearly every one rolled at a thing met it (%d of %d; a stick on a slope is easily missed)",
               s.m_rolledMet, s.m_rolled );
    log.check(
        s.m_badRelief == 0 && s.m_noRelief * 50 < s.m_reliefs + s.m_noRelief,
        "free drops: %d, never nearer the hole, in water, sand, out or by the next body (%d are); %d without a place",
        s.m_reliefs, s.m_badRelief, s.m_noRelief );
    log.check( s.m_playStuck == 0 && s.m_restIn == 0,
               "%d holes played by the computer: no ball stuck (%d) or left at a thing (%d); %d knocks, %d free drops",
               s.m_plays, s.m_playStuck, s.m_restIn, s.m_hits, s.m_drops );
    const float more = static_cast<float>( s.m_strokes - s.m_bare ) / std::max( 1, s.m_plays );
    log.check( std::fabs( more ) < 0.15f, "the things cost nothing on average (%+.3f strokes a hole)", more );
    const float found = static_cast<float>( s.m_found ) / std::max( 1, s.m_holes );
    log.check( found > 2.0f && found < 7.0f && s.m_none * 12 < s.m_holes,
               "a club player finds %.1f of %.1f eggs a hole just by playing it (%d holes with none)", found,
               static_cast<float>( s.m_eggs ) / std::max( 1, s.m_holes ), s.m_none );
    log.check( s.m_view == 0, "New Year's fireworks have a free view on every hole (%d not)", s.m_view );
}

/** @brief The fireworks' pace: kind to eyes that flashes hurt. */
void fireworkSuite( SimLog &log )
{
    float least = 1e9f, quiet = 1e9f, size = 0.0f;
    int   most = 0, count = 0, kinds = 0;
    for ( unsigned seed = 1; seed <= 40; ++seed )
        for ( int q = 0; q < 2; ++q )
        {
            FireworkShowS show;
            show.m_centre = { 0.0f, 40.0f, 96.0f }, show.m_length = q ? 0.0f : FinaleShow, show.m_quiet = q == 1,
            show.m_seed = seed;
            Fireworks f;
            f.start( show );
            f.planTo( q ? 120.0f : 60.0f );
            const std::vector<RocketS> &r = f.rockets();
            for ( size_t i = 1; i < r.size(); ++i )
                ( q ? quiet : least ) = std::min( q ? quiet : least, r[i].m_open - r[i - 1].m_open );
            for ( const RocketS &a : r )
            {
                int in = 0;
                for ( const RocketS &b : r ) in += b.m_open >= a.m_open && b.m_open < a.m_open + 1.0f ? 1 : 0;
                most = std::max( most, in );
                kinds |= 1 << static_cast<int>( a.m_kind );
                size = std::max( size, a.m_size / std::max( 1.0f, Vector3Distance( a.m_at, show.m_eye ) ) );
            }
            if ( !q ) count += static_cast<int>( r.size() );
        }
    log.check(
        least >= FireworkGap - 1e-3f && quiet >= 3.0f && most <= 2,
        "at most %d openings in any second (never closer than %.2f s; behind the scorecard and on the terrace %.1f s)",
        most, least, quiet );
    // A flower's share of a 50 degree picture: well under a quarter of ten degrees' worth of bright area (WCAG 2.3.1).
    log.check( size < 0.2f && kinds == ( 1 << static_cast<int>( FireworkE::COUNT ) ) - 1,
               "a flower fills a small part of the sky (radius %.0f degrees at most), every kind is shown (%d a show)",
               std::atan( size ) * RAD2DEG, count / 40 );
}

void feastsSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    whenSuite( log );
    rulesSuite( log );
    keysSuite( log );
    presentsSuite( log );
    fireworkSuite( log );
    placesSuite( log );
}

const SimSuiteRegistrarS g_suite( "feasts", &feastsSuite );

}   // namespace

}   // namespace evergreen
