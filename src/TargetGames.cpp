/**
 * @file TargetGames.cpp
 * @brief The cosy target games (DrillE::TARGET): per course five balls at one of its things - the hay bale on
 *        Almwiese, the beach chair on Dünenkamm, the wine barrel on Rebenhang, the picnic blanket on Lindenhain, the
 *        jetty on Silbersee, the pumpkin on Goldbuche, the bee skep on Kirschgarten, the shepherd's hut on Heidekamp -
 *        points by how near the ball comes to rest; where the thing stands, and the thing itself with its rings and a
 *        pennant to see it from the tee (a DecorLayer).
 * @author Rene Weller
 */
#include "Training.h"

#include "Critters.h"
#include "CritterSculpt.h"
#include "Decor.h"
#include "Lang.h"
#include "MeshBuilder.h"
#include "Renderer.h"
#include "Terrain.h"

#include <cmath>

namespace evergreen
{

namespace
{

/** @brief What stands there. */
enum class ThingE : int
{
    HAYBALE,
    STRANDKORB,
    BARREL,
    PICNIC,
    JETTY,
    PUMPKIN,
    SKEP,
    HUT
};

/** @return the course's thing */
ThingE thingOf( int course )
{
    switch ( evergreen::course( std::clamp( course, 0, std::max( 0, courseCount() - 1 ) ) ).m_look.m_theme )
    {
    case ThemeE::ALPINE: return ThingE::HAYBALE;
    case ThemeE::LINKS: return ThingE::STRANDKORB;
    case ThemeE::VINEYARD: return ThingE::BARREL;
    case ThemeE::LAKES: return ThingE::JETTY;
    case ThemeE::AUTUMN: return ThingE::PUMPKIN;
    case ThemeE::ORCHARD: return ThingE::SKEP;
    case ThemeE::HEATH: return ThingE::HUT;
    default: return ThingE::PICNIC;
    }
}

/** @brief Where the thing was put and which way it faces (the layer draws it). */
struct PlaceS
{
    Vector3 m_pos{};
    float   m_yaw = 0.0f;
    ThingE  m_thing = ThingE::PICNIC;
    bool    m_valid = false;
};
PlaceS g_place;

/** @return the pond of a hole nearest to 130 m from the tee within 80..175 m (-1: none) */
int jettyPond( const HoleSpecS &h )
{
    int   best = -1;
    float bestD = 1e9f;
    for ( size_t i = 0; i < h.m_ponds.size(); ++i )
    {
        const float d = Vector2Distance( h.m_ponds[i].m_centre, h.m_tees.front().m_pos );
        if ( d >= 80.0f && d <= 175.0f && std::fabs( d - 130.0f ) < bestD ) bestD = std::fabs( d - 130.0f ), best = static_cast<int>( i );
    }
    return best;
}

const Color Wood = { 176, 124, 78, 255 }, WoodDark = { 128, 88, 58, 255 }, WoodLight = { 214, 170, 118, 255 };

/** @brief Builds the thing (standing at the origin, facing +z, about twice life size: seen from the tee). */
void buildThing( MeshBuilder &mb, ThingE k )
{
    Sculpt s;
    switch ( k )
    {
    case ThingE::HAYBALE:
        // Two round bales side by side and one on top.
        for ( int i = 0; i < 3; ++i )
        {
            const Vector3 c = i < 2 ? Vector3{ i == 0 ? -0.62f : 0.62f, 0.6f, 0.0f } : Vector3{ 0.0f, 1.62f, 0.0f };
            s.box( c, { 0.58f, 0.58f, 0.62f }, 0.27f, { 236, 196, 92, 255 }, 0.0f, { 0.0f, 0.0f, 0.0f } );
            for ( float z : { -0.6f, 0.6f } ) s.paint( c + Vector3{ 0.0f, 0.0f, z }, { 0.45f, 0.45f, 0.08f }, { 214, 176, 90, 255 }, 0.4f );
            for ( float z : { -0.25f, 0.25f } ) s.paint( c + Vector3{ 0.0f, 0.0f, z }, { 0.62f, 0.62f, 0.03f }, { 200, 160, 80, 255 }, 0.3f );
        }
        s.build( mb, 56 );
        return;
    case ThingE::STRANDKORB:
    {
        const Color wick = { 214, 184, 128, 255 }, blue = { 70, 130, 210, 255 }, white = { 250, 250, 246, 255 };
        const float f = 1.6f;
        s.box( Vector3{ 0.0f, 0.27f, 0.0f } * f, Vector3{ 0.68f, 0.27f, 0.45f } * f, 0.08f * f, wick );
        s.box( Vector3{ 0.0f, 1.0f, -0.1f } * f, Vector3{ 0.68f, 0.62f, 0.38f } * f, 0.26f * f, wick, 0.05f );
        s.carve( Vector3{ 0.0f, 0.95f, 0.22f } * f, Vector3{ 0.56f, 0.52f, 0.45f } * f, 0.04f );
        s.box( Vector3{ 0.0f, 0.57f, 0.08f } * f, Vector3{ 0.55f, 0.07f, 0.33f } * f, 0.05f, white, 0.02f );
        for ( int i = -3; i <= 3; ++i ) s.paint( Vector3{ 0.16f * i, 1.0f, 0.0f } * f, Vector3{ 0.045f, 0.6f, 0.34f } * f, i % 2 ? white : blue, 0.2f );
        s.build( mb, 64 );
        return;
    }
    case ThingE::BARREL:
    {
        // A big wine barrel standing on end, hoops round it, a tap.
        const Color oak = { 168, 112, 66, 255 }, hoop = { 70, 66, 64, 255 };
        s.ellipsoid( { 0.0f, 0.75f, 0.0f }, { 0.62f, 0.78f, 0.62f }, oak, 0.0f );
        s.carveBox( { 0.0f, 1.75f, 0.0f }, { 1.0f, 0.25f, 1.0f } );
        s.carveBox( { 0.0f, -0.25f, 0.0f }, { 1.0f, 0.25f, 1.0f } );
        for ( float y : { 0.12f, 0.4f, 1.1f, 1.38f } ) s.paint( { 0.0f, y, 0.0f }, { 0.7f, 0.04f, 0.7f }, hoop, 0.2f );
        s.cone( { 0.0f, 0.3f, 0.55f }, { 0.0f, 0.3f, 0.72f }, 0.04f, 0.03f, WoodDark, 0.01f );
        s.build( mb, 50 );
        return;
    }
    case ThingE::PICNIC:
    {
        // A big chequered blanket (flat), a basket, a teapot and apples on it.
        for ( int i = 0; i < 6; ++i )
            for ( int j = 0; j < 6; ++j )
            {
                const Color   c = ( i + j ) % 2 ? Color{ 246, 240, 230, 255 } : Color{ 226, 92, 84, 255 };
                const Vector3 o = { ( i - 3 ) * 0.45f, 0.03f, ( j - 3 ) * 0.45f };
                mb.quad( o, o + Vector3{ 0.0f, 0.0f, 0.45f }, o + Vector3{ 0.45f, 0.0f, 0.45f }, o + Vector3{ 0.45f, 0.0f, 0.0f }, c );
            }
        s.box( { 0.5f, 0.22f, 0.2f }, { 0.34f, 0.2f, 0.24f }, 0.06f, { 206, 160, 96, 255 } );
        s.carve( { 0.5f, 0.42f, 0.2f }, { 0.29f, 0.08f, 0.19f }, 0.02f );
        s.tube( { 0.2f, 0.38f, 0.2f }, { 0.5f, 0.8f, 0.2f }, { 0.8f, 0.38f, 0.2f }, 0.03f, 0.03f, 0.0f, { 176, 126, 70, 255 }, { 176, 126, 70, 255 }, 8, 0.01f );
        s.ellipsoid( { -0.6f, 0.2f, -0.3f }, { 0.18f, 0.17f, 0.18f }, { 250, 248, 240, 255 }, 0.02f );   // the teapot
        s.cone( { -0.42f, 0.22f, -0.3f }, { -0.3f, 0.3f, -0.3f }, 0.04f, 0.025f, { 250, 248, 240, 255 }, 0.02f );
        s.paint( { -0.6f, 0.2f, -0.3f }, { 0.2f, 0.04f, 0.2f }, { 120, 160, 220, 255 }, 0.3f );
        for ( int a = 0; a < 3; ++a ) s.ellipsoid( { -0.1f + 0.16f * a, 0.1f, -0.75f }, { 0.08f, 0.075f, 0.08f }, a == 1 ? Color{ 230, 190, 60, 255 } : Color{ 220, 50, 44, 255 }, 0.0f );
        s.build( mb, 60, { 0.0f, 0.03f, 0.0f } );
        return;
    }
    case ThingE::JETTY:
    {
        // Planks from the bank (the origin) out over the water along +z, posts, a little bench at its end.
        for ( int i = 0; i < 18; ++i )
        {
            const float z = 0.3f + i * 0.3f;
            mb.box( { 0.0f, 0.32f, z }, { 0.7f, 0.0f, 0.0f }, { 0.0f, 0.04f, 0.0f }, { 0.0f, 0.0f, 0.13f }, i % 3 ? Wood : WoodLight );
        }
        for ( float z : { 0.4f, 2.8f, 5.4f } )
            for ( float x : { -0.66f, 0.66f } ) mb.tube( { x, -1.2f, z }, { x, 0.5f, z }, 0.07f, 6, WoodDark );
        mb.box( { 0.0f, 0.62f, 5.4f }, { 0.6f, 0.0f, 0.0f }, { 0.0f, 0.04f, 0.0f }, { 0.0f, 0.0f, 0.16f }, WoodLight );
        for ( float x : { -0.5f, 0.5f } ) mb.tube( { x, 0.32f, 5.4f }, { x, 0.6f, 5.4f }, 0.04f, 5, WoodDark );
        return;
    }
    case ThingE::PUMPKIN:
    {
        // One giant pumpkin and two small ones.
        const float r[3] = { 0.75f, 0.32f, 0.26f };
        const Vector3 at[3] = { { 0.0f, 0.0f, 0.0f }, { 0.95f, 0.0f, 0.35f }, { -0.85f, 0.0f, 0.5f } };
        for ( int k2 = 0; k2 < 3; ++k2 )
        {
            for ( int j = 0; j < 8; ++j )
                s.ellipsoid( at[k2] + Vector3{ std::sin( j * 0.785f ) * r[k2] * 0.45f, r[k2] * 0.72f, std::cos( j * 0.785f ) * r[k2] * 0.45f },
                             { r[k2] * 0.58f, r[k2] * 0.72f, r[k2] * 0.58f }, k2 == 0 ? Color{ 246, 140, 40, 255 } : Color{ 240, 170, 60, 255 }, r[k2] * 0.2f );
            s.cone( at[k2] + Vector3{ 0.0f, r[k2] * 1.35f, 0.0f }, at[k2] + Vector3{ 0.05f, r[k2] * 1.35f + 0.16f, 0.0f }, 0.05f, 0.03f, { 110, 130, 60, 255 }, 0.01f );
        }
        s.build( mb, 60 );
        return;
    }
    case ThingE::SKEP:
    {
        // A beekeeper's bench with three straw skeps (twice life size).
        const float f = 1.8f;
        s.box( Vector3{ 0.0f, 0.3f, 0.0f } * f, Vector3{ 0.95f, 0.03f, 0.3f } * f, 0.015f, Wood );
        for ( float x : { -0.8f, 0.8f } )
            for ( float z : { -0.22f, 0.22f } ) s.box( Vector3{ x, 0.14f, z } * f, Vector3{ 0.03f, 0.15f, 0.03f } * f, 0.01f, WoodDark );
        for ( int b = -1; b <= 1; ++b )
        {
            for ( int i = 0; i < 5; ++i )
            {
                const float rr = ( 0.24f - 0.035f * i ) * f;
                s.ellipsoid( Vector3{ 0.6f * b, 0.4f + 0.085f * i, 0.0f } * f, { rr, 0.06f * f, rr }, i % 2 ? Color{ 236, 190, 96, 255 } : Color{ 220, 170, 80, 255 }, 0.03f );
            }
            s.carve( Vector3{ 0.6f * b, 0.38f, 0.22f } * f, Vector3{ 0.06f, 0.04f, 0.06f } * f, 0.01f );
            s.paint( Vector3{ 0.6f * b, 0.38f, 0.21f } * f, Vector3{ 0.07f, 0.05f, 0.05f } * f, { 70, 46, 30, 255 }, 0.3f );
        }
        s.build( mb, 60 );
        return;
    }
    case ThingE::HUT:
    {
        // The shepherd's hut on wheels: a curved roof, a little stair, a stove pipe.
        const Color walls = { 92, 120, 96, 255 }, roof = { 110, 104, 100, 255 };
        s.box( { 0.0f, 1.25f, 0.0f }, { 1.5f, 0.6f, 0.85f }, 0.08f, walls );
        s.ellipsoid( { 0.0f, 1.8f, 0.0f }, { 1.6f, 0.45f, 0.95f }, roof, 0.02f );
        s.carveBox( { 0.0f, 1.2f, 0.0f }, { 2.0f, 0.6f, 2.0f } );
        s.box( { 0.0f, 1.25f, 0.0f }, { 1.5f, 0.62f, 0.85f }, 0.08f, walls, 0.0f );
        for ( int i = 0; i < 6; ++i ) s.paint( { -1.25f + 0.5f * i, 1.25f, 0.0f }, { 0.03f, 0.62f, 0.9f }, { 70, 96, 74, 255 }, 0.3f );
        s.box( { 0.6f, 1.15f, 0.86f }, { 0.32f, 0.5f, 0.04f }, 0.03f, { 150, 96, 60, 255 } );
        s.box( { -0.6f, 1.4f, 0.86f }, { 0.28f, 0.22f, 0.04f }, 0.02f, { 130, 176, 214, 255 } );
        for ( float x : { -1.1f, 1.1f } )
            for ( float z : { -0.9f, 0.9f } ) s.ellipsoid( { x, 0.38f, z }, { 0.36f, 0.36f, 0.06f }, { 60, 56, 52, 255 }, 0.0f );
        s.box( { 0.6f, 0.4f, 1.15f }, { 0.3f, 0.04f, 0.15f }, 0.02f, WoodDark );
        s.cone( { -0.9f, 2.0f, -0.3f }, { -0.9f, 2.6f, -0.3f }, 0.07f, 0.07f, { 50, 50, 54, 255 }, 0.0f );
        s.build( mb, 64 );
        return;
    }
    }
}

/** @brief The target game's thing, its rings and its pennant. */
class TargetLayer : public DecorLayer
{
public:
    void loadHole( const Terrain &terrain ) override { m_terrain = &terrain; }
    void unloadHole() override
    {
        m_terrain = nullptr;
        free();
    }
    ~TargetLayer() override { free(); }

    void draw( Renderer &r ) const override
    {
        const DrillSessionS *s = activeDrill();
        if ( !s || s->m_drill != DrillE::TARGET || !s->m_hasTarget || !g_place.m_valid || !m_terrain ) return;
        if ( !m_built || m_thing != g_place.m_thing )
        {
            free();
            MeshBuilder mb;
            buildThing( mb, g_place.m_thing );
            m_mesh = mb.build();
            MeshBuilder pole;
            pole.tube( { 0.0f, 0.0f, 0.0f }, { 0.0f, 6.0f, 0.0f }, 0.06f, 6, { 250, 248, 240, 255 } );
            pole.triangle( { 0.0f, 6.0f, 0.0f }, { 0.0f, 5.0f, 0.0f }, { 0.0f, 5.5f, 1.5f }, { 255, 196, 60, 255 } );
            pole.triangle( { 0.0f, 5.0f, 0.0f }, { 0.0f, 6.0f, 0.0f }, { 0.0f, 5.5f, 1.5f }, { 255, 196, 60, 255 } );
            m_pole = pole.build();
            m_thing = g_place.m_thing;
            m_built = true;
        }
        const Vector3 p = g_place.m_pos;
        // Drawn larger than life (a target seen from 130 m): the flat things only across.
        const float   k = g_place.m_thing == ThingE::HUT ? 1.4f : g_place.m_thing == ThingE::JETTY ? 1.3f : 2.0f;
        const Matrix  size = g_place.m_thing == ThingE::PICNIC || g_place.m_thing == ThingE::JETTY ? MatrixScale( k, g_place.m_thing == ThingE::JETTY ? 1.0f : 1.6f, k )
                                                                                                    : MatrixScale( k, k, k );
        const Matrix  at = MatrixMultiply( MatrixMultiply( size, MatrixRotateY( g_place.m_yaw ) ), MatrixTranslate( p.x, p.y, p.z ) );
        // The pennant beside it, on the tee's side (seen from far), leaning nowhere.
        const Vector3 side = { std::cos( g_place.m_yaw ), 0.0f, -std::sin( g_place.m_yaw ) };
        const Vector3 q = p + side * ( g_place.m_thing == ThingE::HUT ? 3.4f : g_place.m_thing == ThingE::JETTY ? 1.6f : 3.0f );
        const Matrix  poleAt = MatrixMultiply( MatrixRotateY( g_place.m_yaw + 1.2f ), MatrixTranslate( q.x, m_terrain->heightAt( q.x, q.z ), q.z ) );
        if ( r.inShadowPass() )
        {
            r.draw( m_mesh, LitModeE::PLAIN, at );
            r.draw( m_pole, LitModeE::PLAIN, poleAt );
            return;
        }
        m_toon.add( m_mesh, at, 2, g_place.m_thing == ThingE::PICNIC || g_place.m_thing == ThingE::JETTY ? 0.0f : 0.012f );
        m_toon.flush( r );
        r.draw( m_pole, LitModeE::PLAIN, poleAt );
        // The rings round it, softly on the ground.
        const Terrain *t = m_terrain;
        auto           height = [t]( float x, float z ) { return t->heightAt( x, z ); };
        const Color    tint[4] = { { 255, 220, 110, 230 }, { 255, 236, 170, 210 }, { 255, 246, 210, 190 }, { 255, 252, 236, 160 } };
        int            i = 0;
        for ( const auto &ring : targetRings() ) r.drawGroundRing( p, ring.first, 0.3f + ring.first * 0.035f, tint[std::min( i++, 3 )], height );
    }

private:
    const Terrain   *m_terrain = nullptr;
    mutable Mesh     m_mesh = {}, m_pole = {};
    mutable bool     m_built = false;
    mutable ThingE   m_thing = ThingE::PICNIC;
    mutable ToonList m_toon;

    void free() const
    {
        if ( m_mesh.vertexCount > 0 ) UnloadMesh( m_mesh );
        if ( m_pole.vertexCount > 0 ) UnloadMesh( m_pole );
        m_mesh = {}, m_pole = {};
        m_built = false;
    }
};

std::unique_ptr<DecorLayer> makeTargetLayer()
{
    return std::make_unique<TargetLayer>();
}

const DecorRegistrarS g_targets( &makeTargetLayer );   ///< registers the layer

}   // namespace

std::string targetTitle( int c )
{
    switch ( thingOf( c ) )
    {
    case ThingE::HAYBALE: return L( "Triff den Heuballen", "Hit the hay bales" );
    case ThingE::STRANDKORB: return L( "Triff den Strandkorb", "Hit the beach chair" );
    case ThingE::BARREL: return L( "Triff das Weinfass", "Hit the wine barrel" );
    case ThingE::PICNIC: return L( "Triff die Picknickdecke", "Hit the picnic blanket" );
    case ThingE::JETTY: return L( "Triff den Steg", "Hit the jetty" );
    case ThingE::PUMPKIN: return L( "Triff den Kürbis", "Hit the pumpkin" );
    case ThingE::SKEP: return L( "Triff den Bienenstock", "Hit the bee skeps" );
    case ThingE::HUT: return L( "Triff die Schäferhütte", "Hit the shepherd's hut" );
    }
    return "";
}

int targetHole( int c )
{
    const CourseSpecS &cs = course( std::clamp( c, 0, std::max( 0, courseCount() - 1 ) ) );
    if ( thingOf( c ) == ThingE::JETTY )
        for ( size_t i = 0; i < cs.m_holes.size(); ++i )
            if ( jettyPond( cs.m_holes[i] ) >= 0 ) return static_cast<int>( i );
    // The first par 4 long enough for a thing at 140 m in its fairway.
    for ( size_t i = 0; i < cs.m_holes.size(); ++i )
        if ( cs.m_holes[i].m_par == 4 && holeLength( cs.m_holes[i] ) > 300.0f ) return static_cast<int>( i );
    return 0;
}

void targetPlace( DrillSessionS &s, const Terrain &t )
{
    const Vector3 tee = t.tee();
    g_place.m_thing = thingOf( s.m_course );
    g_place.m_valid = false;
    const int pond = g_place.m_thing == ThingE::JETTY ? jettyPond( t.hole() ) : -1;
    if ( pond >= 0 )
    {
        // The jetty: from the pond's bank on the tee's side out over the water.
        const Vector2 c = t.hole().m_ponds[pond].m_centre;
        const Vector2 dir = Vector2Normalize( Vector2{ tee.x, tee.z } - c );
        bool wet = false;   // the march from the middle: (an island,) the water, then the bank
        for ( float d = 0.0f; d < 80.0f; d += 0.25f )
        {
            const Vector2 p = c + dir * d;
            const bool    water = t.surfaceAt( p.x, p.y ) == SurfaceE::WATER || t.waterLevelAt( p.x, p.y ) >= t.heightAt( p.x, p.y );
            wet = wet || water;
            if ( wet && !water )
            {
                const Vector2 q = p + dir * 1.0f;
                g_place.m_pos = { q.x, t.heightAt( q.x, q.y ), q.y };
                g_place.m_yaw = std::atan2( -dir.x, -dir.y );
                g_place.m_valid = true;
                break;
            }
        }
    }
    if ( !g_place.m_valid )
    {
        // In the fairway about 140 m out (a mid iron), dry and on short grass; the thing faces the tee.
        const float a0 = t.alongOf( { tee.x, tee.z } );
        const float len = t.centreLine().empty() ? 200.0f : t.centreLine().back().m_along;
        for ( float a : { 140.0f, 130.0f, 150.0f, 120.0f, 160.0f, 110.0f, 100.0f } )
        {
            if ( a0 + a > len - 40.0f ) continue;
            const Vector2 c = t.centreAt( a0 + a ), ahead = t.centreAt( a0 + a + 2.0f );
            const Vector2 side = Vector2Normalize( { ahead.y - c.y, -( ahead.x - c.x ) } );
            for ( float o : { 0.0f, 4.0f, -4.0f, 8.0f, -8.0f } )
            {
                const Vector2  p = c + side * o;
                const SurfaceE l = t.surfaceAt( p.x, p.y );
                if ( ( l == SurfaceE::FAIRWAY || l == SurfaceE::SEMIROUGH ) && t.waterLevelAt( p.x, p.y ) < t.heightAt( p.x, p.y ) - 0.5f )
                {
                    g_place.m_pos = { p.x, t.heightAt( p.x, p.y ), p.y };
                    g_place.m_yaw = std::atan2( tee.x - p.x, tee.z - p.y );
                    g_place.m_valid = true;
                    break;
                }
            }
            if ( g_place.m_valid ) break;
        }
    }
    if ( !g_place.m_valid )
    {
        const Vector2 c = t.centreAt( t.alongOf( { tee.x, tee.z } ) + 120.0f );
        g_place.m_pos = { c.x, t.heightAt( c.x, c.y ), c.y };
        g_place.m_yaw = std::atan2( tee.x - c.x, tee.z - c.y );
        g_place.m_valid = true;
    }
    s.m_target = g_place.m_pos;
    s.m_hasTarget = true;
}

bool targetBlocks( Vector3 ball, Vector2 &stop )
{
    if ( !drillHasTarget() || !g_place.m_valid ) return false;
    // A plain cylinder round the thing as drawn (twice life size); the flat blanket and the jetty over the water none.
    float r = 0.0f, h = 0.0f;
    switch ( g_place.m_thing )
    {
    case ThingE::HAYBALE: r = 2.1f, h = 4.2f; break;
    case ThingE::STRANDKORB: r = 1.5f, h = 3.4f; break;
    case ThingE::BARREL: r = 1.25f, h = 3.0f; break;
    case ThingE::PUMPKIN: r = 1.5f, h = 2.2f; break;
    case ThingE::SKEP: r = 1.8f, h = 1.9f; break;
    case ThingE::HUT: r = 2.3f, h = 3.6f; break;
    default: return false;
    }
    const Vector2 d = { ball.x - g_place.m_pos.x, ball.z - g_place.m_pos.z };
    const float   len = Vector2Length( d );
    if ( len >= r || ball.y > g_place.m_pos.y + h ) return false;
    const Vector2 dir = len > 0.01f ? d / len : Vector2{ 0.0f, -1.0f };
    stop = Vector2{ g_place.m_pos.x, g_place.m_pos.z } + dir * ( r + 0.08f );
    return true;
}

const std::vector<std::pair<float, int>> &targetRings()
{
    static const std::vector<std::pair<float, int>> rings = { { 2.5f, 10 }, { 5.0f, 6 }, { 10.0f, 3 }, { 15.0f, 1 } };
    return rings;
}

}   // namespace evergreen
