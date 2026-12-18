/**
 * @file MinigolfHoles.cpp
 * @brief The nine lanes of the clubhouse garden, classic style: 1 wave, 2 bridge over a moat, 3 snail, 4 log tunnel,
 *        5 slalom posts, 6 ramp up to a ledge, 7 bank shot round an angled wall, 8 pond, 9 windmill. Each lane is
 *        1.25 m wide (the pond's 2.2 m) and 10 to 12 m long; they stand in three rows of three in the garden.
 * @author Rene Weller
 */
#include "Minigolf.h"

#include <cmath>
#include <mutex>

namespace evergreen
{

namespace
{

constexpr float Hw = 0.625f;   ///< half a lane's width

/** @return a rectangle as a floor polygon */
std::vector<Vector2> rect( float x0, float z0, float x1, float z1 )
{
    return { { x0, z0 }, { x1, z0 }, { x1, z1 }, { x0, z1 } };
}

/** @brief Rails along a polyline (closed: back to the first point). */
void rails( MiniHoleS &h, const std::vector<Vector2> &pts, bool closed, float half = 0.0f, float top = 0.09f, bool draw = true )
{
    const size_t n = pts.size();
    for ( size_t i = 0; i + 1 < n + ( closed ? 1 : 0 ); ++i )
    {
        MiniSegS s;
        s.m_a = pts[i];
        s.m_b = pts[( i + 1 ) % n];
        s.m_half = half;
        s.m_top = top;
        s.m_draw = draw;
        h.m_rails.push_back( s );
    }
}

/** @return the points of an arc round c (angles in degrees, 0 towards -z, + towards +x) */
std::vector<Vector2> arc( Vector2 c, float r, float from, float to, int steps )
{
    std::vector<Vector2> p;
    for ( int k = 0; k <= steps; ++k )
    {
        const float a = ( from + ( to - from ) * k / steps ) * DegToRad;
        p.push_back( c + Vector2{ std::sin( a ) * r, -std::cos( a ) * r } );
    }
    return p;
}

MiniHoleS wave()
{
    MiniHoleS h;
    h.m_nameDe = "Welle", h.m_nameEn = "Wave", h.m_par = 2;
    h.m_tee = { 0.0f, 0.7f }, h.m_cup = { 0.15f, 9.0f };
    h.m_floor = { rect( -Hw, 0.0f, Hw, 10.0f ) };
    rails( h, h.m_floor[0], true );
    h.m_shapes.push_back( { MiniShapeE::WAVE, 3.0f, 7.0f, 0.06f, 2 } );
    return h;
}

MiniHoleS bridge()
{
    MiniHoleS h;
    h.m_nameDe = "Brücke", h.m_nameEn = "Bridge", h.m_par = 2;
    h.m_tee = { 0.0f, 0.7f }, h.m_cup = { -0.2f, 9.9f };
    // The lane narrows to the bridge over the moat and widens again behind it.
    const std::vector<Vector2> f = { { -Hw, 0.0f }, { Hw, 0.0f }, { Hw, 4.0f }, { 0.22f, 4.8f }, { 0.22f, 7.2f }, { Hw, 8.0f },
                                     { Hw, 11.0f }, { -Hw, 11.0f }, { -Hw, 8.0f }, { -0.22f, 7.2f }, { -0.22f, 4.8f }, { -Hw, 4.0f } };
    h.m_floor = { f };
    rails( h, f, true );
    h.m_bridge = { -0.22f, 4.8f, 0.44f, 2.4f };
    h.m_shapes.push_back( { MiniShapeE::ARCH, 4.8f, 7.2f, 0.11f, 1, { 0.0f, 0.0f }, 0.3f } );
    return h;
}

MiniHoleS snail()
{
    MiniHoleS h;
    h.m_nameDe = "Schnecke", h.m_nameEn = "Snail", h.m_par = 3;
    const Vector2 c = { 0.0f, 6.25f };
    const float   R = 1.4f, r = 0.72f;
    h.m_tee = { 0.0f, 0.7f }, h.m_cup = c;
    const float join = std::asin( Hw / R ) * RadToDeg;   // where the lane's walls meet the round arena
    h.m_floor = { rect( -Hw, 0.0f, Hw, c.y - R * std::cos( join * DegToRad ) + 0.01f ), arc( c, R, 0.0f, 360.0f, 48 ) };
    h.m_floor[1].pop_back();
    // The lane's walls, then the arena's wall round the far side.
    rails( h, { { -Hw, c.y - R * std::cos( join * DegToRad ) }, { -Hw, 0.0f }, { Hw, 0.0f }, { Hw, c.y - R * std::cos( join * DegToRad ) } }, false );
    rails( h, arc( c, R, join, 360.0f - join, 40 ), false );
    // The snail's shell: an inner ring open at the top, and a wall across the right-hand gutter there, so a ball goes
    // round the left and drops in through the opening.
    rails( h, arc( c, r, 225.0f, 495.0f, 30 ), false, 0.025f, 0.12f );
    rails( h, { c + Vector2{ std::sin( 225.0f * DegToRad ) * r, -std::cos( 225.0f * DegToRad ) * r },
                c + Vector2{ std::sin( 225.0f * DegToRad ) * R, -std::cos( 225.0f * DegToRad ) * R } },
           false, 0.025f, 0.12f );
    h.m_shapes.push_back( { MiniShapeE::BOWL, 0.0f, 0.0f, 0.05f, 1, c, R } );
    h.m_shapes.push_back( { MiniShapeE::BOWL, 0.0f, 0.0f, 0.06f, 1, c, r } );
    return h;
}

MiniHoleS tunnel()
{
    MiniHoleS h;
    h.m_nameDe = "Tunnel", h.m_nameEn = "Tunnel", h.m_par = 2;
    h.m_tee = { 0.0f, 0.7f }, h.m_cup = { -0.2f, 9.4f };
    h.m_floor = { rect( -Hw, 0.0f, Hw, 10.5f ) };
    rails( h, h.m_floor[0], true );
    // A hollow log across the lane: blocks either side, the way through off the middle.
    rails( h, rect( -Hw, 4.6f, 0.06f, 6.4f ), true, 0.0f, 0.3f, false );
    rails( h, rect( 0.5f, 4.6f, Hw, 6.4f ), true, 0.0f, 0.3f, false );
    h.m_tunnel = { 0.06f, 4.6f, 0.44f, 1.8f };
    return h;
}

MiniHoleS slalom()
{
    MiniHoleS h;
    h.m_nameDe = "Slalom", h.m_nameEn = "Slalom", h.m_par = 3;
    h.m_tee = { 0.0f, 0.7f }, h.m_cup = { 0.0f, 10.0f };
    h.m_floor = { rect( -Hw, 0.0f, Hw, 11.0f ) };
    rails( h, h.m_floor[0], true );
    for ( float z : { 3.5f, 6.5f } ) h.m_posts.push_back( { { 0.0f, z }, 0.06f } );
    for ( float z : { 5.0f, 8.0f } )
        for ( float x : { -0.33f, 0.33f } ) h.m_posts.push_back( { { x, z }, 0.06f } );
    h.m_posts.push_back( { { 0.0f, 9.2f }, 0.05f, 0.25f } );
    return h;
}

MiniHoleS ramp()
{
    MiniHoleS h;
    h.m_nameDe = "Rampe", h.m_nameEn = "Ramp", h.m_par = 2;
    h.m_tee = { 0.0f, 0.7f }, h.m_cup = { 0.0f, 8.6f };
    h.m_floor = { rect( -Hw, 0.0f, Hw, 10.5f ) };
    rails( h, h.m_floor[0], true );
    h.m_shapes.push_back( { MiniShapeE::RAMP, 4.0f, 6.0f, 0.22f } );
    return h;
}

MiniHoleS bank()
{
    MiniHoleS h;
    h.m_nameDe = "Bande", h.m_nameEn = "Bank shot", h.m_par = 2;
    h.m_tee = { 0.0f, 0.7f }, h.m_cup = { 3.6f, 7.02f };
    // An L to the left; the outer corner cut at 45 degrees, a second angled wall at the end of the leg.
    const std::vector<Vector2> f = { { -Hw, 0.0f }, { Hw, 0.0f }, { Hw, 6.4f }, { 4.1f, 6.4f }, { 4.4f, 6.7f },
                                     { 4.4f, 7.65f }, { 0.025f, 7.65f }, { -Hw, 7.0f } };
    h.m_floor = { f };
    rails( h, f, true );
    return h;
}

MiniHoleS pond()
{
    MiniHoleS h;
    h.m_nameDe = "Teich", h.m_nameEn = "Pond", h.m_par = 3;
    h.m_tee = { 0.0f, 0.7f }, h.m_cup = { 0.0f, 10.0f };
    h.m_floor = { rect( -1.1f, 0.0f, 1.1f, 11.0f ) };
    rails( h, h.m_floor[0], true );
    h.m_water.push_back( { 0.0f, 5.5f, 0.65f } );
    return h;
}

MiniHoleS windmill()
{
    MiniHoleS h;
    h.m_nameDe = "Windmühle", h.m_nameEn = "Windmill", h.m_par = 3;
    h.m_tee = { 0.0f, 0.7f }, h.m_cup = { 0.0f, 10.6f };
    h.m_floor = { rect( -Hw, 0.0f, Hw, 12.0f ) };
    rails( h, h.m_floor[0], true );
    h.m_mill = true;
    h.m_millDoor = { 0.0f, 6.0f };
    h.m_millHalf = 0.16f;
    h.m_millDepth = 1.2f;
    h.m_millPeriod = 8.0f;
    const float z0 = 6.0f, z1 = z0 + h.m_millDepth, d = h.m_millHalf;
    // The mill house's walls: the front and the back either side of the passage, the passage's sides.
    rails( h, { { -Hw, z0 }, { -d, z0 }, { -d, z1 }, { -Hw, z1 } }, false, 0.03f, 0.4f, false );
    rails( h, { { Hw, z0 }, { d, z0 }, { d, z1 }, { Hw, z1 } }, false, 0.03f, 0.4f, false );
    return h;
}

/** @brief The garden's lanes, placed: three rows of three. */
std::vector<MiniHoleS> makeLanes()
{
    std::vector<MiniHoleS> v = { wave(), bridge(), snail(), tunnel(), slalom(), ramp(), bank(), pond(), windmill() };
    const Vector2 at[MiniHoleCount] = { { 7.5f, 4.0f },   { 0.0f, 4.0f },  { -7.5f, 4.0f },  { 7.5f, 22.0f }, { 0.0f, 22.0f },
                                        { -7.5f, 22.0f }, { -10.2f, 40.0f }, { 7.5f, 40.0f }, { 0.0f, 40.0f } };
    for ( int i = 0; i < MiniHoleCount; ++i )
    {
        v[i].m_origin = { at[i].x, 0.0f, at[i].y };
        miniPrepare( v[i] );
    }
    return v;
}

}   // namespace

const MiniHoleS &miniHole( int i )
{
    static std::once_flag         once;
    static std::vector<MiniHoleS> lanes;
    std::call_once( once, []() { lanes = makeLanes(); } );
    return lanes[std::clamp( i, 0, MiniHoleCount - 1 )];
}

}   // namespace evergreen
