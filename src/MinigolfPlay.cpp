/**
 * @file MinigolfPlay.cpp
 * @brief Minigolf in the clubhouse garden, played: the garden laid out behind the first tee, nine lanes one after the
 *        other, every player playing a lane out before the next (hot seat for one to four), the putter and the
 *        game's own swing meter, the aim with the usual controls, at most six strokes a lane (not in after them: 7 on
 *        the card), the pond's penalty stroke, the scorecard between the lanes and at the end, records; the computer
 *        plays in --demo (and the soak run). The companion watches from beside the lane.
 * @author Rene Weller
 */
#include "Cosy.h"

#include "Achievements.h"
#include "BallLook.h"
#include "Clubs.h"
#include "Game.h"
#include "GameHud.h"
#include "Lang.h"
#include "Palette.h"
#include "MenuUtil.h"
#include "MinigolfScene.h"
#include "Rng.h"
#include "Season.h"
#include "Terrace.h"
#include "Weather.h"
#include "Feasts.h"

#include <cmath>

namespace evergreen
{

using namespace menu;

namespace
{

const Color BallColor[4] = { { 236, 84, 72, 255 }, { 70, 136, 228, 255 }, { 250, 206, 64, 255 }, { 104, 196, 104, 255 } };
constexpr float BallScale = 1.3f;   ///< the minigolf ball is a little bigger than a golf ball (drawn)

/** @return the score's friendly name on a minigolf lane */
const char *miniScoreName( int strokes, int par )
{
    if ( strokes == 1 ) return L( "Ass!", "Hole in one!" );
    if ( strokes > MiniStrokeLimit ) return L( "Sieben notiert", "Seven noted" );
    const int d = strokes - par;
    if ( d <= -1 ) return L( "Unter Par!", "Under par!" );
    if ( d == 0 ) return L( "Par – schön!", "Par – lovely!" );
    if ( d == 1 ) return L( "Einer drüber", "One over" );
    return L( "Geschafft", "Done" );
}

}   // namespace

Vector3 Cosy::miniWorld( Vector2 p, float lift ) const
{
    const MiniHoleS &h = m_lanes[m_lane];
    return h.toWorld( { p.x, h.height( p ) + lift, p.y } );
}

void Cosy::loadGarden( Game &g )
{
    const CourseSpecS &c = course( m_course );
    for ( auto &d : g.m_decor ) d->unloadHole();
    if ( g.m_groundJob.valid() ) g.m_groundJob.get();
    g.m_terrain.build( miniGardenSpec( c ) );
    const MoodE   mood = g.moodFor( c );
    const ThemeE  theme = resolveLook( c.m_look ).m_theme;
    feastsBegin( g.m_settings, g.m_launch );   // the feasts and Christmas time (Feasts.h)
    const SeasonE season = resolveSeason( feastSeasonWish( g.m_launch.m_season >= 0 ? g.m_launch.m_season : g.m_settings.m_season ), theme );
    g.m_scenery.setMood( mood );
    g.m_scenery.setLook( resolveLook( c.m_look ) );
    g.m_scenery.setSeason( season, 0, static_cast<int>( std::max<size_t>( 2, c.m_holes.size() ) ) );   // the first hole's place: the clubhouse
    g.m_scenery.build( g.m_terrain, g.m_launch.m_graphics >= 0 ? g.m_launch.m_graphics : g.m_settings.m_graphics );
    if ( g.m_minimap.id > 0 ) UnloadTexture( g.m_minimap );
    g.m_minimap = makeMinimap( g.m_terrain );
    for ( auto &d : g.m_decor ) d->loadHole( g.m_terrain );
    g.m_loadedHole = -1, g.m_loadedCourse = -1, g.m_groundHole = -1, g.m_groundCourse = -1;   // the menu builds its hole again
    weatherSetSeason( season, nativeSeason( theme ) );
    weatherSetNight( g.nightWished() );
    g.m_round.m_weather = weatherForHole( -1, g.m_launch.m_weather >= 0 ? g.m_launch.m_weather : g.m_settings.m_weather, g.m_scenery.look().m_theme, mood, 0,
                                          g.m_launch.background() ? g.m_launch.m_seed : 0u );
    g.m_light = lightFor( mood, g.m_scenery.look() );
    g.m_play.start( g.m_terrain, g.m_launch.m_seed * 31u + 5u, 0.5f );
    g.m_scenery.setWind( g.m_play.wind().mean() );
    g.m_audio.setScene( c.m_look.m_theme, mood, clampf( Vector3Length( g.m_play.wind().mean() ) / 7.0f, 0.15f, 1.0f ), 0.0f, 0.0f );
    g.m_holeLoaded = true;
    g.m_show.holeStart( g.m_terrain, 0.0f );
    DecorEventS e{ DecorEventE::HOLE_START, g.m_terrain.tee() };
    for ( auto &d : g.m_decor ) d->onEvent( e );
    m_lanes.clear();
    for ( int i = 0; i < MiniHoleCount; ++i ) m_lanes.push_back( miniHole( i ) );
    if ( m_scene ) miniSceneFree( m_scene );
    m_scene = miniSceneBuild( m_lanes, g.m_terrain, season );
    // The clubhouse terrace at the garden's far end, looking over the lanes (the golfers there watch and wave).
    g.m_clubhouse.placeAt( g.m_terrain, MiniTerraceAt, Pi, static_cast<int>( season ), mood == MoodE::EVENING );
}

int Cosy::miniBallLook( const Game &g, int p ) const
{
    // A player's chosen look when it tells the balls apart; the classic white (or a look two players share) gets the
    // player's minigolf colour.
    const int look = ballLookOf( g.m_settings, p );
    if ( look == static_cast<int>( BallLookE::CLASSIC ) ) return -1;
    for ( int q = 0; q < m_players; ++q )
        if ( q != p && ballLookOf( g.m_settings, q ) == look ) return -1;
    return look;
}

Color Cosy::miniBallColour( const Game &g, int p ) const
{
    const int look = miniBallLook( g, p );
    if ( look < 0 ) return playerMarkColor( p, BallColor[std::clamp( p, 0, 3 )] );
    const std::vector<Color> c = ballLookColours( look );
    return c.empty() ? BallColor[std::clamp( p, 0, 3 )] : c.front();
}

void Cosy::miniStart( Game &g )
{
    m_clock = 0.0f;
    loadGarden( g );
    m_players = m_demo ? std::clamp( std::max( 1, g.m_launch.m_players ), 1, 4 ) : std::clamp( g.m_settings.m_players, 1, 4 );
    for ( int p = 0; p < 4; ++p )
    {
        m_character[p] = std::clamp( g.m_settings.m_playerChar[p], 0, std::max( 0, characterCount() - 1 ) );
        m_card[p] = MiniCardS{};
    }
    for ( int p = 0; p < 4; ++p )
    {
        const int o = p > 0 ? playerOutfit( m_character, g.m_settings.m_playerOutfit, p ) : characterOutfit( m_character[p] );
        m_looks[p] = o != characterOutfit( m_character[p] ) ? dressed( character( m_character[p] ), o ) : character( m_character[p] );
    }
    m_lane = std::clamp( g.m_launch.m_hole > 1 ? g.m_launch.m_hole - 1 : 0, 0, MiniHoleCount - 1 );
    m_recorded = false;
    m_soakStep = -1;
    g.m_menuUi.close();
    g.m_audio.setMusic( MusicE::ROUND_SOFT );
    miniBeginLane( g );
}

void Cosy::miniBeginLane( Game &g )
{
    m_player = 0;
    m_mini = MiniStepE::INTRO;
    m_stepTime = 0.0f;
    const MiniHoleS &h = m_lanes[m_lane];
    say( TextFormat( L( "Bahn %d · %s", "Lane %d · %s" ), m_lane + 1, L( h.m_nameDe.c_str(), h.m_nameEn.c_str() ) ), TextFormat( "Par %d", h.m_par ) );
    g.m_audio.play( SoundE::STING_HOLE, 0.5f );
    // From high behind the lane's tee, coming down to it.
    const Rectangle b = h.bounds();
    m_camPos = h.toWorld( { 0.0f, 4.2f, -3.8f } );
    m_camTarget = h.toWorld( { b.x + b.width * 0.5f, 0.0f, b.y + b.height * 0.55f } );
    m_camRate = -1.0f;   // snap
    m_ball = MiniBallS{};
    m_ball.m_pos = h.m_tee;
    m_strokes = 0;
}

void Cosy::miniBeginTurn( Game &g )
{
    const MiniHoleS &h = m_lanes[m_lane];
    m_mini = MiniStepE::AIM;
    m_stepTime = 0.0f;
    m_overview = false;
    if ( m_ball.m_phase != MiniPhaseE::REST || m_strokes == 0 )
    {
        m_ball = MiniBallS{};
        m_ball.m_pos = h.m_tee;
    }
    // The aim: at the cup where the way is about straight, else down the lane.
    const float direct = Vector2Distance( m_ball.m_pos, h.m_cup ), way = miniWayLeft( h, m_ball.m_pos );
    m_aim = way < direct * 1.12f + 0.1f ? std::atan2( h.m_cup.x - m_ball.m_pos.x, h.m_cup.y - m_ball.m_pos.y ) : 0.0f;
    if ( m_strokes > 0 && way >= direct * 1.12f + 0.1f )
    {
        // From somewhere on the lane: along the way to the cup (a step down the field).
        float   best = 1e9f;
        Vector2 to = h.m_cup;
        for ( int k = 0; k < 36; ++k )
        {
            const float   a = 2.0f * Pi * k / 36;
            const Vector2 q = m_ball.m_pos + Vector2{ std::sin( a ), std::cos( a ) } * 0.5f;
            const float   w = miniWayLeft( h, q );
            if ( w < best ) best = w, to = q;
        }
        m_aim = std::atan2( to.x - m_ball.m_pos.x, to.y - m_ball.m_pos.y );
    }
    m_markAim = 1e9f;
    m_markPower = -1.0f;
    m_markWait = 1.0f;
    m_line.clear();
    m_planned = false;
    m_strikeAt = -1.0f;
    // The meter: the putter's window.
    const DifficultyS diff = difficultyFor( g.m_settings.m_difficulty );
    ShotSetupS        su;
    su.m_club = putterIndex();
    su.m_type = ShotTypeE::PUTT;
    g.m_setup = su;
    g.m_meter.arm( meterWindow( su, m_looks[m_player], SurfaceE::PUTTING_GREEN, diff ), diff.m_meterTime, g.m_settings.m_assists.m_twoClick && !m_demo, -1.0f );
    g.m_pose = SwingPoseS{};
    g.m_pose.m_putt = true;
    g.m_react = 0.0f;
    if ( m_demo )
    {
        // The computer plans on a worker: the stroke and when to strike it (the windmill).
        const MiniHoleS *lane = &m_lanes[m_lane];
        const Vector2    from = m_ball.m_pos;
        const float      t0 = m_clock + 1.2f, rise = diff.m_meterTime;
        Rng              rng( static_cast<uint64_t>( m_clock * 1000.0f ) + static_cast<uint64_t>( m_lane * 31 + m_player * 7 + m_strokes ) );
        const float      aimErr = rng.normal() * 0.7f * DegToRad, powErr = 1.0f + rng.normal() * 0.03f;
        m_aiError = clampf( rng.normal() * 0.3f, -0.9f, 0.9f );
        m_planJob = std::async( std::launch::async,
                                [lane, from, t0, rise, aimErr, powErr]()
                                {
                                    MiniPlanS p = miniPlan( *lane, from, 90, 16 );
                                    p.m_aim += aimErr;
                                    p.m_power = clampf( p.m_power * powErr, 0.03f, 1.0f );
                                    const float d = rise * p.m_power * ( 1.0f + 1.0f / SwingMeter::FallSpeedUp );
                                    return std::make_pair( p, miniStrikeTime( *lane, from, p, t0 + d ) - d );
                                } );
    }
    if ( m_players > 1 && m_strokes == 0 )
        say( TextFormat( L( "%s ist dran", "%s to play" ), m_looks[m_player].m_name.c_str() ), TextFormat( L( "Bahn %d", "Lane %d" ), m_lane + 1 ) );
    if ( m_strokes == 0 && m_player > 0 ) m_camRate = -1.0f;   // the next player at the tee: the camera is there at once (never through the mill)
}

void Cosy::miniUpdateMark( int bounceLimit )
{
    // The power mark along the aim as it stands (the door of the windmill open), and the line it rolls.
    const MiniHoleS &h = m_lanes[m_lane];
    const MiniPlanS  p = miniPlanPower( h, m_ball.m_pos, m_aim );
    m_markPower = p.m_power;
    m_markAim = m_aim;
    m_line.clear();
    MiniBallS b;
    b.m_pos = m_ball.m_pos;
    miniStrike( b, m_aim, m_markPower );
    int bounces = 0, k = 0;
    std::vector<MiniEventS> ev;
    while ( b.m_phase == MiniPhaseE::ROLL && b.m_time < 20.0f )
    {
        ev.clear();
        miniStep( b, h, -1.0f, &ev );
        for ( const MiniEventS &e : ev ) bounces += e.m_kind == MiniEventE::RAIL || e.m_kind == MiniEventE::POST ? 1 : 0;
        if ( ( ++k % 12 ) == 0 ) m_line.push_back( miniWorld( b.m_pos, 0.012f ) );
        // easy shows the whole way, the others up to the first rail or post
        if ( bounces > bounceLimit ) break;
    }
}

void Cosy::miniPlaceGolfer( Game &g )
{
    const MiniHoleS &h = m_lanes[m_lane];
    const Vector3    f = { std::sin( m_aim ), 0.0f, std::cos( m_aim ) };
    const float      side = g.m_settings.m_leftHanded[std::clamp( m_player, 0, 3 )] ? -1.0f : 1.0f;   // a left-hander: the other side
    const Vector3    z = { -f.z * side, 0.0f, f.x * side };
    const ClubS     &c = club( putterIndex() );
    const Vector3    b = g.m_golfer.addressBall( c.m_lie, true, m_looks[m_player] );
    const Vector3    ball = miniWorld( m_ball.m_pos, BallRadius );
    auto             groundAt = [&]( Vector3 p )
    {
        // On the felt where the feet stand on it, else the lawn.
        const Vector2 l = { p.x - h.m_origin.x, p.z - h.m_origin.z };
        return h.onFloor( l, -0.06f ) ? h.m_origin.y + h.height( l ) : g.m_terrain.heightAt( p.x, p.z );
    };
    Vector3 feet = ball - f * b.x - z * b.z;
    feet.y = groundAt( feet );
    g.m_golferAt = feet;
    g.m_golferYaw = std::atan2( z.x, z.z );
    g.m_pose.m_clubLength = c.m_length;
    g.m_pose.m_clubLie = c.m_lie;
    g.m_pose.m_clubKind = 3;
    g.m_pose.m_putt = true;
    g.m_pose.m_chip = false;
    g.m_pose.m_tee = false;
    const Vector3 l = feet + f * 0.2f, r = feet - f * 0.2f;
    g.m_pose.m_groundL = clampf( groundAt( l ) - feet.y, -0.15f, 0.15f );
    g.m_pose.m_groundR = clampf( groundAt( r ) - feet.y, -0.15f, 0.15f );
}

void Cosy::miniStrikeNow( Game &g )
{
    const SwingResultS r = g.m_meter.result();
    // A timing error turns the putt a little (early: to the left), a missed third click more.
    const float err = ( r.m_missed ? 1.0f : r.m_error ) * 1.8f * DegToRad;
    m_from = m_ball.m_pos;
    miniStrike( m_ball, m_aim + err, r.m_power );
    ++m_strokes;
    m_follow = 0.0f;
    m_accum = 0.0f;
    m_rollDir = { std::sin( m_aim ), std::cos( m_aim ) };
    g.m_audio.playImpact( ClubKindE::PUTTER, SurfaceE::PUTTING_GREEN, r.m_power, false );
    g.m_pose.m_phase = 2.0f;
    m_mini = MiniStepE::ROLL;
    m_stepTime = 0.0f;
    DecorEventS e{ DecorEventE::SHOT_STRUCK, miniWorld( m_from ), r.m_power };
    for ( auto &d : g.m_decor ) d->onEvent( e );
}

void Cosy::miniEndStroke( Game &g )
{
    const MiniHoleS &h = m_lanes[m_lane];
    m_mini = MiniStepE::RESULT;
    m_stepTime = 0.0f;
    m_resultTimer = 1.0f;
    g.m_audio.setRoll( 0.0f, SurfaceE::PUTTING_GREEN );
    bool done = false;
    if ( m_ball.m_phase == MiniPhaseE::HOLED )
    {
        done = true;
        m_card[m_player].m_strokes[m_lane] = m_strokes;
        say( miniScoreName( m_strokes, h.m_par ), m_strokes == 1 ? L( "Mit dem ersten Schlag!", "With the very first putt!" ) : TextFormat( L( "%d Schläge", "%d strokes" ), m_strokes ) );
        g.m_pose.m_reaction = m_strokes == 1 ? ReactionE::HOP : m_strokes <= h.m_par ? ReactionE::FIST : ReactionE::NOD;
        g.m_react = 1.0f;
        if ( m_strokes <= h.m_par ) g.m_audio.playScore( m_strokes == 1 ? 1 : 3, m_strokes == 1 ? 3 : 4 );
        if ( m_strokes == 1 ) g.m_audio.play( SoundE::APPLAUSE_S, 0.6f );
        m_resultTimer = 2.3f;
        DecorEventS e{ DecorEventE::HOLED, miniWorld( h.m_cup ), 1.0f, m_strokes, h.m_par };
        for ( auto &d : g.m_decor ) d->onEvent( e );
    }
    else if ( m_ball.m_phase == MiniPhaseE::WATER )
    {
        ++m_strokes;   // a stroke more, again from where it was played
        g.m_audio.play( SoundE::SPLASH, 0.35f );
        say( L( "Platsch!", "Splash!" ), L( "Ein Strafschlag – noch einmal von vorher.", "One penalty stroke – again from where it was." ) );
        g.m_pose.m_reaction = ReactionE::FOREHEAD;
        g.m_react = -1.0f;
        m_ball = MiniBallS{};
        m_ball.m_pos = m_from;
        m_resultTimer = 1.8f;
    }
    else
    {
        g.m_pose.m_reaction = Vector2Distance( m_ball.m_pos, h.m_cup ) < 0.3f ? ReactionE::FOREHEAD : ReactionE::SHRUG;
        g.m_react = -0.5f;
        DecorEventS e{ DecorEventE::BALL_REST, miniWorld( m_ball.m_pos ) };
        for ( auto &d : g.m_decor ) d->onEvent( e );
    }
    if ( !done && m_strokes >= MiniStrokeLimit )
    {
        done = true;
        m_card[m_player].m_strokes[m_lane] = MiniStrokeLimit + 1;
        say( L( "Sechs Schläge", "Six strokes" ), L( "Die Bahn ist geschafft – sieben stehen auf der Karte.", "That's the lane – seven go on the card." ) );
        m_resultTimer = 2.0f;
    }
    if ( done ) m_ball.m_phase = MiniPhaseE::HOLED;   // the lane is over for this player
}

void Cosy::miniNextTurn( Game &g )
{
    // Every player plays the lane out, one after the other.
    for ( int p = m_player + 1; p < m_players; ++p )
        if ( m_card[p].m_strokes[m_lane] == 0 )
        {
            m_player = p;
            m_strokes = 0;
            m_ball = MiniBallS{};
            m_ball.m_pos = m_lanes[m_lane].m_tee;
            miniBeginTurn( g );
            return;
        }
    m_mini = MiniStepE::LANE_DONE;
    m_stepTime = 0.0f;
    g.m_audio.setMusic( MusicE::ROUND );
    if ( m_lane == MiniHoleCount - 1 )
    {
        m_mini = MiniStepE::CARD;
        miniRecords( g );
        g.m_audio.setMusic( g.m_settings.m_music ? MusicE::RESULTS : MusicE::NONE );
        if ( !m_demo ) g.m_audio.play( SoundE::FANFARE_ROUND );
        int best = 0;
        for ( int p = 1; p < m_players; ++p )
            if ( m_card[p].total() < m_card[best].total() ) best = p;
        say( m_players > 1 ? TextFormat( L( "%s gewinnt!", "%s wins!" ), m_looks[best].m_name.c_str() ) : TextFormat( L( "%d Schläge", "%d strokes" ), m_card[0].total() ),
             L( "Ein schöner Nachmittag im Clubgarten.", "A lovely afternoon in the clubhouse garden." ) );
    }
}

void Cosy::miniRecords( Game &g )
{
    if ( m_recorded || m_demo || !g.m_launch.m_screenshot.empty() ) return;
    m_recorded = true;
    SettingsS &s = g.m_settings;
    s.count( "mini:rounds" );
    int best = 0;
    for ( int p = 0; p < m_players; ++p )
    {
        best = p == 0 || m_card[p].total() < best ? m_card[p].total() : best;
        for ( int i = 0; i < MiniHoleCount; ++i )
            if ( m_card[p].m_strokes[i] == 1 ) s.count( "mini:aces" );
    }
    int &rec = s.m_best["mini:best"];
    if ( best > 0 && ( rec == 0 || best < rec ) )
    {
        if ( rec > 0 ) toastShow( L( "Neuer Minigolf-Rekord", "New minigolf record" ), TextFormat( L( "%d Schläge auf neun Bahnen", "%d strokes over nine lanes" ), best ), { 140, 214, 120, 255 } );
        rec = best;
    }
    g.acornToast( AcornsMini );   // a round of minigolf brings acorns for the terrace, too
}

void Cosy::miniFrame( Game &g, float dt, bool render )
{
    const MiniHoleS &h = m_lanes[m_lane];
    InputS          &in = g.m_in;
    // The photo mode while aiming or after a stroke: the garden stands still.
    if ( ( m_mini == MiniStepE::AIM || m_mini == MiniStepE::RESULT || m_mini == MiniStepE::LANE_DONE || g.m_show.photo() ) && !m_demo && photo( g, dt, m_looks[m_player] ) )
    {
        if ( render ) miniDraw( g );
        g.m_show.afterFrame();
        return;
    }
    g.m_screen = m_mini == MiniStepE::AIM ? ScreenE::AIM : m_mini == MiniStepE::SWING ? ScreenE::SWING : ScreenE::RESULT;   // the touch layer's controls
    const bool computer = m_demo;
    bool       pet = false;
    switch ( m_mini )
    {
    case MiniStepE::INTRO:
        if ( m_stepTime > 2.6f || in.pressed( ActionE::SWING ) || in.pressed( ActionE::SKIP ) || ( m_demo && m_stepTime > 1.6f ) ) miniBeginTurn( g );
        break;
    case MiniStepE::AIM:
    {
        if ( !computer && in.pressed( ActionE::PAUSE ) )
        {
            m_miniPaused = m_mini;
            m_mini = MiniStepE::PAUSE;
            m_pauseSel = 0;
            break;
        }
        if ( computer )
        {
            if ( !m_planned && m_planJob.valid() && m_planJob.wait_for( std::chrono::seconds( 0 ) ) == std::future_status::ready )
            {
                const auto r = m_planJob.get();
                m_plan = r.first;
                m_strikeAt = std::max( r.second, m_clock + 0.6f );
                m_planned = true;
            }
            if ( m_planned )
            {
                m_aim = approach( m_aim, m_aim + std::remainder( m_plan.m_aim - m_aim, 2.0f * Pi ), 3.0f, dt );
                if ( m_clock >= m_strikeAt )
                {
                    m_aim = m_plan.m_aim;
                    g.m_meter.click();
                    g.m_audio.play( SoundE::METER, 0.0f );
                    m_mini = MiniStepE::SWING;
                    m_stepTime = 0.0f;
                }
            }
        }
        else
        {
            const float before = m_aim;
            if ( std::fabs( in.m_aim ) > 0.0f ) m_aim -= in.m_aim * ( in.down( ActionE::SKIP ) ? 0.12f : 0.45f ) * dt;
            if ( in.pressed( ActionE::AIM_PIN ) ) m_aim = std::atan2( h.m_cup.x - m_ball.m_pos.x, h.m_cup.y - m_ball.m_pos.y );
            if ( in.pressed( ActionE::LOOK ) ) m_overview = !m_overview;
            m_markWait = m_aim != before ? 0.0f : m_markWait + dt;
            if ( m_markWait > 0.12f && m_aim != m_markAim )
            {
                miniUpdateMark( g.m_settings.m_difficulty == 0 ? 99 : 1 );
                g.m_meter.setRecommend( g.m_settings.m_assists.m_powerMark ? m_markPower : -1.0f );
            }
            pet = in.pressed( ActionE::PET );
            if ( in.pressed( ActionE::SWING ) )
            {
                g.m_meter.click();
                g.m_audio.play( SoundE::METER, 0.0f );
                m_mini = MiniStepE::SWING;
                m_stepTime = 0.0f;
            }
        }
        miniPlaceGolfer( g );
        break;
    }
    case MiniStepE::SWING:
    {
        if ( g.m_launch.m_meterPower >= 0.0f ) g.m_meter.hold( g.m_launch.m_meterPower, g.m_launch.m_meterFalling );
        else g.m_meter.update( dt );
        if ( computer )
        {
            if ( g.m_meter.state() == SwingMeter::StateE::RISING && g.m_meter.marker() >= m_plan.m_power - 1e-3f ) g.m_meter.click();
            else if ( g.m_meter.state() == SwingMeter::StateE::FALLING && g.m_meter.marker() <= m_aiError * g.m_meter.window() ) g.m_meter.click();
        }
        else if ( in.pressed( ActionE::SWING ) )
        {
            g.m_meter.click();
            g.m_audio.play( g.m_meter.state() == SwingMeter::StateE::DONE ? SoundE::METER_CONFIRM : SoundE::METER, 0.55f );
        }
        // The stroke follows the meter (Game::updateSwing()'s putting stroke).
        if ( g.m_meter.state() == SwingMeter::StateE::RISING )
        {
            g.m_pose.m_top = 1.0f;
            g.m_pose.m_phase = g.m_meter.marker();
        }
        else if ( g.m_meter.state() == SwingMeter::StateE::FALLING )
        {
            g.m_pose.m_top = std::max( g.m_meter.power(), 0.15f );
            const float left = std::max( g.m_meter.marker(), 0.0f ) * difficultyFor( g.m_settings.m_difficulty ).m_meterTime / SwingMeter::FallSpeedUp;
            g.m_pose.m_phase = 1.0f + clampf( 1.0f - left / 0.55f, 0.0f, 1.0f );
        }
        miniPlaceGolfer( g );
        if ( g.m_meter.state() == SwingMeter::StateE::DONE ) miniStrikeNow( g );
        break;
    }
    case MiniStepE::ROLL:
    {
        m_follow += dt;
        g.m_pose.m_phase = std::min( 3.0f, 2.0f + m_follow / 0.7f );
        m_accum += dt * ( in.down( ActionE::SKIP ) ? 3.0f : 1.0f );
        std::vector<MiniEventS> ev;
        float         t = m_clock - m_accum;
        const Vector2 before = m_ball.m_pos;
        while ( m_accum >= MiniStep && m_ball.m_phase == MiniPhaseE::ROLL )
        {
            miniStep( m_ball, h, t, &ev );
            m_accum -= MiniStep;
            t += MiniStep;
        }
        for ( const MiniEventS &e : ev )
            switch ( e.m_kind )
            {
            case MiniEventE::RAIL:
            case MiniEventE::POST: g.m_audio.play( SoundE::MINI_RAIL, e.m_strength ); break;
            case MiniEventE::SAIL: g.m_audio.play( SoundE::MINI_WINDMILL, 0.5f ), g.m_audio.play( SoundE::MINI_RAIL, e.m_strength * 0.6f ); break;
            case MiniEventE::BRIDGE: g.m_audio.play( SoundE::MINI_BRIDGE, e.m_strength ); break;
            case MiniEventE::CUP: g.m_audio.play( SoundE::MINI_CUP, e.m_strength ); break;
            case MiniEventE::LIP: g.m_audio.play( SoundE::LIP_OUT, 0.4f ); break;
            default: break;
            }
        if ( h.m_mill && before.y < h.m_millDoor.y && m_ball.m_pos.y >= h.m_millDoor.y ) g.m_audio.play( SoundE::MINI_WINDMILL, 0.7f );   // through the door
        const float sp = Vector2Length( m_ball.m_vel );
        g.m_audio.setRoll( m_ball.m_phase == MiniPhaseE::ROLL ? sp / 5.0f : 0.0f, SurfaceE::PUTTING_GREEN );
        if ( sp > 0.2f ) m_rollDir = Vector2Normalize( Vector2Lerp( m_rollDir, m_ball.m_vel / sp, clampf( dt * 2.5f, 0.0f, 1.0f ) ) );
        if ( m_ball.m_phase != MiniPhaseE::ROLL ) miniEndStroke( g );
        break;
    }
    case MiniStepE::RESULT:
        m_follow += dt;
        g.m_pose.m_phase = std::min( 3.0f, 2.0f + m_follow / 0.7f );
        m_resultTimer -= dt * ( in.down( ActionE::SKIP ) || in.pressed( ActionE::SWING ) ? 4.0f : 1.0f );
        pet = !computer && in.pressed( ActionE::PET );
        if ( m_resultTimer <= 0.0f )
        {
            g.m_react = 0.0f;
            g.m_pose.m_reaction = ReactionE::NONE;
            if ( m_ball.m_phase == MiniPhaseE::HOLED ) miniNextTurn( g );
            else miniBeginTurn( g );
        }
        break;
    case MiniStepE::LANE_DONE:
        if ( m_stepTime > ( m_demo ? 1.5f : 6.0f ) || ( m_stepTime > 0.5f && ( in.pressed( ActionE::SWING ) || in.pressed( ActionE::SKIP ) ) ) )
        {
            m_lane = std::min( m_lane + 1, MiniHoleCount - 1 );
            g.m_audio.setMusic( MusicE::ROUND_SOFT );
            miniBeginLane( g );
        }
        break;
    case MiniStepE::CARD:
        if ( m_demo && m_stepTime > 3.0f )
        {
            if ( g.m_launch.m_soak ) soak( g, static_cast<int>( m_mini ), true );
            else if ( m_stepTime > 8.0f ) leave( g );
        }
        else if ( !m_demo && m_stepTime > 0.8f && ( in.pressed( ActionE::SWING ) || in.pressed( ActionE::BACK ) || in.pressed( ActionE::PAUSE ) ) )
            leave( g );
        if ( !active() ) return;
        break;
    case MiniStepE::PAUSE:
    {
        static const char *const de[4] = { "Weiter", "Fotomodus", "Bahn überspringen", "Zurück zum Menü" };
        static const char *const en[4] = { "Continue", "Photo mode", "Skip the lane", "Back to the menu" };
        const char *lines[4] = { L( de[0], en[0] ), L( de[1], en[1] ), L( de[2], en[2] ), L( de[3], en[3] ) };
        int chosen = -1;
        if ( pauseMenu( g, lines, 4, chosen ) )
        {
            m_mini = m_miniPaused;
            if ( chosen == 1 ) g.m_show.askPhoto();   // touch has no F12
            else if ( chosen == 2 )
            {
                for ( int p = 0; p < m_players; ++p )
                    if ( m_card[p].m_strokes[m_lane] == 0 ) m_card[p].m_strokes[m_lane] = MiniStrokeLimit + 1;
                m_player = m_players - 1;
                miniNextTurn( g );
            }
            else if ( chosen == 3 )
            {
                leave( g );
                return;
            }
        }
        break;
    }
    }

    // The golfer, the companion beside the lane, the critters, the camera.
    const CharacterS &look = m_looks[m_player];
    if ( g.m_react != 0.0f && ( m_mini == MiniStepE::RESULT || m_mini == MiniStepE::LANE_DONE ) ) g.m_pose.m_react = approach( g.m_pose.m_react, g.m_react, 5.0f, dt );
    else g.m_pose.m_react = approach( g.m_pose.m_react, 0.0f, 6.0f, dt );
    g.m_golfer.update( g.m_pose, look, dt );
    g.m_clubhouse.update( dt, g.m_settings, &g.m_audio );
    {
        const Rectangle b = h.bounds();
        const Vector3   side = h.toWorld( { b.x - 0.1f, 0.0f, clampf( m_ball.m_pos.y, b.y + 1.0f, b.y + b.height - 1.0f ) } );
        companion( g, { side.x, g.m_terrain.heightAt( side.x, side.z ), side.z }, 0.0f, pet, dt, look );
    }
    // The camera's wish by the step.
    const Vector3 up = { 0.0f, 1.0f, 0.0f };
    const Vector3 ball = miniWorld( m_ball.m_pos, BallRadius * BallScale );
    float         rate = 3.5f;
    switch ( m_mini )
    {
    case MiniStepE::INTRO:
    {
        const Rectangle b = h.bounds();
        const float     k = smooth01( clampf( ( m_stepTime - 0.3f ) / 2.3f, 0.0f, 1.0f ) );
        const Vector3   from = h.toWorld( { b.x + b.width * 0.5f + 1.8f, 4.5f, -3.0f } ), to = h.toWorld( { 0.0f, 1.6f + h.m_tee.y * 0.0f, h.m_tee.y - 2.6f } );
        m_camPos = Vector3Lerp( from, to, k );
        m_camTarget = Vector3Lerp( h.toWorld( { b.x + b.width * 0.5f, 0.0f, b.y + b.height * 0.6f } ), miniWorld( { 0.0f, h.m_tee.y + 3.0f } ), k );
        rate = m_camRate < 0.0f ? -1.0f : 6.0f;
        m_camRate = 6.0f;
        break;
    }
    case MiniStepE::AIM:
    case MiniStepE::SWING:
    case MiniStepE::PAUSE:
    {
        const Vector3 f = { std::sin( m_aim ), 0.0f, std::cos( m_aim ) };
        if ( m_overview )
        {
            const Rectangle b = h.bounds();
            m_camPos = h.toWorld( { b.x + b.width * 0.5f, 7.5f, b.y - 2.5f } );
            m_camTarget = h.toWorld( { b.x + b.width * 0.5f, 0.0f, b.y + b.height * 0.55f } );
        }
        else
        {
            if ( m_camRate < 0.0f ) rate = -1.0f, m_camRate = 4.0f;
            // Behind the ball, a little to the side away from the golfer (who stands on the left of the line).
            const Vector3 left = { f.z, 0.0f, -f.x };
            m_camPos = ball - f * 2.4f - left * 0.55f + up * 1.5f;
            // Just past the windmill the camera would stand in the tower: over its cap instead.
            if ( h.m_mill && m_ball.m_pos.y > h.m_millDoor.y && m_ball.m_pos.y < h.m_millDoor.y + h.m_millDepth + 2.8f ) m_camPos = m_camPos + up * 1.9f;
            m_camTarget = ball + f * 3.2f - left * 0.1f - up * 0.2f;
        }
        if ( rate >= 0.0f ) rate = 4.0f;
        break;
    }
    case MiniStepE::ROLL:
    case MiniStepE::RESULT:
    {
        // Behind the rolling ball and above it, to the side away from where the golfer stood; it stays where it was
        // while the ball leaves the golfer (no head in the picture), and looks in from the side through the windmill.
        const Vector3 d = { m_rollDir.x, 0.0f, m_rollDir.y }, left = { d.z, 0.0f, -d.x };
        const bool    mill = h.m_mill && m_ball.m_pos.y > h.m_millDoor.y - 1.2f && m_ball.m_pos.y < h.m_millDoor.y + h.m_millDepth + 2.8f;
        if ( Vector2Distance( m_ball.m_pos, m_from ) > 1.6f || m_mini == MiniStepE::RESULT ) m_camPos = ball - d * 2.5f - left * 0.5f + up * 2.1f;
        if ( mill ) m_camPos = h.toWorld( { -2.6f, 1.5f, m_ball.m_pos.y - 0.6f } );
        m_camTarget = ball + d * 1.0f;
        rate = 3.0f;
        break;
    }
    case MiniStepE::LANE_DONE:
        m_camPos = miniWorld( h.m_cup ) + Vector3{ 1.6f, 2.2f, 2.8f };
        m_camTarget = miniWorld( h.m_cup );
        rate = 1.5f;
        break;
    case MiniStepE::CARD:
    {
        // Over the garden towards the clubhouse.
        const Vector3 club = { MiniTerraceAt.x, g.m_terrain.heightAt( MiniTerraceAt.x, MiniTerraceAt.z ) + 14.0f, MiniTerraceAt.z };
        m_camPos = { club.x * 0.2f + 5.0f, g.m_terrain.heightAt( 0.0f, 30.0f ) + 6.0f, 30.0f };
        m_camTarget = { club.x, club.y - 22.0f, club.z };   // the clubhouse in the picture's upper part, over the card
        rate = 0.8f;
        break;
    }
    }
    CamInputS ci;
    ci.m_freePos = m_camPos;
    ci.m_freeTarget = m_camTarget;
    ci.m_freeFov = 46.0f;
    ci.m_freeRate = rate;
    if ( rate < 0.0f )
    {
        ci.m_freeRate = 0.0f;   // exact
        g.m_camera.snap();
    }
    g.m_camera.update( CamModeE::FREE, ci, g.m_terrain, dt );
    g.m_show.update( dt, m_mini == MiniStepE::AIM || m_mini == MiniStepE::SWING, m_mini == MiniStepE::RESULT, g.m_camera.camera() );
    // The windmill's sails: a creak once a turn, softer from afar (and when a ball goes through, see ROLL).
    if ( m_scene )
        for ( const MiniHoleS &mh : m_lanes )
            if ( mh.m_mill )
            {
                const int q = static_cast<int>( std::floor( mh.millAngle( m_clock ) / ( 2.0f * Pi ) ) );
                if ( q != m_sailIdx )
                {
                    m_sailIdx = q;
                    const float d = Vector3Distance( g.m_camera.camera().position, mh.toWorld( { 0.0f, 1.3f, mh.m_millDoor.y } ) );
                    if ( d < 22.0f ) g.m_audio.play( SoundE::MINI_WINDMILL, clampf( 1.0f - d / 22.0f, 0.1f, 0.8f ) );
                }
            }
    soak( g, static_cast<int>( m_mini ) * 100 + m_lane * 10 + m_player, false );
    if ( render ) miniDraw( g );
}

void Cosy::miniDraw( Game &g )
{
    BeginDrawing();
    ClearBackground( BLACK );
    const MiniHoleS  &h = m_lanes[m_lane];
    const CharacterS &look = m_looks[m_player];
    const Camera3D    cam = g.m_camera.camera();
    const float       yaw = photoYaw( g, g.m_golferYaw );   // posing for a photo: facing the camera
    const Vector3     f = { std::sin( yaw ), 0.0f, std::cos( yaw ) };
    Matrix            gm = MatrixIdentity();
    gm.m0 = f.z, gm.m1 = 0.0f, gm.m2 = -f.x;
    gm.m8 = f.x, gm.m9 = 0.0f, gm.m10 = f.z;
    gm.m12 = g.m_golferAt.x, gm.m13 = g.m_golferAt.y, gm.m14 = g.m_golferAt.z;
    if ( g.m_settings.m_leftHanded[std::clamp( m_player, 0, 3 )] ) gm = MatrixMultiply( MatrixScale( -1.0f, 1.0f, 1.0f ), gm );
    const bool golferOn = m_mini != MiniStepE::INTRO && m_mini != MiniStepE::CARD && m_mini != MiniStepE::LANE_DONE;
    drawWorld( g, cam, golferOn ? &look : nullptr, gm, 28.0f,
               [&]()
               {
                   Renderer &r = g.m_renderer;
                   if ( m_scene ) miniSceneDraw( *m_scene, r, m_lanes, m_clock );
                   if ( g.m_clubhouse.placed() )
                   {
                       g.m_clubhouse.draw( r, g.m_golfer );                // poses its figures with the same Golfer:
                       if ( golferOn ) g.m_golfer.update( g.m_pose, look, 0.0f );   // the player's pose back for the next pass
                   }
                   // The ball in the player's colour, its soft shadow on the felt.
                   if ( m_ball.m_phase != MiniPhaseE::HOLED || m_mini == MiniStepE::ROLL || ( m_mini == MiniStepE::RESULT && m_strokes > 0 ) )
                   {
                       const bool    in = m_ball.m_phase == MiniPhaseE::HOLED;
                       const Vector3 b = miniWorld( m_ball.m_pos, in ? -0.035f : BallRadius * BallScale );
                       const float   s = BallScale;
                       const int     own = miniBallLook( g, m_player );
                       if ( own >= 0 ) ballDraw( r, own, b, s, ballRoll( b ) );   // the player's own look
                       else r.draw( g.m_ballMesh, LitModeE::PLAIN, MatrixMultiply( MatrixScale( s, s, s ), MatrixTranslate( b.x, b.y, b.z ) ), playerMarkColor( m_player, BallColor[m_player] ) );
                       if ( !r.inShadowPass() && !in )
                       {
                           const Vector3 gnd = miniWorld( m_ball.m_pos, 0.003f );
                           const float   rr = BallRadius * s * 1.25f;
                           r.draw( g.m_discMesh, LitModeE::DECAL, MatrixMultiply( MatrixScale( rr, 1, rr ), MatrixTranslate( gnd.x, gnd.y, gnd.z ) ), { 0, 0, 0, 140 } );
                       }
                   }
                   // The aim: soft dots along it, the putt line (assist) at the mark's power.
                   if ( !r.inShadowPass() && ( m_mini == MiniStepE::AIM || m_mini == MiniStepE::SWING ) && !g.m_show.photo() && !m_demo )
                   {
                       std::vector<Vector3> pts;
                       std::vector<Color>   cols;
                       for ( int k = 1; k <= 8; ++k )
                       {
                           const Vector2 p = m_ball.m_pos + Vector2{ std::sin( m_aim ), std::cos( m_aim ) } * ( 0.12f * k );
                           if ( !h.onFloor( p ) ) break;
                           pts.push_back( miniWorld( p, 0.01f ) );
                           cols.push_back( { 255, 252, 236, static_cast<unsigned char>( 230 - 20 * k ) } );
                       }
                       if ( g.m_settings.m_assists.m_puttLine && m_line.size() > 1 )
                           for ( size_t k = 0; k < m_line.size(); ++k ) pts.push_back( m_line[k] ), cols.push_back( paletteOr( PaletteE::AIM_POINT, { 140, 230, 210, 150 } ) );
                       if ( !pts.empty() ) r.drawSoftDots( pts.data(), cols.data(), static_cast<int>( pts.size() ), 0.012f );
                   }
               } );
    beginHud( g );
    if ( g.m_show.photo() ) photoHud( g );
    else miniHud( g );
    endHud( g );
}

void Cosy::miniCardDraw( Game &g, bool final )
{
    const Ui   &ui = g.m_ui;
    const float W = Ui::viewW(), H = Ui::viewH();
    const float cw = std::min( W - S( 80 ), S( 900 ) ), rowH = S( 44 );
    const float ch = S( 150 ) + rowH * ( m_players + 1 ) + ( final ? S( 50 ) : 0.0f );
    const Rectangle p = { W * 0.5f - cw * 0.5f, H * 0.5f - ch * 0.5f + ( final ? S( 120 ) : 0.0f ), cw, ch };
    ui.panel( p, Paper );
    ui.text( final ? L( "Minigolf im Clubgarten", "Minigolf in the clubhouse garden" ) : TextFormat( L( "Nach Bahn %d", "After lane %d" ), m_lane + 1 ), W * 0.5f,
             p.y + S( 16 ), S( 36 ), Ink, AlignE::CENTER, false );
    const float nameW = S( 190 ), x0 = p.x + S( 24 ) + nameW, colW = ( cw - S( 48 ) - nameW - S( 80 ) ) / MiniHoleCount;
    float       y = p.y + S( 76 );
    ui.text( L( "Bahn", "Lane" ), p.x + S( 24 ), y, S( 20 ), Soft, AlignE::LEFT, false );
    for ( int i = 0; i < MiniHoleCount; ++i )
    {
        if ( i == m_lane && !final ) DrawRectangleRounded( { x0 + colW * i + S( 2 ), y - S( 4 ), colW - S( 4 ), rowH * ( m_players + 1 ) + S( 6 ) }, 0.2f, 6, Pick );
        ui.text( TextFormat( "%d", i + 1 ), x0 + colW * ( i + 0.5f ), y, S( 20 ), Soft, AlignE::CENTER, false );
        ui.text( TextFormat( "%d", m_lanes[i].m_par ), x0 + colW * ( i + 0.5f ), y + S( 22 ), S( 18 ), Soft, AlignE::CENTER, false );
    }
    ui.text( L( "Summe", "Total" ), x0 + colW * MiniHoleCount + S( 40 ), y, S( 20 ), Soft, AlignE::CENTER, false );
    y += rowH + S( 6 );
    int winner = 0;
    for ( int q = 1; q < m_players; ++q )
        if ( m_card[q].total() < m_card[winner].total() ) winner = q;
    for ( int q = 0; q < m_players; ++q )
    {
        DrawCircleV( { p.x + S( 34 ), y + S( 13 ) }, S( 8 ), miniBallColour( g, q ) );
        DrawCircleLinesV( { p.x + S( 34 ), y + S( 13 ) }, S( 8 ), Fade( Ink, 0.45f ) );   // a white look (the snowball) on the paper
        ui.text( m_looks[q].m_name, p.x + S( 50 ), y, S( 24 ), Ink, AlignE::LEFT, false );
        for ( int i = 0; i < MiniHoleCount; ++i )
        {
            const int s = m_card[q].m_strokes[i];
            if ( s <= 0 ) continue;
            const Color c = s == 1 ? Sun : s < m_lanes[i].m_par ? Leaf : s > MiniStrokeLimit ? Color{ 190, 110, 100, 255 } : Ink;
            if ( s == 1 ) DrawCircleLinesV( { x0 + colW * ( i + 0.5f ), y + S( 13 ) }, S( 14 ), Sun );
            ui.text( TextFormat( "%d", s ), x0 + colW * ( i + 0.5f ), y, S( 24 ), c, AlignE::CENTER, false );
        }
        ui.text( TextFormat( "%d", m_card[q].total() ), x0 + colW * MiniHoleCount + S( 40 ), y, S( 26 ), final && q == winner && m_players > 1 ? Leaf : Ink,
                 AlignE::CENTER, false );
        y += rowH;
    }
    if ( final )
    {
        const std::string rec = minigolfRecordText( g.m_settings );
        ui.text( rec.empty() ? L( "Höchstens sechs Schläge je Bahn – danach zählen sieben.", "Six strokes a lane at most – then seven count." ) : rec, W * 0.5f,
                 y + S( 10 ), S( 20 ), Soft, AlignE::CENTER, false );
    }
    const bool touch = g.m_touch.enabled();
    ui.text( final ? ( touch ? L( "Tippen: zurück zum Menü", "Tap: back to the menu" ) : L( "Leertaste: zurück zum Menü", "Space: back to the menu" ) )
                   : ( touch ? L( "Tippen: weiter", "Tap: continue" ) : L( "Leertaste: weiter", "Space: continue" ) ),
             W * 0.5f, p.y + p.height - S( 34 ), S( 18 ), Soft, AlignE::CENTER, false );
}

void Cosy::miniHud( Game &g )
{
    const float W = Ui::viewW(), H = Ui::viewH();
    if ( m_mini == MiniStepE::LANE_DONE || m_mini == MiniStepE::CARD )
    {
        miniCardDraw( g, m_mini == MiniStepE::CARD );
        drawBanner( g );
        return;
    }
    if ( slimHud( g.m_settings ) )
        miniSlim( g );
    else
        miniPanels( g );
    if ( m_demo && !g.m_film.active() ) g.m_ui.text( "Demo", W - S( 20 ), H - S( 40 ), S( 22 ), { 255, 255, 255, 160 }, AlignE::RIGHT );
    drawBanner( g );
    if ( m_mini == MiniStepE::PAUSE )
    {
        static const char *const de[4] = { "Weiter", "Fotomodus", "Bahn überspringen", "Zurück zum Menü" };
        static const char *const en[4] = { "Continue", "Photo mode", "Skip the lane", "Back to the menu" };
        const char *lines[4] = { L( de[0], en[0] ), L( de[1], en[1] ), L( de[2], en[2] ), L( de[3], en[3] ) };
        drawPause( g, lines, 4 );
    }
}

void Cosy::miniPanels( Game &g )
{
    const Ui        &ui = g.m_ui;
    const float      W = Ui::viewW(), H = Ui::viewH();
    const MiniHoleS &h = m_lanes[m_lane];
    // The lane's panel: number, name, par, whose turn, the strokes.
    const Rectangle p = { S( 20 ), S( 18 ), S( 300 ), S( m_players > 1 ? 136 : 112 ) };
    ui.panel( p, Paper );
    ui.text( TextFormat( L( "Bahn %d", "Lane %d" ), m_lane + 1 ), p.x + S( 16 ), p.y + S( 8 ), S( 30 ), Ink, AlignE::LEFT, false );
    ui.text( TextFormat( "Par %d", h.m_par ), p.x + p.width - S( 16 ), p.y + S( 14 ), S( 22 ), Soft, AlignE::RIGHT, false );
    ui.text( L( h.m_nameDe.c_str(), h.m_nameEn.c_str() ), p.x + S( 16 ), p.y + S( 44 ), S( 22 ), Leaf, AlignE::LEFT, false );
    ui.text( TextFormat( L( "Schlag %d von höchstens %d", "Stroke %d of at most %d" ), std::clamp( m_strokes + ( m_mini == MiniStepE::AIM || m_mini == MiniStepE::SWING || m_mini == MiniStepE::INTRO ? 1 : 0 ), 1, MiniStrokeLimit ),
                         MiniStrokeLimit ),
             p.x + S( 16 ), p.y + S( 74 ), S( 18 ), Soft, AlignE::LEFT, false );
    if ( m_players > 1 )
    {
        DrawCircleV( { p.x + S( 24 ), p.y + S( 112 ) }, S( 7 ), miniBallColour( g, m_player ) );
        DrawCircleLinesV( { p.x + S( 24 ), p.y + S( 112 ) }, S( 7 ), Fade( Ink, 0.45f ) );
        ui.text( m_looks[m_player].m_name, p.x + S( 38 ), p.y + S( 100 ), S( 22 ), Ink, AlignE::LEFT, false );
        // the others' totals on the right
        const Rectangle q = { W - S( 220 ), S( 18 ), S( 200 ), S( 20 ) + S( 30 ) * m_players };
        ui.panel( q, Paper );
        for ( int k = 0; k < m_players; ++k )
        {
            DrawCircleV( { q.x + S( 20 ), q.y + S( 24 ) + S( 30 ) * k }, S( 6 ), miniBallColour( g, k ) );
            DrawCircleLinesV( { q.x + S( 20 ), q.y + S( 24 ) + S( 30 ) * k }, S( 6 ), Fade( Ink, 0.45f ) );
            ui.text( m_looks[k].m_name, q.x + S( 34 ), q.y + S( 12 ) + S( 30 ) * k, S( 19 ), k == m_player ? Ink : Soft, AlignE::LEFT, false );
            ui.text( TextFormat( "%d", m_card[k].total() ), q.x + q.width - S( 16 ), q.y + S( 12 ) + S( 30 ) * k, S( 19 ), Ink, AlignE::RIGHT, false );
        }
    }
    // The meter: the putter's power from the impact line to full, the window, the mark, the marker.
    if ( m_mini == MiniStepE::AIM || m_mini == MiniStepE::SWING || ( m_mini == MiniStepE::ROLL && m_stepTime < 0.6f ) )
    {
        const SwingMeter &m = g.m_meter;
        const float       bw = std::min( S( 520 ), W - S( 80 ) ), bh = S( 30 ), x0 = W * 0.5f - bw * 0.5f, y = H - S( 96 );
        const float       lo = -0.3f, hi = 1.0f;
        auto              X = [&]( float v ) { return x0 + ( v - lo ) / ( hi - lo ) * bw; };
        ui.panel( { x0 - S( 14 ), y - S( 40 ), bw + S( 28 ), bh + S( 70 ) }, Paper );
        ui.text( L( "Kraft", "Power" ), x0, y - S( 34 ), S( 18 ), Soft, AlignE::LEFT, false );
        DrawRectangleRounded( { x0, y, bw, bh }, 0.4f, 8, { 236, 228, 214, 255 } );
        DrawRectangleGradientH( static_cast<int>( X( 0.0f ) ), static_cast<int>( y + S( 4 ) ), static_cast<int>( X( 1.0f ) - X( 0.0f ) ), static_cast<int>( bh - S( 8 ) ),
                                paletteColor( PaletteE::METER_LOW ), paletteColor( PaletteE::METER_FULL ) );
        const float w = m.window();
        DrawRectangleRounded( { X( -w ), y - S( 3 ), X( w ) - X( -w ), bh + S( 6 ) }, 0.3f, 6, withAlpha( paletteColor( PaletteE::METER_WINDOW ), 210 ) );
        if ( colourAid() ) DrawRectangleLinesEx( { X( -w ), y - S( 3 ), X( w ) - X( -w ), bh + S( 6 ) }, S( 2 ), { 30, 26, 22, 255 } );
        DrawRectangleRec( { X( 0.0f ) - S( 1 ), y - S( 6 ), S( 2 ), bh + S( 12 ) }, { 255, 255, 255, 230 } );
        if ( g.m_settings.m_assists.m_powerMark && m_markPower > 0.0f && !m_demo )
        {
            const float rx = X( m_markPower );
            DrawRectangleRec( { rx - S( 12 ), y - S( 2 ), S( 24 ), bh + S( 4 ) }, { 255, 255, 255, 110 } );
            DrawLineEx( { rx, y + bh + S( 2 ) }, { rx, y - S( 22 ) }, S( 3 ), { 84, 72, 62, 255 } );
            DrawTriangle( { rx, y - S( 23 ) }, { rx, y - S( 10 ) }, { rx + S( 18 ), y - S( 16 ) }, { 222, 98, 86, 255 } );
        }
        if ( m.state() == SwingMeter::StateE::FALLING || m.state() == SwingMeter::StateE::DONE )
            DrawRectangleRec( { X( m.power() ) - S( 2 ), y - S( 6 ), S( 4 ), bh + S( 12 ) }, paletteColor( PaletteE::METER_SET ) );
        if ( m.state() != SwingMeter::StateE::IDLE ) DrawRectangleRounded( { X( m.marker() ) - S( 4 ), y - S( 9 ), S( 8 ), bh + S( 18 ) }, 0.5f, 4, Ink );
        ui.text( TextFormat( "%d %%", static_cast<int>( std::lround( 100.0f * clampf( m.state() == SwingMeter::StateE::RISING ? m.marker() : m.power(), 0.0f, 1.0f ) ) ) ),
                 x0 + bw, y - S( 34 ), S( 18 ), Soft, AlignE::RIGHT, false );
    }
    if ( m_mini == MiniStepE::AIM && !m_demo && !g.m_touch.enabled() )
    {
        const std::string hint = g.m_in.m_gamepad ? L( "Stick zielen · A schlagen · RS gerade · Y Überblick · LT streicheln · Start Pause",
                                                       "Stick aim · A putt · RS straight · Y overview · LT pet · Start pause" )
                                                  : L( "Pfeile zielen (X fein) · Leertaste schlagen · F gerade · C Überblick · H streicheln · F12 Foto · P Pause",
                                                       "Arrows aim (X fine) · Space putt · F straight · C overview · H pet · F12 photo · P pause" );
        ui.text( hint, W * 0.5f, H - S( 28 ), S( 18 ), { 255, 252, 240, 230 }, AlignE::CENTER );
    }
}

}   // namespace evergreen
