/**
 * @file ClubhouseXmas.cpp
 * @brief The terrace's Christmas things (ClubhouseXmas.h).
 * @author Rene Weller
 */
#include "ClubhouseXmas.h"

#include "Critters.h"
#include "MeshBuilder.h"
#include "Renderer.h"
#include "Xmas.h"
#include "XmasProps.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace evergreen
{

void ClubhouseXmas::startBuild()
{
    if ( m_built || m_job.valid() ) return;
    m_early = !IsWindowReady() || GetTime() < 2.0;
    m_job = std::async( std::launch::async,
                        [this]()
                        {
                            MeshBuilder::deferUploads( true );
                            build();
                            MeshBuilder::deferUploads( false );
                        } );
}

void ClubhouseXmas::build()
{
    MeshBuilder soft, thin, bulbs, over, overBulbs, man, twigs;
    // The wreaths: on the door (seen from the garden) and on the veranda's near post (seen from the title's camera; on the
    // far one it would hide the shelf's medals).
    xmasWreath( soft, { 3.93f, 1.55f, -1.9f }, -Pi * 0.5f, 0.3f );
    xmasWreath( soft, { 2.3f, 1.74f, 2.11f }, Pi, 0.21f );
    // Over the terrace, where the reward's bunting hangs otherwise: pennants and a string of lights.
    const Vector3 a = { 2.3f, 2.32f, 4.65f }, e = { -6.0f, 2.42f, 7.55f };
    xmasPennants( over, a, e, 0.42f, 0.24f );
    xmasLights( over, overBulbs, &m_glow, a - Vector3{ 0.0f, 0.03f, 0.0f }, e - Vector3{ 0.0f, 0.03f, 0.0f }, 0.6f, 0.36f, 0.03f );
    m_glowOver = m_glow.size();
    // Fir garlands with lights from post to post along the railing.
    for ( float x = 3.9f; x - 1.6f > -9.1f; x -= 1.6f )
    {
        const Vector3 p = { x, 0.95f, 7.4f }, q = { x - 1.6f, 0.95f, 7.4f };
        xmasGarland( thin, p, q, 0.2f, 0.05f );
        xmasLights( thin, bulbs, &m_glow, p + Vector3{ 0.0f, 0.0f, -0.05f }, q + Vector3{ 0.0f, 0.0f, -0.05f }, 0.2f, 0.27f, 0.021f );
    }
    // Presents: by the notice board and by the lamp post.
    xmasGift( soft, { 1.5f, 0.0f, 6.66f }, 0.25f, 0.4f, 0 );   // clear of the pot by the board (TerracePlaceE::BOARD)
    xmasGift( soft, { 1.86f, 0.0f, 6.38f }, -0.5f, 0.28f, 4 );
    xmasGift( soft, { -5.35f, 0.0f, 6.95f }, 0.5f, 0.46f, 1 );
    xmasGift( soft, { -4.9f, 0.0f, 6.7f }, -0.3f, 0.3f, 2 );
    xmasSnowman( man, twigs, { -0.5f, -0.95f, 10.2f }, Pi + 0.06f, 1.55f, 0 );   // tall enough to look over the railing
    m_soft = soft.build();
    m_thin = thin.build();
    m_bulbs = bulbs.build();
    m_over = over.build();
    m_overBulbs = overBulbs.build();
    m_snowman = man.build();
    m_twigs = twigs.build();
}

std::vector<Vector3> ClubhouseXmas::corners( bool winter )
{
    ClubhouseXmas x;
    MeshBuilder::deferUploads( true );
    x.build();
    MeshBuilder::deferUploads( false );
    std::vector<Vector3> out;
    for ( Mesh *m : { &x.m_soft, &x.m_thin, &x.m_bulbs, &x.m_over, &x.m_overBulbs, &x.m_snowman, &x.m_twigs } )
    {
        const bool man = m == &x.m_snowman || m == &x.m_twigs;
        for ( int i = 0; i < m->vertexCount && ( winter || !man ); ++i )
            out.push_back( { m->vertices[3 * i], m->vertices[3 * i + 1], m->vertices[3 * i + 2] } );
        UnloadMesh( *m );
        *m = Mesh{};
    }
    return out;
}

void ClubhouseXmas::draw( Renderer &r, const Matrix &world, bool winter, bool evening, float time, bool over )
{
    if ( !xmasActive() ) return;
    if ( !m_built )
    {
        // Switched on in the menu it comes a moment later; at the game's start (and in hidden runs) it is waited for.
        startBuild();
        if ( !m_early && !IsWindowState( FLAG_WINDOW_HIDDEN ) && m_job.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready ) return;
        m_job.get();
        for ( Mesh *m : { &m_soft, &m_thin, &m_bulbs, &m_over, &m_overBulbs, &m_snowman, &m_twigs } ) uploadPending( *m );
        m_built = true;
    }
    if ( r.inShadowPass() )
    {
        r.draw( m_soft, LitModeE::PLAIN, world );
        r.draw( m_thin, LitModeE::PLAIN, world );
        if ( over ) r.draw( m_over, LitModeE::PLAIN, world );
        if ( winter ) r.draw( m_snowman, LitModeE::PLAIN, world );
        return;
    }
    static ToonList toon;
    toon.add( m_soft, world, 0, 0.006f );
    if ( winter ) toon.add( m_snowman, world, 0, 0.008f );
    toon.flush( r );
    r.draw( m_thin, LitModeE::PLAIN, world );
    if ( winter ) r.draw( m_twigs, LitModeE::PLAIN, world );
    r.draw( m_bulbs, LitModeE::UNLIT, world );
    if ( over ) r.draw( m_over, LitModeE::PLAIN, world ), r.draw( m_overBulbs, LitModeE::UNLIT, world );
    if ( r.inReflection() ) return;
    static std::vector<Vector3> pts;
    static std::vector<Color>   cols;
    static std::vector<float>   rads;
    pts.clear(), cols.clear(), rads.clear();
    for ( size_t i = over ? 0 : m_glowOver; i < m_glow.size(); ++i )
    {
        const float h = static_cast<float>( ( static_cast<unsigned>( i ) * 2654435761u ) >> 12 & 1023u ) / 1023.0f;
        const float tw = 0.5f + 0.5f * std::sin( time * ( 0.7f + 1.1f * h ) + 40.0f * h );
        pts.push_back( Vector3Transform( m_glow[i], world ) );
        cols.push_back( { 255, 214, 132, static_cast<unsigned char>( ( 0.3f + 0.7f * tw * tw ) * ( evening ? 135.0f : 70.0f ) ) } );
        rads.push_back( ( evening ? 0.12f : 0.085f ) * ( 0.85f + 0.25f * tw ) );
    }
    if ( !pts.empty() ) r.drawSoftDots( pts.data(), cols.data(), rads.data(), static_cast<int>( pts.size() ) );
}

void ClubhouseXmas::unload()
{
    if ( m_job.valid() ) m_job.get();
    for ( Mesh *m : { &m_soft, &m_thin, &m_bulbs, &m_over, &m_overBulbs, &m_snowman, &m_twigs } )
    {
        if ( m->vertexCount > 0 ) UnloadMesh( *m );
        *m = Mesh{};
    }
    m_glow.clear();
    m_built = false;
}

}   // namespace evergreen
