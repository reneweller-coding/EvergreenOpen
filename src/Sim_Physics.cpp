/**
 * @file Sim_Physics.cpp
 * @brief The physics suite: carries per club, the signs of spin and wind, rolling to rest, water and out-of-bounds
 *        penalties, holing out and lip-outs, trees, and the auto club assist.
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Clubs.h"
#include "Course.h"
#include "Scenery.h"
#include "Sim.h"

#include <cmath>
#include <cstdlib>

namespace evergreen
{

namespace
{

/** @brief Flies a launch over a flat fairway, optionally in wind. */
BallS flyFlat( const BallLaunchS &l, const Wind *wind = nullptr )
{
    BallS b;
    launchBall( b, { 0, BallRadius, 0 }, l.m_vel, l.m_spin );
    BallWorldS w;
    w.m_wind = wind;
    simulateBall( b, w, PhysicsStep, nullptr );
    return b;
}

/** @brief A full swing's launch for a club. */
BallLaunchS fullShot( int c, float error = 0.0f, Vector2 impact = { 0, 0 } )
{
    ShotSetupS s;
    s.m_club = c;
    s.m_impact = impact;
    SwingResultS sw;
    sw.m_error = error;
    return computeLaunch( s, sw, averageCharacter(), SurfaceE::FAIRWAY );
}

/**
 * @brief Trees as the ball meets them: for each tree form, a tree standing alone; the crown's drawn width at its middle
 *        height (the prototype's vertices, scaled and turned as drawn) against the crown the ball meets, then a ball
 *        flown through the drawn crown (slowed) and one flown just beside it (untouched).
 * @param[in,out] log  the log
 */
void treeFormChecks( SimLog &log )
{
    struct WantS
    {
        ThemeE      m_theme;
        TreeFormE   m_form;
        const char *m_name;
    };
    const WantS want[] = { { ThemeE::PARKLAND, TreeFormE::BROAD, "broadleaf" },   { ThemeE::PARKLAND, TreeFormE::CONIFER, "conifer" },
                           { ThemeE::HEATH, TreeFormE::BIRCH, "birch" },          { ThemeE::HEATH, TreeFormE::PINE, "Scots pine" },
                           { ThemeE::HEATH, TreeFormE::JUNIPER, "juniper" },      { ThemeE::LINKS, TreeFormE::SEAPINE, "coastal pine" },
                           { ThemeE::VINEYARD, TreeFormE::POPLAR, "poplar" },     { ThemeE::VINEYARD, TreeFormE::WILLOW, "willow" } };
    for ( const WantS &wt : want )
    {
        // A tree of the form standing alone (nothing else within reach of the test flights), on the course's holes.
        Terrain      t;
        const TreeS *tree = nullptr;
        int          ci = 0;
        for ( ; ci < courseCount() && !tree; ++ci )
        {
            if ( course( ci ).m_look.m_theme != wt.m_theme ) continue;
            for ( size_t hi = 0; hi < course( ci ).m_holes.size() && !tree; ++hi )
            {
                t.build( course( ci ).m_holes[hi] );
                for ( const TreeS &c : t.trees() )
                {
                    if ( c.m_form != wt.m_form || t.surfaceAt( c.m_pos.x, c.m_pos.z ) == SurfaceE::OB ) continue;
                    bool alone = true;
                    for ( const TreeS &o : t.trees() )
                        alone = alone && ( &o == &c || Vector2Distance( { o.m_pos.x, o.m_pos.z }, { c.m_pos.x, c.m_pos.z } ) > c.m_crown * 3.0f + o.m_crown + 6.0f );
                    if ( alone )
                    {
                        tree = &c;
                        break;
                    }
                }
            }
        }
        if ( !tree )
        {
            log.check( false, "a %s standing alone to test", wt.m_name );
            continue;
        }
        const CourseSpecS &cs = course( ci - 1 );
        Scenery            look;
        look.setSeason( SeasonE::SUMMER, 0, 18 );
        look.setLook( cs.m_look );
        look.setMood( cs.m_mood );
        const TreeS               &tr = *tree;
        const std::vector<Vector3> shape = look.prototypeShape( look.prototypeOf( tr ) );
        // The drawn crown's reach at its middle height, round the crown's middle.
        const Matrix  m = MatrixMultiply( MatrixScale( tr.m_scale.x, tr.m_scale.y, tr.m_scale.x ), MatrixRotateY( tr.m_turn ) );
        const float   yMid = 0.5f * ( tr.m_crownLo + tr.m_crownHi ), slab = 0.06f * tr.m_height;
        float         drawn = 0.0f;
        for ( const Vector3 &v : shape )
        {
            const Vector3 p = Vector3Transform( v, m );
            if ( std::fabs( p.y - yMid ) < slab ) drawn = std::max( drawn, Vector2Distance( { p.x, p.z }, tr.m_crownOff ) );
        }
        const float meets = crownReach( tr, yMid );
        if ( std::getenv( "EVERGREEN_TREE_PROFILE" ) )
            for ( float f = 0.0f; f <= 1.0f; f += 0.05f )
            {
                float r = 0.0f;
                for ( const Vector3 &v : shape )
                {
                    const Vector3 p = Vector3Transform( v, m );
                    if ( std::fabs( p.y - f * tr.m_height ) < 0.025f * tr.m_height ) r = std::max( r, Vector2Distance( { p.x, p.z }, tr.m_crownOff ) );
                }
                log.info( "%s h %.1f sx %.2f  %.2f: drawn %.2f  meets %.2f", wt.m_name, tr.m_height, tr.m_scale.x, f, r / tr.m_scale.x, crownReach( tr, f * tr.m_height ) / tr.m_scale.x );
            }
        if ( tr.m_crownLo > 0.1f * tr.m_height && tr.m_form != TreeFormE::CONIFER )
        {
            // Below the drawn crown only the trunk and its limbs: nothing there slows the ball.
            const float yLow = tr.m_crownLo - 0.05f * tr.m_height;
            float       low = 0.0f;
            for ( const Vector3 &v : shape )
            {
                const Vector3 p = Vector3Transform( v, m );
                if ( std::fabs( p.y - yLow ) < slab * 0.5f ) low = std::max( low, Vector2Distance( { p.x, p.z }, tr.m_crownOff ) );
            }
            log.check( crownReach( tr, yLow ) == 0.0f && low < 0.6f * drawn, "under the %s's crown (%.1f m) only the trunk: drawn %.1f m wide", wt.m_name,
                       yLow, low );
        }
        log.check( drawn > 0.0f && meets > 0.75f * drawn && meets < 1.3f * drawn, "the %s's crown is met as drawn: %.1f m wide at %.1f m (drawn %.1f m)",
                   wt.m_name, meets, yMid, drawn );
        // Two flights past the crown's middle at that height: one through the drawn crown, one just beside it.
        auto fly = [&]( float side, bool trees ) -> std::pair<bool, float>
        {
            const Vector3 centre = { tr.m_pos.x + tr.m_crownOff.x, tr.m_pos.y + yMid, tr.m_pos.z + tr.m_crownOff.y };
            const float   run = std::max( drawn, meets ) + 2.5f, speed = 30.0f, g = 9.81f;
            const Vector3 dir = { 1.0f, 0.0f, 0.0f }, lat = { 0.0f, 0.0f, 1.0f };
            BallS         b;
            launchBall( b, centre - dir * run + lat * side, dir * speed + Vector3{ 0.0f, g * run / speed, 0.0f }, { 0, 0, 0 } );
            BallWorldS w;
            w.m_terrain = &t;
            w.m_trees = trees;
            std::vector<BallEventS> ev;
            for ( int i = 0; i < 400 && b.m_phase == BallPhaseE::FLIGHT && Vector3DotProduct( b.m_pos - centre, dir ) < run; ++i )
                stepBall( b, w, PhysicsStep, &ev );
            bool leaves = false;
            for ( const BallEventS &e : ev ) leaves = leaves || e.m_kind == BallEventE::LEAVES || e.m_kind == BallEventE::TRUNK;
            return { leaves, Vector3Length( b.m_vel ) };
        };
        // (The air alone slows the ball a little: the flight beside the crown is compared with one without trees.)
        const auto through = fly( 0.5f * drawn, true ), beside = fly( drawn + 0.6f, true ), free = fly( drawn + 0.6f, false );
        log.check( through.first && through.second < free.second - 3.0f, "a ball through the drawn %s crown is slowed (%.1f m/s, %.1f without trees)",
                   wt.m_name, through.second, free.second );
        log.check( !beside.first && beside.second > free.second - 0.05f, "a ball just beside the drawn %s crown flies on (%.1f m/s, %.1f without trees)",
                   wt.m_name, beside.second, free.second );
    }
}

void physicsSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    // Carries.
    for ( int c = 0; c < putterIndex(); ++c )
    {
        const ClubS &k = club( c );
        const BallS  b = flyFlat( fullShot( c ) );
        const float  carry = Vector3Length( { b.m_landing.x, 0, b.m_landing.z } );
        const float  total = Vector3Length( { b.m_pos.x, 0, b.m_pos.z } );
        log.check( std::fabs( carry - k.m_carry ) < k.m_carry * 0.04f + 1.0f,
                   "%-3s carry %.1f m (table %.0f), total %.1f m, apex %.1f m", k.m_short, carry, k.m_carry, total, b.m_apex );
        log.check( b.m_phase == BallPhaseE::REST, "%-3s comes to rest (%.1f s)", k.m_short, b.m_time );
    }
    {
        const BallS b = flyFlat( fullShot( 0 ) );
        log.check( b.m_landing.z > 220.0f && b.m_landing.z < 240.0f, "the average driver carries about 230 m (%.1f)", b.m_landing.z );
    }
    // Spin.
    {
        const BallS lo = flyFlat( fullShot( 6, 0.0f, { 0.0f, 0.8f } ) ), hi = flyFlat( fullShot( 6, 0.0f, { 0.0f, -0.8f } ) );
        log.check( hi.m_apex > lo.m_apex, "backspin flies higher (apex %.1f vs topspin %.1f)", hi.m_apex, lo.m_apex );
        const float rollLo = lo.m_pos.z - lo.m_landing.z, rollHi = hi.m_pos.z - hi.m_landing.z;
        log.check( rollLo > rollHi, "topspin rolls further (%.1f m vs %.1f m)", rollLo, rollHi );
        const BallS draw = flyFlat( fullShot( 6, 0.0f, { -1.0f, 0.0f } ) ), fade = flyFlat( fullShot( 6, 0.0f, { 1.0f, 0.0f } ) );
        log.check( draw.m_landing.x > 2.0f && fade.m_landing.x < -2.0f, "draw curves left (x %.1f), fade right (x %.1f)",
                   draw.m_landing.x, fade.m_landing.x );
        const BallS hook = flyFlat( fullShot( 0, 1.5f ) ), slice = flyFlat( fullShot( 0, -1.5f ) );
        log.check( hook.m_landing.x > 5.0f && slice.m_landing.x < -5.0f, "early click hooks left (x %.1f), late slices right (x %.1f)",
                   hook.m_landing.x, slice.m_landing.x );
    }
    // Wind.
    {
        Wind tail, head, cross;
        tail.steady( { 0, 0, 6 } );
        head.steady( { 0, 0, -6 } );
        cross.steady( { 6, 0, 0 } );
        const float calm = flyFlat( fullShot( 3 ) ).m_landing.z;
        const float t = flyFlat( fullShot( 3 ), &tail ).m_landing.z, h = flyFlat( fullShot( 3 ), &head ).m_landing.z;
        const float x = flyFlat( fullShot( 3 ), &cross ).m_landing.x;
        log.check( t > calm + 3.0f && h < calm - 5.0f, "tailwind carries further (%.1f), headwind shorter (%.1f), calm %.1f", t, h, calm );
        log.check( x > 5.0f, "wind to the left carries the ball left (x %.1f)", x );
    }

    // On the real holes.
    const CourseSpecS &c = course( 0 );
    if ( c.m_holes.size() < 2 )
    {
        log.check( false, "the first course has its holes" );
        return;
    }
    // The checks use two holes by name (the course's order may change).
    auto holeNamed = [&]( const char *name ) -> const HoleSpecS &
    {
        for ( const HoleSpecS &h : c.m_holes )
            if ( h.m_nameDe == name ) return h;
        return c.m_holes[0];
    };
    Terrain pond;
    pond.build( holeNamed( "Lindenteich" ) );
    {
        // Into the pond: a 7 iron at half power from the tee.
        HolePlay play;
        play.start( pond, 3 );
        ShotSetupS s;
        s.m_club = 6;
        s.m_aim = std::atan2( 2.0f, 80.0f );
        SwingResultS sw;
        sw.m_power = 0.6f;
        play.hit( computeLaunch( s, sw, averageCharacter(), SurfaceE::TEE ) );
        OutcomeE o = OutcomeE::NONE;
        std::vector<BallEventS> pev;
        for ( int i = 0; i < 60 * 40 && o == OutcomeE::NONE; ++i ) o = play.update( 1.0f / 60.0f, &pev );
        const Vector3 p = play.ballPos();
        log.info( "landed at %.1f, %.1f", play.lastLanding().x, play.lastLanding().z );
        log.check( o == OutcomeE::WATER, "half a 7 iron over the pond splashes in" );
        log.check( play.strokes() == 2, "... one stroke and one penalty (%d)", play.strokes() );
        log.check( pond.surfaceAt( p.x, p.z ) != SurfaceE::WATER && pond.waterLevelAt( p.x, p.z ) <= Terrain::NoWater,
                   "... dropped on dry ground (%.1f, %.1f: %s)", p.x, p.z, surfaceName( pond.surfaceAt( p.x, p.z ) ) );
    }
    {
        // Out of bounds: the driver hard left.
        Terrain t2;
        t2.build( holeNamed( "Waldknick" ) );
        HolePlay play;
        play.start( t2, 3 );
        ShotSetupS s;
        s.m_club = 0;
        s.m_aim = 1.1f;
        SwingResultS sw;
        play.hit( computeLaunch( s, sw, averageCharacter(), SurfaceE::TEE ) );
        OutcomeE o = OutcomeE::NONE;
        for ( int i = 0; i < 60 * 60 && o == OutcomeE::NONE; ++i ) o = play.update( 1.0f / 60.0f, nullptr );
        log.check( o == OutcomeE::OB || o == OutcomeE::REST, "a driver hard left ends (%d)", static_cast<int>( o ) );
        if ( o == OutcomeE::OB )
            log.check( play.strokes() == 2 && Vector3Distance( play.ballPos(), play.shotOrigin() ) < 0.5f,
                       "... out of bounds: stroke and distance, back on the tee (%d strokes)", play.strokes() );
        else
            log.info( "(the trees held it: lies on %s)", surfaceName( play.lie() ) );
    }
    {
        // Putting on the first green: holed at the right pace, past it when too hard; a lip-out somewhere.
        const Vector3 pin = pond.pin();
        HolePlay      play;
        play.start( pond, 3 );
        play.placeBall( { pin.x - 0.4f, pin.z - 2.5f } );
        log.check( play.lie() == SurfaceE::PUTTING_GREEN, "the ball lies on the green 2.5 m from the pin" );
        Autopilot pilot( 1.0f, 5 );
        const ShotPlanS plan = pilot.plan( play, averageCharacter() );
        SwingResultS    sw;
        sw.m_power = plan.m_power;
        play.hit( computeLaunch( plan.m_setup, sw, averageCharacter(), play.lie() ) );
        OutcomeE o = OutcomeE::NONE;
        for ( int i = 0; i < 60 * 30 && o == OutcomeE::NONE; ++i ) o = play.update( 1.0f / 60.0f, nullptr );
        log.check( o == OutcomeE::HOLED, "the planned putt drops (power %.2f of %.0f m)", plan.m_power, plan.m_setup.m_puttRange );

        int  lips = 0, holed = 0, past = 0;
        for ( float off = -0.06f; off <= 0.06f; off += 0.01f )
            for ( float pace : { 1.5f, 2.2f, 3.0f } )
            {
                HolePlay p2;
                p2.start( pond, 3 );
                p2.placeBall( { pin.x, pin.z - 2.0f } );
                BallS b;
                launchBall( b, p2.ballPos(), { off * pace, 0.0f, pace }, { 0, 0, 0 } );
                BallWorldS w = p2.world();
                w.m_flagstick = false;
                std::vector<BallEventS> ev;
                while ( b.m_phase == BallPhaseE::ROLL && b.m_time < 20.0f ) stepBall( b, w, PhysicsStep, &ev );
                for ( const BallEventS &e : ev ) lips += e.m_kind == BallEventE::LIP_OUT;
                holed += b.m_phase == BallPhaseE::HOLED;
                past += b.m_phase == BallPhaseE::REST;
            }
        log.check( lips > 0 && holed > 0 && past > 0, "putts at the cup: %d holed, %d lip-outs, %d past", holed, lips, past );
    }
    {
        // A tree: a low shot straight at a trunk bounces back.
        const std::vector<TreeS> &trees = pond.trees();
        bool                      tested = false;
        for ( const TreeS &t : trees )
        {
            if ( t.m_conifer ) continue;
            HolePlay play;
            play.start( pond, 3 );
            BallS b;
            launchBall( b, t.m_pos + Vector3{ 0, 1.0f, -6.0f }, { 0, 1.0f, 25.0f }, { 0, 0, 0 } );
            BallWorldS w = play.world();
            std::vector<BallEventS> ev;
            for ( int i = 0; i < 240 && b.m_phase == BallPhaseE::FLIGHT; ++i ) stepBall( b, w, PhysicsStep, &ev );
            bool trunk = false;
            for ( const BallEventS &e : ev ) trunk = trunk || e.m_kind == BallEventE::TRUNK;
            log.check( trunk && b.m_vel.z < 0.0f, "a ball at a trunk bounces back (vz %.1f)", b.m_vel.z );
            tested = true;
            break;
        }
        if ( !tested ) log.check( false, "a broadleaf tree to test" );
        // Through a crown: slowed.
        for ( const TreeS &t : trees )
        {
            if ( t.m_conifer ) continue;
            BallS b;
            launchBall( b, t.m_pos + Vector3{ 0, t.m_height * 0.62f, -t.m_crown - 3.0f }, { 0, 0.5f, 40.0f }, { 0, 0, 0 } );
            HolePlay play;
            play.start( pond, 3 );
            BallWorldS w = play.world();
            std::vector<BallEventS> ev;
            for ( int i = 0; i < 120; ++i ) stepBall( b, w, PhysicsStep, &ev );
            bool leaves = false;
            for ( const BallEventS &e : ev ) leaves = leaves || e.m_kind == BallEventE::LEAVES;
            log.check( leaves && Vector3Length( b.m_vel ) < 34.0f, "a ball through a crown is slowed (%.1f m/s from 40)",
                       Vector3Length( b.m_vel ) );
            break;
        }
    }
    treeFormChecks( log );
    {
        // The auto club assist: the suggested club carries the distance, the next shorter one does not.
        int bad = 0;
        for ( float d = 60.0f; d <= 225.0f; d += 7.5f )
        {
            const int  k = suggestClub( d, SurfaceE::FAIRWAY, false, averageCharacter(), 0.0f );
            ShotSetupS s;
            s.m_club = k;
            const float carry = nominalCarry( s, averageCharacter(), SurfaceE::FAIRWAY );
            s.m_club = k + 1;
            const float shorter = k + 1 < putterIndex() ? nominalCarry( s, averageCharacter(), SurfaceE::FAIRWAY ) : 0.0f;
            const bool  fits = carry >= d * 0.9f && ( k == 1 || shorter < d );
            if ( !fits )
            {
                ++bad;
                log.info( "%.0f m: %s carries %.0f m", d, club( k ).m_short, carry );
            }
        }
        log.check( bad == 0, "auto club fits the distance from 60 to 225 m (%d misfits)", bad );
        const int fromTee = suggestClub( 300.0f, SurfaceE::TEE, true, averageCharacter(), 0.0f );
        const int fromSand = suggestClub( 200.0f, SurfaceE::BUNKER, false, averageCharacter(), 0.0f );
        log.check( fromTee == 0 && club( fromSand ).m_kind != ClubKindE::WOOD,
                   "a long hole takes the driver from the tee, no wood from the sand (%s, %s)", club( fromTee ).m_short,
                   club( fromSand ).m_short );
        const int into = suggestClub( 150.0f, SurfaceE::FAIRWAY, false, averageCharacter(), -6.0f );
        const int down = suggestClub( 150.0f, SurfaceE::FAIRWAY, false, averageCharacter(), 6.0f );
        log.check( into < down, "into the wind it takes more club (%s against %s downwind)", club( into ).m_short, club( down ).m_short );
    }
    {
        // The meter's metre scale: the carry it promises for a power is what the ball does (flat, calm, a perfect strike).
        int bad = 0, n = 0;
        for ( int ci : { 0, 7, putterIndex() - 2 } )
            for ( float power : { 0.4f, 0.7f, 1.0f } )
            {
                ShotSetupS s;
                s.m_club = ci;
                SwingResultS sw;
                sw.m_power = power;
                const BallS  b = flyFlat( computeLaunch( s, sw, averageCharacter(), SurfaceE::FAIRWAY ) );
                const float  flown = Vector3Length( { b.m_landing.x, 0, b.m_landing.z } );
                const float  said = distanceAtPower( s, averageCharacter(), SurfaceE::FAIRWAY, power );
                const bool   fits = std::fabs( flown - said ) <= 0.03f * said;
                bad += fits ? 0 : 1;
                ++n;
                log.check( fits, "meter scale %-3s at %.0f %%: says %.1f m, flies %.1f m", club( ci ).m_short, power * 100.0f, said, flown );
            }
        log.check( bad == 0, "the meter's metres match the flown carry within 3 %% (%d of %d off)", bad, n );
        // A putt rolls what the scale says.
        ShotSetupS pu;
        pu.m_club = putterIndex();
        pu.m_type = ShotTypeE::PUTT;
        pu.m_puttRange = 10.0f;
        log.check( std::fabs( distanceAtPower( pu, averageCharacter(), SurfaceE::PUTTING_GREEN, 0.5f ) - 5.0f ) < 1e-3f, "a putt scale: half of 10 m is 5 m" );
    }
    {
        // Left and right: the offset against the pin along the line of play.
        const PinOffsetS shortRight = pinOffset( { 0, 0, 0 }, { 0, 0, 100 }, { -5, 0, 90 } );
        const PinOffsetS longLeft = pinOffset( { 0, 0, 0 }, { 0, 0, 100 }, { 5, 0, 110 } );
        const PinOffsetS facingX = pinOffset( { 0, 0, 0 }, { 100, 0, 0 }, { 90, 0, 5 } );
        log.check( shortRight.m_right > 4.9f && shortRight.m_along < -9.9f, "facing +z, -x is right and the ball is short (%.1f, %.1f)", shortRight.m_right, shortRight.m_along );
        log.check( longLeft.m_right < -4.9f && longLeft.m_along > 9.9f, "facing +z, +x is left and the ball is long (%.1f, %.1f)", longLeft.m_right, longLeft.m_along );
        log.check( facingX.m_right > 4.9f && facingX.m_along < -9.9f, "facing +x, +z is right (%.1f, %.1f)", facingX.m_right, facingX.m_along );
        // The aim read-out: turning the aim like the left key (the aim grows) puts the line left of the pin.
        const float      aim = 0.1f;
        const PinOffsetS turnedLeft = pinOffset( { 0, 0, 0 }, { 0, 0, 100 }, Vector3{ std::sin( aim ), 0.0f, std::cos( aim ) } * 100.0f );
        const PinOffsetS turnedRight = pinOffset( { 0, 0, 0 }, { 0, 0, 100 }, Vector3{ std::sin( -aim ), 0.0f, std::cos( -aim ) } * 100.0f );
        log.check( turnedLeft.m_right < -9.0f && turnedRight.m_right > 9.0f, "the aim read-out: left of the pin is negative (%.1f), right positive (%.1f)",
                   turnedLeft.m_right, turnedRight.m_right );
    }
    {
        // The meter: a click at the line is perfect, an early one hooks, no third click is a miss; two clicks do it alone.
        SwingMeter m;
        m.arm( 0.06f, 1.0f, false, 0.7f );
        m.click();
        for ( int i = 0; i < 48; ++i ) m.update( 1.0f / 60.0f );
        m.click();
        const float p = m.power();
        while ( m.marker() > 0.02f ) m.update( 1.0f / 240.0f );
        m.click();
        log.check( m.state() == SwingMeter::StateE::DONE && m.result().m_error > 0.0f && std::fabs( p - 0.8f ) < 0.03f,
                   "meter: power %.2f, a click just before the line is a little early (%.2f)", p, m.result().m_error );
        m.arm( 0.06f, 1.0f, false, -1.0f );
        m.click();
        for ( int i = 0; i < 400 && m.state() != SwingMeter::StateE::DONE; ++i ) m.update( 1.0f / 60.0f );
        log.check( m.result().m_missed && m.result().m_power > 0.99f, "meter: no clicks: full power turns by itself, then a miss" );
        m.arm( 0.06f, 1.0f, true, -1.0f );
        m.click();
        for ( int i = 0; i < 30; ++i ) m.update( 1.0f / 60.0f );
        m.click();
        for ( int i = 0; i < 400 && m.state() != SwingMeter::StateE::DONE; ++i ) m.update( 1.0f / 60.0f );
        log.check( m.state() == SwingMeter::StateE::DONE && m.result().m_error == 0.0f, "two-click assist: the accuracy is done for the player" );
    }
}

const SimSuiteRegistrarS g_physics( "physics", &physicsSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
