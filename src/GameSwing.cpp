/**
 * @file GameSwing.cpp
 * @brief The swing's part of the game: the favourite shot chosen and charged, the drawn swing on the meter, what a strike
 *        does to the picture, the sound and the gamepad (Favourite.h, SwingStick.h, Impact.h).
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Characters.h"
#include "Clubs.h"
#include "Game.h"
#include "Impact.h"
#include "Rumble.h"
#include "MiniEvents.h"
#include "Training.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return a player's place in the arrays */
size_t place( int player )
{
    return static_cast<size_t>( std::clamp( player, 0, 3 ) );
}

/** @return the option as a level */
ImpactLevelE levelOf( const SettingsS &s )
{
    return static_cast<ImpactLevelE>( std::clamp( s.m_swingImpact, 0, static_cast<int>( ImpactLevelE::COUNT ) - 1 ) );
}

}   // namespace

// ---- the favourite shot ----

int Game::favouriteClubHere( int from ) const
{
    const Vector3 ball = m_play.ballPos(), pin = drillAimPoint( m_terrain.pin() );
    return favouriteClub( golfer().m_favourite, from >= 0 ? from : m_setup.m_club, m_play.lie(), m_play.onTee(),
                          Vector2Distance( { ball.x, ball.z }, { pin.x, pin.z } ) );
}

void Game::favouriteCheck()
{
    // Another shot or a club that cannot play it: the favourite is laid aside (its charge stays).
    if ( m_setup.m_favourite != FavouriteE::NONE && !computerTurn() )
    {
        const bool putt = m_setup.m_type == ShotTypeE::PUTT;
        if ( ( !putt && m_setup.m_type != ShotTypeE::NORMAL ) || m_setup.m_powerShot ||
             favouriteClubHere() != m_setup.m_club )
            m_setup.m_favourite = FavouriteE::NONE, m_setup.m_side = 0;
    }
    if ( !computerTurn() ) m_setup.m_lead = 0.0f;
    m_swing.m_can = !computerTurn() && golfer().m_favourite != FavouriteE::NONE &&
                    m_swing.m_charge[place( m_player )].full() && favouriteClubHere() >= 0;
}

void Game::favouriteAim()
{
    if ( computerTurn() ||
         ( m_setup.m_favourite != FavouriteE::BEND && m_setup.m_favourite != FavouriteE::WIND_READER ) )
        return;
    BallWorldS w = m_play.world();
    w.m_windTime = m_shotWindTime;
    m_setup.m_lead = favouriteLead( w, m_play.ballPos(), m_setup, golfer(), m_play.lie(), m_pinPower.m_power );
}

void Game::favouritePlanned( const Vector3 &rest )
{
    const Vector3 b = m_play.ballPos();
    m_swing.m_planned = true;
    m_swing.m_planAim = m_setup.m_aim;
    m_swing.m_planRest = std::atan2( rest.x - b.x, rest.z - b.z );
    if ( m_setup.m_favourite == FavouriteE::WIND_READER )
        m_setup.m_aim = m_swing.m_planRest;   // it allows for the wind itself
}

void Game::favouriteSet( int side )
{
    const bool on = side != 0;
    if ( on )
    {
        const int c = favouriteClubHere();
        if ( c < 0 ) return;
        if ( m_setup.m_favourite == FavouriteE::NONE )
            m_swing.m_clubBefore = m_setup.m_club, m_swing.m_typeBefore = m_setup.m_type;
        m_setup.m_club = c;
        m_setup.m_type = c == putterIndex() ? ShotTypeE::PUTT : ShotTypeE::NORMAL;
        m_setup.m_powerShot = false;
        m_setup.m_favourite = golfer().m_favourite;
        m_setup.m_side = m_setup.m_favourite == FavouriteE::BEND ? side : 0;
    }
    else if ( m_setup.m_favourite != FavouriteE::NONE )
    {
        // Back to the club and the shot as they were, unless the club was changed since.
        if ( m_swing.m_clubBefore >= 0 && favouriteClubHere( m_swing.m_clubBefore ) == m_setup.m_club )
            m_setup.m_club = m_swing.m_clubBefore, m_setup.m_type = m_swing.m_typeBefore;
        m_setup.m_favourite = FavouriteE::NONE;
        m_setup.m_side = 0;
    }
    // The planned line allows for the wind: the wind reader does that itself, so it aims at where the plan ends.
    if ( golfer().m_favourite == FavouriteE::WIND_READER && m_swing.m_planned )
    {
        if ( on && m_setup.m_aim == m_swing.m_planAim )
            m_setup.m_aim = m_swing.m_planRest;
        else if ( !on && m_setup.m_aim == m_swing.m_planRest )
            m_setup.m_aim = m_swing.m_planAim;
    }
    clubChanged();
}

void Game::favouriteKeys()
{
    const bool putt = m_setup.m_type == ShotTypeE::PUTT, on = m_setup.m_favourite != FavouriteE::NONE;
    const bool bend = golfer().m_favourite == FavouriteE::BEND;
    const auto next = [&]() { return !on ? 1 : bend && m_setup.m_side > 0 ? -1 : 0; };   // off, (left, right), off
    if ( m_in.pressed( ActionE::FAVOURITE ) )
    {
        if ( on || m_swing.m_can )
        {
            favouriteSet( next() );
            m_audio.play( SoundE::MENU_MOVE );
        }
        return;
    }
    if ( !m_in.pressed( ActionE::POWER_SHOT ) ) return;
    // A gamepad and a finger have one button for both: off, the power shot, the favourite, off. On the keyboard each has its key.
    const bool both = ( m_in.m_gamepad &&
                        m_settings.m_bind.m_pad[static_cast<int>( ActionE::FAVOURITE )] == GAMEPAD_BUTTON_UNKNOWN ) ||
                      m_touch.enabled();
    if ( on && both )
    {
        favouriteSet( next() );
        m_audio.play( SoundE::MENU_MOVE );
        return;
    }
    if ( !putt && !m_setup.m_powerShot && m_powerShots > 0 )
    {
        if ( on ) favouriteSet( 0 );
        m_setup.m_powerShot = true;
        clubChanged();
    }
    else if ( both && m_swing.m_can )
    {
        m_setup.m_powerShot = false;
        favouriteSet( 1 );
        m_audio.play( SoundE::MENU_MOVE );
    }
    else if ( !putt && m_setup.m_powerShot )
    {
        m_setup.m_powerShot = false;
        clubChanged();
    }
}

void Game::favouriteStruck( const SwingResultS &r )
{
    if ( computerTurn() ) return;   // a computer golfer keeps its own count (Autopilot.h)
    const bool  used = m_setup.m_favourite != FavouriteE::NONE;
    const float mark = m_pinPower.m_reach ? m_pinPower.m_power : 1.0f;
    const bool  clean = golfer().m_favourite != FavouriteE::NONE &&
                        favouriteClean( r, m_setup.m_type == ShotTypeE::PUTT, m_play.distanceToPin(),
                                        m_settings.m_assists.m_twoClick, mark );
    if ( m_swing.m_charge[place( m_player )].strike( used, clean ) ) m_swing.m_since = 0.0f;
    if ( used && recording() ) m_settings.count( "favourites" );
}

void Game::favouriteTakeBack( int player )
{
    m_swing.m_charge[place( player )].takeBack();
}

// ---- the drawn swing ----

void Game::strokeFrame( float dt )
{
    // Before the input is read: whether the stick, the mouse and the finger draw the club this frame.
    m_swing.m_frame += ( clampf( dt, 0.002f, 0.1f ) - m_swing.m_frame ) * 0.1f;
    m_swing.m_since += dt;
    m_swing.m_struck += dt;
    rumbleUpdate( dt );
    if ( m_swing.m_pulseIn > 0.0f && ( m_swing.m_pulseIn -= dt ) <= 0.0f ) rumbleWith( m_swing.m_pulse );
    const SwingModeE mode =
        static_cast<SwingModeE>( std::clamp( m_settings.m_swingMode, 0, static_cast<int>( SwingModeE::COUNT ) - 1 ) );
    const bool minigolf = m_cosy.active() && m_cosy.mode() == CosyModeE::MINIGOLF;
    const bool aiming = m_screen == ScreenE::AIM || ( m_screen == ScreenE::SWING && m_swing.m_stroke.active() );
    m_swing.m_draws = mode != SwingModeE::CLICK && aiming && !minigolf && !m_demo && !m_best.active() &&
                      !m_show.photo() && !computerTurn() && m_launch.m_meterPower < 0.0f;
    if ( !m_swing.m_draws ) m_swing.m_stroke.reset();
    m_input.setStroke( m_swing.m_draws, mode == SwingModeE::DRAW_LEFT );
}

bool Game::strokeAim( float dt )
{
    if ( !m_swing.m_draws ) return false;
    if ( m_swing.m_stroke.update( m_in.m_stroke, dt, m_meter.tolerance() ) != SwingStroke::EventE::STARTED )
        return false;
    if ( joysHoldSwing() )   // the squirrel has the ball (MiniEvents.h)
    {
        joysHurry();
        m_swing.m_stroke.reset();
        return false;
    }
    m_swing.m_passed = false;
    m_swing.m_verdict = false;
    m_meter.draw( m_swing.m_stroke.drawn() );
    m_audio.play( SoundE::METER, 0.0f );
    m_previewDirty = true;
    m_screen = ScreenE::SWING;
    return true;
}

bool Game::strokeSwing( float dt )
{
    SwingStroke &s = m_swing.m_stroke;
    if ( !s.active() ) return false;
    const bool putt = m_setup.m_type == ShotTypeE::PUTT;
    const bool leave =
        m_in.pressed( ActionE::PAUSE ) || m_in.pressed( ActionE::BACK ) || m_in.pressed( ActionE::TAKE_BACK );
    const auto e =
        m_swing.m_draws ? s.update( m_in.m_stroke, dt, m_meter.tolerance() ) : SwingStroke::EventE::CANCELLED;
    if ( e == SwingStroke::EventE::CANCELLED || ( leave && !s.through() ) )
    {
        // Led back, let go or thought better of: the club stands at the ball again, nothing is counted.
        s.reset();
        m_meter.cancel();
        m_pose.m_top = 1.0f;
        m_pose.m_phase = 0.0f;
        m_previewDirty = true;
        m_screen = ScreenE::AIM;
        return true;
    }
    if ( e == SwingStroke::EventE::STRUCK )
    {
        m_meter.strike( s.power(), s.error(), s.clean() );
        m_swing.m_settle = true;
        m_swing.m_verdict = true;
        strike();
        return true;
    }
    if ( s.through() )
    {
        m_meter.through( s.power(), s.at().y );
        m_pose.m_top = std::max( s.power(), putt ? 0.15f : 0.3f );
        m_pose.m_phase = 1.0f + clampf( 1.0f - s.at().y / std::max( s.power(), 0.05f ), 0.0f, 1.0f );
    }
    else
    {
        m_meter.draw( s.drawn() );
        m_pose.m_top = 1.0f;
        m_pose.m_phase = s.drawn();
        const float mark = m_meter.recommend();
        if ( mark > 0.0f && !m_swing.m_passed && s.drawn() >= mark )
            m_swing.m_passed = true, rumbleWith( { 0.0f, 0.22f, 0.04f } );   // felt: here is the pin
        if ( m_swing.m_passed && s.drawn() < mark - 0.06f ) m_swing.m_passed = false;
    }
    m_previewDirty = true;
    return true;
}

bool Game::spinSettled()
{
    // The stick is still forward from the swing: it turns the ball only after it stood in the middle once.
    if ( m_swing.m_settle &&
         std::fabs( m_in.m_impact.x ) + std::fabs( m_in.m_impact.y ) + std::fabs( m_in.m_aim ) < 0.05f )
        m_swing.m_settle = false;
    return !m_swing.m_settle;
}

// ---- the strike ----

void Game::rumbleWith( const RumbleS &r ) const
{
    if ( r.m_time <= 0.0f || !m_settings.m_vibration || !m_in.m_gamepad || m_launch.background() ) return;
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) )
        {
            rumblePlay( r.m_low, r.m_high, r.m_time );
            break;
        }
}

void Game::strikeFelt( const SwingResultS &r, SurfaceE lie )
{
    StrikeFactsS f;
    f.m_swing = r;
    f.m_club = club( m_setup.m_club ).m_kind;
    f.m_lie = lie;
    f.m_putt = m_setup.m_type == ShotTypeE::PUTT;
    f.m_computer = computerTurn();
    const StrikeFeelS feel = strikeFeel( f, levelOf( m_settings ) );
    rumbleWith( feel.m_rumble );
    m_audio.playImpact( f.m_club, lie, r.m_power, r.m_perfect && !f.m_putt, feel.m_body );
    for ( const SoundLayerS &l : feel.m_layers )
        if ( l.m_sound != SoundE::COUNT ) m_audio.play( l.m_sound, l.m_strength );
    impactShow( feel, m_play.shotOrigin(), m_setup.m_aim + m_setup.m_lead, lie );
    m_swing.m_hold.start( feel.m_hold );
    m_swing.m_nudge = feel.m_nudge;
    m_swing.m_pure = feel.m_kind == StrikeE::PERFECT && levelOf( m_settings ) != ImpactLevelE::OFF;
    m_swing.m_struck = 0.0f;
}

void Game::holedFelt()
{
    const ImpactLevelE level = levelOf( m_settings );
    if ( level == ImpactLevelE::OFF || m_play.gimmie() )
    {
        rumble( 0.5f, 0.3f );
        return;
    }
    const float k = level == ImpactLevelE::FULL ? 1.0f : 0.5f;
    if ( !computerTurn() )
    {
        // Two beats: the ball falls, the hand is glad.
        rumbleWith( { 0.6f * k, 0.3f * k, 0.09f } );
        m_swing.m_pulse = { 0.3f * k, 0.5f * k, 0.2f };
        m_swing.m_pulseIn = 0.17f;
    }
    m_audio.play( SoundE::HOLE_GLOW, k );
    impactHoleOut( m_terrain.pin(), m_play.strokes() <= m_terrain.hole().m_par, level );
}

Camera3D Game::nudged( Camera3D cam ) const
{
    const float push = m_screen == ScreenE::FLIGHT ? m_swing.m_nudge * impactPush( m_swing.m_struck ) : 0.0f;
    if ( push > 0.0f ) cam.target.y -= push * Vector3Distance( cam.position, cam.target );
    return cam;
}

}   // namespace evergreen
