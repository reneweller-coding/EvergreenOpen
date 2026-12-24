/**
 * @file Sim_Companion.cpp
 * @brief The companions suite: on every hole of every course, each companion walks through a played hole (a tee shot,
 *        a shot from the fairway, one into the rough, a long and a short putt, petting, rain and its end, a score). It
 *        never stands in water or out of bounds; while a shot is set up and swung it stays off the line of play and
 *        out of the golfer's swing; it never stands in a rolling ball's way, and it has let go of the flag before a
 *        putt comes near the hole. Also the settings: the dachshund always, the others only from the album or with
 *        everything unlocked.
 * @author Rene Weller
 */
#include "Career.h"
#include "Companion.h"
#include "CompanionRig.h"
#include "Critters.h"
#include "Friends.h"
#include "Sim.h"

#include <cmath>
#include <string>

namespace evergreen
{

namespace
{

/** @return the shot's direction */
Vector3 dirOf( Vector3 a, Vector3 b )
{
    Vector3     d = { b.x - a.x, 0.0f, b.z - a.z };
    const float l = std::max( std::hypot( d.x, d.z ), 0.01f );
    return { d.x / l, 0.0f, d.z / l };
}

/** @return a dry place on the hole near p (or p) */
bool dry( const Terrain &t, Vector3 p )
{
    const SurfaceE s = t.surfaceAt( p.x, p.z );
    return s != SurfaceE::WATER && s != SurfaceE::OB && s != SurfaceE::FOREST && t.waterLevelAt( p.x, p.z ) == Terrain::NoWater;
}

struct ShotS
{
    Vector3 m_from, m_to;
    bool    m_putt = false;
    bool    m_holed = false;
};

/**
 * @brief The tricks (Friends.h) on one hole of each course, all five hearts won: long quiet looks at the shots, petting, a
 *        birdie. Wherever a trick takes the companion it stays off the line, out of the swing and dry; none in the swing,
 *        in the flight, at a putt by itself or beside a rolling ball; without hearts none at all.
 */
void tricksRun( SimLog &log )
{
    int  byItself = 0, petted = 0, dances = 0, brought = 0, wrongPhase = 0, wrongPlace = 0, tooMany = 0, none = 0, reported = 0, angling = 0, sat = 0;
    bool seen[6][FriendHearts] = {};
    for ( int ci = 0; ci < courseCount(); ++ci )
    {
        const int hi = ( ci * 5 + 2 ) % static_cast<int>( course( ci ).m_holes.size() );
        Terrain   t;
        t.build( course( ci ).m_holes[static_cast<size_t>( hi )] );
        const Vector3 tee = t.tee(), pin = t.pin();
        const Vector2 mid = t.centreAt( holeLength( course( ci ).m_holes[static_cast<size_t>( hi )] ) * 0.6f );
        Vector3       fair = { mid.x, t.heightAt( mid.x, mid.y ), mid.y };
        if ( !dry( t, fair ) ) fair = tee;
        for ( int k = 0; k < companionCount(); ++k )
            for ( int hearts : { FriendHearts, 0 } )
            {
                WorldS w;
                w.m_terrain = &t, w.m_pin = pin, w.m_golfer = tee, w.m_camera = { tee.x, tee.y + 3.0f, tee.z - 6.0f };
                CritterPlanS plan;
                plan.m_kind = CritterKindE::DACHSHUND, plan.m_pos = tee;
                CritterS        c = makeCritter( plan, w );
                CompanionFrameS f;
                f.m_on = true, f.m_companion = k, f.m_hearts = hearts, f.m_salt = static_cast<unsigned>( ci ), f.m_ball = tee, f.m_pin = pin, f.m_golfer = tee;
                f.m_aim = std::atan2( fair.x - tee.x, fair.z - tee.z );
                companionStart( c, k, w, f );
                const float dt = 1.0f / 30.0f;
                int         last = -1, shotTricks = 0;
                bool        wasPet = false;
                auto        step = [&]( float seconds )
                {
                    for ( float s = 0.0f; s < seconds; s += dt )
                    {
                        w.m_time += dt;
                        companionUpdate( c, dt, w, f );
                        c.m_age += dt;
                        c.m_t += dt;
                        const int now = companionTrickNow( c );
                        if ( now >= 0 && now != last )
                        {
                            seen[k][now] = true;
                            if ( hearts == 0 ) ++none;
                            else if ( f.m_phase == CompanionPhaseE::AIM && !wasPet ) ++byItself, ++shotTricks;
                            else if ( wasPet ) ++petted;
                            else if ( now == FriendHearts - 1 ) ++dances;
                            else ++brought;
                            if ( f.m_putt && !wasPet && f.m_phase == CompanionPhaseE::AIM ) ++wrongPhase;
                        }
                        if ( now < 0 && last >= 0 ) wasPet = false;
                        last = now;
                        if ( now >= 0 && ( f.m_phase == CompanionPhaseE::SWING || f.m_phase == CompanionPhaseE::FLIGHT ) ) ++wrongPhase;
                        const char *what = nullptr;
                        if ( now >= 0 && f.m_phase == CompanionPhaseE::AIM && !companionPlaceOk( t, c.m_pos, f, &what ) )
                        {
                            ++wrongPlace;
                            if ( reported++ < 8 )
                                log.info( "  %s hole %d, %s, trick %d: %s at %.2f %.2f (ball %.1f %.1f, golfer %.1f %.1f)", course( ci ).m_id.c_str(), hi + 1, companionInfo( k ).m_id, now + 1,
                                          what ? what : "?", c.m_pos.x, c.m_pos.z, f.m_ball.x, f.m_ball.z, f.m_golfer.x, f.m_golfer.z );
                        }
                    }
                };
                auto shot = [&]( Vector3 from, Vector3 to, bool putt )
                {
                    f.m_ball = from, f.m_putt = putt, f.m_onGreen = putt;
                    f.m_aim = std::atan2( to.x - from.x, to.z - from.z );
                    const Vector3 F = { std::sin( f.m_aim ), 0.0f, std::cos( f.m_aim ) }, R = { -F.z, 0.0f, F.x };
                    f.m_golfer = from - R * ( putt ? 0.5f : 0.85f );
                    w.m_golfer = f.m_golfer;
                    f.m_phase = CompanionPhaseE::AIM;
                    shotTricks = 0;
                    step( 34.0f );
                    if ( shotTricks > 1 ) ++tooMany;
                    f.m_pet = true, wasPet = true;
                    step( dt );
                    f.m_pet = false;
                    step( 3.0f );   // in the middle of what follows the petting the swing begins
                    f.m_phase = CompanionPhaseE::SWING;
                    step( 1.2f );
                    companionEvent( c, DecorEventS{ DecorEventE::SHOT_STRUCK, from, 0.8f }, w, f );
                    f.m_phase = CompanionPhaseE::FLIGHT;
                    wasPet = false;
                    step( 1.5f );
                    f.m_ball = to;
                };
                f.m_phase = CompanionPhaseE::INTRO;
                step( 0.5f );
                shot( tee, fair, false );
                companionEvent( c, DecorEventS{ DecorEventE::BALL_REST, fair }, w, f );
                f.m_phase = CompanionPhaseE::RESULT;
                f.m_pet = true, wasPet = true;
                step( dt );
                f.m_pet = false;
                step( 7.0f );
                wasPet = false;
                const Vector3 near = pin + dirOf( pin, tee ) * 2.0f;
                shot( near, pin, true );
                companionEvent( c, DecorEventS{ DecorEventE::HOLED, pin, 1.0f, 3 + ci % 2, 4 }, w, f );
                f.m_phase = CompanionPhaseE::HOLE_DONE;
                step( 14.0f );
                // Somebody fishes: it sits by. Petted, joyful or left alone, no tricks there (one that runs ends).
                if ( hearts == 0 ) continue;
                f.m_phase = CompanionPhaseE::AIM, f.m_putt = false, f.m_onGreen = false;
                f.m_ball = fair, f.m_golfer = fair, w.m_golfer = fair;
                step( 4.0f );
                f.m_pet = true;
                step( dt );
                f.m_pet = false;
                step( 3.0f );
                f.m_sitBy = true, f.m_sitAt = fair + Vector3{ 0.7f, 0.0f, 0.1f }, f.m_sitLook = fair + Vector3{ 0.0f, 0.0f, 6.0f };
                for ( int i = 0; i < 1200; ++i )
                {
                    f.m_pet = i == 500, f.m_sitCue = i == 700 ? 1 : 0;
                    w.m_time += dt;
                    companionUpdate( c, dt, w, f );
                    c.m_age += dt, c.m_t += dt;
                    if ( companionTrickNow( c ) >= 0 ) ++angling;
                }
                sat += std::hypot( c.m_pos.x - f.m_sitAt.x, c.m_pos.z - f.m_sitAt.z ) < 0.35f ? 1 : 0;
            }
    }
    int kinds = 0;
    for ( const auto &row : seen )
        for ( bool b : row ) kinds += b ? 1 : 0;
    log.info( "  tricks: %d by themselves, %d after petting, %d dances after a birdie, %d gifts after the hole; %d of %d kinds seen", byItself, petted, dances, brought, kinds,
              companionCount() * FriendHearts );
    log.check( byItself > courseCount() * companionCount() / 2 && petted > courseCount() * companionCount() / 2, "with hearts the companions show tricks: by themselves (%d), after petting (%d)", byItself, petted );
    log.check( dances == ( courseCount() + 1 ) / 2 * companionCount() && brought > 0, "with five hearts a birdie gets its dance (%d of %d), a par now and then a gift (%d)", dances, ( courseCount() + 1 ) / 2 * companionCount(), brought );
    log.check( wrongPhase == 0, "no trick in the swing, in the flight, or by itself at a putt (%d wrong frames)", wrongPhase );
    log.check( wrongPlace == 0, "while a shot is set up no trick leads onto the line, into the swing or into water (%d wrong frames)", wrongPlace );
    log.check( tooMany == 0, "at most one trick by itself at a shot (%d)", tooMany );
    log.check( none == 0, "without hearts no tricks (%d)", none );
    log.check( angling == 0 && sat >= courseCount() * companionCount() - 2, "beside an angler it sits still, petted or not (%d of %d sit there, %d frames of a trick)", sat, courseCount() * companionCount(), angling );
    log.check( kinds >= companionCount() * FriendHearts - 4, "nearly every trick is seen in this short time (%d of %d)", kinds, companionCount() * FriendHearts );
}

void companionsSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    int bad = 0, frames = 0, reported = 0, holes = 0, flagHeld = 0, fetched = 0, hearts = 0, shakes = 0;
    int badKind[3] = {};   // water, line, swing / in the ball's way
    for ( int ci = 0; ci < courseCount(); ++ci )
        for ( int hi = 0; hi < static_cast<int>( course( ci ).m_holes.size() ); ++hi )
        {
            const HoleSpecS &spec = course( ci ).m_holes[static_cast<size_t>( hi )];
            Terrain          t;
            t.build( spec );
            ++holes;
            const Vector3 tee = t.tee(), pin = t.pin();
            const float   len = holeLength( spec );
            // the hole's shots: tee, fairway, rough, a long putt, a short one (holed)
            std::vector<ShotS> shots;
            Vector3            fair = tee;
            for ( float k : { 0.55f, 0.45f, 0.65f, 0.35f, 0.75f, 0.25f, 0.8f } )
            {
                const Vector2 c = t.centreAt( len * k );
                const Vector3 p = { c.x, t.heightAt( c.x, c.y ), c.y };
                if ( dry( t, p ) && dist2( p, pin ) > 25.0f && dist2( p, tee ) > 25.0f )
                {
                    fair = p;
                    break;
                }
            }
            Vector3 rough = fair;
            {
                const Vector3 F = dirOf( fair, pin ), R = { -F.z, 0.0f, F.x };
                for ( float sd : { 1.0f, -1.0f } )
                    for ( float o = 4.0f; o < 30.0f && rough.x == fair.x && rough.z == fair.z; o += 1.0f )
                    {
                        const Vector3 p = fair + R * ( o * sd );
                        const SurfaceE s = t.surfaceAt( p.x, p.z );
                        if ( ( s == SurfaceE::SEMIROUGH || s == SurfaceE::ROUGH ) && dry( t, p ) ) rough = { p.x, t.heightAt( p.x, p.z ), p.z };
                    }
            }
            Vector3 onGreen = pin;
            for ( float d : { 7.0f, 5.0f, 3.5f } )
            {
                const Vector3 p = pin + dirOf( pin, tee ) * d;
                if ( t.surfaceAt( p.x, p.z ) == SurfaceE::PUTTING_GREEN )
                {
                    onGreen = { p.x, t.heightAt( p.x, p.z ), p.z };
                    break;
                }
            }
            const Vector3 near = pin + dirOf( pin, onGreen ) * 1.6f;
            if ( fair.x != tee.x || fair.z != tee.z ) shots.push_back( { tee, fair } );   // a short par 3 over water: straight into the rough
            shots.push_back( { fair, rough } );
            shots.push_back( { rough, onGreen } );
            shots.push_back( { onGreen, near, true } );
            shots.push_back( { near, pin, true, true } );

            for ( int k = 0; k < companionCount(); ++k )
            {
                WorldS w;
                w.m_terrain = &t;
                w.m_pin = pin;
                w.m_golfer = tee;
                w.m_camera = { tee.x, tee.y + 3.0f, tee.z - 6.0f };
                CritterPlanS plan;
                plan.m_kind = CritterKindE::DACHSHUND;
                plan.m_pos = tee;
                CritterS        c = makeCritter( plan, w );
                CompanionFrameS f;
                f.m_on = true;
                f.m_companion = k;
                f.m_ball = tee;
                f.m_pin = pin;
                f.m_aim = std::atan2( fair.x - tee.x, fair.z - tee.z );
                f.m_wind = { 3.0f, 0.0f, -1.5f };
                f.m_golfer = tee;
                companionStart( c, k, w, f );
                const bool rainy = ( ci + hi + k ) % 4 == 0;
                const float dt = 1.0f / 30.0f;
                auto step = [&]( float seconds, bool checkPlace, bool rolling, const ShotS *shot )
                {
                    for ( float s = 0.0f; s < seconds; s += dt )
                    {
                        w.m_time += dt;
                        companionUpdate( c, dt, w, f );
                        c.m_age += dt;
                        c.m_t += dt;
                        ++frames;
                        for ( const CaddieFxS &x : c.m_caddie.m_fx ) hearts += x.m_kind == 0 && x.m_age > 0.0f && x.m_age < dt * 1.5f ? 1 : 0;
                        if ( c.m_caddie.m_act == 4 && c.m_caddie.m_actT < dt * 1.5f ) ++shakes;   // CA_SHAKE
                        const char *what = nullptr;
                        CompanionFrameS g = f;
                        if ( !checkPlace ) g.m_phase = CompanionPhaseE::RESULT;   // only water and bounds then
                        bool ok = std::isfinite( c.m_pos.x + c.m_pos.y + c.m_pos.z ) && companionPlaceOk( t, c.m_pos, g, &what );
                        if ( ok && rolling && shot )
                        {
                            // a rolling ball: never in its way; a putt near the hole: the flag let go and stepped aside
                            if ( dist2( c.m_pos, f.m_ball ) < 0.5f ) ok = false, what = "ball";
                            const Vector3 F = dirOf( shot->m_from, pin ), R = { -F.z, 0.0f, F.x };
                            const Vector3 d = { c.m_pos.x - pin.x, 0.0f, c.m_pos.z - pin.z };
                            if ( shot->m_putt && dist2( f.m_ball, pin ) < 2.5f && std::fabs( d.x * R.x + d.z * R.z ) < 0.9f &&
                                 dist2( c.m_pos, pin ) < 2.5f )
                                ok = false, what = "flag";
                        }
                        if ( !ok )
                        {
                            ++bad;
                            ++badKind[what && what[0] == 'w' ? 0 : what && what[0] == 'l' ? 1 : 2];
                            if ( reported++ < 14 )
                                log.info( "  %s hole %d, %s: %s at %.1f %.1f (phase %d, job %d, act %d; ball %.1f %.1f, golfer %.1f %.1f)", course( ci ).m_id.c_str(), hi + 1,
                                          companionInfo( k ).m_id, what ? what : "nan", c.m_pos.x, c.m_pos.z, static_cast<int>( f.m_phase ), c.m_caddie.m_job,
                                          c.m_caddie.m_act, f.m_ball.x, f.m_ball.z, f.m_golfer.x, f.m_golfer.z );
                            break;
                        }
                    }
                };
                f.m_phase = CompanionPhaseE::INTRO;
                f.m_rain = rainy ? 1.0f : 0.0f;
                step( 1.0f, false, false, nullptr );
                for ( size_t si = 0; si < shots.size(); ++si )
                {
                    const ShotS &s = shots[si];
                    f.m_ball = s.m_from;
                    f.m_putt = s.m_putt;
                    f.m_onGreen = t.surfaceAt( s.m_from.x, s.m_from.z ) == SurfaceE::PUTTING_GREEN;
                    f.m_aim = std::atan2( ( s.m_putt ? pin.x : s.m_to.x ) - s.m_from.x, ( s.m_putt ? pin.z : s.m_to.z ) - s.m_from.z );
                    const Vector3 F = { std::sin( f.m_aim ), 0.0f, std::cos( f.m_aim ) }, R = { -F.z, 0.0f, F.x };
                    f.m_golfer = s.m_from - R * ( s.m_putt ? 0.5f : 0.85f );
                    f.m_golfer.y = t.heightAt( f.m_golfer.x, f.m_golfer.z );
                    w.m_golfer = f.m_golfer;
                    if ( rainy && si == 2 ) f.m_rain = 0.0f;   // the shower is over: a shake
                    // aiming (petted now and then), the swing
                    f.m_phase = CompanionPhaseE::AIM;
                    f.m_pet = si % 2 == 1;
                    step( dt, false, false, nullptr );
                    f.m_pet = false;
                    step( 2.0f, false, false, nullptr );
                    step( 1.0f, true, false, nullptr );
                    if ( c.m_caddie.m_job == 1 ) ++flagHeld;   // CJ_FLAG
                    f.m_phase = CompanionPhaseE::SWING;
                    step( 1.8f, true, false, nullptr );
                    // the shot
                    DecorEventS e{ DecorEventE::SHOT_STRUCK, s.m_from, 0.8f };
                    companionEvent( c, e, w, f );
                    f.m_phase = CompanionPhaseE::FLIGHT;
                    if ( !s.m_putt )
                    {
                        w.m_ballFlying = true;
                        for ( float u = 0.0f; u < 1.0f; u += dt / 3.0f )
                        {
                            f.m_ball = Vector3Lerp( s.m_from, s.m_to, u * 0.95f );
                            f.m_ball.y += 30.0f * 4.0f * u * ( 1.0f - u );
                            w.m_ball = f.m_ball;
                            step( dt, false, false, nullptr );
                        }
                        w.m_ballFlying = false;
                    }
                    const Vector3 rollFrom = s.m_putt ? s.m_from : Vector3Lerp( s.m_from, s.m_to, 0.95f );
                    for ( float u = 0.0f; u < 1.0f; u += dt / ( s.m_putt ? 2.5f : 1.0f ) )
                    {
                        // a putt rolls out slowing down
                        const float k2 = s.m_putt ? 1.0f - ( 1.0f - u ) * ( 1.0f - u ) : u;
                        f.m_ball = Vector3Lerp( rollFrom, s.m_to, k2 );
                        w.m_ball = f.m_ball;
                        step( dt, false, true, &s );
                    }
                    f.m_ball = s.m_to;
                    if ( s.m_holed )
                    {
                        DecorEventS h{ DecorEventE::HOLED, pin, 1.0f, 3 + ( hi + k ) % 3, 4 };
                        companionEvent( c, h, w, f );
                        f.m_phase = CompanionPhaseE::RESULT;
                        step( 2.4f, false, false, nullptr );
                        f.m_phase = CompanionPhaseE::HOLE_DONE;
                        f.m_pet = true;
                        step( dt, false, false, nullptr );
                        f.m_pet = false;
                        step( 3.0f, false, false, nullptr );
                    }
                    else
                    {
                        DecorEventS r{ DecorEventE::BALL_REST, s.m_to };
                        companionEvent( c, r, w, f );
                        if ( si == 1 && c.m_caddie.m_job == 3 ) ++fetched;   // CJ_FETCH: the ball went into the rough
                        f.m_phase = CompanionPhaseE::RESULT;
                        step( 2.4f, false, false, nullptr );
                    }
                }
            }
        }
    log.info( "  %d holes x %d companions, %d frames; held the flag on %d putts, sat by %d balls in the rough, %d hearts, %d shakes", holes,
              companionCount(), frames, flagHeld, fetched, hearts, shakes );
    log.check( bad == 0, "the companions never stand in water or out of bounds, on the line of play, in the swing or a ball's way (%d wrong: "
               "%d water, %d line, %d swing/ball/flag)", bad, badKind[0], badKind[1], badKind[2] );
    log.check( flagHeld > holes * companionCount() / 2, "the companions hold the flag on long putts (%d)", flagHeld );
    log.check( fetched > holes * companionCount() / 3, "a ball in the rough gets a companion sitting beside it (%d)", fetched );
    log.check( hearts > 0 && shakes > 0, "petting puffs hearts (%d), a shower's end a shake (%d)", hearts, shakes );

    // The settings: dachshund always; the others with the album or with everything unlocked.
    SettingsS s;
    setUnlockAll( s, false );
    bool locks = companionUnlocked( s, 0 );
    for ( int i = 1; i < companionCount(); ++i ) locks = locks && !companionUnlocked( s, i );
    s.m_stats["critter:fox"] = 1.0f;
    locks = locks && companionUnlocked( s, static_cast<int>( CompanionE::FOX_CUB ) ) && !companionUnlocked( s, static_cast<int>( CompanionE::BADGER ) );
    setCompanionOf( s, "mira", static_cast<int>( CompanionE::LAMB ) );
    locks = locks && companionOf( s, "mira" ) == 0;   // a locked choice falls back to the dachshund
    setCompanionOf( s, "mira", static_cast<int>( CompanionE::FOX_CUB ) );
    locks = locks && companionOf( s, "mira" ) == static_cast<int>( CompanionE::FOX_CUB ) && nextCompanion( s, 2, 1 ) == 0;
    setUnlockAll( s, true );
    locks = locks && companionUnlocked( s, static_cast<int>( CompanionE::LAMB ) ) && companionFromUnlockAll( s, static_cast<int>( CompanionE::LAMB ) );
    log.check( locks, "the dachshund is always there; the others come with the album's find or with everything unlocked" );
    bool names = true;
    for ( int i = 0; i < companionCount(); ++i )
    {
        const CompanionInfoS &ci = companionInfo( i );
        names = names && *ci.m_nameDe && *ci.m_nameEn && *ci.m_descDe && *ci.m_descEn;
    }
    log.check( names, "every companion has German and English names and lines" );
    tricksRun( log );
}

const SimSuiteRegistrarS g_companions( "companions", &companionsSuite );

}   // namespace

}   // namespace evergreen
