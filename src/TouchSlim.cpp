/**
 * @file TouchSlim.cpp
 * @brief The touch layer's play controls with the slim display (Touch.h): where they stand, the spin's large ball, and how
 *        they look. The sizes are millimetres: a thumb is as wide on every screen.
 * @author Rene Weller
 */
#include "Touch.h"

#include "HudStyle.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Shot.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr float SideMargin = 4.0f;    ///< mm from the screen's sides to the first control
constexpr float FootMargin = 5.0f;    ///< mm from its lower edge (the system's gestures)
constexpr float SwingSize = 12.0f;    ///< mm: the swing button's radius
constexpr float PickSize = 6.5f;      ///< mm: club, spin, power, kind of shot
constexpr float SmallSize = 4.5f;     ///< mm: pause, to the pin
constexpr float ArcAir = 1.4f;        ///< mm between the swing button and the two round it
constexpr float ArcApart = 44.0f;     ///< degrees between those two
constexpr float PickAir = 1.2f;       ///< mm between two in the column
constexpr float DrawLift = 4.0f;      ///< mm the swing button stands higher for the drawn swing: room to pull below it
constexpr float PadSize = 11.0f;      ///< mm: the spin's large ball
constexpr float PadAway = 2.0f;       ///< mm between the finger's ball and it
constexpr float SpinWay = 8.0f;       ///< mm a finger moves from the middle to the ball's rim
constexpr float ZoneAir = 1.5f;       ///< mm between a thumb's zone and the first panel

/** @return a circle and a rectangle touch */
bool touches( Vector2 c, float r, Rectangle q )
{
    return q.width > 0.0f && CheckCollisionCircleRec( c, r, q );
}

}   // namespace

std::vector<TouchControlS> Touch::slimLayout( const TouchViewS &view, float width, float height, float dpi, Vector4 safe )
{
    std::vector<TouchControlS> out;
    if ( view.m_mode != TouchModeE::AIM && view.m_mode != TouchModeE::SWING && view.m_mode != TouchModeE::WATCH ) return out;
    const float mm = dpi / 25.4f;
    const float left = std::max( safe.x, 0.0f ), top = std::max( safe.y, 0.0f ), right = width - std::max( safe.z, 0.0f ),
                bottom = height - std::max( safe.w, 0.0f );
    const float k = view.m_hud > 0.0f ? view.m_hud : 1.15f * ( bottom - top ) / 800.0f;
    const bool  atRight = !view.m_mirror;            // the swing button's side
    const float inwards = atRight ? -1.0f : 1.0f;    // from its side into the picture
    auto        add = [&]( ControlE id, float x, float y, float rMm ) { out.push_back( { id, { x, y }, rMm * mm, { 0, 0 } } ); };
    // The swing button.
    const float sx = ( atRight ? right : left ) + inwards * ( SideMargin + SwingSize ) * mm,
                sy = bottom - ( FootMargin + SwingSize + ( view.m_stroke ? DrawLift : 0.0f ) ) * mm;
    if ( view.m_mode != TouchModeE::WATCH ) add( ControlE::SWING, sx, sy, SwingSize );
    if ( view.m_mode == TouchModeE::SWING ) return out;
    // The map as it is drawn with its frame, and as it is when small: the arc must not move when it grows.
    const Rectangle map = view.m_mapBox;
    const bool      has = map.width > 0.0f && map.height > 0.0f;
    const float     frame = 4.0f * k, edge = hud::Edge * k;
    Rectangle       small{};
    if ( has )
    {
        const float high = hud::MapHeight * k, wide = map.width * high / map.height;
        small = { right - edge - wide - frame, top, wide + frame + edge, edge + high + frame };
    }
    // Pause beside it and, below that, "to the pin".
    const float   px = ( has ? map.x - frame : right - edge ) - ( 1.0f + SmallSize ) * mm;
    const Vector2 pause = { px, top + edge - frame + SmallSize * mm }, pin = { px, pause.y + ( 2.0f * SmallSize + 1.0f ) * mm };
    add( ControlE::PAUSE, pause.x, pause.y, SmallSize );
    if ( view.m_mode == TouchModeE::WATCH )
    {
        // Not where the swing button was: a thumb that taps on must not give a putt away.
        if ( view.m_concede ) add( ControlE::CONCEDE, sx + inwards * 25.0f * mm, sy - 14.0f * mm, 8.5f );
        return out;
    }
    add( ControlE::PIN, pin.x, pin.y, SmallSize );
    // The map itself: look ahead, and back.
    if ( has )
    {
        const float     wide = std::max( right - map.x + frame, 2.0f * SmallSize * mm );
        const Rectangle r = { right - wide, top, wide, map.y - top + map.height + frame };
        out.push_back( { ControlE::LOOK, { r.x + r.width * 0.5f, r.y + r.height * 0.5f }, std::min( r.width, r.height ) * 0.5f, { r.width * 0.5f, r.height * 0.5f } } );
    }
    else
        add( ControlE::LOOK, px, pin.y + ( 2.0f * SmallSize + 1.0f ) * mm, SmallSize );   // minigolf has none: a button for the overview
    // Power and the kind of shot in an arc round the swing button: flat where the picture is free, steep where the golfer
    // stands; always over the bar with its bubbles and clear of what is at the top.
    if ( !( view.m_look && atRight ) && ( !view.m_putt || view.m_fav ) )
    {
        const float dist = ( SwingSize + ArcAir + PickSize ) * mm;
        const float bar = bottom - ( hud::Edge + hud::BarHeight + hud::BubbleRow ) * k;   // the bubbles' upper edge
        auto        at = [&]( float deg ) { return Vector2{ sx + inwards * dist * std::cos( deg * DegToRad ), sy - dist * std::sin( deg * DegToRad ) }; };
        float       a = 0.0f, size = PickSize;
        for ( ;; size -= 0.5f )   // on a low screen with a wide map and large text a little smaller
        {
            const float r = size * mm, air = 0.7f * mm;
            const float least = std::asin( clampf( ( sy + r + 0.5f * mm - bar ) / dist, 0.0f, 0.9f ) ) * RadToDeg + ArcApart;
            auto        blocked = [&]( Vector2 c )
            {
                return touches( c, r + air, small ) || ( has && std::hypot( c.x - ( small.x - ( 1.0f + SmallSize ) * mm ), c.y - pin.y ) < r + SmallSize * mm + air );
            };
            a = std::max( atRight == view.m_golferRight ? 82.0f : 52.0f, least );
            while ( a > least && blocked( at( a ) ) ) a -= 1.0f;
            if ( !blocked( at( a ) ) || size <= SmallSize ) break;
        }
        const Vector2 one = at( a ), two = at( a - ArcApart );
        if ( view.m_putt )
            add( ControlE::FAVOURITE, one.x, one.y, size );
        else
        {
            add( ControlE::POWER, one.x, one.y, size );
            add( ControlE::SHOT_TYPE, two.x, two.y, size );
        }
    }
    // The other thumb's column: club longer, club shorter, the ball for the spin. Under the map a little smaller.
    if ( view.m_look && !atRight ) return out;
    const float roof = ( !atRight && has ? small.y + small.height : top + ( hud::Edge + hud::TopHeight ) * k ) + 1.0f * mm,
                foot = bottom - FootMargin * mm;
    const float r = clampf( ( ( foot - roof ) / mm - 2.0f * PickAir ) / 6.0f, SmallSize, PickSize );
    const float cx = ( atRight ? left : right ) - inwards * ( SideMargin + r ) * mm;
    auto        row = [&]( int up ) { return foot - ( r + static_cast<float>( up ) * ( 2.0f * r + PickAir ) ) * mm; };
    if ( view.m_clubs )
    {
        add( ControlE::CLUB_LONGER, cx, row( 2 ), r );
        add( ControlE::CLUB_SHORTER, cx, row( 1 ), r );
    }
    if ( !view.m_putt ) add( ControlE::SPIN, cx, row( 0 ), r );
    return out;
}

Vector2 Touch::thumbs( float dpi, bool mirror )
{
    const float mm = dpi / 25.4f, picks = ( SideMargin + 2.0f * PickSize + ZoneAir ) * mm, swing = ( SideMargin + 2.0f * SwingSize + ZoneAir ) * mm;
    return mirror ? Vector2{ swing, picks } : Vector2{ picks, swing };
}

float Touch::golferCorner( float dpi, float width, bool swings, bool putting )
{
    // Clear of the kind of shot's button (or the swing button, or the column), and half a golfer more.
    const float arc = SideMargin + SwingSize + ( SwingSize + ArcAir + PickSize ) * std::cos( ( 82.0f - ArcApart ) * DegToRad ) + PickSize;
    const float reach = !swings ? SideMargin + 2.0f * PickSize + 7.0f : putting ? SideMargin + 2.0f * SwingSize + 7.0f : arc + 13.0f;   // 13: with their bag
    return clampf( 1.0f - 2.0f * reach * dpi / 25.4f / std::max( width, 1.0f ), 0.02f, 0.41f );
}

void Touch::slimSpin( InputS &in, float dt, const std::vector<PointerS> &fingers )
{
    if ( m_spinId < 0 ) return;
    const float mm = m_dpi / 25.4f;
    if ( !m_view.m_slim || !m_visible || m_view.m_mode != TouchModeE::AIM )
    {
        m_spinId = -1;
        return;
    }
    const auto f = std::find_if( fingers.begin(), fingers.end(), [this]( const PointerS &p ) { return p.m_id == m_spinId; } );
    Vector2    to = m_view.m_impact;
    if ( f == fingers.end() )
    {
        if ( !m_spinMoved && m_spinAge < 0.35f ) to = { 0.0f, 0.0f };   // a tap: straight again
        m_spinId = -1;
    }
    else
    {
        const Vector2 way = { f->m_pos.x - m_spinFrom.x, f->m_pos.y - m_spinFrom.y };
        m_spinAge += dt;
        m_spinMoved = m_spinMoved || std::hypot( way.x, way.y ) > 1.2f * mm;
        m_spinHeld = m_spinMoved || m_spinAge > 0.2f;
        if ( m_spinMoved )
        {
            to = { m_spinStart.x + way.x / ( SpinWay * mm ), m_spinStart.y - way.y / ( SpinWay * mm ) };
            const float len = std::hypot( to.x, to.y );
            if ( len > 1.0f ) to = { to.x / len, to.y / len };
        }
    }
    m_spinDot = to;
    if ( dt <= 0.0f ) return;
    constexpr float ImpactRate = 1.6f;   // Game::updateAim() moves the point by input * 1.6 * dt: exactly the way to the finger
    in.m_impact.x += ( to.x - m_view.m_impact.x ) / ( ImpactRate * dt );
    in.m_impact.y += ( to.y - m_view.m_impact.y ) / ( ImpactRate * dt );
}

namespace
{

/** @brief The ball seen from behind, with the point where the club meets it. */
void spinBall( Vector2 c, float r, Vector2 dot, float point )
{
    DrawCircleV( c, r, { 250, 250, 246, 240 } );
    const Color line = { 176, 176, 168, 255 };
    const float thick = std::max( 1.0f, r * 0.035f );
    DrawLineEx( { c.x - r * 0.92f, c.y }, { c.x + r * 0.92f, c.y }, thick, line );
    DrawLineEx( { c.x, c.y - r * 0.92f }, { c.x, c.y + r * 0.92f }, thick, line );
    DrawRing( c, r * 0.5f - thick * 0.5f, r * 0.5f + thick * 0.5f, 0.0f, 360.0f, 40, line );
    DrawCircleV( { c.x + dot.x * r * 0.78f, c.y - dot.y * r * 0.78f }, r * point, { 222, 78, 66, 255 } );
}

/** @brief The shot's flight in small: flat, usual, high or a hop. */
void flight( Vector2 c, float r, ShotTypeE type, Color ink )
{
    const float high = type == ShotTypeE::PUNCH ? 0.24f : type == ShotTypeE::LOB ? 0.86f : type == ShotTypeE::CHIP ? 0.34f : 0.52f,
                wide = ( type == ShotTypeE::CHIP ? 0.62f : 1.0f ) * r;
    const Vector2 from = { c.x - wide * 0.55f, c.y + r * 0.1f };
    Vector2       last = from;
    for ( int i = 1; i <= 16; ++i )
    {
        const float   t = static_cast<float>( i ) / 16.0f;
        const Vector2 p = { from.x + wide * 1.1f * t, from.y - 4.0f * high * r * 0.72f * t * ( 1.0f - t ) };
        DrawLineEx( last, p, r * 0.075f, ink );
        last = p;
    }
    DrawCircleV( last, r * 0.11f, ink );
}

}   // namespace

void Touch::drawSlim( const Ui &ui ) const
{
    using namespace hud;
    const float mm = m_dpi / 25.4f;
    const Color gold = { 255, 206, 92, 255 }, hot = { 236, 120, 58, 230 };
    auto        star = []( Vector2 at, float outer, Color col )
    {
        Vector2 p[12];
        p[0] = at;
        for ( int i = 0; i <= 10; ++i )
        {
            const float a = Pi * 0.5f + static_cast<float>( i ) * Pi / 5.0f, q = outer * ( i % 2 ? 0.45f : 1.0f );
            p[i + 1] = { at.x + std::cos( a ) * q, at.y - std::sin( a ) * q };
        }
        DrawTriangleFan( p, 12, col );
    };
    for ( const TouchControlS &c : m_controls )
    {
        const bool    held = m_down[static_cast<int>( c.m_id )];
        const float   r = c.m_radius;
        const Vector2 o = c.m_centre;
        if ( c.m_id == ControlE::LOOK && c.m_half.x > 0.0f )
        {
            // The map is the button; a small glass at its corner says so.
            const Vector2 q = { m_view.m_mapBox.x + m_view.m_mapBox.width - 1.9f * mm, m_view.m_mapBox.y + m_view.m_mapBox.height - 1.9f * mm };
            DrawCircleV( q, 2.0f * mm, { 22, 34, 29, held ? static_cast<unsigned char>( 240 ) : static_cast<unsigned char>( 190 ) } );
            const Vector2 lens = { q.x - 0.3f * mm, q.y - 0.3f * mm };
            DrawRing( lens, 0.62f * mm, 0.88f * mm, 0.0f, 360.0f, 24, Cream );
            DrawLineEx( { lens.x + 0.6f * mm, lens.y + 0.6f * mm }, { lens.x + 1.3f * mm, lens.y + 1.3f * mm }, 0.32f * mm, Cream );
            if ( m_view.m_look ) DrawLineEx( { lens.x - 0.36f * mm, lens.y }, { lens.x + 0.36f * mm, lens.y }, 0.22f * mm, Cream );
            continue;
        }
        Color fill = held ? Color{ 58, 82, 66, 225 } : Glass;
        if ( c.m_id == ControlE::SWING ) fill = held ? Color{ 98, 176, 86, 240 } : Color{ 74, 146, 64, 205 };
        if ( c.m_id == ControlE::CONCEDE ) fill = { 214, 116, 84, held ? static_cast<unsigned char>( 245 ) : static_cast<unsigned char>( 215 ) };
        if ( ( c.m_id == ControlE::POWER && ( m_view.m_powerOn || m_view.m_favOn ) ) || ( c.m_id == ControlE::FAVOURITE && m_view.m_favOn ) ) fill = hot;
        DrawCircleV( o, r, fill );
        DrawRing( o, r - 0.22f * mm, r, 0.0f, 360.0f, 64, { 255, 255, 255, held ? static_cast<unsigned char>( 200 ) : static_cast<unsigned char>( 96 ) } );
        switch ( c.m_id )
        {
        case ControlE::SWING:
        {
            const char *word = m_view.m_stroke ? L( "Ziehen", "Drag" ) : L( "Schlag", "Swing" );
            textAt( ui, word, o.x, o.y - ( m_view.m_stroke ? r * 0.12f : 0.0f ), r * 0.44f, Cream, AlignE::CENTER );
            if ( m_view.m_stroke )   // the way back
                DrawTriangle( { o.x - r * 0.2f, o.y + r * 0.34f }, { o.x, o.y + r * 0.56f }, { o.x + r * 0.2f, o.y + r * 0.34f }, Cream );
            break;
        }
        case ControlE::CLUB_LONGER:
        case ControlE::CLUB_SHORTER:
        {
            const float a = r * 0.42f, t = r * 0.13f;
            DrawRectangleRounded( { o.x - a, o.y - t * 0.5f, 2.0f * a, t }, 1.0f, 4, Cream );
            if ( c.m_id == ControlE::CLUB_LONGER ) DrawRectangleRounded( { o.x - t * 0.5f, o.y - a, t, 2.0f * a }, 1.0f, 4, Cream );
            break;
        }
        case ControlE::LOOK:
        {
            const Vector2 lens = { o.x - r * 0.12f, o.y - r * 0.12f };
            DrawRing( lens, r * 0.27f, r * 0.38f, 0.0f, 360.0f, 32, Cream );
            DrawLineEx( { lens.x + r * 0.27f, lens.y + r * 0.27f }, { lens.x + r * 0.58f, lens.y + r * 0.58f }, r * 0.14f, Cream );
            break;
        }
        case ControlE::SPIN: spinBall( o, r * 0.72f, m_view.m_impact, 0.2f ); break;
        case ControlE::POWER:
        {
            // How far the favourite shot is: the rim fills in three parts.
            for ( int i = 0; i < 3 && !m_view.m_favOn; ++i )
                if ( i < m_view.m_favHave ) DrawRing( o, r - 0.6f * mm, r, -90.0f + 120.0f * static_cast<float>( i ) + 5.0f, -90.0f + 120.0f * static_cast<float>( i + 1 ) - 5.0f, 24, gold );
            if ( m_view.m_favOn )
            {
                star( o, r * 0.58f, gold );
                break;
            }
            const Color ink = m_view.m_powerOn ? Cream : m_view.m_powerAvail ? Amber : faded( Mist, 0.5f );
            bolt( { o.x - r * 0.2f, o.y - r * 0.2f }, r * 0.72f, ink );
            textAt( ui, TextFormat( "%d", m_view.m_powerCount ), o.x + r * 0.26f, o.y - r * 0.19f, r * 0.5f, ink, AlignE::CENTER );
            textAt( ui, "Power", o.x, o.y + r * 0.42f, r * 0.36f, m_view.m_powerAvail || m_view.m_powerOn ? Cream : faded( Mist, 0.6f ), AlignE::CENTER );
            if ( m_view.m_fav )
            {
                const Vector2 b = { o.x + r * 0.72f, o.y - r * 0.72f };
                DrawCircleV( b, r * 0.36f, { 22, 34, 29, 235 } );
                star( b, r * 0.3f, gold );
            }
            break;
        }
        case ControlE::SHOT_TYPE:
            flight( { o.x, o.y - r * 0.02f }, r, static_cast<ShotTypeE>( m_view.m_type ), Meadow );
            textAt( ui, m_view.m_typeName, o.x, o.y + r * 0.42f, r * 0.36f, Cream, AlignE::CENTER );
            break;
        case ControlE::FAVOURITE: star( o, r * 0.58f, gold ); break;
        case ControlE::PIN: flag( { o.x - r * 0.2f, o.y + r * 0.5f }, r * 1.02f ); break;
        case ControlE::PAUSE:
            for ( const float side : { -1.0f, 1.0f } )
                DrawRectangleRounded( { o.x + side * r * 0.22f - r * 0.1f, o.y - r * 0.38f, r * 0.2f, r * 0.76f }, 0.6f, 4, Cream );
            break;
        case ControlE::CONCEDE:
            textAt( ui, L( "Putt", "Concede" ), o.x, o.y - r * 0.2f, r * 0.36f, Cream, AlignE::CENTER );
            textAt( ui, L( "schenken", "the putt" ), o.x, o.y + r * 0.22f, r * 0.36f, Cream, AlignE::CENTER );
            break;
        default: break;
        }
    }
    // The spin's large ball beside the finger that holds the small one.
    for ( const TouchControlS &c : m_controls )
    {
        if ( c.m_id != ControlE::SPIN || !m_spinHeld ) continue;
        const float   side = m_view.m_mirror ? -1.0f : 1.0f, r = PadSize * mm;
        const Vector2 o = { c.m_centre.x + side * ( c.m_radius + PadAway * mm + r ), std::min( c.m_centre.y - 7.0f * mm, m_height - std::max( m_safe.w, 0.0f ) - r - 2.0f * mm ) };
        DrawCircleV( o, r + 1.2f * mm, { 22, 34, 29, 200 } );
        spinBall( o, r, m_spinDot, 0.13f );
    }
    // The first times: how to aim (clear of the golfer, over the bar).
    if ( m_lastMode != TouchModeE::AIM || m_hintShown > 3 || m_modeTime >= 5.0f ) return;
    const float       a = std::clamp( 5.0f - m_modeTime, 0.0f, 1.0f ) * 0.95f, size = std::max( 2.6f * mm, 21.0f * m_height / 800.0f );
    const std::string say = L( "Wischen zum Zielen", "Swipe to aim" );
    const float       w = ui.width( say, size ) + 4.2f * size, hh = size * 1.75f;
    Vector2           o = { m_width * 0.5f + ( m_view.m_golferRight ? -0.09f : 0.09f ) * m_width, m_height * 0.47f };   // away from the golfer
    for ( const TouchControlS &c : m_controls )   // ... and beside the buttons round the swing
        if ( std::fabs( c.m_centre.y - o.y ) < c.m_radius + hh * 0.5f && std::fabs( c.m_centre.x - o.x ) < c.m_radius + w * 0.5f + mm )
            o.x = c.m_centre.x + ( c.m_centre.x > o.x ? -1.0f : 1.0f ) * ( c.m_radius + w * 0.5f + mm );
    glass( { o.x - w * 0.5f, o.y - hh * 0.5f, w, hh }, a, hh * 0.5f );
    textAt( ui, say, o.x, o.y, size, faded( Cream, a ), AlignE::CENTER );
    for ( const float side : { -1.0f, 1.0f } )
    {
        const float   nudge = std::sin( m_modeTime * 3.5f ) * size * 0.12f;
        const Vector2 tip = { o.x + side * ( w * 0.5f - size * 0.62f + nudge ), o.y };
        const Vector2 p1 = { tip.x - side * size * 0.5f, o.y - size * 0.36f }, p2 = { tip.x - side * size * 0.5f, o.y + size * 0.36f };
        DrawTriangle( tip, p1, p2, faded( Meadow, a ) ), DrawTriangle( tip, p2, p1, faded( Meadow, a ) );
    }
}

}   // namespace evergreen
