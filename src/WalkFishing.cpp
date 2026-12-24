/**
 * @file WalkFishing.cpp
 * @brief Fishing on the walk, everything around the game itself (Fishing.h): finding the place by the water and the
 *        way to it, sitting down, the figure's pose, the rod with its bend, the line, the float, the catch in the air
 *        and in the hands, the rings and drops, what the companion is told, the camera, the panels.
 *
 * Test runs: EVERGREEN_FISH=N starts the walk by the hole's N-th fishing place (with --demo the computer fishes there;
 * --demo --soak ends well after two catches), EVERGREEN_FISH_KIND=pike lets only that bite, EVERGREEN_FISH_CAM=side,
 * front, back, hands or float looks from close by.
 *
 * @author Rene Weller
 */
#include "WalkFishing.h"

#include "Cosy.h"
#include "Critters.h"
#include "Game.h"
#include "HudStyle.h"
#include "Lang.h"
#include "MenuUtil.h"
#include "Platform.h"
#include "Season.h"
#include "StickerArt.h"
#include "StickerPen.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

namespace evergreen
{

using namespace menu;

namespace
{

constexpr float RodLength = 1.95f;     ///< from the lead hand to the tip (m; the figures are small)
constexpr float HangLine = 0.62f;      ///< the float hangs this far under the tip (m)
constexpr float SeatReach = 2.0f;      ///< the water this near can be fished (m)
constexpr float HintReach = 26.0f;     ///< a fishing place this near is pointed at (m)
constexpr float GoSpeed = 1.25f;       ///< walking to the seat (m/s)
constexpr float FigureScale = 0.70f;   ///< a catch's length in the small figures' world

/** @brief The rod this frame, in the world. */
struct RodFrameS
{
    Vector3 m_at{};     ///< the lead hand's place on the grip
    Vector3 m_dir{};    ///< along the blank
    Vector3 m_up{};     ///< the blank's upper side (the reel hangs on the other)
    Vector3 m_bend{};   ///< how far the tip is pulled aside (m)

    /** @return the blank's point s metres from the hand */
    Vector3 at( float s ) const
    {
        const float   u = clampf( s / RodLength, 0.0f, 1.0f );
        const Vector3 p = m_at + m_dir * s + m_bend * ( u * u * ( 0.35f + 0.65f * u ) );
        return p;
    }
};

/** @return a direction in the world */
Vector3 turnBy( const Matrix &m, Vector3 v )
{
    return Vector3Normalize( { m.m0 * v.x + m.m4 * v.y + m.m8 * v.z, m.m1 * v.x + m.m5 * v.y + m.m9 * v.z,
                               m.m2 * v.x + m.m6 * v.y + m.m10 * v.z } );
}

/** @return a matrix from its axes and place */
Matrix frameOf( Vector3 x, Vector3 y, Vector3 z, Vector3 at )
{
    Matrix m = MatrixIdentity();
    m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
    m.m4 = y.x, m.m5 = y.y, m.m6 = y.z;
    m.m8 = z.x, m.m9 = z.y, m.m10 = z.z;
    m.m12 = at.x, m.m13 = at.y, m.m14 = at.z;
    return m;
}

/** @return a frame whose y runs along d, its z as near as may be to up */
Matrix alongY( Vector3 d, Vector3 up, Vector3 at )
{
    Vector3 x = Vector3CrossProduct( d, up );
    x = Vector3Length( x ) > 1e-4f ? Vector3Normalize( x ) : Vector3{ 1.0f, 0.0f, 0.0f };
    return frameOf( x, d, Vector3CrossProduct( x, d ), at );
}

/** @return a smooth 0..1 step from a to b */
float ramp( float x, float a, float b )
{
    return smooth01( clampf( ( x - a ) / ( b - a ), 0.0f, 1.0f ) );
}

/** @return the golfer's left (x, z) for a yaw; a left-hander's lead side is the other one */
Vector3 leadSide( const WalkFishingS &w, float yaw )
{
    const float s = w.m_left ? -1.0f : 1.0f;
    return { std::cos( yaw ) * s, 0.0f, -std::sin( yaw ) * s };
}

/** @return the ground a point stands on: the jetty's planks or the grass */
float footing( const Terrain &t, const FishSpotS &s, Vector3 p )
{
    const Vector3 f = s.forward();
    const float   along = ( p.x - s.m_from.x ) * f.x + ( p.z - s.m_from.z ) * f.z,
                len = Vector3Distance( { s.m_seat.x, 0, s.m_seat.z }, { s.m_from.x, 0, s.m_from.z } );
    const float ground = t.heightAt( p.x, p.z );
    return s.m_jetty && along > -0.1f
               ? lerpf( ground, std::max( ground, s.m_seat.y ),
                        clampf( ( along + 0.1f ) / 0.25f, 0.0f, 1.0f ) * ( along < len + 1.0f ? 1.0f : 0.0f ) )
               : ground;
}

/** @brief Where the things beside a seat stand. */
struct GearS
{
    Vector3 m_fork{};     ///< the forked stick the rod rests in
    Vector3 m_butt{};     ///< the resting rod's end
    Vector3 m_bucket{};   ///< the bucket
};

/** @return the things' places by a seat (fishSeated()) */
GearS gearAt( const Terrain &t, const FishSpotS &s, Vector3 lead )
{
    const Vector3 F = s.forward();
    GearS         g;
    if ( s.m_jetty )
    {
        g.m_fork = s.m_seat + lead * 0.33f + F * 0.10f;
        g.m_butt = s.m_seat + lead * 0.10f - F * 0.72f;   // leaning away from the figure
        g.m_bucket = s.m_seat + lead * 0.27f - F * 0.95f;
    }
    else
    {
        g.m_fork = s.m_seat + lead * 0.46f + F * 0.52f;
        g.m_butt = s.m_seat + lead * 0.27f - F * 0.26f;
        g.m_bucket = s.m_seat + lead * 0.72f - F * 0.05f;
    }
    for ( Vector3 *p : { &g.m_fork, &g.m_butt, &g.m_bucket } ) p->y = footing( t, s, *p );
    return g;
}

/** @return a catch's length as drawn (m): true to the figures, small ones a little larger, none longer than a hug */
float drawnLength( int f, float cm )
{
    switch ( static_cast<FishE>( f ) )
    {
    case FishE::SHOE: return 0.30f;
    case FishE::GOLF_BALL: return 0.065f;
    case FishE::BOTTLE: return 0.28f;
    default: return clampf( 0.06f + cm * 0.01f * FigureScale, 0.17f, 0.82f );
    }
}

/** @return a test run's fishing place (EVERGREEN_FISH; 0 none) */
int wishedPlace()
{
    const char *e = std::getenv( "EVERGREEN_FISH" );
    return e ? std::max( 1, std::atoi( e ) ) : 0;
}

/** @return a test run's catch (EVERGREEN_FISH_KIND; -1 any) */
int wishedFish()
{
    const char *e = std::getenv( "EVERGREEN_FISH_KIND" );
    for ( int f = 0; e && f < FishCount; ++f )
        if ( std::strcmp( e, fishInfo( f ).m_id ) == 0 ) return f;
    return -1;
}

}   // namespace

// ---- The places, the way there ----------------------------------------------------------------------------------------

void Cosy::fishLoadHole( Game &g )
{
    if ( !m_fish ) m_fish = std::make_shared<WalkFishingS>();
    WalkFishingS &w = *m_fish;
    w.m_places = fishPlaces( g.m_terrain );
    w.m_phase = FishPhaseE::NONE;
    w.m_near = false;
    w.m_asked = { 1e9f, 0.0f, 1e9f };
    w.m_rings.clear();
    w.m_drops.clear();
    w.m_terrain = &g.m_terrain;
    w.m_left = g.m_settings.m_leftHanded[0];
    if ( !w.m_tackleMade ) w.m_tackle = makeTackle(), w.m_tackleMade = true;
    if ( const int n = wishedPlace(); n > 0 && n <= static_cast<int>( w.m_places.size() ) )
    {
        // A test run: three steps behind the place, facing the water.
        const FishSpotS &s = w.m_places[static_cast<size_t>( n - 1 )];
        w.m_here = s;
        for ( float back = 2.6f; back > 0.2f; back -= 0.4f )
        {
            m_at = s.m_from - s.forward() * back;
            if ( walkFree( g, m_at ) ) break;
        }
        m_at.y = g.m_terrain.heightAt( m_at.x, m_at.z );
        m_yaw = m_camYaw = s.m_yaw;
        g.m_golferAt = m_at;
        g.m_camera.snap();
    }
}

void Cosy::fishFree()
{
    if ( !m_fish ) return;
    for ( FishMeshS &m : m_fish->m_fish ) freeFish( m );
    freeTackle( m_fish->m_tackle );
    m_fish.reset();
    m_afterWater = nullptr;
}

bool Cosy::fishSits() const
{
    return m_walkStep == WalkStepE::FISH || ( m_walkStep == WalkStepE::PAUSE && m_walkPaused == WalkStepE::FISH );
}

bool Cosy::fishDemoWants() const
{
    return m_demo && wishedPlace() && m_fish && !m_fish->m_places.empty() && m_fish->m_game.m_catches < 2;
}

bool Cosy::fishSoakDone() const
{
    return m_demo && wishedPlace() && m_fish && m_fish->m_game.m_catches >= 2;
}

int Cosy::fishSoakStep() const
{
    return m_walkStep == WalkStepE::FISH
               ? 1000 + 100 * static_cast<int>( m_fish->m_phase ) + static_cast<int>( m_fish->m_game.m_step ) +
                     10000 * m_fish->m_game.m_catches
               : 0;
}

bool Cosy::fishNear( Game &g )
{
    if ( !m_fish ) return false;
    WalkFishingS &w = *m_fish;
    if ( Vector2Distance( { w.m_asked.x, w.m_asked.z }, { m_at.x, m_at.z } ) < 0.15f ) return w.m_near;
    w.m_asked = m_at;
    // A marked place close by goes first, then whatever the bank offers here.
    w.m_near = false;
    for ( const FishSpotS &s : w.m_places )
        if ( Vector2Distance( { s.m_from.x, s.m_from.z }, { m_at.x, m_at.z } ) < SeatReach + 0.3f )
            w.m_here = s, w.m_near = true;
    if ( !w.m_near ) w.m_near = fishSpotNear( g.m_terrain, { m_at.x, m_at.z }, SeatReach, w.m_here );
    return w.m_near;
}

void Cosy::fishSit( Game &g )
{
    WalkFishingS &w = *m_fish;
    w.m_left = g.m_settings.m_leftHanded[0];
    w.m_spot = w.m_here;
    const Vector3 F = w.m_spot.forward(), lead = leadSide( w, w.m_spot.m_yaw );
    const float   legs = g.golfer().m_figure.m_legs;
    if ( w.m_spot.m_jetty )
    {
        // On the planks' end, the feet hanging just over the water.
        w.m_spot = fishSeated( w.m_spot, lead );
        w.m_stand = w.m_spot.m_seat + F * 0.05f;
        w.m_feet = w.m_spot.m_seat + F * ( 0.45f * legs );
        w.m_feet.y = w.m_spot.m_level + 0.03f;
        w.m_groundL = w.m_groundR = 0.0f;
        w.m_way = { w.m_spot.m_from, w.m_spot.m_seat - F * 1.5f - lead * 0.32f,
                    w.m_spot.m_seat - F * 0.55f - lead * 0.12f, w.m_stand };   // past the bucket
    }
    else
    {
        w.m_feet = w.m_stand = w.m_spot.m_seat + F * ( 0.42f * legs );
        w.m_feet.y = w.m_stand.y = w.m_spot.m_seat.y;
        for ( float sd : { 1.0f, -1.0f } )
        {
            const Vector3 p = w.m_feet + F * ( 0.17f * legs ) + lead * ( 0.10f * sd );
            ( sd > 0.0f ? w.m_groundL : w.m_groundR ) =
                clampf( g.m_terrain.heightAt( p.x, p.z ) - w.m_feet.y, -0.30f, 0.06f );
        }
        w.m_way = { w.m_stand };
    }
    w.m_when.m_water = w.m_spot.m_water;
    w.m_when.m_theme = course( m_course ).m_look.m_theme;
    w.m_when.m_season = static_cast<int>( activeSeason() );
    w.m_when.m_mood = static_cast<int>( g.moodFor( course( m_course ) ) );
    fishStart( w.m_game, static_cast<uint64_t>( g.m_time * 997.0f ) +
                             77u * static_cast<uint64_t>( g.m_settings.m_stats["fish_casts"] ) + 5u );
    w.m_phase = FishPhaseE::GO;
    w.m_time = 0.0f;
    w.m_down = 0.0f;
    w.m_pose = FishPoseS{};
    w.m_hang = true;
    w.m_drawCatch = false;
    w.m_said = w.m_beat = 99.0f;
    w.m_bend = w.m_drift = w.m_orbit = 0.0f;
    w.m_camSide = g.m_settings.m_leftHanded[0] ? -1.0f : 1.0f;
    w.m_float = m_at + Vector3{ 0.0f, 0.8f, 0.0f };
    w.m_floatVel = {};
    m_walkStep = WalkStepE::FISH;
    m_stepTime = 0.0f;
    m_speed = 0.0f;
    if ( g.m_settings.m_stats["fish_casts"] < 1.0f )
        say( L( "Am Wasser", "By the water" ), L( "Auswerfen, warten, bis der Schwimmer ganz abtaucht, dann drücken.",
                                                  "Cast, wait until the float goes right under, then press." ) );
}

void Cosy::fishStand( Game &g )
{
    (void)g;
    WalkFishingS &w = *m_fish;
    if ( w.m_phase != FishPhaseE::PLAY && w.m_phase != FishPhaseE::DOWN && w.m_phase != FishPhaseE::GO ) return;
    w.m_way.clear();
    if ( w.m_spot.m_jetty ) w.m_way = { w.m_spot.m_from - w.m_spot.forward() * 0.6f };
    w.m_phase = w.m_phase == FishPhaseE::GO ? FishPhaseE::BACK : FishPhaseE::UP;
    w.m_time = 0.0f;
    w.m_hang = true;
    w.m_drawCatch = false;
}

// ---- The frame ----------------------------------------------------------------------------------------------------------

void Cosy::fishFrame( Game &g, float dt, bool action )
{
    WalkFishingS    &w = *m_fish;
    const InputS    &in = g.m_in;
    const FishSpotS &s = w.m_spot;
    const Terrain   &t = g.m_terrain;
    w.m_time += dt;
    w.m_said += dt;
    w.m_beat += dt;
    w.m_mood = 0;
    // Walking there and back: along the planks, else straight over the grass.
    if ( w.m_phase == FishPhaseE::GO || w.m_phase == FishPhaseE::BACK )
    {
        m_speed = approach( m_speed, w.m_way.empty() ? 0.0f : GoSpeed, 6.0f, dt );
        float left = m_speed * dt;
        while ( !w.m_way.empty() && left > 0.0f )
        {
            const Vector3 to = w.m_way.front(), d = { to.x - m_at.x, 0.0f, to.z - m_at.z };
            const float   l = Vector3Length( d );
            if ( l <= std::max( left, 0.02f ) )
            {
                m_at.x = to.x, m_at.z = to.z, left -= l;
                w.m_way.erase( w.m_way.begin() );
                continue;
            }
            const float want = std::atan2( d.x, d.z ), turn = std::remainder( want - m_yaw, 2.0f * Pi );
            m_yaw += clampf( turn, -6.0f * dt, 6.0f * dt );
            // round first, then on (no walking sideways)
            const float go = left * clampf( 1.3f - std::fabs( turn ), 0.15f, 1.0f );
            m_at = m_at + d * ( go / l );
            m_stride += go / 0.72f * 2.0f * Pi;
            left = 0.0f;
        }
        m_at.y = footing( t, s, m_at );
        if ( w.m_way.empty() )
        {
            const float turn = w.m_phase == FishPhaseE::GO ? std::remainder( s.m_yaw - m_yaw, 2.0f * Pi ) : 0.0f;
            m_yaw += clampf( turn, -5.0f * dt, 5.0f * dt );
            if ( std::fabs( turn ) < 0.02f )
            {
                m_speed = 0.0f;
                if ( w.m_phase == FishPhaseE::GO )
                    w.m_phase = FishPhaseE::DOWN, w.m_time = 0.0f;
                else
                {
                    w.m_phase = FishPhaseE::NONE;
                    w.m_asked = { 1e9f, 0.0f, 1e9f };
                    m_walkStep = WalkStepE::WALK;
                    m_stepTime = 0.0f;
                }
            }
        }
        m_camYaw += std::remainder( m_yaw - m_camYaw, 2.0f * Pi ) * ( 1.0f - std::exp( -2.0f * dt ) );
        const bool away =
            !m_demo && ( in.down( ActionE::CLUB_DOWN ) || IsKeyDown( KEY_S ) || in.pressed( ActionE::BACK ) );
        if ( w.m_phase == FishPhaseE::GO && away && w.m_time > 0.4f ) fishStand( g );
        return;
    }
    if ( w.m_phase == FishPhaseE::DOWN || w.m_phase == FishPhaseE::UP )
    {
        const bool down = w.m_phase == FishPhaseE::DOWN;
        w.m_down = clampf( w.m_time / 0.75f, 0.0f, 1.0f );
        if ( !down ) w.m_down = 1.0f - w.m_down;
        m_at = Vector3Lerp( w.m_stand, w.m_feet, smooth01( w.m_down ) );
        m_yaw = s.m_yaw;
        if ( w.m_time >= 0.75f )
        {
            w.m_time = 0.0f;
            if ( down )
                w.m_phase = FishPhaseE::PLAY;
            else
            {
                w.m_phase = FishPhaseE::BACK;
                m_camYaw = m_yaw;
            }
        }
        return;
    }
    // The game.
    m_at = w.m_feet;
    m_yaw = s.m_yaw;
    bool press = action, hold = in.down( ActionE::SWING );
    if ( g.m_touch.enabled() )
    {
        // Touch: the whole screen but the round buttons and "Aufstehen"; down counts at once, held is held.
        const Vector2 p = GetMousePosition();
        bool          free = !CheckCollisionPointRec( p, fishUpButton() );
        for ( const TouchControlS &c : g.m_touch.controls() )
            free = free && !c.holds( p, 1.15f );
        press = IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) && free;
        hold = IsMouseButtonDown( MOUSE_BUTTON_LEFT ) && free;
        if ( IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) && CheckCollisionPointRec( p, fishUpButton() ) &&
             fishMayStand() )
        {
            fishStand( g );
            return;
        }
        press = press || ( in.pressed( ActionE::SWING ) && !IsMouseButtonReleased( MOUSE_BUTTON_LEFT ) &&
                           !hold );   // a key all the same
    }
    if ( m_demo ) fishHands( w.m_game, press, hold );
    if ( const int f = wishedFish(); f >= 0 && w.m_game.m_step == FishStepE::WAIT && w.m_game.m_fish != f )
    {
        // A test run: only this one, true to its measure.
        w.m_game.m_fish = f;
        w.m_game.m_cm = lerpf( fishInfo( f ).m_min, fishInfo( f ).m_max, 0.62f );
        w.m_game.m_biteAt = 1.6f, w.m_game.m_nibble[0] = 0.7f, w.m_game.m_nibble[1] = w.m_game.m_nibble[2] = 0.0f;
    }
    const FishStepE before = w.m_game.m_step;
    const unsigned  ev =
        fishUpdate( w.m_game, w.m_when, m_demo && !wishedPlace() ? nullptr : &g.m_settings, dt, press, hold );
    const FishingS &q = w.m_game;
    auto            ring = [&]( Vector3 at, float size, float life, float wait = 0.0f )
    { w.m_rings.push_back( { { at.x, s.m_level + 0.012f, at.z }, -wait, size, life } ); };
    auto splash = [&]( Vector3 at, float k )
    {
        for ( int i = 0; i < 3; ++i ) ring( at, ( 0.35f + 0.28f * i ) * k + 0.12f, 1.0f + 0.25f * i, 0.13f * i );
        for ( int i = 0; i < static_cast<int>( 6 + 9 * k ); ++i )
        {
            const float a = 2.0f * Pi * i / ( 6 + 9 * k ) + 0.6f * std::sin( i * 7.1f ),
                        v = ( 0.45f + 0.35f * std::fabs( std::sin( i * 3.7f ) ) ) * ( 0.7f + 0.5f * k );
            w.m_drops.push_back(
                { { at.x, s.m_level + 0.02f, at.z },
                  { std::sin( a ) * v * 0.7f, ( 1.3f + 0.9f * std::fabs( std::sin( i * 5.3f ) ) ) * ( 0.7f + 0.4f * k ),
                    std::cos( a ) * v * 0.7f },
                  0.012f + 0.010f * std::fabs( std::sin( i * 2.9f ) ),
                  0.0f } );
        }
    };
    if ( ev & FISH_EV_CAST )
    {
        g.m_settings.count( "fish_casts" );
        g.m_audio.play( SoundE::SWING, 0.35f );
        w.m_drift = 0.0f;
    }
    if ( ev & FISH_EV_SPLASH )
    {
        g.m_audio.play( SoundE::PLOP, 0.55f );
        splash( s.floatAt( q.m_cast ), 0.35f );
    }
    if ( ev & FISH_EV_NIBBLE )
    {
        w.m_beat = 0.0f;
        g.m_audio.play( SoundE::METER, 0.35f );
        g.rumble( 0.22f, 0.09f );
        ring( w.m_float, 0.32f, 0.9f );
    }
    if ( ev & FISH_EV_BITE )
    {
        w.m_beat = 0.0f;
        g.m_audio.play( SoundE::SPLASH, 0.5f );
        g.m_audio.play( SoundE::TOAST, 0.5f );
        g.rumble( 0.85f, 0.4f );
        for ( int i = 0; i < 4; ++i ) ring( w.m_float, 0.75f, 1.3f, 0.16f * i );
        w.m_mood = 2;
    }
    if ( ev & FISH_EV_HOOK )
    {
        g.m_audio.play( SoundE::METER_CONFIRM, 0.8f );
        g.rumble( 0.4f, 0.12f );
        w.m_hook = w.m_float;
    }
    if ( ev & ( FISH_EV_EARLY | FISH_EV_MISS | FISH_EV_SLIP ) )
    {
        w.m_said = 0.0f;
        w.m_saidWhat = static_cast<int>( ev & ( FISH_EV_EARLY | FISH_EV_MISS | FISH_EV_SLIP ) );
        g.m_audio.play( SoundE::PLOP, 0.35f );
        ring( w.m_float, 0.55f, 1.1f );
    }
    if ( ev & FISH_EV_LAND )
    {
        g.m_audio.play( SoundE::SPLASH, 0.7f );
        g.rumble( 0.3f, 0.2f );
        splash( w.m_hook, fishInfo( q.m_fish ).m_find ? 0.6f : clampf( q.m_cm / 60.0f, 0.5f, 1.4f ) );
        w.m_mood = 2;
    }
    if ( ev & FISH_EV_SHOW )
    {
        g.m_audio.play( q.m_new ? SoundE::STING_UNLOCK : q.m_record ? SoundE::JINGLE_PAR : SoundE::TOAST, 0.8f );
        w.m_mood = 1;
    }
    if ( ev & FISH_EV_HOME )
    {
        w.m_drawCatch = false;
        if ( fishInfo( q.m_fish ).m_find )
            g.m_audio.play( SoundE::MINI_RAIL, 0.4f );   // into the bucket
        else
        {
            g.m_audio.play( SoundE::PLOP, 0.9f );
            splash( w.m_catch, clampf( q.m_cm / 60.0f, 0.4f, 1.2f ) );
        }
    }
    if ( before != FishStepE::LAND && q.m_step == FishStepE::LAND ) w.m_drawCatch = true;
    if ( before == FishStepE::CAST && q.m_step == FishStepE::WAIT && !w.m_made[q.m_fish] )
        w.m_fish[q.m_fish] = makeFish( q.m_fish ), w.m_made[q.m_fish] = true;
    if ( !w.m_made[q.m_fish] && q.m_step >= FishStepE::BITE )
        w.m_fish[q.m_fish] = makeFish( q.m_fish ), w.m_made[q.m_fish] = true;
    // Looking round, getting up (not with a catch in the hands).
    if ( !m_demo )
    {
        float turn = ( IsKeyDown( KEY_E ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_Q ) ? 1.0f : 0.0f );
        for ( int pad = 0; pad < 4; ++pad )
            if ( IsGamepadAvailable( pad ) )
            {
                const float rx = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_X );
                if ( std::fabs( rx ) > 0.18f ) turn += rx;
                break;
            }
        if ( IsMouseButtonDown( MOUSE_BUTTON_RIGHT ) ) turn += GetMouseDelta().x * 0.25f;
        w.m_orbit = clampf( w.m_orbit + turn * 0.9f * dt, -1.1f, 1.1f );
        const bool away = in.down( ActionE::CLUB_DOWN ) || in.down( ActionE::CLUB_UP ) || IsKeyDown( KEY_S ) ||
                          IsKeyDown( KEY_W ) || in.pressed( ActionE::BACK );
        if ( away && w.m_time > 0.6f && fishMayStand() ) fishStand( g );
    }
    else if ( q.m_catches >= 2 && q.m_step == FishStepE::READY && q.m_time > 1.0f )
        fishStand( g );
}

bool Cosy::fishMayStand() const
{
    const FishStepE q = m_fish->m_game.m_step;
    return q == FishStepE::READY || q == FishStepE::WAIT || q == FishStepE::BITE || q == FishStepE::REEL;
}

// ---- The figure ---------------------------------------------------------------------------------------------------------

void Cosy::fishPose( Game &g, SwingPoseS &pose, float dt )
{
    WalkFishingS   &w = *m_fish;
    const FishingS &q = w.m_game;
    const float     t = q.m_time;
    if ( w.m_phase == FishPhaseE::GO || w.m_phase == FishPhaseE::BACK )
    {
        pose.m_walk = clampf( m_speed / 1.35f, 0.0f, 1.0f );
        return;
    }
    const FishS &info = fishInfo( q.m_fish );
    FishPoseS    want;   // where the pose goes from here
    want.m_reel = 0.0f;
    float rate = 6.0f;
    if ( w.m_phase == FishPhaseE::PLAY ) switch ( q.m_step )
        {
        case FishStepE::READY:
            want.m_back = 0.20f * q.m_bar;   // the rod sways with the bar
            want.m_tense = 0.35f;
            break;
        case FishStepE::CAST:
        {
            const float u = t / FishRulesS::CastTime;
            want.m_back = ramp( u, 0.0f, 0.34f ) * ( 1.0f - ramp( u, 0.42f, 0.56f ) );
            want.m_out = ramp( u, 0.45f, 0.60f ) * ( 1.0f - ramp( u, 0.80f, 1.0f ) );
            want.m_tense = 0.7f * ( 1.0f - ramp( u, 0.6f, 0.9f ) );
            rate = 26.0f;
            break;
        }
        case FishStepE::WAIT:
            want.m_tense = w.m_beat < 1.4f ? 0.75f : 0.0f;
            want.m_pull = w.m_beat < 1.0f ? 0.10f : 0.0f;
            if ( w.m_said < 1.8f ) want.m_wry = w.m_saidWhat == FISH_EV_MISS ? 1.0f : 0.8f, want.m_tense = 0.0f;
            break;
        case FishStepE::BITE:
            want.m_wow = 1.0f;
            want.m_pull = 0.14f;
            rate = 12.0f;
            break;
        case FishStepE::REEL:
            want.m_tense = 0.85f;
            want.m_pull = ( q.m_hold ? 0.85f : 0.30f ) + 0.08f * std::sin( t * 6.0f ) * info.m_lively;
            want.m_reel = 1.0f;
            rate = 4.5f;
            break;
        case FishStepE::LAND:
        {
            const float u = t / FishRulesS::LandTime;
            want.m_pull = 1.0f - ramp( u, 0.35f, 0.8f );
            want.m_show = u > 0.32f ? 1.0f : 0.0f;
            want.m_wow = 0.9f;
            rate = 9.0f;
            break;
        }
        case FishStepE::SHOW:
            want.m_show = 1.0f;
            if ( info.m_find )
                want.m_wow = t < 0.7f ? 0.9f : 0.0f, want.m_wry = t < 0.7f ? 0.0f : 1.0f;
            else
                want.m_wow = t < 0.6f ? 0.8f : 0.0f, want.m_joy = t < 0.6f ? 0.0f : 1.0f;
            want.m_turn = t < 0.8f ? 0.0f : 24.0f;
            break;
        case FishStepE::RELEASE:
        {
            const float u = t / FishRulesS::GiveTime;
            want.m_show = u < FishRulesS::GiveAt + 0.12f ? 1.0f : 0.0f;
            want.m_give = u < FishRulesS::GiveAt + 0.10f ? ( info.m_find ? 0.35f : 1.0f ) : 0.0f;
            want.m_joy = info.m_find ? 0.0f : 0.95f;
            want.m_wry = info.m_find ? 0.6f : 0.0f;
            rate = 7.0f;
            break;
        }
        }
    FishPoseS &p = w.m_pose;
    auto       ease = [&]( float &v, float to, float r ) { v = approach( v, to, r, dt ); };
    ease( p.m_back, want.m_back, rate );
    ease( p.m_out, want.m_out, rate );
    ease( p.m_pull, want.m_pull, rate );
    ease( p.m_reel, want.m_reel, 8.0f );
    ease( p.m_show, want.m_show, want.m_show < p.m_show ? 4.2f : 5.5f );   // the rod goes into its fork on the way
    ease( p.m_give, want.m_give, 6.5f );
    ease( p.m_turn, want.m_turn, 4.0f );
    ease( p.m_tense, want.m_tense, 7.0f );
    ease( p.m_wow, want.m_wow, 10.0f );
    ease( p.m_joy, want.m_joy, 7.0f );
    ease( p.m_wry, want.m_wry, 7.0f );
    p.m_crank += dt * ( q.m_step == FishStepE::REEL ? ( q.m_hold ? 9.5f : 1.5f ) : 0.0f );
    p.m_on = true;
    p.m_edge = w.m_spot.m_jetty;
    p.m_down = w.m_down;
    p.m_tall = ( w.m_made[q.m_fish] ? w.m_fish[q.m_fish].m_under : 0.15f ) * drawnLength( q.m_fish, q.m_cm ) * 1.9f;
    p.m_take = ramp( w.m_down, 0.45f, 1.0f );
    p.m_span = drawnLength( q.m_fish, q.m_cm ) * ( q.m_fish == static_cast<int>( FishE::GOLF_BALL ) ? 1.6f : 1.0f );
    pose.m_walk = 0.0f;
    // the seat over the feet: on the bank level with the origin, on the jetty the planks
    pose.m_sit = std::max( 0.012f, w.m_spot.m_jetty ? w.m_spot.m_seat.y - m_at.y : 0.0f );
    pose.m_groundL = w.m_groundL * w.m_down;
    pose.m_groundR = w.m_groundR * w.m_down;
    pose.m_fish = p;
    // The eyes: on the float; with a catch in the hands on it, then on whoever looks.
    const Matrix inv = MatrixInvert( walkMatrix( g, m_yaw ) );
    const bool   held = q.m_step == FishStepE::LAND || q.m_step == FishStepE::SHOW || q.m_step == FishStepE::RELEASE;
    Vector3      look = held ? w.m_catch : w.m_float;
    if ( q.m_step == FishStepE::SHOW && t > 0.9f && std::fmod( t, 3.4f ) > 0.9f ) look = g.m_camera.camera().position;
    pose.m_gaze = Vector3Transform( look, inv );
    pose.m_gazeW = w.m_down * ( w.m_said < 0.9f ? 0.3f : 1.0f );
}

Matrix Cosy::walkMatrix( const Game &g, float yaw ) const
{
    const Vector3 f = { std::sin( yaw ), 0.0f, std::cos( yaw ) };
    const Matrix  gm = frameOf( { f.z, 0.0f, -f.x }, { 0.0f, 1.0f, 0.0f }, f, m_at );
    // a left-hander's club (and rod) in the other hand: drawn mirrored
    return g.m_settings.m_leftHanded[0] ? MatrixMultiply( MatrixScale( -1.0f, 1.0f, 1.0f ), gm ) : gm;
}

namespace
{

/** @return the rod resting: its end on the ground beside the seat, the blank over the fork's head, out over the water */
RodFrameS restingRod( const GearS &gear, Vector3 forward )
{
    const Vector3 fork = gear.m_fork + Vector3{ 0.0f, 0.375f, 0.0f },
                  butt = gear.m_butt + Vector3{ 0.0f, 0.065f, 0.0f }, up = { 0.0f, 1.0f, 0.0f };
    RodFrameS r;
    r.m_dir = Vector3Normalize( fork - butt );
    r.m_at = butt + r.m_dir * 0.22f;
    r.m_up = Vector3Normalize( std::fabs( r.m_dir.y ) > 0.985f ? forward * -1.0f
                                                               : up - r.m_dir * Vector3DotProduct( up, r.m_dir ) );
    r.m_bend = { 0.0f, -0.05f, 0.0f };
    return r;
}

/** @brief The rod where the hands hold it, or resting in its fork, or between the two. */
RodFrameS rodFrame( const WalkFishingS &w, const Golfer &golfer, const Matrix &gm )
{
    const Matrix &c = golfer.clubFrame();
    const Vector3 up = { 0.0f, 1.0f, 0.0f };
    RodFrameS     r;
    const Vector3 dir = turnBy( gm, { -c.m4, -c.m5, -c.m6 } );
    r.m_at = Vector3Transform( { c.m12, c.m13, c.m14 }, gm ) + dir * 0.07f;
    r.m_dir = dir;
    const Vector3   F = w.m_spot.forward();
    const RodFrameS q = restingRod( gearAt( *w.m_terrain, w.m_spot, leadSide( w, w.m_spot.m_yaw ) ), F );
    // out of the fork while sitting down, back into it while both hands have the catch
    const float k = std::max( ramp( w.m_pose.m_show, 0.04f, 0.92f ), 1.0f - ramp( w.m_pose.m_take, 0.25f, 1.0f ) );
    r.m_at = Vector3Lerp( r.m_at, q.m_at, k );
    r.m_dir = Vector3Normalize( Vector3Lerp( r.m_dir, q.m_dir, k ) );
    r.m_up = Vector3Normalize( up - r.m_dir * Vector3DotProduct( up, r.m_dir ) );
    if ( std::fabs( r.m_dir.y ) > 0.985f ) r.m_up = Vector3Normalize( F * -1.0f );
    // The bend: towards where the line pulls, a trace of its own weight.
    const Vector3 tip = r.m_at + r.m_dir * RodLength, pull = ( w.m_hang                             ? w.m_float
                                                               : w.m_game.m_step == FishStepE::REEL ? w.m_hook
                                                                                                    : w.m_float ) -
                                                             tip;
    const Vector3 d = Vector3Length( pull ) > 0.01f ? Vector3Normalize( pull ) : Vector3{ 0.0f, -1.0f, 0.0f };
    r.m_bend =
        ( d - r.m_dir * Vector3DotProduct( d, r.m_dir ) ) * ( w.m_bend * 0.85f ) + Vector3{ 0.0f, -0.035f, 0.0f };
    return r;
}

}   // namespace

void Cosy::fishMotion( Game &g, const Matrix &gm, float dt )
{
    WalkFishingS    &w = *m_fish;
    const FishingS  &q = w.m_game;
    const FishSpotS &s = w.m_spot;
    const float      t = q.m_time, now = q.m_clock;
    w.m_terrain = &g.m_terrain;
    // rings and drops
    for ( FishRingS &r : w.m_rings ) r.m_age += dt;
    std::erase_if( w.m_rings, []( const FishRingS &r ) { return r.m_age > r.m_life; } );
    for ( FishDropS &d : w.m_drops ) d.m_age += dt, d.m_vel.y -= 6.5f * dt, d.m_at = d.m_at + d.m_vel * dt;
    std::erase_if( w.m_drops, [&]( const FishDropS &d ) { return d.m_at.y < s.m_level || d.m_age > 1.5f; } );
    if ( w.m_phase != FishPhaseE::PLAY && w.m_phase != FishPhaseE::DOWN && w.m_phase != FishPhaseE::UP ) return;

    // How hard the line pulls.
    float bend = 0.05f;
    if ( w.m_phase == FishPhaseE::PLAY ) switch ( q.m_step )
        {
        case FishStepE::CAST: bend = t < 0.45f * FishRulesS::CastTime ? 0.12f + 0.25f * w.m_pose.m_back : 0.10f; break;
        case FishStepE::WAIT: bend = 0.06f + 0.18f * q.m_dip; break;
        case FishStepE::BITE: bend = 0.34f + 0.05f * std::sin( t * 11.0f ); break;
        case FishStepE::REEL:
            bend =
                ( q.m_hold ? 0.80f : 0.46f ) + 0.07f * std::sin( t * 8.0f ) * ( 0.3f + fishInfo( q.m_fish ).m_lively );
            break;
        case FishStepE::LAND: bend = 0.5f * ( 1.0f - ramp( t, 0.2f, 0.6f ) ); break;
        default: break;
        }
    w.m_bend = approach( w.m_bend, bend, q.m_step == FishStepE::BITE ? 14.0f : 7.0f, dt );
    const Vector3 tip = rodFrame( w, g.m_golfer, gm ).at( RodLength );

    // The float: hanging from the tip like a pendulum, flying, on the water, with the catch.
    const Vector3 F = s.forward(), S = leadSide( w, s.m_yaw );
    const bool    playing = w.m_phase == FishPhaseE::PLAY;
    const float   fly = FishRulesS::CastTime * FishRulesS::CastFly;
    const bool    hang = !playing || q.m_step == FishStepE::READY || q.m_step >= FishStepE::LAND ||
                      ( q.m_step == FishStepE::CAST && t < fly );
    if ( hang && !w.m_hang ) w.m_floatVel = { 0.0f, 1.2f, 0.0f };
    if ( hang )
    {
        const float line = q.m_step == FishStepE::CAST ? 0.42f : HangLine;
        const int   steps = std::max( 1, static_cast<int>( std::ceil( dt / 0.006f ) ) );
        const float h = dt / static_cast<float>( steps );
        for ( int i = 0; i < steps; ++i )
        {
            w.m_floatVel.y -= 9.0f * h;
            w.m_floatVel = w.m_floatVel * std::exp( -1.4f * h );
            Vector3       p = w.m_float + w.m_floatVel * h;
            const Vector3 d = p - tip;
            const float   l = Vector3Length( d );
            if ( l > line )
            {
                const Vector3 n = d / l;
                p = tip + n * approach( l, line, 30.0f, h );
                const float v = Vector3DotProduct( w.m_floatVel, n );
                if ( v > 0.0f ) w.m_floatVel = w.m_floatVel - n * v;
            }
            w.m_float = p;
        }
        if ( Vector3Distance( w.m_float, tip ) > 3.0f && dt > 0.0f && q.m_step != FishStepE::LAND )
            w.m_float = tip + Vector3{ 0.0f, -line, 0.0f }, w.m_floatVel = {};
        const float floor = std::max( s.m_level, g.m_terrain.heightAt( w.m_float.x, w.m_float.z ) ) + 0.10f;
        if ( w.m_float.y < floor ) w.m_float.y = floor, w.m_floatVel.y = std::max( 0.0f, w.m_floatVel.y );
    }
    else if ( q.m_step == FishStepE::CAST )
    {
        if ( w.m_hang ) w.m_flyFrom = w.m_float;
        const float   u = clampf( ( t - fly ) / ( FishRulesS::CastTime - fly ), 0.0f, 1.0f );
        const Vector3 to = s.floatAt( q.m_cast );
        w.m_float = Vector3Lerp( w.m_flyFrom, to, u );
        w.m_float.y += 0.85f * 4.0f * u * ( 1.0f - u ) * ( 1.0f - 0.25f * u );
    }
    else
    {
        // On the water: it bobs, a current takes it a little way down, a bite takes it under.
        const Vector2 flow = g.m_terrain.flowAt( w.m_float.x, w.m_float.z );
        const float   k = std::hypot( flow.x, flow.y );
        w.m_drift = approach( w.m_drift, k > 0.05f ? 0.55f : 0.0f, 0.25f, dt );
        const Vector3 rest = s.floatAt( q.m_cast ) +
                             ( k > 0.05f ? Vector3{ flow.x / k, 0.0f, flow.y / k } * w.m_drift : Vector3{ 0, 0, 0 } );
        const float sea = s.m_water == WATER_SEA ? 1.9f : s.m_water == WATER_POND ? 0.8f : 1.2f;
        if ( q.m_step == FishStepE::REEL )
        {
            // In towards the bank with a swerve to the left and the right; the float cuts through the water ahead of it.
            const Vector3 home = s.m_seat + F * ( s.m_jetty ? 0.85f : std::max( 1.15f, s.m_near - 0.75f ) );
            const float   u = smooth01( q.m_home ) * 0.35f + q.m_home * 0.65f, lively = fishInfo( q.m_fish ).m_lively;
            Vector3       p =
                Vector3Lerp( rest, home, u ) +
                S * ( ( 0.10f + 0.55f * lively ) * std::sin( t * ( 1.3f + 0.7f * lively ) ) * ( 1.0f - u * 0.7f ) );
            p.y = s.m_level - lerpf( 0.42f, 0.10f, u );
            w.m_hook = Vector3Lerp( w.m_hook, p, 1.0f - std::exp( -6.0f * dt ) );
            const Vector3 to = Vector3Normalize( tip - w.m_hook );
            w.m_float = Vector3Lerp(
                w.m_float, w.m_hook + to * ( ( s.m_level + 0.02f - w.m_hook.y ) / std::max( 0.25f, to.y ) + 0.02f ),
                1.0f - std::exp( -9.0f * dt ) );
            w.m_float.y = std::min( w.m_float.y, s.m_level + 0.05f );
            if ( dt > 0.0f && std::fmod( t, 0.34f ) < dt )
                w.m_rings.push_back( { { w.m_float.x, s.m_level + 0.012f, w.m_float.z }, 0.0f, 0.42f, 1.0f } );
        }
        else
        {
            const float bob = 0.010f * sea * std::sin( now * 1.9f ) + 0.006f * sea * std::sin( now * 3.1f + 1.0f );
            w.m_float = Vector3Lerp( w.m_float, rest, 1.0f - std::exp( -5.0f * dt ) );
            w.m_float.x += 0.012f * std::sin( now * 0.8f ) * dt, w.m_float.z += 0.012f * std::cos( now * 0.7f ) * dt;
            w.m_float.y = s.m_level + bob - 0.26f * q.m_dip;
        }
    }
    w.m_hang = hang;

    // The catch: out of the water on the line, into the hands, held, let go.
    const Vector3 pl = Vector3Transform( g.m_golfer.palm( true ), gm ),
                  pr = Vector3Transform( g.m_golfer.palm( false ), gm );
    const int     f = q.m_fish;
    const float   len = drawnLength( f, q.m_cm );
    const Vector3 inHands = ( pl + pr ) * 0.5f + Vector3{
        0.0f, ( w.m_made[f] ? w.m_fish[f].m_under : 0.15f ) * len * ( fishInfo( f ).m_find ? 1.0f : 0.78f ), 0.0f
    };   // (a body is slimmer where the hands are)
    if ( q.m_step == FishStepE::LAND )
    {
        const float u = t / FishRulesS::LandTime;
        w.m_catch = Vector3Lerp( w.m_hook, inHands, ramp( u, 0.10f, 0.86f ) ) +
                    Vector3{ 0.0f, 0.42f * std::sin( Pi * ramp( u, 0.0f, 0.9f ) ), 0.0f };
        if ( dt > 0.0f && u > 0.08f && std::fmod( t, 0.05f ) < dt )
            w.m_drops.push_back( { w.m_catch - Vector3{ 0.0f, 0.4f * len, 0.0f },
                                   { 0.15f * std::sin( t * 90.0f ), 0.0f, 0.15f * std::cos( t * 70.0f ) },
                                   0.012f,
                                   0.0f } );
    }
    else if ( q.m_step == FishStepE::SHOW )
        w.m_catch = inHands;
    else if ( q.m_step == FishStepE::RELEASE )
    {
        const float at = FishRulesS::GiveTime * FishRulesS::GiveAt;
        if ( t < at )
            w.m_catch = inHands, w.m_flyFrom = inHands;
        else
        {
            // A little leap out of the hands: a fish into the water, a find into the bucket.
            const float   u = clampf( ( t - at ) / 0.34f, 0.0f, 1.0f );
            const Vector3 to = fishInfo( f ).m_find
                                   ? bucketAt( g ) + Vector3{ 0.0f, 0.16f, 0.0f }
                                   : s.m_seat + F * ( s.m_jetty ? 0.95f : std::max( 1.25f, s.m_near - 0.55f ) ) +
                                         Vector3{ 0.0f, s.m_level - 0.06f - s.m_seat.y, 0.0f };
            w.m_catch = Vector3Lerp( w.m_flyFrom, to, u ) + Vector3{ 0.0f, 0.75f * u * ( 1.0f - u ), 0.0f };
        }
    }
}

Vector3 Cosy::bucketAt( const Game &g ) const
{
    return gearAt( g.m_terrain, m_fish->m_spot, leadSide( *m_fish, m_fish->m_spot.m_yaw ) ).m_bucket;
}

// ---- The companion, the camera ------------------------------------------------------------------------------------------

void Cosy::fishCompanion( const Game &g, CompanionFrameS &f )
{
    if ( !m_fish || !fishSits() ) return;
    const WalkFishingS &w = *m_fish;
    const FishSpotS    &s = w.m_spot;
    const Vector3 F = s.forward(), T = leadSide( w, s.m_yaw ) * -1.0f;   // the trail side: clear of the rod's swing
    f.m_sitBy = w.m_phase == FishPhaseE::DOWN || w.m_phase == FishPhaseE::PLAY ||
                ( w.m_phase == FishPhaseE::GO && !s.m_jetty ) || ( w.m_phase == FishPhaseE::GO && w.m_way.size() < 2 );
    f.m_deck = s.m_jetty;
    if ( s.m_jetty )
    {
        f.m_deckA = s.m_from + Vector3{ 0.0f, s.m_seat.y - s.m_from.y, 0.0f };
        f.m_deckB = { s.m_from.x + F.x * 4.95f, s.m_seat.y, s.m_from.z + F.z * 4.95f };
    }
    f.m_sitAt = fishPetSeat( g.m_terrain, s, T );
    const FishStepE q = w.m_game.m_step;
    f.m_sitLook = q == FishStepE::LAND || q == FishStepE::SHOW || q == FishStepE::RELEASE ? w.m_catch : w.m_float;
    f.m_sitCue = s.m_jetty && w.m_mood == 1 ? 2 : w.m_mood;   // no spinning about on the narrow planks
}

void Cosy::fishCamera( const Game &g, CamInputS &ci ) const
{
    const WalkFishingS &w = *m_fish;
    if ( w.m_phase == FishPhaseE::GO || w.m_phase == FishPhaseE::BACK ) return;   // the walk's own
    const FishSpotS &s = w.m_spot;
    const FishingS  &q = w.m_game;
    const Vector3    F = s.forward(), S = leadSide( w, s.m_yaw );
    const Vector3    base = { s.m_seat.x, s.m_seat.y, s.m_seat.z };
    auto             place = [&]( float side, float ahead, float up )
    { return base + S * side + F * ahead + Vector3{ 0.0f, up, 0.0f }; };
    // Waiting: from behind over the lead shoulder, the figure on one side, the float out there on the other. With a
    // catch: from the front over the water, the face and the catch.
    Vector3 pos = place( 1.55f, -2.10f, 1.42f ), target = place( -0.15f, 1.9f, 0.10f );
    ci.m_freeFov = 46.0f;
    ci.m_freeRate = 2.6f;
    const bool held = w.m_phase == FishPhaseE::PLAY &&
                      ( ( q.m_step == FishStepE::LAND && q.m_time > 0.35f ) || q.m_step == FishStepE::SHOW ||
                        ( q.m_step == FishStepE::RELEASE && q.m_time < 1.45f ) );
    if ( held )
    {
        pos = place( 1.20f, 2.05f, 0.95f );
        target = place( -0.12f, 0.15f, 0.55f );
        ci.m_freeFov = 40.0f;
        ci.m_freeRate = 4.0f;
    }
    if ( const float o = w.m_orbit; std::fabs( o ) > 0.001f )
    {
        const Vector3 d = pos - base;
        pos =
            base + Vector3{ d.x * std::cos( o ) + d.z * std::sin( o ), d.y, d.z * std::cos( o ) - d.x * std::sin( o ) };
    }
    static const char *close = std::getenv( "EVERGREEN_FISH_CAM" );
    if ( close )
    {
        const std::string c = close;
        ci.m_freeRate = 0.0f;
        ci.m_freeFov = 40.0f;
        if ( c == "side" ) pos = place( 2.5f, 0.35f, 0.75f ), target = place( 0.0f, 0.35f, 0.48f );
        if ( c == "far" ) pos = place( -2.5f, 0.35f, 0.75f ), target = place( 0.0f, 0.35f, 0.48f );
        if ( c == "front" ) pos = place( 0.9f, 2.2f, 0.8f ), target = place( 0.0f, 0.1f, 0.5f );
        if ( c == "back" ) pos = place( 0.7f, -2.3f, 1.2f ), target = place( 0.0f, 0.3f, 0.5f );
        if ( c == "hands" ) pos = place( 0.75f, 1.05f, 0.75f ), target = place( 0.05f, 0.12f, 0.46f );
        if ( c == "float" )
            pos = Vector3{ w.m_float.x, s.m_level, w.m_float.z } - F * 1.1f + S * 0.5f + Vector3{ 0.0f, 0.45f, 0.0f },
            target = { w.m_float.x, s.m_level + 0.03f, w.m_float.z };
    }
    pos.y = std::max( { pos.y, s.m_level + 0.35f, g.m_terrain.heightAt( pos.x, pos.z ) + 0.35f } );
    ci.m_freePos = pos;
    ci.m_freeTarget = target;
}

// ---- Drawing --------------------------------------------------------------------------------------------------------------

void Cosy::fishDraw( Game &g, const Camera3D &cam, const Matrix &gm )
{
    if ( !m_fish || !m_fish->m_tackleMade ) return;
    WalkFishingS   &w = *m_fish;
    Renderer       &r = g.m_renderer;
    const TackleS  &k = w.m_tackle;
    const FishingS &q = w.m_game;
    ToonList        list;
    w.m_left = g.m_settings.m_leftHanded[0];
    const bool sat = fishSits();
    const bool here = sat && w.m_phase != FishPhaseE::NONE;
    const bool rodOut = here && w.m_phase != FishPhaseE::GO && w.m_phase != FishPhaseE::BACK;
    // The rod: the cork, the reel under it with its turning crank, the blank in pieces along its bend, thinner towards
    // the tip.
    auto rodDraw = [&]( const RodFrameS &rod, int pieces )
    {
        list.add( k.m_grip, alongY( rod.m_dir, rod.m_up, rod.m_at ), 0, 0.004f );
        const Vector3 reelAt = rod.m_at + rod.m_dir * 0.075f - rod.m_up * 0.060f,
                      x = Vector3CrossProduct( rod.m_dir, rod.m_up );
        const Matrix reel = frameOf( x, rod.m_dir, rod.m_up, reelAt );
        list.add( k.m_reel, reel, 0, 0.0035f );
        list.add( k.m_crank,
                  MatrixMultiply( MatrixRotateX( w.m_pose.m_crank ),
                                  w.m_left ? frameOf( x * -1.0f, rod.m_dir * -1.0f, rod.m_up, reelAt ) : reel ),
                  0, 0.003f );
        Vector3 a = rod.at( 0.08f );
        for ( int i = 0; i < pieces; ++i )
        {
            const Vector3 e = rod.at( lerpf( 0.08f, RodLength, static_cast<float>( i + 1 ) / pieces ) ), d = e - a;
            const float   l = Vector3Length( d ),
                        th = lerpf( 0.0105f, 0.0036f, std::pow( static_cast<float>( i ) / pieces, 0.8f ) );
            list.add(
                k.m_segment,
                MatrixMultiply( MatrixScale( th, l * 1.02f, th ), alongY( d / std::max( l, 1e-4f ), rod.m_up, a ) ), 0,
                0.0038f );
            a = e;
        }
    };
    auto gear = [&]( const GearS &q2, const FishSpotS &s, bool fork, bool rod )
    {
        list.add( k.m_bucket,
                  MatrixMultiply( MatrixRotateY( s.m_yaw + 2.6f ),
                                  MatrixTranslate( q2.m_bucket.x, q2.m_bucket.y, q2.m_bucket.z ) ),
                  0, 0.006f );
        if ( fork )
            list.add(
                k.m_fork,
                MatrixMultiply( MatrixRotateY( s.m_yaw ), MatrixTranslate( q2.m_fork.x, q2.m_fork.y, q2.m_fork.z ) ), 0,
                0.004f );
        if ( fork && rod ) rodDraw( restingRod( q2, s.forward() ), 4 );
    };
    // The marked places: a bucket and the fork, waiting (near ones only; the one in use is drawn with its rod).
    for ( const FishSpotS &s : w.m_places )
    {
        const float d = Vector3Distance( cam.position, s.m_seat );
        if ( d > 90.0f || ( here && Vector3Distance( s.m_from, w.m_spot.m_from ) < 0.5f ) ) continue;
        const Vector3 S = leadSide( w, s.m_yaw );
        gear( gearAt( g.m_terrain, fishSeated( s, S ), S ), s, d < 40.0f, true );
    }
    if ( here )
    {
        gear( gearAt( g.m_terrain, w.m_spot, leadSide( w, w.m_spot.m_yaw ) ), w.m_spot, true, !rodOut );
    }
    if ( rodOut )
    {
        const RodFrameS rod = rodFrame( w, g.m_golfer, gm );
        rodDraw( rod, 9 );
        // The line: never thinner than a hair on the screen.
        const Vector3 tip = rod.at( RodLength );
        auto          line = [&]( Vector3 p0, Vector3 p1, float sag, int n )
        {
            Vector3 p = p0;
            for ( int i = 1; i <= n; ++i )
            {
                const float   u = static_cast<float>( i ) / n;
                const Vector3 e = Vector3Lerp( p0, p1, u ) + Vector3{ 0.0f, -sag * 4.0f * u * ( 1.0f - u ), 0.0f },
                              d = e - p;
                const float l = Vector3Length( d ),
                            th = std::max( 0.0016f, Vector3Distance( cam.position, e ) * 0.00052f );
                if ( l > 1e-4f )
                    list.add( k.m_line,
                              MatrixMultiply( MatrixScale( th, l, th ), alongY( d / l, { 0.13f, 0.21f, 0.97f }, p ) ),
                              0, 0.0f );
                p = e;
            }
        };
        const bool  lineOut = w.m_pose.m_take > 0.85f;   // the line and the float once the rod is in the hands
        const bool  under = !w.m_hang && q.m_step == FishStepE::REEL;
        const bool  carrying = w.m_drawCatch && q.m_step == FishStepE::LAND && q.m_time < 0.55f * FishRulesS::LandTime;
        const float far = Vector3Distance( cam.position, w.m_float ),
                    big = clampf( far / 3.6f, 1.0f, 1.9f );   // larger with distance: it must be read
        const Vector3 eye = w.m_float + Vector3{ 0.0f, 0.05f * big, 0.0f };
        if ( carrying )
            line( tip, w.m_catch, 0.0f, 3 );
        else if ( lineOut )
            line( tip, eye,
                  w.m_hang                      ? 0.0f
                  : under                       ? 0.02f
                  : q.m_step == FishStepE::CAST ? 0.10f
                                                : 0.22f * ( 1.0f - 0.8f * q.m_dip ),
                  w.m_hang ? 3 : 12 );
        if ( !carrying && lineOut )
        {
            // The float: upright on the water, leaning with the line while it is drawn in, swinging with it in the air.
            Vector3 up = w.m_hang ? Vector3Normalize( tip - w.m_float )
                                  : Vector3Normalize( Vector3{ 0.10f * std::sin( q.m_clock * 1.3f ), 1.0f,
                                                               0.10f * std::cos( q.m_clock * 1.7f ) } );
            if ( under ) up = Vector3Normalize( Vector3Lerp( up, Vector3Normalize( tip - w.m_float ), 0.65f ) );
            if ( w.m_hang && Vector3Length( tip - w.m_float ) < 0.02f ) up = { 0.0f, 1.0f, 0.0f };
            const float sz = w.m_hang ? 0.9f : big;
            list.add( k.m_float,
                      MatrixMultiply( MatrixScale( sz, sz, sz ), alongY( up, { 0.0f, 0.0f, 1.0f }, w.m_float ) ), 0,
                      0.0035f );
        }
        if ( under ) line( w.m_float, w.m_hook, 0.0f, 2 );
        // The catch.
        const int   f = q.m_fish;
        const float len = drawnLength( f, q.m_cm );
        if ( w.m_made[f] && ( w.m_drawCatch || under ) )
        {
            const bool    find = fishInfo( f ).m_find;
            const Vector3 S = turnBy( gm, { 1.0f, 0.0f, 0.0f } ), F = w.m_spot.forward();   // the figure's lead side
            // Lying across the hands, its head to the lead side, its flank to the front; a calm wriggle.
            const float wag =
                find ? 0.0f
                     : 0.10f * std::sin( q.m_clock * 9.0f ) *
                           ( 0.25f + 0.75f * std::pow( 0.5f + 0.5f * std::sin( q.m_clock * 1.7f ), 3.0f ) );
            Vector3 z = Vector3Normalize( S + F * wag + Vector3{ 0.0f, 0.06f * std::sin( q.m_clock * 2.2f ), 0.0f } ),
                    y = { 0.0f, 1.0f, 0.0f }, at = w.m_catch;
            if ( f == static_cast<int>( FishE::FLOUNDER ) )
                y = Vector3Normalize( Vector3{ 0.0f, 0.62f, 0.0f } + F * 0.78f );   // its upper side shown
            if ( q.m_step == FishStepE::LAND )
            {
                // on the line head up, then over into the hands
                const float   v = ramp( q.m_time / FishRulesS::LandTime, 0.38f, 0.90f );
                const Vector3 hz =
                    Vector3Normalize( Vector3{ 0.0f, 1.0f, 0.0f } + S * 0.12f * std::sin( q.m_clock * 13.0f ) );
                z = Vector3Normalize( Vector3Lerp( hz, z, v ) );
                y = Vector3Normalize( Vector3Lerp( F, y, v ) );
                at = at - Vector3{ 0.0f, 0.42f * len * ( 1.0f - v ), 0.0f };
            }
            if ( q.m_step == FishStepE::RELEASE && q.m_time > FishRulesS::GiveTime * FishRulesS::GiveAt )
            {
                const float v = clampf( ( q.m_time - FishRulesS::GiveTime * FishRulesS::GiveAt ) / 0.34f, 0.0f, 1.0f );
                if ( !find )
                    z = Vector3Normalize(
                        Vector3Lerp( z, Vector3Normalize( F * 0.75f + Vector3{ 0.0f, 0.75f - 1.9f * v, 0.0f } ),
                                     std::min( 1.0f, v * 2.2f ) ) );
            }
            if ( under )
            {
                // seen through the water, on its way in
                Vector3 to = Vector3Normalize( w.m_float - w.m_hook + Vector3{ 0.0f, 0.02f, 0.0f } );
                to.y *= 0.4f;
                z = Vector3Normalize( to + S * 0.35f * std::sin( q.m_clock * 10.0f ) );
                at = w.m_hook - z * ( 0.45f * len );
                y = { 0.0f, 1.0f, 0.0f };
            }
            const Vector3 xa = Vector3Normalize( Vector3CrossProduct( y, z ) );
            const Matrix  m =
                MatrixMultiply( MatrixScale( len, len, len ), frameOf( xa, Vector3CrossProduct( z, xa ), z, at ) );
            list.add( w.m_fish[f].m_body, m, 0, 0.0042f );
            if ( w.m_fish[f].m_eyes.vertexCount > 0 ) list.add( w.m_fish[f].m_eyes, m, 1, 0.0f );
        }
    }
    list.flush( r );
    // The rings and the drops go over the water: after it.
    if ( r.inShadowPass() ) return;
    m_afterWater = [this, &r]()
    {
        if ( !m_fish ) return;
        const WalkFishingS &f = *m_fish;
        for ( const FishRingS &q2 : f.m_rings )
        {
            if ( q2.m_age <= 0.0f ) continue;
            const float u = q2.m_age / q2.m_life,
                        rr = q2.m_size * ( 0.12f + 0.88f * ( 1.0f - ( 1.0f - u ) * ( 1.0f - u ) ) );
            r.draw(
                f.m_tackle.m_ring, LitModeE::UNLIT,
                MatrixMultiply( MatrixScale( rr, 1.0f, rr ), MatrixTranslate( q2.m_at.x, q2.m_at.y, q2.m_at.z ) ),
                { 255, 255, 255, static_cast<unsigned char>( 190.0f * ( 1.0f - u ) * std::min( 1.0f, u * 10.0f ) ) } );
        }
        for ( const FishDropS &d : f.m_drops )
            r.draw( f.m_tackle.m_drop, LitModeE::UNLIT,
                    MatrixMultiply( MatrixScale( d.m_r, d.m_r * 1.25f, d.m_r ),
                                    MatrixTranslate( d.m_at.x, d.m_at.y, d.m_at.z ) ),
                    { 236, 248, 255, 225 } );
    };
}

// ---- The panels -------------------------------------------------------------------------------------------------------------

Rectangle Cosy::fishUpButton() const
{
    const SafeAreaS safe = safeArea();
    return { Ui::viewW() * 0.5f - S( 110 ) + safe.m_left, S( 18 ) + safe.m_top, S( 220 ), S( 52 ) };
}

bool Cosy::fishHud( Game &g )
{
    if ( !m_fish ) return false;
    WalkFishingS   &w = *m_fish;
    const Ui       &ui = g.m_ui;
    const float     W = Ui::viewW(), H = Ui::viewH();
    const bool      pad = g.m_in.m_gamepad, touch = g.m_touch.enabled();
    const Camera3D  cam = g.m_camera.camera();
    const SafeAreaS safe = safeArea();
    // The slim display's glass or the detailed one's paper.
    const hud::PanelLookS look = hud::panelLook( g.m_settings );
    const Color           ink = look.m_ink, soft = look.m_soft, good = look.m_good;
    const Color           blue = look.m_glass ? Color{ 132, 196, 240, 255 } : Color{ 72, 134, 186, 255 };
    if ( m_walkStep != WalkStepE::FISH )
    {
        // Walking: a fishing place is near: an arrow to it, how far (in reach the action's own line says it).
        if ( m_walkStep != WalkStepE::WALK || w.m_near ) return false;
        const FishSpotS *best = nullptr;
        float            d = HintReach;
        for ( const FishSpotS &s : w.m_places )
            if ( const float q = Vector2Distance( { s.m_from.x, s.m_from.z }, { m_at.x, m_at.z } ); q < d )
                d = q, best = &s;
        if ( !best ) return false;
        const std::string t =
            TextFormat( L( "Angelplatz in %d m", "Fishing place in %d m" ), static_cast<int>( std::lround( d ) ) );
        const float tw = ui.width( t, S( 20 ) ), x = W * 0.5f - tw * 0.5f - S( 34 ), y = H - S( 152 );
        look.panel( ui, { x, y, tw + S( 84 ), S( 38 ) } );
        drawFishIcon( { x + S( 24 ), y + S( 19 ) }, S( 13 ), blue );
        ui.text( t, x + S( 44 ), y + S( 8 ), S( 20 ), ink, AlignE::LEFT, false );
        // the arrow turns with the camera
        const Vector3 C =
            Vector3Normalize( Vector3{ cam.target.x - cam.position.x, 0.0f, cam.target.z - cam.position.z } );
        const float   a = std::atan2( best->m_from.x - m_at.x, best->m_from.z - m_at.z ) - std::atan2( C.x, C.z );
        const Vector2 c = { x + tw + S( 64 ), y + S( 19 ) }, u = { -std::sin( a ), -std::cos( a ) }, v = { -u.y, u.x };
        DrawTriangle( c + u * S( 11 ), c - u * S( 7 ) - v * S( 8 ), c - u * S( 7 ) + v * S( 8 ),
                      blue );
        return false;
    }
    if ( std::getenv( "EVERGREEN_FISH_CAM" ) ) return true;   // the close-ups of a test run: the picture alone
    const FishingS &q = w.m_game;
    const bool      play = w.m_phase == FishPhaseE::PLAY;
    // The place: which water, how many of the page are found, what may bite here now.
    {
        const char                               *water = w.m_when.m_water == WATER_SEA ? L( "Am Meer", "By the sea" )
                                                          : w.m_when.m_water == WATER_RIVER ? L( "Am Fluss", "By the river" )
                                                          : w.m_when.m_water == WATER_BROOK ? L( "Am Bach", "By the brook" )
                                                                                            : L( "Am Teich", "By the pond" );
        std::vector<std::pair<std::string, bool>> list;
        for ( int f = 0; f < FishCount; ++f )
            if ( fishBites( f, w.m_when ) )
            {
                const bool known = g.m_settings.m_discovered.count( std::string( "fish:" ) + fishInfo( f ).m_id ) > 0;
                list.push_back( { known ? std::string( fishName( f ) ) : std::string( "???" ), known } );
            }
        const Rectangle p = look.m_glass ? fishSlim( g, water, list ) : Rectangle{ S( 20 ), S( 18 ), S( 250 ), S( 78 ) + S( 24 ) * static_cast<float>( list.size() ) };
        if ( !look.m_glass )
        {
            ui.panel( p, Paper );
            ui.text( water, p.x + S( 16 ), p.y + S( 8 ), S( 26 ), ink, AlignE::LEFT, false );
            ui.text( TextFormat( L( "Am Wasser: %d von %d", "By the water: %d of %d" ), fishFound( g.m_settings ),
                                 FishCount ),
                     p.x + S( 16 ), p.y + S( 42 ), S( 18 ), good, AlignE::LEFT, false );
        }
        for ( size_t i = 0; i < list.size(); ++i )
        {
            const float y = p.y + ( look.m_glass ? S( 9 ) + S( 26 ) * static_cast<float>( i ) : S( 70 ) + S( 24 ) * static_cast<float>( i ) );
            drawFishIcon( { p.x + S( 26 ), y + S( 10 ) }, S( 9 ),
                          list[i].second ? blue : Color{ 190, 180, 166, 255 } );
            ui.text( list[i].first, p.x + S( 44 ), y, S( 18 ), list[i].second ? ink : soft, AlignE::LEFT, false );
        }
    }
    const char *key = touch ? L( "Tippen", "Tap" ) : pad ? "A" : L( "Leertaste", "Space" );
    std::string act, hint;
    const float cx = W * 0.5f, by = H - S( 196 );
    // The sign over the float: a small one for a twitch ("noch warten"), a big one for the bite. Words and shape, not
    // colour or sound alone.
    if ( play && ( q.m_step == FishStepE::BITE || ( q.m_step == FishStepE::WAIT && w.m_beat < 0.9f ) ) )
    {
        Vector2 p = GetWorldToScreen( { w.m_float.x, w.m_spot.m_level + 0.30f, w.m_float.z }, cam );
        p.x = clampf( p.x - safe.m_left, S( 80 ), W - S( 80 ) ),
        p.y = clampf( p.y - safe.m_top, S( 110 ), H - S( 260 ) );
        if ( q.m_step == FishStepE::BITE )
        {
            const float pop = 1.0f + 0.35f * std::exp( -q.m_time * 7.0f ) + 0.05f * std::sin( q.m_time * 12.0f ),
                        r = S( 40 ) * pop;
            const Vector2 c = { p.x, p.y - S( 44 ) };
            DrawTriangle( { c.x - r * 0.35f, c.y + r * 0.85f }, { c.x, c.y + r * 1.45f },
                          { c.x + r * 0.35f, c.y + r * 0.85f }, Ink );
            DrawCircleV( c, r + S( 5 ), Ink );
            DrawCircleV( c, r, Sun );
            DrawRectangleRounded( { c.x - r * 0.13f, c.y - r * 0.62f, r * 0.26f, r * 0.78f }, 0.8f, 6, Ink );
            DrawCircleV( { c.x, c.y + r * 0.46f }, r * 0.16f, Ink );
        }
        else
        {
            const float   a = clampf( std::min( w.m_beat / 0.08f, ( 0.9f - w.m_beat ) / 0.25f ), 0.0f, 1.0f );
            const Vector2 c = { p.x, p.y - S( 26 ) };
            DrawCircleV( c, S( 21 ), Fade( Ink, a * 0.85f ) );
            DrawCircleV( c, S( 18 ), Fade( White, a ) );
            for ( int i = -1; i <= 1; ++i ) DrawCircleV( { c.x + S( 9 ) * i, c.y }, S( 3 ), Fade( Ink, a ) );
        }
    }
    if ( play ) switch ( q.m_step )
        {
        case FishStepE::READY:
        {
            // The cast's bar: near on the left, far on the right, the middle marked as the good place.
            const Rectangle b = { cx - S( 220 ), by + S( 26 ), S( 440 ), S( 26 ) };
            look.panel( ui, { b.x - S( 20 ), by - S( 8 ), b.width + S( 40 ), S( 74 ) } );
            ui.text( L( "nah", "near" ), b.x, by - S( 1 ), S( 18 ), soft, AlignE::LEFT, false );
            ui.text( L( "gut", "good" ), cx, by - S( 1 ), S( 18 ), ink, AlignE::CENTER, false );
            ui.text( L( "weit", "far" ), b.x + b.width, by - S( 1 ), S( 18 ), soft, AlignE::RIGHT, false );
            DrawRectangleRounded( b, 1.0f, 10, look.m_glass ? Color{ 255, 255, 255, 46 } : Color{ 206, 226, 238, 255 } );
            DrawRectangleRounded( { cx - S( 48 ), b.y, S( 96 ), b.height }, 0.5f, 8, { 150, 206, 150, 255 } );
            for ( float x : { -48.0f, 48.0f } )
                DrawRectangleRec( { cx + S( x ) - S( 1.5f ), b.y - S( 3 ), S( 3 ), b.height + S( 6 ) }, ink );
            drawFloatIcon( { b.x + S( 12 ) + ( b.width - S( 24 ) ) * q.m_bar, b.y + b.height * 0.5f }, S( 19 ) );
            act = std::string( key ) + ": " + L( "auswerfen", "cast" );
            break;
        }
        case FishStepE::CAST: act = L( "Hui …", "Whoosh …" ); break;
        case FishStepE::WAIT:
            act = w.m_said < 2.2f ? ( w.m_saidWhat == FISH_EV_MISS
                                          ? L( "Weg war er. Er kommt wieder.", "It let go. It will be back." )
                                          : L( "Zu früh – nur ein Zupfen. Noch warten.",
                                               "Too early – only a nibble. Wait a little." ) )
                  : w.m_beat < 1.2f
                      ? L( "Es zupft … noch warten", "A nibble … wait" )
                      : L( "Warten, bis der Schwimmer ganz abtaucht", "Wait until the float goes right under" );
            break;
        case FishStepE::BITE:
            act = touch ? L( "Jetzt tippen!", "Tap now!" )
                  : pad ? L( "Jetzt! A drücken", "Now! Press A" )
                        : L( "Jetzt! Leertaste drücken", "Now! Press Space" );
            break;
        case FishStepE::REEL:
        {
            // The line's pull: the pointer rises while held; the comfortable stretch is hatched, not only green.
            const Rectangle b = { cx - S( 220 ), by + S( 8 ), S( 440 ), S( 30 ) };
            look.panel( ui, { b.x - S( 20 ), by - S( 14 ), b.width + S( 40 ), S( 92 ) } );
            DrawRectangleRounded( b, 1.0f, 10, look.m_glass ? Color{ 255, 255, 255, 46 } : Color{ 226, 218, 204, 255 } );
            const float zx0 = b.x + b.width * clampf( q.m_zone - FishRulesS::ZoneHalf, 0.0f, 1.0f ),
                        zx1 = b.x + b.width * clampf( q.m_zone + FishRulesS::ZoneHalf, 0.0f, 1.0f );
            DrawRectangleRounded( { zx0, b.y, zx1 - zx0, b.height }, 0.6f, 8,
                                  q.m_inside ? Color{ 132, 200, 124, 255 } : Color{ 176, 208, 164, 255 } );
            for ( float x = zx0 + S( 12 ); x < zx1 - S( 10 ); x += S( 14 ) )
                DrawLineEx( { x - S( 4 ), b.y + b.height - S( 5 ) }, { x + S( 4 ), b.y + S( 5 ) }, S( 2.5f ),
                            { 255, 255, 255, 120 } );
            for ( float x : { zx0, zx1 } )
                DrawRectangleRec( { x - S( 1.5f ), b.y - S( 3 ), S( 3 ), b.height + S( 6 ) }, ink );
            const float mx = b.x + b.width * q.m_mark;
            DrawTriangle( { mx - S( 11 ), b.y - S( 14 ) }, { mx, b.y + S( 4 ) }, { mx + S( 11 ), b.y - S( 14 ) }, ink );
            DrawRectangleRounded( { mx - S( 3.5f ), b.y - S( 2 ), S( 7 ), b.height + S( 4 ) }, 0.8f, 6, ink );
            // the way in: the fish comes from the float (right) to the bank (left)
            const float ly = b.y + S( 53 ), lx0 = b.x + S( 26 ), lx1 = b.x + b.width - S( 16 );
            DrawLineEx( { lx0, ly }, { lx1, ly }, S( 3 ), { 196, 186, 170, 255 } );
            DrawRectangleRounded( { lx0 - S( 24 ), ly - S( 8 ), S( 18 ), S( 16 ) }, 0.4f, 6, { 150, 196, 110, 255 } );
            const float fx = lerpf( lx1, lx0, q.m_home );
            DrawLineEx( { fx, ly }, { lx1, ly }, S( 3 ), good );
            drawFishIcon( { fx, ly }, S( 13 ), blue );
            act = q.m_inside || q.m_time < 0.8f ? ( touch ? L( "Finger halten und loslassen: im Feld bleiben",
                                                               "Hold and let go: stay in the field" )
                                                          : TextFormat( L( "%s halten und loslassen: im Feld bleiben",
                                                                           "Hold and let go of %s: stay in the field" ),
                                                                        key ) )
                  : q.m_mark < q.m_zone         ? L( "Halten: Schnur einholen", "Hold: take in line" )
                                                : L( "Loslassen: Schnur geben", "Let go: give it line" );
            break;
        }
        case FishStepE::LAND: break;
        case FishStepE::SHOW:
        {
            // The card: its sticker, its name, how long, the news about it.
            const FishS      &f = fishInfo( q.m_fish );
            const bool        note = q.m_fish == static_cast<int>( FishE::BOTTLE );
            const std::string len = fishLength( q.m_fish, q.m_cm );
            const float       cw = S( note ? 640 : 470 ), ch = S( 118 ), x = cx - cw * 0.5f,
                        y = H - S( 242 ) + S( 24 ) * ( 1.0f - ramp( q.m_time, 0.0f, 0.35f ) );
            look.panel( ui, { x, y, cw, ch } );
            StickerS st;
            st.m_id = std::string( "fish:" ) + f.m_id;
            st.m_icon = StickerIconE::FISH;
            st.m_kind = q.m_fish;
            StickerLookS lk;
            lk.m_centre = { x + S( 64 ), y + ch * 0.5f };
            lk.m_radius = S( 46 );
            lk.m_rot = -0.08f;
            lk.m_time = g.m_time;
            drawSticker( ui, st, lk );
            const float tx = x + S( 128 );
            ui.text( fishName( q.m_fish ), tx, y + S( 12 ), S( 32 ), ink, AlignE::LEFT, false );
            if ( !len.empty() )
                ui.text( len, x + cw - S( 24 ), y + S( 14 ), S( 30 ), blue, AlignE::RIGHT, false );
            std::string news = q.m_new      ? L( "Neu fürs Stickerheft!", "New for the sticker book!" )
                               : q.m_record ? L( "Neuer Rekord!", "A new record!" )
                                            : "";
            if ( news.empty() && !f.m_find )
                news = TextFormat( L( "Dein Rekord: %s", "Your record: %s" ),
                                   fishLength( q.m_fish, fishRecord( g.m_settings, q.m_fish ) ).c_str() );
            if ( news.empty() ) news = L( "Schon wieder!", "Another one!" );
            ui.text( news, tx, y + S( 50 ), S( 22 ), q.m_new || q.m_record ? ( look.m_glass ? hud::Amber : Color{ 196, 112, 24, 255 } ) : soft,
                     AlignE::LEFT, false );
            ui.text( note       ? fishNote( q.m_note )
                     : f.m_find ? L( "Kommt mit in den Eimer.", "It goes into the bucket." )
                                : L( "Gleich geht es zurück ins Wasser.", "Back into the water in a moment." ),
                     tx, y + S( 80 ), S( 18 ), soft, AlignE::LEFT, false );
            if ( q.m_time > 0.7f )
                act = std::string( key ) + ": " +
                      ( f.m_find ? L( "in den Eimer legen", "put it into the bucket" )
                                 : L( "wieder freilassen", "let it go again" ) );
            break;
        }
        case FishStepE::RELEASE:
            act = fishInfo( q.m_fish ).m_find ? L( "Ordentlich aufgeräumt.", "All tidied up." )
                                              : L( "Mach's gut!", "Off you go!" );
            break;
        }
    if ( w.m_said < 1.8f && w.m_saidWhat == FISH_EV_SLIP && q.m_step == FishStepE::READY )
        act = L( "Abgehakt. Macht nichts, gleich noch einmal.", "Slipped off. Never mind, have another go." );
    if ( !act.empty() )
    {
        const bool  now = play && q.m_step == FishStepE::BITE;
        const float size = S( now ? 30 : 22 ), tw = ui.width( act, size );
        const Rectangle r = { cx - tw * 0.5f - S( 18 ), H - S( 106 ) - ( now ? S( 8 ) : 0.0f ), tw + S( 36 ), S( now ? 54 : 40 ) };
        if ( now )
            ui.panel( r, Sun );
        else
            look.panel( ui, r );
        ui.text( act, cx, H - S( 99 ) - ( now ? S( 4 ) : 0.0f ), size, now ? Ink : ink, AlignE::CENTER, false );
    }
    if ( !m_demo && play && fishMayStand() )
    {
        if ( touch )
        {
            const Rectangle b = fishUpButton();
            look.panel( ui, { b.x - safe.m_left, b.y - safe.m_top, b.width, b.height } );
            ui.text( L( "Aufstehen", "Stand up" ), cx, S( 31 ), S( 24 ), ink, AlignE::CENTER, false );
        }
        else
        {
            hint = pad ? L( "Rechter Stick schauen · B aufstehen · LT streicheln · Select Foto · Start Pause",
                            "Right stick look · B stand up · LT pet · Select photo · Start pause" )
                       : L( "Q/E schauen · W/S aufstehen · H streicheln · F12 Foto · P Pause",
                            "Q/E look · W/S stand up · H pet · F12 photo · P pause" );
            ui.text( hint, cx, H - S( 30 ), S( 18 ), { 255, 252, 240, 230 }, AlignE::CENTER );
        }
    }
    drawBanner( g );
    return true;
}

}   // namespace evergreen
