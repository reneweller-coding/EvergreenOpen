/**
 * @file Critters.cpp
 * @brief The critter layer: shared rig and motion helpers, the toy shading pass, the planning of where each animal
 *        starts (seeded per hole, read off the terrain, the course's landscape and the hole's decor spots), the
 *        events' reactions, the close-up camera and the drawing (with soft contact shadows).
 * @author Rene Weller
 */
#include "PhotoTasks.h"
#include "Critters.h"

#include "CompanionRig.h"

#include "CritterShaders.h"
#include "FeastProps.h"
#include "Feasts.h"
#include "Lang.h"
#include "Season.h"
#include "Weather.h"
#include "Shaders.h"
#include "Xmas.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <future>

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
EVERGREEN_KIND( Deer )
EVERGREEN_KIND( Heron )
EVERGREEN_KIND( Gull )
EVERGREEN_KIND( Fox )
EVERGREEN_KIND( Sheep )
EVERGREEN_KIND( Marmot )
EVERGREEN_KIND( Bee )
EVERGREEN_KIND( Cat )
EVERGREEN_KIND( Owl )
EVERGREEN_KIND( Badger )

namespace
{

std::string g_closeupKind;       ///< --critter-closeup
float       g_closeupAngle = 180.0f;

#define EVERGREEN_OPS( Id, De, En, DescDe, DescEn, Scale, Dist, Lift, Name ) \
    { Id, De, En, DescDe, DescEn, Scale, Dist, Lift, &build##Name, &update##Name, &event##Name }

const KindOpsS g_ops[static_cast<int>( CritterKindE::COUNT )] = {
    EVERGREEN_OPS( "squirrel", "Eichhörnchen", "Squirrel", "Huscht von Baum zu Baum, knabbert Nüsse und schaut jedem Ball neugierig nach.",
                   "Scurries from tree to tree, nibbles nuts and watches every ball with big curious eyes.", 2.3f, 1.8f, 0.19f, Squirrel ),
    EVERGREEN_OPS( "sparrow", "Spatz", "Sparrow", "Hüpft und pickt am Abschlag und flattert beim Schlag empört davon.",
                   "Hops and pecks by the tee and flutters off in a huff at the shot.", 2.9f, 1.6f, 0.15f, Sparrow ),
    EVERGREEN_OPS( "duck", "Ente", "Duck", "Paddelt mit ihren Küken im Gänsemarsch über den Teich.",
                   "Paddles across the pond with her ducklings in a tidy little line.", 1.9f, 2.3f, 0.14f, Duck ),
    EVERGREEN_OPS( "swan", "Schwan", "Swan", "Gleitet stolz über das Wasser und verneigt sich vor guten Putts.",
                   "Glides proudly over the water and bows to a good putt.", 1.3f, 3.2f, 0.45f, Swan ),
    EVERGREEN_OPS( "mole", "Maulwurf", "Mole", "Schaut aus seinem Hügel und klatscht nach einem guten Schlag.",
                   "Peeks out of its hill and claps after a good shot.", 2.3f, 1.9f, 0.45f, Mole ),
    EVERGREEN_OPS( "rabbit", "Hase", "Rabbit", "Mümmelt im Rough und macht Männchen, wenn etwas geschieht.",
                   "Nibbles in the rough and sits up tall whenever something happens.", 2.2f, 2.2f, 0.2f, Rabbit ),
    EVERGREEN_OPS( "hedgehog", "Igel", "Hedgehog", "Schnüffelt gemütlich umher und rollt sich bei Gefahr zur Kugel.",
                   "Snuffles about at its own pace and rolls into a ball when startled.", 2.3f, 1.6f, 0.1f, Hedgehog ),
    EVERGREEN_OPS( "frog", "Frosch", "Frog", "Sitzt auf einem Seerosenblatt und springt mit einem Plopp ins Wasser.",
                   "Sits on a lily pad and hops in with a happy plop.", 2.6f, 1.3f, 0.07f, Frog ),
    EVERGREEN_OPS( "fish", "Fisch", "Fish", "Springt aus dem Teich, wenn es irgendwo platscht.", "Leaps out of the pond whenever something splashes.",
                   1.6f, 2.2f, 0.25f, Fish ),
    EVERGREEN_OPS( "dachshund", "Dackel", "Dachshund", "Dein Caddie: wedelt, trabt dem Ball nach und dreht sich beim Birdie im Kreis.",
                   "Your caddie: wags, trots after the ball and spins in circles at a birdie.", 1.6f, 2.2f, 0.17f, Dachshund ),
    EVERGREEN_OPS( "butterfly", "Schmetterling", "Butterfly", "Taumelt von Blüte zu Blüte über die Wiese.", "Tumbles from flower to flower over the meadow.",
                   1.8f, 1.0f, 0.0f, Butterfly ),
    EVERGREEN_OPS( "dragonfly", "Libelle", "Dragonfly", "Schwirrt in Sprüngen über dem Wasser und steht dann ganz still.",
                   "Darts over the water, then hangs perfectly still.", 1.8f, 1.0f, 0.0f, Dragonfly ),
    EVERGREEN_OPS( "firefly", "Glühwürmchen", "Firefly", "Funkelt am Abend im Gras wie kleine Laternen.", "Twinkles in the evening grass like tiny lanterns.",
                   1.0f, 1.0f, 0.0f, Firefly ),
    EVERGREEN_OPS( "deer", "Reh", "Deer", "Äst still am Waldrand und hebt neugierig den Kopf.", "Grazes quietly at the forest edge and lifts its head to look.",
                   1.25f, 2.8f, 0.6f, Deer ),
    EVERGREEN_OPS( "heron", "Graureiher", "Heron", "Steht geduldig auf einem Bein am Ufer und wartet auf Fische.",
                   "Stands patiently on one leg by the water, waiting for a fish.", 1.35f, 2.4f, 0.6f, Heron ),
    EVERGREEN_OPS( "gull", "Möwe", "Gull", "Segelt im Küstenwind und hält auf den Pfosten Ausschau.", "Sails on the sea breeze and keeps watch from the posts.",
                   1.6f, 1.8f, 0.2f, Gull ),
    EVERGREEN_OPS( "fox", "Fuchs", "Fox", "Trabt durch die Dünen und springt kopfüber ins Gras nach Mäusen.",
                   "Trots through the dunes and dives head first into the grass after mice.", 1.6f, 2.6f, 0.3f, Fox ),
    EVERGREEN_OPS( "sheep", "Schaf", "Sheep", "Grast auf der Almwiese und blökt freundlich jedem Schlag hinterher.",
                   "Grazes the alpine meadow and bleats a friendly hello at every shot.", 1.2f, 2.8f, 0.45f, Sheep ),
    EVERGREEN_OPS( "marmot", "Murmeltier", "Marmot", "Hält Wache auf seinem Hügel und pfeift, wenn ein Ball kommt.",
                   "Stands sentinel on its mound and whistles when a ball comes.", 2.2f, 2.2f, 0.28f, Marmot ),
    EVERGREEN_OPS( "bee", "Biene", "Bee", "Summt fleißig um die Blüten und den Bienenstock.", "Buzzes busily round the blossom and the hive.",
                   2.4f, 0.8f, 0.0f, Bee ),
    EVERGREEN_OPS( "cat", "Katze", "Cat", "Döst auf der Bank in der Sonne und blinzelt dir zu.", "Dozes on the bench in the sun and blinks at you slowly.",
                   1.8f, 2.0f, 0.22f, Cat ),
    EVERGREEN_OPS( "owl", "Eule", "Owl", "Sitzt am Abend im Baum und dreht den Kopf nach jedem Ball.",
                   "Sits in a tree in the evening and turns its head after every ball.", 1.8f, 1.6f, 0.2f, Owl ),
    EVERGREEN_OPS( "badger", "Dachs", "Badger", "Schnüffelt am Waldrand nach Würmern und setzt sich neugierig auf, wenn ein Ball kommt.",
                   "Snuffles for worms at the forest's edge and sits up curiously when a ball comes.", 1.5f, 2.2f, 0.16f, Badger ),
};

/** @brief A swimmable spot every 2 m with its water level. */
struct PondPointS
{
    float m_x, m_z, m_level;
};

// The toy shading program (shared by the critters and the decor).
Shader   g_toon = {};
Material g_toonMat = {};
int      g_locPart = -1, g_locOutline = -1;
bool     g_toonTried = false;
Renderer *g_toonFor = nullptr;

}   // namespace

const KindOpsS &kindOps( CritterKindE k )
{
    return g_ops[std::clamp( static_cast<int>( k ), 0, static_cast<int>( CritterKindE::COUNT ) - 1 )];
}

bool critterAquatic( CritterKindE k )
{
    return k == CritterKindE::DUCK || k == CritterKindE::SWAN || k == CritterKindE::FROG || k == CritterKindE::FISH;
}

bool critterFlier( CritterKindE k )
{
    return k == CritterKindE::BUTTERFLY || k == CritterKindE::DRAGONFLY || k == CritterKindE::FIREFLY || k == CritterKindE::BEE;
}

bool critterPerched( const CritterPlanS &p )
{
    return ( p.m_kind == CritterKindE::SPARROW && p.m_variant == 1 ) || p.m_kind == CritterKindE::OWL || ( p.m_kind == CritterKindE::GULL && p.m_variant != 2 ) ||
           ( p.m_kind == CritterKindE::CAT && p.m_variant == 1 );
}

// ---- The toy shading ---------------------------------------------------------------------------------------------

void ToonList::flush( Renderer &r )
{
    if ( m_items.empty() ) return;
    if ( r.inShadowPass() )
    {
        for ( const ItemS &it : m_items )
            if ( it.m_part != 1 ) r.draw( *it.m_mesh, LitModeE::PLAIN, it.m_at );
        m_items.clear();
        return;
    }
    if ( !g_toonTried )
    {
        g_toonTried = true;
        const std::string v = shaderSource( defaultGlsl(), CritterVs ), f = shaderSource( defaultGlsl(), CritterFs );
        g_toon = LoadShaderFromMemory( v.c_str(), f.c_str() );
        if ( g_toon.id > 0 )
        {
            g_locPart = GetShaderLocation( g_toon, "part" );
            g_locOutline = GetShaderLocation( g_toon, "outline" );
            g_toonMat = LoadMaterialDefault();
            g_toonMat.shader = g_toon;
        }
    }
    if ( g_toon.id == 0 )
    {
        for ( const ItemS &it : m_items ) r.draw( *it.m_mesh, it.m_part == 1 ? LitModeE::UNLIT : LitModeE::PLAIN, it.m_at );
        m_items.clear();
        return;
    }
    if ( g_toonFor != &r )
    {
        r.addLitShader( g_toon );
        g_toonFor = &r;
    }
    int   last = -1;
    float zero = 0.0f;
    SetShaderValue( g_toon, g_locOutline, &zero, SHADER_UNIFORM_FLOAT );
    for ( const ItemS &it : m_items )
    {
        if ( it.m_part != last ) SetShaderValue( g_toon, g_locPart, &it.m_part, SHADER_UNIFORM_INT ), last = it.m_part;
        DrawMesh( *it.m_mesh, g_toonMat, it.m_at );
    }
    rlDrawRenderBatchActive();
    rlSetCullFace( RL_CULL_FACE_FRONT );
    float lastO = -1.0f;
    const int fur = 0;
    SetShaderValue( g_toon, g_locPart, &fur, SHADER_UNIFORM_INT );
    for ( const ItemS &it : m_items )
    {
        if ( it.m_outline <= 0.0f || it.m_part == 1 ) continue;
        if ( it.m_outline != lastO ) SetShaderValue( g_toon, g_locOutline, &it.m_outline, SHADER_UNIFORM_FLOAT ), lastO = it.m_outline;
        DrawMesh( *it.m_mesh, g_toonMat, it.m_at );
    }
    rlDrawRenderBatchActive();
    rlSetCullFace( RL_CULL_FACE_BACK );
    SetShaderValue( g_toon, g_locOutline, &zero, SHADER_UNIFORM_FLOAT );
    m_items.clear();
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
        m_lod.push_back( Mesh{} );
    }
    m_nodes.push_back( n );
    return static_cast<int>( m_nodes.size() ) - 1;
}

int ModelS::add( int parent, const Sculpt &s, Vector3 pos, Vector3 rot, int cells, int part )
{
    NodeS n;
    n.m_parent = parent;
    n.m_pos = pos;
    n.m_rot = rot;
    n.m_part = part;
    if ( !s.empty() )
    {
        MeshBuilder fine, coarse;
        s.build( fine, cells );
        s.build( coarse, std::max( 8, cells / 2 ) );
        n.m_mesh = static_cast<int>( m_meshes.size() );
        m_meshes.push_back( fine.build() );
        m_lod.push_back( coarse.build() );
    }
    m_nodes.push_back( n );
    return static_cast<int>( m_nodes.size() ) - 1;
}

int ModelS::joint( int parent, Vector3 pos, Vector3 rot )
{
    return add( parent, MeshBuilder(), pos, rot );
}

int ModelS::eyes( int head, Vector3 pos, float r, float yaw, Color iris )
{
    int first = -1;
    for ( float sd : { 1.0f, -1.0f } )
    {
        Sculpt s;
        s.ellipsoid( {}, { r, r * 1.12f, r * 0.72f }, iris );
        // a lighter ring low in the iris, two sparkles high on the outer side
        s.paint( { 0.0f, -r * 0.45f, r * 0.55f }, { r * 0.75f, r * 0.45f, r * 0.5f }, mixColor( iris, { 120, 90, 70, 255 }, 0.45f ), 0.6f );
        s.paint( { sd * r * 0.3f, r * 0.42f, r * 0.62f }, { r * 0.3f, r * 0.32f, r * 0.3f }, WHITE, 0.15f );
        s.paint( { -sd * r * 0.25f, -r * 0.3f, r * 0.66f }, { r * 0.14f, r * 0.14f, r * 0.14f }, WHITE, 0.2f );
        const int i = add( head, s, { sd * pos.x, pos.y, pos.z }, { 0.0f, sd * yaw, 0.0f }, 14, 1 );
        if ( first < 0 ) first = i;
    }
    return first;
}

void ModelS::release()
{
    for ( Mesh &m : m_meshes )
        if ( m.vertexCount > 0 ) UnloadMesh( m );
    for ( Mesh &m : m_lod )
        if ( m.vertexCount > 0 ) UnloadMesh( m );
    m_meshes.clear();
    m_lod.clear();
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
    if ( c.m_blink < -0.13f ) c.m_blink = c.m_rng.below( 5 ) == 0 ? 0.25f : c.m_rng.range( 1.8f, 5.0f );   // now and then a double blink
    c.m_breath += dt;
}

void watchPoint( CritterS &c, Vector3 eye, Vector3 target, float dt, float limit, float bodyTurn )
{
    const Vector3 d = target - eye;
    const float   h = std::hypot( d.x, d.z );
    const float   raw = wrapAngle( yawOf( d.x, d.z ) - c.m_yaw );
    const float   yaw = clampf( raw, -limit, limit );
    const float   pit = clampf( -std::atan2( d.y, std::max( h, 0.01f ) ), -0.7f, 0.6f );
    // eased: a quick start that slows into the target, never a snap
    const float k = std::min( 1.0f, 6.0f * dt );
    const float maxStep = 4.0f * dt;
    c.m_headYaw += clampf( ( yaw - c.m_headYaw ) * k, -maxStep, maxStep );
    c.m_headPitch += clampf( ( pit - c.m_headPitch ) * k, -maxStep, maxStep );
    if ( bodyTurn > 0.0f && std::fabs( raw ) > limit * 0.7f ) c.m_yaw = turnYaw( c.m_yaw, c.m_yaw + raw, bodyTurn, dt );
}

void headIdle( CritterS &c, float dt, float sway )
{
    const float k = std::min( 1.0f, 3.0f * dt );
    // looks about in calm glances: holds a direction, then turns to another
    const float glance = std::floor( c.m_age * 0.45f + c.m_aux[3] );
    const float target = sway * ( std::sin( glance * 12.9898f ) );
    c.m_headYaw += ( target - c.m_headYaw ) * k;
    c.m_headPitch += ( 0.06f * std::sin( c.m_age * 1.1f + c.m_aux[3] ) - c.m_headPitch ) * k;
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
    if ( dist < 0.1f && c.m_airK < 0.0f )
    {
        hopRest( c, dt );
        return true;
    }
    const float want = yawOf( dx, dz );
    if ( c.m_airK < 0.0f ) c.m_yaw = turnYaw( c.m_yaw, want, 9.0f, dt );
    if ( c.m_airK < 0.0f && c.m_hopT == 0.0f && std::fabs( wrapAngle( want - c.m_yaw ) ) > 0.45f )
    {
        hopRest( c, dt );
        return false;
    }
    c.m_gait = approach( c.m_gait, 1.0f, 12.0f, dt );
    c.m_hopT += dt / period;
    // A hop: anticipation (a squat), the air, the landing's settle.
    constexpr float Pre = 0.16f, Air = 0.62f;
    if ( c.m_hopT >= 1.0f )
    {
        c.m_hopT = 0.0f;
        if ( dist < 0.1f ) return true;
    }
    if ( c.m_hopT < Pre )
    {
        c.m_airK = -1.0f;
        c.m_lift = 0.0f;
        c.m_crouch = std::sin( 0.5f * Pi * c.m_hopT / Pre );
    }
    else if ( c.m_hopT < Pre + Air )
    {
        const float k = ( c.m_hopT - Pre ) / Air;
        c.m_airK = k;
        c.m_lift = height * std::sin( Pi * k );
        c.m_crouch = std::max( 0.0f, 1.0f - k * 5.0f );
        const float step = std::min( hopLen * dt / ( period * Air ), std::max( dist, 0.0f ) );
        if ( dist > 0.02f )
        {
            const float nx = c.m_pos.x + dx / dist * step, nz = c.m_pos.z + dz / dist * step;
            if ( w.walkable( nx, nz ) )
            {
                c.m_pos.x = nx;
                c.m_pos.z = nz;
            }
            else
                c.m_target = c.m_pos;   // blocked: land here
        }
    }
    else
    {
        c.m_airK = -1.0f;
        c.m_lift = 0.0f;
        c.m_crouch = std::sin( Pi * ( c.m_hopT - Pre - Air ) / ( 1.0f - Pre - Air ) ) * 0.8f;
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
    if ( err > 0.9f )
    {
        // turning on the spot: the feet step round
        c.m_phase += turn * dt * 0.15f;
        c.m_gait = approach( c.m_gait, 0.35f, 8.0f, dt );
        return false;
    }
    const float step = std::min( speed * dt * ( 1.0f - err / 1.0f ), dist );
    const float nx = c.m_pos.x + std::sin( c.m_yaw ) * step, nz = c.m_pos.z + std::cos( c.m_yaw ) * step;
    if ( !w.walkable( nx, nz ) )
    {
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        return true;
    }
    c.m_pos.x = nx;
    c.m_pos.z = nz;
    c.m_phase += step / ( stride * c.m_scale );
    c.m_gait = approach( c.m_gait, 1.0f, 10.0f, dt );
    return false;
}

void settle( CritterS &c, const WorldS &w )
{
    c.m_pos.y = w.ground( c.m_pos.x, c.m_pos.z ) + c.m_lift * c.m_scale;
}

void followThrough( CritterS &c, float dt, float stiff )
{
    if ( dt <= 0.0f ) return;
    // vertical: the body's velocity pushes the loose parts the other way
    const float vy = ( c.m_pos.y - c.m_prevY ) / dt;
    c.m_prevY = c.m_pos.y;
    const float vyc = clampf( vy, -3.0f, 3.0f );
    const float target = -vyc * 0.35f;
    c.m_springV += ( ( target - c.m_spring ) * stiff * stiff - c.m_springV * stiff * 0.9f ) * dt;
    c.m_spring += c.m_springV * dt;
    c.m_spring = clampf( c.m_spring, -0.9f, 0.9f );
    // sideways: turning swings ears and tails outwards
    const float yr = clampf( wrapAngle( c.m_yaw - c.m_prevYaw ) / dt, -8.0f, 8.0f );
    c.m_prevYaw = c.m_yaw;
    const float st = -yr * 0.08f;
    c.m_swingV += ( ( st - c.m_swing ) * stiff * stiff * 0.6f - c.m_swingV * stiff * 0.7f ) * dt;
    c.m_swing += c.m_swingV * dt;
    c.m_swing = clampf( c.m_swing, -0.7f, 0.7f );
}

float legCycle( float phase, float amp, float &lift )
{
    const float     p = phase - std::floor( phase );
    constexpr float Stance = 0.6f;
    if ( p < Stance )
    {
        // on the ground: from in front (-amp) linearly to behind (+amp), the body moving over the foot
        lift = 0.0f;
        return amp * ( -1.0f + 2.0f * p / Stance );
    }
    const float k = ( p - Stance ) / ( 1.0f - Stance );
    lift = std::sin( Pi * k );
    return amp * std::cos( Pi * k );
}

// ---- The world's helpers -----------------------------------------------------------------------------------------

bool WorldS::walkable( float x, float z ) const
{
    const Terrain &t = *m_terrain;
    const Vector2  lo = t.gridMin(), hi = t.gridMax();
    if ( x < lo.x + 2.0f || z < lo.y + 2.0f || x > hi.x - 2.0f || z > hi.y - 2.0f ) return false;
    for ( int k = 0; k < 9; ++k )
    {
        const float ox = k == 1 ? 0.6f : k == 2 ? -0.6f : k == 5 || k == 6 ? 0.45f : k == 7 || k == 8 ? -0.45f : 0.0f;
        const float oz = k == 3 ? 0.6f : k == 4 ? -0.6f : k == 5 || k == 7 ? 0.45f : k == 6 || k == 8 ? -0.45f : 0.0f;
        const float px = x + ox, pz = z + oz;
        switch ( t.surfaceAt( px, pz ) )
        {
        case SurfaceE::WATER:
        case SurfaceE::BUNKER:
        case SurfaceE::TEE:
        case SurfaceE::PUTTING_GREEN:
        case SurfaceE::OB:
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
    std::vector<Vector3>    m_taken;   ///< places given out (kept apart)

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

    float length() const { return m_t.centreLine().empty() ? 1.0f : m_t.centreLine().back().m_along; }

    /** @return the place is free (not too near one given out) */
    bool free( float x, float z, float gap ) const
    {
        for ( const Vector3 &p : m_taken )
            if ( std::hypot( p.x - x, p.z - z ) < gap ) return false;
        return true;
    }

    /** @return the place is fine for a land animal (walkable, not on a path, not out of bounds, off the line of play) */
    bool landOk( float x, float z, bool forestOk ) const
    {
        if ( !m_w.walkable( x, z ) ) return false;
        const SurfaceE su = m_t.surfaceAt( x, z );
        if ( su == SurfaceE::PATH || su == SurfaceE::OB || ( !forestOk && su == SurfaceE::FOREST ) ) return false;
        return true;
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
            if ( !landOk( x, z, forestOk ) || !free( x, z, 2.0f ) ) continue;
            if ( dist2( { x, 0, z }, m_t.tee() ) < 8.0f || dist2( { x, 0, z }, m_t.pin() ) < 14.0f ) continue;
            out = { x, m_t.heightAt( x, z ), z };
            return true;
        }
        return false;
    }

    /** @brief A place seen from the tee's camera: 9-26 m ahead, beside the line of play, off the fairway. */
    bool teeSide( Vector3 &out, float lateralLo = 4.0f, float lateralHi = 8.0f )
    {
        const Vector3 tee = m_t.tee();
        const Vector2 ahead = m_t.centreAt( 30.0f );
        Vector2       dir = { ahead.x - tee.x, ahead.y - tee.z };
        const float   dl = std::hypot( dir.x, dir.y );
        dir = dl > 0.01f ? Vector2{ dir.x / dl, dir.y / dl } : Vector2{ 0, 1 };
        for ( int tries = 0; tries < 120; ++tries )
        {
            // in the aiming camera's view: a few metres beside the line from the tee, not on the fairway
            const float along = m_rng.range( 7.0f, 16.0f ) + tries * 0.1f, sd = m_rng.below( 2 ) ? 1.0f : -1.0f;
            const float off = m_rng.range( lateralLo, lateralHi ) + tries * 0.05f;
            const float x = tee.x + dir.x * along + dir.y * sd * off, z = tee.z + dir.y * along - dir.x * sd * off;
            if ( !landOk( x, z, false ) || !free( x, z, 2.5f ) ) continue;
            if ( m_t.surfaceAt( x, z ) == SurfaceE::FAIRWAY || dist2( { x, 0, z }, tee ) < 6.0f ) continue;
            out = { x, m_t.heightAt( x, z ), z };
            return true;
        }
        return false;
    }

    /** @brief A place round the green, beside or behind it (never in front, on the line of play). */
    bool greenSide( Vector3 &out, float rLo = -1.0f, float rHi = -1.0f )
    {
        // just off the green (its size from the hole), so the putting camera sees it past the pin
        const Vector2 gr = m_t.hole().m_green.m_radii;
        if ( rLo < 0.0f ) rLo = std::max( gr.x, gr.y ) + 2.5f, rHi = rLo + 6.0f;
        const Vector3 pin = m_t.pin();
        const Vector2 back = m_t.centreAt( std::max( 0.0f, length() - 45.0f ) );
        Vector2       app = { pin.x - back.x, pin.z - back.y };
        const float   al = std::hypot( app.x, app.y );
        app = al > 0.01f ? Vector2{ app.x / al, app.y / al } : Vector2{ 0, 1 };
        for ( int tries = 0; tries < 90; ++tries )
        {
            const float a = m_rng.range( 0.0f, 2.0f * Pi ), r = m_rng.range( rLo, rHi );
            const float dx = std::sin( a ), dz = std::cos( a );
            if ( dx * app.x + dz * app.y < ( tries < 60 ? 0.35f : -0.15f ) ) continue;   // behind the pin first; never in front: the approach
            const float x = pin.x + dx * r, z = pin.z + dz * r;
            if ( !landOk( x, z, false ) || !free( x, z, 2.5f ) ) continue;
            out = { x, m_t.heightAt( x, z ), z };
            return true;
        }
        return false;
    }

    /** @brief A dry bank point by the water (near a point if given). */
    bool bank( Vector3 &out, const Vector2 *near = nullptr )
    {
        const Vector2 lo = m_t.gridMin(), hi = m_t.gridMax();
        float best = 1e9f;
        bool  found = false;
        for ( float z = lo.y + 3.0f; z < hi.y - 3.0f; z += 1.0f )
            for ( float x = lo.x + 3.0f; x < hi.x - 3.0f; x += 1.0f )
            {
                if ( m_t.waterLevelAt( x, z ) != Terrain::NoWater ) continue;
                const float px = x, pz = z;
                bool wet = false;
                for ( int k = 0; k < 8 && !wet; ++k )
                {
                    const float a = k * Pi / 4.0f;
                    const float l = m_t.waterLevelAt( px + std::sin( a ) * 1.4f, pz + std::cos( a ) * 1.4f );
                    wet = l != Terrain::NoWater && l - m_t.heightAt( px + std::sin( a ) * 1.4f, pz + std::cos( a ) * 1.4f ) > 0.05f;
                }
                if ( !wet ) continue;
                const SurfaceE su = m_t.surfaceAt( px, pz );
                if ( su == SurfaceE::TEE || su == SurfaceE::PUTTING_GREEN || su == SurfaceE::FRINGE || su == SurfaceE::BUNKER || su == SurfaceE::WATER ||
                     su == SurfaceE::OB )
                    continue;
                if ( m_t.fairwayEdgeAt( px, pz ) < 2.0f ) continue;
                if ( !free( px, pz, 3.0f ) ) continue;
                const float d = near ? std::hypot( px - near->x, pz - near->y ) : m_rng.uniform() * 100.0f;
                if ( d < best ) best = d, out = { px, m_t.heightAt( px, pz ), pz }, found = true;
            }
        return found;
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

    /** @brief The nearest walkable place to a point (a decor spot), searched in rings. */
    bool nearLand( Vector2 p, Vector3 &out, float maxR = 12.0f )
    {
        for ( float r = 0.0f; r <= maxR; r += 1.0f )
            for ( int k = 0; k < ( r == 0.0f ? 1 : 12 ); ++k )
            {
                const float a = k * Pi / 6.0f + r;
                const float x = p.x + std::sin( a ) * r, z = p.y + std::cos( a ) * r;
                if ( landOk( x, z, true ) && free( x, z, 1.5f ) )
                {
                    out = { x, m_t.heightAt( x, z ), z };
                    return true;
                }
            }
        return false;
    }
};

}   // namespace

std::vector<CritterPlanS> planCritters( const Terrain &t, int graphics, bool evening, const std::string &only, ThemeE theme )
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
        f.m_taken.push_back( p );
        return static_cast<int>( v.size() ) - 1;
    };
    auto wants = [&]( CritterKindE k ) { return only.empty() || only == kindOps( k ).m_id; };
    const bool closeup = !only.empty();
    auto spots = [&]( const char *a, const char *b = nullptr )
    {
        std::vector<Vector2> s;
        for ( const DecorSpotS &d : t.hole().m_decor )
            if ( d.m_kind == a || ( b && d.m_kind == b ) ) s.push_back( d.m_pos );
        return s;
    };
    const bool parkland = theme == ThemeE::PARKLAND, lakes = theme == ThemeE::LAKES, links = theme == ThemeE::LINKS, autumn = theme == ThemeE::AUTUMN,
               alpine = theme == ThemeE::ALPINE, orchard = theme == ThemeE::ORCHARD, heath = theme == ThemeE::HEATH, vineyard = theme == ThemeE::VINEYARD;
    Vector3 q;

    // The caddie first (it is always there).
    if ( wants( CritterKindE::DACHSHUND ) )
    {
        const Vector3 tee = t.tee();
        const Vector2 a = t.centreAt( 30.0f );
        Vector2       d = { a.x - tee.x, a.y - tee.z };
        const float   dl = std::max( std::hypot( d.x, d.y ), 0.01f );
        d = { d.x / dl, d.y / dl };
        // on the player's right, a little behind: where it sits at heel
        const int i = add( CritterKindE::DACHSHUND, { tee.x - d.y * 2.3f - d.x * 0.6f, tee.y, tee.z + d.x * 2.3f - d.y * 0.6f }, 0, 0.0f );
        v[static_cast<size_t>( i )].m_yaw = yawOf( d.x, d.y ) + 0.5f;
    }

    // Squirrels at trees beside the hole (a "squirrels" spot picks the tree nearest to it).
    if ( wants( CritterKindE::SQUIRREL ) && !links )
    {
        const std::vector<TreeS> &trees = t.trees();
        std::vector<int>          ok;
        const float               len = f.length();
        for ( int i = 0; i < static_cast<int>( trees.size() ); ++i )
        {
            const TreeS &tr = trees[i];
            if ( tr.m_conifer && trees.size() > 40 && !lakes ) continue;
            const float e = t.fairwayEdgeAt( tr.m_pos.x, tr.m_pos.z ), al = t.alongAt( tr.m_pos.x, tr.m_pos.z );
            if ( e > 2.0f && e < 30.0f && al > 0.0f && al < 0.97f * len ) ok.push_back( i );
        }
        std::vector<int> pref;
        for ( Vector2 s : spots( "squirrels", "squirrel" ) )
        {
            int   best = -1;
            float bd = 1e9f;
            for ( int i : ok )
            {
                const float d = std::hypot( trees[i].m_pos.x - s.x, trees[i].m_pos.z - s.y );
                if ( d < bd ) bd = d, best = i;
            }
            if ( best >= 0 ) pref.push_back( best );
        }
        // one tree near the tee when there is one (seen from the tee's camera)
        for ( int i : ok )
            if ( t.alongAt( trees[i].m_pos.x, trees[i].m_pos.z ) < 40.0f && t.fairwayEdgeAt( trees[i].m_pos.x, trees[i].m_pos.z ) < 14.0f )
            {
                pref.push_back( i );
                break;
            }
        const int want = pick( 1, 2, 3 );
        for ( int n = 0, tries = 0; n < want && !ok.empty() && tries < 60; ++tries )
        {
            const int    ti = tries < static_cast<int>( pref.size() ) ? pref[static_cast<size_t>( tries )] : ok[static_cast<size_t>( f.m_rng.below( static_cast<int>( ok.size() ) ) )];
            const TreeS &tr = trees[ti];
            const float  a = f.m_rng.range( 0.0f, 2.0f * Pi );
            const float  x = tr.m_pos.x + std::sin( a ) * ( tr.m_trunk + 0.8f ), z = tr.m_pos.z + std::cos( a ) * ( tr.m_trunk + 0.8f );
            if ( !f.m_w.walkable( x, z ) ) continue;
            const int i = add( CritterKindE::SQUIRREL, { x, t.heightAt( x, z ), z }, 0, 22.0f );
            v[static_cast<size_t>( i )].m_tree = ti;
            ++n;
        }
    }
    // Sparrows by the tee (in view: ahead and beside it), and one for the flagstick.
    if ( wants( CritterKindE::SPARROW ) && !links )
    {
        const Vector3 tee = t.tee();
        for ( int n = 0, tries = 0; n < pick( 2, 3, 4 ) && tries < 80; ++tries )
        {
            const float a = f.m_rng.range( -0.9f, 0.9f ) + yawOf( t.centreAt( 30.0f ).x - tee.x, t.centreAt( 30.0f ).y - tee.z ), d = f.m_rng.range( 5.0f, 9.0f ) + tries * 0.1f;
            const float x = tee.x + std::sin( a ) * d, z = tee.z + std::cos( a ) * d;
            if ( !f.m_w.walkable( x, z ) || t.fairwayEdgeAt( x, z ) < 0.5f ) continue;
            add( CritterKindE::SPARROW, { x, t.heightAt( x, z ), z }, 0, 4.0f ), ++n;
        }
        if ( g > 0 ) add( CritterKindE::SPARROW, t.pin(), 1, 0.0f );
    }
    // Water birds, frogs, fish, dragonflies.
    PondPointS p;
    std::vector<Vector2> duckSpots = spots( "ducks" );
    if ( !f.m_pond.empty() )
    {
        const Vector2 *spot = duckSpots.empty() ? nullptr : &duckSpots.front();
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
        if ( wants( CritterKindE::SWAN ) && ( g == 2 || lakes || vineyard ) && !links && !alpine && !heath && f.water( p ) ) add( CritterKindE::SWAN, { p.m_x, p.m_level, p.m_z }, 0, 12.0f );
        std::vector<Vector2> banks = spots( "pond_bank" );
        if ( wants( CritterKindE::FROG ) && ( g > 0 || closeup ) && f.water( p, banks.empty() ? nullptr : &banks.front() ) )
            add( CritterKindE::FROG, { p.m_x, p.m_level, p.m_z }, 3, 1.5f );
        if ( wants( CritterKindE::FISH ) && ( g > 0 || closeup ) && f.water( p ) ) add( CritterKindE::FISH, { p.m_x, p.m_level, p.m_z }, 0, 5.0f );
        if ( wants( CritterKindE::DRAGONFLY ) && ( g > 0 || closeup ) )
            for ( int k = 0; k < std::max( closeup ? 1 : 0, pick( 0, 1, 2 ) ); ++k )
                if ( f.water( p ) ) add( CritterKindE::DRAGONFLY, { p.m_x, p.m_level + 0.5f, p.m_z }, 0, 6.0f );
    }
    // A heron by the water (spots "heron", or any bank on the lakes and in the park).
    if ( wants( CritterKindE::HERON ) && ( g > 0 || closeup ) )
    {
        std::vector<Vector2> hs = spots( "heron" );
        const bool any = ( ( lakes || parkland || alpine ) && f.m_rng.below( 3 ) != 0 ) || heath || vineyard;   // the moor pond's, the river's heron
        if ( !hs.empty() || any || closeup )
            if ( f.bank( q, hs.empty() ? nullptr : &hs.front() ) ) add( CritterKindE::HERON, q, 0, 3.0f );
    }
    // Land animals in the rough: one beside the tee, one round the green (seen from the cameras), the rest scattered.
    auto groundKind = [&]( int i )
    {
        // what lives here, in turn
        static const CritterKindE park[] = { CritterKindE::RABBIT, CritterKindE::HEDGEHOG, CritterKindE::RABBIT };
        static const CritterKindE lks[] = { CritterKindE::RABBIT, CritterKindE::RABBIT, CritterKindE::FOX };
        static const CritterKindE alp[] = { CritterKindE::MARMOT, CritterKindE::RABBIT, CritterKindE::MARMOT };
        static const CritterKindE aut[] = { CritterKindE::HEDGEHOG, CritterKindE::RABBIT, CritterKindE::HEDGEHOG };
        static const CritterKindE hth[] = { CritterKindE::RABBIT, CritterKindE::FOX, CritterKindE::RABBIT };       // rabbits and hares, a fox
        static const CritterKindE vin[] = { CritterKindE::RABBIT, CritterKindE::HEDGEHOG, CritterKindE::RABBIT };
        const CritterKindE *a = links ? lks : alpine ? alp : autumn ? aut : heath ? hth : vineyard ? vin : park;
        return a[i % 3];
    };
    for ( int k = 0; k < 2; ++k )
    {
        const CritterKindE kind = groundKind( k );
        if ( !wants( kind ) || ( closeup && k > 0 ) ) continue;
        const bool okPlace = k == 0 ? f.teeSide( q ) : f.greenSide( q );
        if ( okPlace ) add( kind, q, k, kind == CritterKindE::FOX ? 12.0f : 4.0f );
    }
    if ( wants( CritterKindE::MOLE ) && !links && ( g > 0 || closeup ) && ( f.greenSide( q, 13.0f, 20.0f ) || f.land( q, 3.0f, 16.0f, 0.2f, 0.8f, false ) ) )
        add( CritterKindE::MOLE, q, 0, 1.2f );
    if ( wants( CritterKindE::RABBIT ) )
        for ( int k = 0; k < pick( 0, 1, 1 ); ++k )
            if ( f.land( q, 4.0f, 20.0f, 0.15f, 0.9f ) ) add( CritterKindE::RABBIT, q, k, 6.0f );
    if ( wants( CritterKindE::HEDGEHOG ) && ( parkland || autumn || orchard || vineyard || closeup ) && g > 0 && f.land( q, 4.0f, 16.0f, 0.15f, 0.9f ) )
        add( CritterKindE::HEDGEHOG, q, 0, 5.0f );
    // The landscape's own animals.
    if ( wants( CritterKindE::DEER ) && ( parkland || autumn || vineyard || heath || closeup ) && ( g > 0 || closeup ) )
    {
        const int n = closeup ? 1 : pick( 0, 1, 2 );
        for ( int k = 0; k < n; ++k )
            if ( f.land( q, 8.0f, 22.0f, k == 0 ? 0.1f : 0.5f, k == 0 ? 0.45f : 0.95f, true ) ) add( CritterKindE::DEER, q, k, 6.0f );
    }
    if ( wants( CritterKindE::FOX ) && ( links || closeup ) )
        for ( Vector2 s : spots( "fox" ) )
            if ( f.nearLand( s, q ) ) add( CritterKindE::FOX, q, 0, 10.0f );
    if ( wants( CritterKindE::FOX ) && closeup && v.empty() && f.land( q, 4.0f, 14.0f, 0.2f, 0.8f ) ) add( CritterKindE::FOX, q, 0, 6.0f );
    if ( wants( CritterKindE::GULL ) && ( links || closeup ) )
    {
        std::vector<Vector2> gs = spots( "gulls" );
        if ( gs.empty() && links ) gs.push_back( f.m_t.centreAt( f.length() * 0.5f ) );
        if ( closeup && gs.empty() && f.land( q, 4.0f, 10.0f, 0.2f, 0.6f ) ) gs.push_back( { q.x, q.z } );
        int n = 0;
        for ( Vector2 s : gs )
        {
            if ( n >= pick( 2, 4, 6 ) ) break;
            // one on a post by the spot (the post is the layer's), one on the ground, one sailing above
            Vector3 post;
            if ( f.nearLand( { s.x + 3.0f, s.y }, post, 10.0f ) ) add( CritterKindE::GULL, post, 1, 0.0f ), ++n;
            if ( closeup ) break;
            if ( f.nearLand( { s.x - 2.0f, s.y + 2.0f }, q, 10.0f ) ) add( CritterKindE::GULL, q, 2, 4.0f ), ++n;
            add( CritterKindE::GULL, { s.x, t.heightAt( s.x, s.y ) + 9.0f, s.y }, 0, 14.0f ), ++n;
        }
    }
    if ( wants( CritterKindE::SHEEP ) && ( alpine || heath || closeup ) )
    {
        std::vector<Vector2> ss = spots( "sheep" );
        Vector3 tq;
        if ( ss.empty() && ( f.teeSide( tq, 8.0f, 16.0f ) || f.land( tq, 6.0f, 18.0f, 0.2f, 0.7f ) ) ) ss.push_back( { tq.x, tq.z } );
        for ( Vector2 s : ss )
        {
            const int n = closeup ? 1 : pick( 2, 3, 5 );
            for ( int k = 0; k < n; ++k )
                if ( f.nearLand( { s.x + std::sin( k * 2.4f ) * 2.5f * k, s.y + std::cos( k * 2.4f ) * 2.5f * k }, q, 8.0f ) )
                    add( CritterKindE::SHEEP, q, k == n - 1 && n > 2 ? 1 : 0, 6.0f );   // the last a lamb
            if ( closeup ) break;
        }
    }
    if ( wants( CritterKindE::MARMOT ) && ( alpine || closeup ) )
    {
        for ( Vector2 s : spots( "marmot" ) )
            if ( f.nearLand( s, q, 8.0f ) ) add( CritterKindE::MARMOT, q, 0, 1.5f );
        if ( closeup && v.empty() && f.land( q, 4.0f, 10.0f, 0.2f, 0.6f ) ) add( CritterKindE::MARMOT, q, 0, 1.5f );
    }
    if ( wants( CritterKindE::BEE ) && heath && !closeup )
    {
        // The heath's bees: round the skeps by the bench (Decor.cpp) and over the heather beside the tee.
        Vector3 hive;
        int     n = 0;
        if ( beehivePlace( t, hive ) )
            for ( int k = 0; k < pick( 1, 2, 2 ); ++k ) add( CritterKindE::BEE, { hive.x, hive.y + 0.9f, hive.z }, k, 1.6f ), ++n;
        for ( int k = 0; k < pick( 1, 2, 3 ); ++k )
            if ( ( k == 0 && f.teeSide( q, 3.0f, 9.0f ) ) || f.land( q, 3.0f, 14.0f, 0.15f, 0.8f ) ) add( CritterKindE::BEE, { q.x, q.y + 0.6f, q.z }, n + k, 2.5f );
    }
    if ( wants( CritterKindE::BEE ) && ( orchard || closeup ) )
    {
        // round a blossom tree beside the hole (and the hive, which the decor puts by the first spot)
        const std::vector<TreeS> &trees = t.trees();
        int n = 0;
        Vector3 hive;
        if ( beehivePlace( t, hive ) )
            for ( int k = 0; k < ( closeup ? 1 : pick( 1, 2, 3 ) ); ++k ) add( CritterKindE::BEE, { hive.x, hive.y + 0.9f, hive.z }, k, 1.6f ), ++n;
        for ( int i = 0; i < static_cast<int>( trees.size() ) && n < ( closeup ? 1 : pick( 2, 4, 6 ) ); ++i )
        {
            const TreeS &tr = trees[static_cast<size_t>( ( i * 7 + 3 ) % trees.size() )];
            if ( tr.m_conifer || t.fairwayEdgeAt( tr.m_pos.x, tr.m_pos.z ) < 4.0f || t.alongAt( tr.m_pos.x, tr.m_pos.z ) > 60.0f + n * 40.0f ) continue;
            const float x = tr.m_pos.x + tr.m_crown * 0.8f, z = tr.m_pos.z;
            if ( t.waterLevelAt( x, z ) != Terrain::NoWater ) continue;
            add( CritterKindE::BEE, { x, t.heightAt( x, z ) + 1.6f, z }, n, 2.5f ), ++n;
        }
        if ( closeup && n == 0 && f.land( q, 3.0f, 8.0f, 0.2f, 0.6f ) ) add( CritterKindE::BEE, { q.x, q.y + 0.8f, q.z }, 0, 1.5f );
    }
    if ( wants( CritterKindE::CAT ) && ( orchard || vineyard || closeup ) )
    {
        bool placed = false;
        for ( const DecorSpotS &d : t.hole().m_decor )
            if ( d.m_kind == "bench" && !placed )
            {
                const int i = add( CritterKindE::CAT, { d.m_pos.x, t.heightAt( d.m_pos.x, d.m_pos.y ) + 0.48f, d.m_pos.y }, 1, 0.0f );
                v[static_cast<size_t>( i )].m_yaw = d.m_angle * DegToRad;   // sits facing the bench's way (the backrest behind)
                placed = true;
            }
        if ( !placed && ( f.teeSide( q ) || f.land( q, 3.0f, 10.0f, 0.1f, 0.5f ) ) ) add( CritterKindE::CAT, q, 0, 3.0f );
    }
    if ( wants( CritterKindE::OWL ) && ( evening || closeup ) && !links )
    {
        const std::vector<TreeS> &trees = t.trees();
        for ( int i = 0; i < static_cast<int>( trees.size() ); ++i )
        {
            const TreeS &tr = trees[static_cast<size_t>( i )];
            const float  e = t.fairwayEdgeAt( tr.m_pos.x, tr.m_pos.z ), al = t.alongAt( tr.m_pos.x, tr.m_pos.z );
            if ( tr.m_conifer || e < 4.0f || e > 18.0f || al < 15.0f || al > 120.0f ) continue;
            // on the crown's edge facing the fairway, low enough to be seen
            const Vector2 c = t.centreAt( al );
            Vector2       d = { c.x - tr.m_pos.x, c.y - tr.m_pos.z };
            const float   dl = std::max( std::hypot( d.x, d.y ), 0.01f );
            d = { d.x / dl, d.y / dl };
            const float r = tr.m_trunk + 1.0f, y = tr.m_pos.y + std::clamp( tr.m_height * 0.25f, 2.0f, 3.2f );   // on a branch, under the crown
            const int   k = add( CritterKindE::OWL, { tr.m_pos.x + d.x * r, y, tr.m_pos.z + d.y * r }, 0, 0.0f );
            v[static_cast<size_t>( k )].m_yaw = yawOf( d.x, d.y );
            v[static_cast<size_t>( k )].m_tree = i;
            break;
        }
        if ( closeup && v.empty() )
            for ( int i = 0; i < static_cast<int>( trees.size() ) && v.empty(); ++i )
            {
                const TreeS &tr = trees[static_cast<size_t>( i )];
                if ( tr.m_conifer || t.fairwayEdgeAt( tr.m_pos.x, tr.m_pos.z ) < 3.0f ) continue;
                const int k = add( CritterKindE::OWL, { tr.m_pos.x + tr.m_trunk + 1.0f, tr.m_pos.y + std::clamp( tr.m_height * 0.25f, 2.0f, 3.2f ), tr.m_pos.z }, 0, 0.0f );
                v[static_cast<size_t>( k )].m_yaw = Pi * 0.5f;
                v[static_cast<size_t>( k )].m_tree = i;
            }
    }
    if ( wants( CritterKindE::BUTTERFLY ) && !links )
        for ( int k = 0; k < std::max( closeup ? 1 : 0, pick( 0, 3, 5 ) ); ++k )
            if ( ( k == 0 && f.teeSide( q, 2.0f, 6.0f ) ) || f.land( q, 2.0f, 14.0f, 0.1f, 0.9f ) )
            {
                q.y += 0.8f;
                add( CritterKindE::BUTTERFLY, q, k, 5.0f );
            }
    if ( wants( CritterKindE::FIREFLY ) && ( evening || closeup ) )
        for ( int k = 0; k < pick( 5, 9, 14 ); ++k )
            if ( f.land( q, 3.0f, 20.0f, 0.05f, 0.9f ) )
            {
                q.y += 0.7f;
                add( CritterKindE::FIREFLY, q, k, 3.0f );
            }
    // The badger at the forest's edge: every third hole by day, at dusk on all of them (planned last, so the other
    // animals keep their places).
    if ( wants( CritterKindE::BADGER ) && ( parkland || autumn || heath || closeup ) && ( g > 0 || closeup ) &&
         ( closeup || evening || t.hole().m_seed % 3u == 0u ) && f.land( q, 5.0f, 18.0f, 0.2f, 0.85f ) )
        add( CritterKindE::BADGER, q, 0, 5.0f );
    if ( closeup )
    {
        // Close-up: the first of the kind (a duck's whole family).
        std::vector<CritterPlanS> keep;
        std::vector<int>          map( v.size(), -1 );
        for ( size_t i = 0; i < v.size(); ++i )
            if ( v[i].m_kind == CritterKindE::SPARROW && v[i].m_variant == 1 && only == "sparrow" ) continue;
            else
            {
                map[i] = static_cast<int>( keep.size() );
                keep.push_back( v[i] );
            }
        for ( CritterPlanS &c : keep )
            if ( c.m_parent >= 0 ) c.m_parent = map[static_cast<size_t>( c.m_parent )];
        if ( keep.size() > 1 && keep.front().m_kind != CritterKindE::DUCK ) keep.resize( 1 );
        // EVERGREEN_CRITTER_VARIANT picks a variant for the look (lamb, kit ...)
        if ( !keep.empty() && std::getenv( "EVERGREEN_CRITTER_VARIANT" ) && keep.front().m_kind != CritterKindE::DUCK )
            keep.front().m_variant = std::atoi( std::getenv( "EVERGREEN_CRITTER_VARIANT" ) );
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
    c.m_prevYaw = p.m_yaw;
    c.m_prevY = p.m_pos.y;
    c.m_scale = kindOps( p.m_kind ).m_scale;
    c.m_radius = p.m_radius;
    c.m_tree = p.m_tree;
    c.m_other = p.m_parent;
    c.m_rng.reseed( static_cast<uint64_t>( std::fabs( p.m_pos.x * 131.0f + p.m_pos.z * 17.0f ) * 1000.0f ) + static_cast<uint64_t>( p.m_kind ) * 977u + 5u );
    c.m_blink = c.m_rng.range( 0.5f, 4.0f );
    c.m_aux[3] = c.m_rng.range( 0.0f, 6.0f );
    c.m_breath = c.m_rng.range( 0.0f, 6.0f );
    return c;
}

const std::string &critterCloseupKind( float *angleDeg )
{
    if ( angleDeg ) *angleDeg = g_closeupAngle;
    return g_closeupKind;
}

void critterSetCloseup( const std::string &kind, float angleDeg )
{
    g_closeupKind = kind;
    g_closeupAngle = angleDeg;
}

// ---- The layer -------------------------------------------------------------------------------------------------

namespace
{

/** @brief The models sculpted ahead on a worker thread (critterPrebuildStart()), their meshes not yet uploaded. */
struct PrebuildS
{
    ModelS            m_models[static_cast<int>( CritterKindE::COUNT )];
    ModelS            m_variants[4];   ///< as CritterLayer::m_variants
    ModelS            m_mates[static_cast<int>( CompanionE::COUNT )];   ///< the caddie companions (as CritterLayer::m_mates)
    ModelS            m_fx;            ///< the companion's heart and drop
    std::future<void> m_done;
};

PrebuildS g_prebuild;

/** @brief Uploads a model's meshes that a worker made. */
void uploadModel( ModelS &m )
{
    for ( Mesh &mesh : m.m_meshes ) uploadPending( mesh );
    for ( Mesh &mesh : m.m_lod ) uploadPending( mesh );
}

/**
 * @brief Hands the prebuilt models over (once; waits for the worker): each into an empty slot, uploaded.
 * @param[in,out] models    the layer's models by kind
 * @param[in,out] variants  the layer's variants
 */
void takePrebuilt( ModelS *models, ModelS *variants, ModelS *mates, ModelS &fx )
{
    if ( !g_prebuild.m_done.valid() ) return;
    g_prebuild.m_done.get();
    auto take = [&]( ModelS &from, ModelS &to )
    {
        if ( !to.m_nodes.empty() || from.m_nodes.empty() ) return;
        to = std::move( from );
        from = ModelS{};
        uploadModel( to );
    };
    for ( int k = 0; k < static_cast<int>( CritterKindE::COUNT ); ++k ) take( g_prebuild.m_models[k], models[k] );
    for ( int v = 0; v < 4; ++v ) take( g_prebuild.m_variants[v], variants[v] );
    for ( int i = 0; i < companionCount(); ++i ) take( g_prebuild.m_mates[i], mates[i] );
    take( g_prebuild.m_fx, fx );
}

}   // namespace

namespace
{

/** @brief The photo mode's wish (critterPhotoLook()). */
struct PhotoLookS
{
    bool    m_on = false, m_posing = false;
    Vector3 m_camera{}, m_golfer{};
    float   m_dt = 0.0f, m_golferYaw = 0.0f;
} g_photoLook;

}   // namespace

void critterPhotoLook( bool on, Vector3 camera, float dt, bool posing, Vector3 golfer, float golferYaw )
{
    g_photoLook = { on, posing, camera, golfer, dt, golferYaw };
}

void critterPrebuildStart()
{
    if ( g_prebuild.m_done.valid() ) return;
    // Two workers, every other kind each (the variants with the second).
    auto part = []( int first )
    {
        MeshBuilder::deferUploads( true );
        for ( int k = first; k < static_cast<int>( CritterKindE::COUNT ); k += 2 )
            if ( kindOps( static_cast<CritterKindE>( k ) ).m_build ) kindOps( static_cast<CritterKindE>( k ) ).m_build( g_prebuild.m_models[k] );
        if ( first == 1 )
        {
            buildDuckVariant( g_prebuild.m_variants[0], 1 );
            buildDuckVariant( g_prebuild.m_variants[1], 2 );
            buildCritterVariant( g_prebuild.m_variants[2], CritterKindE::SHEEP, 1 );
            buildCritterVariant( g_prebuild.m_variants[3], CritterKindE::DEER, 1 );
        }
        else
        {
            // the caddie companions and their hearts (only MeshBuilder: the upload waits for the main thread)
            for ( int i = 0; i < companionCount(); ++i ) buildCompanion( g_prebuild.m_mates[i], i );
            buildCaddieFx( g_prebuild.m_fx );
        }
        MeshBuilder::deferUploads( false );
    };
    g_prebuild.m_done = std::async( std::launch::async,
                                    [part]()
                                    {
                                        std::future<void> other = std::async( std::launch::async, part, 1 );
                                        part( 0 );
                                        other.get();
                                    } );
}

namespace
{

constexpr float CompanionHopOut = 0.5f;    ///< seconds the old companion takes to hop out when the next player has another
constexpr float CompanionPopIn = 0.35f;    ///< seconds the new one takes to pop in (it runs in from beside the golfer)

/** @brief The layer of all the critters. */
class CritterLayer : public DecorLayer
{
public:
    ~CritterLayer() override
    {
        unloadHole();
        for ( ModelS &m : m_models ) m.release();
        for ( ModelS &m : m_variants ) m.release();
        for ( ModelS &m : m_mates ) m.release();
        m_winterHog.release();
        for ( ModelS &m : m_caps ) m.release();
        for ( Mesh *set : { m_rod, m_ribbon, m_paper, m_paperLit } )
            for ( int i = 0; i < static_cast<int>( CompanionE::COUNT ); ++i )
            {
                if ( set[i].vertexCount > 0 ) UnloadMesh( set[i] );
                set[i] = Mesh{};
            }
        m_fx.release();
        if ( m_disc.vertexCount > 0 ) UnloadMesh( m_disc );
    }

    void loadHole( const Terrain &t ) override
    {
        unloadHole();
        if ( !m_built )
        {
            m_disc = makeShadowDisc();   // the kinds' models are sculpted when a hole first needs them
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
        companionSetPlace( false, {}, 0.0f );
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
        m_w.m_theme = ctx.m_theme;
        if ( const char *th = std::getenv( "EVERGREEN_CRITTER_THEME" ) ) m_w.m_theme = static_cast<ThemeE>( std::clamp( std::atoi( th ), 0, 7 ) );
        m_w.m_evening = ctx.m_evening;
        if ( const char *mood = std::getenv( "EVERGREEN_MOOD" ) ) m_w.m_evening = std::atoi( mood ) == 3;
        if ( !m_spawned ) spawn( ctx );
        const bool closeup = !g_closeupKind.empty();
        if ( closeup && !m_demo.m_on ) scriptCloseup( dt );
        else if ( ctx.m_ball )
        {
            m_w.m_ball = ctx.m_ball->m_pos;
            m_w.m_ballVel = ctx.m_ball->m_vel;
            m_w.m_ballFlying = ctx.m_ball->m_phase == BallPhaseE::FLIGHT;
        }
        m_w.m_cheer = std::max( 0.0f, m_w.m_cheer - dt );
        m_w.m_sad = std::max( 0.0f, m_w.m_sad - dt );
        m_w.m_since += dt;
        updateMate( ctx );
        if ( g_photoLook.m_on ) photoCritters().clear();
        for ( CritterS &c : m_c )
        {
            if ( g_photoLook.m_on && c.m_visible )
            {
                // The photo mode: heads to the camera; the dachshund sits by the posing golfer (critterPhotoLook()).
                if ( ( c.m_companion >= 0 || c.m_kind == CritterKindE::DACHSHUND ) && g_photoLook.m_posing )
                {
                    const Vector3 side = { std::cos( g_photoLook.m_golferYaw ), 0.0f, -std::sin( g_photoLook.m_golferYaw ) };
                    c.m_pos = g_photoLook.m_golfer + side * ( c.m_caddie.m_second ? -1.65f : 0.75f );   // the partner stands between
                    c.m_pos.y = m_w.ground( c.m_pos.x, c.m_pos.z );
                    c.m_yaw = yawOf( g_photoLook.m_camera.x - c.m_pos.x, g_photoLook.m_camera.z - c.m_pos.z );
                    c.m_sit = 1.0f;
                    c.m_gait = 0.0f;
                }
                if ( dist2( c.m_pos, g_photoLook.m_camera ) < 22.0f )
                    watchPoint( c, headAt( c, 0.25f ), g_photoLook.m_camera, std::max( g_photoLook.m_dt, 1.0f / 60.0f ), 1.3f, 0.0f );
            }
            if ( c.m_companion >= 0 ) updateCaddie( c, dt, ctx );
            else kindOps( c.m_kind ).m_update( c, std::min( dt, 0.05f ), m_w );
            c.m_age += dt;
            c.m_t += dt;
            if ( !c.m_seen && c.m_visible && ctx.m_settings ) noticeCritter( c, ctx );
            if ( g_photoLook.m_on && c.m_visible )
            {
                // The photo tasks (PhotoTasks.h).
                if ( c.m_companion >= 0 ) photoCritters().push_back( { PhotoThingE::COMPANION, c.m_pos, 0.55f } );
                else if ( c.m_kind == CritterKindE::BADGER ) photoCritters().push_back( { PhotoThingE::BADGER, c.m_pos, 0.6f } );
                else if ( c.m_kind == CritterKindE::SQUIRREL ) photoCritters().push_back( { PhotoThingE::SQUIRREL, c.m_pos, 0.45f } );
                else if ( c.m_kind == CritterKindE::DUCK ) photoCritters().push_back( { PhotoThingE::DUCK, c.m_pos, 0.45f } );
            }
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
        for ( CritterS &c : m_c )
            if ( c.m_caddie.m_second && e.m_kind != DecorEventE::HOLED && e.m_kind != DecorEventE::SPLASH ) continue;   // it stays with its golfer
            else if ( c.m_companion >= 0 ) companionEvent( c, e, m_w, m_frame );
            else kindOps( c.m_kind ).m_event( c, e, m_w );
    }

    void draw( Renderer &r ) const override
    {
        const bool shadow = r.inShadowPass();
        for ( const CritterS &c : m_c )
        {
            if ( !c.m_visible || !c.m_model ) continue;
            const float d = Vector3Distance( c.m_pos, m_w.m_camera );
            if ( d > ( shadow ? 45.0f : 140.0f ) ) continue;
            const bool glow = c.m_kind == CritterKindE::FIREFLY;
            if ( glow && shadow ) continue;
            Matrix world[MaxNodes];
            bool   on[MaxNodes];
            const float  size = c.m_scale * c.m_pop;   // the companion's change: it pops in and hops out
            if ( size < 0.002f ) continue;
            const Matrix root = MatrixMultiply( MatrixMultiply( MatrixMultiply( MatrixScale( size, size, size ), MatrixRotateX( c.m_pitch ) ),
                                                                MatrixRotateY( c.m_yaw ) ),
                                                MatrixTranslate( c.m_pos.x, c.m_pos.y + c.m_hop, c.m_pos.z ) );
            const int    n = static_cast<int>( std::min<size_t>( c.m_model->m_nodes.size(), MaxNodes ) );
            const bool   far = d > 22.0f;
            const float  outline = c.m_model->m_outline * size;
            for ( int i = 0; i < n; ++i )
            {
                const NodeS &nd = c.m_pose[i];
                Matrix       l = MatrixMultiply( MatrixScale( nd.m_scale.x, nd.m_scale.y, nd.m_scale.z ), MatrixRotateX( nd.m_rot.x ) );
                l = MatrixMultiply( MatrixMultiply( l, MatrixRotateY( nd.m_rot.y ) ), MatrixRotateZ( nd.m_rot.z ) );
                l = MatrixMultiply( l, MatrixTranslate( nd.m_pos.x, nd.m_pos.y, nd.m_pos.z ) );
                const int par = nd.m_parent;
                world[i] = par >= 0 ? MatrixMultiply( l, world[par] ) : MatrixMultiply( l, root );
                on[i] = nd.m_on && ( par < 0 || on[par] );
                if ( !on[i] || nd.m_mesh < 0 ) continue;
                const size_t mi = static_cast<size_t>( nd.m_mesh );
                if ( glow )
                {
                    Color tint = WHITE;
                    tint.a = static_cast<unsigned char>( clampf( c.m_aux[0], 0.0f, 1.0f ) * 255.0f );
                    if ( tint.a > 4 ) r.draw( c.m_model->m_meshes[mi], LitModeE::UNLIT, world[i], tint );
                    continue;
                }
                if ( shadow && nd.m_part == 1 ) continue;
                const Mesh &mesh = far && mi < c.m_model->m_lod.size() && c.m_model->m_lod[mi].vertexCount > 0 ? c.m_model->m_lod[mi] : c.m_model->m_meshes[mi];
                m_toon.add( mesh, world[i], nd.m_part, nd.m_part == 1 ? 0.0f : outline );
            }
            if ( glow ) continue;
            if ( c.m_companion >= 0 && c.m_companion < companionCount() && xmasActive() && !m_caps[c.m_companion].m_meshes.empty() )
            {
                const int head = m_capNode[c.m_companion];   // Christmas time: the pointed cap on its head
                if ( head < n && on[head] ) m_toon.add( m_caps[c.m_companion].m_meshes[0], world[head], 0, outline );
            }
            if ( c.m_companion >= 0 && c.m_carry > 0 && !shadow ) companionDrawCarried( m_toon, m_fx, c, world[companionHeadNode( c.m_companion )], size );   // a flower in its mouth
            if ( c.m_companion >= 0 && c.m_companion < companionCount() && feastActive( FeastE::LANTERN ) && m_rod[c.m_companion].vertexCount > 0 )
            {
                // The lantern festival: the rod leans with the body, its little lantern hangs straight down and swings.
                const int     k = c.m_companion;
                const float   dusk = clampf( weatherNow().m_dusk, 0.0f, 1.0f ), small = CompanionLantern * size;
                const bool    lit = dusk > 0.1f && !shadow;
                Matrix        rod = world[0];
                Vector3       under = c.m_pos;
                if ( const float down = smooth01( c.m_caddie.m_rodDown ); down > 0.0f )
                {
                    // a trick: over to the ground beside it in a little arc, and back
                    constexpr float Tall = 1.4f;   // a little longer there, so that the lantern hangs clear of the grass
                    const Vector3 a = c.m_caddie.m_rodAt + Vector3{ 0.0f, -m_rodFoot[k].y * size * Tall - 0.015f + 0.35f * down * ( 1.0f - down ), 0.0f };
                    const Matrix  stuck = MatrixMultiply( MatrixMultiply( MatrixScale( size, size * Tall, size ), MatrixRotateY( c.m_caddie.m_rodYaw ) ), MatrixTranslate( a.x, a.y, a.z ) );
                    const float *from = &world[0].m0, *to = &stuck.m0;   // (sixteen floats in a row)
                    for ( int i = 0; i < 16; ++i ) ( &rod.m0 )[i] = lerpf( from[i], to[i], down );
                    under = Vector3Lerp( c.m_pos, c.m_caddie.m_rodAt, down );
                }
                const Vector3 hook = Vector3Transform( m_rodTip[k], rod );
                const Matrix  hang = MatrixMultiply( MatrixMultiply( MatrixMultiply( MatrixScale( small, small, small ), MatrixRotateX( m_swing.x ) ), MatrixMultiply( MatrixRotateZ( m_swing.y ), MatrixRotateY( c.m_yaw ) ) ),
                                                     MatrixTranslate( hook.x, hook.y, hook.z ) );
                r.draw( m_ribbon[k], LitModeE::PLAIN, world[0] );
                r.draw( m_rod[k], LitModeE::PLAIN, rod );
                r.draw( lit ? m_paperLit[k] : m_paper[k], lit ? LitModeE::UNLIT : LitModeE::PLAIN, hang );
                if ( lit && !r.inReflection() )
                {
                    const Vector3 at[2] = { Vector3Transform( { 0.0f, -LanternDrop, 0.0f }, hang ), under + Vector3{ 0.0f, 0.12f, 0.0f } };
                    Color         tint[2] = { feastLanternGlow( k % PaperLanterns ), feastLanternGlow( k % PaperLanterns ) };
                    tint[0].a = static_cast<unsigned char>( 95.0f * dusk ), tint[1].a = static_cast<unsigned char>( 26.0f * dusk );
                    const float rad[2] = { 1.05f * small, 0.55f };
                    m_lights.push_back( { at[0], tint[0], rad[0] } ), m_lights.push_back( { at[1], tint[1], rad[1] } );
                }
            }
            // the contact shadow: a soft dark disc under the feet, smaller and fainter in the air
            if ( !shadow && c.m_model->m_shadow > 0.0f && m_disc.vertexCount > 0 && d < 80.0f )
            {
                const float gy = m_terrain->heightAt( c.m_pos.x, c.m_pos.z );
                const float wl = m_terrain->waterLevelAt( c.m_pos.x, c.m_pos.z );
                const float base = wl != Terrain::NoWater ? std::max( wl, gy ) : gy;
                const float up = std::max( 0.0f, c.m_pos.y - base );
                const float fade = clampf( 1.0f - up / ( 1.2f * c.m_scale ), 0.0f, 1.0f );
                if ( fade > 0.05f && !critterAquatic( c.m_kind ) )
                {
                    const float rad = c.m_model->m_shadow * size * ( 0.75f + 0.25f * fade );
                    const Color tint = { 255, 255, 255, static_cast<unsigned char>( 120.0f * fade ) };
                    const float back = c.m_companion >= 0 ? c.m_pose[0].m_pos.z * size : 0.0f;   // on its hind legs the body's middle is over them
                    m_shadows.push_back( { MatrixMultiply( MatrixMultiply( MatrixScale( rad, 1.0f, rad * 1.25f ), MatrixRotateY( c.m_yaw ) ),
                                                           MatrixTranslate( c.m_pos.x + std::sin( c.m_yaw ) * back, base + 0.02f, c.m_pos.z + std::cos( c.m_yaw ) * back ) ), tint } );
                }
            }
        }
        if ( m_static.vertexCount > 0 ) m_toon.add( m_static, MatrixIdentity(), 2, 0.012f );
        if ( !shadow ) drawCaddieFx();
        m_toon.flush( r );
        for ( const ShadowS &s : m_shadows ) r.draw( m_disc, LitModeE::DECAL, s.m_at, s.m_tint );
        m_shadows.clear();
        for ( const LightS &l : m_lights ) r.drawSoftDots( &l.m_at, &l.m_tint, &l.m_radius, 1 );   // two at most: the companion's lantern
        m_lights.clear();
    }

    bool cameraShot( Vector3 &pos, Vector3 &target ) const override
    {
        if ( g_closeupKind.empty() || m_stage < 0 || m_stage >= static_cast<int>( m_c.size() ) ) return false;
        const CritterS &c = m_c[static_cast<size_t>( m_stage )];
        const KindOpsS &o = kindOps( c.m_kind );
        // perched animals face their own way: the angle is then taken round them (180: from the front)
        const float a = critterPerched( { c.m_kind, c.m_home, 0.0f, c.m_variant } ) ? c.m_yaw + ( g_closeupAngle - 180.0f ) * DegToRad : g_closeupAngle * DegToRad;
        target = { c.m_pos.x, c.m_pos.y + o.m_camLift * c.m_scale / o.m_scale + ( c.m_kind == CritterKindE::SQUIRREL ? c.m_lift * 0.5f : 0.0f ), c.m_pos.z };
        if ( critterFlier( c.m_kind ) || ( c.m_kind == CritterKindE::GULL && c.m_variant == 0 ) ) target = c.m_pos;
        static const float scale = std::getenv( "EVERGREEN_CRITTER_DIST" ) ? static_cast<float>( std::atof( std::getenv( "EVERGREEN_CRITTER_DIST" ) ) ) : 1.0f;   // debug: closer
        pos = { target.x + std::sin( a ) * o.m_camDist * scale, target.y + 0.25f * scale * o.m_camDist / 1.6f, target.z + std::cos( a ) * o.m_camDist * scale };
        return true;
    }

private:
    struct ShadowS
    {
        Matrix m_at;
        Color  m_tint;
    };
    ModelS         m_models[static_cast<int>( CritterKindE::COUNT )];
    ModelS         m_variants[4];   ///< the drake, the duckling, the lamb, the fawn
    ModelS         m_mates[static_cast<int>( CompanionE::COUNT )];   ///< the companions (built when first chosen)
    ModelS         m_winterHog;     ///< the hedgehog companion in winter (a knitted cap and a scarf; built when first needed)
    bool           m_hogXmas = false;   ///< ... made for Christmas time (without the knitted cap)
    ModelS         m_caps[static_cast<int>( CompanionE::COUNT )];      ///< Christmas time's pointed caps (built when first needed)
    int            m_capNode[static_cast<int>( CompanionE::COUNT )]{}; ///< the head node each sits on
    /** @brief A soft light of this frame. */
    struct LightS
    {
        Vector3 m_at;       ///< where
        Color   m_tint;     ///< colour and strength
        float   m_radius;   ///< how wide
    };
    static constexpr float CompanionLantern = 0.245f;                  ///< the lantern's size in the companion's own units
    Mesh           m_rod[static_cast<int>( CompanionE::COUNT )]{};     ///< the lantern festival's rods (built when first needed)
    Mesh           m_ribbon[static_cast<int>( CompanionE::COUNT )]{};  ///< ... the ribbons they are tied with
    Mesh           m_paper[static_cast<int>( CompanionE::COUNT )]{};   ///< ... their lanterns by day
    Mesh           m_paperLit[static_cast<int>( CompanionE::COUNT )]{};   ///< ... and aglow
    Vector3        m_rodTip[static_cast<int>( CompanionE::COUNT )]{};  ///< where they hang
    Vector3        m_rodFoot[static_cast<int>( CompanionE::COUNT )]{}; ///< the rods' lower ends
    Vector2        m_swing{}, m_swingV{};   ///< the lantern's swing (rad, rad/s)
    Vector3        m_swingAt{};             ///< the companion's place a frame ago
    float          m_swingSpeed = 0.0f;     ///< its speed then
    mutable std::vector<LightS> m_lights;   ///< the lights of this frame
    ModelS         m_fx;            ///< the companion's heart and drop
    CompanionFrameS m_frame;        ///< what the game told the companion last
    CompanionFrameS m_demo;         ///< --critter-closeup caddie:<id>: the close-up's frame
    Mesh           m_disc = {};
    Mesh           m_static = {};   ///< the hole's mole hills, lily pads, gull posts, marmot mounds
    bool           m_built = false;
    const Terrain *m_terrain = nullptr;
    WorldS         m_w;
    std::vector<CritterS> m_c;
    mutable ToonList      m_toon;
    mutable std::vector<ShadowS> m_shadows;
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
        // --critter-closeup caddie:<id>: the caddie's place, then the companion shows its act
        const bool caddieDemo = g_closeupKind.compare( 0, 7, "caddie:" ) == 0;
        m_demo = CompanionFrameS{};
        std::vector<CritterPlanS> plans = planCritters( *m_terrain, ctx.m_graphics, m_w.m_evening, caddieDemo ? std::string( "dachshund" ) : g_closeupKind, m_w.m_theme );
        if ( activeSeason() == SeasonE::WINTER && g_closeupKind.empty() )
        {
            // Winter (Season.h): no insects, frogs or fish; the hedgehog, the marmot and the mole sleep. Robins and
            // sparrows, squirrels, ducks on the open water, deer, foxes and the owl stay.
            auto sleeps = []( CritterKindE k )
            {
                return k == CritterKindE::BUTTERFLY || k == CritterKindE::BEE || k == CritterKindE::DRAGONFLY || k == CritterKindE::FIREFLY ||
                       k == CritterKindE::FROG || k == CritterKindE::FISH || k == CritterKindE::HEDGEHOG || k == CritterKindE::MARMOT ||
                       k == CritterKindE::MOLE;
            };
            std::vector<int>          moved( plans.size(), -1 );   // old index -> new (the ducklings' m_parent)
            std::vector<CritterPlanS> kept;
            for ( size_t i = 0; i < plans.size(); ++i )
                if ( !sleeps( plans[i].m_kind ) ) moved[i] = static_cast<int>( kept.size() ), kept.push_back( plans[i] );
            for ( CritterPlanS &p : kept )
                if ( p.m_parent >= 0 ) p.m_parent = p.m_parent < static_cast<int>( moved.size() ) ? moved[p.m_parent] : -1;
            plans = kept;
        }
        takePrebuilt( m_models, m_variants, m_mates, m_fx );   // the worker's models (critterPrebuildStart()), once
        MeshBuilder statics;
        for ( const CritterPlanS &p : plans )
        {
            addStatic( statics, p );
            CritterS c = makeCritter( p, m_w );
            ModelS  &base = m_models[static_cast<int>( p.m_kind )];
            if ( base.m_nodes.empty() ) kindOps( p.m_kind ).m_build( base );
            if ( p.m_kind == CritterKindE::DUCK && p.m_variant > 0 && m_variants[p.m_variant - 1].m_nodes.empty() ) buildDuckVariant( m_variants[p.m_variant - 1], p.m_variant );
            if ( p.m_kind == CritterKindE::SHEEP && p.m_variant == 1 && m_variants[2].m_nodes.empty() ) buildCritterVariant( m_variants[2], CritterKindE::SHEEP, 1 );
            if ( p.m_kind == CritterKindE::DEER && p.m_variant == 1 && m_variants[3].m_nodes.empty() ) buildCritterVariant( m_variants[3], CritterKindE::DEER, 1 );
            c.m_model = &base;
            if ( p.m_kind == CritterKindE::DUCK && p.m_variant > 0 ) c.m_model = &m_variants[p.m_variant - 1];
            if ( p.m_kind == CritterKindE::DUCK && p.m_variant == 2 ) c.m_scale *= 0.5f;
            if ( p.m_kind == CritterKindE::SHEEP && p.m_variant == 1 ) c.m_model = &m_variants[2], c.m_scale *= 0.62f;
            if ( p.m_kind == CritterKindE::DEER && p.m_variant == 1 ) c.m_model = &m_variants[3], c.m_scale *= 0.7f;
            if ( !g_closeupKind.empty() && m_stage < 0 )
            {
                m_stage = static_cast<int>( m_c.size() );
                c.m_stage = true;
                c.m_radius = std::min( c.m_radius, 1.4f );
                if ( !critterPerched( p ) ) c.m_yaw = g_closeupAngle * DegToRad + 0.55f;
            }
            if ( p.m_kind == CritterKindE::DACHSHUND && ( caddieDemo || ctx.m_companion.m_on ) )
            {
                // the caddie: the player's companion
                int k = ctx.m_companion.m_companion;
                if ( caddieDemo )
                    for ( int i = 0; i < companionCount(); ++i )
                        if ( g_closeupKind.substr( 7 ) == companionInfo( i ).m_id ) k = i;
                const float yaw = c.m_yaw;
                becomeCompanion( c, k, ctx.m_companion );
                c.m_pos = p.m_pos;
                c.m_yaw = yaw;
                c.m_prevYaw = yaw;
                c.m_caddie.m_spot = { p.m_pos.x, 0.0f, p.m_pos.z };
                if ( caddieDemo )
                {
                    // on the tee's mown grass (start the run with --start green: the golfer is away on the green)
                    const Vector3 tee = m_terrain->tee();
                    c.m_pos = c.m_home = c.m_target = tee;
                    c.m_caddie.m_spot = { tee.x, 0.0f, tee.z };
                    const char *act = std::getenv( "EVERGREEN_CADDIE_ACT" );
                    const std::string a = act ? act : "walk";
                    // walking is seen from the side, the rest three-quarters from the front
                    c.m_yaw = g_closeupAngle * DegToRad + ( a == "walk" || a == "trot" ? 0.5f * Pi : 0.55f );
                    c.m_prevYaw = c.m_yaw;
                    m_demo = companionDemo( c, a );
                }
            }
            m_c.push_back( c );
        }
        m_static = statics.empty() ? Mesh{} : statics.build();
    }

    /** @brief What an animal brings along: a mole's hill, a frog's lily pads, a gull's post, a marmot's mound. */
    void addStatic( MeshBuilder &mb, const CritterPlanS &p ) const
    {
        const Color earth = { 150, 106, 72, 255 }, earthDark = { 112, 78, 54, 255 };
        if ( p.m_kind == CritterKindE::MOLE || p.m_kind == CritterKindE::MARMOT )
        {
            const bool mole = p.m_kind == CritterKindE::MOLE;
            Sculpt     s;
            const float ks = kindOps( p.m_kind ).m_scale, r = ( mole ? 0.15f : 0.2f ) * ks, h = ( mole ? 0.07f : 0.06f ) * ks;
            s.ellipsoid( { 0.0f, -h * 0.2f, 0.0f }, { r, h, r }, earth, 0.0f );
            for ( int k = 0; k < 6; ++k ) s.ellipsoid( { std::sin( k * 1.1f ) * r * 0.75f, -h * 0.3f, std::cos( k * 1.1f ) * r * 0.75f }, { r * 0.3f, h * 0.5f, r * 0.3f }, earth, 0.06f );
            s.carve( { 0.0f, h * 0.75f, mole ? 0.0f : r * 0.4f }, { r * 0.3f, h * 0.45f, r * 0.3f }, 0.03f );
            s.paint( { 0.0f, h * 0.6f, mole ? 0.0f : r * 0.4f }, { r * 0.4f, h * 0.5f, r * 0.4f }, earthDark, 0.4f );
            if ( !mole ) s.paint( { 0.0f, h, 0.0f }, { r * 0.7f, h * 0.3f, r * 0.7f }, { 130, 170, 90, 255 }, 0.6f );
            s.build( mb, 26, p.m_pos, mole ? 0.0f : p.m_yaw + Pi );
        }
        if ( p.m_kind == CritterKindE::FROG )
            for ( int k = 0; k < 4; ++k )
            {
                const float x = p.m_pos.x + ( k == 0 ? 0.0f : std::sin( k * 2.1f ) * 1.1f ), z = p.m_pos.z + ( k == 0 ? 0.0f : std::cos( k * 2.1f ) * 1.1f );
                if ( !m_w.swimmable( x, z, p.m_pos.y ) ) continue;
                const float r = 0.26f + 0.04f * k;
                Sculpt      s;
                s.ellipsoid( {}, { r, 0.012f, r }, { 96, 176, 80, 255 }, 0.0f );
                s.carve( { r * 0.8f, 0.0f, 0.0f }, { r * 0.45f, 0.05f, r * 0.12f }, 0.01f, { 0.0f, 0.4f * k, 0.0f } );
                s.paint( {}, { r * 0.5f, 0.05f, r * 0.5f }, { 130, 200, 100, 255 }, 0.6f );
                if ( k == 2 )
                {
                    s.ellipsoid( { r * 0.2f, 0.03f, 0.0f }, { 0.06f, 0.035f, 0.06f }, { 255, 186, 210, 255 }, 0.02f );
                    s.paint( { r * 0.2f, 0.06f, 0.0f }, { 0.03f, 0.02f, 0.03f }, { 255, 230, 120, 255 }, 0.4f );
                }
                s.build( mb, 30, { x, p.m_pos.y + 0.012f, z }, k * 1.3f );
            }
        if ( p.m_kind == CritterKindE::OWL && p.m_tree >= 0 )
        {
            // the owl's branch: out of the trunk, a little twig and a few leaves
            const TreeS  &tr = m_terrain->trees()[static_cast<size_t>( p.m_tree )];
            const Vector3 a = { tr.m_pos.x, p.m_pos.y - 0.12f, tr.m_pos.z }, b = { p.m_pos.x + std::sin( p.m_yaw ) * 0.25f, p.m_pos.y + 0.02f, p.m_pos.z + std::cos( p.m_yaw ) * 0.25f };
            Sculpt        s;
            s.cone( a, b, 0.11f, 0.045f, { 120, 86, 62, 255 }, 0.0f );
            const Vector3 tip = b + Vector3{ std::sin( p.m_yaw ) * 0.3f, 0.2f, std::cos( p.m_yaw ) * 0.3f };
            s.cone( b, tip, 0.04f, 0.02f, { 120, 86, 62, 255 }, 0.02f );
            for ( int k = 0; k < 3; ++k ) s.ellipsoid( tip + Vector3{ 0.04f * k - 0.04f, 0.03f * k, 0.04f * ( k - 1 ) }, { 0.05f, 0.025f, 0.04f }, { 110, 170, 80, 255 }, 0.015f );
            s.build( mb, 40 );
        }
        if ( p.m_kind == CritterKindE::GULL && p.m_variant == 1 )
        {
            // a weathered post (a groyne's or the fence's) with a rope
            Sculpt s;
            s.cone( { 0.0f, -0.3f, 0.0f }, { 0.0f, 1.08f, 0.0f }, 0.09f, 0.08f, { 170, 140, 110, 255 }, 0.0f );
            s.paint( { 0.0f, 1.08f, 0.0f }, { 0.1f, 0.05f, 0.1f }, { 206, 184, 150, 255 }, 0.4f );
            s.paint( { 0.0f, 0.75f, 0.0f }, { 0.12f, 0.02f, 0.12f }, { 220, 200, 150, 255 }, 0.3f );
            s.build( mb, 30, { p.m_pos.x, m_terrain->heightAt( p.m_pos.x, p.m_pos.z ), p.m_pos.z }, 0.0f );
        }
    }


    /** @brief The close-up's script: a shot flies over, lands, a birdie, a bogey (every 17 s: quiet until 4.5 s). */
    void scriptCloseup( float dt )
    {
        if ( m_stage < 0 ) return;
        const float prev = std::fmod( m_script, 17.0f );
        m_script += dt;
        const float now = std::fmod( m_script, 17.0f );
        const CritterS &s = m_c[static_cast<size_t>( m_stage )];
        const bool      wet = critterAquatic( s.m_kind );
        const Vector3   land = { s.m_home.x + 2.2f, s.m_home.y, s.m_home.z + 1.2f };
        const Vector3   start = { s.m_home.x - 12.0f, s.m_home.y + 0.3f, s.m_home.z - 6.0f };
        auto crossed = [&]( float t ) { return ( prev < t && now >= t ) || ( now < prev && t <= now ); };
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

    /** @brief Makes the caddie critter a companion (the model built when first needed). */
    void becomeCompanion( CritterS &c, int k, const CompanionFrameS &f, float comeFrom = 1.0f )
    {
        k = std::clamp( k, 0, companionCount() - 1 );
        const bool winterHog = activeSeason() == SeasonE::WINTER && k == static_cast<int>( CompanionE::HEDGEHOG );   // the hedgehog's winter dress
        if ( winterHog && m_hogXmas != xmasActive() ) m_winterHog.release(), m_winterHog = ModelS{}, m_hogXmas = xmasActive();
        if ( xmasActive() && m_caps[k].m_nodes.empty() ) m_capNode[k] = buildCompanionCap( m_caps[k], k );
        if ( feastActive( FeastE::LANTERN ) && m_rod[k].vertexCount == 0 )
        {
            m_rodTip[k] = buildCompanionRod( m_rod[k], m_ribbon[k], m_rodFoot[k], k );
            MeshBuilder day, lit;
            feastLantern( day, k % PaperLanterns, false );
            feastLantern( lit, k % PaperLanterns, true );
            m_paper[k] = day.build(), m_paperLit[k] = lit.build();
        }
        ModelS    &m = winterHog ? m_winterHog : m_mates[k];
        if ( m.m_nodes.empty() ) buildCompanion( m, k, winterHog );
        if ( m_fx.m_nodes.empty() ) buildCaddieFx( m_fx );
        c.m_model = &m;
        c.m_pop = 1.0f, c.m_hop = 0.0f;
        const bool second = c.m_caddie.m_second;
        companionStart( c, k, m_w, f, comeFrom );
        c.m_caddie.m_second = second;
        c.m_seen = k != 0;   // only the dachshund is an album find as the caddie (the others are found in the wild)
    }

    /**
     * @brief A team round: the partner's companion is there too, as a second caddie at the list's end. When the turn goes
     *        to the partner the two change roles, so that each stays with its golfer.
     */
    void updateMate( const DecorContextS &ctx )
    {
        const CompanionFrameS &f = ctx.m_companion, &g = ctx.m_partner;
        int first = -1, second = -1;
        for ( size_t i = 0; i < m_c.size(); ++i )
            if ( m_c[i].m_companion >= 0 ) ( m_c[i].m_caddie.m_second ? second : first ) = static_cast<int>( i );
        if ( first < 0 || m_demo.m_on ) return;
        if ( !g.m_on || !f.m_on )
        {
            if ( second >= 0 ) m_c.erase( m_c.begin() + second );
            return;
        }
        if ( second < 0 )
        {
            CritterS c = m_c[static_cast<size_t>( first )];
            c.m_caddie = CaddieStateS{};
            c.m_caddie.m_second = true;
            becomeCompanion( c, g.m_companion, g, 1.8f );
            c.m_caddie.m_inT = 0.0f, c.m_pop = 0.0f;
            m_c.push_back( c );
            return;
        }
        CritterS &a = m_c[static_cast<size_t>( first )], &b = m_c[static_cast<size_t>( second )];
        bool      swap = a.m_companion != b.m_companion && a.m_companion == g.m_companion && b.m_companion == f.m_companion;
        if ( a.m_companion == b.m_companion )   // two of a kind: each to the nearer golfer
            swap = dist2( a.m_pos, g.m_golfer ) + dist2( b.m_pos, f.m_golfer ) + 1.5f < dist2( a.m_pos, f.m_golfer ) + dist2( b.m_pos, g.m_golfer );
        if ( swap ) std::swap( a.m_caddie.m_second, b.m_caddie.m_second );
    }

    /** @brief The companion's lantern swings: it lags behind when the companion sets off, and dangles with its steps. */
    void swingLantern( const CritterS &c, float dt )
    {
        const float h = clampf( dt, 0.001f, 0.033f ), run = std::hypot( c.m_pos.x - m_swingAt.x, c.m_pos.z - m_swingAt.z );
        const float speed = run > 1.0f ? 0.0f : std::min( run / h, 6.0f );   // a jump is no run
        const float push = clampf( ( speed - m_swingSpeed ) / h, -14.0f, 14.0f ), step = std::min( speed, 1.5f );
        m_swingV.x += ( 1.9f * push - 46.0f * m_swing.x - 2.6f * m_swingV.x + 5.0f * step * std::sin( c.m_age * 7.0f ) + 0.5f * std::sin( c.m_age * 1.7f ) ) * h;
        m_swingV.y += ( -46.0f * m_swing.y - 2.6f * m_swingV.y + 6.0f * step * std::sin( c.m_age * 6.2f + 1.0f ) + 0.9f * std::sin( c.m_age * 1.3f ) ) * h;
        m_swing.x = clampf( m_swing.x + m_swingV.x * h, -0.8f, 0.8f ), m_swing.y = clampf( m_swing.y + m_swingV.y * h, -0.6f, 0.6f );
        m_swingAt = c.m_pos, m_swingSpeed = speed;
    }

    /** @brief The caddie's frame: the companion the player chose (another player: another companion). */
    void updateCaddie( CritterS &c, float dt, const DecorContextS &ctx )
    {
        const bool      second = c.m_caddie.m_second;
        CompanionFrameS f = m_demo.m_on ? m_demo : second ? ctx.m_partner : ctx.m_companion;
        f.m_winter = activeSeason() == SeasonE::WINTER;
        if ( !second ) m_frame = f;
        CaddieStateS &s = c.m_caddie;
        if ( !m_demo.m_on && f.m_on && s.m_swapT < 0.0f && f.m_companion != c.m_companion )
        {
            // The next player has another companion: this one hops out of the picture, the new one runs in.
            if ( c.m_visible ) s.m_swapT = 0.0f;
            else becomeCompanion( c, f.m_companion, f );
        }
        if ( s.m_swapT >= 0.0f )
        {
            s.m_swapT += dt;
            if ( !f.m_on || m_demo.m_on ) s.m_swapT = -1.0f, c.m_pop = 1.0f, c.m_hop = 0.0f;
            else if ( s.m_swapT >= CompanionHopOut )
            {
                becomeCompanion( c, f.m_companion, f, 1.8f );
                c.m_caddie.m_inT = 0.0f;
                c.m_pop = 0.0f;
            }
        }
        companionUpdate( c, std::min( dt, 0.05f ), m_w, f );
        if ( feastActive( FeastE::LANTERN ) ) swingLantern( c, dt );
        if ( c.m_caddie.m_swapT >= 0.0f )
        {
            // hopping out: a little crouch, then up and away, shrinking to nothing
            const float u = clampf( c.m_caddie.m_swapT / CompanionHopOut, 0.0f, 1.0f );
            c.m_pop = u < 0.2f ? 1.0f - 0.12f * ( u / 0.2f ) : 0.88f * ( 1.0f - smooth01( ( u - 0.2f ) / 0.8f ) );
            c.m_hop = 0.55f * std::sin( Pi * u ) * c.m_scale;
        }
        else if ( c.m_caddie.m_inT >= 0.0f )
        {
            // the new one pops in with a little overshoot while it runs up
            c.m_caddie.m_inT += dt;
            const float u = clampf( c.m_caddie.m_inT / CompanionPopIn, 0.0f, 1.0f ), q = u - 1.0f;
            c.m_pop = 1.0f + 2.2f * q * q * q + 1.2f * q * q;   // ease out with a back overshoot, 0 -> 1
            if ( u >= 1.0f ) c.m_caddie.m_inT = -1.0f, c.m_pop = 1.0f;
        }
        static float logT = 0.0f;
        if ( std::getenv( "EVERGREEN_CADDIE_LOG" ) && ( logT += dt ) > 0.5f )
        {
            logT = 0.0f;
            TraceLog( LOG_INFO, "CADDIE %d%s at %.2f %.2f job %d act %d phase %d spot %.2f %.2f ball %.2f %.2f pin %.2f %.2f golfer %.2f %.2f putt %d green %d",
                      c.m_companion, second ? " (partner)" : "", c.m_pos.x, c.m_pos.z, c.m_caddie.m_job, c.m_caddie.m_act, static_cast<int>( f.m_phase ), c.m_caddie.m_spot.x,
                      c.m_caddie.m_spot.z, f.m_ball.x, f.m_ball.z, f.m_pin.x, f.m_pin.z, f.m_golfer.x, f.m_golfer.z, f.m_putt, f.m_onGreen );
        }
        if ( !second ) companionSetPlace( c.m_visible, { c.m_pos.x, c.m_pos.y + 0.15f * c.m_scale, c.m_pos.z }, 0.25f * c.m_scale );
    }

    /** @brief The companion's hearts and drops (popping in, shrinking away, turned to the camera). */
    void drawCaddieFx() const
    {
        for ( const CritterS &c : m_c )
            if ( c.m_companion >= 0 ) companionDrawFx( m_toon, m_fx, c, m_w.m_camera, MatrixIdentity() );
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
        if ( d > 16.0f || d < 0.3f || Vector3Length( fwd ) < 0.01f ) return;
        if ( Vector3DotProduct( Vector3Normalize( to ), Vector3Normalize( fwd ) ) < 0.82f ) return;
        m_seenKind[static_cast<int>( c.m_kind )] = true;
        c.m_seen = true;
        critterDiscover( c.m_kind, ctx.m_settings );
    }
};

const DecorRegistrarS g_critters( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<CritterLayer>(); } );

}   // namespace

}   // namespace evergreen
