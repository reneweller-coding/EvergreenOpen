/**
 * @file Walk.cpp
 * @brief The walk ("Spaziergang"): a course without counting. The golfer walks where the player steers (keys, the
 *        stick, or a drag on the touch screen), the camera follows behind at walking height, the companion trots
 *        along at heel; trees and water stop the feet. Benches and picnic blankets to sit on; a ball dropped and
 *        played anywhere (the game's own shot screens, then back to walking); the next hole with Tab; the photo mode;
 *        the animals noticed as ever (the album). --demo walks down the fairway by itself, sits on the first bench and
 *        plays a ball (screenshots).
 * @author Rene Weller
 */
#include "Cosy.h"

#include "BallLook.h"
#include "Clubs.h"
#include "Events.h"
#include "FeastHud.h"
#include "Feasts.h"
#include "Game.h"
#include "GameHud.h"
#include "Lang.h"
#include "MenuUtil.h"
#include "Platform.h"
#include "WalkFishing.h"

#include <cmath>
#include <cstdlib>
#include <string>

namespace evergreen
{

using namespace menu;

namespace
{

constexpr float WalkSpeed = 1.35f;   ///< m/s
constexpr float RunSpeed = 2.9f;     ///< m/s, X / the left shoulder held
constexpr float SitReach = 1.9f;     ///< a bench this near can be sat on (m)
constexpr float PlayReach = 2.6f;    ///< a ball this near is played (m)

/** @return the angle a moved towards b by at most step (radians) */
float turnTowards( float a, float b, float step )
{
    const float d = std::remainder( b - a, 2.0f * Pi );
    return a + clampf( d, -step, step );
}

/** @return the nearest seat (a bench or a picnic blanket) within reach: its spot */
const DecorSpotS *seatNear( const Terrain &t, Vector3 at, float reach )
{
    const DecorSpotS *best = nullptr;
    float             bestD = reach;
    for ( const DecorSpotS &s : t.hole().m_decor )
    {
        if ( s.m_kind != "bench" && s.m_kind != "picnic" ) continue;
        const float d = Vector2Distance( s.m_pos, { at.x, at.z } );
        if ( d < bestD ) bestD = d, best = &s;
    }
    return best;
}

}   // namespace

bool Cosy::walkFree( const Game &g, Vector3 p ) const
{
    return walkGround( g.m_terrain, p );
}

bool walkGround( const Terrain &t, Vector3 p )
{
    const Vector2  lo = t.gridMin(), hi = t.gridMax();
    if ( p.x < lo.x + 4.0f || p.z < lo.y + 4.0f || p.x > hi.x - 4.0f || p.z > hi.y - 4.0f ) return false;
    // Water: the feet stay on the bank (a band's or a pond's level over the ground).
    if ( t.surfaceAt( p.x, p.z ) == SurfaceE::WATER || t.waterLevelAt( p.x, p.z ) > t.heightAt( p.x, p.z ) - 0.03f ) return false;
    static thread_local std::vector<int> near;
    near.clear();
    t.treesNear( p.x, p.z, 2.0f, near );
    for ( int i : near )
    {
        const TreeS &tr = t.trees()[i];
        if ( Vector2Distance( { tr.m_pos.x, tr.m_pos.z }, { p.x, p.z } ) < tr.m_trunk + 0.32f ) return false;
    }
    // A feast's snowmen, presents and posts: one walks round them.
    return t.obstacles().empty() || obstacleDistance( t.obstacles(), p.x, p.z ) > 0.3f;
}

void Cosy::walkBasket( const Game &g ) const
{
    BasketS &b = feastBasket();
    b.m_foot = b.m_open = true;
    b.m_real = !m_demo && g.m_launch.m_screenshot.empty();
}

void Cosy::walkStart( Game &g )
{
    const CourseSpecS &c = course( m_course );
    RoundS             r;
    r.m_course = m_course;
    for ( int i = 0; i < static_cast<int>( c.m_holes.size() ); ++i ) r.m_holes.push_back( i );
    r.m_players = 1;
    r.m_character[0] = std::clamp( g.m_settings.m_playerChar[0], 0, std::max( 0, characterCount() - 1 ) );
    r.m_practice = true;
    r.begin( 0 );
    g.m_round = r;
    g.m_player = 0;
    g.m_demo = m_demo;
    m_players = 1;
    m_clock = 0.0f;
    m_walkShots = 0;
    m_soakStep = -1;
    g.m_menuUi.close();
    g.m_audio.setMusic( MusicE::ROUND_SOFT );
    walkLoadHole( g, std::clamp( g.m_launch.m_hole > 1 ? g.m_launch.m_hole - 1 : 0, 0, std::max( 0, static_cast<int>( c.m_holes.size() ) - 1 ) ) );
    say( L( "Spaziergang", "A walk" ), TextFormat( L( "%s – ganz ohne Zählen", "%s – nothing counted" ), courseName( c ) ) );
}

void Cosy::walkLoadHole( Game &g, int hole )
{
    m_hole = hole;
    g.m_round.m_current = hole;
    g.m_screen = ScreenE::TITLE;   // no flyover, no announcement: loadHole() sets up a shot quietly
    g.loadHole();
    g.m_scenery.setLawnSnow( false );   // cleared as in a round: a ball may be played here
    g.m_play.setStrokeLimit( 999 );
    g.m_plays[0] = g.m_play;
    const Terrain &t = g.m_terrain;
    const Vector3  tee = t.tee();
    const std::vector<CentreS> &line = t.centreLine();
    const Vector2  ahead = line.size() > 3 ? line[3].m_pos : Vector2{ tee.x, tee.z + 10.0f };
    m_yaw = std::atan2( ahead.x - tee.x, ahead.y - tee.z );
    // Beside the tee markers, a step back.
    const Vector3 f = { std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
    m_at = tee - f * 1.5f + Vector3{ f.z, 0.0f, -f.x } * 1.2f;
    m_at.y = t.heightAt( m_at.x, m_at.z );
    m_camYaw = m_yaw;
    m_camTurn = 0.0f;
    m_speed = 0.0f;
    m_sit = 0.0f;
    m_walkStep = WalkStepE::WALK;
    m_ballOut = false;
    m_stepTime = 0.0f;
    g.m_golferAt = m_at;
    g.m_camera.snap();
    fishLoadHole( g );   // the hole's places by the water (WalkFishing.cpp)
    g.m_screen = ScreenE::RESULT;   // the touch layer: taps
}

void Cosy::walkMove( Game &g, float dt )
{
    const InputS &in = g.m_in;
    // The wish: forward and sideways, seen from the camera.
    float fwd = 0.0f, side = 0.0f, turn = 0.0f;
    bool  run = in.down( ActionE::SKIP ) || IsKeyDown( KEY_LEFT_SHIFT );
    if ( m_demo )
    {
        // The demo first goes to the nearest bench (and sits there a while), then walks down the fairway (a little to
        // the side of the line).
        const Terrain &t = g.m_terrain;
        const float    a = t.alongOf( { m_at.x, m_at.z } );
        const Vector2  c = t.centreAt( a + 6.0f ), n = t.centreAt( a + 7.0f );
        const Vector2  sideV = Vector2Normalize( { n.y - c.y, -( n.x - c.x ) } );
        Vector2        goal = c + sideV * ( 6.0f + 3.0f * std::sin( m_clock * 0.15f ) );
        const DecorSpotS *bench = m_clock < 18.0f ? seatNear( t, m_at, 30.0f ) : nullptr;
        if ( bench ) goal = bench->m_pos;
        if ( fishDemoWants() ) goal = { m_fish->m_here.m_from.x, m_fish->m_here.m_from.z };
        const float    want = std::atan2( goal.x - m_at.x, goal.y - m_at.z );
        const float    rel = std::remainder( want - m_camYaw, 2.0f * Pi );
        fwd = std::cos( rel ), side = -std::sin( rel );
        turn = clampf( rel, -1.0f, 1.0f ) * 0.8f;
    }
    else
    {
        fwd = ( in.down( ActionE::CLUB_UP ) || IsKeyDown( KEY_W ) ? 1.0f : 0.0f ) - ( in.down( ActionE::CLUB_DOWN ) || IsKeyDown( KEY_S ) ? 1.0f : 0.0f );
        side = ( IsKeyDown( KEY_D ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_A ) ? 1.0f : 0.0f ) + ( in.m_gamepad ? 0.0f : in.m_aim );
        turn = ( IsKeyDown( KEY_E ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_Q ) ? 1.0f : 0.0f );
        if ( IsMouseButtonDown( MOUSE_BUTTON_RIGHT ) ) turn += GetMouseDelta().x * 0.25f;
        for ( int pad = 0; pad < 4; ++pad )
            if ( IsGamepadAvailable( pad ) )
            {
                const float lx = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_X ), ly = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_Y );
                const float rx = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_X );
                if ( std::fabs( lx ) > 0.18f ) side += lx;
                if ( std::fabs( ly ) > 0.18f ) fwd -= ly;
                if ( std::fabs( rx ) > 0.18f ) turn += rx;
                break;
            }
        // Touch: a drag moves the golfer that way (seen from the camera), a short tap is the action (walkFrame).
        if ( g.m_touch.enabled() )
        {
            if ( IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) m_touchFrom = GetMousePosition(), m_touchDrag = true, m_touchTime = 0.0f;
            if ( m_touchDrag && IsMouseButtonDown( MOUSE_BUTTON_LEFT ) )
            {
                m_touchTime += dt;
                const Vector2 d = ( GetMousePosition() - m_touchFrom ) / std::max( 40.0f, 60.0f * Ui::scale() );
                if ( Vector2Length( d ) > 0.25f ) side += clampf( d.x, -1.0f, 1.0f ), fwd += clampf( -d.y, -1.0f, 1.0f );
                run = run || Vector2Length( d ) > 2.2f;
            }
            if ( !IsMouseButtonDown( MOUSE_BUTTON_LEFT ) ) m_touchDrag = false;
        }
    }
    m_camTurn = clampf( turn, -2.0f, 2.0f );
    const float   amount = clampf( std::sqrt( fwd * fwd + side * side ), 0.0f, 1.0f );
    const Vector3 F = { std::sin( m_camYaw ), 0.0f, std::cos( m_camYaw ) }, R = { -std::cos( m_camYaw ), 0.0f, std::sin( m_camYaw ) };
    Vector3       dir = F * fwd + R * side;
    if ( Vector3Length( dir ) > 0.01f ) dir = Vector3Normalize( dir );
    m_speed = approach( m_speed, amount * ( run ? RunSpeed : WalkSpeed ), 5.0f, dt );
    if ( amount > 0.05f ) m_yaw = turnTowards( m_yaw, std::atan2( dir.x, dir.z ), 5.5f * dt );
    const Vector3 face = { std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
    const Vector3 step = ( amount > 0.05f ? dir : face ) * ( m_speed * dt );
    // Trees and water stop the feet; along them the golfer slides.
    Vector3 next = m_at + step;
    if ( !walkFree( g, next ) )
    {
        const Vector3 sx = m_at + Vector3{ step.x, 0.0f, 0.0f }, sz = m_at + Vector3{ 0.0f, 0.0f, step.z };
        next = walkFree( g, sx ) ? sx : walkFree( g, sz ) ? sz : m_at;
        if ( next.x == m_at.x && next.z == m_at.z ) m_speed *= 0.5f;
    }
    m_at = next;
    m_at.y = g.m_terrain.heightAt( m_at.x, m_at.z );
    // One step every 0.36 m (the toy figure's short legs), a stride of both feet per turn of the phase.
    m_stride += m_speed * dt / 0.72f * 2.0f * Pi;
    // The camera turns with the player's wish, and slowly comes round behind a golfer walking on.
    m_camYaw += m_camTurn * 1.6f * dt;
    if ( m_speed > 0.4f && fwd > 0.2f && std::fabs( turn ) < 0.05f ) m_camYaw = turnTowards( m_camYaw, m_yaw, 0.9f * dt );
}

void Cosy::walkFrame( Game &g, float dt, bool render )
{
    InputS &in = g.m_in;
    // The soak run (--demo --soak): over once the demo has sat on a bench, played a ball and walked on; the watchdog
    // fails a step (or a shot's screen) held for a minute.
    if ( m_demo && g.m_launch.m_soak )
    {
        soak( g, static_cast<int>( m_walkStep ) * 100 + ( m_walkStep == WalkStepE::SHOT ? static_cast<int>( g.m_screen ) : fishSoakStep() ),
              ( m_walkShots >= 1 || fishSoakDone() ) && m_walkStep == WalkStepE::WALK && m_stepTime > 4.0f );
        if ( g.m_quit ) return;
    }
    if ( m_walkStep == WalkStepE::SHOT )
    {
        // A ball played: the game's own screens, then back to walking.
        switch ( g.m_screen )
        {
        case ScreenE::AIM: g.updateAim( dt ); break;
        case ScreenE::SWING: g.updateSwing( dt ); break;
        case ScreenE::FLIGHT: g.updateFlight( dt ); break;
        case ScreenE::RESULT:
            g.m_resultTimer -= dt * ( in.down( ActionE::SKIP ) || in.pressed( ActionE::SWING ) ? 4.0f : 1.0f );
            g.m_play.update( dt, nullptr );
            g.m_follow += dt;
            g.m_pose.m_phase = std::min( 3.0f, 2.0f + g.m_follow / 0.9f );
            if ( g.m_resultTimer <= 0.0f )
            {
                // Back on foot where the golfer stood, facing along the shot.
                m_walkStep = WalkStepE::WALK;
                ++m_walkShots;
                g.m_cosyShot = false;
                m_at = g.m_golferAt;
                m_yaw = g.m_setup.m_aim;
                m_camYaw = m_yaw;
                m_speed = 0.0f;
                m_ballOut = g.m_play.ball().m_phase != BallPhaseE::HOLED;
                if ( g.m_play.finished() || !m_ballOut )
                {
                    g.m_play.start( g.m_terrain, g.holeSeed(), difficultyFor( g.m_settings.m_difficulty ).m_wind );
                    g.m_play.setStrokeLimit( 999 );
                    m_ballOut = false;
                }
                g.m_react = 0.0f;
                g.m_screen = ScreenE::RESULT;
                m_stepTime = 0.0f;
            }
            break;
        case ScreenE::PAUSE:
        {
            const MenuOutS o = g.m_menuUi.update( g.menuEnv() );
            if ( o.m_event == MenuEventE::QUIT_TO_MENU || o.m_event == MenuEventE::QUIT_GAME )
            {
                const bool quit = o.m_event == MenuEventE::QUIT_GAME;
                leave( g );
                if ( quit ) g.m_quit = true;
                return;
            }
            if ( o.m_event == MenuEventE::RESTART_HOLE ) g.m_menuUi.close(), g.m_screen = g.m_paused;
            else g.handleMenu( o );
            break;
        }
        default: break;
        }
        if ( m_walkStep == WalkStepE::SHOT )
        {
            // Game::frame()'s own tail for a round's screens.
            if ( g.m_screen == ScreenE::RESULT && g.m_screenTime > 0.4f ) g.m_pose.m_react = approach( g.m_pose.m_react, g.m_react, 5.0f, dt );
            else g.m_pose.m_react = approach( g.m_pose.m_react, 0.0f, 6.0f, dt );
            g.m_golfer.update( g.m_pose, g.golfer(), dt );
            DecorContextS ctx;
            ctx.m_terrain = &g.m_terrain;
            ctx.m_ball = &g.m_play.ball();
            ctx.m_golfer = g.m_golferAt;
            ctx.m_camera = g.m_camera.camera().position;
            ctx.m_cameraTarget = g.m_camera.camera().target;
            ctx.m_time = g.m_time;
            ctx.m_settings = &g.m_settings;
            ctx.m_audio = &g.m_audio;
            ctx.m_graphics = g.m_launch.m_graphics >= 0 ? g.m_launch.m_graphics : g.m_settings.m_graphics;
            ctx.m_evening = g.moodFor( course( m_course ) ) == MoodE::EVENING;
            ctx.m_theme = course( m_course ).m_look.m_theme;
            g.companionFrame( ctx );
            walkBasket( g );
            for ( auto &d : g.m_decor ) d->update( dt, ctx );
            g.updateCamera( dt );
            g.m_show.update( dt, g.m_screen == ScreenE::AIM || g.m_screen == ScreenE::SWING, g.m_screen == ScreenE::RESULT, g.m_camera.camera() );
            if ( g.m_previewDirty && ( g.m_screen == ScreenE::AIM || g.m_screen == ScreenE::SWING ) ) g.updatePreview();
            if ( render ) g.draw();
            return;
        }
    }

    // The photo mode: the walk stands still.
    if ( m_walkStep != WalkStepE::PAUSE && !m_demo && photo( g, dt, g.golfer() ) )
    {
        if ( render ) walkDraw( g );
        g.m_show.afterFrame();
        return;
    }
    g.m_screen = ScreenE::RESULT;   // the touch layer's taps
    bool pet = false;
    const Terrain &t = g.m_terrain;
    const DecorSpotS *seat = seatNear( t, m_at, SitReach );
    const bool ballNear = m_ballOut && Vector2Distance( { g.m_play.ballPos().x, g.m_play.ballPos().z }, { m_at.x, m_at.z } ) < PlayReach;
    const bool water = m_walkStep == WalkStepE::WALK && !seat && !ballNear && fishNear( g );
    bool action = in.pressed( ActionE::SWING );
    if ( g.m_touch.enabled() && IsMouseButtonReleased( MOUSE_BUTTON_LEFT ) && m_touchTime < 0.25f ) action = true;   // a short tap
    if ( m_demo )
    {
        // The demo: sits down at the first bench it passes, then plays a ball after a while.
        action = false;
        if ( m_walkStep == WalkStepE::WALK && seat && m_stepTime > 3.0f && m_clock < 40.0f && m_sit == 0.0f ) action = true;
        if ( m_walkStep == WalkStepE::SIT && m_stepTime > 5.0f ) action = true;
        if ( m_walkStep == WalkStepE::WALK && m_clock > 26.0f && m_stepTime > 6.0f && !seat && !water ) action = true;
        if ( fishDemoWants() && m_walkStep == WalkStepE::WALK ) action = water && m_stepTime > 1.5f;
    }
    switch ( m_walkStep )
    {
    case WalkStepE::WALK:
    {
        if ( !m_demo && in.pressed( ActionE::PAUSE ) )
        {
            m_walkPaused = m_walkStep;
            m_walkStep = WalkStepE::PAUSE;
            m_pauseSel = 0;
            break;
        }
        if ( !m_demo && in.pressed( ActionE::SHOT_TYPE ) )
        {
            walkLoadHole( g, ( m_hole + 1 ) % std::max( 1, static_cast<int>( course( m_course ).m_holes.size() ) ) );
            say( TextFormat( L( "Loch %d", "Hole %d" ), m_hole + 1 ), holeName( course( m_course ).m_holes[m_hole] ) );
            break;
        }
        pet = in.pressed( ActionE::PET );
        walkMove( g, dt );
        if ( action && seat )
        {
            // Sit down: on the bench, facing out; on the blanket, cross-legged by its basket.
            const float   a = seat->m_angle * DegToRad;
            const Vector3 f = { std::sin( a ), 0.0f, std::cos( a ) }, side = { std::cos( a ), 0.0f, -std::sin( a ) };
            const bool    bench = seat->m_kind == "bench";
            const Vector3 base = { seat->m_pos.x, t.heightAt( seat->m_pos.x, seat->m_pos.y ), seat->m_pos.y };
            m_seat = bench ? base + f * 0.24f - side * 0.25f : base - side * 0.35f - f * 0.1f;
            m_seat.y = t.heightAt( m_seat.x, m_seat.z );
            m_seatYaw = a;
            m_sit = bench ? 0.455f + base.y - m_seat.y : 0.06f;
            m_walkStep = WalkStepE::SIT;
            m_stepTime = 0.0f;
            m_speed = 0.0f;
            m_camYaw = m_seatYaw + Pi + 0.6f;   // the camera comes round to the front, a little to the side
            say( bench ? L( "Eine kleine Pause", "A little rest" ) : L( "Picknick!", "A picnic!" ), L( "Schau dich in Ruhe um.", "Take your time and look around." ) );
        }
        else if ( action && water ) fishSit( g );
        else if ( action )
        {
            // Play the ball lying near, or drop one in front of the feet.
            if ( !ballNear )
            {
                const Vector3 f = { std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
                Vector3       p = m_at + f * 0.6f;
                if ( !walkFree( g, p ) ) p = m_at;
                g.m_play.placeBall( { p.x, p.z } );
                m_ballOut = true;
            }
            g.m_plays[0] = g.m_play;
            m_walkStep = WalkStepE::SHOT;
            g.m_cosyShot = true;
            g.beginShot();
            g.m_camera.snap();
            return;
        }
        break;
    }
    case WalkStepE::SIT:
    {
        pet = in.pressed( ActionE::PET );
        const bool move = !m_demo && ( in.down( ActionE::CLUB_UP ) || in.down( ActionE::CLUB_DOWN ) || IsKeyDown( KEY_W ) || IsKeyDown( KEY_S ) );
        if ( ( action || move ) && m_stepTime > 0.5f )
        {
            // Up again, a step in front of the seat.
            const Vector3 f = { std::sin( m_seatYaw ), 0.0f, std::cos( m_seatYaw ) };
            m_at = m_seat + f * 0.5f;
            if ( !walkFree( g, m_at ) ) m_at = m_seat;
            m_at.y = t.heightAt( m_at.x, m_at.z );
            m_yaw = m_seatYaw;
            m_camYaw = m_yaw;
            m_sit = 0.0f;
            m_walkStep = WalkStepE::WALK;
            m_stepTime = 0.0f;
        }
        else
        {
            m_at = m_seat;
            m_yaw = m_seatYaw;
            m_camYaw += ( ( IsKeyDown( KEY_E ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_Q ) ? 1.0f : 0.0f ) + ( m_demo ? 0.25f : 0.0f ) ) * 0.8f * dt;
        }
        break;
    }
    case WalkStepE::FISH:
        pet = in.pressed( ActionE::PET );
        if ( !m_demo && in.pressed( ActionE::PAUSE ) )
        {
            m_walkPaused = m_walkStep;
            m_walkStep = WalkStepE::PAUSE;
            m_pauseSel = 0;
            break;
        }
        fishFrame( g, dt, in.pressed( ActionE::SWING ) );
        break;
    case WalkStepE::PAUSE:
    {
        static const char *const de[4] = { "Weiter", "Fotomodus", "Nächstes Loch", "Zurück zum Menü" };
        static const char *const en[4] = { "Continue", "Photo mode", "Next hole", "Back to the menu" };
        const char *lines[4] = { L( de[0], en[0] ), L( de[1], en[1] ), L( de[2], en[2] ), L( de[3], en[3] ) };
        int chosen = -1;
        if ( pauseMenu( g, lines, 4, chosen ) )
        {
            m_walkStep = m_walkPaused;
            if ( chosen == 1 ) g.m_show.askPhoto();   // touch has no F12
            if ( chosen == 2 ) walkLoadHole( g, ( m_hole + 1 ) % std::max( 1, static_cast<int>( course( m_course ).m_holes.size() ) ) );
            if ( chosen == 3 )
            {
                leave( g );
                return;
            }
        }
        break;
    }
    default: break;
    }

    // The golfer walking (or sitting), the companion at heel, the critters, the camera behind at walking height.
    g.m_golferAt = m_at;
    g.m_golferYaw = m_yaw;
    SwingPoseS pose;
    const ClubS &pc = club( putterIndex() );
    pose.m_carry = true;
    const WalkStepE shown = m_walkStep == WalkStepE::PAUSE ? m_walkPaused : m_walkStep;   // the pause menu lies over what was going on
    pose.m_walk = m_walkStep == WalkStepE::WALK ? clampf( m_speed / WalkSpeed, 0.0f, 1.25f ) : 0.0f;
    pose.m_stride = m_stride;
    pose.m_sit = shown == WalkStepE::SIT ? m_sit : 0.0f;
    pose.m_clubLength = pc.m_length;
    pose.m_clubLie = pc.m_lie;
    pose.m_clubKind = 3;
    const bool  fishing = shown == WalkStepE::FISH;
    const float fishDt = m_walkStep == WalkStepE::FISH ? dt : 0.0f;
    if ( fishing ) fishPose( g, pose, fishDt );
    g.m_pose = pose;
    g.m_golfer.update( pose, g.golfer(), dt );
    if ( fishing ) fishMotion( g, walkMatrix( g, m_yaw ), fishDt );
    const Vector3 F = { std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
    walkBasket( g );
    companion( g, m_at + F * 0.4f, m_yaw, pet, dt, g.golfer() );
    {
        const Vector3 C = { std::sin( m_camYaw ), 0.0f, std::cos( m_camYaw ) };
        const bool    sitting = shown == WalkStepE::SIT;
        CamInputS     ci;
        ci.m_freePos = m_at - C * ( sitting ? 3.2f : 4.2f ) + Vector3{ 0.0f, sitting ? 1.3f : 1.75f, 0.0f };
        ci.m_freeTarget = m_at + C * 2.5f + Vector3{ 0.0f, sitting ? 0.6f : 0.9f, 0.0f };
        // Not into a tree's crown: the camera keeps to free ground too (else it comes closer).
        for ( int k = 0; k < 6 && !walkFree( g, ci.m_freePos ); ++k ) ci.m_freePos = Vector3Lerp( ci.m_freePos, m_at + Vector3{ 0.0f, 1.9f, 0.0f }, 0.3f );
        ci.m_freeFov = 50.0f;
        ci.m_freeRate = 4.0f;
        if ( fishing ) fishCamera( g, ci );
        static const char *closeCam = std::getenv( "EVERGREEN_WALK_CAM" );   // test runs: "side" looks at the gait from 2.4 m
        if ( closeCam && std::string( closeCam ) == "side" )
        {
            const Vector3 S = { std::cos( m_yaw ), 0.0f, -std::sin( m_yaw ) };
            ci.m_freePos = m_at + S * 2.4f + Vector3{ 0.0f, 0.75f, 0.0f };
            ci.m_freeTarget = m_at + Vector3{ 0.0f, 0.55f, 0.0f };
            ci.m_freeFov = 40.0f;
            ci.m_freeRate = 0.0f;
        }
        g.m_camera.update( CamModeE::FREE, ci, g.m_terrain, dt );
    }
    g.m_show.update( dt, false, false, g.m_camera.camera() );
    if ( render ) walkDraw( g );
}

void Cosy::walkDraw( Game &g )
{
    BeginDrawing();
    ClearBackground( BLACK );
    const Camera3D cam = g.m_camera.camera();
    const float    yaw = fishSits() ? m_yaw : photoYaw( g, m_yaw );   // posing for a photo: facing the camera
    const Matrix   gm = walkMatrix( g, yaw );   // mirrored for a left-hander's club in the other hand
    drawWorld( g, cam, &g.golfer(), gm, 0.0f,
               [&]()
               {
                   fishDraw( g, cam, gm );
                   if ( !m_ballOut ) return;
                   // The ball lying out there, larger with distance so it can be found, and its shadow.
                   Renderer     &r = g.m_renderer;
                   const Vector3 b = g.m_play.ballPos();
                   const float   s = clampf( Vector3Distance( cam.position, b ) / 9.0f, 1.0f, 7.0f );
                   ballDraw( r, ballLookOf( g.m_settings, 0 ), { b.x, b.y + ( s - 1.0f ) * BallRadius, b.z }, s, ballRoll( b ) );   // the player's own look
                   if ( !r.inShadowPass() )
                   {
                       const float gy = g.m_terrain.heightAt( b.x, b.z ), rr = BallRadius * s * 1.2f;
                       r.draw( g.m_discMesh, LitModeE::DECAL, MatrixMultiply( MatrixScale( rr, 1, rr ), MatrixTranslate( b.x, gy + 0.012f, b.z ) ), { 0, 0, 0, 150 } );
                   }
               } );
    beginHud( g );
    if ( g.m_show.photo() ) photoHud( g );
    else walkHud( g );
    endHud( g );
}

void Cosy::walkHud( Game &g )
{
    const Ui          &ui = g.m_ui;
    const float        W = Ui::viewW(), H = Ui::viewH();
    const CourseSpecS &c = course( m_course );
    if ( fishHud( g ) ) return;   // sitting by the water: the fishing's own panels
    // What the action key does here.
    const Terrain    &t = g.m_terrain;
    const DecorSpotS *seat = seatNear( t, m_at, SitReach );
    const bool        ballNear = m_ballOut && Vector2Distance( { g.m_play.ballPos().x, g.m_play.ballPos().z }, { m_at.x, m_at.z } ) < PlayReach;
    const bool        pad = g.m_in.m_gamepad, touch = g.m_touch.enabled();
    std::string       act;
    if ( m_walkStep == WalkStepE::SIT ) act = touch ? L( "Tippen: aufstehen", "Tap: stand up" ) : pad ? L( "A: aufstehen", "A: stand up" ) : L( "Leertaste: aufstehen", "Space: stand up" );
    else if ( seat )
        act = seat->m_kind == "bench" ? ( touch ? L( "Tippen: auf die Bank setzen", "Tap: sit on the bench" ) : pad ? L( "A: auf die Bank setzen", "A: sit on the bench" )
                                                                                                          : L( "Leertaste: auf die Bank setzen", "Space: sit on the bench" ) )
                                      : ( touch ? L( "Tippen: Picknick machen", "Tap: have a picnic" ) : pad ? L( "A: Picknick machen", "A: have a picnic" )
                                                                                                    : L( "Leertaste: Picknick machen", "Space: have a picnic" ) );
    else if ( ballNear ) act = touch ? L( "Tippen: den Ball spielen", "Tap: play the ball" ) : pad ? L( "A: den Ball spielen", "A: play the ball" ) : L( "Leertaste: den Ball spielen", "Space: play the ball" );
    else if ( m_walkStep == WalkStepE::WALK && fishNear( g ) )
        act = touch ? L( "Tippen: ans Wasser setzen und angeln", "Tap: sit down by the water and fish" ) : pad ? L( "A: ans Wasser setzen und angeln", "A: sit down by the water and fish" )
                                                                                                                : L( "Leertaste: ans Wasser setzen und angeln", "Space: sit down by the water and fish" );
    else act = touch ? L( "Tippen: einen Ball hinlegen und schlagen", "Tap: drop a ball and play it" )
             : pad   ? L( "A: einen Ball hinlegen und schlagen", "A: drop a ball and play it" )
                     : L( "Leertaste: einen Ball hinlegen und schlagen", "Space: drop a ball and play it" );
    if ( slimHud( g.m_settings ) )
        walkSlim( g, m_demo || m_walkStep == WalkStepE::PAUSE ? std::string() : act );
    else
    {
        const Rectangle    p = { S( 20 ), S( 18 ), S( 320 ), S( 92 ) };
        ui.panel( p, Paper );
        ui.text( courseName( c ), p.x + S( 16 ), p.y + S( 8 ), S( 26 ), Ink, AlignE::LEFT, false );
        ui.text( TextFormat( L( "Loch %d · Spaziergang", "Hole %d · a walk" ), m_hole + 1 ), p.x + S( 16 ), p.y + S( 42 ), S( 20 ), Leaf, AlignE::LEFT, false );
        ui.text( holeName( c.m_holes[m_hole] ), p.x + S( 16 ), p.y + S( 66 ), S( 18 ), Soft, AlignE::LEFT, false );
        feastBasketLine( ui, p.x, p.y + p.height + S( 10 ), false );   // Easter's eggs found on foot
    }
    if ( m_demo && !g.m_film.active() )
        ui.text( "Demo", W - S( 20 ), H - S( 40 ), S( 22 ), { 255, 255, 255, 160 }, AlignE::RIGHT );
    else if ( !m_demo && !slimHud( g.m_settings ) && m_walkStep != WalkStepE::PAUSE )
    {
        const float tw = ui.width( act, S( 22 ) );
        ui.panel( { W * 0.5f - tw * 0.5f - S( 18 ), H - S( 104 ), tw + S( 36 ), S( 40 ) }, Paper );
        ui.text( act, W * 0.5f, H - S( 97 ), S( 22 ), Ink, AlignE::CENTER, false );
        const std::string hint = touch ? L( "Ziehen: gehen · Tippen: Aktion", "Drag: walk · tap: action" )
                                 : pad ? L( "Linker Stick gehen · rechter Stick schauen · LB laufen · X nächstes Loch · LT streicheln · Select Foto · Start Pause",
                                            "Left stick walk · right stick look · LB run · X next hole · LT pet · Select photo · Start pause" )
                                       : L( "WASD/Pfeile gehen · Q/E schauen · Umschalt laufen · Tab nächstes Loch · H streicheln · F12 Foto · P Pause",
                                            "WASD/arrows walk · Q/E look · Shift run · Tab next hole · H pet · F12 photo · P pause" );
        ui.text( hint, W * 0.5f, H - S( 30 ), S( 18 ), { 255, 252, 240, 230 }, AlignE::CENTER );
    }
    drawBanner( g );
    if ( m_walkStep == WalkStepE::PAUSE )
    {
        static const char *const de[4] = { "Weiter", "Fotomodus", "Nächstes Loch", "Zurück zum Menü" };
        static const char *const en[4] = { "Continue", "Photo mode", "Next hole", "Back to the menu" };
        const char *lines[4] = { L( de[0], en[0] ), L( de[1], en[1] ), L( de[2], en[2] ), L( de[3], en[3] ) };
        drawPause( g, lines, 4 );
    }
}

}   // namespace evergreen
