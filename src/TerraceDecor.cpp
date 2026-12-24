/**
 * @file TerraceDecor.cpp
 * @brief The player's pieces on the terrace, merged on a worker (TerraceDecor.h).
 * @author Rene Weller
 */
#include "TerraceDecor.h"

#include "MathUtil.h"
#include "Renderer.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return a dice from a number, 0..1 */
float hash( int i )
{
    return static_cast<float>( ( static_cast<unsigned>( i ) * 2654435761u ) >> 12 & 1023u ) / 1023.0f;
}

/** @return a mesh, nothing for no triangles */
Mesh meshOf( const MeshBuilder &mb )
{
    return mb.empty() ? Mesh{} : mb.build();
}

}   // namespace

TerraceDecor::~TerraceDecor()
{
    if ( m_job.valid() ) m_job.wait();
}

void TerraceDecor::want( const TerraceViewS &v )
{
    m_want = v;
    if ( !m_asked ) m_firstNow = !IsWindowReady() || GetTime() < 3.0;
    m_asked = true;
    if ( m_job.valid() || ( m_now && m_now->m_view == m_want ) ) return;
    m_making = m_want;
    m_job = std::async( std::launch::async,
                        [this]()
                        {
                            MeshBuilder::deferUploads( true );
                            std::unique_ptr<BuiltS> b = build( m_making, m_cache );
                            MeshBuilder::deferUploads( false );
                            return b;
                        } );
}

int TerraceDecor::itemAt( const TerraceViewS &v, int place )
{
    const bool taken = v.m_tableTaken && place == static_cast<int>( TerracePlaceE::TABLE );
    return taken ? 0 : v.m_layout.m_item[place];
}

void TerraceDecor::makeShapes( const TerraceViewS &v, CacheT &cache )
{
    std::vector<std::pair<int, std::shared_ptr<TerraceShapeS>>> todo;
    for ( int place = 0; place < TerracePlaces; ++place )
    {
        const int                             item = itemAt( v, place );
        std::shared_ptr<const TerraceShapeS> *slot = item > 0 ? &cache[item * 4 + v.m_season] : nullptr;
        if ( !slot || *slot ) continue;
        auto made = std::make_shared<TerraceShapeS>();
        *slot = made;
        todo.emplace_back( item, made );
    }
    // A whole terrace (the game's start): several hands, each takes the next piece. One piece: this worker alone.
    std::atomic<size_t> next{ 0 };
    auto                work = [&]()
    {
        for ( size_t i = next++; i < todo.size(); i = next++ )
            terraceShape( *todo[i].second, todo[i].first, v.m_season );
    };
    std::vector<std::future<void>> hands;
    for ( size_t k = 1; k < std::min<size_t>( 4, todo.size() ); ++k )
        hands.push_back( std::async( std::launch::async, work ) );
    work();
    for ( std::future<void> &h : hands ) h.get();
}

std::unique_ptr<TerraceDecor::BuiltS> TerraceDecor::build( const TerraceViewS &v, CacheT &cache )
{
    auto        out = std::make_unique<BuiltS>();
    MeshBuilder plain, soft, lamp;
    out->m_view = v;
    if ( cache.size() > 90 ) cache.clear();
    makeShapes( v, cache );
    for ( int place = 0; place < TerracePlaces; ++place )
    {
        const int item = itemAt( v, place );
        if ( item <= 0 ) continue;
        const std::shared_ptr<const TerraceShapeS> &shape = cache[item * 4 + v.m_season];
        const Vector3                               at = terraceFoot( place, v.m_snowman );
        const float  yaw = terraceYaw( place, v.m_layout.m_turn[place] ) + shape->m_front;
        const Matrix m = MatrixMultiply( MatrixRotateY( yaw ), MatrixTranslate( at.x, at.y, at.z ) );
        plain.append( shape->m_plain, m );
        soft.append( shape->m_soft, m );
        lamp.append( shape->m_lamp, m );
        if ( place == static_cast<int>( TerracePlaceE::LAWN ) )
        {
            MeshBuilder hump;
            terraceHump( hump, v.m_season );
            plain.append( hump, MatrixTranslate( at.x, at.y, at.z ) );
        }
        for ( const TerraceMoverS &s : shape->m_movers )
        {
            MoverS d;
            d.m_how.m_look = s.m_look, d.m_how.m_pivot = s.m_pivot, d.m_how.m_mode = s.m_mode;
            d.m_how.m_amount = s.m_amount, d.m_how.m_speed = s.m_speed,
            d.m_how.m_phase = s.m_phase + 0.7f * static_cast<float>( place );
            d.m_mesh = meshOf( s.m_mesh );
            d.m_frame = m;
            out->m_movers.push_back( std::move( d ) );
        }
        for ( TerraceGlowS g : shape->m_glow )
        {
            g.m_at = Vector3Transform( g.m_at, m );
            out->m_glow.push_back( g );
        }
        const int  who = terraceItem( item ).m_companion;
        const bool lies = std::any_of( out->m_beds.begin(), out->m_beds.end(), [who]( const TerraceBedS &b )
                                       { return b.m_companion == who; } );   // two beds: it is in one of them
        if ( who >= 0 && !lies && shape->m_bed.y >= 0.0f && ( v.m_there >> who & 1u ) )
            out->m_beds.push_back( { who, Vector3Transform( shape->m_bed, m ), yaw } );
    }
    out->m_plain = meshOf( plain );
    out->m_soft = meshOf( soft );
    out->m_lamp = meshOf( lamp );
    return out;
}

void TerraceDecor::release( BuiltS &b )
{
    auto un = []( Mesh &m )
    {
        if ( m.vertexCount > 0 ) UnloadMesh( m );
        m = Mesh{};
    };
    un( b.m_plain ), un( b.m_soft ), un( b.m_lamp );
    for ( MoverS &d : b.m_movers ) un( d.m_mesh );
}

void TerraceDecor::take( bool wait )
{
    if ( !m_job.valid() || ( !wait && m_job.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready ) )
        return;
    std::unique_ptr<BuiltS> b = m_job.get();
    for ( Mesh *m : { &b->m_plain, &b->m_soft, &b->m_lamp } )
        if ( m->vertexCount > 0 ) uploadPending( *m );
    for ( MoverS &d : b->m_movers )
        if ( d.m_mesh.vertexCount > 0 ) uploadPending( d.m_mesh );
    if ( m_now ) release( *m_now );
    m_now = std::move( b );
    m_mates.setWinter( m_now->m_view.m_season == 3 );
    m_mates.setBeds( m_now->m_beds );
    if ( !( m_now->m_view == m_want ) ) want( m_want );   // chosen on while it worked
}

void TerraceDecor::update( float dt, Vector3 look )
{
    m_time += dt;
    // Hidden runs are the checks' and wait for the finished picture; so does the game's first one.
    const bool wait = ( IsWindowReady() && IsWindowState( FLAG_WINDOW_HIDDEN ) ) || ( m_firstNow && !m_now );
    take( wait );
    if ( wait ) take( true );   // a second choice while the first was made
    m_mates.update( dt, look );
}

void TerraceDecor::draw( Renderer &r, const Matrix &world, bool evening )
{
    if ( !m_asked ) return;
    if ( !m_now ) take( m_firstNow || IsWindowState( FLAG_WINDOW_HIDDEN ) );
    if ( !m_now ) return;
    const BuiltS   &b = *m_now;
    const bool      shadow = r.inShadowPass();
    static ToonList toon;
    if ( b.m_plain.vertexCount > 0 ) r.draw( b.m_plain, LitModeE::PLAIN, world );
    if ( b.m_lamp.vertexCount > 0 ) r.draw( b.m_lamp, evening ? LitModeE::LAMP : LitModeE::PLAIN, world );
    if ( b.m_soft.vertexCount > 0 ) toon.add( b.m_soft, world, 0, 0.005f );
    for ( const MoverS &d : b.m_movers )
    {
        const bool flame = d.m_how.m_mode == TerraceMoveE::FLAME, note = d.m_how.m_mode == TerraceMoveE::NOTE;
        if ( d.m_mesh.vertexCount <= 0 || ( flame && !evening ) || ( shadow && ( flame || note ) ) )
            continue;   // the fire burns in the evening
        const Matrix at = MatrixMultiply( MatrixMultiply( terraceMoverPose( d.m_how, m_time ), d.m_frame ), world );
        if ( d.m_how.m_look == 1 )
            toon.add( d.m_mesh, at, 0, 0.005f );
        else
            r.draw( d.m_mesh,
                    flame                            ? LitModeE::UNLIT
                    : d.m_how.m_look == 2 && evening ? LitModeE::LAMP
                                                     : LitModeE::PLAIN,
                    at );
    }
    toon.flush( r );
    m_mates.draw( r, world, Vector3Transform( r.cameraPosition(), MatrixInvert( world ) ) );
    if ( shadow || !evening || r.inReflection() || b.m_glow.empty() ) return;
    static std::vector<Vector3> pts;
    static std::vector<Color>   cols;
    static std::vector<float>   rads;
    pts.clear(), cols.clear(), rads.clear();
    for ( size_t i = 0; i < b.m_glow.size(); ++i )
    {
        const TerraceGlowS &g = b.m_glow[i];
        const float         h = hash( static_cast<int>( i ) );
        float               k = 1.0f, size = g.m_size;
        Vector3             at = g.m_at;
        if ( g.m_flicker )
            k = 0.88f +
                0.12f * std::sin( m_time * ( 7.0f + 3.0f * h ) + 9.0f * h ) * std::sin( m_time * 3.1f + 5.0f * h );
        if ( g.m_wander )
        {
            // a firefly: drifts about in its jar, glows up and dies down
            const float t = m_time * ( 0.5f + 0.4f * h );
            at = at + Vector3{ 0.02f * std::sin( t + 9.0f * h ), 0.018f * std::sin( t * 1.4f + 4.0f * h ),
                               0.02f * std::cos( t * 0.9f + 2.0f * h ) };
            const float p = 0.5f + 0.5f * std::sin( m_time * ( 1.1f + h ) + 17.0f * h );
            k = 0.12f + 0.88f * p * p;
        }
        pts.push_back( Vector3Transform( at, world ) );
        cols.push_back( { g.m_color.r, g.m_color.g, g.m_color.b,
                          static_cast<unsigned char>( clampf( g.m_color.a * k, 0.0f, 255.0f ) ) } );
        rads.push_back( size * ( 0.9f + 0.1f * k ) );
    }
    r.drawSoftDots( pts.data(), cols.data(), rads.data(), static_cast<int>( pts.size() ) );
}

void TerraceDecor::unload()
{
    if ( m_job.valid() )
    {
        // not on the GPU yet: only the main memory's side to give back
        std::unique_ptr<BuiltS> b = m_job.get();
        release( *b );
    }
    if ( m_now ) release( *m_now );
    m_now.reset();
    m_mates.unload();
    m_asked = false;
}

}   // namespace evergreen
