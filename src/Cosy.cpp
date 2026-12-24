/**
 * @file Cosy.cpp
 * @brief The cosy modes' common part: the menu's request, starting and leaving a mode, the world drawn round the
 *        golfer, the companion and the critters told what goes on, the little pause menu, banners, the photo mode and
 *        the soak run's watchdog.
 * @author Rene Weller
 */
#include "PhotoTasks.h"
#include "Cosy.h"

#include "Achievements.h"
#include "Critters.h"
#include "Events.h"
#include "Friends.h"
#include "Game.h"
#include "Lang.h"
#include "MenuUtil.h"
#include "MinigolfScene.h"
#include "Platform.h"
#include "Weather.h"

#include <rlgl.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace evergreen
{

using namespace menu;

namespace
{

CosyModeE g_pendingMode = CosyModeE::NONE;   ///< asked for by the menu
int       g_pendingCourse = 0;
bool      g_return = false;                  ///< the next event came from the cosy page

}   // namespace

void cosyRequest( CosyModeE mode, int c )
{
    g_pendingMode = mode;
    g_pendingCourse = c;
}

void cosySetReturn( bool on )
{
    g_return = on;
}

bool cosyTakeReturn()
{
    const bool r = g_return;
    g_return = false;
    return r;
}

std::string minigolfRecordText( const SettingsS &s )
{
    const auto it = s.m_best.find( "mini:best" );
    if ( it == s.m_best.end() || it->second <= 0 ) return "";
    return TextFormat( L( "Bestwert %d Schläge", "Best %d strokes" ), it->second );
}

int Cosy::MiniCardS::total() const
{
    int t = 0;
    for ( int s : m_strokes ) t += s;
    return t;
}

Cosy::Cosy() = default;

Cosy::~Cosy() = default;

bool Cosy::startPending( Game &g )
{
    const CosyModeE mode = g_pendingMode;
    g_pendingMode = CosyModeE::NONE;
    if ( mode == CosyModeE::NONE ) return false;
    m_course = std::clamp( g_pendingCourse, 0, std::max( 0, courseCount() - 1 ) );
    m_demo = false;
    m_mode = mode;
    if ( mode == CosyModeE::MINIGOLF ) miniStart( g );
    else walkStart( g );
    return true;
}

bool Cosy::startFromEnv( Game &g )
{
    const char *e = std::getenv( "EVERGREEN_EVENT" );
    if ( !e ) return false;
    const std::string n = e;
    if ( n != "minigolf" && n != "walk" ) return false;
    m_course = std::clamp( g.m_launch.m_course >= 0 ? g.m_launch.m_course : g.m_settings.m_course, 0, std::max( 0, courseCount() - 1 ) );
    m_demo = g.m_launch.m_demo;
    m_mode = n == "minigolf" ? CosyModeE::MINIGOLF : CosyModeE::WALK;
    if ( m_mode == CosyModeE::MINIGOLF ) miniStart( g );
    else walkStart( g );
    return true;
}

void Cosy::frame( Game &g, float dt, bool render )
{
    m_clock += dt;
    m_stepTime += dt;
    m_bannerAge += dt;
    g.m_golfer.setSeasonDress( static_cast<int>( activeSeason() ) );   // knitted in the snow, as in a round
    if ( m_mode == CosyModeE::MINIGOLF ) miniFrame( g, dt, render );
    else if ( m_mode == CosyModeE::WALK ) walkFrame( g, dt, render );
}

void Cosy::leave( Game &g )
{
    const bool demo = m_demo;
    g.m_cosyShot = false;
    shutdown( g );
    m_mode = CosyModeE::NONE;
    if ( g.m_launch.m_soak ) return;   // the soak run ends on its own
    g.returnToMenu();
    if ( !demo ) g.m_menuUi.openStack( { PageE::MAIN, PageE::COSY } );
}

void Cosy::shutdown( Game &g )
{
    (void)g;
    if ( m_scene ) miniSceneFree( m_scene );
    m_scene = nullptr;
    fishFree();   // WalkFishing.cpp
    if ( m_planJob.valid() ) m_planJob.wait();
}

void Cosy::say( const std::string &text, const std::string &sub )
{
    m_banner = text;
    m_sub = sub;
    m_bannerAge = 0.0f;
}

void Cosy::drawWorld( Game &g, const Camera3D &cam, const CharacterS *golfer, const Matrix &golferAt, float shadowRadius, const std::function<void()> &extra )
{
    Renderer     &r = g.m_renderer;
    const Vector3 wind = g.m_play.wind().shown( g.m_play.windTime() );
    const float   ws = Vector3Length( wind );
    const Vector3 sway = { ws > 0.01f ? wind.x / ws : 0.0f, ws > 0.01f ? wind.z / ws : 0.0f, clampf( ws / 8.0f, 0.0f, 1.0f ) };
    const Vector3 focus = Vector3Lerp( cam.position, cam.target, 0.5f );
    const float   radius = shadowRadius > 0.0f ? shadowRadius : clampf( Vector3Distance( cam.position, cam.target ) * 0.8f + 30.0f, 40.0f, 140.0f );
    auto          content = [&]()
    {
        g.m_scenery.draw( r, cam );
        for ( auto &d : g.m_decor ) d->draw( r );
        if ( golfer ) g.m_golfer.draw( r, golferAt, *golfer );
        if ( extra ) extra();
    };
    r.shadowPass( { focus.x, g.m_terrain.heightAt( focus.x, focus.z ), focus.z }, radius, g.m_light, g.m_time, content );
    g.m_scenery.reflect( r, cam, g.m_light, g.m_time, sway );
    r.begin( cam, g.m_light, g.m_time, sway );
    content();
    g.m_show.draw3D( r, g.m_terrain );
    g.m_scenery.drawWater( r );
    if ( m_afterWater ) m_afterWater();   // the fishing's rings and drops
    g.m_show.lens( r, cam );
    r.end();
}

void Cosy::beginHud( Game &g )
{
    const SafeAreaS safe = safeArea();
    Ui::setInset( { safe.m_left, safe.m_top, safe.m_right, safe.m_bottom } );
    Ui::setTouch( g.m_touch.enabled() );
    Ui::setTextScale( hudTextScale( g.m_settings, g.m_touch.enabled(), 1.12f ) );
    rlDrawRenderBatchActive();
    rlPushMatrix();
    rlTranslatef( safe.m_left, safe.m_top, 0.0f );
    (void)g;
}

void Cosy::endHud( Game &g )
{
    if ( !m_toasted ) toastsDraw( g.m_ui );
    m_toasted = false;
    rlDrawRenderBatchActive();
    rlPopMatrix();
    g.m_touch.draw( g.m_ui );
    if ( g.m_settings.m_showFps ) DrawFPS( 10, 10 );
    EndDrawing();
    g.takeScreenshot();
}

void Cosy::drawBanner( Game &g )
{
    if ( m_banner.empty() || m_bannerAge > 2.6f ) return;
    const float W = Ui::viewW();
    const float a = clampf( std::min( m_bannerAge / 0.25f, ( 2.6f - m_bannerAge ) / 0.5f ), 0.0f, 1.0f );
    const float pop = 1.0f + 0.12f * std::max( 0.0f, 1.0f - m_bannerAge / 0.25f );
    g.m_ui.text( m_banner, W * 0.5f, S( 120 ), S( 64 ) * pop, Fade( Sun, a ), AlignE::CENTER );
    if ( !m_sub.empty() ) g.m_ui.text( m_sub, W * 0.5f, S( 196 ), S( 26 ), Fade( White, a ), AlignE::CENTER );
}

void Cosy::companion( Game &g, Vector3 ball, float aim, bool pet, float dt, const CharacterS &who )
{
    m_compBall = ball, m_compAim = aim;
    // The critters and the companion: the companion is told that a shot is set up at "ball" along "aim", so it keeps
    // at heel beside that spot (the walk: beside the golfer; minigolf: beside the lane, watching).
    DecorContextS ctx;
    m_ctxBall.m_pos = ball;
    ctx.m_terrain = &g.m_terrain;
    ctx.m_ball = &m_ctxBall;
    ctx.m_golfer = g.m_golferAt;
    ctx.m_camera = g.m_camera.camera().position;
    ctx.m_cameraTarget = g.m_camera.camera().target;
    ctx.m_time = g.m_time;
    ctx.m_settings = &g.m_settings;
    ctx.m_audio = &g.m_audio;
    ctx.m_graphics = g.m_launch.m_graphics >= 0 ? g.m_launch.m_graphics : g.m_settings.m_graphics;
    ctx.m_evening = g.moodFor( course( m_course ) ) == MoodE::EVENING;
    ctx.m_theme = g.m_scenery.look().m_theme;
    CompanionFrameS &f = ctx.m_companion;
    f.m_on = true;
    f.m_companion = companionOf( g.m_settings, who.m_id );   // the hot seat's: whose turn it is
    f.m_hearts = friendHearts( g.m_settings, f.m_companion );   // its tricks (Friends.h)
    f.m_phase = CompanionPhaseE::AIM;
    f.m_ball = ball;
    f.m_golfer = g.m_golferAt;
    f.m_pin = g.m_terrain.pin();
    f.m_aim = aim;
    f.m_putt = false;
    f.m_onGreen = false;
    f.m_wind = g.m_play.wind().shown( g.m_play.windTime() ) * g.m_play.windScale();
    f.m_rain = weatherHud().m_rain;
    f.m_pet = pet;
    if ( pet ) g.friendsPet( f.m_companion );
    f.m_computer = m_demo;
    if ( m_mode == CosyModeE::WALK ) fishCompanion( g, f );   // somebody fishes: it sits by
    for ( auto &d : g.m_decor ) d->update( dt, ctx );
}

bool Cosy::pauseMenu( Game &g, const char *const *lines, int count, int &chosen )
{
    (void)lines;
    const InputS &in = g.m_in;
    if ( in.pressed( ActionE::CLUB_UP ) ) m_pauseSel = ( m_pauseSel + count - 1 ) % count, g.m_audio.play( SoundE::MENU_MOVE );
    if ( in.pressed( ActionE::CLUB_DOWN ) ) m_pauseSel = ( m_pauseSel + 1 ) % count, g.m_audio.play( SoundE::MENU_MOVE );
    // The mouse (and a tap) on a line.
    const float W = Ui::viewW(), H = Ui::viewH();
    const Vector2 m = GetMousePosition();
    const SafeAreaS safe = safeArea();
    for ( int i = 0; i < count; ++i )
    {
        const Rectangle row = { W * 0.5f - S( 220 ) + safe.m_left, H * 0.5f - S( 70 ) + S( 56 ) * i + safe.m_top, S( 440 ), S( 48 ) };
        if ( CheckCollisionPointRec( m, row ) && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) )
        {
            chosen = i;
            g.m_audio.play( SoundE::MENU_SELECT );
            return true;
        }
    }
    if ( in.pressed( ActionE::SWING ) )
    {
        chosen = m_pauseSel;
        g.m_audio.play( SoundE::MENU_SELECT );
        return true;
    }
    if ( in.pressed( ActionE::PAUSE ) || in.pressed( ActionE::BACK ) )
    {
        chosen = 0;
        g.m_audio.play( SoundE::MENU_BACK );
        return true;
    }
    return false;
}

void Cosy::drawPause( Game &g, const char *const *lines, int count )
{
    const float W = Ui::viewW(), H = Ui::viewH();
    DrawRectangle( 0, 0, static_cast<int>( W ), static_cast<int>( H ), { 20, 26, 24, 90 } );
    g.m_ui.panel( { W * 0.5f - S( 250 ), H * 0.5f - S( 150 ), S( 500 ), S( 90 ) + S( 56 ) * count }, Paper );
    g.m_ui.text( L( "Pause", "Paused" ), W * 0.5f, H * 0.5f - S( 136 ), S( 40 ), Ink, AlignE::CENTER, false );
    for ( int i = 0; i < count; ++i )
    {
        const Rectangle row = { W * 0.5f - S( 220 ), H * 0.5f - S( 70 ) + S( 56 ) * i, S( 440 ), S( 48 ) };
        if ( i == m_pauseSel ) DrawRectangleRounded( row, 0.4f, 8, Pick );
        g.m_ui.text( lines[i], W * 0.5f, row.y + S( 10 ), S( 26 ), Ink, AlignE::CENTER, false );
    }
}

bool Cosy::photo( Game &g, float dt, const CharacterS &who )
{
    // The photo mode (F12 / Select): the free camera of the presentation; the mode stands still meanwhile.
    // The test hook (--show photo) opens it only once the figure stands in the picture: in the walk after the camera has
    // settled behind it, in the minigolf when a lane is aimed (the first frames show the camera of the title or the flyover).
    g.m_show.holdPhotoHook( m_clock < 1.5f || ( m_mode == CosyModeE::MINIGOLF && ( m_mini != MiniStepE::AIM || m_stepTime < 1.0f ) ) );
    if ( !g.m_show.photo() && !g.m_show.photoKey() ) return false;
    Camera3D c = g.m_camera.camera();
    if ( !g.m_show.photo() && std::getenv( "EVERGREEN_PHOTO_FRONT" ) )
    {
        // Screenshots of the pose: the photo camera opens in front of the golfer, a little to the side (as in a round).
        const Vector3 back = Vector3Normalize( { c.position.x - g.m_golferAt.x, 0.0f, c.position.z - g.m_golferAt.z } );
        const Vector3 d = { back.x * 0.6f - back.z * 0.8f, 0.0f, back.z * 0.6f + back.x * 0.8f };
        c.position = g.m_golferAt + d * 4.4f + Vector3{ 0.0f, 1.35f, 0.0f };
        c.target = g.m_golferAt + Vector3{ 0.0f, 0.75f, 0.0f };
    }
    if ( !g.m_show.photoUpdate( dt, c.position, c.target, g.m_terrain ) )
    {
        m_posed = false;
        return false;
    }
    CamInputS in;
    g.m_show.photoCamera( in );
    g.m_camera.update( CamModeE::FREE, in, g.m_terrain, dt );
    g.m_show.update( 0.0f, false, false, g.m_camera.camera() );
    const bool shutter = g.m_show.takeShutter();
    if ( shutter ) g.m_audio.play( SoundE::PHOTO_SHUTTER );
    g.m_show.setPhotoSubject( g.m_golferAt + Vector3{ 0.0f, 0.8f, 0.0f } );
    // The pose, as in a round (Game::frame()): the golfer turns to the camera and cheers, the companion sits by, the
    // animals look into the camera.
    const float   pose = g.m_show.photoPose();
    const Vector3 cp = g.m_camera.camera().position;
    if ( pose >= 0.0f )
    {
        SwingPoseS p = g.m_pose;
        const bool fish = p.m_fish.m_on;   // by the water it stays seated: a catch is held into the picture
        p.m_phase = 0.0f;
        if ( fish ) p.m_fish.m_joy = 1.0f, p.m_fish.m_tense = p.m_fish.m_wry = p.m_fish.m_wow = 0.0f;
        else p.m_carry = false, p.m_sit = 0.0f, p.m_putt = true;   // the walk: up from the bench, the putter in hand
        p.m_react = fish ? 0.0f : 1.0f;
        p.m_reaction = ReactionE::HOP;
        p.m_reactClock = std::fmod( pose, 3.2f );
        g.m_golfer.update( p, who, dt );
    }
    else if ( m_posed ) g.m_golfer.update( g.m_pose, who, 0.0f );
    m_posed = pose >= 0.0f;
    critterPhotoLook( true, cp, dt, pose >= 0.0f, g.m_golferAt, photoYaw( g, g.m_golferYaw ) );
    companion( g, m_compBall, m_compAim, false, 0.0f, who );
    critterPhotoLook( false, cp, 0.0f, false, g.m_golferAt, g.m_golferYaw );
    photoTasksFrame( g.m_terrain, g.m_camera.camera(), g.m_golferAt, pose >= 0.0f, shutter );
    return true;
}

float Cosy::photoYaw( const Game &g, float yaw ) const
{
    if ( g.m_show.photoPose() < 0.0f ) return yaw;
    const Vector3 cp = g.m_camera.camera().position;
    return std::atan2( cp.x - g.m_golferAt.x, cp.z - g.m_golferAt.z );   // posing: facing the camera
}

void Cosy::photoHud( Game &g )
{
    HudContextS h;
    h.m_ui = &g.m_ui;
    h.m_settings = &g.m_settings;
    h.m_show = &g.m_show;
    h.m_photo = true;
    h.m_gamepad = g.m_in.m_gamepad;
    drawHud( h );
}

void Cosy::soak( Game &g, int step, bool done )
{
    if ( !g.m_launch.m_soak ) return;
    if ( step != m_soakStep )
    {
        m_soakStep = step;
        m_soakSince = m_clock;
    }
    static bool reported = false;
    if ( done && !reported )
    {
        reported = true;
        std::printf( "SOAK OK: %.0f s simulated, cosy %s, %d players\n", m_clock, m_mode == CosyModeE::MINIGOLF ? "minigolf" : "walk", m_players );
        for ( int p = 0; p < m_players && m_mode == CosyModeE::MINIGOLF; ++p )
        {
            std::printf( "SOAK player %d: %d strokes over %d lanes (", p + 1, m_card[p].total(), MiniHoleCount );
            for ( int i = 0; i < MiniHoleCount; ++i ) std::printf( "%s%d", i ? " " : "", m_card[p].m_strokes[i] );
            std::printf( ")\n" );
        }
        std::fflush( stdout );
        g.m_quit = true;
        return;
    }
    const bool stuck = m_clock - m_soakSince > 60.0f;
    if ( !reported && ( stuck || ( g.m_launch.m_quitAfter > 0.0f && g.m_time + 1.0f / 60.0f >= g.m_launch.m_quitAfter ) ) )
    {
        reported = true;
        std::printf( "SOAK FAIL (%s): cosy step %d for %.1f s at %.0f s; lane %d, player %d, strokes %d, ball %.2f %.2f phase %d\n",
                     stuck ? "stuck" : "not finished", step, m_clock - m_soakSince, m_clock, m_lane + 1, m_player + 1, m_strokes, m_ball.m_pos.x,
                     m_ball.m_pos.y, static_cast<int>( m_ball.m_phase ) );
        std::fflush( stdout );
        g.m_exitCode = stuck ? 2 : 3;
        g.m_quit = true;
    }
}

}   // namespace evergreen
