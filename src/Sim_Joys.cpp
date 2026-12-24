/**
 * @file Sim_Joys.cpp
 * @brief The joys suite (PLAN_0.5 1D): every ball look reads on every ground (or gets its halo, and the halo reads);
 *        the looks and trails are kept in the settings and open as they should; the mini-events never start or run
 *        during the swing or the flight and each comes at most once a round; the squirrel brings the ball back and the
 *        ball is never moved; every course's hole-out moment plays and ends.
 * @author Rene Weller
 */
#include "BallLook.h"
#include "Career.h"
#include "Course.h"
#include "CritterAlbum.h"
#include "Critters.h"
#include "Decor.h"
#include "MiniEvents.h"
#include "Rng.h"
#include "Sim.h"

#include <cstring>
#include <sstream>

namespace evergreen
{

namespace
{

/** @return the two balls are the same in every bit that matters */
bool sameBall( const BallS &a, const BallS &b )
{
    return std::memcmp( &a.m_pos, &b.m_pos, sizeof( Vector3 ) ) == 0 && std::memcmp( &a.m_vel, &b.m_vel, sizeof( Vector3 ) ) == 0 &&
           std::memcmp( &a.m_spin, &b.m_spin, sizeof( Vector3 ) ) == 0 && a.m_phase == b.m_phase && a.m_bounces == b.m_bounces;
}

/** @brief The looks against the grounds. */
void looksSuite( SimLog &log )
{
    int combos = 0, bad = 0, halos = 0;
    for ( int l = 0; l < static_cast<int>( BallLookE::COUNT ); ++l )
        for ( int s = 0; s < static_cast<int>( SurfaceE::COUNT ); ++s )
            for ( int season = 0; season < 4; ++season )
                for ( int th = 0; th < 8; ++th )
                {
                    const SurfaceE surface = static_cast<SurfaceE>( s );
                    const SeasonE  se = static_cast<SeasonE>( season );
                    const ThemeE   theme = static_cast<ThemeE>( th );
                    Color          halo{};
                    const bool     ring = ballHalo( l, surface, se, theme, halo );
                    const Color    main = ballLookColours( l ).front();
                    for ( const Color &g : ballGroundColours( surface, se, theme ) )
                    {
                        ++combos;
                        const bool ok = ballReadable( main, g ) || ( ring && ballReadable( halo, g ) && ballReadable( halo, main ) );
                        if ( !ok && bad++ < 8 )
                            log.info( "  unreadable: %s on surface %d (season %d, theme %d) ground %d %d %d", ballLookName( l ), s, season, th, g.r, g.g, g.b );
                    }
                    halos += ring ? 1 : 0;
                }
    log.check( bad == 0, "every ball look reads on every ground, or its halo does (%d combinations, %d unreadable)", combos, bad );
    Color h{};
    log.check( !ballHalo( 0, SurfaceE::PUTTING_GREEN, SeasonE::SUMMER, ThemeE::PARKLAND, h ) && !ballHalo( 0, SurfaceE::FAIRWAY, SeasonE::SUMMER, ThemeE::PARKLAND, h ),
               "the classic white ball needs no halo on a summer green or fairway" );
    Color edge{};
    log.check( ballEdge( 0, SurfaceE::FAIRWAY, edge ) && ballEdge( 0, SurfaceE::PUTTING_GREEN, edge ) && edge.r < 60, "but the fine dark edge that sets it off against the sun" );
    log.check( !ballEdge( 0, SurfaceE::ROUGH, edge ) && !ballEdge( static_cast<int>( BallLookE::LADYBIRD ), SurfaceE::FAIRWAY, edge ), "no edge in the rough (there the halo decides), none for a red ball" );
    log.check( ballHalo( 0, SurfaceE::ROUGH, SeasonE::WINTER, ThemeE::ALPINE, h ) && h.r < 100, "a white ball in snowy rough gets a dark halo" );
    log.info( "  %d of the look/surface/season/landscape cases draw a halo", halos );
    int patterned = 0;
    for ( int l = 0; l < static_cast<int>( BallLookE::COUNT ); ++l ) patterned += ballLookColours( l ).size() > 1 ? 1 : 0;
    log.check( patterned >= 4, "the patterned balls have more than one colour (%d)", patterned );
    bool names = true;
    for ( int l = 0; l < static_cast<int>( BallLookE::COUNT ); ++l ) names = names && *ballLookName( l );
    for ( int t = 0; t < static_cast<int>( BallTrailE::COUNT ); ++t ) names = names && *ballTrailName( t );
    log.check( names, "every look and trail has a name" );
}

/** @brief The settings: kept, opened, defaults. */
void settingsPart( SimLog &log )
{
    SettingsS s;
    log.check( s.m_surprises && ballLookOf( s, 0 ) == 0 && ballTrailOf( s, 0 ) == static_cast<int>( BallTrailE::SOFT ), "defaults: the classic ball, the soft trail, surprises on" );
    bool all = true;
    for ( int l = 0; l < static_cast<int>( BallLookE::COUNT ); ++l ) all = all && ( ballLookOpen( l, s ) || !ballLookThere( l ) );
    for ( int t = 0; t < static_cast<int>( BallTrailE::COUNT ); ++t ) all = all && ballTrailOpen( t, s );
    log.check( all, "with \"Alles freigeschaltet\" (the default) every look and trail is open" );
    setUnlockAll( s, false );
    log.check( ballLookOpen( static_cast<int>( BallLookE::ROSE ), s ) && ballTrailOpen( static_cast<int>( BallTrailE::NONE ), s ) &&
                   ballTrailOpen( static_cast<int>( BallTrailE::SOFT ), s ),
               "the free looks and trails stay open when unlocking by playing" );
    const int ribbon = static_cast<int>( BallTrailE::RIBBON );
    s.m_stats["favourites"] = 9.0f;
    const bool shut = !ballTrailOpen( ribbon, s ) && *ballLockHint( true, ribbon );
    s.m_stats["favourites"] = 10.0f;
    log.check( ribbon == 10 && shut && ballTrailOpen( ribbon, s ), "the satin ribbon opens with ten favourite shots" );
    s.m_stats.erase( "favourites" );
    const bool ladyLocked = !ballPageDone( REWARD_EARHAT );
    s.m_ball[1] = static_cast<int>( BallLookE::LADYBIRD );
    log.check( !ladyLocked || ballLookOf( s, 1 ) == 0, "a locked look falls back to the classic ball" );
    int seen = 0;
    for ( int k = 0; k < 20; ++k )
    {
        ballCycleLook( s, 2, 1 );
        seen += ballLookOpen( s.m_ball[2], s ) ? 1 : 0;
    }
    log.check( seen == 20, "cycling steps over locked looks only" );
    s.m_season = static_cast<int>( SeasonE::WINTER );
    log.check( ballLookOpen( static_cast<int>( BallLookE::SNOWBALL ), s ), "the snowball is open in a winter round" );
    setUnlockAll( s, true );
    s.m_ball[3] = static_cast<int>( BallLookE::STRAWBERRY );
    s.m_trail[3] = static_cast<int>( BallTrailE::BUBBLES );
    s.m_surprises = false;
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    log.check( back.m_ball[3] == s.m_ball[3] && back.m_trail[3] == s.m_trail[3] && !back.m_surprises && back.m_ball[1] == s.m_ball[1],
               "ball0..3, trail0..3 and surprises are kept in the settings" );
}

/** @brief The director alone: random play, the rules hold. */
void directorPart( SimLog &log, unsigned seed )
{
    Rng  rng( seed * 977u + 5u );
    int  startedBusy = 0, activeBusy = 0, twice = 0, started = 0;
    for ( int round = 0; round < 300; ++round )
    {
        MiniDirector d;
        d.roundStart( static_cast<unsigned>( round ) * 31u + seed );
        int      count[static_cast<int>( MiniE::COUNT )] = {};
        JoyPlayS p;
        p.m_inRound = true;
        for ( int f = 0; f < 6000; ++f )
        {
            // a made-up round: aiming long or short, putts, swings, flights, missed putts
            if ( rng.below( 200 ) == 0 ) p.m_busy = !p.m_busy, p.m_aiming = !p.m_busy, p.m_aimTime = 0.0f;
            if ( rng.below( 400 ) == 0 ) p.m_putt = !p.m_putt;
            if ( rng.below( 500 ) == 0 ) p.m_onTee = !p.m_onTee;
            if ( rng.below( 300 ) == 0 ) d.missedPutt( rng.range( 0.0f, 3.0f ) );
            if ( p.m_aiming ) p.m_aimTime += 1.0f / 30.0f;
            const MiniE k = d.update( p, true, rng.below( 4 ) == 0, 1.0f / 30.0f );
            if ( k != MiniE::NONE )
            {
                ++started;
                startedBusy += p.m_busy ? 1 : 0;
                if ( ++count[static_cast<int>( k )] > 1 ) ++twice;
            }
            activeBusy += p.m_busy && d.active() != MiniE::NONE ? 1 : 0;
            if ( d.active() != MiniE::NONE && rng.below( 150 ) == 0 ) d.end();
        }
    }
    log.check( startedBusy == 0, "no mini-event starts during the swing or the flight (%d started in all)", started );
    log.check( activeBusy == 0, "no mini-event runs on into the swing or the flight" );
    log.check( twice == 0, "each mini-event comes at most once a round" );
    log.check( started > 100, "the mini-events do come now and then (%d in 300 rounds)", started );

    SquirrelScriptS s;
    float           held = 0.0f, t = 0.0f;
    while ( s.m_step != SquirrelStepE::DONE && t < 60.0f )
    {
        s.update( 1.0f / 60.0f, rng.below( 90 ) == 0 );
        held += s.holding() ? 1.0f / 60.0f : 0.0f;
        t += 1.0f / 60.0f;
    }
    log.check( s.m_step == SquirrelStepE::DONE && !s.holding() && held > 1.0f && t < 30.0f, "the squirrel's steps end with the ball put back (held %.1f s, done after %.1f s)", held, t );
    SquirrelScriptS h;
    for ( int i = 0; i < 200; ++i ) h.update( 1.0f / 60.0f, i == 30 );
    h.hurry();
    float back = 0.0f;
    while ( h.holding() && back < 10.0f ) h.update( 1.0f / 60.0f, back > 1.0f ), back += 1.0f / 60.0f;
    log.check( !h.holding() && back < 5.0f, "asked to hurry, the squirrel gives the ball back at once (%.1f s)", back );
}

/**
 * @brief The layer on a real hole: a forced event runs with the game's rules (the swing waits while the squirrel holds
 *        the ball); the ball is never changed; nothing happens during the swing or the flight.
 */
void layerPart( SimLog &log )
{
    const CourseSpecS &c = course( 0 );
    Terrain            t;
    t.build( c.m_holes[0] );
    SettingsS settings;
    int       hiddenBusy = 0, activeBusy = 0, touched = 0;
    for ( MiniE k : { MiniE::SQUIRREL, MiniE::DUCK, MiniE::MOLE, MiniE::BUTTERFLY } )
    {
        std::unique_ptr<DecorLayer> layer = makeJoysLayerHeadless();
        layer->loadHole( t );
        joysDirector().roundStart( 7u );
        joysDirector().force( k );
        layer->onEvent( { DecorEventE::HOLE_START, t.tee() } );
        BallS ball;
        const bool putt = k != MiniE::SQUIRREL;
        const Vector3 pin = t.pin(), tee = t.tee();
        ball.m_pos = putt ? Vector3{ pin.x + ( tee.x - pin.x ) * 0.02f, 0.0f, pin.z + ( tee.z - pin.z ) * 0.02f } : tee;
        ball.m_pos.y = t.heightAt( ball.m_pos.x, ball.m_pos.z ) + BallRadius;
        const BallS   before = ball;
        DecorContextS ctx;
        ctx.m_terrain = &t;
        ctx.m_ball = &ball;
        ctx.m_settings = &settings;
        ctx.m_golfer = ball.m_pos + Vector3{ 0.6f, 0.0f, 0.0f };
        ctx.m_camera = ball.m_pos + Vector3{ 4.0f, 2.0f, 4.0f };
        ctx.m_cameraTarget = ball.m_pos;
        ctx.m_theme = c.m_look.m_theme;
        JoyPlayS p;
        p.m_inRound = p.m_aiming = true;
        p.m_putt = putt;
        p.m_onTee = !putt;
        p.m_ball = ball.m_pos;
        p.m_golfer = ctx.m_golfer;
        int   seen = 0, hiddenFrames = 0;
        float aim = 0.0f, swing = -1.0f;
        for ( int f = 0; f < 60 * 40; ++f )
        {
            const float dt = 1.0f / 60.0f;
            ctx.m_time = f * dt;
            // the game's rule: the swing starts when the player wants and the swing does not wait
            if ( swing < 0.0f && aim > 3.0f && !joysHoldSwing() ) swing = 0.0f;
            p.m_busy = swing >= 0.0f && swing < 4.0f;
            p.m_aiming = !p.m_busy;
            if ( swing >= 0.0f ) swing += dt;
            if ( swing > 4.0f ) swing = -1.0f, aim = 0.0f;   // the ball stopped: aiming again
            aim += p.m_aiming ? dt : 0.0f;
            p.m_aimTime = aim;
            joysSetPlay( p );
            layer->update( dt, ctx );
            seen = std::max( seen, joysLayerCount( *layer, static_cast<int>( k ) ) );
            hiddenFrames += joysBallHidden() ? 1 : 0;
            hiddenBusy += p.m_busy && joysBallHidden() ? 1 : 0;
            activeBusy += p.m_busy && joysDirector().active() != MiniE::NONE ? 1 : 0;
        }
        touched += sameBall( before, ball ) ? 0 : 1;
        log.check( seen > 0, "the %s comes when forced", k == MiniE::SQUIRREL ? "squirrel" : k == MiniE::DUCK ? "duck" : k == MiniE::MOLE ? "mole" : "butterfly" );
        if ( k == MiniE::SQUIRREL )
            log.check( hiddenFrames > 60 && !joysBallHidden() && joysLayerCount( *layer, 1 ) == 0, "the squirrel took the ball (%.1f s), put it back and left", hiddenFrames / 60.0f );
        layer->unloadHole();
    }
    joysDirector().force( MiniE::NONE );
    log.check( touched == 0, "the ball is exactly where it was after every mini-event (the squirrel's too)" );
    log.check( hiddenBusy == 0 && activeBusy == 0, "no mini-event and no stolen ball during the swing or the flight" );
}

/** @brief Every course's hole-out moment plays and is over in a while. */
void holeOutPart( SimLog &log )
{
    SettingsS settings;
    for ( int ci = 0; ci < courseCount(); ++ci )
    {
        const CourseSpecS &c = course( ci );
        Terrain            t;
        t.build( c.m_holes[c.m_look.m_theme == ThemeE::LAKES ? 1 : 0] );
        std::unique_ptr<DecorLayer> layer = makeJoysLayerHeadless();
        layer->loadHole( t );
        BallS ball;
        ball.m_pos = t.pin();
        ball.m_phase = BallPhaseE::HOLED;
        DecorContextS ctx;
        ctx.m_terrain = &t;
        ctx.m_ball = &ball;
        ctx.m_settings = &settings;
        ctx.m_camera = t.pin() + Vector3{ 6.0f, 2.5f, 6.0f };
        ctx.m_cameraTarget = t.pin();
        ctx.m_theme = c.m_look.m_theme;
        JoyPlayS p;
        p.m_inRound = true;
        joysSetPlay( p );
        layer->update( 1.0f / 60.0f, ctx );
        layer->onEvent( { DecorEventE::HOLED, t.pin(), 1.0f, 3, 4 } );
        int most = 0;
        for ( int f = 0; f < 60 * 3; ++f ) layer->update( 1.0f / 60.0f, ctx ), most = std::max( most, joysLayerCount( *layer, 0 ) );
        for ( int f = 0; f < 60 * 15; ++f ) layer->update( 1.0f / 60.0f, ctx );
        log.check( most > 0 && joysLayerCount( *layer, 0 ) == 0, "%s: the hole-out moment plays (%d things) and is over within 18 s", c.m_id.c_str(), most );
        layer->unloadHole();
    }
}

void joysSuite( SimLog &log, unsigned seed )
{
    looksSuite( log );
    settingsPart( log );
    directorPart( log, seed );
    layerPart( log );
    holeOutPart( log );
}

const SimSuiteRegistrarS g_joys( "joys", &joysSuite );

}   // namespace

}   // namespace evergreen
