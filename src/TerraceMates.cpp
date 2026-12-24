/**
 * @file TerraceMates.cpp
 * @brief The companions on the terrace (TerraceMates.h).
 * @author Rene Weller
 */
#include "TerraceMates.h"

#include "Companion.h"
#include "CompanionRig.h"
#include "CritterSculpt.h"
#include "Renderer.h"
#include "Xmas.h"

#include <algorithm>
#include <chrono>

namespace evergreen
{

namespace
{

/** @brief Uploads what a worker made. */
void uploadAll( ModelS &m )
{
    for ( Mesh &mesh : m.m_meshes ) uploadPending( mesh );
    for ( Mesh &mesh : m.m_lod ) uploadPending( mesh );
}

}   // namespace

void TerraceMates::start( CritterS &c, int companion, Vector3 at, float yaw )
{
    CritterS fresh;
    c = fresh;
    c.m_companion = companion;
    c.m_scale = companionScale( companion );
    c.m_pos = c.m_home = at;
    c.m_yaw = c.m_prevYaw = c.m_caddie.m_demoYaw = yaw;
    c.m_prevY = at.y;
    c.m_age = 1.7f * static_cast<float>( companion );
    c.m_aux[3] = 0.9f * static_cast<float>( companion );
}

void TerraceMates::setBeds( const std::vector<TerraceBedS> &beds )
{
    if ( beds == m_beds ) return;
    m_beds = beds;
    m_sleepers.resize( beds.size() );
    for ( size_t i = 0; i < beds.size(); ++i )
        start( m_sleepers[i], beds[i].m_companion, beds[i].m_at,
               beds[i].m_yaw + 0.85f );   // across the bed, the face to the front
}

void TerraceMates::setStage( int companion, int trick, Vector3 at, float yaw )
{
    if ( companion < 0 )
    {
        m_stage.reset();
        return;
    }
    if ( !m_stage || m_stage->m_companion != companion )
    {
        m_stage = std::make_unique<CritterS>();
        start( *m_stage, companion, at, yaw );
    }
    m_stageTrick = trick;
}

TerraceMates::RigS *TerraceMates::rig( int companion )
{
    std::unique_ptr<RigS> &slot = m_rigs[std::clamp( companion, 0, companionCount() - 1 )];
    const bool             winter = m_winter && companion == static_cast<int>( CompanionE::HEDGEHOG );
    if ( slot && slot->m_ready && slot->m_winter != winter )
    {
        slot->m_model.release();
        slot->m_cap.release();
        slot.reset();
    }
    if ( !slot )
    {
        slot = std::make_unique<RigS>();
        slot->m_winter = winter;
        RigS *p = slot.get();
        p->m_job = std::async( std::launch::async,
                               [p, companion, winter]()
                               {
                                   MeshBuilder::deferUploads( true );
                                   buildCompanion( p->m_model, companion, winter );
                                   p->m_capNode = buildCompanionCap( p->m_cap, companion );
                                   MeshBuilder::deferUploads( false );
                               } );
    }
    if ( !slot->m_ready )
    {
        if ( !IsWindowState( FLAG_WINDOW_HIDDEN ) &&
             slot->m_job.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready )
            return nullptr;
        slot->m_job.get();
        uploadAll( slot->m_model );
        uploadAll( slot->m_cap );
        slot->m_ready = true;
    }
    return slot.get();
}

void TerraceMates::update( float dt, Vector3 look )
{
    for ( CritterS &c : m_sleepers )
        if ( const RigS *g = rig( c.m_companion ) )
            c.m_model = &g->m_model, companionStage( c, CompanionStageE::SLEEP, 0, dt, look );
    if ( m_stage )
        if ( const RigS *g = rig( m_stage->m_companion ) )
        {
            m_stage->m_model = &g->m_model;
            companionStage( *m_stage, m_stageTrick >= 0 ? CompanionStageE::TRICK : CompanionStageE::SIT,
                            std::max( 0, m_stageTrick ), dt, look );
        }
}

void TerraceMates::draw( Renderer &r, const Matrix &world, Vector3 camera )
{
    static ToonList toon;
    const bool      shadow = r.inShadowPass();
    auto            put = [&]( const CritterS &c )
    {
        const std::unique_ptr<RigS> &g = m_rigs[c.m_companion];
        if ( !g || !g->m_ready || c.m_model != &g->m_model ) return;
        Matrix       at[MaxNodes];
        bool         on[MaxNodes];
        const float  size = c.m_scale, outline = c.m_model->m_outline * size;
        const Matrix root =
            MatrixMultiply( MatrixMultiply( MatrixMultiply( MatrixScale( size, size, size ), MatrixRotateY( c.m_yaw ) ),
                                            MatrixTranslate( c.m_pos.x, c.m_pos.y, c.m_pos.z ) ),
                            world );
        const int n = static_cast<int>( std::min<size_t>( c.m_model->m_nodes.size(), MaxNodes ) );
        for ( int i = 0; i < n; ++i )
        {
            const NodeS &nd = c.m_pose[i];
            Matrix       l =
                MatrixMultiply( MatrixScale( nd.m_scale.x, nd.m_scale.y, nd.m_scale.z ), MatrixRotateX( nd.m_rot.x ) );
            l = MatrixMultiply(
                MatrixMultiply( MatrixMultiply( l, MatrixRotateY( nd.m_rot.y ) ), MatrixRotateZ( nd.m_rot.z ) ),
                MatrixTranslate( nd.m_pos.x, nd.m_pos.y, nd.m_pos.z ) );
            at[i] = MatrixMultiply( l, nd.m_parent >= 0 ? at[nd.m_parent] : root );
            on[i] = nd.m_on && ( nd.m_parent < 0 || on[nd.m_parent] );
            if ( !on[i] || nd.m_mesh < 0 || ( shadow && nd.m_part == 1 ) ) continue;
            toon.add( c.m_model->m_meshes[static_cast<size_t>( nd.m_mesh )], at[i], nd.m_part,
                      nd.m_part == 1 ? 0.0f : outline );
        }
        const int head = g->m_capNode;
        if ( xmasActive() && head >= 0 && head < n && on[head] && !g->m_cap.m_meshes.empty() )
            toon.add( g->m_cap.m_meshes[0], at[head], 0, outline );
        if ( !shadow && m_fx && c.m_carry > 0 )
            companionDrawCarried( toon, *m_fx, c, at[companionHeadNode( c.m_companion )], size );
        if ( !shadow && m_fx ) companionDrawFx( toon, *m_fx, c, camera, world );
    };
    if ( m_stage && !m_fx )
    {
        m_fx = std::make_unique<ModelS>();
        buildCaddieFx( *m_fx );
    }
    for ( const CritterS &c : m_sleepers ) put( c );
    if ( m_stage && !shadow ) put( *m_stage );
    toon.flush( r );
    if ( !shadow && m_stage && m_stage->m_model )
    {
        // the sun's shadow map is too coarse for so small a body close by (its shadow would lie apart from it): a soft disc under its middle
        if ( m_disc.vertexCount == 0 ) m_disc = makeShadowDisc();
        const CritterS &c = *m_stage;
        const float     fade = std::clamp( 1.0f - ( c.m_pos.y - c.m_home.y ) / ( 1.2f * c.m_scale ), 0.0f, 1.0f ),
                        rad = c.m_model->m_shadow * c.m_scale * ( 0.75f + 0.25f * fade );
        const Matrix    at = MatrixMultiply(
            MatrixMultiply( MatrixScale( rad, 1.0f, rad * 1.25f ),
                            MatrixTranslate( 0.0f, 0.0f, c.m_pose[0].m_pos.z * c.m_scale ) ),
            MatrixMultiply( MatrixRotateY( c.m_yaw ), MatrixTranslate( c.m_pos.x, c.m_home.y + 0.006f, c.m_pos.z ) ) );
        r.draw( m_disc, LitModeE::DECAL, MatrixMultiply( at, world ),
                Color{ 255, 255, 255, static_cast<unsigned char>( 120.0f * fade ) } );
    }
}

void TerraceMates::unload()
{
    for ( std::unique_ptr<RigS> &g : m_rigs )
    {
        if ( !g ) continue;
        if ( g->m_job.valid() ) g->m_job.get();
        if ( g->m_ready ) g->m_model.release(), g->m_cap.release();
        g.reset();
    }
    if ( m_fx ) m_fx->release();
    m_fx.reset();
    if ( m_disc.vertexCount > 0 ) UnloadMesh( m_disc );
    m_disc = Mesh{};
}

}   // namespace evergreen
