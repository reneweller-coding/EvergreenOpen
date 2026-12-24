/**
 * @file GameCompanion.cpp
 * @brief What the game tells the caddie companion each frame (Companion.h): whose companion, where the ball, the golfer
 *        and the pin are, the aim, a putt or not, the wind and the rain, the pet action (H, LT, or a tap on the
 *        companion) and, on "easy", whether the club or the aim is clearly off (the companion's one call per shot).
 * @author Rene Weller
 */
#include "Clubs.h"
#include "Critters.h"
#include "Friends.h"
#include "Game.h"
#include "Weather.h"

#include <cmath>

namespace evergreen
{

void Game::companionFrame( DecorContextS &ctx )
{
    CompanionFrameS &f = ctx.m_companion;
    f.m_on = true;
    f.m_companion = companionOf( m_settings, golfer().m_id );
    f.m_hearts = friendHearts( m_settings, f.m_companion );   // its tricks (Friends.h)
    f.m_salt = static_cast<unsigned>( friendPoints( m_settings, f.m_companion ) );   // a point a hole: another trick first
    const ScreenE screen = m_screen == ScreenE::PAUSE ? m_paused : m_screen;
    switch ( screen )
    {
    case ScreenE::INTRO: f.m_phase = CompanionPhaseE::INTRO; break;
    case ScreenE::AIM: f.m_phase = CompanionPhaseE::AIM; break;
    case ScreenE::SWING: f.m_phase = CompanionPhaseE::SWING; break;
    case ScreenE::FLIGHT: f.m_phase = CompanionPhaseE::FLIGHT; break;
    case ScreenE::RESULT: f.m_phase = CompanionPhaseE::RESULT; break;
    case ScreenE::HOLE_DONE: f.m_phase = CompanionPhaseE::HOLE_DONE; break;
    default: f.m_phase = CompanionPhaseE::NONE; break;
    }
    f.m_ball = m_play.ballPos();
    f.m_golfer = m_golferAt;
    f.m_side = leftHanded() ? -1.0f : 1.0f;
    f.m_pin = m_terrain.pin();
    f.m_aim = m_setup.m_aim;
    f.m_putt = m_setup.m_type == ShotTypeE::PUTT;
    f.m_onGreen = m_play.lie() == SurfaceE::PUTTING_GREEN;
    f.m_wind = m_play.wind().shown( m_play.windTime() ) * m_play.windScale();
    f.m_rain = weatherHud().m_rain;
    f.m_computer = computerTurn();
    const bool between = m_screen == ScreenE::AIM || m_screen == ScreenE::RESULT || m_screen == ScreenE::HOLE_DONE || m_screen == ScreenE::INTRO;
    f.m_pet = between && !f.m_computer && m_in.pressed( ActionE::PET );
    if ( between && !f.m_computer && m_touch.enabled() && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) )
    {
        // touch: a tap on the companion (not on one of the controls)
        Vector3 at;
        float   r = 0.3f;
        if ( companionPlace( at, r ) )
        {
            const Vector2 tap = GetMousePosition(), s = GetWorldToScreen( at, m_camera.camera() );
            const Vector2 edge = GetWorldToScreen( Vector3Add( at, { 0.0f, r, 0.0f } ), m_camera.camera() );
            const float   px = std::max( 36.0f, std::fabs( s.y - edge.y ) * 1.6f );
            bool          onControl = false;
            for ( const TouchControlS &c : m_touch.controls() )
                onControl = onControl || Vector2Distance( tap, c.m_centre ) < c.m_radius;
            if ( !onControl && Vector2Distance( tap, s ) < px ) f.m_pet = true;
        }
    }
    if ( f.m_pet ) friendsPet( f.m_companion );
    // The hint on easy: a club clearly too short or too long (more than 25 %), or an aim more than 20 degrees off both
    // the pin and the line the assists chose. Never for putts, chips and the computer.
    f.m_hint = false;
    static ScreenE before = ScreenE::TITLE;   // the line the auto aim chose: the aim when the shot was set up
    static float   planned = 0.0f;
    if ( m_screen == ScreenE::AIM && before != ScreenE::AIM && before != ScreenE::PAUSE ) planned = m_setup.m_aim;
    before = m_screen;
    if ( m_settings.m_difficulty == 0 && m_screen == ScreenE::AIM && !f.m_computer && m_setup.m_type == ShotTypeE::NORMAL && m_launch.m_aimOffset == 0.0f )
    {
        const float d = m_play.distanceToPin();
        const bool  tee = m_play.onTee();
        const int   c = m_setup.m_club;
        const bool  longer = c > 0 && clubAllowed( c - 1, m_play.lie(), tee );
        const bool  shorter = c + 1 < putterIndex() && clubAllowed( c + 1, m_play.lie(), tee );
        const bool  tooShort = longer && !m_pinPower.m_reach && m_pinPower.m_short > 0.2f * d;
        const bool  tooLong = shorter && m_pinPower.m_reach && m_pinPower.m_power < 0.8f && d > 40.0f;
        const Vector3 ball = m_play.ballPos(), pin = m_terrain.pin();
        const float toPin = std::atan2( pin.x - ball.x, pin.z - ball.z );
        float       off = std::fabs( std::remainder( m_setup.m_aim - toPin, 2.0f * Pi ) );
        if ( m_settings.m_assists.m_autoAim ) off = std::min( off, std::fabs( std::remainder( m_setup.m_aim - planned, 2.0f * Pi ) ) );   // a dogleg's line
        f.m_hint = tooShort || tooLong || ( off > 20.0f * DegToRad && d > 30.0f );
    }
}

}   // namespace evergreen
