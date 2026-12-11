/**
 * @file Critters.cpp
 * @brief The critter layer: shared rig and motion helpers, the planning of where each animal starts (seeded per
 *        hole, read off the terrain), the events' reactions, the close-up camera and the drawing.
 * @author Rene Weller
 */
#include "Critters.h"

#include "Lang.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace evergreen
{

// The kinds' functions (Critter_*.cpp).
#define EVERGREEN_KIND( Name )                                     \
    void build##Name( ModelS &m );                                 \
    void update##Name( CritterS &c, float dt, WorldS &w );         \
    void event##Name( CritterS &c, const DecorEventS &e, WorldS &w );
EVERGREEN_KIND( Squirrel )
EVERGREEN_KIND( Sparrow )
EVERGREEN_KIND( Duck )
EVERGREEN_KIND( Swan )
EVERGREEN_KIND( Mole )
EVERGREEN_KIND( Rabbit )
EVERGREEN_KIND( Hedgehog )
EVERGREEN_KIND( Frog )
EVERGREEN_KIND( Fish )
EVERGREEN_KIND( Dachshund )
EVERGREEN_KIND( Butterfly )
EVERGREEN_KIND( Dragonfly )
EVERGREEN_KIND( Firefly )

namespace
{

std::string g_closeupKind;       ///< --critter-closeup
float       g_closeupAngle = 180.0f;

#define EVERGREEN_OPS( Id, De, En, DescDe, DescEn, Scale, Dist, Lift, Name ) \
    { Id, De, En, DescDe, DescEn, Scale, Dist, Lift, &build##Name, &update##Name, &event##Name }

const KindOpsS g_ops[static_cast<int>( CritterKindE::COUNT )] = {
    EVERGREEN_OPS( "squirrel", "Eichhörnchen", "Squirrel", "Huscht von Baum zu Baum, trägt Nüsse und schaut dem Ball nach.",
                   "Scurries from tree to tree, carries nuts and watches the ball.", 1.25f, 1.5f, 0.14f, Squirrel ),
    EVERGREEN_OPS( "sparrow", "Spatz", "Sparrow", "Hüpft und pickt am Abschlag und flattert beim Schlag davon.",
                   "Hops and pecks by the tee and flutters off at the shot.", 1.4f, 1.0f, 0.06f, Sparrow ),
    EVERGREEN_OPS( "duck", "Ente", "Duck", "Paddelt mit ihren Küken über den Teich und gründelt.",
                   "Paddles over the pond with her ducklings and dabbles.", 1.2f, 2.0f, 0.1f, Duck ),
    EVERGREEN_OPS( "swan", "Schwan", "Swan", "Gleitet stolz über das Wasser.", "Glides proudly over the water.", 1.0f, 3.2f, 0.4f,
                   Swan ),
    EVERGREEN_OPS( "mole", "Maulwurf", "Mole", "Schaut aus seinem Hügel und klatscht nach einem guten Schlag.",
                   "Peeks out of its hill and claps after a good shot.", 1.4f, 1.1f, 0.15f, Mole ),
    EVERGREEN_OPS( "rabbit", "Hase", "Rabbit", "Mümmelt im Rough und macht Männchen, wenn etwas geschieht.",
                   "Nibbles in the rough and sits up when something happens.", 1.2f, 1.8f, 0.14f, Rabbit ),
    EVERGREEN_OPS( "hedgehog", "Igel", "Hedgehog", "Schnüffelt langsam umher und rollt sich bei Gefahr ein.",
                   "Sniffs about slowly and rolls up when startled.", 1.3f, 1.2f, 0.07f, Hedgehog ),
    EVERGREEN_OPS( "frog", "Frosch", "Frog", "Sitzt auf einem Seerosenblatt und springt mit einem Plopp ins Wasser.",
                   "Sits on a lily pad and jumps in with a plop.", 1.5f, 1.0f, 0.05f, Frog ),
    EVERGREEN_OPS( "fish", "Fisch", "Fish", "Springt aus dem Teich, wenn es platscht.", "Jumps out of the pond at a splash.", 1.3f,
                   2.2f, 0.25f, Fish ),
    EVERGREEN_OPS( "dachshund", "Dackel", "Dachshund", "Dein Caddie: wedelt, trabt dem Ball nach und dreht sich beim Birdie.",
                   "Your caddie: wags, trots after the ball and spins at a birdie.", 1.15f, 2.0f, 0.13f, Dachshund ),
    EVERGREEN_OPS( "butterfly", "Schmetterling", "Butterfly", "Taumelt über die Wiese.", "Flutters over the meadow.", 1.6f, 1.0f, 0.0f,
                   Butterfly ),
    EVERGREEN_OPS( "dragonfly", "Libelle", "Dragonfly", "Schwirrt in Sprüngen über dem Wasser.", "Darts and hovers over the water.",
                   1.6f, 1.0f, 0.0f, Dragonfly ),
    EVERGREEN_OPS( "firefly", "Glühwürmchen", "Firefly", "Funkelt am Abend im Gras.", "Twinkles in the grass in the evening.", 1.0f,
                   1.0f, 0.0f, Firefly ),
};

/** @return the pond points: swimmable spots every 2 m with their water level */
struct PondPointS
{
    float m_x, m_z, m_level;
};

}   // namespace

const KindOpsS &kindOps( CritterKindE k )
{
    return g_ops[std::clamp( static_cast<int>( k ), 0, static_cast<int>( CritterKindE::COUNT ) - 1 )];
}

// ---- The rig ---------------------------------------------------------------------------------------------------

int ModelS::add( int parent, const MeshBuilder &mb, Vector3 pos, Vector3 rot )
{
    NodeS n;
    n.m_parent = parent;
    n.m_pos = pos;
    n.m_rot = rot;
    if ( !mb.empty() )
    {
        n.m_mesh = static_cast<int>( m_meshes.size() );
        m_meshes.push_back( mb.build() );
    }
    m_nodes.push_back( n );
    return static_cast<int>( m_nodes.size() ) - 1;
}

int ModelS::joint( int parent, Vector3 pos, Vector3 rot )
{
    return add( parent, MeshBuilder(), pos, rot );
}

void ModelS::release()
{
    for ( Mesh &m : m_meshes )
        if ( m.vertexCount > 0 ) UnloadMesh( m );
    m_meshes.clear();
    m_nodes.clear();
}

void blob( MeshBuilder &mb, Vector3 centre, Vector3 radii, Color top, Color bottom, int seg, int rings )
{
    auto dir = [&]( int i, int j )
    {
        const float th = Pi * static_cast<float>( i ) / rings, ph = 2.0f * Pi * static_cast<float>( j ) / seg;
        return Vector3{ std::sin( th ) * std::cos( ph ), std::cos( th ), std::sin( th ) * std::sin( ph ) };
    };
    auto emit = [&]( Vector3 a, Vector3 b, Vector3 c )
    {
        const Vector3 avg = a + b + c;
        const Vector3 cr = Vector3CrossProduct( b - a, c - a );
        if ( Vector3DotProduct( cr, avg ) < 0.0f ) std::swap( b, c );
        for ( Vector3 d : { a, b, c } )
        {
            const Vector3 n = Vector3Normalize( { d.x / radii.x, d.y / radii.y, d.z / radii.z } );
            mb.vertex( { centre.x + d.x * radii.x, centre.y + d.y * radii.y, centre.z + d.z * radii.z }, n,
                       mixColor( bottom, top, d.y * 0.5f + 0.5f ) );
        }
    };
    for ( int i = 0; i < rings; ++i )
        for ( int j = 0; j < seg; ++j )
        {
            const Vector3 a = dir( i, j ), b = dir( i, j + 1 ), c = dir( i + 1, j ), d = dir( i + 1, j + 1 );
            if ( i > 0 ) emit( a, c, b );
            if ( i < rings - 1 ) emit( b, c, d );
        }
}

// ---- Shared motion ---------------------------------------------------------------------------------------------

float wrapAngle( float a )
{
    while ( a > Pi ) a -= 2.0f * Pi;
    while ( a < -Pi ) a += 2.0f * Pi;
    return a;
}

float turnYaw( float yaw, float target, float rate, float dt )
{
    const float d = wrapAngle( target - yaw );
    const float s = rate * dt;
    return yaw + clampf( d, -s, s );
}

void poseRest( CritterS &c, float dt )
{
    if ( c.m_model )
        for ( size_t i = 0; i < c.m_model->m_nodes.size() && i < static_cast<size_t>( MaxNodes ); ++i ) c.m_pose[i] = c.m_model->m_nodes[i];
    c.m_blink -= dt;
    if ( c.m_blink < -0.14f ) c.m_blink = c.m_rng.range( 1.8f, 5.0f );
}

void watchPoint( CritterS &c, Vector3 eye, Vector3 target, float dt, float limit, float bodyTurn )
{
    const Vector3 d = target - eye;
    const float   h = std::hypot( d.x, d.z );
    const float   raw = wrapAngle( yawOf( d.x, d.z ) - c.m_yaw );
    const float   yaw = clampf( raw, -limit, limit );
    const float   pit = clampf( -std::atan2( d.y, std::max( h, 0.01f ) ), -0.7f, 0.6f );
    const float   k = std::min( 1.0f, 9.0f * dt );
    c.m_headYaw += ( yaw - c.m_headYaw ) * k;
    c.m_headPitch += ( pit - c.m_headPitch ) * k;
    if ( bodyTurn > 0.0f && std::fabs( raw ) > limit * 0.7f ) c.m_yaw = turnYaw( c.m_yaw, c.m_yaw + raw, bodyTurn, dt );
}

void headIdle( CritterS &c, float dt, float sway )
{
    const float k = std::min( 1.0f, 4.0f * dt );
    c.m_headYaw += ( sway * std::sin( c.m_age * 0.7f + c.m_aux[3] ) - c.m_headYaw ) * k;
    c.m_headPitch += ( 0.05f * std::sin( c.m_age * 1.1f ) - c.m_headPitch ) * k;
}

void hopRest( CritterS &c, float dt )
{
    c.m_airK = -1.0f;
    c.m_hopT = 0.0f;
    c.m_lift = approach( c.m_lift, 0.0f, 22.0f, dt );
    c.m_gait = approach( c.m_gait, 0.0f, 9.0f, dt );
    c.m_crouch = approach( c.m_crouch, 0.0f, 10.0f, dt );
}

bool hopTowards( CritterS &c, const WorldS &w, Vector3 target, float dt, float hopLen, float period, float height )
{
    const float dx = target.x - c.m_pos.x, dz = target.z - c.m_pos.z;
    const float dist = std::hypot( dx, dz );
    if ( dist < 0.1f )
    {
        hopRest( c, dt );
        return true;
    }
    const float want = yawOf( dx, dz );
    c.m_yaw = turnYaw( c.m_yaw, want, 9.0f, dt );
    if ( c.m_airK < 0.0f && std::fabs( wrapAngle( want - c.m_yaw ) ) > 0.45f )
    {
        hopRest( c, dt );
        return false;
    }
    c.m_gait = approach( c.m_gait, 1.0f, 12.0f, dt );
    c.m_hopT += dt / period;
    if ( c.m_hopT >= 1.0f ) c.m_hopT -= 1.0f;
    constexpr float Air = 0.7f;
    if ( c.m_hopT < Air )
    {
        const float k = c.m_hopT / Air;
        c.m_airK = k;
        c.m_lift = height * std::sin( Pi * k );
        c.m_crouch = 0.0f;
        const float step = std::min( hopLen * dt / ( period * Air ), dist );
        const float nx = c.m_pos.x + dx / dist * step, nz = c.m_pos.z + dz / dist * step;
        if ( !w.walkable( nx, nz ) )
        {
            hopRest( c, dt );
            return true;
        }
        c.m_pos.x = nx;
        c.m_pos.z = nz;
    }
    else
    {
        c.m_airK = -1.0f;
        c.m_lift = 0.0f;
        c.m_crouch = std::sin( Pi * ( c.m_hopT - Air ) / ( 1.0f - Air ) );
    }
    return false;
}

bool walkTowards( CritterS &c, const WorldS &w, Vector3 target, float dt, float speed, float stride, float turn )
{
    const float dx = target.x - c.m_pos.x, dz = target.z - c.m_pos.z;
    const float dist = std::hypot( dx, dz );
    if ( dist < 0.12f )
    {
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        return true;
    }
    const float want = yawOf( dx, dz );
    c.m_yaw = turnYaw( c.m_yaw, want, turn, dt );
    const float err = std::fabs( wrapAngle( want - c.m_yaw ) );
    if ( err > 0.7f )
    {
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        return false;
    }
    const float step = std::min( speed * dt * ( 1.0f - err / 0.9f ), dist );
    const float nx = c.m_pos.x + std::sin( c.m_yaw ) * step, nz = c.m_pos.z + std::cos( c.m_yaw ) * step;
    if ( !w.walkable( nx, nz ) )
    {
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        return true;
    }
    c.m_pos.x = nx;
    c.m_pos.z = nz;
    c.m_phase += step / stride;
    c.m_gait = approach( c.m_gait, 1.0f, 10.0f, dt );
    return false;
}

void settle( CritterS &c, const WorldS &w )
{
    c.m_pos.y = w.ground( c.m_pos.x, c.m_pos.z ) + c.m_lift * c.m_scale;
}

// ---- The world's helpers -----------------------------------------------------------------------------------------

bool WorldS::walkable( float x, float z ) const
{
    const Terrain &t = *m_terrain;
    const Vector2  lo = t.gridMin(), hi = t.gridMax();
    if ( x < lo.x + 2.0f || z < lo.y + 2.0f || x > hi.x - 2.0f || z > hi.y - 2.0f ) return false;
    for ( int k = 0; k < 5; ++k )
    {
        const float px = x + ( k == 1 ? 0.5f : k == 2 ? -0.5f : 0.0f ), pz = z + ( k == 3 ? 0.5f : k == 4 ? -0.5f : 0.0f );
        switch ( t.surfaceAt( px, pz ) )
        {
        case SurfaceE::WATER:
        case SurfaceE::BUNKER:
        case SurfaceE::TEE:
        case SurfaceE::PUTTING_GREEN:
        case SurfaceE::FRINGE: return false;
        default: break;
        }
        if ( t.waterLevelAt( px, pz ) != Terrain::NoWater ) return false;
    }
    return true;
}

bool WorldS::swimmable( float x, float z, float level ) const
{
    const Terrain &t = *m_terrain;
    for ( int k = 0; k < 5; ++k )
    {
        const float px = x + ( k == 1 ? 0.9f : k == 2 ? -0.9f : 0.0f ), pz = z + ( k == 3 ? 0.9f : k == 4 ? -0.9f : 0.0f );
        const float l = t.waterLevelAt( px, pz );
        if ( l == Terrain::NoWater || std::fabs( l - level ) > 0.05f || l - t.heightAt( px, pz ) < 0.12f ) return false;
    }
    return true;
}

void WorldS::sound( SoundE s, Vector3 at, float strength ) const
{
    if ( !m_audio ) return;
    const float d = Vector3Distance( at, m_camera );
    if ( d > 70.0f ) return;
    m_audio->play( s, strength / ( 1.0f + d / 10.0f ) );
}

// ---- Planning --------------------------------------------------------------------------------------------------

namespace
{

/** @brief The helper that finds places (no GPU). */
struct FinderS
{
    const Terrain &m_t;
    Rng            m_rng;
    WorldS         m_w;
    std::vector<PondPointS> m_pond;

    FinderS( const Terrain &t, unsigned salt ) : m_t( t ), m_rng( t.hole().m_seed * 2654435761u + salt )
    {
        m_w.m_terrain = &t;
        const Vector2 lo = t.gridMin(), hi = t.gridMax();
        for ( float z = lo.y + 2.0f; z < hi.y - 2.0f; z += 2.0f )
            for ( float x = lo.x + 2.0f; x < hi.x - 2.0f; x += 2.0f )
            {
                const float l = t.waterLevelAt( x, z );
                if ( l != Terrain::NoWater && m_w.swimmable( x, z, l ) ) m_pond.push_back( { x, z, l } );
            }
    }

    /** @brief A land place beside the fairway. */
    bool land( Vector3 &out, float edgeLo, float edgeHi, float alongLo, float alongHi, bool forestOk = true )
    {
        const std::vector<CentreS> &line = m_t.centreLine();
        if ( line.size() < 3 ) return false;
        const float len = line.back().m_along;
        for ( int tries = 0; tries < 120; ++tries )
        {
            const float   s = m_rng.range( alongLo, alongHi ) * len;
            const Vector2 c = m_t.centreAt( s ), a = m_t.centreAt( std::max( 0.0f, s - 3.0f ) ), b = m_t.centreAt( s + 3.0f );
            Vector2       tan = { b.x - a.x, b.y - a.y };
            const float   tl = std::hypot( tan.x, tan.y );
            if ( tl < 0.01f ) continue;
            tan = { tan.x / tl, tan.y / tl };
            const float sd = m_rng.below( 2 ) ? 1.0f : -1.0f;
            const size_t idx = std::min( line.size() - 1, static_cast<size_t>( s / 2.0f ) );
            const float  width = line[idx].m_width > 1.0f ? line[idx].m_width : 10.0f;
            const float  off = width * 0.5f + m_rng.range( edgeLo, edgeHi );
            const float  x = c.x + tan.y * sd * off, z = c.y - tan.x * sd * off;
            if ( !m_w.walkable( x, z ) ) continue;
            const SurfaceE su = m_t.surfaceAt( x, z );
            if ( su == SurfaceE::PATH || su == SurfaceE::OB || ( !forestOk && su == SurfaceE::FOREST ) ) continue;
            if ( dist2( { x, 0, z }, m_t.tee() ) < 8.0f || dist2( { x, 0, z }, m_t.pin() ) < 14.0f ) continue;
            out = { x, m_t.heightAt( x, z ), z };
            return true;
        }
        return false;
    }

    /** @brief A water place, preferably near a point. */
    bool water( PondPointS &out, const Vector2 *near = nullptr )
    {
        if ( m_pond.empty() ) return false;
        if ( near )
        {
            float best = 1e9f;
            for ( const PondPointS &p : m_pond )
            {
                const float d = std::hypot( p.m_x - near->x, p.m_z - near->y );
                if ( d < best ) best = d, out = p;
            }
            return true;
        }
        out = m_pond[static_cast<size_t>( m_rng.below( static_cast<int>( m_pond.size() ) ) )];
        return true;
    }
};

}   // namespace

std::vector<CritterPlanS> planCritters( const Terrain &t, int graphics, bool evening, const std::string &only )
{
    std::vector<CritterPlanS> v;
    FinderS                   f( t, 17u );
    const int                 g = std::clamp( graphics, 0, 2 );
    auto pick = [&]( int low, int med, int high ) { return g == 0 ? low : g == 1 ? med : high; };
    auto add = [&]( CritterKindE k, Vector3 p, int variant = 0, float radius = 6.0f )
    {
        CritterPlanS c;
        c.m_kind = k;
        c.m_pos = p;
        c.m_variant = variant;
        c.m_radius = radius;
        c.m_yaw = f.m_rng.range( -Pi, Pi );
        v.push_back( c );
        return static_cast<int>( v.size() ) - 1;
    };
    auto wants = [&]( CritterKindE k ) { return only.empty() || only == kindOps( k ).m_id; };

    // Squirrels at trees beside the hole.
    if ( wants( CritterKindE::SQUIRREL ) )
    {
        const std::vector<TreeS> &trees = t.trees();
        std::vector<int>          ok;
        for ( int i = 0; i < static_cast<int>( trees.size() ); ++i )
        {
            const TreeS &tr = trees[i];
            if ( tr.m_conifer && trees.size() > 40 ) continue;
            const float e = t.fairwayEdgeAt( tr.m_pos.x, tr.m_pos.z ), al = t.alongAt( tr.m_pos.x, tr.m_pos.z );
            const float len = t.centreLine().empty() ? 1.0f : t.centreLine().back().m_along;
            if ( e > 2.0f && e < 40.0f && al > 0.12f * len && al < 0.92f * len ) ok.push_back( i );
        }
        const int want = pick( 1, 2, 3 );
        for ( int n = 0, tries = 0; n < want && !ok.empty() && tries < 60; ++tries )
        {
            const int   ti = ok[static_cast<size_t>( f.m_rng.below( static_cast<int>( ok.size() ) ) )];
            const TreeS &tr = trees[ti];
            const float a = f.m_rng.range( 0.0f, 2.0f * Pi );
            const float x = tr.m_pos.x + std::sin( a ) * ( tr.m_trunk + 0.8f ), z = tr.m_pos.z + std::cos( a ) * ( tr.m_trunk + 0.8f );
            if ( !f.m_w.walkable( x, z ) ) continue;
            const int i = add( CritterKindE::SQUIRREL, { x, t.heightAt( x, z ), z }, 0, 22.0f );
            v[static_cast<size_t>( i )].m_tree = ti;
            ++n;
        }
    }
    // Sparrows by the tee, and one for the flagstick.
    if ( wants( CritterKindE::SPARROW ) )
    {
        const Vector3 tee = t.tee();
        for ( int n = 0, tries = 0; n < pick( 2, 3, 4 ) && tries < 80; ++tries )
        {
            const float a = f.m_rng.range( 0.0f, 2.0f * Pi ), d = f.m_rng.range( 3.0f, 9.0f );
            const float x = tee.x + std::sin( a ) * d, z = tee.z + std::cos( a ) * d;
            if ( !f.m_w.walkable( x, z ) ) continue;
            add( CritterKindE::SPARROW, { x, t.heightAt( x, z ), z }, 0, 5.0f ), ++n;
        }
        if ( g > 0 ) add( CritterKindE::SPARROW, t.pin(), 1, 0.0f );
    }
    // Water birds, frogs, fish, dragonflies.
    PondPointS    p;
    const Vector2 *spot = nullptr;
    Vector2        spotPos{};
    for ( const DecorSpotS &s : t.hole().m_decor )
        if ( s.m_kind == "ducks" ) spotPos = s.m_pos, spot = &spotPos;
    if ( !f.m_pond.empty() )
    {
        if ( wants( CritterKindE::DUCK ) && f.water( p, spot ) )
        {
            const int mother = add( CritterKindE::DUCK, { p.m_x, p.m_level, p.m_z }, 0, 9.0f );
            for ( int k = 0; k < pick( 0, 3, 5 ); ++k )
            {
                const int d = add( CritterKindE::DUCK, { p.m_x, p.m_level, p.m_z }, 2, 9.0f );
                v[static_cast<size_t>( d )].m_parent = k == 0 ? mother : d - 1;
            }
            if ( g > 0 )
            {
                float dx = 0.0f;
                for ( float o : { 1.6f, -1.6f, 0.0f } )
                    if ( f.m_w.swimmable( p.m_x + o, p.m_z, p.m_level ) )
                    {
                        dx = o;
                        break;
                    }
                add( CritterKindE::DUCK, { p.m_x + dx, p.m_level, p.m_z }, 1, 9.0f );
            }
        }
        if ( wants( CritterKindE::SWAN ) && g == 2 && f.water( p ) ) add( CritterKindE::SWAN, { p.m_x, p.m_level, p.m_z }, 0, 12.0f );
        if ( wants( CritterKindE::FROG ) && g > 0 && f.water( p ) ) add( CritterKindE::FROG, { p.m_x, p.m_level, p.m_z }, 3, 1.5f );
        if ( wants( CritterKindE::FISH ) && g > 0 && f.water( p ) ) add( CritterKindE::FISH, { p.m_x, p.m_level, p.m_z }, 0, 5.0f );
        if ( wants( CritterKindE::DRAGONFLY ) && g > 0 )
            for ( int k = 0; k < pick( 0, 1, 2 ); ++k )
                if ( f.water( p ) ) add( CritterKindE::DRAGONFLY, { p.m_x, p.m_level + 0.5f, p.m_z }, 0, 6.0f );
    }
    // Land animals in the rough.
    Vector3 q;
    if ( wants( CritterKindE::MOLE ) && g > 0 && f.land( q, 3.0f, 16.0f, 0.2f, 0.8f, false ) ) add( CritterKindE::MOLE, q, 0, 1.2f );
    if ( wants( CritterKindE::RABBIT ) )
        for ( int k = 0; k < pick( 0, 1, 2 ); ++k )
            if ( f.land( q, 4.0f, 24.0f, 0.15f, 0.9f ) ) add( CritterKindE::RABBIT, q, k, 7.0f );
    if ( wants( CritterKindE::HEDGEHOG ) && g > 0 && f.land( q, 6.0f, 22.0f, 0.15f, 0.9f ) ) add( CritterKindE::HEDGEHOG, q, 0, 6.0f );
    if ( wants( CritterKindE::BUTTERFLY ) )
        for ( int k = 0; k < pick( 0, 3, 5 ); ++k )
            if ( f.land( q, 2.0f, 18.0f, 0.1f, 0.9f ) )
            {
                q.y += 0.8f;
                add( CritterKindE::BUTTERFLY, q, k, 6.0f );
            }
    if ( wants( CritterKindE::FIREFLY ) && evening )
        for ( int k = 0; k < pick( 5, 9, 14 ); ++k )
            if ( f.land( q, 3.0f, 20.0f, 0.1f, 0.9f ) )
            {
                q.y += 0.7f;
                add( CritterKindE::FIREFLY, q, k, 3.0f );
            }
    // The caddie.
    if ( wants( CritterKindE::DACHSHUND ) )
    {
        const Vector3 tee = t.tee();
        add( CritterKindE::DACHSHUND, { tee.x + 1.6f, tee.y, tee.z - 1.4f }, 0, 0.0f );
    }
    if ( !only.empty() )
    {
        // Close-up: the first of the kind (a duck's whole family).
        std::vector<CritterPlanS> keep;
        std::vector<int>          map( v.size(), -1 );
        for ( size_t i = 0; i < v.size(); ++i )
            if ( v[i].m_kind == CritterKindE::SPARROW && v[i].m_variant == 1 ) continue;
            else
            {
                map[i] = static_cast<int>( keep.size() );
                keep.push_back( v[i] );
            }
        for ( CritterPlanS &c : keep )
            if ( c.m_parent >= 0 ) c.m_parent = map[static_cast<size_t>( c.m_parent )];
        if ( keep.size() > 1 && keep.front().m_kind != CritterKindE::DUCK ) keep.resize( 1 );
        v = keep;
    }
    return v;
}

CritterS makeCritter( const CritterPlanS &p, const WorldS &w )
{
    (void)w;
    CritterS c;
    c.m_kind = p.m_kind;
    c.m_variant = p.m_variant;
    c.m_pos = p.m_pos;
    c.m_home = p.m_pos;
    c.m_target = p.m_pos;
    c.m_yaw = p.m_yaw;
    c.m_scale = kindOps( p.m_kind ).m_scale;
    c.m_radius = p.m_radius;
    c.m_tree = p.m_tree;
    c.m_other = p.m_parent;
    c.m_rng.reseed( static_cast<uint64_t>( std::fabs( p.m_pos.x * 131.0f + p.m_pos.z * 17.0f ) * 1000.0f ) + static_cast<uint64_t>( p.m_kind ) * 977u + 5u );
    c.m_blink = c.m_rng.range( 0.5f, 4.0f );
    c.m_aux[3] = c.m_rng.range( 0.0f, 6.0f );
    return c;
}

void critterSetCloseup( const std::string &kind, float angleDeg )
{
    g_closeupKind = kind;
    g_closeupAngle = angleDeg;
}

// ---- The layer -------------------------------------------------------------------------------------------------

namespace
{

/** @brief The layer of all the critters. */
class CritterLayer : public DecorLayer
{
public:
    ~CritterLayer() override
    {
        unloadHole();
        for ( ModelS &m : m_models ) m.release();
        for ( ModelS &m : m_duck ) m.release();
    }

    void loadHole( const Terrain &t ) override
    {
        unloadHole();
        if ( !m_built )
        {
            for ( int k = 0; k < static_cast<int>( CritterKindE::COUNT ); ++k ) kindOps( static_cast<CritterKindE>( k ) ).m_build( m_models[k] );
            buildDuckVariant( m_duck[0], 1 );
            buildDuckVariant( m_duck[1], 2 );
            m_built = true;
        }
        m_terrain = &t;
        m_w.m_terrain = &t;
        m_spawned = false;
        m_script = 0.0f;
    }

    void unloadHole() override
    {
        m_c.clear();
        if ( m_static.vertexCount > 0 ) UnloadMesh( m_static );
        m_static = {};
        m_spawned = false;
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        if ( !ctx.m_terrain || !m_terrain ) return;
        m_w.m_golfer = ctx.m_golfer;
        m_w.m_camera = ctx.m_camera;
        m_w.m_time = ctx.m_time;
        m_w.m_audio = ctx.m_audio;
        m_w.m_pin = m_terrain->pin();
        m_w.m_all = &m_c;
        if ( !m_spawned ) spawn( ctx );
        const bool closeup = !g_closeupKind.empty();
        if ( closeup ) scriptCloseup( dt );
        else if ( ctx.m_ball )
        {
            m_w.m_ball = ctx.m_ball->m_pos;
            m_w.m_ballVel = ctx.m_ball->m_vel;
            m_w.m_ballFlying = ctx.m_ball->m_phase == BallPhaseE::FLIGHT;
        }
        m_w.m_cheer = std::max( 0.0f, m_w.m_cheer - dt );
        m_w.m_sad = std::max( 0.0f, m_w.m_sad - dt );
        m_w.m_since += dt;
        for ( CritterS &c : m_c )
        {
            kindOps( c.m_kind ).m_update( c, std::min( dt, 0.05f ), m_w );
            c.m_age += dt;
            c.m_t += dt;
            if ( !c.m_seen && c.m_visible && ctx.m_settings ) noticeCritter( c, ctx );
        }
    }

    void onEvent( const DecorEventS &e ) override
    {
        if ( !m_spawned || ( !g_closeupKind.empty() && !m_inScript ) ) return;
        if ( e.m_kind == DecorEventE::SHOT_STRUCK ) m_w.m_since = 0.0f;
        if ( e.m_kind == DecorEventE::HOLED )
        {
            if ( e.m_strokes < e.m_par ) m_w.m_cheer = 6.0f;
            else if ( e.m_strokes > e.m_par ) m_w.m_sad = 5.0f;
        }
        for ( CritterS &c : m_c ) kindOps( c.m_kind ).m_event( c, e, m_w );
    }

    void draw( Renderer &r ) const override
    {
        if ( m_static.vertexCount > 0 ) r.draw( m_static, LitModeE::PLAIN );
        const bool shadow = r.inShadowPass();
        for ( const CritterS &c : m_c )
        {
            if ( !c.m_visible || !c.m_model ) continue;
            const float d = Vector3Distance( c.m_pos, m_w.m_camera );
            if ( d > ( shadow ? 45.0f : 120.0f ) ) continue;
            const bool glow = c.m_kind == CritterKindE::FIREFLY;
            if ( glow && shadow ) continue;
            Matrix world[MaxNodes];
            bool   on[MaxNodes];
            const Matrix root = MatrixMultiply( MatrixMultiply( MatrixMultiply( MatrixScale( c.m_scale, c.m_scale, c.m_scale ), MatrixRotateX( c.m_pitch ) ),
                                                                MatrixRotateY( c.m_yaw ) ),
                                                MatrixTranslate( c.m_pos.x, c.m_pos.y, c.m_pos.z ) );
            const int    n = static_cast<int>( std::min<size_t>( c.m_model->m_nodes.size(), MaxNodes ) );
            for ( int i = 0; i < n; ++i )
            {
                const NodeS &nd = c.m_pose[i];
                Matrix       l = MatrixMultiply( MatrixScale( nd.m_scale.x, nd.m_scale.y, nd.m_scale.z ), MatrixRotateX( nd.m_rot.x ) );
                l = MatrixMultiply( MatrixMultiply( l, MatrixRotateY( nd.m_rot.y ) ), MatrixRotateZ( nd.m_rot.z ) );
                l = MatrixMultiply( l, MatrixTranslate( nd.m_pos.x, nd.m_pos.y, nd.m_pos.z ) );
                const int par = nd.m_parent;
                world[i] = par >= 0 ? MatrixMultiply( l, world[par] ) : MatrixMultiply( l, root );
                on[i] = nd.m_on && ( par < 0 || on[par] );
                if ( on[i] && nd.m_mesh >= 0 )
                {
                    Color tint = WHITE;
                    if ( glow ) tint.a = static_cast<unsigned char>( clampf( c.m_aux[0], 0.0f, 1.0f ) * 255.0f );
                    if ( !glow || tint.a > 4 ) r.draw( c.m_model->m_meshes[static_cast<size_t>( nd.m_mesh )], glow ? LitModeE::UNLIT : LitModeE::PLAIN, world[i], tint );
                }
            }
        }
    }

    bool cameraShot( Vector3 &pos, Vector3 &target ) const override
    {
        if ( g_closeupKind.empty() || m_stage < 0 || m_stage >= static_cast<int>( m_c.size() ) ) return false;
        const CritterS &c = m_c[static_cast<size_t>( m_stage )];
        const KindOpsS &o = kindOps( c.m_kind );
        const float     a = g_closeupAngle * DegToRad;
        target = { c.m_pos.x, c.m_pos.y + o.m_camLift * c.m_scale / o.m_scale + ( c.m_kind == CritterKindE::SQUIRREL ? c.m_lift * 0.5f : 0.0f ), c.m_pos.z };
        if ( c.m_kind == CritterKindE::BUTTERFLY || c.m_kind == CritterKindE::DRAGONFLY || c.m_kind == CritterKindE::FIREFLY ) target = c.m_pos;
        static const float scale = std::getenv( "EVERGREEN_CRITTER_DIST" ) ? static_cast<float>( std::atof( std::getenv( "EVERGREEN_CRITTER_DIST" ) ) ) : 1.0f;   // debug: closer
        pos = { target.x + std::sin( a ) * o.m_camDist * scale, target.y + 0.25f * scale, target.z + std::cos( a ) * o.m_camDist * scale };
        return true;
    }

private:
    ModelS         m_models[static_cast<int>( CritterKindE::COUNT )];
    ModelS         m_duck[2];   ///< the drake and the duckling
    bool           m_built = false;
    const Terrain *m_terrain = nullptr;
    WorldS         m_w;
    std::vector<CritterS> m_c;
    Mesh           m_static = {};
    bool           m_spawned = false;
    bool           m_inScript = false;
    int            m_stage = -1;
    float          m_script = 0.0f;
    bool           m_seenKind[static_cast<int>( CritterKindE::COUNT )] = {};

    /** @brief Makes the animals of the hole. */
    void spawn( const DecorContextS &ctx )
    {
        m_spawned = true;
        m_c.clear();
        m_stage = -1;
        const std::vector<CritterPlanS> plans = planCritters( *m_terrain, ctx.m_graphics, ctx.m_evening, g_closeupKind );
        MeshBuilder statics;
        for ( const CritterPlanS &p : plans )
        {
            CritterS c = makeCritter( p, m_w );
            c.m_model = &m_models[static_cast<int>( p.m_kind )];
            if ( p.m_kind == CritterKindE::DUCK && p.m_variant > 0 ) c.m_model = &m_duck[p.m_variant - 1];
            if ( p.m_kind == CritterKindE::DUCK && p.m_variant == 2 ) c.m_scale *= 0.42f;
            if ( !g_closeupKind.empty() && m_stage < 0 )
            {
                m_stage = static_cast<int>( m_c.size() );
                c.m_stage = true;
                c.m_radius = std::min( c.m_radius, 1.4f );
                c.m_yaw = g_closeupAngle * DegToRad + 0.55f;
            }
            if ( p.m_kind == CritterKindE::MOLE )
            {
                blob( statics, { p.m_pos.x, p.m_pos.y, p.m_pos.z }, { 0.34f, 0.15f, 0.34f }, { 126, 92, 66, 255 }, { 88, 64, 46, 255 }, 14, 6 );
                blob( statics, { p.m_pos.x, p.m_pos.y + 0.135f, p.m_pos.z }, { 0.1f, 0.02f, 0.1f }, { 36, 26, 22, 255 }, 10, 3 );
            }
            if ( p.m_kind == CritterKindE::FROG )
            {
                for ( int k = 0; k < 4; ++k )
                {
                    const float x = p.m_pos.x + ( k == 0 ? 0.0f : std::sin( k * 2.1f ) * 1.1f ), z = p.m_pos.z + ( k == 0 ? 0.0f : std::cos( k * 2.1f ) * 1.1f );
                    if ( !m_w.swimmable( x, z, p.m_pos.y ) ) continue;
                    const float r = 0.42f + 0.06f * k;
                    statics.frustum( { x, p.m_pos.y + 0.012f, z }, 0.014f, r, r * 0.97f, 14, { 76, 150, 74, 255 }, { 100, 176, 84, 255 }, true );
                    if ( k == 2 ) blob( statics, { x + 0.1f, p.m_pos.y + 0.04f, z }, { 0.07f, 0.04f, 0.07f }, { 255, 170, 196, 255 }, { 240, 120, 160, 255 }, 8, 4 );
                }
            }
            m_c.push_back( c );
        }
        m_static = statics.empty() ? Mesh{} : statics.build();
    }

    /** @brief The close-up's script: a shot flies over, lands, a birdie, a bogey (every 17 s: quiet until 4.5 s). */
    void scriptCloseup( float dt )
    {
        if ( m_stage < 0 ) return;
        const float prev = std::fmod( m_script, 17.0f );
        m_script += dt;
        const float now = std::fmod( m_script, 17.0f );
        const CritterS &s = m_c[static_cast<size_t>( m_stage )];
        const bool      wet = s.m_kind == CritterKindE::FROG || s.m_kind == CritterKindE::FISH || s.m_kind == CritterKindE::DUCK || s.m_kind == CritterKindE::SWAN;
        const Vector3   land = { s.m_pos.x + 2.2f, s.m_pos.y, s.m_pos.z + 1.2f };
        const Vector3   start = { s.m_pos.x - 12.0f, s.m_pos.y + 0.3f, s.m_pos.z - 6.0f };
        auto crossed = [&]( float t ) { return prev < t && now >= t || ( now < prev && t <= now ); };
        m_w.m_ballFlying = now > 4.5f && now < 6.5f;
        if ( m_w.m_ballFlying )
        {
            const float u = ( now - 4.5f ) / 2.0f;
            m_w.m_ball = Vector3Lerp( start, land, u );
            m_w.m_ball.y += 5.0f * 4.0f * u * ( 1.0f - u );
            m_w.m_ballVel = Vector3Normalize( land - start ) * 20.0f;
        }
        else
            m_w.m_ball = land;
        auto fire = [&]( DecorEventS e )
        {
            m_inScript = true;
            onEvent( e );
            m_inScript = false;
        };
        if ( crossed( 4.5f ) ) fire( { DecorEventE::SHOT_STRUCK, start, 0.8f } );
        if ( crossed( 6.5f ) ) fire( { wet ? DecorEventE::SPLASH : DecorEventE::BALL_LANDED, land, 1.0f } );
        if ( crossed( 10.0f ) ) fire( { DecorEventE::HOLED, m_w.m_pin, 1.0f, 3, 4 } );
        if ( crossed( 14.0f ) ) fire( { DecorEventE::HOLED, m_w.m_pin, 1.0f, 5, 4 } );
    }

    /** @brief A critter close to the camera and in front of it gets into the album. */
    void noticeCritter( CritterS &c, const DecorContextS &ctx )
    {
        if ( m_seenKind[static_cast<int>( c.m_kind )] )
        {
            c.m_seen = true;
            return;
        }
        const Vector3 to = c.m_pos - ctx.m_camera, fwd = ctx.m_cameraTarget - ctx.m_camera;
        const float   d = Vector3Length( to );
        if ( d > 13.0f || d < 0.3f || Vector3Length( fwd ) < 0.01f ) return;
        if ( Vector3DotProduct( Vector3Normalize( to ), Vector3Normalize( fwd ) ) < 0.82f ) return;
        m_seenKind[static_cast<int>( c.m_kind )] = true;
        c.m_seen = true;
        critterDiscover( c.m_kind, ctx.m_settings );
    }
};

const DecorRegistrarS g_critters( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<CritterLayer>(); } );

}   // namespace

}   // namespace evergreen
