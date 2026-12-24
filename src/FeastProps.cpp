/**
 * @file FeastProps.cpp
 * @brief The feasts' things (FeastProps.h).
 * @author Rene Weller
 */
#include "FeastProps.h"

#include "Critters.h"
#include "CritterSculpt.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace evergreen
{

namespace
{

const Color Marzipan = { 250, 180, 184, 255 }, MarzipanDeep = { 236, 138, 150, 255 }, Leaf = { 66, 164, 74, 255 },
            LeafPale = { 150, 216, 128, 255 };
const Color Cream = { 255, 248, 234, 255 }, Red = { 214, 48, 58, 255 }, Gold = { 248, 202, 84, 255 },
            Ink = { 46, 40, 48, 255 };
const Color Wood = { 146, 100, 62, 255 }, Straw = { 226, 192, 112, 255 };

/** @return a point turned about y and moved */
Vector3 placed( Vector3 p, Vector3 at, float yaw )
{
    const float c = std::cos( yaw ), s = std::sin( yaw );
    return { at.x + p.x * c + p.z * s, at.y + p.y, at.z - p.x * s + p.z * c };
}

/** @brief A triangle seen from both sides, its normals leaning up (no black undersides). */
void cloth( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Color col )
{
    const Vector3 n = Vector3Normalize( Vector3CrossProduct( b - a, c - a ) );
    for ( float sd : { 1.0f, -1.0f } )
    {
        const Vector3 m = Vector3Normalize( n * ( 0.7f * sd ) + Vector3{ 0.0f, 1.0f, 0.0f } );
        mb.vertex( a, m, col ), mb.vertex( sd > 0.0f ? b : c, m, col ), mb.vertex( sd > 0.0f ? c : b, m, col );
    }
}

/**
 * @brief A body of revolution about y with a pattern painted on it.
 * @param[in,out] mb       the builder
 * @param[in]     at, yaw  placed
 * @param[in]     seg, rows  round and along
 * @param[in]     profile  u 0 (top) .. 1 (bottom) -> (radius, y)
 * @param[in]     colour   (phi 0 .. 1 with 0.5 in front (+z), u) -> the colour
 */
void turned( MeshBuilder &mb, Vector3 at, float yaw, int seg, int rows, const std::function<Vector2( float )> &profile,
             const std::function<Color( float, float )> &colour )
{
    auto point = [&]( int i, int j, Vector3 &p, Vector3 &n, Color &c )
    {
        const float   phi = static_cast<float>( i ) / seg, a = ( phi - 0.5f ) * 2.0f * Pi,
                      u = static_cast<float>( j ) / rows;
        const Vector2 r = profile( u ), r0 = profile( std::max( u - 0.01f, 0.0f ) ),
                      r1 = profile( std::min( u + 0.01f, 1.0f ) );
        const Vector2 tangent = { r1.x - r0.x, r1.y - r0.y };
        const float   len = std::max( std::hypot( tangent.x, tangent.y ), 1e-6f );
        const float   nr = -tangent.y / len, ny = tangent.x / len;   // outward: going down the side
        const Vector3 flat = { std::sin( a ), 0.0f, std::cos( a ) };
        p = placed( { flat.x * r.x, r.y, flat.z * r.x }, at, yaw );
        n = placed( { flat.x * nr, ny, flat.z * nr }, {}, yaw );
        if ( Vector3Length( n ) < 0.5f ) n = { 0.0f, u < 0.5f ? 1.0f : -1.0f, 0.0f };
        c = colour( phi, u );
    };
    for ( int j = 0; j < rows; ++j )
        for ( int i = 0; i < seg; ++i )
        {
            Vector3 p[4], n[4];
            Color   c[4];
            point( i, j, p[0], n[0], c[0] ), point( i, j + 1, p[1], n[1], c[1] );
            point( i + 1, j + 1, p[2], n[2], c[2] ), point( i + 1, j, p[3], n[3], c[3] );
            for ( const int k : { 0, 1, 2, 0, 2, 3 } ) mb.vertex( p[k], n[k], c[k] );
        }
}

/** @return 0..1 in a repeating pattern: the fraction of x */
float frac( float x )
{
    return x - std::floor( x );
}

/** @return an egg's painting at a place (phi 0..1 round, u 0 the tip .. 1 the thick end) */
Color eggPaint( int design, float phi, float u )
{
    static const Color main[EggDesigns] = { { 236, 88, 128, 255 },
                                            { 70, 172, 214, 255 },
                                            { 252, 200, 66, 255 },
                                            { 140, 104, 204, 255 },
                                            { 92, 184, 96, 255 } };
    static const Color second[EggDesigns] = { { 255, 226, 120, 255 },
                                              { 255, 250, 240, 255 },
                                              { 226, 70, 70, 255 },
                                              { 255, 214, 236, 255 },
                                              { 255, 244, 150, 255 } };
    const Color        white = { 255, 251, 242, 255 }, a = main[design % EggDesigns], b = second[design % EggDesigns];
    const float        mid = u - 0.56f;
    const float        zig = std::fabs( frac( phi * 8.0f ) - 0.5f ) * 2.0f;
    auto               dot = [&]( float row, float n, float size )
    {
        const float x = ( frac( phi * n ) - 0.5f ) * 6.28f * 0.36f / n * 2.2f, y = u - row;
        return x * x + y * y < size * size;
    };
    switch ( design % EggDesigns )
    {
    case 0:   // a zigzag in the middle, lines, dots
        if ( std::fabs( mid - ( zig - 0.5f ) * 0.12f ) < 0.035f ) return white;
        if ( std::fabs( std::fabs( mid ) - 0.17f ) < 0.018f ) return b;
        return dot( 0.24f, 6.0f, 0.045f ) || dot( 0.86f, 7.0f, 0.04f ) ? white : a;
    case 1:   // broad white bands, dots in the middle
        if ( std::fabs( std::fabs( mid ) - 0.15f ) < 0.03f ) return white;
        if ( dot( 0.56f, 8.0f, 0.05f ) ) return Color{ 250, 220, 90, 255 };
        return u < 0.2f || u > 0.86f ? Color{ 44, 128, 180, 255 } : a;
    case 2:   // stripes from the tip
        if ( std::fabs( mid ) < 0.05f ) return white;
        return frac( phi * 9.0f ) < 0.42f ? b : a;
    case 3:   // flowers: five petals round a yellow middle
        for ( int k = 0; k < 4; ++k )
        {
            const float x = ( frac( phi - 0.25f * k + 0.5f + ( k % 2 ? 0.0f : 0.02f ) ) - 0.5f ) * 2.2f,
                        y = u - ( k % 2 ? 0.44f : 0.62f );
            const float r = std::hypot( x, y ), petal = 0.1f + 0.045f * std::cos( 5.0f * std::atan2( y, x ) );
            if ( r < 0.045f ) return Color{ 255, 206, 70, 255 };
            if ( r < petal ) return b;
        }
        return u > 0.88f || u < 0.16f ? Color{ 110, 78, 178, 255 } : a;
    default:   // waves
        return frac( u * 5.0f + 0.12f * std::sin( phi * 6.0f * 6.2832f ) ) < 0.4f ? b : a;
    }
}

}   // namespace

void feastPig( MeshBuilder &soft, MeshBuilder &thin, Vector3 at, float yaw, float scale )
{
    const float k = scale;
    auto        v = [&]( float x, float y, float z ) { return Vector3{ x * k, y * k, z * k }; };
    Sculpt      s;
    s.ellipsoid( v( 0.0f, 0.25f, 0.0f ), v( 0.25f, 0.26f, 0.23f ), Marzipan, 0.0f );
    s.paint( v( 0.0f, 0.24f, 0.2f ), v( 0.17f, 0.18f, 0.14f ), { 255, 212, 210, 255 }, 0.5f );   // the pale belly
    for ( float sd : { -1.0f, 1.0f } )
    {
        s.cone( v( sd * 0.14f, 0.09f, 0.1f ), v( sd * 0.17f, 0.075f, 0.27f ), 0.085f * k, 0.068f * k, Marzipan,
                0.03f * k );   // the hind legs, out in front
        s.ellipsoid( v( sd * 0.172f, 0.08f, 0.325f ), v( 0.056f, 0.056f, 0.03f ), MarzipanDeep, 0.004f * k );
        s.cone( v( sd * 0.2f, 0.36f, 0.08f ), v( sd * 0.1f, 0.285f, 0.24f ), 0.062f * k, 0.05f * k, Marzipan,
                0.025f * k );   // the arms round the clover's stalk
        s.ellipsoid( v( sd * 0.075f, 0.275f, 0.265f ), v( 0.042f, 0.042f, 0.035f ), MarzipanDeep, 0.006f * k );
    }
    // the curly tail
    s.tube( v( 0.0f, 0.2f, -0.21f ), v( 0.1f, 0.24f, -0.33f ), v( 0.02f, 0.3f, -0.3f ), 0.022f * k, 0.018f * k, 0.0f,
            MarzipanDeep, MarzipanDeep, 8, 0.01f * k );
    s.build( soft, 46, at, yaw );
    // the head
    s = Sculpt{};
    s.ellipsoid( v( 0.0f, 0.56f, 0.03f ), v( 0.215f, 0.19f, 0.195f ), Marzipan, 0.0f );
    s.cone( v( 0.0f, 0.53f, 0.16f ), v( 0.0f, 0.525f, 0.235f ), 0.09f * k, 0.078f * k, MarzipanDeep, 0.02f * k );
    for ( float sd : { -1.0f, 1.0f } )
    {
        blob( thin, placed( v( sd * 0.031f, 0.548f, 0.312f ), at, yaw ), v( 0.0125f, 0.019f, 0.007f ),
              { 190, 84, 104, 255 }, { 190, 84, 104, 255 }, 10, 6 );   // the snout's holes
        s.cone( v( sd * 0.13f, 0.7f, 0.0f ), v( sd * 0.2f, 0.75f, 0.09f ), 0.062f * k, 0.022f * k, Marzipan,
                0.02f * k );   // ears, folded forward
        s.paint( v( sd * 0.18f, 0.74f, 0.09f ), v( 0.05f, 0.05f, 0.05f ), MarzipanDeep, 0.6f );
        s.paint( v( sd * 0.15f, 0.52f, 0.17f ), v( 0.05f, 0.036f, 0.06f ), { 246, 128, 140, 255 },
                 0.6f );   // rosy cheeks
        blob( thin, placed( v( sd * 0.09f, 0.61f, 0.196f ), at, yaw ), v( 0.024f, 0.031f, 0.02f ), Ink, Ink, 12, 8 );
        blob( thin, placed( v( sd * 0.09f - 0.008f, 0.622f, 0.214f ), at, yaw ), v( 0.008f, 0.008f, 0.006f ), WHITE,
              WHITE, 6, 4 );
    }
    for ( int i = -2; i <= 2; ++i )   // the smile, below the snout
        blob( thin, placed( v( 0.022f * i, 0.433f + 0.006f * i * i, 0.185f - 0.004f * i * i ), at, yaw ),
              v( 0.012f, 0.008f, 0.01f ), { 176, 84, 96, 255 }, { 176, 84, 96, 255 }, 6, 4 );
    s.build( soft, 39, at, yaw );
    // the chimney sweep's hat, a little to one side
    s = Sculpt{};
    const Vector3 tilt = { -0.06f, 0.0f, -0.2f };
    s.ellipsoid( v( 0.05f, 0.745f, -0.01f ), v( 0.155f, 0.02f, 0.155f ), Ink, 0.0f, tilt );
    s.box( v( 0.068f, 0.83f, -0.016f ), v( 0.1f, 0.095f, 0.1f ), 0.045f * k, Ink, 0.012f * k, tilt );
    s.build( soft, 34, at, yaw );
    s = Sculpt{};   // its red band, a piece of its own: a clean edge
    s.box( v( 0.058f, 0.782f, -0.0135f ), v( 0.104f, 0.021f, 0.104f ), 0.018f * k, Red, 0.0f, tilt );
    s.build( soft, 30, at, yaw );
    // the clover: four hearts, held up in front
    s = Sculpt{};
    const Vector3 heart = v( 0.0f, 0.355f, 0.318f );
    s.ellipsoid( heart, v( 0.03f, 0.03f, 0.011f ), LeafPale, 0.006f * k );   // where they meet
    for ( int i = 0; i < 4; ++i )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float a = 0.785f + 1.5708f * i, b = a + sd * 0.36f;
            s.ellipsoid( heart + v( std::sin( b ) * 0.074f, std::cos( b ) * 0.074f, 0.0f ), v( 0.034f, 0.056f, 0.012f ),
                         Leaf, 0.005f * k, { 0.0f, 0.0f, -a - sd * 0.12f } );
            s.paint( heart + v( std::sin( a ) * 0.06f, std::cos( a ) * 0.06f, 0.012f ), v( 0.012f, 0.045f, 0.02f ),
                     LeafPale, 0.7f, { 0.0f, 0.0f, -a } );
        }
    s.build( soft, 40, at, yaw );
    thin.tube( placed( heart + v( 0.0f, 0.0f, -0.006f ), at, yaw ), placed( v( 0.012f, 0.2f, 0.29f ), at, yaw ),
               0.009f * k, 5, { 52, 136, 62, 255 } );
}

void feastClover( MeshBuilder &thin, Vector3 at, float radius, unsigned seed )
{
    Rng       rng( seed * 31u + 5u );
    const int n = static_cast<int>( 34.0f * radius ) + 6;
    for ( int i = 0; i < n; ++i )
    {
        const float   a = rng.range( 0.0f, 2.0f * Pi ), r = radius * std::sqrt( rng.uniform() ),
                      size = rng.range( 0.05f, 0.085f ), h = rng.range( 0.07f, 0.15f );
        const Vector3 top = at + Vector3{ std::sin( a ) * r, h, std::cos( a ) * r };
        thin.tube( top - Vector3{ 0.0f, h + 0.03f, 0.0f }, top, 0.005f, 3, { 70, 140, 62, 255 } );
        const float turn = rng.range( 0.0f, 1.5f ), shade = rng.range( 0.85f, 1.12f );
        const Color c = scaleColor( Leaf, shade );
        for ( int q = 0; q < 4; ++q )
        {
            // each leaf a folded pair of triangles with a paler heart of light in it
            const float b = turn + 1.5708f * q;
            auto        pt = [&]( float ang, float rad, float y )
            { return top + Vector3{ std::sin( ang ) * rad * size, y * size, std::cos( ang ) * rad * size }; };
            const Vector3 mid = pt( b, 0.85f, 0.22f );
            cloth( thin, top, pt( b - 0.62f, 0.95f, 0.12f ), mid, c );
            cloth( thin, top, mid, pt( b + 0.62f, 0.95f, 0.12f ), scaleColor( c, 1.12f ) );
            cloth( thin, pt( b - 0.62f, 0.95f, 0.12f ), pt( b - 0.3f, 1.12f, 0.2f ), mid, c );
            cloth( thin, mid, pt( b + 0.3f, 1.12f, 0.2f ), pt( b + 0.62f, 0.95f, 0.12f ), scaleColor( c, 1.12f ) );
        }
    }
}

void feastEgg( MeshBuilder &mb, Vector3 at, float yaw, float size, int design )
{
    auto profile = [size]( float u )
    {
        // an egg: a circle's radius, fuller below the middle
        const float t = u * Pi, y = 0.5f + 0.5f * std::cos( t );
        return Vector2{ std::sin( t ) * ( 0.36f - 0.085f * std::cos( t ) ) * size, y * size };
    };
    turned( mb, at, yaw, 32, 24, profile, [design]( float phi, float u ) { return eggPaint( design, phi, u ); } );
}

void feastNest( MeshBuilder &thin, Vector3 at, float size, unsigned seed )
{
    Rng rng( seed * 77u + 11u );
    for ( int i = 0; i < 26; ++i )
    {
        // blades leaning outward round the egg
        const float   a = 2.0f * Pi * ( i + rng.uniform() ) / 26.0f, r = size * rng.range( 0.3f, 0.42f ),
                      h = size * rng.range( 0.22f, 0.5f ), w = size * 0.05f;
        const Vector3 foot = at + Vector3{ std::sin( a ) * r, -0.02f, std::cos( a ) * r },
                      side = { std::cos( a ) * w, 0.0f, -std::sin( a ) * w };
        const Vector3 tip =
            at + Vector3{ std::sin( a + rng.range( -0.3f, 0.3f ) ) * r * 1.75f, h, std::cos( a ) * r * 1.75f };
        const Color c = i % 3 == 0 ? Straw : i % 3 == 1 ? Color{ 118, 176, 74, 255 } : Color{ 94, 152, 62, 255 };
        cloth( thin, foot - side, foot + side, tip, c );
    }
}

void feastHare( MeshBuilder &soft, MeshBuilder &thin, float scale )
{
    const Color fur = { 186, 140, 98, 255 }, pale = { 250, 236, 214, 255 };
    const float k = scale;
    auto        v = [&]( float x, float y, float z ) { return Vector3{ x * k, y * k, z * k }; };
    Sculpt      s;
    s.ellipsoid( v( 0.0f, 0.15f, -0.01f ), v( 0.115f, 0.155f, 0.105f ), fur, 0.0f );
    s.paint( v( 0.0f, 0.16f, 0.1f ), v( 0.075f, 0.13f, 0.06f ), pale, 0.4f );
    for ( float sd : { -1.0f, 1.0f } )
    {
        s.ellipsoid( v( sd * 0.095f, 0.085f, 0.01f ), v( 0.055f, 0.085f, 0.085f ), fur, 0.02f * k );    // the haunches
        s.ellipsoid( v( sd * 0.09f, 0.022f, 0.09f ), v( 0.034f, 0.024f, 0.085f ), pale, 0.012f * k );   // long feet
        s.cone( v( sd * 0.085f, 0.225f, 0.05f ), v( sd * 0.042f, 0.175f, 0.125f ), 0.03f * k, 0.024f * k, fur,
                0.014f * k );
        s.ellipsoid( v( sd * 0.04f, 0.172f, 0.135f ), v( 0.022f, 0.022f, 0.02f ), pale, 0.006f * k );
    }
    s.ellipsoid( v( 0.0f, 0.075f, -0.125f ), v( 0.05f, 0.05f, 0.045f ), Cream, 0.006f * k );   // the scut
    s.build( soft, 46 );
    s = Sculpt{};
    s.ellipsoid( v( 0.0f, 0.355f, 0.01f ), v( 0.092f, 0.088f, 0.09f ), fur, 0.0f );
    for ( float sd : { -1.0f, 1.0f } )
    {
        s.ellipsoid( v( sd * 0.03f, 0.325f, 0.078f ), v( 0.038f, 0.032f, 0.032f ), pale,
                     0.012f * k );   // the muzzle's two halves
        s.paint( v( sd * 0.062f, 0.332f, 0.075f ), v( 0.022f, 0.016f, 0.03f ), { 246, 162, 156, 255 }, 0.6f );
        blob( thin, v( sd * 0.045f, 0.378f, 0.084f ), v( 0.0135f, 0.0185f, 0.012f ), Ink, Ink, 12, 8 );
        blob( thin, v( sd * 0.045f - 0.004f, 0.385f, 0.0945f ), v( 0.0045f, 0.0045f, 0.004f ), WHITE, WHITE, 6, 4 );
    }
    s.ellipsoid( v( 0.0f, 0.302f, 0.078f ), v( 0.018f, 0.018f, 0.016f ), pale, 0.006f * k );
    for ( float sd : { -1.0f, 1.0f } )   // the mouth: two small bows under the nose
        for ( int i = 0; i < 6; ++i )
        {
            const float a = 0.25f + 0.5f * i, x = 0.0115f * ( 1.0f - std::cos( a ) );
            blob( thin, v( sd * x, 0.3275f - 0.009f * std::sin( a ), 0.1085f ), v( 0.003f, 0.003f, 0.003f ),
                  { 128, 78, 62, 255 }, { 128, 78, 62, 255 }, 6, 4 );
        }
    s.ellipsoid( v( 0.0f, 0.35f, 0.107f ), v( 0.013f, 0.009f, 0.008f ), { 224, 120, 128, 255 }, 0.002f * k );
    // a blue bow tie
    for ( float sd : { -1.0f, 1.0f } )
        s.ellipsoid( v( sd * 0.034f, 0.268f, 0.078f ), v( 0.034f, 0.022f, 0.016f ), { 70, 130, 206, 255 }, 0.003f * k,
                     { 0.0f, 0.0f, sd * 0.25f } );
    s.ellipsoid( v( 0.0f, 0.268f, 0.086f ), v( 0.013f, 0.014f, 0.013f ), { 246, 206, 90, 255 }, 0.002f * k );
    s.build( soft, 46 );
    feastEgg( soft, v( 0.0f, 0.125f, 0.15f ), 0.4f, 0.115f * k, 0 );
}

void feastHareEar( MeshBuilder &soft, float scale, float side )
{
    const float k = scale;
    Sculpt      s;
    s.tube( { 0.0f, 0.0f, 0.0f }, { side * 0.012f * k, 0.1f * k, -0.012f * k },
            { side * 0.045f * k, 0.2f * k, -0.004f * k }, 0.02f * k, 0.013f * k, 0.011f * k, { 186, 140, 98, 255 },
            { 150, 106, 72, 255 }, 10, 0.004f * k );
    s.paint( { side * 0.016f * k, 0.1f * k, 0.022f * k }, { 0.016f * k, 0.085f * k, 0.018f * k },
             { 248, 186, 178, 255 }, 0.4f, { 0.0f, 0.0f, -side * 0.16f } );
    s.build( soft, 27 );
}

Vector3 feastHareEarRoot( float scale, float side )
{
    return Vector3{ side * 0.04f, 0.425f, -0.005f } * scale;
}

void feastBasketProp( MeshBuilder &soft, MeshBuilder &thin, Vector3 at, float yaw, float scale )
{
    const float k = scale;
    // the wickerwork: dark and light in turn, round a slightly flaring tub
    turned(
        thin, at, yaw, 28, 8,
        [k]( float u ) { return Vector2{ ( 0.18f - 0.045f * u ) * k, ( 0.17f * ( 1.0f - u ) ) * k }; },
        []( float phi, float u )
        {
            const int a = static_cast<int>( phi * 28.0f + 0.01f ), b = static_cast<int>( u * 8.0f + 0.01f );
            return ( a + b ) % 2 ? Color{ 206, 154, 92, 255 } : Color{ 164, 112, 62, 255 };
        } );
    Sculpt s;
    for ( int i = 0; i < 16; ++i )   // the plaited rim
    {
        const float a = 2.0f * Pi * i / 16.0f;
        s.ellipsoid( { std::sin( a ) * 0.18f * k, 0.172f * k, std::cos( a ) * 0.18f * k },
                     { 0.028f * k, 0.018f * k, 0.028f * k },
                     i % 2 ? Color{ 214, 164, 100, 255 } : Color{ 176, 124, 70, 255 }, 0.004f * k );
    }
    for ( int i = 0; i <= 12; ++i )   // the handle
    {
        const float a = Pi * i / 12.0f;
        s.ellipsoid( { std::cos( a ) * 0.175f * k, ( 0.17f + std::sin( a ) * 0.21f ) * k, 0.0f },
                     { 0.018f * k, 0.018f * k, 0.018f * k }, { 190, 138, 80, 255 }, 0.012f * k );
    }
    s.ellipsoid( { 0.0f, 0.14f * k, 0.0f }, { 0.16f * k, 0.03f * k, 0.16f * k }, { 122, 178, 78, 255 }, 0.0f );
    s.build( soft, 40, at, yaw );
    for ( int i = 0; i < 6; ++i )
    {
        const float a = 6.2832f * i / 5.0f, r = i == 5 ? 0.0f : 0.095f * k;
        feastEgg( soft, placed( { std::sin( a ) * r, ( i == 5 ? 0.16f : 0.135f ) * k, std::cos( a ) * r }, at, yaw ), a,
                  0.13f * k, i % EggDesigns );
    }
}

Color feastLanternGlow( int kind )
{
    static const Color c[PaperLanterns] = { { 255, 176, 84, 255 },
                                            { 156, 190, 255, 255 },
                                            { 255, 224, 120, 255 },
                                            { 255, 128, 92, 255 },
                                            { 178, 236, 130, 255 } };
    return c[( ( kind % PaperLanterns ) + PaperLanterns ) % PaperLanterns];
}

void feastLantern( MeshBuilder &mb, int kind, bool lit )
{
    kind = ( ( kind % PaperLanterns ) + PaperLanterns ) % PaperLanterns;
    const float mid = -LanternDrop,
                tall = kind == 1   ? 0.19f
                       : kind == 3 ? 0.125f
                                   : 0.165f,
                wide = kind == 1   ? 0.12f
                       : kind == 3 ? 0.19f
                                   : 0.17f;
    const int   ribs = kind == 1 ? 9 : 8;
    auto        profile = [=]( float u )
    {
        const float y = std::cos( u * Pi );   // 1 top .. -1 bottom
        const float body = kind == 1 ? std::min( 1.0f, 0.55f + 3.0f * ( 1.0f - std::fabs( y ) ) )
                                     : std::sqrt( std::max( 0.0f, 1.0f - 0.86f * y * y ) );
        const float fold =
            1.0f + 0.045f * std::cos( ( 0.5f - 0.5f * y ) * ribs * 2.0f * Pi );   // the paper between the wires
        return Vector2{ wide * body * ( kind == 2 ? 1.0f : fold ), mid + y * tall };
    };
    auto paper = [=]( float phi, float u ) -> Color
    {
        const float y = 0.5f - 0.5f * std::cos( u * Pi );
        const float x = ( phi - 0.5f ) * 6.2832f * wide,
                    h = ( 0.5f - y ) * 2.0f * tall;   // metres on the paper, 0 in front
        Color       c;
        switch ( kind )
        {
        case 0: c = frac( phi * 6.0f ) < 0.5f ? Color{ 246, 132, 44, 255 } : Color{ 252, 164, 62, 255 }; break;
        case 1:
        {
            c = { 58, 92, 184, 255 };
            for ( int i = 0; i < 9; ++i )
            {
                const float sx = ( frac( i * 0.382f + 0.03f ) - 0.5f ) * 6.2832f * wide,
                            sy = ( frac( i * 0.618f + 0.2f ) - 0.5f ) * 1.5f * tall;
                const float dx = x - sx, dy = h - sy, r = std::hypot( dx, dy ), a = std::atan2( dx, dy );
                if ( r < 0.026f + 0.013f * std::cos( 5.0f * a ) ) c = { 255, 230, 120, 255 };
            }
            break;
        }
        case 2:
        {
            c = { 255, 214, 86, 255 };
            // the moon's face: closed happy eyes, cheeks, a smile
            for ( float sd : { -1.0f, 1.0f } )
            {
                const float ex = x - sd * 0.062f, ey = h - 0.03f, r = std::hypot( ex, ey );
                if ( r > 0.019f && r < 0.032f && ey > -0.004f ) c = { 120, 70, 40, 255 };
                if ( std::hypot( x - sd * 0.098f, h + 0.022f ) < 0.024f ) c = { 246, 146, 92, 255 };
            }
            if ( const float r = std::hypot( x, h + 0.012f ); r > 0.036f && r < 0.05f && h < -0.03f )
                c = { 120, 70, 40, 255 };
            break;
        }
        case 3:
            c = std::fabs( h ) > tall * 0.72f ? Color{ 248, 202, 92, 255 }
                : frac( phi * 8.0f ) < 0.08f  ? Color{ 250, 206, 100, 255 }
                                              : Color{ 216, 50, 48, 255 };
            break;
        default:
            c = frac( phi * 5.0f + h * 1.6f ) < 0.5f ? Color{ 116, 190, 84, 255 } : Color{ 252, 246, 222, 255 };
            break;
        }
        if ( std::fabs( h ) > tall * 0.93f )
            return scaleColor( Wood, lit ? 0.5f : 0.8f );   // the rings above and below
        if ( !lit ) return c;
        // from inside: hot in the middle, its own colour towards the rims
        const float heart = std::exp( -( h * h ) / ( 0.34f * tall * tall ) );
        return mixColor( scaleColor( c, 0.86f ), mixColor( c, { 255, 246, 206, 255 }, 0.62f ), heart );
    };
    turned( mb, {}, 0.0f, 40, 32, profile, paper );
    // the caps and the wire up to the hook
    const Color dark = scaleColor( Wood, lit ? 0.45f : 0.75f );
    const float cap = wide * std::sqrt( 0.14f ) * ( kind == 1 ? 1.5f : 1.0f );
    mb.frustum( { 0.0f, mid + tall - 0.006f, 0.0f }, 0.02f, cap * 1.05f, cap * 0.85f, 14, dark, dark, true );
    mb.frustum( { 0.0f, mid - tall - 0.014f, 0.0f }, 0.02f, cap * 0.85f, cap * 1.05f, 14, dark, dark, true );
    for ( float sd : { -1.0f, 1.0f } )
        mb.tube( { sd * cap * 0.9f, mid + tall, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.004f, 4, { 70, 60, 54, 255 } );
    if ( kind == 0 || kind == 3 )   // a tassel
    {
        const Color t = kind == 3 ? Color{ 248, 202, 92, 255 } : Color{ 232, 96, 52, 255 };
        mb.tube( { 0.0f, mid - tall - 0.01f, 0.0f }, { 0.0f, mid - tall - 0.05f, 0.0f }, 0.005f, 4, t );
        mb.frustum( { 0.0f, mid - tall - 0.13f, 0.0f }, 0.08f, 0.022f, 0.01f, 8, scaleColor( t, 0.8f ), t, true );
    }
}

void feastCrook( MeshBuilder &thin, Vector3 at, float yaw, float height )
{
    const Color iron = { 74, 78, 84, 255 };
    thin.tube( at - Vector3{ 0.0f, 0.15f, 0.0f }, at + Vector3{ 0.0f, height - 0.2f, 0.0f }, 0.019f, 7, iron );
    Vector3 last = at + Vector3{ 0.0f, height - 0.2f, 0.0f };
    for ( int i = 1; i <= 10; ++i )   // the bow forward
    {
        const float   a = Pi * i / 10.0f;
        const Vector3 p =
            placed( { 0.0f, height - 0.2f + std::sin( a ) * 0.2f, 0.17f * ( 1.0f - std::cos( a ) ) }, at, yaw );
        thin.tube( last, p, 0.016f, 6, iron );
        last = p;
    }
    thin.tube( last, placed( { 0.0f, height - 0.235f, 0.375f }, at, yaw ), 0.013f, 5, iron );
    blob( thin, placed( { 0.0f, height - 0.22f, 0.395f }, at, yaw ), { 0.02f, 0.02f, 0.02f }, iron, iron, 6, 4 );
}

Vector3 feastCrookHook( Vector3 at, float yaw, float height )
{
    return placed( { 0.0f, height - 0.22f, 0.345f }, at, yaw );
}

Color feastBalloonColour( int i )
{
    static const Color c[BalloonColours] = { { 236, 78, 92, 255 },
                                             { 255, 200, 70, 255 },
                                             { 86, 170, 230, 255 },
                                             { 132, 200, 98, 255 },
                                             { 196, 128, 220, 255 } };
    return c[( ( i % BalloonColours ) + BalloonColours ) % BalloonColours];
}

void feastBalloon( MeshBuilder &mb, int colour, float length )
{
    const Color c = feastBalloonColour( colour );
    auto        profile = []( float u )
    {
        const float t = u * Pi, y = std::cos( t );
        return Vector2{ std::sin( t ) * ( 0.155f + 0.024f * y ), y * ( y > 0.0f ? 0.175f : 0.205f ) };
    };
    turned( mb, { 0.0f, length, 0.0f }, 0.0f, 20, 14, profile,
            [c]( float phi, float u )
            {
                // a soft light high on one side, a little darker below
                const float dx = ( phi - 0.36f ) * 6.2832f, dy = ( u - 0.27f ) * 3.6f,
                            hi = std::exp( -( dx * dx + dy * dy ) * 5.5f );
                return mixColor( scaleColor( c, 1.06f - 0.22f * u ), { 255, 255, 255, 255 }, 0.75f * hi );
            } );
    mb.frustum( { 0.0f, length - 0.235f, 0.0f }, 0.035f, 0.024f, 0.006f, 8, scaleColor( c, 0.8f ),
                scaleColor( c, 0.85f ), true );
    // the string, a little wavy
    Vector3   last{};
    const int n = 7;
    for ( int i = 1; i <= n; ++i )
    {
        const float   t = static_cast<float>( i ) / n;
        const Vector3 p = { 0.02f * std::sin( t * 9.0f + colour ) * ( 1.0f - t ), ( length - 0.23f ) * t,
                            0.015f * std::cos( t * 8.0f + colour ) * ( 1.0f - t ) };
        mb.tube( last, p, 0.004f, 4, { 232, 226, 214, 255 } );
        last = p;
    }
}

void feastCake( MeshBuilder &soft, MeshBuilder &thin, Vector3 at, std::vector<Vector3> &flames )
{
    const Color china = { 244, 240, 232, 255 }, sponge = { 236, 186, 120, 255 }, icing = { 255, 244, 238, 255 },
                pink = { 250, 168, 190, 255 };
    // the stand
    thin.frustum( at, 0.02f, 0.1f, 0.03f, 18, china, china, true );
    thin.frustum( at + Vector3{ 0.0f, 0.02f, 0.0f }, 0.06f, 0.024f, 0.03f, 12, china, china, false );
    thin.frustum( at + Vector3{ 0.0f, 0.08f, 0.0f }, 0.014f, 0.19f, 0.21f, 28, scaleColor( china, 0.94f ), china,
                  true );
    const float base = 0.094f;
    Sculpt      s;
    auto        tier = [&]( float y, float r, float h, Color side, Color top )
    {
        // a round tier built of a ring of soft boxes would show edges: layered ellipsoids flattened by a box cut keep it round
        s = Sculpt{};
        for ( int i = 0; i < 24; ++i )
        {
            const float a = 2.0f * Pi * i / 24.0f;
            s.cone( { std::sin( a ) * ( r - 0.03f ), y + 0.03f, std::cos( a ) * ( r - 0.03f ) },
                    { std::sin( a ) * ( r - 0.03f ), y + h - 0.03f, std::cos( a ) * ( r - 0.03f ) }, 0.03f, 0.03f, side,
                    0.02f );
        }
        s.box( { 0.0f, y + h * 0.5f, 0.0f }, { r * 0.68f, h * 0.5f, r * 0.68f }, 0.01f, side );
        s.ellipsoid( { 0.0f, y + h * 0.985f, 0.0f }, { r * 0.93f, 0.016f, r * 0.93f }, top, 0.012f );
        s.paint( { 0.0f, y + h, 0.0f }, { r * 1.3f, h * 0.22f, r * 1.3f }, top, 0.12f );
        for ( int i = 0; i < 12; ++i )   // the icing runs down in drops, long and short
        {
            const float a = 2.0f * Pi * i / 12.0f, d = ( i % 3 == 0 ? 0.6f : i % 3 == 1 ? 0.38f : 0.48f ) * h;
            s.cone( { std::sin( a ) * r, y + h - 0.02f, std::cos( a ) * r },
                    { std::sin( a ) * ( r + 0.003f ), y + h - d, std::cos( a ) * ( r + 0.003f ) }, 0.014f, 0.013f, top,
                    0.008f );
        }
        s.build( soft, 54, at );
    };
    tier( base, 0.165f, 0.105f, sponge, icing );
    tier( base + 0.105f, 0.105f, 0.09f, pink, icing );
    for ( int i = 0; i < 8; ++i )   // strawberries round the lower tier
    {
        const float   a = 2.0f * Pi * ( i + 0.5f ) / 8.0f;
        const Vector3 p = at + Vector3{ std::sin( a ) * 0.136f, base + 0.122f, std::cos( a ) * 0.136f };
        blob( soft, p, { 0.018f, 0.021f, 0.018f }, { 232, 54, 60, 255 }, { 190, 34, 46, 255 }, 10, 7 );
        blob( soft, p + Vector3{ 0.0f, 0.019f, 0.0f }, { 0.012f, 0.004f, 0.012f }, { 92, 170, 72, 255 },
              { 80, 150, 62, 255 }, 7, 4 );
    }
    for ( int i = 0; i < 6; ++i )   // the candles, each in another colour
    {
        const float   a = 2.0f * Pi * i / 6.0f + 0.3f, r = 0.066f;
        const Vector3 foot = at + Vector3{ std::sin( a ) * r, base + 0.2f, std::cos( a ) * r },
                      top = foot + Vector3{ 0.0f, 0.075f, 0.0f };
        thin.tube( foot, top, 0.0068f, 7, feastBalloonColour( i ) );
        blob( thin, top, { 0.0068f, 0.003f, 0.0068f }, icing, icing, 7, 3 );
        thin.tube( top, top + Vector3{ 0.0f, 0.009f, 0.0f }, 0.0013f, 3, Ink );
        flames.push_back( top + Vector3{ 0.0f, 0.017f, 0.0f } );
    }
}

void feastPartyHat( MeshBuilder &mb, Vector3 at, float radius, float height, int colour )
{
    const Color a = feastBalloonColour( colour ), b = Cream;
    turned(
        mb, at, 0.0f, 24, 14,
        [=]( float u ) { return Vector2{ radius * ( 0.03f + 0.97f * u ), height * ( 1.0f - u ) }; },
        [=]( float phi, float u )
        {
            if ( u > 0.93f ) return Gold;
            return frac( phi * 3.0f + u * 1.6f ) < 0.5f ? a : b;   // stripes winding up
        } );
    blob( mb, at + Vector3{ 0.0f, height, 0.0f }, { radius * 0.3f, radius * 0.3f, radius * 0.3f }, Gold,
          scaleColor( Gold, 0.8f ), 10, 7 );
}

void feastFlags( MeshBuilder &thin, Vector3 a, Vector3 b, float sag, float size )
{
    const float   len = Vector3Distance( a, b );
    const int     n = std::max( 2, static_cast<int>( len / ( size * 1.15f ) ) );
    const Vector3 along = Vector3Normalize( { b.x - a.x, 0.0f, b.z - a.z } );
    auto          point = [&]( float t )
    {
        Vector3     p = Vector3Lerp( a, b, t );
        const float k = 2.0f * t - 1.0f;
        p.y -= sag * ( 1.0f - k * k );
        return p;
    };
    for ( int i = 0; i < n; ++i )
    {
        const Vector3 p = point( static_cast<float>( i ) / n ), q = point( static_cast<float>( i + 1 ) / n ),
                      c = ( p + q ) * 0.5f;
        thin.tube( p, q, 0.007f, 4, { 214, 206, 192, 255 } );
        const Color col = feastBalloonColour( i );
        Vector3     last = c - along * ( size * 0.45f );
        for ( int j = 1; j <= 8; ++j )   // half discs
        {
            const float   w = Pi * j / 8.0f;
            const Vector3 e =
                c + along * ( -std::cos( w ) * size * 0.45f ) - Vector3{ 0.0f, std::sin( w ) * size * 0.85f, 0.0f };
            cloth( thin, c, last, e, j % 2 && i % 2 ? mixColor( col, Cream, 0.18f ) : col );
            last = e;
        }
    }
}

}   // namespace evergreen
