/**
 * @file Touch.cpp
 * @brief The touch layer's layout, finger tracking and drawing (see Touch.h).
 * @author Rene Weller
 */
#include "Touch.h"

#include "Lang.h"
#include "MathUtil.h"
#include "Platform.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr int   ControlCount = static_cast<int>( ControlE::COUNT );
constexpr float AimRange = 0.7f;           ///< radians of aim per screen width dragged (putting: half)
constexpr float AimRate = 0.45f;           ///< the game's aim speed at full input (rad/s), Game::updateAim()
constexpr float AimRatePutt = 0.22f;
constexpr float ImpactRate = 1.6f;         ///< the game's impact speed at full input (1/s), Game::updateAim()
constexpr float Forgiving = 1.12f;         ///< a finger counts this much outside a control's rim
constexpr float MarginLeft = 4.0f;         ///< mm from the safe area's left edge to the first control
constexpr float SpinMiddle = 26.0f;       ///< mm from there to the middle of the large ball for the spin
constexpr float RowApart = 14.8f;         ///< mm between power and the kind of shot in their row
constexpr float ArcReach = 20.0f;         ///< mm from the swing button's middle to theirs when they go round it (mirrored)
constexpr float ArcPower = 82.0f;         ///< ... degrees over the horizon: power, the shot of one's own
constexpr float ArcType = 38.0f;          ///< ... the kind of shot
const float     ArcEnds = 4.0f + 12.0f + ArcReach * std::cos( ArcType * DegToRad ) + 7.0f;   ///< mm from the screen's side to that one's far rim
constexpr float GolferWithBag = 13.0f;    ///< mm from the golfer's middle to the far side of their bag, with some air
constexpr float BackRadius = 7.0f;         ///< mm: the menus' Back circle
constexpr float BackGap = 1.5f;            ///< mm kept free right of it (a little air)
constexpr float StrokeRange = 20.0f;       ///< mm a finger draws back for full power
constexpr float StrokeLift = 8.0f;         ///< mm the swing button stands higher then

/** @return the action a control presses (SWING for the spin pad is never asked) */
ActionE actionOf( ControlE c )
{
    switch ( c )
    {
    case ControlE::SWING:
    case ControlE::OK: return ActionE::SWING;
    case ControlE::CLUB_LONGER:
    case ControlE::UP: return ActionE::CLUB_UP;
    case ControlE::CLUB_SHORTER:
    case ControlE::DOWN: return ActionE::CLUB_DOWN;
    case ControlE::SHOT_TYPE: return ActionE::SHOT_TYPE;
    case ControlE::POWER: return ActionE::POWER_SHOT;
    case ControlE::LOOK: return ActionE::LOOK;
    case ControlE::PIN: return ActionE::AIM_PIN;
    case ControlE::PAUSE: return ActionE::PAUSE;
    case ControlE::LEFT: return ActionE::AIM_LEFT;
    case ControlE::RIGHT: return ActionE::AIM_RIGHT;
    case ControlE::BACK: return ActionE::BACK;
    case ControlE::CONCEDE: return ActionE::SHOT_TYPE;   // the key that does it on the keyboard, too
    case ControlE::FAVOURITE: return ActionE::FAVOURITE;
    default: return ActionE::COUNT;
    }
}

/** @return a control repeats while held (menus, the club) */
bool repeats( ControlE c )
{
    return c == ControlE::UP || c == ControlE::DOWN || c == ControlE::LEFT || c == ControlE::RIGHT || c == ControlE::CLUB_LONGER ||
           c == ControlE::CLUB_SHORTER;
}

}   // namespace

float Touch::menuGutter( float dpi )
{
    return ( MarginLeft + BackRadius * ( 1.0f + Forgiving ) + BackGap ) * dpi / 25.4f;
}

std::vector<PointerS> touchFingers()
{
    std::vector<PointerS> fingers;
    if ( onAndroid() )
    {
        for ( int i = 0; i < GetTouchPointCount(); ++i ) fingers.push_back( { GetTouchPointId( i ), GetTouchPosition( i ) } );
    }
    else if ( IsMouseButtonDown( MOUSE_BUTTON_LEFT ) )
        fingers.push_back( { 0, GetMousePosition() } );
    return fingers;
}

std::vector<TouchControlS> Touch::layout( TouchModeE mode, bool putt, float width, float height, float dpi, Vector4 safe, bool clubs, float hud,
                                          bool concede, float map, bool stroke, bool fav )
{
    std::vector<TouchControlS> out;
    if ( mode == TouchModeE::OFF || mode == TouchModeE::TAP ) return out;
    const float mm = dpi / 25.4f;
    // The usable area: the safe area, and a margin where the thumbs and the system's edge gestures are.
    const float L = std::max( safe.x, 0.0f ) + MarginLeft * mm, T = std::max( safe.y, 0.0f ) + 3.0f * mm;
    const float R = width - std::max( safe.z, 0.0f ) - 4.0f * mm, B = height - std::max( safe.w, 0.0f ) - 5.0f * mm;
    auto        add = [&]( ControlE id, float x, float y, float rMm ) { out.push_back( { id, { x, y }, std::max( rMm, 4.5f ) * mm } ); };
    const float k = hud > 0.0f ? hud : 1.15f * ( height - std::max( safe.y, 0.0f ) - std::max( safe.w, 0.0f ) ) / 800.0f;
    // The drawn swing needs room below its button: as far as the row above it leaves the buttons at the top alone, and it the
    // hole's map (which ends 324 units down).
    const float lift = stroke ? std::clamp( std::min( B - 38.0f * mm - ( T + 10.5f * mm ), B - 24.0f * mm - std::max( safe.y, 0.0f ) - 325.0f * k ), 0.0f, StrokeLift * mm ) : 0.0f;
    if ( mode == TouchModeE::SWING )
    {
        add( ControlE::SWING, R - 12.0f * mm, B - 12.0f * mm - lift, 12.0f );
        return out;
    }
    if ( mode == TouchModeE::MENU_ROWS )
    {
        add( ControlE::BACK, L + BackRadius * mm, T + BackRadius * mm, BackRadius );   // top left: the menus keep their content right of it (menuGutter())
        return out;
    }
    if ( mode == TouchModeE::MENU )
    {
        const float cx = L + 18.0f * mm, cy = B - 20.0f * mm;
        add( ControlE::UP, cx, cy - 12.5f * mm, 7.0f );
        add( ControlE::DOWN, cx, cy + 12.5f * mm, 7.0f );
        add( ControlE::LEFT, cx - 12.5f * mm, cy, 7.0f );
        add( ControlE::RIGHT, cx + 12.5f * mm, cy, 7.0f );
        add( ControlE::OK, R - 11.0f * mm, B - 11.0f * mm, 11.0f );
        add( ControlE::BACK, R - 36.0f * mm, B - 8.0f * mm, 8.0f );
        return out;
    }
    // AIM: the right thumb swings, the left thumb picks the club and the spin.
    const float sx = R - 12.0f * mm, sy = B - 12.0f * mm - ( mode == TouchModeE::AIM ? lift : 0.0f );
    // The small buttons at the top: left of the hole's map (a tablet's is wider than the thumb's reach).
    const float topR = std::min( R, width - std::max( safe.z, 0.0f ) - map + 23.0f * mm );
    if ( mode == TouchModeE::WATCH )
    {
        add( ControlE::PAUSE, topR - 29.0f * mm, T + 5.0f * mm, 5.0f );
        // Not where the swing button was: a thumb that taps on must not give a putt away. Mirrored it stands beside the match's line.
        if ( concede ) add( ControlE::CONCEDE, sx - 25.0f * mm, sy - 14.0f * mm, 8.5f );
        return out;
    }
    add( ControlE::SWING, sx, sy, 12.0f );
    const float rowY = sy - 19.0f * mm;
    if ( !putt )
    {
        const float px = std::min( sx - 14.0f * mm, width - std::max( safe.z, 0.0f ) - map - 7.3f * mm );
        add( ControlE::POWER, px, rowY, 7.0f );
        add( ControlE::SHOT_TYPE, px - RowApart * mm, rowY, 7.0f );   // close: the golfer's head is beside it
    }
    float       y1 = std::max( height * 0.33f, T + 9.0f * mm ), apart = 16.0f * mm, clubMm = 7.0f, spinX = L + SpinMiddle * mm;
    const float pinX = std::max( topR - 68.0f * mm, L + 20.0f * mm );
    if ( pinX - 5.0f * mm < std::max( safe.x, 0.0f ) + 602.0f * k )
    {
        // A screen too narrow for a line beside the hole's panel (holeLineRect() in GameHud.cpp): the drill's or the ghost's
        // stands under it, down to 254 units; the shot panel begins 187 over the bottom. The clubs fit in between.
        const float top = std::max( safe.y, 0.0f ) + 254.0f * k, bottom = height - std::max( safe.w, 0.0f ) - 187.0f * k;
        const float room = ( bottom - top ) / mm, gap = std::clamp( ( room - 18.0f ) / 3.0f, 0.1f, 1.5f );   // millimetres; the gap is over, between and under
        clubMm = std::clamp( ( room - 3.0f * gap ) * 0.25f, 4.5f, 7.0f );
        apart = ( 2.0f * clubMm + gap ) * mm;
        y1 = std::max( y1, std::min( top + ( gap + clubMm ) * mm, ( top + bottom - apart ) * 0.5f ) );
        // The spin circle beside them passes the panels' corners.
        const float r = 11.5f * mm, dy = std::max( 0.0f, std::min( y1 + apart * 0.5f - top, bottom - y1 - apart * 0.5f ) );
        spinX = std::max( spinX, std::max( safe.x, 0.0f ) + 320.0f * k + std::sqrt( std::max( 0.0f, r * r - dy * dy ) ) );
    }
    if ( clubs )
    {
        add( ControlE::CLUB_LONGER, L + clubMm * mm, y1, clubMm );
        add( ControlE::CLUB_SHORTER, L + clubMm * mm, y1 + apart, clubMm );
    }
    add( ControlE::PIN, pinX, T + 5.0f * mm, 5.0f );
    if ( !putt ) add( ControlE::SPIN, spinX, y1 + apart * 0.5f, 11.0f );
    add( ControlE::PAUSE, topR - 29.0f * mm, T + 5.0f * mm, 5.0f );
    add( ControlE::LOOK, topR - 42.0f * mm, T + 5.0f * mm, 5.0f );
    if ( fav && putt )   // the last one: it comes and goes; a full swing's is on the power button
        add( ControlE::FAVOURITE, std::min( sx - 14.0f * mm, width - std::max( safe.z, 0.0f ) - map - 7.3f * mm ), rowY, 7.0f );
    return out;
}

float Touch::golferCornerDetailed( float dpi, float width, bool swings, bool putting, bool mirror )
{
    // What ends where on that side: the swing button alone, the two round it (mirror()) or in their row, the clubs, the ball for the spin.
    const float swing = 4.0f + 24.0f, arc = ArcEnds, row = 4.0f + 12.0f + 14.0f + RowApart + 7.0f;
    const float mm = dpi / 25.4f, map = mirror ? 0.085f * width / mm : 0.0f;   // mirrored, the clubs and that ball come in from the hole's map
    const float ends = putting ? ( swings ? swing : MarginLeft + ( mirror ? 16.0f : 14.0f ) + map ) : !swings ? MarginLeft + SpinMiddle + 11.0f + map : mirror ? arc : row;
    const float half = putting ? 7.0f : GolferWithBag;   // the bag stays off the green
    return std::clamp( 1.0f - 2.0f * ( ends + half ) * mm / std::max( width, 1.0f ), -0.1f, 0.41f );
}

void Touch::mirror( std::vector<TouchControlS> &c, float width, Vector4 safe, float map, float meter )
{
    const auto swing = std::find_if( c.begin(), c.end(), []( const TouchControlS &t ) { return t.m_id == ControlE::SWING; } );   // before the others in the list
    for ( TouchControlS &t : c )
    {
        const bool left = t.m_id == ControlE::CLUB_LONGER || t.m_id == ControlE::CLUB_SHORTER || t.m_id == ControlE::SPIN;
        if ( !left && t.m_id != ControlE::SWING && t.m_id != ControlE::POWER && t.m_id != ControlE::SHOT_TYPE && t.m_id != ControlE::CONCEDE && t.m_id != ControlE::FAVOURITE ) continue;
        t.m_centre.x = std::max( safe.x, 0.0f ) + width - std::max( safe.z, 0.0f ) - t.m_centre.x;
        // The golfer stands on this side now: the two in the row over the swing button go round it, clear of their head.
        if ( swing != c.end() && ( t.m_id == ControlE::POWER || t.m_id == ControlE::SHOT_TYPE || t.m_id == ControlE::FAVOURITE ) )
        {
            const float a = ( t.m_id == ControlE::SHOT_TYPE ? ArcType : ArcPower ) * DegToRad, d = ArcReach / 12.0f * swing->m_radius;
            t.m_centre = { swing->m_centre.x + d * std::cos( a ), swing->m_centre.y - d * std::sin( a ) };
        }
        // The map stands at the right edge: the club buttons come in from it.
        if ( t.m_id == ControlE::CLUB_LONGER || t.m_id == ControlE::CLUB_SHORTER )
            t.m_centre.x = std::min( t.m_centre.x - width * 0.085f, width - std::max( safe.z, 0.0f ) - map - t.m_radius * 1.12f );
    }
    // The spin circle makes room for them, as far as the shot type's button lets it.
    auto find = [&]( ControlE id ) { return std::find_if( c.begin(), c.end(), [id]( const TouchControlS &t ) { return t.m_id == id; } ); };
    const auto spin = find( ControlE::SPIN ), type = find( ControlE::SHOT_TYPE );
    if ( spin == c.end() ) return;
    if ( meter > 0.0f ) spin->m_centre.y = std::min( spin->m_centre.y, meter - spin->m_radius );
    auto beside = [&]( const TouchControlS &o )   // the least distance in x at their distance in y
    {
        const float r = ( spin->m_radius + o.m_radius ) * 1.04f, dy = spin->m_centre.y - o.m_centre.y;
        return r > std::fabs( dy ) ? std::sqrt( r * r - dy * dy ) : 0.0f;
    };
    float x = spin->m_centre.x;
    for ( const ControlE id : { ControlE::CLUB_LONGER, ControlE::CLUB_SHORTER } )
        if ( const auto o = find( id ); o != c.end() ) x = std::min( x, o->m_centre.x - beside( *o ) );
    if ( type != c.end() ) x = std::max( x, std::min( spin->m_centre.x, type->m_centre.x + beside( *type ) ) );
    spin->m_centre.x = x;
    // A very wide map and large text leave it a little less room.
    for ( const ControlE id : { ControlE::CLUB_LONGER, ControlE::CLUB_SHORTER } )
        if ( const auto o = find( id ); o != c.end() )
            spin->m_radius = std::min( spin->m_radius, std::hypot( x - o->m_centre.x, spin->m_centre.y - o->m_centre.y ) - o->m_radius );
    if ( swing == c.end() ) return;
    // ... and so does the golfer, who stands between it and the two round the swing button (golferCornerDetailed()).
    const float mm = swing->m_radius / 12.0f, golfer = std::max( safe.x, 0.0f ) + ( ArcEnds + GolferWithBag + 4.0f ) * mm;
    spin->m_radius = std::min( spin->m_radius, std::max( 8.0f * mm, x - golfer ) );
}

void Touch::init( bool forced )
{
    m_forced = forced;
    m_enabled = forced || onAndroid();
}

void Touch::update( InputS &in, float dt, const TouchViewS &view )
{
    if ( !m_enabled ) return;
    const SafeAreaS s = safeArea();
    process( in, dt, view, touchFingers(), static_cast<float>( GetScreenWidth() ), static_cast<float>( GetScreenHeight() ), screenDpi(),
             { s.m_left, s.m_top, s.m_right, s.m_bottom } );
}

void Touch::process( InputS &in, float dt, const TouchViewS &view, const std::vector<PointerS> &fingers, float width, float height,
                     float dpi, Vector4 safe )
{
    m_view = view;
    m_width = width;
    m_height = height;
    m_dpi = dpi;
    m_safe = safe;
    // A gamepad takes over on a device that has one; the layer comes back at the first touch.
    const bool padInUse = in.m_gamepad && !m_forced && fingers.empty();
    m_visible = view.m_mode != TouchModeE::OFF && !padInUse;
    if ( view.m_mode != m_lastMode )
    {
        m_modeTime = 0.0f;
        if ( view.m_mode == TouchModeE::AIM ) m_hintShown += 1;
        // Fingers down across a change grab nothing new until lifted; only one held for "faster" goes on through the rival's turn.
        auto watching = []( TouchModeE m ) { return m == TouchModeE::WATCH || m == TouchModeE::TAP; };
        for ( TrackS &t : m_tracks )
            if ( t.m_owner != -1 || !watching( view.m_mode ) || !watching( m_lastMode ) ) t.m_owner = -2;
        m_lastMode = view.m_mode;
    }
    m_modeTime += dt;
    const size_t had = m_controls.size();
    const bool   playing = view.m_mode == TouchModeE::AIM || view.m_mode == TouchModeE::SWING || view.m_mode == TouchModeE::WATCH;
    const bool   slim = view.m_slim && playing;
    m_controls = m_visible && slim ? slimLayout( view, width, height, dpi, safe )
                 : m_visible ? layout( view.m_mode, view.m_putt, width, height, dpi, safe, view.m_clubs, view.m_hud, view.m_concede, view.m_map, view.m_stroke, view.m_fav ) : std::vector<TouchControlS>();
    if ( ( view.m_mode == TouchModeE::WATCH || view.m_mode == TouchModeE::AIM ) && m_controls.size() != had )   // the button came or went: no finger may hold another by its number
        for ( TrackS &t : m_tracks )
            if ( t.m_owner >= 0 ) t.m_owner = -2;
    if ( view.m_mirror && playing && !slim )
        mirror( m_controls, width, safe, view.m_map, height - std::max( safe.w, 0.0f ) - 200.0f * view.m_hud );   // the meter with its note (swingMeter())
    for ( bool &d : m_down ) d = false;
    m_spinHeld = false;
    m_spinDot = view.m_impact;

    auto press = [&]( ActionE a, bool pressed, bool down )
    {
        if ( a == ActionE::COUNT ) return;
        const int i = static_cast<int>( a );
        in.m_pressed[i] = in.m_pressed[i] || pressed;
        in.m_down[i] = in.m_down[i] || down;
    };

    // The finger that draws the club is followed from the button through the whole swing, across the change of the mode.
    if ( !view.m_stroke || !m_visible || ( view.m_mode != TouchModeE::AIM && view.m_mode != TouchModeE::SWING ) ) m_strokeId = -1;
    if ( m_strokeId >= 0 )
    {
        const auto f = std::find_if( fingers.begin(), fingers.end(), [this]( const PointerS &p ) { return p.m_id == m_strokeId; } );
        const bool held = f != fingers.end();
        if ( held ) m_strokeAt = { ( f->m_pos.x - m_strokeFrom.x ) / m_strokeRange, ( f->m_pos.y - m_strokeFrom.y ) / m_strokeRange };
        else m_strokeId = -1;
        in.m_stroke = { StrokeDeviceE::FINGER, held, m_strokeAt };
    }

    slimSpin( in, dt, fingers );

    // Forget the fingers that left; follow the new ones.
    for ( size_t i = 0; i < m_tracks.size(); )
    {
        bool still = false;
        for ( const PointerS &f : fingers ) still = still || f.m_id == m_tracks[i].m_id;
        if ( still ) ++i;
        else m_tracks.erase( m_tracks.begin() + static_cast<long>( i ) );
    }
    if ( !m_visible )
    {
        // No controls (the photo mode has its own): a finger that goes down now grabs none when they come back either.
        for ( const PointerS &f : fingers )
            if ( std::none_of( m_tracks.begin(), m_tracks.end(), [&]( const TrackS &t ) { return t.m_id == f.m_id; } ) ) m_tracks.push_back( { f.m_id, -2, f.m_pos, 0.0f } );
        return;
    }
    for ( const PointerS &f : fingers )
    {
        TrackS *tr = nullptr;
        for ( TrackS &t : m_tracks )
            if ( t.m_id == f.m_id ) tr = &t;
        const bool fresh = tr == nullptr;
        if ( fresh )
        {
            m_tracks.push_back( { f.m_id, -1, f.m_pos, 0.0f } );
            tr = &m_tracks.back();
            // Which control did it land on? The nearest one whose rim (a little forgiving) holds it.
            float best = 1e9f;
            for ( size_t k = 0; k < m_controls.size(); ++k )
            {
                if ( !m_controls[k].holds( f.m_pos, Forgiving ) ) continue;
                const float d = std::hypot( f.m_pos.x - m_controls[k].m_centre.x, f.m_pos.y - m_controls[k].m_centre.y ),
                            away = m_controls[k].m_half.x > 0.0f ? 1.05f : d / m_controls[k].m_radius;   // a circle goes before the map
                if ( away < best ) best = away, tr->m_owner = static_cast<int>( k );
            }
        }
        tr->m_age += dt;
        if ( tr->m_owner == -2 ) continue;   // grabbed before a mode change
        const Vector2 delta = { f.m_pos.x - tr->m_last.x, f.m_pos.y - tr->m_last.y };
        tr->m_last = f.m_pos;

        if ( tr->m_owner >= 0 )
        {
            const TouchControlS &c = m_controls[static_cast<size_t>( tr->m_owner )];
            const int            ci = static_cast<int>( c.m_id );
            m_down[ci] = true;
            if ( c.m_id == ControlE::SPIN && slim )
            {
                if ( fresh ) m_spinId = f.m_id, m_spinFrom = f.m_pos, m_spinStart = view.m_impact, m_spinAge = 0.0f, m_spinMoved = false;   // slimSpin() goes on with it
                continue;
            }
            if ( c.m_id == ControlE::SPIN )
            {
                Vector2 t = { ( f.m_pos.x - c.m_centre.x ) / c.m_radius, -( f.m_pos.y - c.m_centre.y ) / c.m_radius };
                const float len = std::hypot( t.x, t.y );
                if ( len > 1.0f ) t = { t.x / len, t.y / len };
                m_spinDot = t;
                m_spinHeld = true;
                // The game moves the impact point by input * 1.6 * dt: ask for exactly the way to the finger.
                if ( dt > 0.0f )
                {
                    in.m_impact.x += ( t.x - view.m_impact.x ) / ( ImpactRate * dt );
                    in.m_impact.y += ( t.y - view.m_impact.y ) / ( ImpactRate * dt );
                }
                continue;
            }
            if ( c.m_id == ControlE::SWING && view.m_stroke )
            {
                if ( fresh )
                {
                    const float mm = dpi / 25.4f;
                    m_strokeId = f.m_id;
                    m_strokeFrom = f.m_pos;
                    m_strokeAt = { 0, 0 };
                    m_strokeRange = std::clamp( height - std::max( safe.w, 0.0f ) - 1.5f * mm - f.m_pos.y, 9.0f * mm, StrokeRange * mm );
                    in.m_stroke = { StrokeDeviceE::FINGER, true, m_strokeAt };
                }
                continue;
            }
            const ActionE a = actionOf( c.m_id );
            bool          pulse = fresh;
            if ( repeats( c.m_id ) )
            {
                float &timer = m_repeat[ci];
                if ( fresh ) timer = 0.4f;
                else if ( ( timer -= dt ) <= 0.0f )
                {
                    timer = 0.13f;
                    pulse = true;
                }
            }
            press( a, pulse, true );
            continue;
        }
        // The scene.
        switch ( view.m_mode )
        {
        case TouchModeE::SWING:
            if ( !view.m_stroke ) press( ActionE::SWING, fresh, true );
            break;
        case TouchModeE::TAP:
            press( ActionE::SWING, fresh, true );
            press( ActionE::SKIP, fresh, true );   // a finger held speeds things up
            break;
        case TouchModeE::WATCH: press( ActionE::SKIP, fresh, true ); break;   // held: the rival plays faster
        case TouchModeE::AIM:
        {
            // Drag to aim: the finger's way across the screen turns the aim; the game turns it at AimRate per unit of input.
            const float rate = view.m_putt ? AimRatePutt : AimRate;
            const float range = view.m_putt ? AimRange * 0.5f : AimRange;
            if ( dt > 0.0f && width > 0.0f ) in.m_aim += delta.x / width * range / ( rate * dt );
            break;
        }
        default: break;
        }
    }
}

void Touch::draw( const Ui &ui ) const
{
    if ( !m_enabled || !m_visible ) return;
    if ( m_view.m_slim && ( m_lastMode == TouchModeE::AIM || m_lastMode == TouchModeE::SWING || m_lastMode == TouchModeE::WATCH ) )
    {
        drawSlim( ui );
        return;
    }
    const Color ink = { 252, 249, 240, 255 };
    for ( const TouchControlS &c : m_controls )
    {
        const bool  held = m_down[static_cast<int>( c.m_id )];
        const float r = c.m_radius;
        Color       fill = { 40, 52, 40, held ? static_cast<unsigned char>( 170 ) : static_cast<unsigned char>( 105 ) };
        Color       ring = { 252, 249, 240, held ? static_cast<unsigned char>( 255 ) : static_cast<unsigned char>( 190 ) };
        if ( c.m_id == ControlE::SWING || c.m_id == ControlE::OK ) fill = { 70, 140, 62, held ? static_cast<unsigned char>( 225 ) : static_cast<unsigned char>( 170 ) };
        if ( c.m_id == ControlE::CONCEDE ) fill = { 214, 116, 84, held ? static_cast<unsigned char>( 235 ) : static_cast<unsigned char>( 200 ) };
        if ( ( c.m_id == ControlE::POWER && ( m_view.m_powerOn || m_view.m_favOn ) ) || ( c.m_id == ControlE::FAVOURITE && m_view.m_favOn ) ) fill = { 232, 140, 40, 215 };
        if ( c.m_id == ControlE::POWER && !m_view.m_powerOn && !m_view.m_powerAvail && !m_view.m_fav ) ring.a = 90;
        if ( c.m_id == ControlE::SPIN )
        {
            // A ball seen from behind: the dot is where the club meets it.
            DrawCircleV( c.m_centre, r, { 246, 244, 236, held ? static_cast<unsigned char>( 215 ) : static_cast<unsigned char>( 160 ) } );
            DrawRing( c.m_centre, r * 0.96f, r, 0.0f, 360.0f, 48, { 60, 70, 60, 200 } );
            DrawCircleLinesV( c.m_centre, r * 0.5f, { 120, 130, 120, 120 } );
            DrawLineEx( { c.m_centre.x - r * 0.9f, c.m_centre.y }, { c.m_centre.x + r * 0.9f, c.m_centre.y }, 1.5f, { 120, 130, 120, 110 } );
            DrawLineEx( { c.m_centre.x, c.m_centre.y - r * 0.9f }, { c.m_centre.x, c.m_centre.y + r * 0.9f }, 1.5f, { 120, 130, 120, 110 } );
            ui.text( L( "Effet", "Spin" ), c.m_centre.x, c.m_centre.y + r * 0.42f, r * 0.34f, { 60, 70, 60, 230 }, AlignE::CENTER );   // in it: below is the club's panel
            const Vector2 dot = { c.m_centre.x + m_spinDot.x * r * 0.82f, c.m_centre.y - m_spinDot.y * r * 0.82f };
            DrawCircleV( dot, r * 0.17f, { 232, 120, 40, 255 } );
            DrawCircleLinesV( dot, r * 0.17f, { 255, 255, 255, 255 } );
            continue;
        }
        DrawCircleV( c.m_centre, r, fill );
        DrawRing( c.m_centre, r * 0.93f, r, 0.0f, 360.0f, 48, ring );
        const auto label = [&]( const char *text, float size )
        { ui.text( text, c.m_centre.x, c.m_centre.y - size * 0.62f, size, ink, AlignE::CENTER ); };
        const auto star = []( Vector2 at, float outer )   // the shot of one's own
        {
            Vector2 p[12];
            p[0] = at;
            for ( int k = 0; k <= 10; ++k )
            {
                const float a = 1.5707963f + static_cast<float>( k ) * 0.62831853f, q = outer * ( k % 2 ? 0.42f : 1.0f );
                p[k + 1] = { at.x + std::cos( a ) * q, at.y - std::sin( a ) * q };
            }
            DrawTriangleFan( p, 12, { 255, 222, 120, 255 } );
        };
        switch ( c.m_id )
        {
        case ControlE::SWING:
            label( m_view.m_stroke ? L( "Ziehen", "Drag" ) : L( "Schlag", "Swing" ), r * 0.46f );
            if ( m_view.m_stroke )   // the way back: an arrowhead under the word
                DrawTriangle( { c.m_centre.x - r * 0.2f, c.m_centre.y + r * 0.42f }, { c.m_centre.x, c.m_centre.y + r * 0.64f }, { c.m_centre.x + r * 0.2f, c.m_centre.y + r * 0.42f }, ink );
            break;
        case ControlE::FAVOURITE: star( c.m_centre, r * 0.62f ); break;
        case ControlE::OK: label( "OK", r * 0.62f ); break;
        case ControlE::CONCEDE:
            ui.text( L( "Putt", "Concede" ), c.m_centre.x, c.m_centre.y - r * 0.42f, r * 0.38f, ink, AlignE::CENTER );
            ui.text( L( "schenken", "the putt" ), c.m_centre.x, c.m_centre.y + r * 0.02f, r * 0.38f, ink, AlignE::CENTER );
            break;
        case ControlE::BACK: label( L( "Zurück", "Back" ), r * 0.42f ); break;
        case ControlE::CLUB_LONGER: label( "+", r * 1.1f ); break;
        case ControlE::CLUB_SHORTER: label( "-", r * 1.1f ); break;
        case ControlE::SHOT_TYPE: label( L( "Typ", "Type" ), r * 0.58f ); break;
        case ControlE::POWER:   // the power shot and, when it is full, the favourite: one after the other
            if ( m_view.m_favOn ) star( c.m_centre, r * 0.62f );
            else label( "Power", r * 0.48f );
            if ( m_view.m_fav && !m_view.m_favOn ) star( { c.m_centre.x + r * 0.68f, c.m_centre.y - r * 0.68f }, r * 0.34f );
            break;
        case ControlE::LOOK: label( L( "Blick", "Look" ), r * 0.5f ); break;
        case ControlE::PIN:
        {
            // A flag on a pole, drawn (the font has no such glyph).
            const Vector2 p = c.m_centre;
            DrawLineEx( { p.x - r * 0.2f, p.y + r * 0.45f }, { p.x - r * 0.2f, p.y - r * 0.5f }, r * 0.09f, ink );
            DrawTriangle( { p.x - r * 0.2f, p.y - r * 0.5f }, { p.x - r * 0.2f, p.y - r * 0.02f }, { p.x + r * 0.42f, p.y - r * 0.26f }, { 222, 98, 86, 255 } );
            break;
        }
        case ControlE::PAUSE:
        {
            const float bw = r * 0.22f, bh = r * 0.8f;
            DrawRectangleRounded( { c.m_centre.x - r * 0.34f, c.m_centre.y - bh * 0.5f, bw, bh }, 0.4f, 4, ink );
            DrawRectangleRounded( { c.m_centre.x + r * 0.12f, c.m_centre.y - bh * 0.5f, bw, bh }, 0.4f, 4, ink );
            break;
        }
        case ControlE::UP:
        case ControlE::DOWN:
        case ControlE::LEFT:
        case ControlE::RIGHT:
        {
            const float   k = r * 0.5f;
            const Vector2 o = c.m_centre;
            if ( c.m_id == ControlE::UP ) DrawTriangle( { o.x, o.y - k }, { o.x - k, o.y + k * 0.7f }, { o.x + k, o.y + k * 0.7f }, ink );
            if ( c.m_id == ControlE::DOWN ) DrawTriangle( { o.x - k, o.y - k * 0.7f }, { o.x, o.y + k }, { o.x + k, o.y - k * 0.7f }, ink );
            if ( c.m_id == ControlE::LEFT ) DrawTriangle( { o.x - k, o.y }, { o.x + k * 0.7f, o.y + k }, { o.x + k * 0.7f, o.y - k }, ink );
            if ( c.m_id == ControlE::RIGHT ) DrawTriangle( { o.x + k, o.y }, { o.x - k * 0.7f, o.y - k }, { o.x - k * 0.7f, o.y + k }, ink );
            break;
        }
        default: break;
        }
    }
    // The first times: how to aim (between the pin's label and the swing's panel, beside the golfer and the large ball).
    if ( m_lastMode == TouchModeE::AIM && m_hintShown <= 3 && m_modeTime < 5.0f )
    {
        const float a = std::clamp( 5.0f - m_modeTime, 0.0f, 1.0f );
        const float s = m_height / 800.0f;
        ui.text( L( "<   Wischen zum Zielen   >", "<   Swipe to aim   >" ), m_width * ( m_view.m_mirror ? 0.44f : 0.62f ), m_height * 0.57f, 30.0f * s,
                 { 255, 255, 255, static_cast<unsigned char>( 230.0f * a ) }, AlignE::CENTER );
    }
}

}   // namespace evergreen
