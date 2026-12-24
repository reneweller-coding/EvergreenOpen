/**
 * @file WeekCupShelf.cpp
 * @brief The weekly cups in the clubhouse: little lidded cups, one for each metal won, on a bracket beside the trophy shelf
 *        (on the shelf itself they would stand behind the porch post).
 * @author Rene Weller
 */
#include "WeekCup.h"

#include "Critters.h"
#include "MeshBuilder.h"

#include <raymath.h>

namespace evergreen
{

namespace
{

/**
 * @brief A little cup with a lid and a ball on top, seven beads round its foot (a day each); on y = 0, 0.24 m tall.
 * @param[in] metal  its colour
 * @return the mesh
 */
Mesh lidded( Color metal )
{
    MeshBuilder mb;
    const Color dark = scaleColor( metal, 0.78f );
    mb.frustum( { 0, 0, 0 }, 0.045f, 0.075f, 0.068f, 14, { 92, 62, 44, 255 }, { 120, 82, 58, 255 }, true );
    for ( int i = 0; i < 7; ++i )
    {
        const float a = 6.2831853f * static_cast<float>( i ) / 7.0f;
        blob( mb, { std::sin( a ) * 0.072f, 0.024f, std::cos( a ) * 0.072f }, { 0.011f, 0.011f, 0.011f }, metal, metal,
              6, 4 );
    }
    mb.frustum( { 0, 0.045f, 0 }, 0.02f, 0.045f, 0.02f, 12, dark, metal, true );
    mb.frustum( { 0, 0.065f, 0 }, 0.03f, 0.016f, 0.02f, 10, metal, metal, false );
    mb.frustum( { 0, 0.095f, 0 }, 0.075f, 0.03f, 0.066f, 14, dark, metal, true );
    mb.frustum( { 0, 0.17f, 0 }, 0.012f, 0.072f, 0.072f, 14, metal, metal, true );
    blob( mb, { 0, 0.182f, 0 }, { 0.06f, 0.032f, 0.06f }, metal, dark, 12, 5 );
    blob( mb, { 0, 0.226f, 0 }, { 0.016f, 0.016f, 0.016f }, { 252, 252, 248, 255 }, { 226, 226, 220, 255 }, 8,
          5 );   // a golf ball
    for ( float s : { -1.0f, 1.0f } )
    {
        mb.tube( { 0, 0.155f, s * 0.062f }, { 0, 0.142f, s * 0.098f }, 0.008f, 6, metal );
        mb.tube( { 0, 0.142f, s * 0.098f }, { 0, 0.112f, s * 0.046f }, 0.008f, 6, metal );
    }
    return mb.build();
}

/** @return the bracket on the wall: a rounded board, a small one below it; its top on y = 0, the wall at x = 0.13 */
Mesh bracket()
{
    MeshBuilder mb;
    const Color dark = { 96, 64, 46, 255 }, light = { 132, 92, 64, 255 };
    mb.box( { 0.0f, -0.022f, 0.0f }, { 0.13f, 0, 0 }, { 0, 0.022f, 0 }, { 0, 0, 0.25f }, dark );
    mb.box( { -0.132f, -0.022f, 0.0f }, { 0.008f, 0, 0 }, { 0, 0.014f, 0 }, { 0, 0, 0.23f }, light );
    for ( float s : { -1.0f, 1.0f } )
        mb.box( { 0.06f, -0.1f, s * 0.17f }, { 0.07f, 0, 0 }, { 0, 0.06f, 0 }, { 0, 0, 0.018f }, dark );
    return mb.build();
}

}   // namespace

void cupShelfDraw( Renderer &r, const Matrix &world, Vector3 at, int cups )
{
    static Mesh mesh[3] = {}, board = {};   // made when first seen, like the Christmas things
    if ( ( cups & 7 ) == 0 ) return;
    const Color metals[3] = { { 206, 134, 80, 255 }, { 206, 212, 222, 255 }, { 248, 200, 70, 255 } };
    if ( board.vertexCount == 0 ) board = bracket();
    const Vector3 on = Vector3Add( at, { 0.07f, -0.24f, -0.66f } );   // beside the boards, between them in height
    r.draw( board, LitModeE::PLAIN, MatrixMultiply( MatrixTranslate( on.x, on.y, on.z ), world ) );
    // The best stands in the middle, the others left and right.
    const Vector3 places[3] = { { -0.02f, 0, 0 }, { 0.0f, 0, 0.17f }, { 0.0f, 0, -0.17f } };
    int           n = 0;
    for ( int m = 2; m >= 0; --m )
    {
        if ( !( cups & ( 1 << m ) ) ) continue;
        if ( mesh[m].vertexCount == 0 ) mesh[m] = lidded( metals[m] );
        const Vector3 p = Vector3Add( on, places[n] );
        const float   k = n == 0 ? 1.15f : 0.85f;
        ++n;
        r.draw( mesh[m], LitModeE::PLAIN,
                MatrixMultiply( MatrixMultiply( MatrixScale( k, k, k ), MatrixTranslate( p.x, p.y, p.z ) ), world ) );
    }
}

}   // namespace evergreen
