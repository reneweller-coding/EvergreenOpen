/**
 * @file HighlightShow.cpp
 * @brief The show of the round's best shots: the scorecard's button, the card, the swing, the cameras.
 * @author Rene Weller
 */
#include "HighlightShow.h"

#include "Characters.h"
#include "Course.h"
#include "Crowd.h"
#include "Events.h"
#include "FeastDecor.h"
#include "Feasts.h"
#include "Game.h"
#include "HudStyle.h"
#include "Lang.h"
#include "Master.h"
#include "MathUtil.h"
#include "Platform.h"
#include "Season.h"
#include "Ui.h"
#include "Weather.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace evergreen
{

namespace
{

const Color Paper = { 252, 247, 236, 255 };
const Color Ink = { 52, 46, 40, 255 };
const Color Soft = { 120, 108, 96, 255 };
const Color Leaf = { 96, 168, 84, 255 };

constexpr float CoverTime = 0.28f;   ///< the card fades in and out (s)
constexpr float ReadTime = 1.5f;     ///< it stays at least this long (s, the building included)
constexpr float HoldTime = 1.9f;     ///< the picture stays on the ball at rest (s)
constexpr float DeafTime = 0.45f;    ///< the press that opened the show is not one for the show (s)

/** @return design pixels as pixels */
float S( float v )
{
    return v * Ui::scale();
}

/** @return EVERGREEN_BEST=1: the show starts by itself on the scorecard (demo and soak runs, pictures) */
bool byItself()
{
    static const bool on = std::getenv( "EVERGREEN_BEST" ) != nullptr;
    return on;
}

/** @return a colour with another opacity */
Color faded( Color c, float a )
{
    c.a = static_cast<unsigned char>( static_cast<float>( c.a ) * std::clamp( a, 0.0f, 1.0f ) );
    return c;
}

}   // namespace

void HighlightShow::roundStart( bool on )
{
    shutdown();
    m_best.clear();
    m_shots.clear();
    m_on = on;
    m_offered = m_active = m_seen = false;
    m_button = {};
}

void HighlightShow::shotDone( const Game &g, OutcomeE outcome )
{
    if ( !m_on || g.m_cosyShot || g.m_round.m_computer[g.m_player] ) return;
    const ShotFactsS &f = g.m_show.facts();
    HighlightS        h;
    h.m_hole = g.m_loadedHole;
    h.m_player = g.m_player;
    h.m_stroke = f.m_stroke;
    h.m_mood = static_cast<int>( g.moodFor( course( g.m_round.m_course ) ) );
    h.m_club = g.m_setup.m_club;
    h.m_type = f.m_type;
    h.m_lie = f.m_lie;
    h.m_aim = f.m_aim;
    h.m_power = f.m_swing.m_power;
    h.m_origin = f.m_origin;
    h.m_pin = g.m_terrain.pin();
    h.m_land = f.m_type != ShotTypeE::PUTT && g.m_play.ball().m_landed ? 0.0f : -1.0f;
    h.m_path.push_back( { 0.0f, f.m_origin } );
    // The instant replay has the ball's frames already.
    float nearest = 1e9f;
    g.m_show.eachFrame(
        [&]( float t, Vector3 p )
        {
            if ( t > h.m_path.back().m_t ) h.m_path.push_back( { t, p } );
            const float d = Vector3Distance( p, g.m_play.ball().m_landing );
            if ( h.m_land >= 0.0f && d < nearest ) nearest = d, h.m_land = t;
        } );
    h.m_land = std::max( h.m_land, 0.0f );
    HighlightFactsS facts;
    facts.m_outcome = outcome;
    facts.m_end = g.m_play.lie();
    facts.m_par = g.m_terrain.hole().m_par;
    m_best.add( std::move( h ), facts );
}

bool HighlightShow::pending() const
{
    return m_active || ( byItself() && !m_seen && m_on && ( !m_offered || !m_shots.empty() ) );
}

bool HighlightShow::offer( Game &g )
{
    if ( !m_offered )
    {
        m_offered = true;
        if ( m_on ) m_shots = m_best.choose();
    }
    if ( m_shots.empty() || !g.m_launch.m_page.empty() ) return false;
    const bool click = IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) && m_button.width > 0.0f &&
                       CheckCollisionPointRec( Ui::mouse(), m_button );
    const bool self = byItself() && !m_seen && g.m_screenTime > 1.2f;
    if ( !click && !self && !( g.m_screenTime > 0.6f && !g.m_demo && g.m_in.pressed( ActionE::LOOK ) ) ) return false;
    begin( g );
    return true;
}

std::string HighlightShow::buttonText( const Game &g ) const
{
    const char *text = m_shots.size() == 1 ? L( "Den schönsten Schlag ansehen", "Watch the best shot" )
                                           : L( "Die schönsten Schläge ansehen", "Watch the best shots" );
    if ( g.m_touch.enabled() ) return text;
    return ( g.m_in.m_gamepad ? std::string( "Y" )
                              : keyName( g.m_settings.m_bind.m_key[static_cast<int>( ActionE::LOOK )] ) ) +
           ": " + text;
}

void HighlightShow::step( StepE s )
{
    m_step = s;
    m_stepTime = 0.0f;
}

void HighlightShow::begin( Game &g )
{
    m_active = true;
    m_at = 0;
    m_total = 0.0f;
    m_player = g.m_player;
    m_photo = false;
    g.m_team.m_shown = false;   // a team's partner stood by the round's last ball
    g.m_team.m_five = -1.0f;
    g.m_audio.play( SoundE::MENU_SELECT );
    step( StepE::COVER );
}

void HighlightShow::shutdown()
{
    if ( m_job.valid() ) m_job.wait();
    m_job = {};
}

void HighlightShow::build( Game &g )
{
    // As Game::loadHole() does it, without the round's own business (the ghost, the wind's dice, the next shot).
    const HighlightS  &h = shot();
    const CourseSpecS &c = course( g.m_round.m_course );
    HoleSpecS          spec = eventHoleSpec( c.m_holes[static_cast<size_t>( h.m_hole )] );
    spec.m_green.m_pin = { h.m_pin.x, h.m_pin.z };
    g.m_show.holeStart( g.m_terrain, 0.0f );   // no markers of another hole
    for ( auto &d : g.m_decor ) d->unloadHole();
    g.m_loadedHole = -1;
    m_job = std::async( std::launch::async,
                        [&g, spec, h]()
                        {
                            g.m_terrain.build( spec );
                            std::vector<ObstacleS> ground = feastGroundObstacles( g.m_terrain, activeSeason() );   // no camera inside a snowman
                            crowdGround( g.m_terrain, h.m_hole, ground );                                          // the spectators who were there
                            g.m_terrain.setObstacles( masterObstacles( g.m_terrain, std::move( ground ) ) );
                            return highlightPlan( g.m_terrain, h );
                        } );
}

void HighlightShow::stage( Game &g )
{
    const HighlightS  &h = shot();
    const CourseSpecS &c = course( g.m_round.m_course );
    if ( g.m_loadedHole != h.m_hole )
    {
        g.m_scenery.setMood( static_cast<MoodE>( h.m_mood ) );
        g.m_scenery.setSeason( activeSeason(), h.m_hole, static_cast<int>( c.m_holes.size() ) );
        g.m_scenery.build( g.m_terrain, g.m_launch.m_graphics >= 0 ? g.m_launch.m_graphics : g.m_settings.m_graphics );
        for ( auto &d : g.m_decor ) d->loadHole( g.m_terrain );
        g.m_loadedHole = h.m_hole;
        g.m_loadedCourse = g.m_round.m_course;
        weatherForHole( std::max( 0, g.m_round.m_weather ), -1, g.m_scenery.look().m_theme,
                        static_cast<MoodE>( h.m_mood ), h.m_hole, 1u );
        g.lanternDusk( static_cast<MoodE>( h.m_mood ) );
        g.m_light = lightFor( static_cast<MoodE>( h.m_mood ), g.m_scenery.look() );
    }
    feastBasket().m_open = false;   // the ball of long ago finds no Easter eggs
    // The golfer at the ball as it lay.
    g.m_player = h.m_player;
    g.m_play.start( g.m_terrain, 1u );
    if ( h.m_lie != SurfaceE::TEE || h.m_stroke > 1 ) g.m_play.placeBall( { h.m_origin.x, h.m_origin.z } );
    g.m_scenery.setWind( g.m_play.wind().mean() );
    g.m_setup.m_club = h.m_club;
    g.m_setup.m_type = h.m_type;
    g.m_setup.m_aim = h.m_aim;
    g.placeGolfer();
    g.m_pose.m_tee = h.m_lie == SurfaceE::TEE && h.m_stroke == 1 && h.m_type != ShotTypeE::PUTT;
    g.m_pose.m_top = std::max( h.m_power, h.m_type == ShotTypeE::PUTT ? 0.15f : 0.3f );
    g.m_pose.m_phase = 0.0f;
    g.m_pose.m_react = 0.0f;
    g.m_pose.m_reaction = ReactionE::NONE;
    g.m_react = 0.0f;
    g.m_trail.clear();
    g.m_preview.clear();
    m_cam = 0;
    m_t = m_cams.empty() ? -1.0f : m_cams.front().m_from;
    m_struck = m_landed = m_in = false;
    m_snap = true;
}

void HighlightShow::finish( Game &g )
{
    shutdown();
    m_active = false;
    m_seen = true;
    if ( g.m_launch.m_soak )
        std::printf(
            "SOAK best shots: %d chosen, left at %d, %.0f s; a hole took %.2f s to build at most, %.2f s of it the picture stood still\n",
            static_cast<int>( m_shots.size() ), m_at + 1, m_total, m_longestWait, m_longestStage );
    g.m_show.bestBall( false, {} );
    g.m_player = m_player;
    g.m_trail.clear();
    g.m_screen = ScreenE::SCORECARD;
    g.m_screenTime = 0.0f;
}

void HighlightShow::play( Game &g, float dt )
{
    const HighlightS &h = shot();
    const float       last = h.duration();
    const bool        putt = h.m_type == ShotTypeE::PUTT;
    const float       before = m_t;
    const Vector3     ball = h.at( std::max( m_t, 0.0f ) );
    // Slowly by the cup, where the ball is about to drop.
    const bool close = h.m_holed && m_t > 0.0f && m_t < last &&
                       Vector2Distance( { ball.x, ball.z }, { h.m_pin.x, h.m_pin.z } ) < ( putt ? 0.7f : 2.2f ) &&
                       ball.y - h.m_pin.y < 1.6f;
    // The last creeping metre of a long roll goes by quickly, unless it is on its way to the cup.
    float quick = 1.0f;
    if ( !h.m_holed && m_t > h.m_land && m_t < last )
    {
        const float v = Vector3Distance( h.at( m_t + 0.05f ), h.at( m_t - 0.05f ) ) / 0.1f;
        quick = clampf( ( h.m_kind == HighlightE::DRIVE ? 2.2f : 0.5f ) / std::max( v, 0.05f ), 1.0f,
                        h.m_kind == HighlightE::DRIVE ? 5.0f : 3.0f );
    }
    m_t += dt * ( close ? 0.35f : quick );
    // The flight's middle is left out: on to the camera where the ball comes down.
    if ( m_cam + 1 < static_cast<int>( m_cams.size() ) && m_t >= m_cams[static_cast<size_t>( m_cam )].m_to )
    {
        ++m_cam;
        m_t = std::max( m_t, m_cams[static_cast<size_t>( m_cam )].m_from );
        m_snap = true;
        g.m_trail.clear();
        for ( float t = std::max( 0.0f, m_t - 0.7f ); t < m_t; t += 1.0f / 60.0f ) g.m_trail.push_back( h.at( t ) );
    }
    // The swing: back, down, through (the phases as in Game::updateSwing()).
    const float lead = m_cams.empty() ? 1.0f : -m_cams.front().m_from;
    if ( m_t < 0.0f )
    {
        const float down = 0.42f, back = std::max( lead - down - 0.12f, 0.2f ), into = m_t + lead;
        g.m_pose.m_phase = into < back ? smooth01( into / back ) : 1.0f + clampf( ( m_t + down ) / down, 0.0f, 1.0f );
    }
    else
    {
        g.m_pose.m_phase = std::min( 3.0f, 2.0f + m_t / ( putt ? 0.7f : 0.9f ) );
        g.m_pose.m_tee = g.m_pose.m_tee && m_t < 0.05f;
    }
    if ( !m_struck && m_t >= 0.0f )
    {
        m_struck = true;
        g.m_audio.playImpact( club( h.m_club ).m_kind, h.m_lie, h.m_power, false );
    }
    if ( !m_landed && h.m_land > 0.0f && before < h.m_land && m_t >= h.m_land )
    {
        m_landed = true;
        const Vector3 p = h.at( h.m_land );
        g.m_audio.playLanding( g.m_terrain.surfaceAt( p.x, p.z ), 0.6f );
    }
    if ( !m_in && h.m_holed && m_t >= last - 0.02f )
    {
        m_in = true;
        g.m_audio.play( SoundE::CUP );
        g.m_pose.m_reaction = ReactionE::HOP;
        g.m_react = 1.0f;
    }
    if ( !h.m_holed && m_t >= last && g.m_react <= 0.0f ) g.m_react = 0.9f, g.m_pose.m_reaction = ReactionE::FIST;
    g.m_pose.m_react = approach( g.m_pose.m_react, g.m_react, 5.0f, dt );
    const Vector3 now = h.at( std::max( m_t, 0.0f ) );
    if ( m_t > 0.0f && m_t < last && !putt )
    {
        g.m_trail.push_back( now );
        if ( g.m_trail.size() > 120 ) g.m_trail.erase( g.m_trail.begin() );
    }
    else if ( m_t >= last && !g.m_trail.empty() )
        g.m_trail.erase( g.m_trail.begin() );
    const float lift = m_t < 0.0f && g.m_pose.m_tee ? Golfer::TeeLift : 0.0f;
    g.m_show.bestBall( true, now + Vector3{ 0, lift, 0 } );
}

void HighlightShow::camera( Game &g, float dt )
{
    const HighlightS &h = shot();
    if ( m_cams.empty() ) return;
    const HighlightCamS &c = m_cams[static_cast<size_t>( m_cam )];
    const Vector3        ball = h.at( std::max( m_t, 0.0f ) );
    const float          d = Vector3Distance( c.m_pos, ball );
    Vector3              look = ball;
    float                wide = c.m_wide;
    const Vector3        golfer = g.m_golferAt + Vector3{ 0, 0.75f, 0 };
    const bool           whole = m_cams.size() == 1;
    if ( whole )
    {
        // A putt or a chip: at first the golfer and the ball, then with the ball to the cup.
        const float f = smooth01( clampf( m_t / std::max( h.duration() * 0.45f, 0.4f ), 0.0f, 1.0f ) );
        look = Vector3Lerp( Vector3Lerp( golfer, h.m_pin, 0.25f ), Vector3Lerp( ball, h.m_pin, 0.35f ), f );
        wide = lerpf( 1.7f, c.m_wide, f );
    }
    else if ( m_cam == 0 )
    {
        const float f = smooth01( clampf( ( m_t - 0.05f ) / 0.55f, 0.0f, 1.0f ) );
        look = Vector3Lerp( golfer, ball, f );
        wide = lerpf( 2.0f, c.m_wide, f );
    }
    else if ( h.m_kind == HighlightE::DRIVE )
        wide = lerpf( c.m_wide, 1.5f,
                      smooth01( ( m_t - h.m_land - 0.3f ) / 2.2f ) );   // on the ground: closer and closer to the ball
    else
    {
        // The pin stays in the picture; on the green the lens comes closer to the two.
        const float near = smooth01( ( m_t - h.m_land - 0.2f ) / 1.8f );
        look = Vector3Lerp( ball, h.m_pin + Vector3{ 0, 0.3f, 0 }, lerpf( 0.3f, 0.45f, near ) );
        wide = lerpf( c.m_wide, std::clamp( 0.55f * Vector3Distance( ball, h.m_pin ), 0.9f, c.m_wide ), near );
    }
    const float dist = std::max( Vector3Distance( c.m_pos, look ), 0.5f );
    float       half = std::atan2( wide + ( m_cam > 0 && m_t > h.m_land ? 0.05f : 0.11f ) * dist, dist );
    // The ball never leaves the picture, wherever the look rests.
    const Vector3 a = Vector3Normalize( look - c.m_pos ), b = Vector3Normalize( ball - c.m_pos );
    if ( d > 0.2f ) half = std::max( half, std::acos( clampf( Vector3DotProduct( a, b ), -1.0f, 1.0f ) ) * 1.25f );
    const float fov = clampf( 2.0f * half * RadToDeg, 11.0f, 62.0f );
    if ( m_snap ) m_look = look, m_fov = fov, m_snap = false;
    m_look = Vector3Lerp( m_look, look, clampf( dt * 9.0f, 0.0f, 1.0f ) );
    m_fov = approach( m_fov, fov, 3.0f, dt );
    CamInputS in;
    in.m_freePos = c.m_pos;
    in.m_freeTarget = m_look;
    in.m_freeFov = m_fov;
    in.m_freeRate = 0.0f;
    in.m_time = g.m_time;
    if ( g.m_show.photo() ) g.m_show.photoCamera( in );
    g.m_camera.update( CamModeE::FREE, in, g.m_terrain, dt );
}

void HighlightShow::frame( Game &g, float dt, bool render )
{
    m_stepTime += dt;
    m_total += dt;
    g.m_soakSince = m_stepTime < dt * 1.5f ? g.m_time : g.m_soakSince;   // --soak: each step is progress
    const bool touch = g.m_touch.enabled();
    // The photo mode in the middle of a shot: the world stands still, the camera roams.
    if ( m_step == StepE::PLAY && m_stepTime > 0.2f )
    {
        const int hit = m_photo ? -1 : clicked( touch );
        if ( hit == static_cast<int>( ButtonE::PHOTO ) ) g.m_show.askPhoto();
        if ( m_photo || g.m_show.photoKey() )
        {
            const Camera3D c = g.m_camera.camera();
            m_photo = g.m_show.photoUpdate( dt, c.position, c.target, g.m_terrain );
            if ( m_photo )
            {
                camera( g, dt );
                if ( g.m_show.takeShutter() ) g.m_audio.play( SoundE::PHOTO_SHUTTER );
                g.m_show.setPhotoSubject( g.m_golferAt + Vector3{ 0, 0.8f, 0 } );
                g.m_golfer.update( g.m_pose, g.golfer(), 0.0f );
                if ( render ) g.draw();
                g.m_show.afterFrame();
                return;
            }
            m_snap = true;
            m_stepTime = 0.21f;
        }
    }
    // Any press: the next shot; Esc / B (Back): the scorecard.
    if ( m_total > DeafTime && m_step != StepE::LEAVE )
    {
        const int  hit = clicked( touch );
        const bool leave = g.m_in.pressed( ActionE::BACK ) || g.m_in.pressed( ActionE::PAUSE ) ||
                           hit == static_cast<int>( ButtonE::DONE );
        const bool next = hit == static_cast<int>( ButtonE::NEXT ) ||
                          ( hit < 0 && ( g.m_in.pressed( ActionE::SWING ) || g.m_in.pressed( ActionE::SKIP ) ) );
        if ( leave )
        {
            if ( m_step == StepE::BUILD || m_step == StepE::READ )
                m_at = static_cast<int>( m_shots.size() );   // the hole is finished first
            else
                step( StepE::LEAVE );
        }
        else if ( next && m_step == StepE::PLAY )
        {
            if ( m_at + 1 < static_cast<int>( m_shots.size() ) )
                ++m_at, step( StepE::COVER );
            else
                step( StepE::LEAVE );
        }
        else if ( next && m_step == StepE::READ )
            m_stepTime = ReadTime;
    }
    switch ( m_step )
    {
    case StepE::COVER:
        m_cover = clampf( m_stepTime / CoverTime, 0.0f, 1.0f );
        if ( m_cover >= 1.0f )
        {
            g.m_screen = ScreenE::RESULT;   // the golfer and the ball are drawn, no aids, no menu
            const Vector3 pin = g.m_terrain.pin();
            const bool    night = feastFinaleTime() >= 0.0f;   // New Year's fireworks over the last hole end behind the card
            feastFinaleStop();
            const bool    same = !night && g.m_loadedHole == shot().m_hole &&
                                 Vector2Distance( { pin.x, pin.z }, { shot().m_pin.x, shot().m_pin.z } ) < 0.05f;
            if ( same )
                m_job =
                    std::async( std::launch::async, [&g, h = shot()]() { return highlightPlan( g.m_terrain, h ); } ),
                g.m_show.holeStart( g.m_terrain, 0.0f );
            else
                build( g );
            m_askedAt = GetTime();
            step( StepE::BUILD );
        }
        break;
    case StepE::BUILD:
        m_cover = 1.0f;
        // A hidden run's clock is not the worker's (--demo-speed): wait, so that the same command gives the same picture.
        if ( g.m_launch.background() && m_job.valid() ) m_job.wait();
        if ( m_job.valid() &&
             ( m_stepTime > 0.1f && m_job.wait_for( std::chrono::seconds( 0 ) ) == std::future_status::ready ) )
        {
            m_cams = m_job.get();
            const double before = GetTime();
            const float  waited = m_stepTime;
            const int    end = static_cast<int>( m_shots.size() ), at = m_at;
            m_at = std::min( m_at, end - 1 );
            stage( g );   // the scenery too when the show is left: the scorecard's background needs it
            m_longestWait = std::max( m_longestWait, static_cast<float>( GetTime() - m_askedAt ) );
            m_longestStage = std::max( m_longestStage, static_cast<float>( GetTime() - before ) );
            m_at = at;
            step( StepE::READ );
            m_stepTime = waited;
        }
        break;
    case StepE::READ:
        m_cover = 1.0f;
        if ( m_at >= static_cast<int>( m_shots.size() ) )
        {
            m_at = static_cast<int>( m_shots.size() ) - 1;
            step( StepE::LEAVE );
        }
        else if ( m_stepTime >= ReadTime )
            step( StepE::PLAY );
        break;
    case StepE::PLAY:
        m_cover = 1.0f - clampf( m_stepTime / CoverTime, 0.0f, 1.0f );
        play( g, dt );
        if ( m_t > shot().duration() + HoldTime )
        {
            if ( m_at + 1 < static_cast<int>( m_shots.size() ) )
                ++m_at, step( StepE::COVER );
            else
                step( StepE::LEAVE );
        }
        break;
    case StepE::LEAVE:
        m_cover = std::max( m_cover, clampf( m_stepTime / CoverTime, 0.0f, 1.0f ) );
        if ( m_cover >= 1.0f )
        {
            finish( g );
            if ( render ) g.draw();
            return;
        }
        break;
    }
    if ( !worldHidden() )
    {
        // What lives on the hole goes on living, the figures too.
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
        ctx.m_evening = shot().m_mood == static_cast<int>( MoodE::EVENING );
        ctx.m_theme = course( g.m_round.m_course ).m_look.m_theme;
        if ( g.m_screen == ScreenE::RESULT )
        {
            g.m_golfer.setSeasonDress( static_cast<int>( activeSeason() ) );
            g.gazeAtBall( m_step == StepE::PLAY && m_t > 0.0f && m_t < shot().duration(), shot().at( std::max( m_t, 0.0f ) ) );
            g.m_golfer.update( g.m_pose, g.golfer(), dt );
            g.companionFrame( ctx );
            camera( g, dt );
        }
        for ( auto &d : g.m_decor ) d->update( dt, ctx );
    }
    if ( render ) g.draw();
}

Rectangle HighlightShow::buttonRect( ButtonE b, bool touch ) const
{
    const float h = touch ? std::max( S( 58 ), 9.0f * screenDpi() / 25.4f ) : S( 46 ), w = touch ? h * 2.1f : S( 128 ),
                gap = S( 12 );
    const int   k = static_cast<int>( ButtonE::COUNT ) - 1 - static_cast<int>( b );
    return { Ui::viewW() - S( 20 ) - w - static_cast<float>( k ) * ( w + gap ), Ui::viewH() - S( 20 ) - h, w, h };
}

int HighlightShow::clicked( bool touch ) const
{
    if ( m_step != StepE::PLAY || !IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) return -1;
    for ( int b = 0; b < static_cast<int>( ButtonE::COUNT ); ++b )
        if ( CheckCollisionPointRec( Ui::mouse(), buttonRect( static_cast<ButtonE>( b ), touch ) ) ) return b;
    return -1;
}

void HighlightShow::drawOver( Game &g ) const
{
    if ( !m_active || m_at >= static_cast<int>( m_shots.size() ) || g.m_show.photo() || g.m_show.capturing() ) return;
    const Ui          &ui = g.m_ui;
    const float        W = Ui::viewW(), H = Ui::viewH();
    const HighlightS  &h = shot();
    const CourseSpecS &c = course( g.m_round.m_course );
    const HoleSpecS   &hole =
        c.m_holes[static_cast<size_t>( std::clamp( h.m_hole, 0, static_cast<int>( c.m_holes.size() ) - 1 ) )];
    const std::string where = TextFormat( "%s %d · %s", L( "Loch", "Hole" ), h.m_hole + 1,
                                          language() == LangE::DE ? hole.m_nameDe.c_str() : hole.m_nameEn.c_str() );
    const std::string who = g.m_round.m_players > 1 ? g.lookOf( h.m_player ).m_name : "";
    const std::string line = highlightLine( h );
    const bool        touch = g.m_touch.enabled();
    const hud::PanelLookS look = hud::panelLook( g.m_settings );   // the slim display's glass or the paper
    if ( m_cover < 1.0f )
    {
        // The caption and the buttons.
        const std::string title = highlightTitle( h );
        const float       tw =
            std::max( { ui.width( title, S( 30 ) ), ui.width( line + ( who.empty() ? "" : " · " + who ), S( 22 ) ),
                        ui.width( where, S( 18 ) ) } ) +
            S( 48 );
        const Rectangle r = { S( 20 ), H - S( 20 ) - S( 108 ), tw, S( 108 ) };
        look.panel( ui, r, 0.96f );
        ui.text( where, r.x + S( 22 ), r.y + S( 10 ), S( 18 ), look.m_soft, AlignE::LEFT, false );
        ui.text( title, r.x + S( 22 ), r.y + S( 32 ), S( 30 ), look.m_ink, AlignE::LEFT, false );
        ui.text( line + ( who.empty() ? "" : " · " + who ), r.x + S( 22 ), r.y + S( 70 ), S( 22 ), look.m_good, AlignE::LEFT,
                 false );
        const char *names[] = { L( "Foto", "Photo" ),
                                m_at + 1 < static_cast<int>( m_shots.size() ) ? L( "Weiter", "Next" )
                                                                              : L( "Zur Karte", "To the card" ),
                                L( "Fertig", "Done" ) };
        for ( int b = 0; b < static_cast<int>( ButtonE::COUNT ); ++b )
        {
            const bool last = m_at + 1 >= static_cast<int>( m_shots.size() );
            if ( last && b == static_cast<int>( ButtonE::DONE ) ) continue;   // the same as going on
            const Rectangle q = buttonRect( static_cast<ButtonE>( b ), touch );
            const bool      main = b == static_cast<int>( ButtonE::NEXT ),
                            over = !touch && CheckCollisionPointRec( Ui::mouse(), q );
            if ( main )
                DrawRectangleRounded( q, 0.45f, 8, faded( Leaf, 0.95f ) );
            else if ( look.m_glass )
                hud::glass( q, over ? 1.3f : 1.0f, q.height * 0.225f );
            else
                DrawRectangleRounded( q, 0.45f, 8, faded( Paper, over ? 1.0f : 0.88f ) );
            const float size = std::min( S( 23 ), q.height * 0.42f );
            ui.text( names[b], q.x + q.width * 0.5f, q.y + ( q.height - size * 1.2f ) * 0.5f, size, main ? WHITE : look.m_ink,
                     AlignE::CENTER, false );
        }
        if ( !touch )
        {
            const Rectangle   q = buttonRect( ButtonE::DONE, touch );
            const std::string hint =
                g.m_in.m_gamepad
                    ? L( "Select: Foto · A: weiter · B: fertig", "Select: photo · A: next · B: done" )
                    : L( "F12: Foto · Leertaste: weiter · Esc: fertig", "F12: photo · Space: next · Esc: done" );
            ui.text( hint, W - S( 24 ), q.y - S( 28 ), S( 18 ), { 255, 252, 240, 235 }, AlignE::RIGHT );
        }
        // Which of how many: little balls at the top.
        for ( size_t i = 0; i < m_shots.size(); ++i )
        {
            const Vector2 p = { W * 0.5f + S( 26 ) * ( static_cast<float>( i ) -
                                                       0.5f * static_cast<float>( m_shots.size() - 1 ) ),
                                S( 30 ) };
            DrawCircleV( { p.x, p.y + S( 1.5f ) }, S( 8 ), { 0, 0, 0, 60 } );
            DrawCircleV( p, static_cast<int>( i ) == m_at ? S( 9 ) : S( 6 ),
                         static_cast<int>( i ) <= m_at ? Color{ 255, 255, 250, 255 } : Color{ 255, 255, 250, 130 } );
        }
    }
    if ( m_cover <= 0.0f ) return;
    // The card between the shots, over the whole window (the inset's border too).
    const InsetS in = Ui::inset();
    DrawRectangleRec( { -in.m_left - 1, -in.m_top - 1, W + in.m_left + in.m_right + 2, H + in.m_top + in.m_bottom + 2 },
                      faded( { 226, 236, 210, 255 }, m_cover ) );
    if ( m_step == StepE::LEAVE ) return;
    const float     a = m_cover;
    const Rectangle r = { W * 0.5f - S( 330 ), H * 0.5f - S( 150 ), S( 660 ), S( 270 ) };
    ui.panel( r, faded( Paper, a ) );
    ui.text( TextFormat( L( "Schöner Schlag %d von %d", "Best shot %d of %d" ), m_at + 1,
                         static_cast<int>( m_shots.size() ) ),
             W * 0.5f, r.y + S( 26 ), S( 20 ), faded( Soft, a ), AlignE::CENTER, false );
    ui.text( highlightTitle( h ), W * 0.5f, r.y + S( 58 ), S( 46 ), faded( Ink, a ), AlignE::CENTER, false );
    ui.text( line, W * 0.5f, r.y + S( 118 ), S( 30 ), faded( Leaf, a ), AlignE::CENTER, false );
    ui.text( who.empty() ? where : who + " · " + where, W * 0.5f, r.y + S( 160 ), S( 22 ), faded( Soft, a ),
             AlignE::CENTER, false );
    // A ball rolls to the hole while the next hole is built.
    const float x0 = r.x + S( 90 ), x1 = r.x + r.width - S( 90 ), y = r.y + S( 226 );
    const float f = m_step == StepE::COVER ? 0.0f : 1.0f - std::exp( -1.9f * m_stepTime );
    DrawLineEx( { x0, y + S( 9 ) }, { x1 - S( 14 ), y + S( 9 ) }, S( 2 ), faded( { 206, 218, 186, 255 }, a ) );
    DrawEllipse( static_cast<int>( x1 ), static_cast<int>( y + S( 9 ) ), S( 14 ), S( 4 ),
                 faded( { 70, 64, 54, 255 }, a ) );
    DrawLineEx( { x1, y + S( 8 ) }, { x1, y - S( 34 ) }, S( 2.5f ), faded( { 236, 232, 222, 255 }, a ) );
    DrawTriangle( { x1, y - S( 34 ) }, { x1, y - S( 18 ) }, { x1 + S( 22 ), y - S( 26 ) },
                  faded( { 226, 92, 78, 255 }, a ) );
    DrawCircleV( { x0 + ( x1 - S( 22 ) - x0 ) * f, y }, S( 8 ), faded( { 214, 210, 200, 255 }, a ) );
    DrawCircleV( { x0 + ( x1 - S( 22 ) - x0 ) * f - S( 1 ), y - S( 1 ) }, S( 7 ), faded( { 255, 255, 252, 255 }, a ) );
}

}   // namespace evergreen
