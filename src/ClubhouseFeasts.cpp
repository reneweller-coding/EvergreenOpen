/**
 * @file ClubhouseFeasts.cpp
 * @brief The terrace's feast things (ClubhouseFeasts.h).
 * @author Rene Weller
 */
#include "ClubhouseFeasts.h"

#include "Audio.h"
#include "Critters.h"
#include "FeastProps.h"
#include "MathUtil.h"
#include "MeshBuilder.h"
#include "Renderer.h"
#include "Weather.h"
#include "Xmas.h"
#include "XmasProps.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace evergreen
{

namespace
{

// The places, all in one spot: whoever moves the terrace's furniture finds them here.
const Vector3   Middle = { 1.32f, 0.0f,
                           4.75f };   ///< the open spot between the cat's bench and the golfers: cake, pig or hare
const Vector3   Aside = { -0.85f, 0.0f,
                          3.0f };   ///< on a birthday the cake has the middle: pig, hare or crook stand before the golfers
const Vector3   StringA = { 2.3f, 2.32f, 4.65f };    ///< flags and lanterns: from the veranda's post ...
const Vector3   StringB = { -6.0f, 2.42f, 7.55f };   ///< ... to the lamp post
const Vector3   OnBench = { 3.66f, 0.48f, 4.5f };    ///< beside the cat
const Vector3   Bush = { 0.9f, 0.68f, 7.0f };        ///< the round bush in its pot by the railing
constexpr float RailY = 1.03f, RailZ = 7.55f;        ///< the railing's top
constexpr float TableY = 0.74f;                      ///< the cake table's top
constexpr float CakeScale = 1.45f;                   ///< the cake is seen from seven metres away

/** @return a point of the string at t (0 .. 1) */
Vector3 stringAt( float t, float sag )
{
    Vector3     p = Vector3Lerp( StringA, StringB, t );
    const float k = 2.0f * t - 1.0f;
    p.y -= sag * ( 1.0f - k * k );
    return p;
}

/** @return a place: turned about y, scaled, moved */
Matrix placed( Vector3 at, float yaw = 0.0f, float scale = 1.0f )
{
    return MatrixMultiply( MatrixMultiply( MatrixScale( scale, scale, scale ), MatrixRotateY( yaw ) ),
                           MatrixTranslate( at.x, at.y, at.z ) );
}

/** @return 0 .. 1, the same for the same number */
float hash01( unsigned i )
{
    unsigned x = i * 2654435761u + 0x9e3779b9u;
    x ^= x >> 16, x *= 0x85ebca6bu, x ^= x >> 13, x *= 0xc2b2ae35u, x ^= x >> 16;
    return static_cast<float>( x & 65535u ) / 65535.0f;
}

}   // namespace

bool ClubhouseFeasts::hangsOver()
{
    return feastActive( FeastE::BIRTHDAY ) || feastActive( FeastE::LANTERN );
}

bool ClubhouseFeasts::makesRoom( FeastE feast )
{
    return feast != FeastE::BIRTHDAY && feastActive( FeastE::BIRTHDAY );
}

void ClubhouseFeasts::start( int feast )
{
    SetS &s = m_set[feast];
    if ( s.m_built || s.m_job.valid() ) return;
    s.m_early = !IsWindowReady() || GetTime() < 2.0;
    s.m_job = std::async( std::launch::async,
                          [feast, &s]()
                          {
                              MeshBuilder::deferUploads( true );
                              build( feast, s );
                              MeshBuilder::deferUploads( false );
                          } );
}

void ClubhouseFeasts::startBuild()
{
    for ( int f = 0; f < static_cast<int>( FeastE::COUNT ); ++f )
        if ( feastActive( static_cast<FeastE>( f ) ) ) start( f );
}

void ClubhouseFeasts::build( int feast, SetS &s )
{
    auto mesh = [&]( MeshBuilder &mb )
    {
        s.m_meshes.push_back( mb.build() );
        return static_cast<int>( s.m_meshes.size() ) - 1;
    };
    auto put = [&]( PartE kind, int m, const Matrix &at, float phase = 0.0f )
    { s.m_parts.push_back( { kind, m, at, phase, -1, false } ); };
    // What stands in the middle is a part of its own: on a birthday it makes room for the cake (makesRoom()).
    auto middle = [&]( PartE kind, int m, const Matrix &at, float phase = 0.0f )
    { put( kind, m, at, phase ), s.m_parts.back().m_middle = true; };
    MeshBuilder soft, thin, midSoft, midThin;
    switch ( static_cast<FeastE>( feast ) )
    {
    case FeastE::NEW_YEAR:
        // The lucky pig, clover at its feet.
        feastPig( midSoft, midThin, Middle, Pi - 0.12f, 0.95f );
        feastClover( midThin, Middle + Vector3{ 0.52f, 0.0f, -0.12f }, 0.17f, 3u );
        feastClover( midThin, Middle + Vector3{ -0.5f, 0.0f, -0.05f }, 0.14f, 8u );
        break;
    case FeastE::EASTER:
    {
        MeshBuilder hs, ht, ear[2];
        feastHare( hs, ht, 1.3f );
        const Matrix at = placed( Middle + Vector3{ 0.05f, 0.0f, 0.1f }, Pi - 0.1f );
        middle( PartE::TOON, mesh( hs ), at );
        middle( PartE::PLAIN, mesh( ht ), at );
        for ( int i = 0; i < 2; ++i )
        {
            const float   side = i ? 1.0f : -1.0f;
            const Vector3 root = feastHareEarRoot( 1.3f, side );
            feastHareEar( ear[i], 1.3f, side );
            middle( PartE::EAR, mesh( ear[i] ), MatrixMultiply( MatrixTranslate( root.x, root.y, root.z ), at ),
                    2.1f * i );
        }
        feastBasketProp( soft, thin, OnBench, -1.9f, 1.0f );
        // Eggs in their nests by the hare, in the bush and between the railing's flowers.
        const Vector3 floor[3] = { Middle + Vector3{ 0.62f, 0.0f, -0.18f },
                                   Middle + Vector3{ -0.52f, 0.0f, -0.1f },
                                   { -3.05f, 0.0f, 5.05f } };
        for ( int i = 0; i < 3; ++i )
        {
            feastNest( i < 2 ? midThin : thin, floor[i], 0.2f, 5u + i );
            feastEgg( i < 2 ? midSoft : soft, floor[i] + Vector3{ 0.0f, 0.035f, 0.0f }, 0.8f * i, 0.2f, i );
        }
        MeshBuilder hung[2];   // only while the bush, the box on the railing are there (hosts())
        for ( int i = 0; i < 7; ++i )
        {
            // on the bush's near side, as if hung into it
            const float   a = Pi + ( i % 2 ? 0.32f : -0.28f ) * ( 1.0f + 0.5f * ( i / 2 ) ),
                          up = 0.42f - 0.26f * ( i / 2 ) + 0.06f * ( i % 2 );
            const float   c = std::cos( up );
            const Vector3 p =
                Bush + Vector3{ std::sin( a ) * c * 0.35f, std::sin( up ) * 0.32f - 0.05f, std::cos( a ) * c * 0.35f };
            feastEgg( hung[0], p, a, 0.12f, i );
        }
        for ( int i = 0; i < 7; ++i )
        {
            const float x[7] = { 3.05f, 2.35f, -1.85f, -2.55f, -4.2f, -4.95f, 1.75f };
            feastEgg( i == 2 || i == 3 ? hung[1] : soft, { x[i], i == 6 ? RailY : RailY + 0.19f, RailZ - 0.04f }, 0.9f * i, 0.15f, i + 2 );
        }
        for ( int i = 0; i < 2; ++i ) put( PartE::TOON, mesh( hung[i] ), MatrixIdentity() ), s.m_parts.back().m_host = i;
        break;
    }
    case FeastE::LANTERN:
    {
        // Lanterns on a string over the terrace, one on a crook by the golfers.
        constexpr float Sag = 0.2f, Size = 0.86f;
        Vector3         last = StringA;
        for ( int i = 1; i <= 24; ++i )
        {
            const Vector3 p = stringAt( i / 24.0f, Sag );
            thin.tube( last, p, 0.008f, 5, { 84, 70, 58, 255 } );
            last = p;
        }
        int lit[PaperLanterns];
        for ( int k = 0; k < PaperLanterns; ++k )
        {
            MeshBuilder mb;
            feastLantern( mb, k, true );
            lit[k] = mesh( mb );
        }
        auto hang = [&]( Vector3 hook, int kind, float size, float phase )
        {
            put( PartE::LANTERN, lit[kind], placed( hook, Pi, size ), phase );
            Color c = feastLanternGlow( kind );
            c.a = 120;
            s.m_glow.push_back( { hook - Vector3{ 0.0f, LanternDrop * size, 0.0f }, c, 0.62f * size, 0.15f, false } );
        };
        const int order[5] = { 2, 1, 3, 4, 0 };
        for ( int i = 0; i < 5; ++i )
            hang( stringAt( 0.255f + 0.165f * i, Sag ), order[i], Size,
                  1.7f * i );   // the first one clear of the notice board
        const Vector3 crook = Middle + Vector3{ 0.1f, 0.0f, 0.35f };
        feastCrook( midThin, crook, Pi + 0.3f, 1.35f );
        hang( feastCrookHook( crook, Pi + 0.3f, 1.35f ), 0, 1.0f, 0.6f );
        s.m_parts.back().m_middle = s.m_glow.back().m_middle = true;
        break;
    }
    case FeastE::BIRTHDAY:
    {
        // A small round table with a cloth, the cake on it.
        const Color cloth = { 250, 246, 238, 255 }, trim = { 250, 176, 196, 255 };
        thin.frustum( Middle, TableY - 0.02f, 0.5f, 0.44f, 28, scaleColor( cloth, 0.84f ), scaleColor( cloth, 0.95f ),
                      false );
        thin.frustum( Middle + Vector3{ 0.0f, TableY - 0.02f, 0.0f }, 0.02f, 0.445f, 0.44f, 28, cloth, cloth, true );
        for ( int i = 0; i < 18; ++i )
        {
            const float a = 2.0f * Pi * i / 18.0f;
            blob( thin, Middle + Vector3{ std::sin( a ) * 0.452f, TableY - 0.075f, std::cos( a ) * 0.452f },
                  { 0.075f, 0.055f, 0.075f }, trim, scaleColor( trim, 0.88f ), 9, 6 );
        }
        MeshBuilder          cs, ct;
        std::vector<Vector3> flames;
        feastCake( cs, ct, {}, flames );
        const Matrix at = placed( Middle + Vector3{ 0.0f, TableY, 0.0f }, 0.4f, CakeScale );
        put( PartE::TOON, mesh( cs ), at );
        put( PartE::PLAIN, mesh( ct ), at );
        for ( size_t i = 0; i < flames.size(); ++i )
        {
            const Vector3 f = Vector3Transform( flames[i], at );
            s.m_glow.push_back( { f, { 255, 236, 150, 255 }, 0.026f, 1.0f, false } );
            s.m_glow.push_back( { f, { 255, 186, 84, 90 }, 0.11f, 0.7f, false } );
        }
        // Presents beside the table, balloons at the veranda's post, on the railing and by the table.
        xmasGift( soft, Middle + Vector3{ 0.66f, 0.0f, 0.12f }, 0.35f, 0.32f, 3 );
        xmasGift( soft, Middle + Vector3{ -0.62f, 0.0f, 0.25f }, -0.4f, 0.26f, 1 );
        int balloon[BalloonColours];
        for ( int i = 0; i < BalloonColours; ++i )
        {
            MeshBuilder mb;
            feastBalloon( mb, i, i % 2 ? 0.95f : 1.2f );
            balloon[i] = mesh( mb );
        }
        const Vector3 ties[4] = {
            { 2.2f, 1.12f, 4.6f }, { -0.55f, RailY, RailZ }, { -3.25f, RailY, RailZ }, { 3.3f, 0.9f, RailZ }
        };
        for ( int t = 0; t < 4; ++t )
            for ( int i = 0; i < 3; ++i )
            {
                const float  a = 2.1f * i + 0.7f * t;
                const Matrix lean =
                    MatrixMultiply( MatrixRotateZ( 0.17f * std::cos( a ) ), MatrixRotateX( 0.13f * std::sin( a ) ) );
                put( PartE::BALLOON, balloon[( i + 2 * t ) % BalloonColours], MatrixMultiply( lean, placed( ties[t] ) ),
                     a );
            }
        MeshBuilder flags, hat;
        feastFlags( flags, StringA, StringB, 0.32f, 0.2f );
        put( PartE::PLAIN, mesh( flags ), MatrixIdentity() ), s.m_parts.back().m_host = OnString;
        feastPartyHat( hat, { 0.0f, 0.082f, -0.012f }, 0.052f, 0.13f, 1 );
        put( PartE::CAT_HAT, mesh( hat ), MatrixIdentity() );
        break;
    }
    default: break;
    }
    put( PartE::TOON, mesh( soft ), MatrixIdentity() );
    put( PartE::PLAIN, mesh( thin ), MatrixIdentity() );
    middle( PartE::TOON, mesh( midSoft ), MatrixIdentity() );
    middle( PartE::PLAIN, mesh( midThin ), MatrixIdentity() );
}

std::vector<Vector3> ClubhouseFeasts::corners( FeastE feast, bool aside )
{
    std::vector<Vector3> out;
    SetS                 s;
    MeshBuilder::deferUploads( true );
    build( static_cast<int>( feast ), s );
    MeshBuilder::deferUploads( false );
    for ( const PartS &p : s.m_parts )
    {
        if ( p.m_kind == PartE::CAT_HAT || p.m_host == 0 || p.m_host == 1 ) continue;
        const Vector3 off = aside && p.m_middle ? Aside - Middle : Vector3{};
        const Mesh &m = s.m_meshes[static_cast<size_t>( p.m_mesh )];
        const bool  sways = p.m_kind == PartE::BALLOON || p.m_kind == PartE::LANTERN;
        for ( int k = 0; k < ( sways ? 4 : 1 ); ++k )
        {
            const float  a = sways ? 0.055f : 0.0f;
            const Matrix at = MatrixMultiply( MatrixMultiply( MatrixRotateZ( k & 1 ? a : -a ), MatrixRotateX( k & 2 ? a : -a ) ), p.m_at );
            for ( int i = 0; i < m.vertexCount; ++i )
                out.push_back( Vector3Transform( { m.vertices[3 * i], m.vertices[3 * i + 1], m.vertices[3 * i + 2] }, at ) + off );
        }
    }
    for ( Mesh &m : s.m_meshes ) UnloadMesh( m );
    return out;
}

const Mesh *ClubhouseFeasts::catHat() const
{
    const SetS &s = m_set[static_cast<int>( FeastE::BIRTHDAY )];
    if ( !s.m_built || !feastActive( FeastE::BIRTHDAY ) ) return nullptr;
    for ( const PartS &p : s.m_parts )
        if ( p.m_kind == PartE::CAT_HAT ) return &s.m_meshes[static_cast<size_t>( p.m_mesh )];
    return nullptr;
}

void ClubhouseFeasts::update( float dt, const Matrix &world, Audio *audio )
{
    if ( feastActive( FeastE::NEW_YEAR ) )
    {
        if ( !m_fireworks.running() )
        {
            // Over the hills left of the menu, a rocket every few seconds; they rise behind the trees.
            FireworkShowS show;
            show.m_eye = Vector3Transform( { -1.3f, 1.55f, -2.6f }, world );
            show.m_centre = Vector3Transform( { 13.0f, 25.0f, 88.0f }, world );
            show.m_width = 15.0f, show.m_height = 4.5f;
            show.m_ground = Vector3Transform( { 0.0f, 0.0f, 0.0f }, world ).y;
            show.m_quiet = true, show.m_seed = 5u;
            m_fireworks.start( show );
        }
        m_fireworks.update( dt, audio );
    }
    else if ( m_fireworks.running() )
        m_fireworks.stop();
    // The birthday's flourish: once a session, a moment after the terrace has appeared.
    if ( feastActive( FeastE::BIRTHDAY ) && m_party < 20.0f )
    {
        const float before = m_party;
        m_party = std::max( m_party, 0.0f ) + dt;
        if ( before < 0.9f && m_party >= 0.9f && audio ) audio->play( SoundE::TUSCH );
    }
}

void ClubhouseFeasts::draw( Renderer &r, const Matrix &world, bool evening, float time )
{
    static ToonList             toon;
    static std::vector<Vector3> pts;
    static std::vector<Color>   cols;
    static std::vector<float>   rads;
    pts.clear(), cols.clear(), rads.clear();
    const bool shadow = r.inShadowPass();
    // One string over the terrace: the lanterns take it, then the birthday's flags.
    const unsigned hosts = m_hosts | ( feastActive( FeastE::LANTERN ) ? 0u : 1u << OnString );
    for ( int f = 0; f < static_cast<int>( FeastE::COUNT ); ++f )
    {
        if ( !feastActive( static_cast<FeastE>( f ) ) ) continue;
        SetS &s = m_set[f];
        if ( !s.m_built )
        {
            // Switched on in the menu it comes a moment later; at the game's start (and in hidden runs) it is waited for.
            start( f );
            if ( !s.m_early && !IsWindowState( FLAG_WINDOW_HIDDEN ) &&
                 s.m_job.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready )
                continue;
            s.m_job.get();
            for ( Mesh &m : s.m_meshes ) uploadPending( m );
            s.m_built = true;
        }
        const Vector3 off = makesRoom( static_cast<FeastE>( f ) ) ? Aside - Middle : Vector3{};
        for ( const PartS &p : s.m_parts )
        {
            const Mesh &m = s.m_meshes[static_cast<size_t>( p.m_mesh )];
            if ( m.vertexCount == 0 || p.m_kind == PartE::CAT_HAT ) continue;
            if ( p.m_host >= 0 && !( hosts >> p.m_host & 1u ) ) continue;
            Matrix at = p.m_at;
            if ( p.m_kind == PartE::BALLOON || p.m_kind == PartE::LANTERN )
            {
                const float k = p.m_kind == PartE::BALLOON ? 0.055f : 0.045f;
                at = MatrixMultiply( MatrixMultiply( MatrixRotateZ( k * std::sin( time * 0.83f + p.m_phase ) ),
                                                     MatrixRotateX( k * std::sin( time * 1.07f + 2.3f * p.m_phase ) ) ),
                                     at );
            }
            else if ( p.m_kind == PartE::EAR )
            {
                // now and then an ear dips
                const float w = std::pow( std::max( 0.0f, std::sin( time * 0.9f + p.m_phase ) ), 12.0f );
                at = MatrixMultiply( MatrixRotateX( 0.05f * std::sin( time * 1.3f + p.m_phase ) + 0.4f * w ), at );
            }
            if ( p.m_middle ) at.m12 += off.x, at.m14 += off.z;
            at = MatrixMultiply( at, world );
            if ( shadow || p.m_kind == PartE::PLAIN )
                r.draw( m, LitModeE::PLAIN, at );
            else if ( p.m_kind == PartE::LANTERN )
                r.draw( m, LitModeE::UNLIT, at );
            else
                toon.add( m, at, 0, 0.006f );
        }
        if ( shadow ) continue;
        for ( const GlowS &g : s.m_glow )
        {
            const float n = std::sin( time * 7.3f + 31.0f * g.m_at.x ) * 0.5f +
                            std::sin( time * 11.9f + 17.0f * g.m_at.z ) * 0.3f;   // a calm flicker of a few percent
            Color       c = g.m_colour;
            c.a = static_cast<unsigned char>(
                clampf( c.a * ( evening ? 1.0f : 0.55f ) * ( 1.0f + 0.14f * g.m_flicker * n ), 0.0f, 255.0f ) );
            pts.push_back( Vector3Transform( g.m_middle ? g.m_at + off : g.m_at, world ) ), cols.push_back( c ),
                rads.push_back( g.m_radius * ( 1.0f + 0.1f * g.m_flicker * n ) );
        }
    }
    if ( shadow ) return;
    toon.flush( r );
    if ( r.inReflection() ) return;
    if ( feastActive( FeastE::BIRTHDAY ) && m_party > 0.9f && m_party < 9.0f )
    {
        // Confetti sails down over the terrace.
        for ( unsigned i = 0; i < 90; ++i )
        {
            const float t = m_party - 0.9f - 1.6f * hash01( 7u * i + 1u ), fall = 0.62f + 0.3f * hash01( 7u * i + 2u );
            if ( t < 0.0f ) continue;
            const float y = 3.4f - fall * t;
            if ( y < 0.03f ) continue;
            const float   x = 3.0f - 6.5f * hash01( 7u * i + 3u ), z = 2.8f + 4.2f * hash01( 7u * i + 4u ),
                          ph = 6.28f * hash01( 7u * i + 5u );
            const Vector3 p = { x + 0.12f * std::sin( 2.2f * t + ph ), y, z + 0.1f * std::cos( 1.9f * t + ph ) };
            Color         c = feastBalloonColour( static_cast<int>( i ) );
            c.a = static_cast<unsigned char>( 230.0f * clampf( std::min( t * 3.0f, y * 2.0f ), 0.0f, 1.0f ) );
            pts.push_back( Vector3Transform( p, world ) ), cols.push_back( c );
            rads.push_back( 0.03f + 0.016f * std::fabs( std::sin( 4.0f * t + ph ) ) );
        }
    }
    if ( !pts.empty() ) r.drawSoftDots( pts.data(), cols.data(), rads.data(), static_cast<int>( pts.size() ) );
    if ( m_fireworks.running() ) m_fireworks.draw( r, clampf( weatherNow().m_dusk, 0.0f, 1.0f ) );
}

void ClubhouseFeasts::unload()
{
    for ( SetS &s : m_set )
    {
        if ( s.m_job.valid() ) s.m_job.get();
        for ( Mesh &m : s.m_meshes )
            if ( m.vertexCount > 0 ) UnloadMesh( m );
        s.m_meshes.clear(), s.m_parts.clear(), s.m_glow.clear();
        s.m_built = false;
    }
    m_fireworks.stop();
}

}   // namespace evergreen
