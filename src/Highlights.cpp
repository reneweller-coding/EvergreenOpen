/**
 * @file Highlights.cpp
 * @brief Judging, keeping and choosing the best shots; the cameras' places.
 * @author Rene Weller
 */
#include "Highlights.h"

#include "Lang.h"
#include "Ui.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr float HeadUp = 1.0f;      ///< the golfer's middle over the ground (m)
constexpr float Clearance = 0.4f;   ///< a camera stands at least this far over the ground (m)

/** @return the distance on the ground */
float flat( Vector3 a, Vector3 b )
{
    return std::sqrt( ( a.x - b.x ) * ( a.x - b.x ) + ( a.z - b.z ) * ( a.z - b.z ) );
}

/** @return the ground or the water over it */
float floorAt( const Terrain &t, float x, float z )
{
    return std::max( t.heightAt( x, z ), t.waterLevelAt( x, z ) );
}

/**
 * @param[in] t     a tree
 * @param[in] p     a point
 * @param[in] room  kept free round it (m)
 * @return the point is in the crown or the trunk, or nearer than that
 */
bool inTree( const TreeS &t, Vector3 p, float room )
{
    const float y = p.y - t.m_pos.y;
    if ( y < -1.0f || y > std::max( t.m_crownHi, t.m_trunkTop ) + room ) return false;
    const float tx = p.x - t.m_pos.x, tz = p.z - t.m_pos.z, trunk = t.m_trunk + room;
    if ( y < std::max( t.m_trunkTop, t.m_crownLo ) + room && tx * tx + tz * tz < trunk * trunk ) return true;
    // The crown at this height and, with the room, a little above and below.
    const float reach =
        std::max( crownReach( t, y ), std::max( crownReach( t, y - room ), crownReach( t, y + room ) ) );
    if ( reach <= 0.0f ) return false;
    const float cx = tx - t.m_crownOff.x, cz = tz - t.m_crownOff.y;
    return cx * cx + cz * cz < ( reach + room ) * ( reach + room );
}

/** @return a direction turned on the ground (rad) */
Vector3 turned( Vector3 d, float a )
{
    return { d.x * std::cos( a ) - d.z * std::sin( a ), 0.0f, d.x * std::sin( a ) + d.z * std::cos( a ) };
}

/** @brief What a camera has to show. */
struct WishS
{
    Vector3              m_centre{};   ///< it stands round this
    Vector3              m_dir{};      ///< ... seen from here (unit, on the ground) at the angle 0
    std::vector<Vector3> m_see;        ///< these points are to be seen
    std::vector<float>   m_angles;     ///< the angles tried, the best first (degrees)
    std::vector<float>   m_dists;      ///< the distances, the best first (m)
    std::vector<float>   m_heights;    ///< the heights over the ground there, the best first (m)
};

/**
 * @brief Looks for the best place.
 * @param[in]  t     the hole
 * @param[in]  w     what is to be seen
 * @param[out] best  the place
 * @return the share of the points seen from it (0: no room anywhere)
 */
float place( const Terrain &t, const WishS &w, Vector3 &best )
{
    float bestScore = -1.0f, bestSeen = 0.0f;
    for ( size_t h = 0; h < w.m_heights.size(); ++h )
        for ( size_t d = 0; d < w.m_dists.size(); ++d )
            for ( size_t a = 0; a < w.m_angles.size(); ++a )
            {
                // Seeing the ball counts most; then the order of the lists.
                const float order = 0.05f * static_cast<float>( h ) + 0.03f * static_cast<float>( d ) +
                                    0.012f * static_cast<float>( a );
                if ( 1.0f - order <= bestScore ) continue;
                Vector3 c = w.m_centre + turned( w.m_dir, w.m_angles[a] * DEG2RAD ) * w.m_dists[d];
                c.y = floorAt( t, c.x, c.z ) + w.m_heights[h];
                if ( !highlightRoom( t, c ) ) continue;
                int seen = 0;
                for ( const Vector3 &p : w.m_see ) seen += highlightSees( t, c, p );
                const float share =
                    w.m_see.empty() ? 1.0f : static_cast<float>( seen ) / static_cast<float>( w.m_see.size() );
                const float score = share - order;
                if ( share > 0.0f && score > bestScore ) bestScore = score, bestSeen = share, best = c;
            }
    return bestSeen;
}

/** @brief The ball's places over a stretch of its time. */
void seen( const HighlightS &h, float from, float to, int n, std::vector<Vector3> &out )
{
    for ( int i = 0; i <= n; ++i )
        out.push_back( h.at( from + ( to - from ) * static_cast<float>( i ) / static_cast<float>( n ) ) +
                       Vector3{ 0, 0.06f, 0 } );
}

/** @return a unit direction on the ground (a fallback when the two are the same) */
Vector3 way( Vector3 from, Vector3 to, Vector3 other )
{
    const Vector3 d = { to.x - from.x, 0.0f, to.z - from.z };
    return Vector3Length( d ) > 0.05f ? Vector3Normalize( d ) : other;
}

}   // namespace

Vector3 HighlightS::at( float t ) const
{
    if ( m_path.empty() ) return m_origin;
    if ( t <= m_path.front().m_t ) return m_path.front().m_pos;
    const auto it = std::lower_bound( m_path.begin(), m_path.end(), t,
                                      []( const HighlightPointS &p, float v ) { return p.m_t < v; } );
    if ( it == m_path.end() ) return m_path.back().m_pos;
    const HighlightPointS &a = *( it - 1 ), &b = *it;
    return Vector3Lerp( a.m_pos, b.m_pos, ( t - a.m_t ) / std::max( b.m_t - a.m_t, 1e-5f ) );
}

bool highlightJudge( HighlightS &h, const HighlightFactsS &f )
{
    if ( h.m_path.size() < 2 || h.duration() < 0.2f ) return false;
    if ( f.m_outcome != OutcomeE::HOLED && f.m_outcome != OutcomeE::REST )
        return false;   // water, out of bounds, picked up
    h.m_holed = f.m_outcome == OutcomeE::HOLED;
    h.m_from = flat( h.m_origin, h.m_pin );
    const Vector3 end = h.m_path.back().m_pos;
    const float   left = flat( end, h.m_pin ), far = flat( h.m_origin, end );
    const bool    putt = h.m_type == ShotTypeE::PUTT;
    if ( h.m_holed && h.m_stroke == 1 && !putt )
    {
        h.m_kind = HighlightE::ACE;
        h.m_value = h.m_from;
        h.m_score = 100.0f;
        return true;
    }
    if ( h.m_holed && !putt )
    {
        h.m_kind = HighlightE::CHIP_IN;
        h.m_value = h.m_from;
        h.m_score = 75.0f + std::min( h.m_from, 150.0f ) * 0.1f;
        return true;
    }
    if ( h.m_holed )
    {
        if ( h.m_from < 1.5f ) return false;   // a tap-in is no moment
        h.m_kind = HighlightE::LONG_PUTT;
        h.m_value = h.m_from;
        h.m_score = std::min( 22.0f + 3.6f * h.m_from, 74.0f );
        return true;
    }
    if ( putt ) return false;
    if ( f.m_end == SurfaceE::PUTTING_GREEN && h.m_from >= 20.0f && left <= 12.0f )
    {
        h.m_kind = HighlightE::APPROACH;
        h.m_value = left;
        h.m_score = std::max( 10.0f, 60.0f - 9.0f * left + std::min( h.m_from, 200.0f ) * 0.05f );
        return true;
    }
    if ( h.m_stroke == 1 && f.m_par >= 4 && far >= 120.0f &&
         ( f.m_end == SurfaceE::FAIRWAY || f.m_end == SurfaceE::PUTTING_GREEN || f.m_end == SurfaceE::FRINGE ) )
    {
        h.m_kind = HighlightE::DRIVE;
        h.m_value = far;
        h.m_score = std::clamp( 12.0f + ( far - 150.0f ) * 0.25f, 8.0f, 50.0f );
        return true;
    }
    return false;
}

std::vector<HighlightPointS> highlightThin( const std::vector<HighlightPointS> &path, float tolerance )
{
    std::vector<HighlightPointS> out;
    if ( path.empty() ) return out;
    out.push_back( path.front() );
    size_t from = 0;
    while ( from + 1 < path.size() && static_cast<int>( out.size() ) < HighlightMaxPoints - 1 )
    {
        // As far ahead as the straight line still tells every point in between.
        size_t to = from + 1;
        for ( size_t k = from + 2; k < path.size() && k - from <= 40; ++k )
        {
            bool        good = true;
            const float span = std::max( path[k].m_t - path[from].m_t, 1e-5f );
            for ( size_t i = from + 1; i < k && good; ++i )
                good = Vector3Distance(
                           Vector3Lerp( path[from].m_pos, path[k].m_pos, ( path[i].m_t - path[from].m_t ) / span ),
                           path[i].m_pos ) <= tolerance;
            if ( !good ) break;
            to = k;
        }
        out.push_back( path[to] );
        from = to;
    }
    if ( from + 1 < path.size() ) out.push_back( path.back() );   // the longest rolls end where they ended
    return out;
}

void Highlights::clear()
{
    m_kept.clear();
    for ( bool &b : m_has ) b = false;
}

bool Highlights::add( HighlightS h, const HighlightFactsS &facts )
{
    const int p = std::clamp( h.m_player, 0, 3 );
    if ( m_has[p] ) keep( std::move( m_last[p] ) );   // the shot before counts now
    m_has[p] = false;
    if ( !highlightJudge( h, facts ) ) return false;
    h.m_path = highlightThin( h.m_path );
    m_last[p] = std::move( h );
    m_has[p] = true;
    return true;
}

void Highlights::keep( HighlightS h )
{
    int    same = 0;
    size_t worst = m_kept.size();
    for ( size_t i = 0; i < m_kept.size(); ++i )
        if ( m_kept[i].m_kind == h.m_kind )
        {
            ++same;
            if ( worst == m_kept.size() || m_kept[i].m_score < m_kept[worst].m_score ) worst = i;
        }
    if ( same < HighlightsPerKind )
        m_kept.push_back( std::move( h ) );
    else if ( h.m_score > m_kept[worst].m_score )
        m_kept[worst] = std::move( h );
}

void Highlights::takeBack( int player )
{
    m_has[std::clamp( player, 0, 3 )] = false;
}

void Highlights::holeAgain( int hole )
{
    std::erase_if( m_kept, [&]( const HighlightS &h ) { return h.m_hole == hole; } );
    for ( int p = 0; p < 4; ++p )
        if ( m_has[p] && m_last[p].m_hole == hole ) m_has[p] = false;
}

std::vector<HighlightS> Highlights::choose() const
{
    std::vector<const HighlightS *> all;
    for ( const HighlightS &h : m_kept ) all.push_back( &h );
    for ( int p = 0; p < 4; ++p )
        if ( m_has[p] ) all.push_back( &m_last[p] );
    std::vector<HighlightS> out;
    while ( static_cast<int>( out.size() ) < HighlightsShown )
    {
        // The nicest one left; one of a kind or of a hole that is in already has to be much nicer.
        const HighlightS *best = nullptr;
        float             bestScore = -1e9f;
        for ( const HighlightS *h : all )
        {
            float score = h->m_score;
            bool  same = false;
            for ( const HighlightS &o : out )
            {
                same = same || ( o.m_hole == h->m_hole && o.m_player == h->m_player && o.m_stroke == h->m_stroke );
                if ( o.m_kind == h->m_kind ) score -= 45.0f;
                if ( o.m_hole == h->m_hole ) score -= 8.0f;
            }
            if ( !same && score > bestScore ) bestScore = score, best = h;
        }
        if ( !best ) break;
        out.push_back( *best );
    }
    std::stable_sort( out.begin(), out.end(),
                      []( const HighlightS &a, const HighlightS &b ) { return a.m_score < b.m_score; } );
    return out;
}

int Highlights::count() const
{
    int n = static_cast<int>( m_kept.size() );
    for ( bool b : m_has ) n += b;
    return n;
}

size_t Highlights::bytes() const
{
    size_t n = 0;
    for ( const HighlightS &h : m_kept ) n += sizeof( HighlightS ) + h.m_path.capacity() * sizeof( HighlightPointS );
    for ( const HighlightS &h : m_last ) n += sizeof( HighlightS ) + h.m_path.capacity() * sizeof( HighlightPointS );
    return n;
}

bool highlightRoom( const Terrain &t, Vector3 c, float room )
{
    // The ground round it too: on a steep bank the lens would look into the slope.
    for ( const Vector2 o :
          { Vector2{ 0, 0 }, Vector2{ 0.7f, 0 }, Vector2{ -0.7f, 0 }, Vector2{ 0, 0.7f }, Vector2{ 0, -0.7f } } )
        if ( c.y < floorAt( t, c.x + o.x, c.z + o.y ) + ( o.x == 0.0f && o.y == 0.0f ? Clearance : 0.15f ) )
            return false;
    static thread_local std::vector<int> near;
    t.treesNear( c.x, c.z, 16.0f, near );
    for ( int i : near )
        if ( inTree( t.trees()[static_cast<size_t>( i )], c, room ) ) return false;
    // The feasts' things: a step away from every snowman, post and bunch of balloons.
    return t.obstacles().empty() || obstacleDistance( t.obstacles(), c.x, c.z ) > room + 0.6f;
}

/** @return one of the feasts' things stands between a camera and what it looks at */
static bool behindThing( const Terrain &t, Vector3 c, Vector3 p )
{
    const Vector2 d = { p.x - c.x, p.z - c.z };
    const float   len = std::max( d.x * d.x + d.y * d.y, 1e-6f );
    for ( const ObstacleS &o : t.obstacles() )
    {
        const float   k = std::clamp( ( ( o.m_at.x - c.x ) * d.x + ( o.m_at.z - c.z ) * d.y ) / len, 0.0f, 1.0f );
        const Vector3 q = Vector3Lerp( c, p, k );
        if ( q.y < o.m_at.y + o.m_top + o.m_round && flat( q, o.m_at ) < o.m_round + std::max( o.m_halfX, o.m_halfZ ) ) return true;
    }
    return false;
}

bool highlightSees( const Terrain &t, Vector3 c, Vector3 p )
{
    if ( behindThing( t, c, p ) ) return false;
    const float                          len = Vector3Distance( c, p );
    const int                            n = std::clamp( static_cast<int>( len / 0.8f ), 2, 500 );
    static thread_local std::vector<int> near;
    Vector3                              looked = { 1e9f, 0, 1e9f };
    for ( int k = 1; k < n; ++k )
    {
        const Vector3 q = Vector3Lerp( c, p, static_cast<float>( k ) / static_cast<float>( n ) );
        if ( q.y < t.heightAt( q.x, q.z ) - 0.02f ) return false;
        if ( flat( q, looked ) > 4.0f ) t.treesNear( q.x, q.z, 18.0f, near ), looked = q;
        for ( int i : near )
            if ( inTree( t.trees()[static_cast<size_t>( i )], q, 0.1f ) ) return false;
    }
    return true;
}

std::vector<HighlightCamS> highlightPlan( const Terrain &t, const HighlightS &h )
{
    std::vector<HighlightCamS> out;
    const float                last = h.duration();
    const Vector3              end = h.at( last ), aim = { std::sin( h.m_aim ), 0.0f, std::cos( h.m_aim ) };
    const Vector3              line = way( h.m_origin, end, aim );
    const Vector3              golfer = h.m_origin + Vector3{ 0, HeadUp, 0 };
    const float                far = flat( h.m_origin, end );
    const bool                 putt = h.m_type == ShotTypeE::PUTT;
    // Straight above the end when nothing else has room: over every crown the view is free down to the ground.
    auto above = [&]( Vector3 at )
    {
        Vector3 c = at;
        for ( float up : { 12.0f, 18.0f, 26.0f, 36.0f, 48.0f } )
        {
            c = at - line * ( up * 0.45f );
            c.y = floorAt( t, c.x, c.z ) + up;
            if ( highlightRoom( t, c ) && highlightSees( t, c, at + Vector3{ 0, 0.1f, 0 } ) ) return c;
        }
        return c;
    };
    // The figure, from the knees to the head: a green's edge or a bunker's lip may hide it from where the ball goes.
    const Vector3 knees = h.m_origin + Vector3{ 0, 0.35f, 0 };
    if ( putt || far < 22.0f )
    {
        // One camera beyond the hole, looking back along the ball's way: the golfer stands at its other end.
        WishS w;
        w.m_centre = h.m_holed ? h.m_pin : end;
        // The way it comes in at the end, a little mixed with the whole line: a breaking putt stays in the picture.
        w.m_dir = way( Vector3Lerp( h.at( last * 0.6f ), h.m_origin, 0.5f ), end, line );
        seen( h, 0.0f, last, 14, w.m_see );
        w.m_see.push_back( golfer );
        w.m_see.push_back( knees );
        w.m_angles = { 24, -24, 38, -38, 55, -55, 14, -14, 75, -75, 100, -100, 130, -130 };
        w.m_dists = putt ? std::vector<float>{ 2.8f, 3.6f, 2.1f, 5.0f, 7.0f }
                         : std::vector<float>{ 4.5f, 6.0f, 3.2f, 8.0f, 11.0f };
        w.m_heights = putt ? std::vector<float>{ 0.7f, 1.1f, 1.8f, 2.8f, 4.5f }
                           : std::vector<float>{ 0.9f, 1.5f, 2.4f, 3.8f, 6.0f };
        HighlightCamS c;
        c.m_from = -1.0f;
        c.m_to = last;
        c.m_wide = putt ? 0.9f : 1.4f;
        const bool good = place( t, w, c.m_pos ) >= 0.6f;
        if ( good && highlightSees( t, c.m_pos, golfer ) && highlightSees( t, c.m_pos, knees ) )
        {
            out.push_back( c );
            return out;
        }
        // Not both from one place: one camera for the strike, one for the hole, as for the long ones.
    }
    // At the strike: beside the golfer, a little behind, the ball flies away into the picture.
    const float   land = h.m_land > 0.0f ? h.m_land : last;
    HighlightCamS a, b;
    a.m_from = -1.35f;
    a.m_to = std::min( 1.9f, land * 0.5f );
    a.m_wide = 2.4f;
    {
        WishS w;
        w.m_centre = h.m_origin;
        w.m_dir = aim * -1.0f;
        seen( h, 0.0f, a.m_to, 8, w.m_see );
        for ( int k = 0; k < 2; ++k ) w.m_see.push_back( golfer ), w.m_see.push_back( knees );
        w.m_angles = { 32, -32, 48, -48, 22, -22, 66, -66, 90, -90, 120, -120, 150, -150 };
        w.m_dists = { 5.6f, 6.8f, 4.4f, 8.5f };
        w.m_heights = { 1.5f, 2.2f, 3.2f, 4.8f, 7.0f };
        if ( place( t, w, a.m_pos ) < 0.5f ) a.m_pos = above( h.m_origin );
    }
    // Where it comes down and rolls out.
    b.m_from = std::max( a.m_to, land - 2.3f );
    b.m_to = last;
    b.m_wide = h.m_kind == HighlightE::DRIVE ? 5.0f : 2.6f;
    {
        WishS w;
        w.m_centre = h.m_holed ? h.m_pin : end;
        w.m_dir = way( h.at( b.m_from ), end, line );
        seen( h, b.m_from, land, 6, w.m_see );
        seen( h, land, last, 8, w.m_see );
        if ( h.m_kind != HighlightE::DRIVE )
            for ( int k = 0; k < 2; ++k ) w.m_see.push_back( h.m_pin + Vector3{ 0, 0.9f, 0 } );
        w.m_angles = { 32, -32, 50, -50, 18, -18, 75, -75, 105, -105, 140, -140, 175 };
        w.m_dists = h.m_kind == HighlightE::DRIVE ? std::vector<float>{ 14.0f, 19.0f, 10.0f, 26.0f }
                                                  : std::vector<float>{ 7.5f, 10.0f, 5.5f, 14.0f, 19.0f };
        w.m_heights = { 1.3f, 2.2f, 3.6f, 6.0f, 9.0f };
        if ( place( t, w, b.m_pos ) < 0.5f ) b.m_pos = above( w.m_centre );
    }
    out.push_back( a );
    out.push_back( b );
    return out;
}

const char *highlightTitle( const HighlightS &h )
{
    switch ( h.m_kind )
    {
    case HighlightE::ACE: return L( "Hole-in-one!", "Hole in one!" );
    case HighlightE::CHIP_IN: return L( "Direkt eingelocht", "Straight into the hole" );
    case HighlightE::LONG_PUTT:
        return h.m_value < 5.0f ? L( "Ein schöner Putt", "A lovely putt" ) : L( "Ein langer Putt", "A long putt" );
    case HighlightE::APPROACH: return L( "An die Fahne", "Close to the pin" );
    default: return L( "Ein weiter Abschlag", "A long drive" );
    }
}

std::string highlightLine( const HighlightS &h )
{
    switch ( h.m_kind )
    {
    case HighlightE::ACE:
        return TextFormat( L( "aus %d m", "from %d m" ), static_cast<int>( std::lround( h.m_from ) ) );
    case HighlightE::CHIP_IN:
        return TextFormat( L( "aus %s m", "from %s m" ), number( h.m_from, h.m_from < 20.0f ? 1 : 0 ).c_str() );
    case HighlightE::LONG_PUTT: return TextFormat( "%s m", number( h.m_value, 1 ).c_str() );
    case HighlightE::APPROACH:
        return TextFormat( L( "aus %d m auf %s m", "from %d m to %s m" ), static_cast<int>( std::lround( h.m_from ) ),
                           number( h.m_value, 1 ).c_str() );
    default: return TextFormat( "%d m", static_cast<int>( std::lround( h.m_value ) ) );
    }
}

}   // namespace evergreen
