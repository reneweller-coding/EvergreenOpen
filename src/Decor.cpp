/**
 * @file Decor.cpp
 * @brief The decor registry and the foundation's one layer: simple wooden furniture at the hole's spots (benches,
 *        bird houses, a picnic blanket, a footbridge), so the seam is used and the holes feel looked after.
 * @author Rene Weller
 */
#include "Decor.h"

#include "MeshBuilder.h"

#include <cmath>

namespace evergreen
{

namespace
{

/** @return the registered makers */
std::vector<std::unique_ptr<DecorLayer> ( * )()> &makers()
{
    static std::vector<std::unique_ptr<DecorLayer> ( * )()> m;
    return m;
}

/** @brief Benches, bird houses, blankets and a footbridge at the spots. */
class FurnitureLayer : public DecorLayer
{
public:
    void loadHole( const Terrain &t ) override
    {
        unloadHole();
        const Color wood = { 156, 110, 70, 255 }, dark = { 112, 80, 54, 255 }, roof = { 196, 92, 72, 255 };
        MeshBuilder mb;
        for ( const DecorSpotS &s : t.hole().m_decor )
        {
            const float   a = s.m_angle * DegToRad;
            const Vector3 f = { std::sin( a ), 0.0f, std::cos( a ) }, side = { std::cos( a ), 0.0f, -std::sin( a ) };
            const Vector3 p = { s.m_pos.x, t.heightAt( s.m_pos.x, s.m_pos.y ), s.m_pos.y };
            const Vector3 up = { 0, 1, 0 };
            if ( s.m_kind == "bench" )
            {
                mb.box( p + up * 0.45f, side * 0.9f, up * 0.03f, f * 0.2f, wood );
                mb.box( p + up * 0.75f - f * 0.2f, side * 0.9f, up * 0.12f, f * 0.025f, wood );
                for ( float k : { -0.75f, 0.75f } )
                {
                    mb.box( p + side * k + up * 0.22f, side * 0.04f, up * 0.22f, f * 0.18f, dark );
                    mb.box( p + side * k + up * 0.6f - f * 0.2f, side * 0.04f, up * 0.2f, f * 0.03f, dark );
                }
            }
            else if ( s.m_kind == "birdhouse" )
            {
                mb.tube( p, p + up * 1.9f, 0.04f, 6, dark );
                mb.box( p + up * 2.1f, side * 0.13f, up * 0.16f, f * 0.13f, wood );
                mb.quad( p + up * 2.26f - side * 0.17f - f * 0.17f, p + up * 2.26f - side * 0.17f + f * 0.17f,
                         p + up * 2.42f + f * 0.17f, p + up * 2.42f - f * 0.17f, roof );
                mb.quad( p + up * 2.26f + side * 0.17f + f * 0.17f, p + up * 2.26f + side * 0.17f - f * 0.17f,
                         p + up * 2.42f - f * 0.17f, p + up * 2.42f + f * 0.17f, roof );
                mb.cube( p + up * 2.13f + f * 0.135f, { 0.06f, 0.06f, 0.01f }, { 40, 30, 24, 255 } );
            }
            else if ( s.m_kind == "picnic" )
            {
                for ( int i = 0; i < 4; ++i )
                    for ( int j = 0; j < 4; ++j )
                    {
                        const Color   c = ( i + j ) % 2 ? Color{ 236, 230, 220, 255 } : Color{ 214, 84, 76, 255 };
                        const Vector3 o = p + up * 0.03f + side * ( ( i - 2 ) * 0.4f ) + f * ( ( j - 2 ) * 0.4f );
                        mb.quad( o, o + f * 0.4f, o + f * 0.4f + side * 0.4f, o + side * 0.4f, c );
                    }
                mb.box( p + up * 0.15f + side * 0.3f, side * 0.2f, up * 0.12f, f * 0.14f, { 170, 120, 70, 255 } );
            }
            else if ( s.m_kind == "bridge" )
            {
                // A footbridge over the brook: planks and two rails, its ends on the banks.
                const float len = 9.0f;
                for ( float k = -len * 0.5f; k < len * 0.5f; k += 0.35f )
                {
                    const Vector3 q = p + f * k;
                    const float   h = std::max( t.heightAt( q.x, q.z ), p.y ) + 0.35f + 0.25f * std::cos( k / len * Pi );
                    mb.box( { q.x, h, q.z }, f * 0.15f, up * 0.04f, side * 0.8f, ( static_cast<int>( k * 3.0f ) % 2 ) ? wood : dark );
                    for ( float sd : { -0.78f, 0.78f } ) mb.tube( Vector3{ q.x, h, q.z } + side * sd, Vector3{ q.x, h + 0.85f, q.z } + side * sd, 0.03f, 5, dark );
                }
            }
        }
        m_mesh = mb.build();
    }
    void unloadHole() override
    {
        if ( m_mesh.vertexCount > 0 ) UnloadMesh( m_mesh );
        m_mesh = {};
    }
    void draw( Renderer &r ) const override { r.draw( m_mesh, LitModeE::PLAIN ); }
    ~FurnitureLayer() override { unloadHole(); }

private:
    Mesh m_mesh = {};
};

const DecorRegistrarS g_furniture( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<FurnitureLayer>(); } );

}   // namespace

DecorRegistrarS::DecorRegistrarS( std::unique_ptr<DecorLayer> ( *make )() )
{
    makers().push_back( make );
}

std::vector<std::unique_ptr<DecorLayer>> makeDecorLayers()
{
    std::vector<std::unique_ptr<DecorLayer>> v;
    for ( auto make : makers() ) v.push_back( make() );
    return v;
}

}   // namespace evergreen
