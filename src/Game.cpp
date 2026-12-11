/**
 * @file Game.cpp
 * @brief The game's flow, the player's controls, the drawing of a frame.
 * @author Rene Weller
 */
#include "Game.h"
#include "Critters.h"

#include "Clubs.h"
#include "Lang.h"
#include "MeshBuilder.h"

#include <rlgl.h>

#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <cstdio>

namespace evergreen
{

namespace
{

constexpr float IntroTime = 5.0f;     ///< the flyover (s)
const Color     Gold = { 250, 206, 92, 255 };
const Color     Friendly = { 140, 214, 120, 255 };
const Color     Calm = { 236, 230, 220, 255 };

/** @return the club kind for the golfer's club head */
int headKind( int c )
{
    switch ( club( c ).m_kind )
    {
    case ClubKindE::WOOD: return 0;
    case ClubKindE::WEDGE: return 2;
    case ClubKindE::PUTTER: return 3;
    default: return 1;
    }
}

}   // namespace

Game::Game( SettingsS &settings, const LaunchS &launch )
    : m_settings( settings ), m_launch( launch ), m_pilot( 0.72f, launch.m_seed )
{
}

const CharacterS &Game::golfer() const
{
    return character( m_settings.m_character );
}

void Game::init()
{
    m_touch.init( m_launch.m_touch );
    m_input.setTouchMode( m_touch.enabled() );
    if ( m_launch.m_language >= 0 ) m_settings.m_language = m_launch.m_language;
    setLanguage( m_settings.m_language == 1 ? LangE::EN : LangE::DE );
    if ( m_launch.m_difficulty >= 0 )
    {
        m_settings.m_difficulty = std::clamp( m_launch.m_difficulty, 0, 2 );
        m_settings.m_assists = assistsFor( m_settings.m_difficulty );
    }
    if ( m_launch.m_character >= 0 ) m_settings.m_character = m_launch.m_character;
    m_settings.m_character = std::clamp( m_settings.m_character, 0, std::max( 0, characterCount() - 1 ) );
    setColorBlind( m_settings.m_colorBlind );
    m_renderer.init();
    m_renderer.setQuality( m_launch.m_graphics >= 0 ? m_launch.m_graphics : m_settings.m_graphics );
    m_ui.init();
    if ( !m_launch.m_mute && m_audio.init() ) m_audio.setVolume( m_settings.m_volume );
    m_golfer.load( assetsDir() );
    critterSetCloseup( m_launch.m_critterCloseup, m_launch.m_closeAngle );
    m_decor = makeDecorLayers();
    m_ballMesh = GenMeshSphere( BallRadius, 10, 14 );
    {
        MeshBuilder mb;
        for ( int k = 0; k < 16; ++k )
        {
            const float a0 = 2.0f * Pi * k / 16, a1 = 2.0f * Pi * ( k + 1 ) / 16;
            auto        v = [&]( float a, float r )
            {
                const Vector3 p = { std::cos( a ) * r, 0.0f, std::sin( a ) * r };
                mb.vertex( p, { 0, 1, 0 }, WHITE, { 0.5f + p.x * 0.5f, 0.5f + p.z * 0.5f } );
            };
            v( 0, 0 ), v( a1, 1 ), v( a0, 1 );
        }
        m_discMesh = mb.build();
    }
    m_demo = m_launch.m_demo;
    if ( m_demo || m_launch.m_play )
        startRound();
    else
    {
        // The title shows the first hole behind the menu.
        m_round = gameMode( m_settings.m_mode ).m_setup( m_settings.m_course );
        loadHole();
        m_screen = ScreenE::TITLE;
        m_audio.setMusic( MusicE::TITLE );
    }
}

void Game::shutdown()
{
    if ( m_launch.m_bench && !m_frameTimes.empty() )
    {
        std::sort( m_frameTimes.begin(), m_frameTimes.end() );
        std::printf( "frames %d, median %.2f ms, 95%% %.2f ms\n", static_cast<int>( m_frameTimes.size() ),
                     m_frameTimes[m_frameTimes.size() / 2] * 1000.0f, m_frameTimes[m_frameTimes.size() * 95 / 100] * 1000.0f );
    }
    for ( auto &d : m_decor ) d->unloadHole();
    m_decor.clear();
    m_scenery.unload();
    if ( m_minimap.id > 0 ) UnloadTexture( m_minimap );
    UnloadMesh( m_ballMesh );
    UnloadMesh( m_discMesh );
    m_golfer.unload();
    m_audio.shutdown();
    m_ui.shutdown();
    m_renderer.shutdown();
}

void Game::say( const std::string &text, const std::string &sub, Color c )
{
    m_banner = text;
    m_subBanner = sub;
    m_bannerColor = c;
    m_bannerAge = 0.0f;
}

void Game::startRound()
{
    int mode = m_settings.m_mode;
    if ( !m_launch.m_holes.empty() )   // --holes 3|9|9b|18
    {
        const std::string &hs = m_launch.m_holes;
        const int          found = gameModeIndex( hs == "3" ? "quick" : hs == "9" ? "front9" : hs == "9b" ? "back9" : "full18" );
        if ( found >= 0 ) mode = found;
    }
    m_round = gameMode( mode ).m_setup( m_launch.m_course >= 0 ? m_launch.m_course : m_settings.m_course );
    if ( m_launch.m_hole > 1 )
    {
        const int skip = std::min( m_launch.m_hole - 1, static_cast<int>( m_round.m_holes.size() ) - 1 );
        m_round.m_holes.erase( m_round.m_holes.begin(), m_round.m_holes.begin() + skip );
    }
    m_round.m_mulligans = m_settings.m_assists.m_mulligans;
    m_powerShots = 3;
    m_audio.setMusic( MusicE::NONE );
    m_screen = ScreenE::INTRO;
    loadHole();
}

void Game::loadHole()
{
    const CourseSpecS &c = course( m_round.m_course );
    if ( c.m_holes.empty() ) return;
    // EVERGREEN_MOOD=0..3 overrides the course's mood (to look at the light of every mood).
    const char *moodEnv = std::getenv( "EVERGREEN_MOOD" );
    const MoodE mood = moodEnv ? static_cast<MoodE>( std::clamp( std::atoi( moodEnv ), 0, 3 ) ) : c.m_mood;
    const int idx = m_round.m_holes.empty() ? 0 : m_round.m_holes[std::min( m_round.m_current, static_cast<int>( m_round.m_holes.size() ) - 1 )];
    if ( idx != m_loadedHole || m_round.m_course != m_loadedCourse )
    {
        for ( auto &d : m_decor ) d->unloadHole();
        m_terrain.build( c.m_holes[idx] );
        m_scenery.setMood( mood );
        m_scenery.build( m_terrain, m_launch.m_graphics >= 0 ? m_launch.m_graphics : m_settings.m_graphics );
        if ( m_minimap.id > 0 ) UnloadTexture( m_minimap );
        m_minimap = makeMinimap( m_terrain );
        for ( auto &d : m_decor ) d->loadHole( m_terrain );
        m_loadedHole = idx;
        m_loadedCourse = m_round.m_course;
    }
    m_light = lightFor( mood );
    m_play.start( m_terrain, m_launch.m_seed * 31u + static_cast<unsigned>( idx ) * 7u, difficultyFor( m_settings.m_difficulty ).m_wind );
    m_scenery.setWind( m_play.wind().mean() );
    const bool water = !m_terrain.hole().m_ponds.empty() || !m_terrain.hole().m_streams.empty();
    m_audio.setAmbience( 0.7f, clampf( Vector3Length( m_play.wind().mean() ) / 7.0f, 0.15f, 1.0f ), water ? 0.35f : 0.0f );
    if ( m_launch.m_start == "approach" )
    {
        const float len = m_terrain.centreLine().empty() ? 0.0f : m_terrain.centreLine().back().m_along;
        m_play.placeBall( m_terrain.centreAt( std::max( 0.0f, len - 115.0f ) ) );
    }
    else if ( m_launch.m_start == "green" )
    {
        const Vector3 pin = m_terrain.pin(), tee = m_terrain.tee();
        const Vector2 back = Vector2Normalize( { tee.x - pin.x, tee.z - pin.z } );
        for ( float d : { 7.0f, 5.0f, 3.5f } )
        {
            const Vector2 p = Vector2{ pin.x, pin.z } + back * d;
            if ( m_terrain.surfaceAt( p.x, p.y ) == SurfaceE::PUTTING_GREEN )
            {
                m_play.placeBall( p );
                break;
            }
        }
    }
    m_holeLoaded = true;
    DecorEventS e{ DecorEventE::HOLE_START, m_terrain.tee() };
    for ( auto &d : m_decor ) d->onEvent( e );
    m_screenTime = 0.0f;
    if ( m_launch.m_noIntro || m_screen == ScreenE::TITLE || ( !m_launch.m_start.empty() && m_launch.m_start != "tee" ) )
    {
        beginShot();
        m_camera.snap();
    }
    else
    {
        m_screen = ScreenE::INTRO;
        say( TextFormat( L( "Loch %d · %s", "Hole %d · %s" ), idx + 1, holeName( m_terrain.hole() ) ),
             TextFormat( "Par %d · %.0f m", m_terrain.hole().m_par, holeLength( m_terrain.hole() ) ), Calm );
    }
}

float Game::targetDistance() const
{
    return m_play.distanceToPin();
}

void Game::beginShot()
{
    const AssistsS  &as = m_settings.m_assists;
    const SurfaceE   lie = m_play.lie();
    const float      d = m_play.distanceToPin();
    const bool       tee = m_play.onTee();
    const Vector3    ball = m_play.ballPos(), pin = m_terrain.pin();
    const float      toPin = std::atan2( pin.x - ball.x, pin.z - ball.z );
    const CharacterS &g = golfer();
    m_outcome = OutcomeE::NONE;
    m_react = 0.0f;
    m_follow = 0.0f;
    m_pose.m_phase = 0.0f;
    m_pose.m_top = 1.0f;
    m_pose.m_react = 0.0f;
    m_trail.clear();
    m_look = false;
    m_spinBudget = 1.0f;
    m_landingCam = false;

    m_setup.m_type = as.m_autoShotType ? suggestType( d, lie ) : ( lie == SurfaceE::PUTTING_GREEN ? ShotTypeE::PUTT : ShotTypeE::NORMAL );
    m_setup.m_impact = { 0, 0 };
    m_setup.m_powerShot = false;
    m_setup.m_puttRange = puttRangeFor( d );
    const Vector3 wind = m_play.wind().shown( m_play.windTime() ) * m_play.windScale();
    const float   tail = wind.x * std::sin( toPin ) + wind.z * std::cos( toPin );
    if ( m_setup.m_type == ShotTypeE::PUTT )
        m_setup.m_club = putterIndex();
    else if ( m_setup.m_type == ShotTypeE::CHIP )
        m_setup.m_club = d > 24.0f ? putterIndex() - 4 : putterIndex() - 2;
    else if ( as.m_autoClub || !clubAllowed( m_setup.m_club, lie, tee ) || m_setup.m_club == putterIndex() )
        m_setup.m_club = suggestClub( d, lie, tee, g, tail );
    m_setup.m_aim = toPin;
    if ( as.m_autoAim && m_setup.m_type == ShotTypeE::NORMAL )
    {
        const float carry = nominalCarry( m_setup, g, lie );
        if ( carry < d * 0.95f )
        {
            const Vector2 p = m_terrain.centreAt( m_terrain.alongOf( { ball.x, ball.z } ) + carry );
            m_setup.m_aim = std::atan2( p.x - ball.x, p.y - ball.z );
        }
    }
    if ( m_demo )
    {
        m_plan = m_pilot.plan( m_play, g );
        m_setup = m_plan.m_setup;
    }
    clubChanged();
    if ( m_demo ) m_aiSwing = m_pilot.swing( m_plan, m_meter.window() );
    placeGolfer();
    m_screen = ScreenE::AIM;
    m_screenTime = 0.0f;
}

void Game::clubChanged()
{
    const CharacterS &g = golfer();
    const SurfaceE    lie = m_play.lie();
    if ( m_setup.m_club == putterIndex() ) m_setup.m_type = ShotTypeE::PUTT;
    else if ( m_setup.m_type == ShotTypeE::PUTT ) m_setup.m_type = ShotTypeE::NORMAL;
    if ( m_setup.m_type == ShotTypeE::PUTT ) m_setup.m_powerShot = false;
    const DifficultyS diff = difficultyFor( m_settings.m_difficulty );
    const float window = meterWindow( m_setup, g, lie, diff );
    const float d = m_play.distanceToPin();
    const float carry = nominalCarry( m_setup, g, lie );
    const float rec = m_settings.m_assists.m_powerMark && ( carry >= d || m_setup.m_type == ShotTypeE::PUTT )
                          ? recommendedPower( m_setup, g, lie, d )
                          : -1.0f;
    m_meter.arm( window, diff.m_meterTime, m_settings.m_assists.m_twoClick && !m_demo, rec );
    m_previewDirty = true;
}

void Game::placeGolfer()
{
    const Vector3 f = { std::sin( m_setup.m_aim ), 0.0f, std::cos( m_setup.m_aim ) };
    const Vector3 z = { -f.z, 0.0f, f.x };
    const ClubS  &c = club( m_setup.m_club );
    const bool    putt = m_setup.m_type == ShotTypeE::PUTT;
    const Vector3 b = m_golfer.addressBall( c.m_lie, putt, golfer() );
    const Vector3 ball = m_play.ballPos();
    Vector3       feet = ball - f * b.x - z * b.z;
    feet.y = m_terrain.heightAt( feet.x, feet.z );
    m_golferAt = feet;
    m_golferYaw = std::atan2( z.x, z.z );
    m_pose.m_clubLength = c.m_length;
    m_pose.m_clubLie = c.m_lie;
    m_pose.m_clubKind = headKind( m_setup.m_club );
    m_pose.m_putt = putt;
    m_pose.m_chip = m_setup.m_type == ShotTypeE::CHIP || ( m_launch.m_chip && !putt );
    const Vector3 l = feet + f * 0.2f, r = feet - f * 0.2f;
    m_pose.m_groundL = clampf( m_terrain.heightAt( l.x, l.z ) - feet.y, -0.15f, 0.15f );
    m_pose.m_groundR = clampf( m_terrain.heightAt( r.x, r.z ) - feet.y, -0.15f, 0.15f );
}

void Game::updatePreview()
{
    m_previewDirty = false;
    m_preview.clear();
    m_previewLand = 0;
    const AssistsS &as = m_settings.m_assists;
    const bool      putt = m_setup.m_type == ShotTypeE::PUTT;
    if ( !putt && as.m_preview == PreviewE::OFF ) return;
    if ( putt && !as.m_puttLine ) return;
    const CharacterS &g = golfer();
    const SurfaceE    lie = m_play.lie();
    const float       d = m_play.distanceToPin();
    SwingResultS      sw;
    const float       carry = nominalCarry( m_setup, g, lie );
    sw.m_power = ( putt || carry > d ) ? recommendedPower( m_setup, g, lie, d ) : 1.0f;
    if ( !putt && m_meter.state() == SwingMeter::StateE::FALLING ) sw.m_power = m_meter.power();
    const BallLaunchS l = computeLaunch( m_setup, sw, g, lie );
    BallS             b;
    launchBall( b, m_play.ballPos(), l.m_vel, l.m_spin );
    BallWorldS w = m_play.world();
    if ( !as.m_windAim ) w.m_windScale = 0.0f;
    w.m_flagstick = !putt;
    int k = 0;
    m_preview.push_back( b.m_pos );
    while ( ( b.m_phase == BallPhaseE::FLIGHT || b.m_phase == BallPhaseE::ROLL ) && b.m_time < 25.0f )
    {
        const bool landed = b.m_landed;
        stepBall( b, w, 1.0f / 120.0f, nullptr );
        if ( !landed && b.m_landed )
        {
            m_preview.push_back( b.m_landing );
            m_previewLand = m_preview.size() - 1;
        }
        else if ( ( ++k % 4 ) == 0 )
            m_preview.push_back( b.m_pos );
    }
    m_preview.push_back( b.m_pos );
    if ( m_previewLand == 0 ) m_previewLand = m_preview.size() - 1;
}

void Game::strike()
{
    const CharacterS  &g = golfer();
    const SurfaceE     lie = m_play.lie();
    const SwingResultS r = m_meter.result();
    const BallLaunchS  l = computeLaunch( m_setup, r, g, lie );
    if ( m_setup.m_powerShot ) m_powerShots = std::max( 0, m_powerShots - 1 );
    m_play.hit( l );
    const ClubS &c = club( m_setup.m_club );
    m_audio.play( SoundE::SWING, r.m_power );
    m_audio.play( c.m_kind == ClubKindE::PUTTER ? SoundE::HIT_PUTT : c.m_kind == ClubKindE::WOOD ? SoundE::HIT_WOOD : SoundE::HIT_IRON,
                  0.4f + 0.6f * r.m_power );
    if ( r.m_perfect && m_setup.m_type != ShotTypeE::PUTT )
    {
        m_audio.play( SoundE::PERFECT );
        say( L( "Perfekt!", "Perfect!" ), "", Gold );
    }
    else if ( r.m_missed )
        say( L( "Hoppla!", "Oops!" ), L( "Der dritte Klick kam nicht – nicht schlimm.", "No third click – no harm done." ), Calm );
    else if ( std::fabs( r.m_error ) > 1.0f && m_setup.m_type != ShotTypeE::PUTT )
        say( r.m_error > 0.0f ? "Hook" : "Slice", "", Calm );
    DecorEventS e{ DecorEventE::SHOT_STRUCK, m_play.ballPos(), r.m_power };
    for ( auto &d : m_decor ) d->onEvent( e );
    // Where it will come down (the landing camera waits there).
    BallS b = m_play.ball();
    BallWorldS w = m_play.world();
    while ( b.m_phase == BallPhaseE::FLIGHT && !b.m_landed && b.m_time < 20.0f ) stepBall( b, w, 1.0f / 120.0f, nullptr );
    m_landing = b.m_landed ? b.m_landing : b.m_pos;
    m_follow = 0.0f;
    m_pose.m_phase = 2.0f;
    m_trail.clear();
    m_screen = ScreenE::FLIGHT;
    m_screenTime = 0.0f;
}

void Game::shotEnded( OutcomeE o )
{
    m_outcome = o;
    m_resultTimer = 1.8f;
    const SurfaceE lie = m_play.lie();
    const float    d = m_play.distanceToPin();
    const int      par = m_terrain.hole().m_par;
    switch ( o )
    {
    case OutcomeE::HOLED:
    {
        const int s = m_play.strokes();
        say( scoreName( s, par ), s <= par ? L( "Wunderschön!", "Beautiful!" ) : L( "Eingelocht – gut gemacht.", "In the hole – well done." ),
             s < par ? Gold : s == par ? Friendly : Calm );
        if ( s <= par ) m_audio.play( SoundE::CHEER );
        m_react = 1.0f;
        m_pose.m_reaction = s < par ? ReactionE::HOP : s == par ? ReactionE::FIST : ReactionE::NOD;
        m_resultTimer = 2.6f;
        DecorEventS e{ DecorEventE::HOLED, m_terrain.pin(), 1.0f, s, par };
        for ( auto &dl : m_decor ) dl->onEvent( e );
        break;
    }
    case OutcomeE::WATER:
        say( L( "Platsch!", "Splash!" ), L( "Ein Strafschlag – der Ball liegt am Ufer bereit.", "One penalty stroke – your ball waits on the bank." ), Calm );
        m_audio.play( SoundE::AWW );
        m_react = -1.0f;
        m_pose.m_reaction = ReactionE::FOREHEAD;
        break;
    case OutcomeE::OB:
        say( L( "Im Aus", "Out of bounds" ), L( "Ein Strafschlag, noch einmal von dort.", "One penalty stroke, again from there." ), Calm );
        m_audio.play( SoundE::AWW );
        m_react = -1.0f;
        m_pose.m_reaction = ReactionE::FOREHEAD;
        break;
    case OutcomeE::PICKUP:
        say( L( "Aufgenommen", "Picked up" ), L( "Weiter geht's zum nächsten Loch.", "On to the next hole." ), Calm );
        m_react = -0.5f;
        m_pose.m_reaction = ReactionE::SHRUG;
        break;
    default:
        // The golfer's reaction to how it went: pleased on the green or the fairway, a shrug or a scratch of the head
        // elsewhere, a hand to the forehead for a putt that only just missed.
        if ( m_setup.m_type == ShotTypeE::PUTT )
            m_react = -0.8f, m_pose.m_reaction = d < 0.6f ? ReactionE::FOREHEAD : d > 3.0f ? ReactionE::SCRATCH : ReactionE::SHRUG;
        else if ( lie == SurfaceE::PUTTING_GREEN )
            m_react = 1.0f, m_pose.m_reaction = d < 2.0f ? ReactionE::HOP : ReactionE::FIST;
        else if ( lie == SurfaceE::FAIRWAY || lie == SurfaceE::FRINGE )
            m_react = 0.8f, m_pose.m_reaction = ReactionE::NOD;
        else if ( lie == SurfaceE::BUNKER || lie == SurfaceE::FOREST )
            m_react = -0.8f, m_pose.m_reaction = ReactionE::SCRATCH;
        else
            m_react = -0.6f, m_pose.m_reaction = ReactionE::SHRUG;
        if ( lie == SurfaceE::PUTTING_GREEN && m_setup.m_type != ShotTypeE::PUTT )
        {
            say( L( "Auf dem Grün!", "On the green!" ), TextFormat( L( "Noch %s m", "%s m to go" ), number( d, 1 ).c_str() ), Friendly );
        }
        else if ( m_setup.m_type == ShotTypeE::PUTT && d < 0.6f )
            say( L( "Fast!", "So close!" ), "", Calm );
        else if ( lie == SurfaceE::FAIRWAY && m_play.strokes() == 1 )
        {
            say( L( "Schön im Fairway", "Nicely on the fairway" ), "", Friendly );
        }
        else if ( lie == SurfaceE::BUNKER )
            say( L( "Im Sand", "In the sand" ), L( "Ein schöner Bunkerschlag wartet.", "A nice sand shot awaits." ), Calm );
        break;
    }
    if ( m_demo && m_launch.m_scorecard && m_play.finished() ) m_resultTimer = 0.5f;
    m_screen = ScreenE::RESULT;
    m_screenTime = 0.0f;
}

void Game::finishHole()
{
    const int strokes = m_play.strokes();
    m_round.m_strokes.push_back( strokes );
    const CourseSpecS &c = course( m_round.m_course );
    const std::string key = "hole:" + c.m_id + ":" + std::to_string( m_loadedHole + 1 );
    if ( !m_demo && m_launch.m_screenshot.empty() )
    {
        auto it = m_settings.m_best.find( key );
        if ( it == m_settings.m_best.end() || strokes < it->second ) m_settings.m_best[key] = strokes;
        m_settings.count( "holes" );
        m_settings.count( "strokes", static_cast<float>( strokes ) );
    }
    ++m_round.m_current;
    m_screen = ScreenE::HOLE_DONE;
    m_screenTime = 0.0f;
    if ( m_launch.m_scorecard )
    {
        m_screen = ScreenE::SCORECARD;
        m_audio.setMusic( MusicE::TITLE );
    }
}

void Game::frame( float realDt )
{
    const float dt = m_launch.background() ? 1.0f / 60.0f : realDt;
    m_time += dt;
    m_screenTime += dt;
    m_bannerAge += dt;
    if ( m_launch.m_bench ) m_frameTimes.push_back( realDt );
    m_in = m_input.read( dt );
    {   // The touch layer (Touch.h) adds the fingers to the input; the computer's demo needs no controls.
        TouchViewS tv;
        const bool menu = m_screen == ScreenE::TITLE || m_screen == ScreenE::OPTIONS || m_screen == ScreenE::SCORECARD || m_screen == ScreenE::PAUSE;
        tv.m_mode = m_demo ? TouchModeE::OFF : menu ? TouchModeE::MENU : m_screen == ScreenE::AIM ? TouchModeE::AIM
                    : m_screen == ScreenE::SWING ? TouchModeE::SWING : TouchModeE::TAP;
        tv.m_putt = m_setup.m_type == ShotTypeE::PUTT;
        tv.m_powerOn = m_setup.m_powerShot;
        tv.m_powerAvail = m_powerShots > 0;
        tv.m_impact = m_setup.m_impact;
        m_touch.update( m_in, dt, tv );
    }
    if ( m_in.m_fullscreen ) ToggleBorderlessWindowed();

    switch ( m_screen )
    {
    case ScreenE::TITLE: updateTitle(); break;
    case ScreenE::OPTIONS: updateOptions(); break;
    case ScreenE::INTRO:
        if ( m_screenTime > IntroTime || m_in.pressed( ActionE::SWING ) || m_in.pressed( ActionE::SKIP ) )
        {
            beginShot();
            m_camera.snap();
        }
        break;
    case ScreenE::AIM: updateAim( dt ); break;
    case ScreenE::SWING: updateSwing( dt ); break;
    case ScreenE::FLIGHT: updateFlight( dt ); break;
    case ScreenE::RESULT:
        m_resultTimer -= dt * ( m_in.down( ActionE::SKIP ) || m_in.pressed( ActionE::SWING ) ? 4.0f : 1.0f );
        m_play.update( dt, nullptr );
        m_follow += dt;
        m_pose.m_phase = m_outcome == OutcomeE::NONE ? m_pose.m_phase : std::min( 3.0f, 2.0f + m_follow / 0.9f );
        if ( m_resultTimer <= 0.0f )
        {
            if ( m_play.finished() )
                finishHole();
            else
                beginShot();
        }
        break;
    case ScreenE::HOLE_DONE:
        if ( m_screenTime > 1.2f || m_in.pressed( ActionE::SWING ) )
        {
            if ( m_round.over() )
            {
                m_screen = ScreenE::SCORECARD;
                m_screenTime = 0.0f;
                m_audio.setMusic( MusicE::TITLE );
                if ( !m_demo && m_launch.m_screenshot.empty() )
                {
                    const std::string key = "course:" + course( m_round.m_course ).m_id + ":" + std::to_string( m_round.m_holes.size() );
                    auto it = m_settings.m_best.find( key );
                    if ( it == m_settings.m_best.end() || m_round.total() < it->second ) m_settings.m_best[key] = m_round.total();
                }
            }
            else
                loadHole();
        }
        break;
    case ScreenE::SCORECARD:
        if ( ( m_demo && m_screenTime > 8.0f && !m_launch.m_scorecard ) )
            startRound();
        else if ( !m_demo && m_screenTime > 0.5f && ( m_in.pressed( ActionE::SWING ) || m_in.pressed( ActionE::BACK ) ) )
        {
            m_screen = ScreenE::TITLE;
            m_menu = 0;
            m_round = gameMode( m_settings.m_mode ).m_setup( m_settings.m_course );
            loadHole();
            m_screen = ScreenE::TITLE;
        }
        break;
    case ScreenE::PAUSE:
        if ( m_in.pressed( ActionE::CLUB_UP ) || m_in.pressed( ActionE::CLUB_DOWN ) ) m_menu = 1 - m_menu, m_audio.play( SoundE::MENU_MOVE );
        if ( m_in.pressed( ActionE::BACK ) || m_in.pressed( ActionE::PAUSE ) ) m_screen = m_paused;
        else if ( m_in.pressed( ActionE::SWING ) )
        {
            m_audio.play( SoundE::MENU_SELECT );
            if ( m_menu == 0 )
                m_screen = m_paused;
            else
            {
                m_round = gameMode( m_settings.m_mode ).m_setup( m_settings.m_course );
                m_screen = ScreenE::TITLE;
                loadHole();
                m_screen = ScreenE::TITLE;
                m_menu = 0;
                m_audio.setMusic( MusicE::TITLE );
            }
        }
        break;
    }

    // The golfer and the critters move on.
    if ( m_holeLoaded )
    {
        if ( ( m_screen == ScreenE::RESULT && m_screenTime > 0.7f ) || m_screen == ScreenE::HOLE_DONE || m_launch.m_react >= 0 )
            m_pose.m_react = approach( m_pose.m_react, m_launch.m_react >= 0 ? 1.0f : m_react, 5.0f, dt );
        else
            m_pose.m_react = approach( m_pose.m_react, 0.0f, 6.0f, dt );
        m_golfer.update( m_pose, golfer(), dt );
        DecorContextS ctx;
        ctx.m_terrain = &m_terrain;
        ctx.m_ball = &m_play.ball();
        ctx.m_golfer = m_golferAt;
        ctx.m_camera = m_camera.camera().position;
        ctx.m_cameraTarget = m_camera.camera().target;
        ctx.m_time = m_time;
        ctx.m_settings = &m_settings;
        ctx.m_audio = &m_audio;
        ctx.m_graphics = m_launch.m_graphics >= 0 ? m_launch.m_graphics : m_settings.m_graphics;
        ctx.m_evening = course( m_round.m_course ).m_mood == MoodE::EVENING;
        for ( auto &d : m_decor ) d->update( dt, ctx );
        updateCamera( dt );
    }
    if ( m_previewDirty && ( m_screen == ScreenE::AIM || m_screen == ScreenE::SWING ) ) updatePreview();
    draw();
    if ( m_launch.m_quitAfter > 0.0f && m_time >= m_launch.m_quitAfter ) m_quit = true;
}

void Game::updateTitle()
{
    const int items = 7;
    if ( m_in.pressed( ActionE::CLUB_UP ) ) m_menu = ( m_menu + items - 1 ) % items, m_audio.play( SoundE::MENU_MOVE );
    if ( m_in.pressed( ActionE::CLUB_DOWN ) ) m_menu = ( m_menu + 1 ) % items, m_audio.play( SoundE::MENU_MOVE );
    const int step = m_in.pressed( ActionE::AIM_LEFT ) ? -1 : m_in.pressed( ActionE::AIM_RIGHT ) ? 1 : 0;
    const bool ok = m_in.pressed( ActionE::SWING );
    if ( step != 0 || ok ) m_audio.play( SoundE::MENU_SELECT );
    switch ( m_menu )
    {
    case 0:
        if ( step != 0 ) m_settings.m_mode = ( m_settings.m_mode + gameModeCount() + step ) % std::max( 1, gameModeCount() );
        if ( ok ) startRound();
        break;
    case 1:   // the course: the title shows its first hole behind the menu
        if ( step != 0 || ok )
        {
            m_settings.m_course = ( m_settings.m_course + courseCount() + ( step != 0 ? step : 1 ) ) % std::max( 1, courseCount() );
            m_round = gameMode( m_settings.m_mode ).m_setup( m_settings.m_course );
            loadHole();
        }
        break;
    case 2:
        if ( step != 0 || ok )
            m_settings.m_character = ( m_settings.m_character + characterCount() + ( step != 0 ? step : 1 ) ) % std::max( 1, characterCount() );
        break;
    case 3:
        if ( step != 0 || ok )
        {
            m_settings.m_difficulty = ( m_settings.m_difficulty + 3 + ( step != 0 ? step : 1 ) ) % 3;
            m_settings.m_assists = assistsFor( m_settings.m_difficulty );
        }
        break;
    case 4:
        if ( ok ) m_screen = ScreenE::OPTIONS, m_menu = 0;
        break;
    case 5:
        if ( step != 0 || ok )
        {
            m_settings.m_language = 1 - m_settings.m_language;
            setLanguage( m_settings.m_language == 1 ? LangE::EN : LangE::DE );
        }
        break;
    case 6:
        if ( ok ) m_quit = true;
        break;
    default: break;
    }
    if ( m_in.pressed( ActionE::BACK ) && m_screenTime > 0.3f ) m_menu = 6;
}

void Game::updateOptions()
{
    const int items = 13;
    if ( m_in.pressed( ActionE::CLUB_UP ) ) m_menu = ( m_menu + items - 1 ) % items, m_audio.play( SoundE::MENU_MOVE );
    if ( m_in.pressed( ActionE::CLUB_DOWN ) ) m_menu = ( m_menu + 1 ) % items, m_audio.play( SoundE::MENU_MOVE );
    const int  step = m_in.pressed( ActionE::AIM_LEFT ) ? -1 : m_in.pressed( ActionE::AIM_RIGHT ) ? 1 : 0;
    const bool ok = m_in.pressed( ActionE::SWING );
    AssistsS  &a = m_settings.m_assists;
    if ( step != 0 || ok ) m_audio.play( SoundE::MENU_SELECT );
    const int  d = step != 0 ? step : 1;
    if ( step != 0 || ok ) switch ( m_menu )
        {
        case 0: a.m_autoClub = !a.m_autoClub; break;
        case 1: a.m_autoShotType = !a.m_autoShotType; break;
        case 2: a.m_preview = static_cast<PreviewE>( ( static_cast<int>( a.m_preview ) + 3 + d ) % 3 ); break;
        case 3: a.m_windAim = !a.m_windAim; break;
        case 4: a.m_puttLine = !a.m_puttLine; break;
        case 5: a.m_slopeGrid = !a.m_slopeGrid; break;
        case 6: a.m_powerMark = !a.m_powerMark; break;
        case 7: a.m_autoAim = !a.m_autoAim; break;
        case 8: a.m_twoClick = !a.m_twoClick; break;
        case 9: a.m_mulligans = ( a.m_mulligans + 10 + d ) % 10; break;
        case 10:
            m_settings.m_graphics = ( m_settings.m_graphics + 3 + d ) % 3;
            m_renderer.setQuality( m_settings.m_graphics );
            break;
        case 11:
            m_settings.m_volume = clampf( m_settings.m_volume + 0.1f * d, 0.0f, 1.0f );
            m_audio.setVolume( m_settings.m_volume );
            break;
        case 12:
            if ( ok ) m_screen = ScreenE::TITLE, m_menu = 4;
            break;
        default: break;
        }
    if ( m_in.pressed( ActionE::BACK ) ) m_screen = ScreenE::TITLE, m_menu = 4;
}

void Game::updateAim( float dt )
{
    m_play.update( dt, nullptr );   // the wind's clock
    if ( m_launch.m_posePhase >= 0.0f )
    {
        // Held in one phase of the swing, to look at it.
        if ( m_launch.m_putt && m_setup.m_club != putterIndex() )
        {
            m_setup.m_club = putterIndex();
            clubChanged();
        }
        m_pose.m_top = 1.0f;
        m_pose.m_phase = m_launch.m_posePhase;
        if ( m_launch.m_react >= 0 ) m_pose.m_reaction = static_cast<ReactionE>( m_launch.m_react );
        placeGolfer();
        return;
    }
    if ( m_demo )
    {
        if ( m_screenTime > 1.1f )
        {
            m_meter.click();
            m_audio.play( SoundE::METER );
            m_screen = ScreenE::SWING;
        }
        placeGolfer();
        return;
    }
    if ( m_in.pressed( ActionE::PAUSE ) )
    {
        m_paused = m_screen;
        m_screen = ScreenE::PAUSE;
        m_menu = 0;
        return;
    }
    const bool   putt = m_setup.m_type == ShotTypeE::PUTT;
    const float  rate = putt ? 0.22f : 0.45f;
    if ( std::fabs( m_in.m_aim ) > 0.0f )
    {
        m_setup.m_aim -= m_in.m_aim * rate * dt;
        m_previewDirty = true;
    }
    const SurfaceE lie = m_play.lie();
    const bool     tee = m_play.onTee();
    auto           stepClub = [&]( int dir )
    {
        int c = m_setup.m_club;
        for ( int k = 0; k < clubCount(); ++k )
        {
            c = std::clamp( c + dir, 0, putterIndex() );
            if ( clubAllowed( c, lie, tee ) ) break;
        }
        if ( clubAllowed( c, lie, tee ) && c != m_setup.m_club )
        {
            m_setup.m_club = c;
            clubChanged();
            m_audio.play( SoundE::MENU_MOVE );
        }
    };
    if ( m_in.pressed( ActionE::CLUB_UP ) ) stepClub( -1 );
    if ( m_in.pressed( ActionE::CLUB_DOWN ) ) stepClub( 1 );
    if ( m_in.pressed( ActionE::SHOT_TYPE ) && !putt )
    {
        static const ShotTypeE order[4] = { ShotTypeE::NORMAL, ShotTypeE::PUNCH, ShotTypeE::LOB, ShotTypeE::CHIP };
        int i = 0;
        while ( i < 4 && order[i] != m_setup.m_type ) ++i;
        m_setup.m_type = order[( i + 1 ) % 4];
        clubChanged();
        m_audio.play( SoundE::MENU_MOVE );
    }
    if ( m_in.pressed( ActionE::POWER_SHOT ) && !putt && ( m_powerShots > 0 || m_setup.m_powerShot ) )
    {
        m_setup.m_powerShot = !m_setup.m_powerShot;
        clubChanged();
    }
    if ( std::fabs( m_in.m_impact.x ) + std::fabs( m_in.m_impact.y ) > 0.0f && !putt )
    {
        Vector2 i = m_setup.m_impact + m_in.m_impact * ( 1.6f * dt );
        if ( Vector2Length( i ) > 1.0f ) i = Vector2Normalize( i );
        m_setup.m_impact = i;
        m_previewDirty = true;
    }
    if ( m_in.pressed( ActionE::LOOK ) ) m_look = !m_look;
    placeGolfer();
    if ( m_in.pressed( ActionE::SWING ) )
    {
        m_meter.click();
        m_audio.play( SoundE::METER );
        m_screen = ScreenE::SWING;
    }
}

void Game::updateSwing( float dt )
{
    m_play.update( dt, nullptr );
    m_meter.update( dt );
    if ( m_demo )
    {
        if ( m_meter.state() == SwingMeter::StateE::RISING && m_meter.marker() >= m_aiSwing.m_power - 1e-3f ) m_meter.click();
        else if ( m_meter.state() == SwingMeter::StateE::FALLING && m_meter.marker() <= m_aiSwing.m_error * m_meter.window() ) m_meter.click();
    }
    else if ( m_in.pressed( ActionE::SWING ) )
    {
        m_meter.click();
        m_audio.play( SoundE::METER );
        m_previewDirty = true;
    }
    // The golfer: the backswing follows the climbing marker, holds at the top, and the downswing comes in the last
    // moments before the marker reaches the impact line.
    const bool putt = m_setup.m_type == ShotTypeE::PUTT;
    if ( m_meter.state() == SwingMeter::StateE::RISING )
    {
        m_pose.m_top = 1.0f;
        m_pose.m_phase = m_meter.marker();
    }
    else if ( m_meter.state() == SwingMeter::StateE::FALLING )
    {
        m_pose.m_top = std::max( m_meter.power(), putt ? 0.15f : 0.3f );
        const float left = std::max( m_meter.marker(), 0.0f ) * difficultyFor( m_settings.m_difficulty ).m_meterTime / SwingMeter::FallSpeedUp;
        const float down = putt ? 0.55f : 0.50f;   // the golfer's downswing eases out of the top (Golfer.cpp)
        m_pose.m_phase = 1.0f + clampf( 1.0f - left / down, 0.0f, 1.0f );
    }
    if ( m_meter.state() == SwingMeter::StateE::DONE ) strike();
}

void Game::updateFlight( float dt )
{
    m_follow += dt;
    m_pose.m_phase = std::min( 3.0f, 2.0f + m_follow / ( m_setup.m_type == ShotTypeE::PUTT ? 0.7f : 0.9f ) );
    const float speed = m_in.down( ActionE::SKIP ) ? 4.0f : 1.0f;
    // A touch of spin while it flies (the arcade spin), until it lands.
    const BallS &b = m_play.ball();
    if ( !m_demo && b.m_phase == BallPhaseE::FLIGHT && !b.m_landed && m_spinBudget > 0.0f )
    {
        const float sx = m_in.m_impact.x != 0.0f ? m_in.m_impact.x : m_in.m_aim;
        const float sy = m_in.m_impact.y;
        if ( std::fabs( sx ) + std::fabs( sy ) > 0.0f )
        {
            m_play.nudgeSpin( -sy * 70.0f * dt, -sx * 70.0f * dt );
            m_spinBudget -= dt;
        }
    }
    std::vector<BallEventS> events;
    const OutcomeE o = m_play.update( dt * speed, &events );
    for ( const BallEventS &e : events )
    {
        switch ( e.m_kind )
        {
        case BallEventE::LAND:
        case BallEventE::BOUNCE:
        {
            m_audio.play( e.m_surface == SurfaceE::BUNKER ? SoundE::SAND : e.m_surface == SurfaceE::PATH ? SoundE::BOUNCE_HARD : SoundE::BOUNCE,
                          e.m_strength );
            if ( e.m_kind == BallEventE::LAND )
            {
                DecorEventS d{ DecorEventE::BALL_LANDED, e.m_pos, e.m_strength };
                for ( auto &l : m_decor ) l->onEvent( d );
            }
            break;
        }
        case BallEventE::TRUNK: m_audio.play( SoundE::TRUNK, e.m_strength ); break;
        case BallEventE::LEAVES: m_audio.play( SoundE::LEAVES, e.m_strength ); break;
        case BallEventE::FLAGSTICK: m_audio.play( SoundE::FLAGSTICK ); break;
        case BallEventE::LIP_OUT: m_audio.play( SoundE::LIP_OUT ); break;
        case BallEventE::HOLED: m_audio.play( SoundE::CUP ); break;
        case BallEventE::SPLASH:
        {
            m_audio.play( SoundE::SPLASH );
            DecorEventS d{ DecorEventE::SPLASH, e.m_pos, 1.0f };
            for ( auto &l : m_decor ) l->onEvent( d );
            break;
        }
        case BallEventE::REST:
        {
            DecorEventS d{ DecorEventE::BALL_REST, e.m_pos };
            for ( auto &l : m_decor ) l->onEvent( d );
            break;
        }
        default: break;
        }
    }
    m_trail.push_back( m_play.ballPos() );
    if ( m_trail.size() > 120 ) m_trail.erase( m_trail.begin() );
    if ( !m_landingCam && b.m_phase == BallPhaseE::FLIGHT && b.m_vel.y < 0.0f &&
         Vector3Distance( m_play.shotOrigin(), m_landing ) > 70.0f && Vector3Distance( b.m_pos, m_landing ) < 60.0f )
        m_landingCam = true;
    if ( o != OutcomeE::NONE ) shotEnded( o );
}

void Game::updateCamera( float dt )
{
    CamInputS in;
    in.m_ball = m_play.ballPos();
    in.m_ballVel = m_play.ball().m_vel;
    in.m_aimDir = { std::sin( m_setup.m_aim ), 0.0f, std::cos( m_setup.m_aim ) };
    in.m_focus = !m_preview.empty() ? m_preview[std::min( m_previewLand, m_preview.size() - 1 )] : m_terrain.pin();
    if ( m_setup.m_type == ShotTypeE::PUTT ) in.m_focus = m_terrain.pin();
    if ( m_look && !m_preview.empty() ) in.m_focus = m_preview.back();
    in.m_landing = m_landing;
    in.m_golfer = m_golferAt;
    in.m_golferYaw = m_golferYaw;
    in.m_closeAngle = m_launch.m_closeAngle;
    in.m_closeDist = m_launch.m_closeDist;
    in.m_closeHeight = m_launch.m_closeHeight;
    in.m_flyover = m_screenTime / IntroTime;
    in.m_time = m_time;
    CamModeE mode = CamModeE::AIM;
    const bool putt = m_setup.m_type == ShotTypeE::PUTT;
    switch ( m_screen )
    {
    case ScreenE::TITLE:
    case ScreenE::OPTIONS:
    case ScreenE::SCORECARD: mode = CamModeE::TITLE; break;
    case ScreenE::INTRO: mode = CamModeE::FLYOVER; break;
    case ScreenE::AIM:
    case ScreenE::SWING: mode = putt ? CamModeE::PUTT : CamModeE::AIM; break;
    case ScreenE::FLIGHT:
    case ScreenE::RESULT: mode = putt ? CamModeE::PUTT : m_landingCam ? CamModeE::LANDING : CamModeE::FLIGHT; break;
    case ScreenE::HOLE_DONE:
        mode = CamModeE::LANDING;
        in.m_landing = m_terrain.pin();
        break;
    case ScreenE::PAUSE: mode = putt ? CamModeE::PUTT : CamModeE::AIM; break;
    }
    if ( m_launch.m_closeup && m_screen != ScreenE::TITLE && m_screen != ScreenE::INTRO && m_screen != ScreenE::SCORECARD )
        mode = CamModeE::CLOSEUP;
    if ( !m_launch.m_critterCloseup.empty() && m_screen != ScreenE::TITLE && m_screen != ScreenE::INTRO && m_screen != ScreenE::SCORECARD )
        for ( auto &d : m_decor )
            if ( d->cameraShot( in.m_freePos, in.m_freeTarget ) ) mode = CamModeE::FREE;
    if ( mode == CamModeE::PUTT && ( m_screen == ScreenE::FLIGHT || m_screen == ScreenE::RESULT ) ) in.m_ball = m_play.shotOrigin();
    m_camera.update( mode, in, m_terrain, dt );
}

void Game::draw()
{
    BeginDrawing();
    ClearBackground( BLACK );
    if ( m_holeLoaded ) drawScene();

    HudContextS h;
    h.m_ui = &m_ui;
    h.m_settings = &m_settings;
    h.m_golfer = &golfer();
    h.m_hole = &m_terrain.hole();
    h.m_terrain = &m_terrain;
    h.m_setup = &m_setup;
    h.m_meter = &m_meter;
    h.m_round = &m_round;
    h.m_minimap = &m_minimap;
    h.m_holeNumber = m_loadedHole + 1;
    h.m_holeCount = static_cast<int>( m_round.m_holes.size() );
    h.m_strokes = m_play.strokes();
    h.m_distance = m_play.distanceToPin();
    h.m_carry = nominalCarry( m_setup, golfer(), m_play.lie() );
    h.m_lie = m_play.lie();
    h.m_wind = m_play.wind().shown( m_play.windTime() ) * m_play.windScale();
    h.m_aim = m_setup.m_aim;
    const Camera3D &cam = m_camera.camera();
    h.m_cameraYaw = std::atan2( cam.target.x - cam.position.x, cam.target.z - cam.position.z );
    h.m_ball = m_play.ballPos();
    h.m_pin = m_terrain.pin();
    h.m_powerShots = m_powerShots;
    h.m_aiming = m_screen == ScreenE::AIM;
    h.m_swinging = m_screen == ScreenE::SWING;
    h.m_flying = m_screen == ScreenE::FLIGHT || m_screen == ScreenE::RESULT;
    h.m_demo = m_demo;
    h.m_gamepad = m_in.m_gamepad;
    h.m_touch = m_touch.enabled();
    h.m_banner = m_banner;
    h.m_subBanner = m_subBanner;
    h.m_bannerAge = m_bannerAge;
    h.m_bannerColor = m_bannerColor;
    const bool play = m_screen != ScreenE::TITLE && m_screen != ScreenE::OPTIONS && m_screen != ScreenE::SCORECARD;
    if ( play && !m_launch.m_closeup ) drawHud( h );
    if ( m_screen == ScreenE::TITLE ) drawMenu();
    if ( m_screen == ScreenE::OPTIONS ) drawOptions();
    if ( m_screen == ScreenE::SCORECARD ) drawScorecard( m_ui, m_round, L( "Scorekarte", "Scorecard" ) );
    if ( m_screen == ScreenE::PAUSE )
    {
        const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() ), s = Ui::scale();
        m_ui.panel( { W * 0.5f - 200 * s, H * 0.35f, 400 * s, 170 * s }, { 252, 247, 236, 235 } );
        m_ui.text( L( "Pause", "Paused" ), W * 0.5f, H * 0.35f + 14 * s, 36 * s, { 52, 46, 40, 255 }, AlignE::CENTER, false );
        const char *items[2] = { L( "Weiterspielen", "Resume" ), L( "Zum Titel", "Back to the title" ) };
        for ( int i = 0; i < 2; ++i )
            m_ui.text( items[i], W * 0.5f, H * 0.35f + ( 70 + i * 40 ) * s, 26 * s, i == m_menu ? Color{ 96, 168, 84, 255 } : Color{ 120, 108, 96, 255 },
                       AlignE::CENTER, false );
    }
    if ( m_demo && play && !m_launch.m_closeup )
        m_ui.text( "Demo", static_cast<float>( GetScreenWidth() ) - 20 * Ui::scale(), static_cast<float>( GetScreenHeight() ) - 40 * Ui::scale(),
                   22 * Ui::scale(), { 255, 255, 255, 160 }, AlignE::RIGHT );
    m_touch.draw( m_ui );
    if ( m_settings.m_showFps ) DrawFPS( 10, 10 );
    EndDrawing();
    takeScreenshot();
}

void Game::drawScene()
{
    const Camera3D &cam = m_camera.camera();
    const Vector3   wind = m_play.wind().shown( m_play.windTime() );
    const float     ws = Vector3Length( wind );
    const Vector3   sway = { ws > 0.01f ? wind.x / ws : 0.0f, ws > 0.01f ? wind.z / ws : 0.0f, clampf( ws / 8.0f, 0.0f, 1.0f ) };
    const bool      showGolfer = m_screen == ScreenE::AIM || m_screen == ScreenE::SWING || m_screen == ScreenE::FLIGHT ||
                            m_screen == ScreenE::RESULT || m_screen == ScreenE::HOLE_DONE || m_screen == ScreenE::PAUSE;
    const Vector3   f = { std::sin( m_golferYaw ), 0.0f, std::cos( m_golferYaw ) };
    Matrix          gm = MatrixIdentity();
    {
        // Model x towards the target: x = z cross y for the facing z.
        const Vector3 x = { f.z, 0.0f, -f.x };
        gm.m0 = x.x, gm.m1 = x.y, gm.m2 = x.z;
        gm.m4 = 0, gm.m5 = 1, gm.m6 = 0;
        gm.m8 = f.x, gm.m9 = f.y, gm.m10 = f.z;
        gm.m12 = m_golferAt.x, gm.m13 = m_golferAt.y, gm.m14 = m_golferAt.z;
    }
    // The shadow map round what the camera looks at.
    const Vector3 focus = Vector3Lerp( cam.position, cam.target, 0.5f );
    const float   radius = clampf( Vector3Distance( cam.position, cam.target ) * 0.8f + 30.0f, 40.0f, 140.0f );
    m_renderer.shadowPass( { focus.x, m_terrain.heightAt( focus.x, focus.z ), focus.z }, radius, m_light, m_time,
                           [&]()
                           {
                               m_scenery.draw( m_renderer, cam );
                               if ( showGolfer ) m_golfer.draw( m_renderer, gm, golfer() );
                               for ( auto &d : m_decor ) d->draw( m_renderer );
                           } );
    m_renderer.begin( cam, m_light, m_time, sway );
    m_scenery.draw( m_renderer, cam );
    for ( auto &d : m_decor ) d->draw( m_renderer );
    if ( showGolfer ) m_golfer.draw( m_renderer, gm, golfer() );
    // The ball, drawn larger with distance so it can be followed, and its soft shadow.
    if ( m_play.ball().m_phase != BallPhaseE::HOLED && m_screen != ScreenE::TITLE && m_screen != ScreenE::SCORECARD )
    {
        const Vector3 b = m_play.ballPos();
        const float   s = clampf( Vector3Distance( cam.position, b ) / 9.0f, 1.0f, 7.0f );
        m_renderer.draw( m_ballMesh, LitModeE::PLAIN, MatrixMultiply( MatrixScale( s, s, s ), MatrixTranslate( b.x, b.y + ( s - 1.0f ) * BallRadius, b.z ) ),
                         { 252, 252, 250, 255 } );
        const float g = m_terrain.heightAt( b.x, b.z );
        const float hgt = b.y - g;
        const float r = BallRadius * s * ( 1.2f + hgt * 0.04f );
        m_renderer.draw( m_discMesh, LitModeE::DECAL, MatrixMultiply( MatrixScale( r, 1, r ), MatrixTranslate( b.x, g + 0.012f, b.z ) ),
                         { 0, 0, 0, static_cast<unsigned char>( 150 * clampf( 1.0f - hgt / 40.0f, 0.1f, 1.0f ) ) } );
    }
    if ( m_screen == ScreenE::AIM || m_screen == ScreenE::SWING ) drawPreview();
    if ( ( m_screen == ScreenE::AIM || m_screen == ScreenE::SWING ) && m_setup.m_type == ShotTypeE::PUTT && m_settings.m_assists.m_slopeGrid )
        drawSlopeGrid();
    // A short, fading trail behind the ball (not near the camera, where it would be a band across the screen).
    if ( m_trail.size() > 1 && m_screen == ScreenE::FLIGHT && m_setup.m_type != ShotTypeE::PUTT )
    {
        std::vector<Vector3> tr;
        for ( size_t i = m_trail.size() > 45 ? m_trail.size() - 45 : 0; i < m_trail.size(); ++i )
            if ( Vector3Distance( m_trail[i], cam.position ) > 12.0f ) tr.push_back( m_trail[i] );
        m_renderer.drawRibbon( tr.data(), static_cast<int>( tr.size() ), 0.05f, { 255, 255, 255, 170 }, 0.004f, 0.0f );
    }
    m_scenery.drawWater( m_renderer );
    m_renderer.end();
}

void Game::drawPreview()
{
    if ( m_preview.size() < 2 ) return;
    const Camera3D &cam = m_camera.camera();
    const bool      putt = m_setup.m_type == ShotTypeE::PUTT;
    const PreviewE  mode = m_settings.m_assists.m_preview;
    auto            dot = [&]( Vector3 p, float r, Color c )
    {
        const float s = clampf( Vector3Distance( cam.position, p ) / 25.0f, 0.4f, 6.0f );
        m_renderer.drawSoftDot( p, r * s * 1.8f, c );
    };
    if ( putt )
    {
        // The putt line: the first stretch of the roll, a soft ribbon on the grass.
        std::vector<Vector3> line;
        float                walked = 0.0f;
        for ( size_t i = 0; i < m_preview.size() && walked < 2.5f; ++i )
        {
            if ( i > 0 ) walked += Vector3Distance( m_preview[i - 1], m_preview[i] );
            line.push_back( m_preview[i] + Vector3{ 0, 0.02f, 0 } );
        }
        m_renderer.drawRibbon( line.data(), static_cast<int>( line.size() ), 0.05f, { 255, 255, 255, 200 } );
        return;
    }
    if ( mode == PreviewE::FULL )
    {
        // The flight as a row of soft beads, the roll after landing as a warm ribbon.
        std::vector<Vector3> beads;
        float                walked = 0.0f;
        for ( size_t i = 1; i < m_previewLand && i < m_preview.size(); ++i )
        {
            walked += Vector3Distance( m_preview[i - 1], m_preview[i] );
            if ( walked > 4.0f )
            {
                walked = 0.0f;
                beads.push_back( m_preview[i] );
            }
        }
        // Each bead about the same size on the screen.
        for ( const Vector3 &b : beads )
            m_renderer.drawSoftDot( b, 0.05f + Vector3Distance( cam.position, b ) * 0.0045f, { 255, 252, 240, 200 } );
        std::vector<Vector3> roll;
        for ( size_t i = m_previewLand; i < m_preview.size(); ++i ) roll.push_back( m_preview[i] + Vector3{ 0, 0.05f, 0 } );
        m_renderer.drawRibbon( roll.data(), static_cast<int>( roll.size() ), 0.08f, { 255, 226, 150, 220 }, 0.004f );
        dot( m_preview.back() + Vector3{ 0, 0.05f, 0 }, 0.08f, { 255, 220, 130, 255 } );
    }
    if ( mode != PreviewE::OFF )
    {
        const Vector3 l = m_preview[std::min( m_previewLand, m_preview.size() - 1 )];
        const float   r = 2.0f + Vector3Distance( m_play.ballPos(), l ) * 0.02f;
        const float   w = clampf( 0.25f + Vector3Distance( cam.position, l ) * 0.004f, 0.25f, 1.6f );
        auto          height = [&]( float x, float z ) { return m_terrain.heightAt( x, z ); };
        m_renderer.drawGroundRing( l, r, w * 2.2f, { 255, 236, 190, 70 }, height );
        m_renderer.drawGroundRing( l, r, w, { 255, 244, 214, 235 }, height );
        dot( l + Vector3{ 0, 0.05f, 0 }, 0.08f, { 255, 240, 200, 255 } );
    }
}

void Game::drawSlopeGrid()
{
    // A grid over the green, its lines lying on the ground, dots wandering downhill: the faster, the steeper.
    const Vector3 a = m_play.ballPos(), b = m_terrain.pin();
    const Vector3 mid = Vector3Lerp( a, b, 0.5f );
    const float   reach = std::min( 14.0f, Vector3Distance( a, b ) * 0.5f + 5.0f );
    const float   step = 1.0f;
    const float   x0 = std::floor( mid.x - reach ), z0 = std::floor( mid.z - reach );
    auto          onGreen = [&]( float x, float z ) { return m_terrain.surfaceAt( x, z ) == SurfaceE::PUTTING_GREEN; };
    auto          at = [&]( float x, float z ) { return Vector3{ x, m_terrain.heightAt( x, z ) + 0.015f, z }; };
    // The lines as soft ribbons along the rows and columns (each run over the green in one piece).
    for ( int axis = 0; axis < 2; ++axis )
        for ( float u = 0.0f; u <= 2.0f * reach; u += step )
        {
            std::vector<Vector3> run;
            for ( float v = 0.0f; v <= 2.0f * reach + 0.01f; v += 0.5f )
            {
                const float x = axis == 0 ? x0 + v : x0 + u, z = axis == 0 ? z0 + u : z0 + v;
                if ( onGreen( x, z ) ) run.push_back( at( x, z ) );
                else if ( !run.empty() )
                {
                    m_renderer.drawRibbon( run.data(), static_cast<int>( run.size() ), 0.03f, { 255, 255, 255, 60 } );
                    run.clear();
                }
            }
            m_renderer.drawRibbon( run.data(), static_cast<int>( run.size() ), 0.03f, { 255, 255, 255, 60 } );
        }
    // Dots wandering downhill: the faster, the steeper.
    std::vector<Vector3> dots;
    std::vector<Color>   cols;
    for ( float z = z0; z <= mid.z + reach; z += step )
        for ( float x = x0; x <= mid.x + reach; x += step )
        {
            if ( !onGreen( x, z ) ) continue;
            const Vector3 n = m_terrain.normalAt( x, z );
            const Vector2 down = { n.x, n.z };
            const float   slope = Vector2Length( down ) / n.y;
            if ( slope < 0.002f ) continue;
            const Vector2 d = Vector2Normalize( down );
            const float   t = std::fmod( m_time * ( 0.25f + slope * 18.0f ) + std::fmod( x * 0.37f + z * 0.71f, 1.0f ), 1.0f );
            const Vector2 p = Vector2{ x, z } + d * ( t * step * 0.9f );
            const unsigned char al = static_cast<unsigned char>( 230.0f * std::sin( t * Pi ) );
            dots.push_back( { p.x, m_terrain.heightAt( p.x, p.y ) + 0.03f, p.y } );
            cols.push_back( slope > 0.025f ? Color{ 255, 190, 140, al } : slope > 0.012f ? Color{ 255, 240, 190, al } : Color{ 235, 250, 255, al } );
        }
    m_renderer.drawSoftDots( dots.data(), cols.data(), static_cast<int>( dots.size() ), 0.045f );
}

void Game::drawMenu()
{
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() ), s = Ui::scale();
    const Color ink = { 52, 46, 40, 255 }, soft = { 120, 108, 96, 255 }, leaf = { 96, 168, 84, 255 };
    m_ui.text( "Evergreen Open", W * 0.5f, H * 0.10f, 84 * s, { 255, 252, 240, 255 }, AlignE::CENTER );
    m_ui.text( L( "Ein gemütliches Golfspiel", "A cosy golf game" ), W * 0.5f, H * 0.10f + 90 * s, 26 * s, { 255, 250, 235, 230 }, AlignE::CENTER );
    const float pw = 520 * s, ph = 380 * s, x = W * 0.5f - pw * 0.5f, y = H * 0.40f;
    m_ui.panel( { x, y, pw, ph }, { 252, 247, 236, 232 } );
    const CharacterS &g = golfer();
    const char *diff[3] = { L( "leicht", "easy" ), L( "mittel", "medium" ), L( "schwer", "hard" ) };
    const GameModeS &mode = gameMode( m_settings.m_mode );
    const CourseSpecS &crs = course( m_settings.m_course );
    int                par = 0;
    for ( const HoleSpecS &hh : crs.m_holes ) par += hh.m_par;
    const std::string items[7] = {
        std::string( L( "Spielen: ", "Play: " ) ) + L( mode.m_nameDe.c_str(), mode.m_nameEn.c_str() ),
        std::string( L( "Platz: ", "Course: " ) ) + courseName( crs ) +
            TextFormat( L( " (%d Loch, Par %d)", " (%d holes, par %d)" ), static_cast<int>( crs.m_holes.size() ), par ),
        std::string( L( "Golfer: ", "Golfer: " ) ) + g.m_name,
        std::string( L( "Schwierigkeit: ", "Difficulty: " ) ) + diff[std::clamp( m_settings.m_difficulty, 0, 2 )],
        L( "Hilfen und Optionen", "Assists and options" ),
        std::string( L( "Sprache: ", "Language: " ) ) + L( "Deutsch", "English" ),
        L( "Beenden", "Quit" ) };
    for ( int i = 0; i < 7; ++i )
    {
        const bool sel = i == m_menu;
        if ( sel ) DrawRectangleRounded( { x + 16 * s, y + ( 18 + i * 50 ) * s, pw - 32 * s, 44 * s }, 0.4f, 8, { 214, 236, 200, 255 } );
        m_ui.text( items[i], W * 0.5f, y + ( 24 + i * 50 ) * s, 28 * s, sel ? ink : soft, AlignE::CENTER, false );
    }
    if ( m_menu == 2 )
        m_ui.text( L( g.m_blurbDe.c_str(), g.m_blurbEn.c_str() ), W * 0.5f, y + ph + 14 * s, 22 * s, { 255, 252, 240, 240 }, AlignE::CENTER );
    m_ui.text( L( "Pfeile wählen · Leertaste bestätigt", "Arrows choose · Space confirms" ), W * 0.5f, H - 40 * s, 18 * s,
               { 255, 255, 255, 200 }, AlignE::CENTER );
    (void)leaf;
}

void Game::drawOptions()
{
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() ), s = Ui::scale();
    const Color ink = { 52, 46, 40, 255 }, soft = { 120, 108, 96, 255 };
    const AssistsS &a = m_settings.m_assists;
    auto onOff = [&]( bool v ) { return std::string( v ? L( "an", "on" ) : L( "aus", "off" ) ); };
    const char *preview[3] = { L( "aus", "off" ), L( "nur Landekreis", "landing circle" ), L( "voll", "full" ) };
    const char *gfx[3] = { L( "niedrig", "low" ), L( "mittel", "medium" ), L( "hoch", "high" ) };
    const std::string items[13] = {
        std::string( L( "Automatische Schlägerwahl: ", "Auto club: " ) ) + onOff( a.m_autoClub ),
        std::string( L( "Automatische Schlagart: ", "Auto shot type: " ) ) + onOff( a.m_autoShotType ),
        std::string( L( "Flugbahn-Vorschau: ", "Trajectory preview: " ) ) + preview[static_cast<int>( a.m_preview )],
        std::string( L( "Windausgleich beim Zielen: ", "Wind in the preview: " ) ) + onOff( a.m_windAim ),
        std::string( L( "Putt-Vorschaulinie: ", "Putt line: " ) ) + onOff( a.m_puttLine ),
        std::string( L( "Gefällegitter: ", "Slope grid: " ) ) + onOff( a.m_slopeGrid ),
        std::string( L( "Kraftempfehlung: ", "Power mark: " ) ) + onOff( a.m_powerMark ),
        std::string( L( "Automatisch zielen: ", "Auto aim: " ) ) + onOff( a.m_autoAim ),
        std::string( L( "Zwei-Klick-Schwung: ", "Two-click swing: " ) ) + onOff( a.m_twoClick ),
        std::string( L( "Mulligans je Runde: ", "Mulligans per round: " ) ) + std::to_string( a.m_mulligans ) + L( " (bald)", " (soon)" ),
        std::string( L( "Grafik: ", "Graphics: " ) ) + gfx[std::clamp( m_settings.m_graphics, 0, 2 )],
        std::string( L( "Lautstärke: ", "Volume: " ) ) + std::to_string( static_cast<int>( std::round( m_settings.m_volume * 100.0f ) ) ) + " %",
        L( "Zurück", "Back" ) };
    const float pw = 640 * s, ph = ( 40 + 13 * 40 ) * s, x = W * 0.5f - pw * 0.5f, y = H * 0.5f - ph * 0.5f;
    m_ui.panel( { x, y, pw, ph }, { 252, 247, 236, 238 } );
    for ( int i = 0; i < 13; ++i )
    {
        const bool sel = i == m_menu;
        if ( sel ) DrawRectangleRounded( { x + 16 * s, y + ( 18 + i * 40 ) * s, pw - 32 * s, 36 * s }, 0.4f, 8, { 214, 236, 200, 255 } );
        m_ui.text( items[i], W * 0.5f, y + ( 22 + i * 40 ) * s, 24 * s, sel ? ink : soft, AlignE::CENTER, false );
    }
}

void Game::takeScreenshot()
{
    if ( m_launch.m_screenshot.empty() || m_launch.m_shotAt < 0.0f ) return;
    const float every = m_launch.m_shotEvery;
    auto        save = [&]( const std::string &name )
    {
        const int      w = GetRenderWidth(), h = GetRenderHeight();
        unsigned char *pixels = rlReadScreenPixels( w, h );
        Image          shot = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        ExportImage( shot, name.c_str() );
        UnloadImage( shot );
    };
    if ( every > 0.0f )
    {
        if ( m_time >= m_launch.m_shotAt + every * static_cast<float>( m_shotCount ) )
        {
            std::string  name = m_launch.m_screenshot;
            const size_t dot = name.rfind( '.' );
            char         num[16];
            std::snprintf( num, sizeof( num ), "_%03d", m_shotCount );
            name.insert( dot == std::string::npos ? name.size() : dot, num );
            save( name );
            ++m_shotCount;
        }
        return;
    }
    if ( !m_shotTaken && m_time >= m_launch.m_shotAt )
    {
        save( m_launch.m_screenshot );
        m_shotTaken = true;
    }
}

}   // namespace evergreen
