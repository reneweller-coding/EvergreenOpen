/**
 * @file Minigolf.cpp
 * @brief The minigolf ball's physics on a lane (felt, height pieces, rails, posts, the cup, the pond, the windmill's
 *        sails), the way left to the cup round the rails, and the planner.
 * @author Rene Weller
 */
#include "Minigolf.h"

#include <cmath>
#include <map>
#include <mutex>

namespace evergreen
{

namespace
{

constexpr float SlopeAcc = 9.81f * 5.0f / 7.0f;   ///< a rolling ball on a slope (solid sphere)
constexpr float Capture = 1.35f;                 ///< the cup takes a ball slower than this (m/s)
constexpr float FieldCell = 0.04f;               ///< the way-left grid (m)
constexpr float GridCell = 0.25f;                ///< the rails' lookup grid (m)

/** @return the point on a segment nearest to p */
Vector2 closestOn( Vector2 a, Vector2 b, Vector2 p )
{
    const Vector2 ab = b - a;
    const float   l2 = ab.x * ab.x + ab.y * ab.y;
    const float   t = l2 > 1e-9f ? clampf( ( ( p.x - a.x ) * ab.x + ( p.y - a.y ) * ab.y ) / l2, 0.0f, 1.0f ) : 0.0f;
    return a + ab * t;
}

/** @return a point lies inside a polygon (ray casting) */
bool inPolygon( const std::vector<Vector2> &poly, Vector2 p )
{
    bool         in = false;
    const size_t n = poly.size();
    for ( size_t i = 0, j = n - 1; i < n; j = i++ )
    {
        const Vector2 &a = poly[i], &b = poly[j];
        if ( ( a.y > p.y ) != ( b.y > p.y ) && p.x < ( b.x - a.x ) * ( p.y - a.y ) / ( b.y - a.y ) + a.x ) in = !in;
    }
    return in;
}

/** @return the distance from p to the polygon's edge */
float edgeDistance( const std::vector<Vector2> &poly, Vector2 p )
{
    float        d = 1e9f;
    const size_t n = poly.size();
    for ( size_t i = 0, j = n - 1; i < n; j = i++ ) d = std::min( d, Vector2Distance( p, closestOn( poly[j], poly[i], p ) ) );
    return d;
}

/** @return the wrapped angle in -pi .. pi */
float wrapPi( float a )
{
    return std::remainder( a, 2.0f * Pi );
}

/** @brief Bounces the ball off a circle of radius r round c (a post, a segment's nearest point). */
bool bounceOff( MiniBallS &b, Vector2 &np, Vector2 c, float r, float bounce, MiniEventE kind, std::vector<MiniEventS> *events )
{
    const Vector2 d = np - c;
    const float   dist = Vector2Length( d );
    if ( dist >= r || dist < 1e-7f ) return false;
    const Vector2 n = d / dist;
    np = c + n * ( r + 1e-4f );
    const float vn = Vector2DotProduct( b.m_vel, n );
    if ( vn < 0.0f )
    {
        const Vector2 vt = b.m_vel - n * vn;
        b.m_vel = vt * 0.94f - n * ( vn * bounce );
        if ( events && -vn > 0.15f ) events->push_back( { kind, np, clampf( -vn / MiniMaxSpeed, 0.0f, 1.0f ) } );
    }
    return true;
}

/** @brief The sail across the windmill's door while it hangs there. */
MiniSegS sailSeg( const MiniHoleS &h )
{
    MiniSegS s;
    s.m_a = { h.m_millDoor.x - h.m_millHalf - 0.06f, h.m_millDoor.y - 0.07f };
    s.m_b = { h.m_millDoor.x + h.m_millHalf + 0.06f, h.m_millDoor.y - 0.07f };
    s.m_half = 0.02f;
    s.m_bounce = 0.45f;
    return s;
}

/** @brief The way-left field of a lane. */
struct FieldS
{
    Vector2            m_min{};
    int                m_nx = 0, m_nz = 0;
    std::vector<float> m_d;
};

std::mutex                    g_fieldLock;
std::map<std::string, FieldS> g_fields;   ///< per lane (by its name: the shape in the lane's own frame)

/** @return the field of a lane (made on first use) */
const FieldS &fieldOf( const MiniHoleS &h )
{
    std::lock_guard<std::mutex> lock( g_fieldLock );
    auto                        it = g_fields.find( h.m_nameEn );
    if ( it != g_fields.end() ) return it->second;
    FieldS         &f = g_fields[h.m_nameEn];
    const Rectangle r = h.bounds();
    f.m_min = { r.x - 0.1f, r.y - 0.1f };
    f.m_nx = static_cast<int>( ( r.width + 0.2f ) / FieldCell ) + 1;
    f.m_nz = static_cast<int>( ( r.height + 0.2f ) / FieldCell ) + 1;
    const int n = f.m_nx * f.m_nz;
    f.m_d.assign( n, 1e9f );
    std::vector<char> open( n, 0 );
    for ( int j = 0; j < f.m_nz; ++j )
        for ( int i = 0; i < f.m_nx; ++i )
        {
            const Vector2 p = f.m_min + Vector2{ i * FieldCell, j * FieldCell };
            bool          ok = h.onFloor( p, BallRadius * 0.6f );
            for ( const MiniSegS &s : h.m_rails )
                if ( ok && Vector2Distance( p, closestOn( s.m_a, s.m_b, p ) ) < BallRadius + s.m_half ) ok = false;
            for ( const MiniPostS &q : h.m_posts )
                if ( ok && Vector2Distance( p, q.m_c ) < BallRadius + q.m_r ) ok = false;
            for ( const Vector3 &w : h.m_water )
                if ( ok && Vector2Distance( p, { w.x, w.y } ) < w.z + BallRadius ) ok = false;
            open[j * f.m_nx + i] = ok ? 1 : 0;
        }
    // Dijkstra from the cup over the open cells (8 neighbours).
    auto cellOf = [&]( Vector2 p )
    {
        const int i = std::clamp( static_cast<int>( std::lround( ( p.x - f.m_min.x ) / FieldCell ) ), 0, f.m_nx - 1 );
        const int j = std::clamp( static_cast<int>( std::lround( ( p.y - f.m_min.y ) / FieldCell ) ), 0, f.m_nz - 1 );
        return j * f.m_nx + i;
    };
    std::vector<std::pair<float, int>> heap;
    const int                          start = cellOf( h.m_cup );
    f.m_d[start] = 0.0f;
    open[start] = 1;
    heap.push_back( { 0.0f, start } );
    auto cmp = []( const std::pair<float, int> &a, const std::pair<float, int> &b ) { return a.first > b.first; };
    static const int   di[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, dj[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
    static const float dc[8] = { 1, 1, 1, 1, 1.41421f, 1.41421f, 1.41421f, 1.41421f };
    while ( !heap.empty() )
    {
        std::pop_heap( heap.begin(), heap.end(), cmp );
        const auto [d, c] = heap.back();
        heap.pop_back();
        if ( d > f.m_d[c] ) continue;
        const int ci = c % f.m_nx, cj = c / f.m_nx;
        for ( int k = 0; k < 8; ++k )
        {
            const int i = ci + di[k], j = cj + dj[k];
            if ( i < 0 || j < 0 || i >= f.m_nx || j >= f.m_nz ) continue;
            const int q = j * f.m_nx + i;
            if ( !open[q] ) continue;
            const float nd = d + dc[k] * FieldCell;
            if ( nd < f.m_d[q] )
            {
                f.m_d[q] = nd;
                heap.push_back( { nd, q } );
                std::push_heap( heap.begin(), heap.end(), cmp );
            }
        }
    }
    return f;
}

/** @return the cost of where a stroke ended */
float endCost( const MiniHoleS &h, const MiniBallS &b, bool escaped )
{
    if ( escaped ) return 1000.0f;
    if ( b.m_phase == MiniPhaseE::HOLED ) return 0.0f;
    if ( b.m_phase == MiniPhaseE::WATER ) return 60.0f;
    const float w = miniWayLeft( h, b.m_pos );
    return w > 1e8f ? 50.0f : 0.25f + w;
}

}   // namespace

float MiniHoleS::height( Vector2 p ) const
{
    float y = 0.0f;
    for ( const MiniShapeS &s : m_shapes )
    {
        switch ( s.m_kind )
        {
        case MiniShapeE::WAVE:
            if ( p.y > s.m_z0 && p.y < s.m_z1 )
            {
                const float u = ( p.y - s.m_z0 ) / ( s.m_z1 - s.m_z0 ) * static_cast<float>( s.m_count );
                y += s.m_amp * 0.5f * ( 1.0f - std::cos( 2.0f * Pi * u ) );
            }
            break;
        case MiniShapeE::RAMP:
            if ( p.y >= s.m_z1 ) y += s.m_amp;
            else if ( p.y > s.m_z0 ) y += s.m_amp * smooth01( ( p.y - s.m_z0 ) / ( s.m_z1 - s.m_z0 ) );
            break;
        case MiniShapeE::BOWL:
        {
            const float d = Vector2Distance( p, s.m_c );
            if ( d < s.m_r ) y -= s.m_amp * ( 1.0f - d / s.m_r );
            break;
        }
        case MiniShapeE::ARCH:
            if ( p.y > s.m_z0 && p.y < s.m_z1 && std::fabs( p.x - s.m_c.x ) < s.m_r ) y += s.m_amp * std::sin( Pi * ( p.y - s.m_z0 ) / ( s.m_z1 - s.m_z0 ) );
            break;
        }
    }
    return y;
}

Vector2 MiniHoleS::slope( Vector2 p ) const
{
    const float e = 0.004f;
    return { ( height( { p.x + e, p.y } ) - height( { p.x - e, p.y } ) ) / ( 2.0f * e ), ( height( { p.x, p.y + e } ) - height( { p.x, p.y - e } ) ) / ( 2.0f * e ) };
}

bool MiniHoleS::onFloor( Vector2 p, float inset ) const
{
    auto inside = [&]( Vector2 q )
    {
        for ( const std::vector<Vector2> &poly : m_floor )
            if ( inPolygon( poly, q ) ) return true;
        return false;
    };
    if ( inset > 0.0f )
    {
        // Inside the pieces' union and that far from its edge: the point and a ring round it all inside.
        if ( !inside( p ) ) return false;
        for ( int k = 0; k < 8; ++k )
            if ( !inside( p + Vector2{ std::cos( k * Pi * 0.25f ), std::sin( k * Pi * 0.25f ) } * inset ) ) return false;
        return true;
    }
    if ( inside( p ) ) return true;
    for ( const std::vector<Vector2> &poly : m_floor )
        if ( edgeDistance( poly, p ) < -inset ) return true;
    return false;
}

float MiniHoleS::millAngle( float t ) const
{
    return m_mill ? 2.0f * Pi * t / m_millPeriod + 0.3f : 0.0f;
}

bool MiniHoleS::millBlocks( float t ) const
{
    if ( !m_mill || t < 0.0f ) return false;
    const float a = millAngle( t );
    for ( int k = 0; k < 4; ++k )
        if ( std::fabs( wrapPi( a + k * Pi * 0.5f - Pi ) ) < 0.22f ) return true;
    return false;
}

Rectangle MiniHoleS::bounds() const
{
    float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
    for ( const std::vector<Vector2> &poly : m_floor )
        for ( const Vector2 &p : poly ) x0 = std::min( x0, p.x ), x1 = std::max( x1, p.x ), z0 = std::min( z0, p.y ), z1 = std::max( z1, p.y );
    return { x0, z0, x1 - x0, z1 - z0 };
}

void miniPrepare( MiniHoleS &h )
{
    // Every rail in the cells its reach (the ball's radius, its thickness and a margin) touches.
    const Rectangle r = h.bounds();
    h.m_gridArea = { r.x - 0.5f, r.y - 0.5f, r.width + 1.0f, r.height + 1.0f };
    h.m_gridW = static_cast<int>( std::ceil( h.m_gridArea.width / GridCell ) );
    h.m_gridH = static_cast<int>( std::ceil( h.m_gridArea.height / GridCell ) );
    h.m_grid.assign( static_cast<size_t>( h.m_gridW * h.m_gridH ), {} );
    for ( size_t k = 0; k < h.m_rails.size(); ++k )
    {
        const MiniSegS &s = h.m_rails[k];
        const float     reach = BallRadius + s.m_half + 0.06f;
        for ( int j = 0; j < h.m_gridH; ++j )
            for ( int i = 0; i < h.m_gridW; ++i )
            {
                const Vector2 c = { h.m_gridArea.x + ( i + 0.5f ) * GridCell, h.m_gridArea.y + ( j + 0.5f ) * GridCell };
                if ( Vector2Distance( c, closestOn( s.m_a, s.m_b, c ) ) < reach + GridCell * 0.7072f ) h.m_grid[j * h.m_gridW + i].push_back( static_cast<int>( k ) );
            }
    }
}

void miniStrike( MiniBallS &b, float aim, float power )
{
    const float s = clampf( power, 0.0f, 1.05f ) * MiniMaxSpeed;
    b.m_vel = { std::sin( aim ) * s, std::cos( aim ) * s };
    b.m_phase = s > 0.01f ? MiniPhaseE::ROLL : MiniPhaseE::REST;
    b.m_time = 0.0f;
}

void miniStep( MiniBallS &b, const MiniHoleS &h, float t, std::vector<MiniEventS> *events, bool *escaped )
{
    if ( b.m_phase != MiniPhaseE::ROLL ) return;
    const bool blocked = h.millBlocks( t );
    for ( int sub = 0; sub < 2; ++sub )
    {
        const float   d = MiniStep * 0.5f;
        const Vector2 acc = h.slope( b.m_pos ) * -SlopeAcc;
        b.m_vel = b.m_vel + acc * d;
        float sp = Vector2Length( b.m_vel );
        const float fr = MiniRollDecel * d;
        b.m_vel = sp <= fr ? Vector2{ 0.0f, 0.0f } : b.m_vel * ( ( sp - fr ) / sp );
        sp = Vector2Length( b.m_vel );
        if ( sp < 0.012f && Vector2Length( acc ) <= MiniRollDecel * 1.02f )
        {
            b.m_vel = { 0.0f, 0.0f };
            b.m_phase = MiniPhaseE::REST;
            if ( events ) events->push_back( { MiniEventE::REST, b.m_pos, 0.0f } );
            return;
        }
        const Vector2 old = b.m_pos;
        Vector2       np = old + b.m_vel * d;
        if ( h.m_gridW > 0 )
        {
            const int ci = std::clamp( static_cast<int>( ( np.x - h.m_gridArea.x ) / GridCell ), 0, h.m_gridW - 1 );
            const int cj = std::clamp( static_cast<int>( ( np.y - h.m_gridArea.y ) / GridCell ), 0, h.m_gridH - 1 );
            for ( int i : h.m_grid[cj * h.m_gridW + ci] )
            {
                const MiniSegS &s = h.m_rails[i];
                bounceOff( b, np, closestOn( s.m_a, s.m_b, np ), BallRadius + s.m_half, s.m_bounce, MiniEventE::RAIL, events );
            }
        }
        else
            for ( const MiniSegS &s : h.m_rails ) bounceOff( b, np, closestOn( s.m_a, s.m_b, np ), BallRadius + s.m_half, s.m_bounce, MiniEventE::RAIL, events );
        for ( const MiniPostS &q : h.m_posts ) bounceOff( b, np, q.m_c, BallRadius + q.m_r, 0.7f, MiniEventE::POST, events );
        if ( blocked )
        {
            const MiniSegS s = sailSeg( h );
            // Only a ball in front of the sail is pushed back (the sail sweeps down in front of the door).
            if ( np.y < s.m_a.y + 0.02f ) bounceOff( b, np, closestOn( s.m_a, s.m_b, np ), BallRadius + s.m_half, s.m_bounce, MiniEventE::SAIL, events );
        }
        // The cup: a slow ball drops, a fast one skips over the rim.
        const float dc = Vector2Distance( np, h.m_cup ), dOld = Vector2Distance( old, h.m_cup );
        if ( dc < CupRadius - BallRadius * 0.25f )
        {
            if ( sp < Capture * ( 1.0f - 0.35f * dc / CupRadius ) )
            {
                b.m_pos = h.m_cup;
                b.m_vel = { 0.0f, 0.0f };
                b.m_phase = MiniPhaseE::HOLED;
                if ( events ) events->push_back( { MiniEventE::CUP, h.m_cup, clampf( sp / Capture, 0.2f, 1.0f ) } );
                return;
            }
            if ( dOld >= CupRadius - BallRadius * 0.25f )
            {
                b.m_vel = b.m_vel * 0.82f;
                if ( events ) events->push_back( { MiniEventE::LIP, np, clampf( sp / MiniMaxSpeed, 0.0f, 1.0f ) } );
            }
        }
        for ( const Vector3 &w : h.m_water )
            if ( Vector2Distance( np, { w.x, w.y } ) < w.z )
            {
                b.m_pos = np;
                b.m_vel = { 0.0f, 0.0f };
                b.m_phase = MiniPhaseE::WATER;
                if ( events ) events->push_back( { MiniEventE::WATER, np, 1.0f } );
                return;
            }
        const bool bridge = h.m_bridge.width > 0.0f && np.x > h.m_bridge.x && np.x < h.m_bridge.x + h.m_bridge.width && np.y > h.m_bridge.y &&
                            np.y < h.m_bridge.y + h.m_bridge.height;
        if ( bridge && !b.m_onBridge && events ) events->push_back( { MiniEventE::BRIDGE, np, clampf( sp / MiniMaxSpeed, 0.1f, 1.0f ) } );
        b.m_onBridge = bridge;
        if ( !h.onFloor( np, -0.004f ) )
        {
            // Never off the felt: back where it was, turned round (counted: the suite wants none).
            if ( escaped ) *escaped = true;
            np = old;
            b.m_vel = b.m_vel * -0.5f;
        }
        b.m_spin += Vector2Distance( old, np ) / BallRadius;
        b.m_pos = np;
    }
    b.m_time += MiniStep;
    if ( b.m_time > 45.0f )
    {
        b.m_vel = { 0.0f, 0.0f };
        b.m_phase = MiniPhaseE::REST;
    }
}

void miniSimulate( MiniBallS &b, const MiniHoleS &h, float t0, bool *escaped, float maxTime )
{
    float t = t0;
    while ( b.m_phase == MiniPhaseE::ROLL && b.m_time < maxTime )
    {
        miniStep( b, h, t0 < 0.0f ? -1.0f : t, nullptr, escaped );
        t += MiniStep;
    }
    if ( b.m_phase == MiniPhaseE::ROLL ) b.m_phase = MiniPhaseE::REST;
}

float miniWayLeft( const MiniHoleS &h, Vector2 p )
{
    const FieldS &f = fieldOf( h );
    const float   fx = ( p.x - f.m_min.x ) / FieldCell, fz = ( p.y - f.m_min.y ) / FieldCell;
    const int     i0 = std::clamp( static_cast<int>( std::floor( fx ) ), 0, f.m_nx - 1 ), j0 = std::clamp( static_cast<int>( std::floor( fz ) ), 0, f.m_nz - 1 );
    // The nearest open cell round the point (a ball resting against a rail sits in a closed one).
    float best = 1e9f;
    for ( int r = 0; r <= 3 && best > 1e8f; ++r )
        for ( int j = j0 - r; j <= j0 + 1 + r; ++j )
            for ( int i = i0 - r; i <= i0 + 1 + r; ++i )
            {
                if ( i < 0 || j < 0 || i >= f.m_nx || j >= f.m_nz ) continue;
                const float d = f.m_d[j * f.m_nx + i];
                if ( d > 1e8f ) continue;
                best = std::min( best, d + Vector2Distance( p, f.m_min + Vector2{ i * FieldCell, j * FieldCell } ) );
            }
    return best;
}

MiniPlanS miniPlan( const MiniHoleS &h, Vector2 from, int aimSteps, int powerSteps )
{
    // Every direction round the circle at every power: the strokes that hole, the one among them whose neighbours hole
    // too (a little error forgiven); else the one that leaves the shortest way. Then the same once more, finer, round
    // the best.
    auto grid = [&]( float aim0, float aimSpan, int na, float p0, float p1, int np, bool wrap, MiniPlanS &best, float &bestScore )
    {
        std::vector<float> cost( static_cast<size_t>( na * np ) );
        auto aimOf = [&]( int a ) { return wrap ? aim0 + aimSpan * a / na : aim0 + aimSpan * ( a / static_cast<float>( na - 1 ) - 0.5f ); };
        auto powOf = [&]( int p ) { return p0 + ( p1 - p0 ) * p / std::max( 1, np - 1 ); };
        for ( int a = 0; a < na; ++a )
            for ( int p = 0; p < np; ++p )
            {
                MiniBallS b;
                b.m_pos = from;
                miniStrike( b, aimOf( a ), powOf( p ) );
                bool esc = false;
                miniSimulate( b, h, -1.0f, &esc );
                cost[a * np + p] = endCost( h, b, esc );
            }
        for ( int a = 0; a < na; ++a )
            for ( int p = 0; p < np; ++p )
            {
                const float c = cost[a * np + p];
                float       score;
                if ( c == 0.0f )
                {
                    // Holed: the more neighbours hole too, the better; then the gentler the stroke.
                    int around = 0;
                    for ( int da = -1; da <= 1; ++da )
                        for ( int dp = -1; dp <= 1; ++dp )
                        {
                            const int aa = wrap ? ( a + da + na ) % na : std::clamp( a + da, 0, na - 1 ), pp = std::clamp( p + dp, 0, np - 1 );
                            around += cost[aa * np + pp] == 0.0f ? 1 : 0;
                        }
                    score = -static_cast<float>( around ) + 0.05f * powOf( p );
                }
                else
                {
                    // A stroke that ends near others' good ends is safer: the mean of its power neighbours.
                    const float c0 = cost[a * np + std::max( 0, p - 1 )], c1 = cost[a * np + std::min( np - 1, p + 1 )];
                    score = c * 0.6f + ( c0 + c1 ) * 0.2f;
                }
                if ( score < bestScore )
                {
                    bestScore = score;
                    best.m_aim = aimOf( a );
                    best.m_power = powOf( p );
                    best.m_cost = c;
                    best.m_holes = c == 0.0f;
                }
            }
    };
    const float toCup = std::atan2( h.m_cup.x - from.x, h.m_cup.y - from.y );
    const int   na = std::max( 8, aimSteps ), np = std::max( 4, powerSteps );
    MiniPlanS   best;
    float       bestScore = 1e9f;
    grid( toCup, 2.0f * Pi, na, 0.06f, 1.0f, np, true, best, bestScore );
    if ( !best.m_holes )
    {
        // Nothing holes on the coarse grid: a finer look round the best (a few degrees, a few hundredths of power).
        const float aimStep = 2.0f * Pi / na, powStep = 0.94f / ( np - 1 );
        MiniPlanS   fine;
        float       fineScore = 1e9f;
        grid( best.m_aim, aimStep * 1.6f, 9, std::max( 0.03f, best.m_power - powStep * 0.8f ), std::min( 1.0f, best.m_power + powStep * 0.8f ), 7, false, fine, fineScore );
        if ( fine.m_cost < best.m_cost ) best = fine;
    }
    best.m_aim = wrapPi( best.m_aim );
    return best;
}

MiniPlanS miniPlanPower( const MiniHoleS &h, Vector2 from, float aim )
{
    MiniPlanS best;
    best.m_aim = aim;
    for ( int p = 0; p < 40; ++p )
    {
        const float power = 0.04f + 0.96f * p / 39.0f;
        MiniBallS   b;
        b.m_pos = from;
        miniStrike( b, aim, power );
        bool esc = false;
        miniSimulate( b, h, -1.0f, &esc );
        const float c = endCost( h, b, esc );
        // A little past the cup is better than short of it: the lower power wins only clearly.
        if ( c < best.m_cost - 0.02f )
        {
            best.m_cost = c;
            best.m_power = power;
            best.m_holes = c == 0.0f;
        }
    }
    if ( best.m_holes )
    {
        // The middle of the powers that hole.
        float lo = best.m_power, hi = best.m_power;
        for ( float q = best.m_power + 0.01f; q <= 1.0f; q += 0.01f )
        {
            MiniBallS b;
            b.m_pos = from;
            miniStrike( b, aim, q );
            miniSimulate( b, h, -1.0f );
            if ( b.m_phase != MiniPhaseE::HOLED ) break;
            hi = q;
        }
        best.m_power = ( lo + hi ) * 0.5f;
    }
    return best;
}

float miniStrikeTime( const MiniHoleS &h, Vector2 from, const MiniPlanS &plan, float t0 )
{
    if ( !h.m_mill ) return t0;
    MiniBallS open;
    open.m_pos = from;
    miniStrike( open, plan.m_aim, plan.m_power );
    miniSimulate( open, h, -1.0f );
    const float want = endCost( h, open, false );
    for ( float dt = 0.0f; dt < h.m_millPeriod; dt += 0.05f )
    {
        MiniBallS b;
        b.m_pos = from;
        miniStrike( b, plan.m_aim, plan.m_power );
        miniSimulate( b, h, t0 + dt );
        if ( endCost( h, b, false ) <= want + 0.05f ) return t0 + dt;
    }
    return t0;
}

}   // namespace evergreen
