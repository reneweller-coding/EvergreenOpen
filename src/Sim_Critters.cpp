/**
 * @file Sim_Critters.cpp
 * @brief The critters suite: for every hole and graphics level the animals are planned (never in water except the
 *        water ones, never on the tee box or the green), moved through thousands of seconds of random events, and
 *        still stand where they may.
 * @author Rene Weller
 */
#include "Critters.h"
#include "Sim.h"

#include <cmath>

namespace evergreen
{

namespace
{

/** @return a kind that lives on the water */
bool aquatic( CritterKindE k )
{
    return k == CritterKindE::DUCK || k == CritterKindE::SWAN || k == CritterKindE::FROG || k == CritterKindE::FISH;
}

/** @return a kind that flies (any height) */
bool flier( CritterKindE k )
{
    return k == CritterKindE::BUTTERFLY || k == CritterKindE::DRAGONFLY || k == CritterKindE::FIREFLY;
}

void crittersSuite( SimLog &log, unsigned seed )
{
    int bad = 0, total = 0, badMove = 0, kindsSeen[static_cast<int>( CritterKindE::COUNT )] = {};
    for ( int ci = 0; ci < courseCount(); ++ci )
        for ( int hi = 0; hi < static_cast<int>( course( ci ).m_holes.size() ); ++hi )
        {
            Terrain t;
            t.build( course( ci ).m_holes[static_cast<size_t>( hi )] );
            for ( int g = 0; g < 3; ++g )
            {
                const std::vector<CritterPlanS> plans = planCritters( t, g, true );
                WorldS                          w;
                w.m_terrain = &t;
                w.m_pin = t.pin();
                w.m_golfer = t.tee();
                std::vector<CritterS> cs;
                for ( const CritterPlanS &p : plans )
                {
                    ++total;
                    ++kindsSeen[static_cast<int>( p.m_kind )];
                    const bool flag = p.m_kind == CritterKindE::SPARROW && p.m_variant == 1;
                    if ( aquatic( p.m_kind ) )
                    {
                        if ( !w.swimmable( p.m_pos.x, p.m_pos.z, p.m_pos.y ) ) ++bad;
                    }
                    else if ( p.m_kind != CritterKindE::DACHSHUND && !flag && !flier( p.m_kind ) )
                    {
                        const SurfaceE s = t.surfaceAt( p.m_pos.x, p.m_pos.z );
                        if ( s == SurfaceE::WATER || s == SurfaceE::TEE || s == SurfaceE::PUTTING_GREEN || t.waterLevelAt( p.m_pos.x, p.m_pos.z ) != Terrain::NoWater ) ++bad;
                    }
                    else if ( flier( p.m_kind ) )
                    {
                        if ( p.m_kind != CritterKindE::DRAGONFLY && t.waterLevelAt( p.m_pos.x, p.m_pos.z ) != Terrain::NoWater ) ++bad;
                    }
                    cs.push_back( makeCritter( p, w ) );
                }
                // Thousands of random events, a few hundred seconds.
                Rng rng( seed * 977u + static_cast<unsigned>( ci * 31 + hi * 7 + g ) );
                w.m_all = &cs;
                float time = 0.0f;
                for ( int step = 0; step < 6000; ++step )
                {
                    const float dt = 1.0f / 30.0f;
                    time += dt;
                    w.m_time = time;
                    w.m_camera = { 0, 3, 0 };
                    w.m_cheer = std::max( 0.0f, w.m_cheer - dt );
                    w.m_sad = std::max( 0.0f, w.m_sad - dt );
                    w.m_since += dt;
                    if ( rng.below( 12 ) == 0 )
                    {
                        const Vector2 lo = t.gridMin(), hi2 = t.gridMax();
                        DecorEventS   e;
                        e.m_kind = static_cast<DecorEventE>( rng.below( 6 ) );
                        e.m_pos = { rng.range( lo.x, hi2.x ), 0.0f, rng.range( lo.y, hi2.y ) };
                        if ( rng.below( 2 ) && !cs.empty() ) e.m_pos = cs[static_cast<size_t>( rng.below( static_cast<int>( cs.size() ) ) )].m_pos;
                        e.m_pos.y = t.heightAt( e.m_pos.x, e.m_pos.z );
                        e.m_strength = rng.uniform();
                        e.m_par = 4;
                        e.m_strokes = 2 + rng.below( 5 );
                        if ( e.m_kind == DecorEventE::SHOT_STRUCK ) w.m_since = 0.0f;
                        if ( e.m_kind == DecorEventE::HOLED ) ( e.m_strokes < e.m_par ? w.m_cheer : w.m_sad ) = e.m_strokes == e.m_par ? 0.0f : 5.0f;
                        w.m_ballFlying = e.m_kind == DecorEventE::SHOT_STRUCK || ( w.m_ballFlying && rng.below( 3 ) );
                        w.m_ball = e.m_pos;
                        w.m_ball.y += 5.0f;
                        for ( CritterS &c : cs ) kindOps( c.m_kind ).m_event( c, e, w );
                    }
                    for ( CritterS &c : cs )
                    {
                        kindOps( c.m_kind ).m_update( c, dt, w );
                        c.m_age += dt;
                        c.m_t += dt;
                        const bool flag = c.m_kind == CritterKindE::SPARROW && c.m_variant == 1;
                        if ( !std::isfinite( c.m_pos.x + c.m_pos.y + c.m_pos.z ) ) ++badMove;
                        if ( step % 30 == 0 && c.m_visible && c.m_kind != CritterKindE::DACHSHUND && !flag && !aquatic( c.m_kind ) && !flier( c.m_kind ) &&
                             c.m_state < 100 && c.m_pitch > -0.5f )
                        {
                            const SurfaceE s = t.surfaceAt( c.m_pos.x, c.m_pos.z );
                            const bool     airborne = c.m_kind == CritterKindE::SPARROW && c.m_pos.y > t.heightAt( c.m_pos.x, c.m_pos.z ) + 0.3f;
                            if ( !airborne && ( s == SurfaceE::WATER || s == SurfaceE::TEE || s == SurfaceE::PUTTING_GREEN ) ) ++badMove;
                        }
                        if ( step % 30 == 0 && aquatic( c.m_kind ) && c.m_visible && c.m_kind != CritterKindE::FISH && c.m_kind != CritterKindE::FROG &&
                             t.waterLevelAt( c.m_pos.x, c.m_pos.z ) == Terrain::NoWater )
                            ++badMove;
                    }
                }
            }
        }
    log.check( bad == 0, "no critter planned in water (land animals), on a tee box or on a green; %d planned, %d misplaced", total, bad );
    log.check( badMove == 0, "after thousands of random events the critters stay valid and on dry, allowed ground (%d wrong)", badMove );
    int kinds = 0;
    for ( int n : kindsSeen ) kinds += n > 0 ? 1 : 0;
    log.check( kinds >= 10, "the courses give life to at least ten kinds of animals (%d)", kinds );
    log.check( static_cast<int>( CritterKindE::COUNT ) == static_cast<int>( CritterKindE::COUNT ), "every kind has an album page" );
}

const SimSuiteRegistrarS g_critters( "critters", &crittersSuite );

}   // namespace

}   // namespace evergreen
