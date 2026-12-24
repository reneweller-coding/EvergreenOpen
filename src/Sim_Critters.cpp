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

/** @return the place is forbidden ground for a land animal standing there */
bool forbidden( const Terrain &t, Vector3 p )
{
    const SurfaceE s = t.surfaceAt( p.x, p.z );
    return s == SurfaceE::WATER || s == SurfaceE::TEE || s == SurfaceE::PUTTING_GREEN || t.waterLevelAt( p.x, p.z ) != Terrain::NoWater;
}

void crittersSuite( SimLog &log, unsigned seed )
{
    int bad = 0, total = 0, badMove = 0, kindsSeen[static_cast<int>( CritterKindE::COUNT )] = {};
    int reported = 0;
    for ( int ci = 0; ci < courseCount(); ++ci )
        for ( int hi = 0; hi < static_cast<int>( course( ci ).m_holes.size() ); ++hi )
        {
            Terrain t;
            t.build( course( ci ).m_holes[static_cast<size_t>( hi )] );
            const ThemeE theme = course( ci ).m_look.m_theme;
            for ( int g = 0; g < 3; ++g )
            {
                const std::vector<CritterPlanS> plans = planCritters( t, g, true, {}, theme );
                WorldS                          w;
                w.m_terrain = &t;
                w.m_pin = t.pin();
                w.m_golfer = t.tee();
                w.m_theme = theme;
                std::vector<CritterS> cs;
                for ( const CritterPlanS &p : plans )
                {
                    ++total;
                    ++kindsSeen[static_cast<int>( p.m_kind )];
                    bool wrong = false;
                    if ( critterAquatic( p.m_kind ) ) wrong = !w.swimmable( p.m_pos.x, p.m_pos.z, p.m_pos.y );
                    else if ( critterFlier( p.m_kind ) ) wrong = p.m_kind != CritterKindE::DRAGONFLY && t.waterLevelAt( p.m_pos.x, p.m_pos.z ) != Terrain::NoWater;
                    else if ( p.m_kind != CritterKindE::DACHSHUND && !critterPerched( p ) ) wrong = forbidden( t, p.m_pos );
                    if ( wrong )
                    {
                        ++bad;
                        if ( reported++ < 12 )
                            log.info( "  planned wrong: %s hole %d, %s (variant %d) at %.1f %.1f", course( ci ).m_id.c_str(), hi + 1, kindOps( p.m_kind ).m_id, p.m_variant, p.m_pos.x, p.m_pos.z );
                    }
                    cs.push_back( makeCritter( p, w ) );
                }
                if ( !simCourse( ci ) ) continue;   // planned on every course (each part sees all kinds), let loose on this part's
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
                    for ( size_t ii = 0; ii < cs.size(); ++ii )
                    {
                        CritterS &c = cs[ii];
                        kindOps( c.m_kind ).m_update( c, dt, w );
                        c.m_age += dt;
                        c.m_t += dt;
                        bool wrong = !std::isfinite( c.m_pos.x + c.m_pos.y + c.m_pos.z );
                        if ( step % 30 == 0 && c.m_visible && !wrong )
                        {
                            const float ground = t.heightAt( c.m_pos.x, c.m_pos.z );
                            const bool  airborne = c.m_pos.y > ground + 0.3f;   // flying, perched, climbing: not standing anywhere
                            if ( critterAquatic( c.m_kind ) )
                                wrong = c.m_kind != CritterKindE::FISH && c.m_kind != CritterKindE::FROG && t.waterLevelAt( c.m_pos.x, c.m_pos.z ) == Terrain::NoWater;
                            else if ( !critterFlier( c.m_kind ) && c.m_kind != CritterKindE::DACHSHUND && !critterPerched( plans[ii] ) && !airborne && c.m_pitch > -0.5f )
                                wrong = forbidden( t, c.m_pos );
                        }
                        if ( wrong )
                        {
                            ++badMove;
                            if ( reported++ < 12 )
                                log.info( "  moved wrong: %s hole %d, %s (variant %d, state %d) at %.1f %.1f (y %.2f over ground %.2f, home %.1f %.1f)", course( ci ).m_id.c_str(), hi + 1, kindOps( c.m_kind ).m_id, c.m_variant,
                                          c.m_state, c.m_pos.x, c.m_pos.z, c.m_pos.y, t.heightAt( c.m_pos.x, c.m_pos.z ), c.m_home.x, c.m_home.z );
                        }
                    }
                }
            }
        }
    log.check( bad == 0, "no critter planned in water (land animals), on a tee box or on a green; %d planned, %d misplaced", total, bad );
    log.check( badMove == 0, "after thousands of random events the critters stay valid and on dry, allowed ground (%d wrong)", badMove );
    int kinds = 0;
    for ( int n : kindsSeen ) kinds += n > 0 ? 1 : 0;
    log.check( kinds == static_cast<int>( CritterKindE::COUNT ), "the courses give life to every kind of animal (%d of %d)", kinds, static_cast<int>( CritterKindE::COUNT ) );
    bool names = true;
    for ( int k = 0; k < static_cast<int>( CritterKindE::COUNT ); ++k )
    {
        const KindOpsS &o = kindOps( static_cast<CritterKindE>( k ) );
        names = names && o.m_nameDe && *o.m_nameDe && o.m_nameEn && *o.m_nameEn && o.m_descDe && *o.m_descDe && o.m_descEn && *o.m_descEn;
    }
    log.check( names, "every kind has an album page with German and English names and lines" );
}

const SimSuiteRegistrarS g_critters( "critters", &crittersSuite );

}   // namespace

}   // namespace evergreen
