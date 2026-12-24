/**
 * @file Foliage.cpp
 * @brief The trees of leaf clusters: every form near, far, for the shadow map, in leaf and bare.
 * @author Rene Weller
 */
#include "Foliage.h"

#include "FoliageTiles.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

namespace evergreen
{

namespace
{

/// What uv2.x says about a vertex that is no card (FoliageShaders.h).
constexpr float KindBark = 9.0f, KindCore = 10.0f, KindBough = 11.0f;

/// What a normal's z says about a card of the shadow map that is a whole crown: turned as it likes, or upright (bare).
constexpr float CrownTurned = -2.0f, CrownUpright = -3.0f;

/// The vine row's meshes hang below their origin (the instance puts them on the ground): the wind leaves them still.
constexpr float VineTop = 1.75f, VineSeg = 3.2f;

/** @brief A round (or flat, or tall) body the clusters lie on: for their light and their colours. */
struct RoundS
{
    Vector3 m_at{};            ///< its middle
    float   m_r = 0.3f;        ///< its radius
    float   m_squash = 1.0f;   ///< its height to its width
};

/** @brief A tree's parts as they are put together. */
class Grower
{
public:
    /**
     * @brief Starts a tree.
     * @param[in,out] mb      where its triangles go
     * @param[in]     spec    the tree
     * @param[in]     detail  how finely
     */
    Grower( MeshBuilder &mb, const FoliageSpecS &spec, FoliageDetailE detail )
        : m_mb( mb ), m_spec( spec ), m_detail( detail ), m_rng( spec.m_seed * 977u + 13u )
    {
    }

    /** @brief Builds it. */
    void grow()
    {
        switch ( m_spec.m_kind )
        {
        case FoliageE::BROAD: broad(); break;
        case FoliageE::BIRCH: birch(); break;
        case FoliageE::FIR: fir(); break;
        case FoliageE::BUSH: bush(); break;
        case FoliageE::SCOTS: scots(); break;
        case FoliageE::SEAPINE: seaPine(); break;
        case FoliageE::POPLAR: poplar(); break;
        case FoliageE::WILLOW: willow(); break;
        case FoliageE::JUNIPER: juniper(); break;
        case FoliageE::HEDGE: hedge(); break;
        case FoliageE::VINE: vine(); break;
        }
    }

private:
    MeshBuilder        &m_mb;
    const FoliageSpecS &m_spec;
    FoliageDetailE      m_detail;
    Rng                 m_rng;

    /** @return a place in a tile: u, v from 0 to 1 */
    static Vector2 inTile( int tile, float u, float v )
    {
        const float s = 1.0f / LeafTilesAcross, h = 1.0f / LeafTilesDown,
                    e = 0.004f;   // a hair inside: the neighbours stay out of the picture
        return { ( tile % LeafTilesAcross + e + u * ( 1.0f - 2.0f * e ) ) * s,
                 ( tile / LeafTilesAcross + e + v * ( 1.0f - 2.0f * e ) ) * h };
    }

    /** @return the leaves' colour at a height of the crown (0 its foot .. 1 its top), a little different every time */
    Color leafColor( float t, float occ )
    {
        Color       c = mixColor( m_spec.m_lo, m_spec.m_hi,
                                  clampf( 0.12f + 0.72f * t + m_rng.range( -0.09f, 0.09f ), 0.0f, 1.0f ) );
        const float k = m_rng.range( 0.94f, 1.06f );
        c = scaleColor( c, k );
        c.a = static_cast<unsigned char>( 255.0f * clampf( occ, 0.0f, 1.0f ) );
        return c;
    }

    /**
     * @brief A leaf cluster.
     * @param[in] at    its middle
     * @param[in] n     its normal (the crown's round shape)
     * @param[in] half  half its width
     * @param[in] c     its colour
     * @param[in] tile  its picture
     * @param[in] turn  turned in its plane (rad)
     * @param[in] tall  its height to its width
     */
    void card( Vector3 at, Vector3 n, float half, Color c, int tile, float turn, float tall = 1.0f )
    {
        const float ca = std::cos( turn ) * half, sa = std::sin( turn ) * half;
        const bool  flip = m_rng.uniform() < 0.5f;
        auto        v = [&]( float x, float y )
        {
            m_mb.vertex2( at, n, c, inTile( tile, flip ? 0.5f - 0.5f * x : 0.5f + 0.5f * x, 0.5f + 0.5f * y ),
                          { x * ca - y * tall * sa, x * sa + y * tall * ca } );
        };
        v( -1, -1 ), v( 1, -1 ), v( 1, 1 );
        v( -1, -1 ), v( 1, 1 ), v( -1, 1 );
    }

    /** @brief A plain round body (a crown's dark core): smooth normals, the leaves' colour in the shade. */
    void core( Vector3 c, float r, float squash, Color lo, Color hi, int rings, int segs )
    {
        const Vector2 uv = inTile( TILE_SOLID, 0.5f, 0.5f );
        auto          at = [&]( int i, int j )
        {
            const float   th = Pi * i / rings, ph = 2.0f * Pi * ( j % segs ) / segs + ( i % 2 ) * 0.4f;
            const Vector3 n = { std::sin( th ) * std::cos( ph ), std::cos( th ), std::sin( th ) * std::sin( ph ) };
            Color         k = mixColor( lo, hi, 0.5f + 0.5f * n.y );
            k.a = static_cast<unsigned char>( 40.0f + 50.0f * ( 0.5f + 0.5f * n.y ) );
            m_mb.vertex2( c + Vector3{ n.x * r, n.y * r * squash, n.z * r }, n, k, uv, { KindCore, 0.0f } );
        };
        for ( int i = 0; i < rings; ++i )
            for ( int j = 0; j < segs; ++j )
            {
                if ( i > 0 ) at( i, j ), at( i, j + 1 ), at( i + 1, j + 1 );
                if ( i + 1 < rings ) at( i, j ), at( i + 1, j + 1 ), at( i + 1, j );
            }
    }

    /** @brief A piece of trunk or limb with bark on it (from a to b; end: another colour at b). */
    void limb( Vector3 a, Vector3 b, float ra, float rb, int sides, Color c, int tile, float v0, float v1,
               float shadeA = 1.0f, float shadeB = 1.0f, Color end = BLANK )
    {
        const Vector3 d = Vector3Normalize( b - a );
        const Vector3 x = Vector3Normalize( std::fabs( d.y ) > 0.95f ? Vector3CrossProduct( d, { 0, 0, 1 } )
                                                                     : Vector3CrossProduct( d, { 0, 1, 0 } ) );
        const Vector3 z = Vector3CrossProduct( x, d );
        const Color   ca = scaleColor( c, shadeA ), cb = scaleColor( end.a > 0 ? end : c, shadeB );
        auto          v = [&]( int k, bool far )
        {
            const float   t = 2.0f * Pi * k / sides;
            const Vector3 n = x * std::cos( t ) + z * std::sin( t );
            Color         col = far ? cb : ca;
            col.a = static_cast<unsigned char>( 255.0f * clampf( far ? shadeB : shadeA, 0.0f, 1.0f ) );
            m_mb.vertex2( ( far ? b : a ) + n * ( far ? rb : ra ), n, col,
                          inTile( tile, static_cast<float>( k ) / sides, far ? v1 : v0 ), { KindBark, 0.0f } );
        };
        for ( int k = 0; k < sides; ++k )
        {
            v( k, false ), v( k + 1, true ), v( k + 1, false );
            v( k, false ), v( k, true ), v( k + 1, true );
        }
    }

    /** @brief The shadow map's trunk: three plain sides. */
    void pole( float top, float r )
    {
        limb( { 0, -0.01f, 0 }, { 0, top, 0 }, r * 1.1f, r * 0.7f, 3, WHITE, TILE_SOLID, 0.4f, 0.6f );
    }

    /** @brief A trunk with a flaring foot, a little dark at the ground, up to a height. */
    void trunk( float top, float r, float rTop, Color c, int tile )
    {
        const bool near = m_detail == FoliageDetailE::NEAR_VIEW;
        const int  sides = near ? 8 : 5;
        if ( near )
            limb( { 0, -0.01f, 0 }, { 0, 0.045f, 0 }, r * 1.75f, r * 1.08f, sides, c, tile, 0.0f, 0.1f, 0.55f, 0.95f );
        limb( { 0, near ? 0.045f : 0.0f, 0 }, { 0, top, 0 }, near ? r * 1.08f : r * 1.2f, rTop, sides, c, tile, 0.1f,
              1.0f, near ? 0.95f : 0.8f, 0.7f );
    }

    /**
     * @brief The shadow map's crown: one card, as large as the body looks from the sun, with a leafy rim and gaps.
     * @param[in] body  the crown
     * @param[in] tile  its picture (TILE_SHADE ..)
     */
    void crownShade( const RoundS &body, int tile )
    {
        const float   half = body.m_r / 0.94f;
        const Vector3 how = { half, half * body.m_squash, tile == TILE_SHADE_BARE ? CrownUpright : CrownTurned };
        auto          v = [&]( float x, float y )
        { m_mb.vertex2( body.m_at, how, WHITE, inTile( tile, 0.5f + 0.5f * x, 0.5f + 0.5f * y ), { x, y } ); };
        v( -1, -1 ), v( 1, -1 ), v( 1, 1 );
        v( -1, -1 ), v( 1, 1 ), v( -1, 1 );
    }

    /** @brief A box of one colour. */
    void box( Vector3 c, Vector3 half, Color lo, Color hi, float kind )
    {
        const Vector2 uv = inTile( TILE_SOLID, 0.5f, 0.5f );
        for ( int side = 0; side < 6; ++side )
        {
            const int   axis = side / 2;
            const float s = side % 2 ? 1.0f : -1.0f;
            auto        v = [&]( float a, float b )
            {
                const float   k[3] = { a, b, s };
                const Vector3 d = axis == 0   ? Vector3{ k[2], k[0], k[1] }
                                  : axis == 1 ? Vector3{ k[0], k[2], k[1] }
                                              : Vector3{ k[0], k[1], k[2] };
                const Vector3 n = axis == 0 ? Vector3{ s, 0, 0 } : axis == 1 ? Vector3{ 0, s, 0 } : Vector3{ 0, 0, s };
                m_mb.vertex2( c + Vector3{ d.x * half.x, d.y * half.y, d.z * half.z }, n, d.y > 0.0f ? hi : lo, uv,
                              { kind, 0.0f } );
            };
            const bool turn = ( s > 0.0f ) == ( axis != 1 );
            auto       corner = [&]( int i ) { v( i == 1 || i == 2 ? 1.0f : -1.0f, i >= 2 ? 1.0f : -1.0f ); };
            for ( int i : { 0, 1, 2, 0, 2, 3 } ) corner( turn ? i : ( 4 - i ) % 4 );
        }
    }

    /**
     * @brief A bare crown: limbs from the trunk's top to the crown's shape, forking, snow along them, fans of twigs at
     *        their ends.
     * @param[in] body   the crown
     * @param[in] top    where the limbs start
     * @param[in] limbs  how many
     * @param[in] bark   their colour
     */
    void bareCrown( const RoundS &body, float top, int limbs, Color bark )
    {
        const bool  near = m_detail == FoliageDetailE::NEAR_VIEW;
        const float R = body.m_r, sq = body.m_squash, thick = m_spec.m_kind == FoliageE::BIRCH ? 0.7f : 1.0f;
        const auto  twig = [&]( Vector3 at, float half )
        {
            const float   t = clampf( ( at.y - ( body.m_at.y - R * sq ) ) / ( 2.0f * R * sq ), 0.0f, 1.0f );
            const Vector3 n = Vector3Normalize(
                Vector3{ at.x - body.m_at.x, ( at.y - body.m_at.y ) / sq + 0.25f * R, at.z - body.m_at.z } );
            Color c =
                mixColor( m_spec.m_twigLo, m_spec.m_twigHi, clampf( t + m_rng.range( -0.15f, 0.15f ), 0.0f, 1.0f ) );
            c.a = 215;
            card( at + Vector3{ 0.0f, half * 0.75f, 0.0f }, n, half, c, TILE_TWIGS + m_rng.below( 2 ),
                  m_rng.range( -0.45f, 0.45f ) );
        };
        for ( int k = 0; k < limbs; ++k )
        {
            const float   a = 2.0f * Pi * k / limbs + m_rng.range( -0.3f, 0.3f ),
                          rise = ( k * 2 % limbs + m_rng.range( 0.3f, 0.7f ) ) / limbs;
            const Vector3 dir =
                Vector3Normalize( { std::cos( a ) * ( 1.0f - rise * 0.75f ), ( rise * 1.3f - 0.12f ) * 1.1f,
                                    std::sin( a ) * ( 1.0f - rise * 0.75f ) } );
            const Vector3 from = { body.m_at.x * 0.5f, top + m_rng.range( -0.06f, 0.03f ), body.m_at.z * 0.5f };
            const Vector3 end = body.m_at + Vector3{ dir.x * R * 0.66f, dir.y * R * sq * 0.60f, dir.z * R * 0.66f };
            const float   r0 = ( near ? 0.0125f : 0.014f ) * thick;
            limb( from, end, r0, r0 * 0.55f, near ? 5 : 3, bark, TILE_BARK, 0.2f, 0.7f, 0.9f, 0.85f );
            twig( end, R * ( near ? 0.42f : 0.62f ) );
            if ( !near ) continue;
            limb( from + Vector3{ 0, r0 * 0.7f, 0 }, end + Vector3{ 0, r0 * 0.5f, 0 }, r0 * 0.62f, r0 * 0.4f, 4,
                  m_spec.m_snow, TILE_SOLID, 0.4f, 0.6f );
            for ( int f = 0; f < 2; ++f )
            {
                const Vector3 at = Vector3Lerp( from, end, m_rng.range( 0.45f, 0.8f ) );
                const float   b = a + ( f == 0 ? -1.0f : 1.0f ) * m_rng.range( 0.4f, 1.0f );
                const Vector3 tip = at + Vector3{ std::cos( b ) * R * 0.38f, m_rng.range( 0.05f, 0.28f ) * R * sq,
                                                  std::sin( b ) * R * 0.38f };
                limb( at, tip, r0 * 0.55f, r0 * 0.3f, 4, bark, TILE_BARK, 0.2f, 0.6f, 0.85f, 0.85f );
                twig( tip, R * 0.36f );
            }
        }
    }

    /**
     * @brief A column of sprays (poplar, juniper): tiers of them round a dark heart.
     * @param[in] body    the column
     * @param[in] tiers   how many
     * @param[in] around  sprays in each
     * @param[in] foot    its radius at the foot
     * @param[in] top     ... at the top (narrowing evenly, as crownReach() has it)
     */
    void column( const RoundS &body, int tiers, int around, float foot, float top )
    {
        const float half = body.m_r * body.m_squash;
        for ( int k = 0; k < tiers; ++k )
        {
            const float f = ( k + 0.35f ) / tiers, y0 = body.m_at.y - half + 2.0f * half * f * 0.86f;
            const float wide = lerpf( foot, top, f );
            const float turn = m_rng.range( 0.0f, 6.28f ), size = half / tiers * 1.75f;
            for ( int j = 0; j < around; ++j )
            {
                const float   a = turn + 2.0f * Pi * ( j + m_rng.range( -0.2f, 0.2f ) ) / around, r = wide * 0.42f,
                              y = y0 + m_rng.range( -0.3f, 0.3f ) * size;
                const Vector3 d = { std::cos( a ), 0.0f, std::sin( a ) };
                const float   w = std::max( wide * 0.78f, size * 0.45f );
                card( body.m_at + Vector3{ d.x * r, y - body.m_at.y + size * 0.45f, d.z * r },
                      Vector3Normalize( d + Vector3{ 0, 0.25f + 0.5f * f, 0 } ), w,
                      leafColor( f, 0.45f + 0.5f * f + m_rng.range( -0.1f, 0.1f ) ), TILE_SPRAY + m_rng.below( 2 ),
                      m_rng.range( -0.12f, 0.12f ), size / w );
            }
        }
        // Its tip: two slim sprays, one a little lower.
        for ( int k = 0; k < 2; ++k )
            card( body.m_at + Vector3{ 0.006f * ( k * 2 - 1 ), half * ( 0.99f - 0.13f * k ) - top * 0.9f, 0.0f },
                  Vector3Normalize( Vector3{ 0.3f * ( k * 2 - 1 ), 1.0f, 0.2f } ), top * 0.72f, leafColor( 1.0f, 1.0f ),
                  TILE_SPRAY + k, 0.1f * ( k * 2 - 1 ), 2.1f );
    }

    /**
     * @brief A heap of clusters, part of a crown.
     * @param[in] c      its middle
     * @param[in] r      its radius
     * @param[in] count  how many clusters
     * @param[in] size   half a cluster's width, in radii of the heap
     */
    void heap( Vector3 c, float r, int count, float size )
    {
        const bool blossom = m_spec.m_blossom;
        heapOn( { m_spec.m_crown, m_spec.m_radius, m_spec.m_squash }, c, r, count, size,
                blossom ? TILE_BLOSSOM : TILE_BROAD, blossom ? 2 : 4 );
    }

    /**
     * @brief A heap of clusters on any body.
     * @param[in] body   the crown it belongs to
     * @param[in] c      its middle
     * @param[in] r      its radius
     * @param[in] count  how many clusters
     * @param[in] size   half a cluster's width, in radii of the heap
     * @param[in] tile   the first of its pictures
     * @param[in] tiles  how many there are
     * @param[in] tall   a cluster's height to its width
     * @param[in] lean   how far a cluster may be turned (rad)
     */
    void heapOn( const RoundS &body, Vector3 c, float r, int count, float size, int tile, int tiles, float tall = 1.0f,
                 float lean = 3.14f )
    {
        const Vector3 crown = body.m_at;
        const float   R = body.m_r, sq = body.m_squash;
        const Vector3 away =
            Vector3Normalize( Vector3{ c.x - crown.x, ( c.y - crown.y ) / sq + 0.02f, c.z - crown.z } );
        // The directions: an even spiral over the ball, the ones that look into the crown left out.
        const int                              total = count * 8 / 5;
        const float                            turn = m_rng.range( 0.0f, 6.28f );
        std::vector<std::pair<float, Vector3>> dirs;
        for ( int i = 0; i < total; ++i )
        {
            const float y = 1.0f - 2.0f * ( i + 0.5f ) / total, s = std::sqrt( 1.0f - y * y ), a = turn + 2.39996f * i;
            const Vector3 d = { std::cos( a ) * s, y, std::sin( a ) * s };
            dirs.push_back( { -Vector3DotProduct( d, away ), d } );
        }
        std::sort( dirs.begin(), dirs.end(), []( const auto &p, const auto &q ) { return p.first < q.first; } );
        for ( int i = 0; i < count && i < static_cast<int>( dirs.size() ); ++i )
        {
            const Vector3 d = dirs[static_cast<size_t>( i )].second;
            const Vector3 at = c + Vector3{ d.x * r * 0.66f, d.y * r * 0.66f * sq, d.z * r * 0.66f };
            const Vector3 fromCrown =
                Vector3Normalize( Vector3{ at.x - crown.x, ( at.y - crown.y ) / sq + 0.01f, at.z - crown.z } );
            const Vector3 n = Vector3Normalize( d * 0.6f + fromCrown * 0.5f );
            const float   t = ( at.y - ( crown.y - R * sq ) ) / ( 2.0f * R * sq );
            const float   far = Vector3Length( Vector3{ at.x - crown.x, ( at.y - crown.y ) / sq, at.z - crown.z } ) / R;
            // Dark where heaps meet and on their undersides, open at their tops and at the crown's rim.
            const float occ =
                clampf( 0.18f + 0.55f * smooth01( ( far - 0.35f ) / 0.5f ) + 0.32f * d.y + 0.12f, 0.08f, 1.0f );
            card( at, n, r * size * m_rng.range( 0.9f, 1.1f ), leafColor( t, occ ), tile + m_rng.below( tiles ),
                  m_rng.range( -lean, lean ), tall );
        }
    }

    /** @brief A broadleaf. */
    void broad()
    {
        const Vector3 c = m_spec.m_crown;
        const float   R = m_spec.m_radius, sq = m_spec.m_squash;
        const bool    near = m_detail == FoliageDetailE::NEAR_VIEW, shadow = m_detail == FoliageDetailE::SHADOW;
        const Color   dark = scaleColor( mixColor( m_spec.m_lo, m_spec.m_hi, 0.10f ), 0.74f ),
                      dim = scaleColor( mixColor( m_spec.m_lo, m_spec.m_hi, 0.30f ), 0.88f );
        if ( shadow )
        {
            pole( m_spec.m_low ? 0.4f : 0.5f, 0.034f );
            crownShade( { c, R, sq },
                        m_spec.m_bare ? TILE_SHADE_BARE : TILE_SHADE + static_cast<int>( m_spec.m_seed % 2 ) );
            return;
        }
        if ( m_spec.m_low )
            trunk( 0.37f, 0.042f, 0.03f, m_spec.m_bark, TILE_BARK );
        else
            trunk( m_spec.m_bare ? 0.5f : c.y - R * sq * 0.55f + 0.08f, 0.036f, 0.022f, m_spec.m_bark, TILE_BARK );
        if ( m_spec.m_bare )
        {
            bareCrown( { c, R, sq }, m_spec.m_low ? 0.35f : 0.46f, near ? 8 : 6, m_spec.m_bark );
            return;
        }
        for ( int k = 0; k < ( m_spec.m_low ? 4 : 3 ); ++k )
        {
            const float a = ( m_spec.m_low ? 1.57f : 2.1f ) * k + m_rng.range( 0.0f, 0.8f ),
                        out = m_spec.m_low ? 0.21f : 0.13f;
            if ( near )
                limb( { 0, m_spec.m_low ? 0.33f : 0.3f + 0.03f * k, 0 },
                      { c.x + std::cos( a ) * out, 0.52f, std::sin( a ) * out }, 0.014f, 0.007f, 5, m_spec.m_bark,
                      TILE_BARK, 0.2f, 0.6f, 0.8f, 0.4f );
        }
        // The heaps: a ring round the crown, a few on top; the far version has the same ones, so its shape stays.
        struct HeapS
        {
            Vector3 m_at;
            float   m_r;
        };
        std::vector<HeapS> heaps;
        const int          ring = m_spec.m_heaps;
        for ( int k = 0; k < ring; ++k )
        {
            const float a = 2.0f * Pi * k / ring + m_rng.range( -0.22f, 0.22f );
            const float y = ( k % 2 == 0 ? -0.22f : 0.14f ) + m_rng.range( -0.1f, 0.1f );
            heaps.push_back( { c + Vector3{ std::cos( a ) * R * 0.55f, y * R * sq, std::sin( a ) * R * 0.55f },
                               R * m_rng.range( 0.45f, 0.54f ) } );
        }
        for ( int k = 0; k < 3; ++k )
        {
            const float a = 2.0f * Pi * k / 3 + m_rng.range( 0.0f, 1.0f ), o = 0.27f;
            heaps.push_back( { c + Vector3{ std::cos( a ) * R * o, R * sq * 0.55f, std::sin( a ) * R * o },
                               R * m_rng.range( 0.43f, 0.5f ) } );
        }
        // Far away it shows between fewer clusters: the leaves' colour, not their shade. (Blossom is pale to its heart.)
        const float deep = m_spec.m_blossom ? 1.35f : 1.0f;
        if ( near )
            core( c, R * 0.62f, sq, scaleColor( dark, deep ), scaleColor( dim, deep ), 5, 8 );
        else
            core( c, R * 0.72f, sq, scaleColor( dark, 1.3f * std::sqrt( deep ) ), scaleColor( dim, 1.25f ), 4, 7 );
        if ( near )
            for ( const HeapS &h : heaps )
                core( h.m_at, h.m_r * 0.68f, sq, scaleColor( dark, deep ), scaleColor( dim, deep ), 4, 6 );
        for ( const HeapS &h : heaps ) heap( h.m_at, h.m_r, near ? 9 : 4, near ? 0.56f : 0.76f );
        // Where no heap covers the heart, a cluster of its own: no dark holes in the crown.
        for ( int k = 0; k < 40; ++k )
        {
            const float   y = 0.9f - 1.6f * ( k + 0.5f ) / 40.0f, a = 2.39996f * k, r = std::sqrt( 1.0f - y * y );
            const Vector3 n = { std::cos( a ) * r, y, std::sin( a ) * r };
            const Vector3 p = c + Vector3{ n.x * R * 0.68f, n.y * R * sq * 0.68f, n.z * R * 0.68f };
            float         bare = 1e9f;
            for ( const HeapS &h : heaps )
                bare = std::min( bare,
                                 Vector3Length( { p.x - h.m_at.x, ( p.y - h.m_at.y ) / sq, p.z - h.m_at.z } ) / h.m_r );
            if ( bare < 0.86f ) continue;
            heaps.push_back( { p, R * 0.26f } );
            card( p, n, R * ( near ? 0.29f : 0.34f ), leafColor( 0.5f + 0.4f * y, 0.62f + 0.3f * y ),
                  m_spec.m_blossom ? TILE_BLOSSOM + k % 2 : TILE_BROAD + k % 4, m_rng.range( 0.0f, 6.28f ) );
        }
        if ( !m_spec.m_berries || !near ) return;
        for ( int k = 0; k < 36; ++k )
        {
            const float a = m_rng.range( 0.0f, 6.28f ), e = m_rng.range( -0.5f, 0.9f );
            core( c + Vector3{ std::cos( a ) * std::cos( e ), std::sin( e ), std::sin( a ) * std::cos( e ) } *
                          ( R * 1.02f ),
                  0.0115f, 1.0f, { 196, 30, 34, 255 }, { 232, 60, 56, 255 }, 2, 4 );
        }
    }

    /** @brief A birch: a white trunk that shows through, hanging twigs of small leaves. */
    void birch()
    {
        const Vector3 c = m_spec.m_crown;
        const bool    near = m_detail == FoliageDetailE::NEAR_VIEW, shadow = m_detail == FoliageDetailE::SHADOW;
        const Color   white = { 255, 246, 228, 255 }, black = { 58, 52, 50, 255 };
        const int     sides = near ? 8 : 5;
        if ( shadow )
        {
            pole( 0.55f, 0.021f );
            crownShade( { { c.x, 0.67f, c.z }, m_spec.m_radius * 0.8f, 1.35f },
                        m_spec.m_bare ? TILE_SHADE_BARE : TILE_SHADE_AIRY );
            return;
        }
        // The dark rings: built, not painted, so they stay clear from far away.
        auto ring = [&]( float y, float half )
        {
            const float t = ( y - 0.05f ) / 0.45f, r = lerpf( 0.021f, 0.015f, t ) * 1.05f;
            limb( { 0.008f * t, y - half, 0 }, { 0.008f * t, y + half, 0 }, r, r, sides, black, TILE_BIRCH_BARK, 0.0f,
                  0.1f, 1.0f, 1.0f );
        };
        ring( 0.10f, 0.0035f ), ring( 0.185f, 0.0030f ), ring( 0.255f, 0.0040f ), ring( 0.35f, 0.0030f );
        limb( { 0, -0.01f, 0 }, { 0, 0.05f, 0 }, 0.030f, 0.021f, sides, { 150, 142, 130, 255 }, TILE_BIRCH_BARK, 0.0f,
              0.1f, 0.7f, 1.0f );
        limb( { 0, 0.05f, 0 }, { 0.008f, 0.5f, 0.0f }, 0.021f, 0.015f, sides, white, TILE_BIRCH_BARK, 0.05f, 0.75f,
              1.0f, 0.95f );
        limb( { 0.008f, 0.5f, 0.0f }, { 0, 0.9f, 0 }, 0.015f, 0.004f, near ? 6 : 4, white, TILE_BIRCH_BARK, 0.2f, 0.9f,
              0.95f, 0.7f );
        if ( m_spec.m_bare )
        {
            bareCrown( { { c.x, 0.68f, c.z }, m_spec.m_radius * 0.75f, 1.4f }, 0.5f, near ? 7 : 5,
                       { 206, 198, 188, 255 } );
            return;
        }
        const int levels = 6;
        for ( int l = 0; l < levels; ++l )
        {
            // A slender egg: widest below its middle, lower twigs hanging further out.
            const float f = ( l + 0.5f ) / levels, y = 0.42f + 0.52f * f;
            const float wide = m_spec.m_radius * std::sin( Pi * std::pow( 1.0f - f * 0.93f, 0.8f ) ) * 0.98f;
            const int   around = std::max(
                3, static_cast<int>( ( near ? 9.0f : 4.6f ) * ( 0.45f + 0.55f * wide / m_spec.m_radius ) + 0.5f ) );
            const float turn = m_rng.range( 0.0f, 6.28f );
            for ( int k = 0; k < around; ++k )
            {
                const float   a = turn + 2.0f * Pi * ( k + m_rng.range( -0.25f, 0.25f ) ) / around,
                              r = wide * m_rng.range( 0.6f, 0.78f );
                const Vector3 d = { std::cos( a ), 0.0f, std::sin( a ) };
                const Vector3 at = { c.x + d.x * r, y + m_rng.range( -0.03f, 0.03f ), c.z + d.z * r };
                if ( near && k % 2 == 0 && l < 5 )
                    limb( { 0, y - 0.03f, 0 }, at + Vector3{ 0, 0.05f, 0 }, 0.006f, 0.002f, 3, { 150, 140, 128, 255 },
                          TILE_BARK, 0.2f, 0.6f, 0.8f, 0.7f );
                const Vector3 n = Vector3Normalize( d * 0.8f + Vector3{ 0, ( f - 0.35f ) * 1.6f, 0 } );
                // The twigs hang: taller than wide, the lowest ones most.
                const float half = ( near ? 0.088f : 0.114f ) * ( 0.75f + 0.35f * wide / m_spec.m_radius ),
                            tall = 1.55f - 0.6f * f;
                card( at + Vector3{ 0, -0.3f * half * ( tall - 1.0f ), 0 }, n, half, leafColor( f, 0.55f + 0.45f * f ),
                      TILE_BIRCH + m_rng.below( 2 ), m_rng.range( -0.22f, 0.22f ), tall );
                if ( near && k % 2 == 1 )   // the inner twigs, in the shade
                    card( { c.x + d.x * r * 0.35f, at.y + 0.02f, c.z + d.z * r * 0.35f }, n, half * 0.9f,
                          leafColor( f * 0.6f, 0.25f ), TILE_BIRCH + m_rng.below( 2 ), m_rng.range( -0.3f, 0.3f ) );
            }
        }
        card( { 0, 0.92f, 0 }, { 0, 1, 0 }, 0.075f, leafColor( 1.0f, 1.0f ), TILE_BIRCH, 0.0f );
    }

    /**
     * @brief One bough of a fir: a strip from the trunk out and down, its tip lifted a little.
     * @param[in] a      its direction round the trunk (rad)
     * @param[in] y      the height of its tip's bow
     * @param[in] rise   how much higher it starts at the trunk
     * @param[in] r      how far it reaches
     * @param[in] wide   half its width
     * @param[in] t      0 the lowest tier .. 1 the top
     */
    void bough( float a, float y, float rise, float r, float wide, float t )
    {
        const Vector3 d = { std::cos( a ), 0.0f, std::sin( a ) }, s = { -d.z, 0.0f, d.x };
        const int     tile = TILE_FIR + m_rng.below( 2 );
        const int     rows = m_detail == FoliageDetailE::NEAR_VIEW ? 3 : 2;
        // Along the bough: how far out, how high, its light.
        const float  out3[4] = { 0.06f, 0.42f, 0.78f, 1.0f }, up3[4] = { 1.0f, 0.60f, 0.16f, 0.0f };
        const float  out2[3] = { 0.06f, 0.6f, 1.0f }, up2[3] = { 1.0f, 0.42f, 0.0f };
        const float *o = rows == 3 ? out3 : out2, *u = rows == 3 ? up3 : up2;
        const float  bow = 0.14f * wide;   // the sides hang lower than the middle: a roof, not a board
        auto         v = [&]( int row, float side )
        {
            const float   k = o[row];
            const Vector3 p = d * ( r * k ) + s * ( wide * side * ( 0.55f + 0.45f * k ) ) +
                              Vector3{ 0.0f, y + rise * u[row] - bow * std::fabs( side ), 0.0f };
            const Vector3 n =
                Vector3Normalize( d * ( 0.55f + 0.25f * k ) + s * ( 0.35f * side ) + Vector3{ 0.0f, 0.75f, 0.0f } );
            Color c = mixColor( m_spec.m_lo, m_spec.m_hi, clampf( 0.05f + 0.55f * k + 0.35f * t, 0.0f, 1.0f ) );
            c.a = static_cast<unsigned char>( 255.0f * clampf( 0.10f + 0.80f * k * k + 0.15f * t, 0.0f, 1.0f ) );
            m_mb.vertex2( p, n, c, inTile( tile, 0.5f + 0.5f * side, k ), { KindBough, 0.0f } );
        };
        for ( int i = 0; i < rows; ++i )
        {
            v( i, -1.0f ), v( i + 1, 1.0f ), v( i + 1, -1.0f );
            v( i, -1.0f ), v( i, 1.0f ), v( i + 1, 1.0f );
        }
    }

    /** @brief The shadow map's fir: plain cones with a ragged rim (no holes: its program needs no picture). */
    void firShade()
    {
        const int     tiers = 7;
        const float   tipTier = static_cast<float>( m_spec.m_heaps - 1 ) / m_spec.m_heaps,
                      tip = 0.13f + 0.7f * tipTier + 0.27f - 0.09f * tipTier;
        const Vector2 uv = inTile( TILE_SOLID, 0.5f, 0.5f );
        pole( 0.2f, 0.024f );
        for ( int k = 0; k < tiers; ++k )
        {
            const int   spokes = k < 3 ? 7 : 5;
            const float f = static_cast<float>( k ) / tiers, y0 = 0.10f + f * 0.82f,
                        r = m_spec.m_radius * ( 1.0f - f * 0.95f );
            const float top = k == tiers - 1 ? tip : y0 + 0.24f - 0.06f * f, turn = m_rng.range( 0.0f, 6.28f );
            auto        rim = [&]( int i )
            {
                const float a = turn + Pi * i / spokes, out = i % 2 == 0 ? r * 1.05f : r * 0.66f;
                return Vector3{ std::cos( a ) * out, y0 + ( i % 2 == 0 ? 0.0f : 0.03f ), std::sin( a ) * out };
            };
            for ( int i = 0; i < 2 * spokes; ++i )
                for ( const Vector3 &p : { Vector3{ 0.0f, top, 0.0f }, rim( i + 1 ), rim( i ) } )
                    m_mb.vertex2( p, { 0, 1, 0 }, WHITE, uv, { KindBark, 0.0f } );
        }
    }

    /** @brief A fir: tiers of drooping boughs round a dark cone (the tiers' places are the plain conifer's). */
    void fir()
    {
        if ( m_detail == FoliageDetailE::SHADOW )
        {
            firShade();
            return;
        }
        const bool  near = m_detail == FoliageDetailE::NEAR_VIEW;
        const int   tiers = m_spec.m_heaps;
        const float tipTier = static_cast<float>( m_spec.m_heaps - 1 ) / m_spec.m_heaps,
                    tip = 0.13f + 0.7f * tipTier + 0.27f - 0.09f * tipTier;   // XmasProps.h coniferTip()
        trunk( 0.3f, 0.028f, 0.02f, m_spec.m_bark, TILE_BARK );
        const Color dark = scaleColor( m_spec.m_lo, 0.5f ), dim = scaleColor( m_spec.m_lo, 0.7f );
        // The dark heart: a cone under the boughs, so that no light shows between them.
        const Vector2 uv = inTile( TILE_SOLID, 0.5f, 0.5f );
        const int     sides = near ? 8 : 6;
        for ( int k = 0; k < sides; ++k )
        {
            auto v = [&]( int j, bool top )
            {
                const float   a = 2.0f * Pi * j / sides;
                const Vector3 n = Vector3Normalize( { std::cos( a ), 0.35f, std::sin( a ) } );
                Color         c = top ? dim : dark;
                c.a = top ? 90 : 40;
                m_mb.vertex2( top ? Vector3{ 0.0f, tip - 0.05f, 0.0f } : Vector3{ n.x * 0.16f, 0.15f, n.z * 0.16f }, n,
                              c, uv, { KindCore, 0.0f } );
            };
            v( k, false ), v( k, true ), v( k + 1, false );
        }
        for ( int k = 0; k < tiers; ++k )
        {
            const float f = static_cast<float>( k ) / tiers;
            const float y0 = 0.125f + f * 0.70f, r = m_spec.m_radius * ( 1.0f - f * 0.80f );
            const float rise = 0.17f * ( 1.0f - 0.35f * f );
            const int   n = std::max( 5, ( near ? 10 : 7 ) - static_cast<int>( f * ( near ? 4.0f : 2.5f ) ) );
            const float turn = m_rng.range( 0.0f, 6.28f );
            for ( int i = 0; i < n; ++i )
            {
                const float reach = r * m_rng.range( 0.9f, 1.07f );
                bough( turn + 2.0f * Pi * ( i + m_rng.range( -0.18f, 0.18f ) ) / n, y0 - m_rng.range( 0.0f, 0.10f ) * r,
                       rise, reach, Pi * r / n * ( near ? 1.35f : 1.45f ), f );
            }
        }
        // The top: two upright pictures of the leader crossed.
        const float yb = tip - 0.17f, half = 0.06f;
        for ( int k = 0; k < 2; ++k )
        {
            const Vector3 s = k == 0 ? Vector3{ half, 0, 0 } : Vector3{ 0, 0, half };
            Color         c = mixColor( m_spec.m_lo, m_spec.m_hi, 0.75f );
            c.a = 150;
            auto v = [&]( float x, float y )
            {
                m_mb.vertex2( s * x + Vector3{ 0, lerpf( yb, tip, y ), 0 },
                              Vector3Normalize( Vector3{ 0, 1, 0 } + s * ( x * 8.0f ) ), c,
                              inTile( TILE_FIR_TOP, 0.5f + 0.5f * x, y ), { KindBough - 0.8f, 0.0f } );
            };
            v( -1, 0 ), v( 1, 0 ), v( 1, 1 );
            v( -1, 0 ), v( 1, 1 ), v( -1, 1 );
        }
    }

    /** @brief A bush. */
    void bush()
    {
        const Vector3 c = m_spec.m_crown;
        const float   R = m_spec.m_radius;
        const bool    near = m_detail == FoliageDetailE::NEAR_VIEW;
        const Color   dark = scaleColor( m_spec.m_lo, 0.6f ),
                      dim = scaleColor( mixColor( m_spec.m_lo, m_spec.m_hi, 0.3f ), 0.8f );
        if ( m_detail == FoliageDetailE::SHADOW )
        {
            crownShade( { c, R * 0.95f, 0.95f }, TILE_SHADE );
            return;
        }
        core( c, R * 0.72f, 0.9f, dark, dim, 4, 7 );
        const int n = near ? 5 : 3;
        heap( c + Vector3{ 0, R * 0.35f, 0 }, R * 0.62f, near ? 6 : 4, near ? 0.6f : 0.8f );
        for ( int k = 0; k < n; ++k )
        {
            const float a = 2.0f * Pi * k / n + m_rng.range( -0.3f, 0.3f );
            heap( c + Vector3{ std::cos( a ) * R * 0.5f, m_rng.range( -0.28f, 0.05f ) * R, std::sin( a ) * R * 0.5f },
                  R * m_rng.range( 0.5f, 0.58f ), near ? 6 : 4, near ? 0.6f : 0.8f );
        }
    }

    /** @brief The dark side of the leaves' colours: what shows between the clusters. */
    std::pair<Color, Color> heart() const
    {
        const bool near = m_detail == FoliageDetailE::NEAR_VIEW;
        return { scaleColor( mixColor( m_spec.m_lo, m_spec.m_hi, 0.10f ), near ? 0.62f : 0.8f ),
                 scaleColor( mixColor( m_spec.m_lo, m_spec.m_hi, 0.30f ), near ? 0.8f : 1.0f ) };
    }

    /** @brief A flat cushion of needles, part of a pine's crown. */
    void cushion( const RoundS &crown, Vector3 at, float r, float squash )
    {
        const bool near = m_detail == FoliageDetailE::NEAR_VIEW;
        const auto [dark, dim] = heart();
        // The heart sits high: from below needles are seen, not a bowl.
        core( at + Vector3{ 0.0f, 0.16f * r * squash, 0.0f }, r * 0.64f, squash * 0.78f, scaleColor( dark, 1.15f ), dim,
              near ? 4 : 3, near ? 7 : 5 );
        RoundS body = crown;
        body.m_squash = squash;
        const int count = near ? 9 : 5;
        for ( int k = 0; k < count; ++k )
        {
            const float   a = 2.39996f * k + m_rng.range( -0.3f, 0.3f ), out = std::sqrt( ( k + 0.4f ) / count );
            const Vector3 d = { std::cos( a ) * out, std::sqrt( std::max( 0.0f, 1.0f - out * out ) ),
                                std::sin( a ) * out };
            const Vector3 p = at + Vector3{ d.x * r * 0.70f, ( d.y * 0.62f - 0.10f ) * r * squash, d.z * r * 0.70f };
            const float   up =
                clampf( ( p.y - ( crown.m_at.y - crown.m_r * crown.m_squash ) ) / ( 2.0f * crown.m_r * crown.m_squash ),
                        0.0f, 1.0f );
            card( p, Vector3Normalize( Vector3{ d.x, d.y * 0.9f + 0.35f, d.z } ),
                  r * ( near ? 0.52f : 0.68f ) * m_rng.range( 0.9f, 1.1f ),
                  leafColor( 0.25f + 0.75f * up, 0.45f + 0.5f * d.y ), TILE_NEEDLES + m_rng.below( 2 ),
                  m_rng.range( -0.5f, 0.5f ), 0.42f + 0.62f * squash );
        }
        // The rim's hanging needles.
        for ( int k = 0; k < ( near ? 5 : 0 ); ++k )
        {
            const float   a = 1.2566f * k + m_rng.range( -0.4f, 0.4f );
            const Vector3 d = { std::cos( a ), 0.0f, std::sin( a ) };
            card( at + Vector3{ d.x * r * 0.5f, -0.38f * r * squash, d.z * r * 0.5f },
                  Vector3Normalize( d + Vector3{ 0.0f, -0.35f, 0.0f } ), r * 0.46f, leafColor( 0.1f, 0.42f ),
                  TILE_NEEDLES + m_rng.below( 2 ), m_rng.range( -0.4f, 0.4f ), 0.42f + 0.5f * squash );
        }
    }

    /** @brief A Scots pine: grey-brown below, orange-red above, a few bare limbs, a flat, umbrella-like crown. */
    void scots()
    {
        const bool    near = m_detail == FoliageDetailE::NEAR_VIEW;
        const int     v = m_spec.m_heaps;
        const Color   barkLo = { 104, 84, 70, 255 }, barkHi = { 214, 122, 70, 255 };
        const Vector3 mid = { 0.012f, 0.46f, 0.0f }, top = { 0.03f + 0.02f * v, 0.8f, 0.01f },
                      c = top + Vector3{ 0.0f, 0.02f, 0.0f };
        const RoundS  crown = { c + Vector3{ 0.0f, -0.03f, 0.0f }, 0.27f, 0.42f };
        if ( m_detail == FoliageDetailE::SHADOW )
        {
            limb( { 0, -0.01f, 0 }, top, 0.03f, 0.012f, 3, WHITE, TILE_SOLID, 0.4f, 0.6f );
            crownShade( crown, TILE_SHADE + v % 2 );
            return;
        }
        const int sides = near ? 7 : 5;
        if ( near )
            limb( { 0, -0.01f, 0 }, { 0.001f, 0.04f, 0 }, 0.046f, 0.029f, sides, barkLo, TILE_BARK, 0.0f, 0.1f, 0.6f,
                  0.95f );
        // The bark turns from grey-brown to orange-red on the way up.
        const Vector3 low = { 0.007f, 0.30f, 0.0f };
        limb( { 0.001f, near ? 0.04f : 0.0f, 0 }, low, 0.029f, 0.0255f, sides, barkLo, TILE_BARK, 0.1f, 0.7f, 0.95f,
              1.0f );
        limb( low, mid, 0.0255f, 0.0215f, sides, barkLo, TILE_BARK, 0.7f, 1.0f, 1.0f, 1.0f, barkHi );
        limb( mid, top, 0.0215f, 0.012f, sides, barkHi, TILE_BARK, 0.0f, 0.7f, 1.0f, 0.7f );
        cushion( crown, c, 0.16f, 0.46f );
        const int ring = near ? 5 + v : 4;
        for ( int k = 0; k < ring; ++k )
        {
            const float   a = 2.0f * Pi * k / ring + m_rng.range( -0.3f, 0.3f ), r = m_rng.range( 0.13f, 0.17f );
            const Vector3 q = c + Vector3{ std::cos( a ) * r, m_rng.range( -0.09f, 0.0f ), std::sin( a ) * r };
            if ( near )
                limb( Vector3Lerp( mid, top, 0.55f ), q, 0.009f, 0.004f, 4, barkHi, TILE_BARK, 0.2f, 0.6f, 0.9f, 0.5f );
            cushion( crown, q, near ? m_rng.range( 0.095f, 0.125f ) : 0.125f, 0.5f );
        }
        // A lower cushion on a limb of its own, as old pines have.
        const float   a = 1.1f + 2.4f * v;
        const Vector3 q = { std::cos( a ) * 0.15f, 0.62f, std::sin( a ) * 0.15f };
        if ( near ) limb( { 0.01f, 0.56f, 0.0f }, q, 0.009f, 0.004f, 4, barkHi, TILE_BARK, 0.2f, 0.6f, 1.0f, 0.6f );
        cushion( { q, 0.12f, 0.5f }, q, 0.085f, 0.5f );
    }

    /** @brief A wind-bent pine of the coast: a leaning reddish trunk, a flat crown pushed off the sea wind. */
    void seaPine()
    {
        const bool    near = m_detail == FoliageDetailE::NEAR_VIEW;
        const int     v = m_spec.m_heaps;
        const Vector3 top = { 0.09f + 0.03f * v, 0.46f, 0.0f }, c = top + Vector3{ 0.04f, 0.1f, 0.0f };
        const RoundS  crown = { c + Vector3{ 0.0f, -0.02f, 0.0f }, 0.27f, 0.62f };
        const Color   bark = { 138, 90, 64, 255 };
        if ( m_detail == FoliageDetailE::SHADOW )
        {
            limb( { 0, -0.01f, 0 }, top, 0.032f, 0.02f, 3, WHITE, TILE_SOLID, 0.4f, 0.6f );
            crownShade( crown, TILE_SHADE + v % 2 );
            return;
        }
        limb( { 0, -0.01f, 0 }, top, 0.034f, 0.022f, near ? 7 : 5, bark, TILE_BARK, 0.0f, 1.0f, 0.75f, 0.85f );
        if ( near )
            limb( top * 0.7f, top + Vector3{ -0.14f, 0.05f, 0.08f }, 0.013f, 0.006f, 5, bark, TILE_BARK, 0.2f, 0.8f,
                  0.8f, 0.6f );
        cushion( crown, c, 0.21f, 0.62f );
        cushion( crown, c + Vector3{ -0.06f, -0.13f, 0.02f }, 0.165f, 0.58f );
        const int ring = near ? 5 + v : 4;
        for ( int k = 0; k < ring; ++k )
        {
            const float a = 2.0f * Pi * k / ring + m_rng.range( -0.3f, 0.3f );
            cushion( crown,
                     c + Vector3{ std::cos( a ) * 0.16f + 0.04f, m_rng.range( -0.05f, 0.05f ), std::sin( a ) * 0.14f },
                     near ? m_rng.range( 0.105f, 0.14f ) : 0.14f, 0.52f );
        }
    }

    /** @brief A poplar: a slim trunk, a tall narrow column of upright sprays. */
    void poplar()
    {
        const bool   near = m_detail == FoliageDetailE::NEAR_VIEW;
        const RoundS body = { { 0.0f, 0.575f, 0.0f }, 0.15f, 2.6f };
        if ( m_detail == FoliageDetailE::SHADOW )
        {
            pole( 0.4f, 0.024f );
            crownShade( m_spec.m_bare ? body : RoundS{ body.m_at, 0.14f, 2.75f },
                        m_spec.m_bare ? TILE_SHADE_BARE : TILE_SHADE );
            return;
        }
        trunk( 0.4f, 0.026f, 0.016f, m_spec.m_bark, TILE_BARK );
        if ( m_spec.m_bare )
        {
            limb( { 0, 0.38f, 0 }, { 0, 0.86f, 0 }, 0.015f, 0.004f, near ? 5 : 3, m_spec.m_bark, TILE_BARK, 0.0f, 1.0f,
                  0.9f, 0.9f );
            const int tiers = near ? 8 : 5;
            for ( int k = 0; k < tiers; ++k )
            {
                const float f = ( k + 0.5f ) / tiers;
                bareTier( 0.26f + 0.58f * f, 0.10f * ( 1.0f - 0.55f * f ), near ? 3 : 2, near ? 0.085f : 0.12f );
            }
            return;
        }
        const auto [dark, dim] = heart();
        core( { 0.0f, 0.53f, 0.0f }, 0.078f, 3.6f, dark, dim, near ? 6 : 5, near ? 7 : 5 );
        column( body, near ? 9 : 6, near ? 6 : 3, 0.158f, 0.075f );
    }

    /** @brief A tier of bare twigs growing up along a slim tree. */
    void bareTier( float y, float r, int count, float half )
    {
        const float turn = m_rng.range( 0.0f, 6.28f );
        for ( int j = 0; j < count; ++j )
        {
            const float   a = turn + 2.0f * Pi * j / count;
            const Vector3 d = { std::cos( a ), 0.0f, std::sin( a ) };
            Color         c =
                mixColor( m_spec.m_twigLo, m_spec.m_twigHi, clampf( y + m_rng.range( -0.2f, 0.2f ), 0.0f, 1.0f ) );
            c.a = 215;
            card( d * r + Vector3{ 0.0f, y, 0.0f }, Vector3Normalize( d + Vector3{ 0, 0.4f, 0 } ), half, c,
                  TILE_TWIGS + m_rng.below( 2 ), m_rng.range( -0.2f, 0.2f ), 1.3f );
        }
    }

    /** @brief A willow at the water: a leaning trunk, a round silvery crown, a curtain of hanging twigs. */
    void willow()
    {
        const bool    near = m_detail == FoliageDetailE::NEAR_VIEW;
        const Vector3 crown = { 0.04f, 0.62f, 0.0f }, fork = { 0.06f, 0.46f, 0.02f };
        const float   R = 0.3f, sq = 0.8f;
        if ( m_detail == FoliageDetailE::SHADOW )
        {
            limb( { 0, -0.01f, 0 }, fork, 0.046f, 0.032f, 3, WHITE, TILE_SOLID, 0.4f, 0.6f );
            crownShade( { { 0.04f, 0.57f, 0.0f }, 0.33f, 0.92f }, m_spec.m_bare ? TILE_SHADE_AIRY : TILE_SHADE );
            return;
        }
        const Color bark = { 112, 98, 80, 255 };
        limb( { 0, -0.01f, 0 }, fork, 0.052f, 0.036f, near ? 8 : 5, bark, TILE_BARK, 0.0f, 1.0f, 0.65f, 0.85f );
        if ( !m_spec.m_bare )
        {
            const auto [dark, dim] = heart();
            core( crown, R * 0.72f, sq, dark, dim, near ? 5 : 4, near ? 8 : 6 );
        }
        const RoundS body = { crown, R, sq };
        for ( int k = 0; k < 5; ++k )
        {
            const float   a = 2.0f * Pi * k / 5 + m_rng.range( -0.2f, 0.2f );
            const Vector3 q = crown + Vector3{ std::cos( a ) * R * 0.5f, R * sq * 0.2f, std::sin( a ) * R * 0.5f };
            if ( near ) limb( fork, q, 0.017f, 0.007f, 5, bark, TILE_BARK, 0.1f, 0.6f, 0.8f, 0.6f );
            if ( !m_spec.m_bare ) heapOn( body, q, R * 0.5f, near ? 7 : 4, near ? 0.6f : 0.8f, TILE_BROAD, 4 );
        }
        if ( !m_spec.m_bare )
            heapOn( body, crown + Vector3{ 0.0f, R * sq * 0.5f, 0.0f }, R * 0.55f, near ? 9 : 4, near ? 0.55f : 0.8f,
                    TILE_BROAD, 4 );
        // The curtain: rings of long hanging twigs, the outer one lowest.
        for ( int g = 0; g < 2; ++g )
        {
            const int   n = near ? ( g == 0 ? 15 : 9 ) : ( g == 0 ? 8 : 4 );
            const float half = near ? 0.082f : 0.125f, turn = m_rng.range( 0.0f, 6.28f );
            for ( int k = 0; k < n; ++k )
            {
                const float   a = turn + 2.0f * Pi * ( k + m_rng.range( -0.25f, 0.25f ) ) / n,
                              r = ( g == 0 ? 0.265f : 0.17f ) * m_rng.range( 0.94f, 1.06f );
                const Vector3 d = { std::cos( a ), 0.0f, std::sin( a ) };
                const float   tall = ( near ? 2.35f : 1.6f ) * m_rng.range( 0.88f, 1.05f ), hang = half * tall;
                card( { crown.x + d.x * r, ( g == 0 ? 0.665f : 0.76f ) - hang, d.z * r },
                      Vector3Normalize( d + Vector3{ 0, m_spec.m_bare ? ( near ? -0.05f : -0.2f ) : 0.15f, 0 } ), half,
                      leafColor( 0.35f + 0.3f * g + m_rng.range( -0.1f, 0.15f ), 0.75f ),
                      TILE_WILLOW + m_rng.below( 2 ), m_rng.range( -0.05f, 0.05f ), tall );
            }
        }
    }

    /** @brief A juniper: a dark, narrow column of fine upright sprays. */
    void juniper()
    {
        const bool   near = m_detail == FoliageDetailE::NEAR_VIEW;
        const RoundS body = { { 0.0f, 0.49f, 0.0f }, 0.2f, 2.35f };
        if ( m_detail == FoliageDetailE::SHADOW )
        {
            crownShade( { body.m_at, 0.185f, 2.5f }, TILE_SHADE );
            return;
        }
        const auto [dark, dim] = heart();
        core( { 0.0f, 0.43f, 0.0f }, 0.108f, 3.3f, dark, dim, near ? 6 : 4, near ? 7 : 5 );
        column( body, near ? 7 : 5, near ? 6 : 3, 0.212f, 0.095f );
    }

    /** @brief A piece of a far hedge (1 m tall, 1.2 m long). */
    void hedge()
    {
        const auto [dark, dim] = heart();
        const RoundS body = { { 0.0f, 0.5f, 0.0f }, 0.6f, 0.75f };
        box( { 0.0f, 0.45f, 0.0f }, { 0.52f, 0.42f, 0.26f }, dark, dim, KindCore );
        for ( int k = 0; k < 6; ++k )
        {
            const float side = k % 2 ? 1.0f : -1.0f, x = -0.42f + 0.42f * ( k / 2 );
            card( { x, 0.52f + m_rng.range( -0.05f, 0.08f ), side * 0.18f },
                  Vector3Normalize( Vector3{ 0.0f, 0.55f, side } ), 0.40f, leafColor( 0.55f, 0.75f ),
                  TILE_BROAD + m_rng.below( 4 ), m_rng.range( 0.0f, 6.28f ), 1.1f );
        }
    }

    /**
     * @brief A vine row's piece, VineSeg long along z, hanging below its origin by VineTop: a post, wires, two gnarled
     *        stocks, the leafy hedge along the wires, grapes; bare: stocks and canes with snow on them.
     */
    void vine()
    {
        const bool  near = m_detail == FoliageDetailE::NEAR_VIEW, shadow = m_detail == FoliageDetailE::SHADOW;
        const float h = VineSeg * 0.5f, full = m_spec.m_full;
        const Color post = { 142, 116, 88, 255 }, wire = { 150, 150, 146, 255 }, stock = { 98, 74, 57, 255 },
                    cane = { 128, 94, 65, 255 };
        auto        at = []( float x, float y, float z ) { return Vector3{ x, y - VineTop, z }; };
        if ( m_spec.m_long > 0.0f )
        {
            // A long row on the far hills: a plain strip, its top and sides broken up by a few big bunches.
            const auto [lo, hi] = heart();
            const int count = static_cast<int>( m_spec.m_long / 1.7f );
            box( at( 0.0f, 0.98f, 0.0f ), { 0.24f, 0.42f, m_spec.m_long * 0.5f }, lo, hi, KindCore );
            for ( int k = 0; k < count; ++k )
            {
                const float side = k % 2 ? 1.0f : -1.0f,
                            z = m_spec.m_long * ( ( k + 0.5f + m_rng.range( -0.2f, 0.2f ) ) / count - 0.5f );
                const float t = m_rng.uniform();
                Color       c = leafColor( 0.75f, 0.9f );
                c = mixColor( c, m_spec.m_third, t < 0.4f ? 0.45f : 0.0f );
                c.a = 235;
                card( at( side * 0.1f, 1.18f + m_rng.range( -0.06f, 0.06f ), z ),
                      Vector3Normalize( Vector3{ 0.5f * side, 1.0f, 0.0f } ), 0.95f, c, TILE_VINE + k % 2, 0.0f, 0.6f );
            }
            return;
        }
        box( at( 0.0f, 0.80f, -h ), { 0.042f, 0.82f, 0.042f }, scaleColor( post, 0.8f ), post, KindBark );
        if ( near )
            for ( float y : { 0.62f, 1.38f } )
                limb( at( 0.0f, y, -h ), at( 0.0f, y, h ), 0.006f, 0.006f, 3, wire, TILE_SOLID, 0.4f, 0.6f );
        for ( float z : { -0.8f, 0.8f } )
        {
            const float lean = m_rng.range( -0.03f, 0.03f );
            limb( at( 0.0f, -0.02f, z ), at( lean, 0.36f, z + 0.03f ), 0.036f, 0.030f, near ? 5 : 3, stock, TILE_BARK,
                  0.0f, 0.5f, 0.7f, 1.0f );
            limb( at( lean, 0.36f, z + 0.03f ), at( 0.0f, 0.64f, z - 0.02f ), 0.030f, 0.022f, near ? 5 : 3, stock,
                  TILE_BARK, 0.5f, 1.0f, 1.0f, 0.9f );
            if ( !near ) continue;
            for ( float s : { -1.0f, 1.0f } )
                limb( at( 0.0f, 0.62f, z ), at( 0.02f * s, 0.64f, z + 0.75f * s ), 0.015f, 0.009f, 4, cane, TILE_BARK,
                      0.0f, 0.6f );
            if ( !m_spec.m_bare ) continue;
            for ( int k = 0; k < 4; ++k )
            {
                const float dz = -0.6f + 0.4f * k + m_rng.range( -0.1f, 0.1f );
                limb(
                    at( 0.0f, 0.62f, z + dz ),
                    at( m_rng.range( -0.08f, 0.08f ), m_rng.range( 1.0f, 1.35f ), z + dz + m_rng.range( -0.1f, 0.1f ) ),
                    0.010f, 0.005f, 3, cane, TILE_BARK, 0.0f, 0.6f );
            }
            for ( float s : { -1.0f, 1.0f } )
                limb( at( 0.0f, 0.655f, z ), at( 0.02f * s, 0.67f, z + 0.7f * s ), 0.012f, 0.008f, 4, m_spec.m_snow,
                      TILE_SOLID, 0.4f, 0.6f );
        }
        if ( m_spec.m_bare )
        {
            if ( !near ) box( at( 0.0f, 0.64f, 0.0f ), { 0.022f, 0.022f, h }, cane, m_spec.m_snow, KindBark );
            return;
        }
        // The hedge: a dark heart along the wires, bunches of leaves on both its sides and along its top.
        const auto [dark, dim] = heart();
        const float wide = shadow ? 0.30f : 0.15f, tall = ( shadow ? 0.42f : 0.36f ) * ( 0.75f + 0.25f * full );
        box( at( 0.0f, 1.08f, 0.0f ), { wide * ( 0.6f + 0.4f * full ), tall, h }, dark, dim, KindCore );
        if ( shadow ) return;
        const RoundS body = { at( 0.0f, 1.08f, 0.0f ), 0.5f, 1.0f };
        const int    count = near ? 7 : 3;
        const float  size = ( near ? 0.36f : 0.56f ) * ( 0.7f + 0.3f * full );
        for ( int k = 0; k < count; ++k )
            for ( int row = 0; row < ( near ? 3 : 2 ); ++row )
            {
                const float   side = row == 2   ? 0.0f
                                     : row == 1 ? 1.0f
                                                : -1.0f,
                              z = -h + VineSeg * ( k + 0.5f + 0.25f * side + m_rng.range( -0.12f, 0.12f ) ) / count;
                const Vector3 p = at( side * 0.15f + m_rng.range( -0.03f, 0.03f ),
                                      row == 2 ? 1.38f : 1.04f + m_rng.range( -0.10f, 0.12f ), z );
                Color         c = leafColor( row == 2 ? 0.85f : 0.55f, row == 2 ? 1.0f : 0.7f );
                if ( m_rng.uniform() < 0.4f )
                {
                    const unsigned char a = c.a;
                    c = mixColor( c, m_spec.m_third, m_rng.range( 0.25f, 0.7f ) );
                    c.a = a;
                }
                card( p, Vector3Normalize( Vector3{ side, row == 2 ? 1.0f : 0.45f, 0.0f } ),
                      size * m_rng.range( 0.9f, 1.1f ), c, TILE_VINE + m_rng.below( 2 ), m_rng.range( 0.0f, 6.28f ) );
            }
        if ( !near || m_spec.m_grape.a == 0 ) return;
        const Color light = mixColor( m_spec.m_grape, { 150, 120, 170, 255 }, 0.45f );
        for ( int k = 0; k < 6; ++k )
        {
            const float z = -1.3f + 0.52f * k + m_rng.range( -0.08f, 0.08f ),
                        x = ( k % 2 ? 1.0f : -1.0f ) * m_rng.range( 0.27f, 0.33f );
            core( at( x, m_rng.range( 0.70f, 0.80f ), z ), 0.07f, 1.75f, m_spec.m_grape, light, 3, 5 );
        }
    }
};

}   // namespace

void buildFoliage( MeshBuilder &mb, const FoliageSpecS &spec, FoliageDetailE detail )
{
    Grower( mb, spec, detail ).grow();
}

std::vector<Vector3> foliageShape( const MeshBuilder &mb )
{
    const std::vector<float> &p = mb.positions(), &o = mb.offsets();
    std::vector<Vector3>      out;
    out.reserve( p.size() / 3 );
    for ( size_t k = 0; k * 3 + 2 < p.size(); ++k )
    {
        Vector3     q = { p[k * 3], p[k * 3 + 1], p[k * 3 + 2] };
        const float ox = o[k * 2], oy = o[k * 2 + 1];
        if ( ox < 8.0f )
        {
            // The leaves fill a round of the card, not its corners.
            const float   fill = 0.68f, r = std::hypot( q.x, q.z );
            const Vector2 d = r > 1e-4f ? Vector2{ q.x / r, q.z / r } : Vector2{ 1.0f, 0.0f };
            q = q + Vector3{ d.x * std::fabs( ox ) * fill, oy * fill, d.y * std::fabs( ox ) * fill };
        }
        out.push_back( q );
    }
    return out;
}

}   // namespace evergreen
