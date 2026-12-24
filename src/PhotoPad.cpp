/**
 * @file PhotoPad.cpp
 * @brief The photo mode's touch controls (see PhotoPad.h).
 * @author Rene Weller
 */
#include "PhotoPad.h"

#include "Lang.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr float StickMm = 11.0f;       ///< the stick's radius
constexpr float ZoomMm = 4.75f;        ///< a zoom button's radius
constexpr float Forgiving = 1.15f;     ///< a finger counts this much outside a rim
constexpr float DeadZone = 0.14f;      ///< the stick's middle does nothing
constexpr float LookPerMm = 0.036f;    ///< radians a millimetre of finger turns the camera at a normal lens
constexpr float ZoomRate = 0.9f;       ///< a held zoom button: e-folds a second
constexpr float LeastPinchMm = 8.0f;   ///< two fingers closer than this do not zoom any faster

}   // namespace

void PhotoPad::reset()
{
    m_tracks.clear();
    m_knob = { 0, 0 };
    m_widerHeld = m_closerHeld = false;
    m_opening = true;
}

PhotoPadLayoutS PhotoPad::layout( float width, float height, float dpi, float hud,
                                  const std::vector<Rectangle> &buttons )
{
    const float     mm = dpi / 25.4f, bottom = height - 50.0f * hud - 1.0f * mm;   // over the help line
    PhotoPadLayoutS p;
    p.m_stickR = StickMm * mm;
    p.m_stick = { 5.0f * mm + p.m_stickR, bottom - 1.0f * mm - p.m_stickR };
    p.m_zoomR = ZoomMm * mm;
    float right = width - 2.0f * mm, middle = width - 158.0f * hud, under = height * 0.6f;
    if ( !buttons.empty() )
    {
        middle = buttons.back().x + buttons.back().width * 0.5f;
        under = buttons.back().y + buttons.back().height;
    }
    const float half = p.m_zoomR + 1.0f * mm;
    middle = std::min( middle, right - half - p.m_zoomR );
    const float y = std::min( under + 2.5f * mm + p.m_zoomR, bottom - p.m_zoomR );
    p.m_wider = { middle - half, y };
    p.m_closer = { middle + half, y };
    return p;
}

PhotoPadOutS PhotoPad::process( const std::vector<PointerS> &fingers, const PhotoPadLayoutS &place, float dpi,
                                const std::vector<Rectangle> &buttons, float dt )
{
    PhotoPadOutS out;
    const float  mm = std::max( 1.0f, dpi / 25.4f );
    std::erase_if( m_tracks,
                   [&]( const TrackS &t )
                   {
                       return std::none_of( fingers.begin(), fingers.end(),
                                            [&]( const PointerS &f ) { return f.m_id == t.m_id; } );
                   } );
    auto in = [&]( Vector2 p, Vector2 c, float r ) { return std::hypot( p.x - c.x, p.y - c.y ) <= r * Forgiving; };
    m_knob = { 0, 0 };
    m_widerHeld = m_closerHeld = false;
    // The two fingers of a pinch, now and a frame ago.
    Vector2 now[2] = {}, before[2] = {};
    int     looking = 0;
    for ( const PointerS &f : fingers )
    {
        auto it = std::find_if( m_tracks.begin(), m_tracks.end(), [&]( const TrackS &t ) { return t.m_id == f.m_id; } );
        if ( it == m_tracks.end() )
        {
            TrackS t = { f.m_id, HoldE::LOOK, f.m_pos };
            for ( size_t b = 0; b < buttons.size(); ++b )
                if ( CheckCollisionPointRec( f.m_pos, buttons[b] ) )
                {
                    t.m_hold = HoldE::NOTHING;
                    if ( !m_opening ) out.m_button = static_cast<int>( b );
                }
            if ( in( f.m_pos, place.m_stick, place.m_stickR ) ) t.m_hold = HoldE::STICK;
            if ( in( f.m_pos, place.m_wider, place.m_zoomR ) ) t.m_hold = HoldE::WIDER;
            if ( in( f.m_pos, place.m_closer, place.m_zoomR ) &&
                 ( t.m_hold != HoldE::WIDER ||
                   std::fabs( f.m_pos.x - place.m_closer.x ) < std::fabs( f.m_pos.x - place.m_wider.x ) ) )
                t.m_hold = HoldE::CLOSER;
            if ( m_opening ) t.m_hold = HoldE::NOTHING;
            m_tracks.push_back( t );
            it = m_tracks.end() - 1;
        }
        switch ( it->m_hold )
        {
        case HoldE::STICK:
        {
            Vector2     k = { ( f.m_pos.x - place.m_stick.x ) / place.m_stickR,
                              ( f.m_pos.y - place.m_stick.y ) / place.m_stickR };
            const float len = std::hypot( k.x, k.y );
            if ( len > 1.0f ) k = { k.x / len, k.y / len };
            m_knob = k;
            // From the dead zone's edge on, gently at first.
            const float push = std::clamp( ( std::min( len, 1.0f ) - DeadZone ) / ( 1.0f - DeadZone ), 0.0f, 1.0f );
            if ( len > 1e-4f )
                out.m_walk = { k.x / std::min( len, 1.0f ) * push * push, -k.y / std::min( len, 1.0f ) * push * push };
            break;
        }
        case HoldE::WIDER: m_widerHeld = true; break;
        case HoldE::CLOSER: m_closerHeld = true; break;
        case HoldE::LOOK:
            if ( looking < 2 ) now[looking] = f.m_pos, before[looking] = it->m_last;
            ++looking;
            break;
        default: break;
        }
        it->m_last = f.m_pos;
    }
    m_opening = false;
    if ( m_widerHeld != m_closerHeld ) out.m_zoom *= std::exp( ( m_widerHeld ? ZoomRate : -ZoomRate ) * dt );
    if ( looking == 1 )
        out.m_look = { ( now[0].x - before[0].x ) / mm * LookPerMm, ( before[0].y - now[0].y ) / mm * LookPerMm };
    if ( looking >= 2 )
    {
        // The pinch: the picture's width goes with the fingers' distance; the camera holds still meanwhile.
        const float least = LeastPinchMm * mm;
        const float a = std::max( least, std::hypot( before[0].x - before[1].x, before[0].y - before[1].y ) );
        const float b = std::max( least, std::hypot( now[0].x - now[1].x, now[0].y - now[1].y ) );
        out.m_zoom *= a / b;
    }
    return out;
}

void PhotoPad::draw( const Ui &ui, const PhotoPadLayoutS &place ) const
{
    const Color ring = { 252, 249, 240, 190 };
    const bool  walking = m_knob.x != 0.0f || m_knob.y != 0.0f;
    DrawCircleV( place.m_stick, place.m_stickR, { 40, 52, 40, 85 } );
    DrawRing( place.m_stick, place.m_stickR * 0.95f, place.m_stickR, 0.0f, 360.0f, 48, ring );
    for ( int i = 0; i < 4; ++i )
    {
        // Four little arrows: it moves.
        const float   a = i * PI * 0.5f, r = place.m_stickR;
        const Vector2 d = { std::cos( a ), std::sin( a ) }, n = { -d.y, d.x };
        const Vector2 c = place.m_stick;
        const Vector2 tip = { c.x + d.x * r * 0.86f, c.y + d.y * r * 0.86f };
        const Vector2 l = { c.x + d.x * r * 0.72f + n.x * r * 0.09f, c.y + d.y * r * 0.72f + n.y * r * 0.09f };
        const Vector2 k = { c.x + d.x * r * 0.72f - n.x * r * 0.09f, c.y + d.y * r * 0.72f - n.y * r * 0.09f };
        DrawTriangle( tip, k, l, ring );
    }
    const Vector2 knob = { place.m_stick.x + m_knob.x * place.m_stickR * 0.6f,
                           place.m_stick.y + m_knob.y * place.m_stickR * 0.6f };
    DrawCircleV( knob, place.m_stickR * 0.42f, { 252, 249, 240, static_cast<unsigned char>( walking ? 235 : 165 ) } );
    if ( !walking )
        ui.text( L( "Gehen", "Walk" ), knob.x, knob.y - place.m_stickR * 0.12f, place.m_stickR * 0.22f,
                 { 60, 72, 60, 255 }, AlignE::CENTER, false );
    for ( const bool closer : { false, true } )
    {
        const Vector2 c = closer ? place.m_closer : place.m_wider;
        const float   r = place.m_zoomR;
        DrawCircleV(
            c, r, { 30, 36, 34, static_cast<unsigned char>( ( closer ? m_closerHeld : m_widerHeld ) ? 220 : 170 ) } );
        DrawRing( c, r * 0.92f, r, 0.0f, 360.0f, 40, ring );
        // A magnifying glass with a plus or a minus.
        const Vector2 g = { c.x - r * 0.1f, c.y - r * 0.1f };
        DrawRing( g, r * 0.36f, r * 0.45f, 0.0f, 360.0f, 32, ring );
        DrawLineEx( { g.x + r * 0.3f, g.y + r * 0.3f }, { g.x + r * 0.62f, g.y + r * 0.62f }, r * 0.13f, ring );
        DrawLineEx( { g.x - r * 0.2f, g.y }, { g.x + r * 0.2f, g.y }, r * 0.09f, ring );
        if ( closer ) DrawLineEx( { g.x, g.y - r * 0.2f }, { g.x, g.y + r * 0.2f }, r * 0.09f, ring );
    }
}

}   // namespace evergreen
