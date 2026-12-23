/**
 * @file Sim_Photo.cpp
 * @brief The photo suite: what a photo sees (in the picture, behind, too far, behind a hill or a tree), every task's
 *        rule, and that all twelve can be met on the courses; the night's lanterns stand clear of play.
 * @author Rene Weller
 */
#include "Course.h"
#include "Critters.h"
#include "Night.h"
#include "PhotoTasks.h"
#include "Sim.h"
#include "Stickers.h"

#include <cmath>
#include <set>

namespace evergreen
{

namespace
{

/** @return a photo of a thing from some way off, turned to it */
PhotoShotS shotAt( const Terrain &t, const PhotoSubjectS &s, float yaw, float dist, float lift, float dusk )
{
    PhotoShotS p;
    p.m_camera = { s.m_at.x + std::sin( yaw ) * dist, 0.0f, s.m_at.z + std::cos( yaw ) * dist };
    p.m_camera.y = std::max( t.heightAt( p.m_camera.x, p.m_camera.z ), s.m_at.y ) + lift;
    p.m_target = { s.m_at.x, s.m_at.y + s.m_size * 0.5f, s.m_at.z };
    p.m_dusk = dusk;
    p.m_subjects = { s };
    return p;
}

/** @return some camera round the thing meets the task */
bool reachable( int task, const Terrain &t, const PhotoSubjectS &s, float dusk )
{
    for ( float dist : { 3.5f, 6.0f, 8.0f } )
        for ( int a = 0; a < 12; ++a )
            for ( float lift : { 1.2f, 3.0f } )
                if ( photoTaskMet( task, shotAt( t, s, a * 0.5236f, dist, lift, dusk ), t ) ) return true;
    return false;
}

void photoSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    // The rules, on the first hole, looking at the flag.
    Terrain t;
    t.build( course( 0 ).m_holes[0] );
    const PhotoSubjectS flag{ PhotoThingE::FLAG, t.pin(), 2.2f };
    PhotoShotS          p = shotAt( t, flag, 3.14159f, 8.0f, 2.0f, 0.0f );
    log.check( photoSees( p, flag, t ) && photoTaskMet( 11, p, t ) && !photoTaskMet( 3, p, t ), "the flag from 8 m is in the picture" );
    PhotoShotS back = p;
    back.m_target = p.m_camera * 2.0f - p.m_target;
    log.check( !photoSees( back, flag, t ), "not behind the camera's back" );
    log.check( !photoSees( shotAt( t, flag, 3.14159f, 59.0f, 6.0f, 0.0f ), flag, t ), "too small from 59 m" );
    PhotoShotS under = p;
    under.m_camera.y = t.heightAt( under.m_camera.x, under.m_camera.z ) - 3.0f;
    log.check( !photoSees( under, flag, t ), "the ground hides" );
    bool treeHides = false;
    for ( const TreeS &tr : t.trees() )
    {
        const PhotoSubjectS behind{ PhotoThingE::SQUIRREL, { tr.m_pos.x, tr.m_pos.y, tr.m_pos.z + tr.m_crown + 1.0f }, 0.6f };
        PhotoShotS          q = shotAt( t, behind, 3.14159f, 2.0f * tr.m_crown + 3.0f, 1.0f, 0.0f );
        q.m_camera.y = tr.m_pos.y + 0.5f * ( tr.m_crownLo + tr.m_crownHi );
        q.m_target = { behind.m_at.x, q.m_camera.y, behind.m_at.z };
        PhotoSubjectS high = behind;
        high.m_at.y = q.m_camera.y - 0.3f;
        if ( !photoSees( q, high, t ) )
        {
            treeHides = true;
            break;
        }
    }
    log.check( treeHides, "a tree's crown hides what is behind it" );
    PhotoShotS empty = p;
    empty.m_subjects.clear();
    log.check( !photoTaskMet( 5, empty, t ) && !photoTaskMet( 6, empty, t ) && !photoTaskMet( 7, empty, t ), "no snow, no autumn, no evening by summer day" );
    empty.m_winter = empty.m_autumn = true;
    empty.m_dusk = 0.3f;
    log.check( photoTaskMet( 5, empty, t ) && photoTaskMet( 6, empty, t ) && photoTaskMet( 7, empty, t ), "the season and the evening count" );

    // Every task's sticker is in the book's page, in the tasks' order.
    const int page = stickerPageIndex( "page:photos" );
    bool      inBook = page >= 0 && static_cast<int>( stickerPage( page ).m_stickers.size() ) == PhotoTaskCount;
    for ( int i = 0; inBook && i < PhotoTaskCount; ++i ) inBook = stickerPage( page ).m_stickers[static_cast<size_t>( i )].m_id == std::string( "moment:" ) + photoTask( i ).m_id;
    log.check( inBook, "the page of photo tasks holds the twelve stickers" );

    // All twelve can be met somewhere: the season, the evening, then the things on the courses.
    std::set<int> met = { 5, 6, 7 };   // any hole in winter, autumn, evening (the setup's rows)
    bool          lanternsClear = true;
    int           lanterns = 0, holes = 0;
    for ( int c = 0; c < courseCount(); ++c )
        for ( const HoleSpecS &h : course( c ).m_holes )
        {
            t.build( h );
            ++holes;
            const std::vector<Vector3> spots = nightLanternSpots( t );
            lanterns += static_cast<int>( spots.size() );
            for ( const Vector3 &s : spots )
            {
                const SurfaceE f = t.surfaceAt( s.x, s.z );
                lanternsClear = lanternsClear && f != SurfaceE::TEE && f != SurfaceE::FAIRWAY && f != SurfaceE::PUTTING_GREEN && f != SurfaceE::WATER &&
                                f != SurfaceE::BUNKER;
            }
            std::vector<PhotoSubjectS> things = { { PhotoThingE::FLAG, t.pin(), 2.2f }, { PhotoThingE::POSING, t.tee(), 1.3f },
                                                  { PhotoThingE::COMPANION, t.tee(), 0.55f } };
            if ( !spots.empty() ) things.push_back( { PhotoThingE::LANTERN, spots.front(), 1.45f } );
            for ( const DecorSpotS &d : h.m_decor )
                if ( d.m_kind == "bridge" || d.m_kind == "bench" )
                    things.push_back( { d.m_kind == "bridge" ? PhotoThingE::BRIDGE : PhotoThingE::BENCH,
                                        { d.m_pos.x, t.heightAt( d.m_pos.x, d.m_pos.y ), d.m_pos.y }, d.m_kind == "bridge" ? 2.5f : 0.9f } );
            for ( const CritterPlanS &k : planCritters( t, 2, false, {}, course( c ).m_look.m_theme ) )
            {
                const PhotoThingE th = k.m_kind == CritterKindE::BADGER ? PhotoThingE::BADGER
                                       : k.m_kind == CritterKindE::SQUIRREL ? PhotoThingE::SQUIRREL
                                       : k.m_kind == CritterKindE::DUCK ? PhotoThingE::DUCK : PhotoThingE::FLAG;
                if ( th == PhotoThingE::FLAG ) continue;
                const float y = std::max( t.heightAt( k.m_pos.x, k.m_pos.z ), t.waterLevelAt( k.m_pos.x, k.m_pos.z ) );
                things.push_back( { th, { k.m_pos.x, y, k.m_pos.z }, th == PhotoThingE::BADGER ? 0.6f : 0.45f } );
            }
            for ( const PhotoSubjectS &s : things )
                for ( int task : { 0, 1, 2, 3, 4, 8, 9, 10, 11 } )
                    if ( !met.count( task ) && reachable( task, t, s, task == 8 ? 1.0f : 0.0f ) ) met.insert( task );
        }
    for ( int i = 0; i < PhotoTaskCount; ++i ) log.check( met.count( i ) > 0, "task %d (%s) can be met", i, photoTask( i ).m_id );
    log.check( lanternsClear && lanterns > holes * 3, "%d lanterns on %d holes, none on a tee, fairway, green, in sand or water", lanterns, holes );
}

const SimSuiteRegistrarS g_photo( "photo", &photoSuite );

}   // namespace

}   // namespace evergreen
