/**
 * @file Crowd.cpp
 * @brief Where the spectators stand and when they come (Crowd.h).
 * @author Rene Weller
 */
#include "Crowd.h"

#include "Decor.h"
#include "GroundSpots.h"
#include "Master.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace evergreen
{

namespace
{

constexpr float Spacing = 0.86f;   ///< from neighbour to neighbour in a row (m)
constexpr float RowBack = 0.72f;   ///< the second row behind the first
constexpr float RopeOff = 0.62f;   ///< the rope in front of the first row
constexpr float GreenOff = 3.0f;   ///< a stand's first row at least this far from the green's fringe
constexpr float OffLine = 4.0f;    ///< from the line tee to pin and from the fairway's middle

/** @brief Who came to a hole. */
struct GuestsS
{
    int m_level = 0;    ///< CrowdLevelE
    int m_rival = -1;   ///< the closest rival at the green (rivalIndex())
};

std::map<int, GuestsS> g_guests;   ///< this round's holes
GuestsS                g_here;     ///< the hole loaded
Color                  g_flag[2] = { { 232, 96, 86, 255 }, { 250, 246, 236, 255 } };   ///< the little flags

/** @brief A small random source of its own: the plan is the same on every machine. */
struct DiceS
{
    unsigned m_s;

    /** @return 0 .. 1 */
    float roll()
    {
        m_s = m_s * 1664525u + 1013904223u;
        return static_cast<float>( ( m_s >> 9 ) & 0x3fffu ) / 16383.0f;
    }

    /** @return a .. b */
    float range( float a, float b ) { return a + ( b - a ) * roll(); }
};

/** @return a direction turned about y (towards +x) */
Vector2 turned( Vector2 d, float a )
{
    const float c = std::cos( a ), s = std::sin( a );
    return { d.x * c + d.y * s, -d.x * s + d.y * c };
}

/** @brief Finds room on a hole. */
class Usher
{
public:
    Usher( const Terrain &t, const std::vector<ObstacleS> &others ) : m_t( t ), m_spots( t ), m_others( others )
    {
        m_board = masterBoardAt( t, m_boardAt );
    }

    /** @return the board of a master hole stands to the right of the tee */
    bool board() const { return m_board; }

    /** @return one person (or a post) may stand here */
    bool room( float x, float z ) const
    {
        if ( !m_spots.clear( x, z, 0.4f, OffLine ) ) return false;
        if ( !m_others.empty() && obstacleDistance( m_others, x, z ) < 0.9f ) return false;
        for ( const DecorSpotS &d : m_t.hole().m_decor )
            if ( std::hypot( d.m_pos.x - x, d.m_pos.y - z ) < 2.0f ) return false;
        if ( m_board && std::hypot( m_boardAt.x - x, m_boardAt.z - z ) < 2.2f ) return false;
        // not in a low crown (a fir's branches reach the ground)
        std::vector<int> near;
        m_t.treesNear( x, z, 5.0f, near );
        for ( int i : near )
        {
            const TreeS &tr = m_t.trees()[static_cast<size_t>( i )];
            const float  d = std::hypot( tr.m_pos.x + tr.m_crownOff.x - x, tr.m_pos.z + tr.m_crownOff.y - z );
            for ( const float y : { 0.4f, 0.9f, 1.5f } )
                if ( d < crownReach( tr, y ) + 0.35f ) return false;
        }
        const Vector2 lo = m_t.gridMin(), hi = m_t.gridMax();
        return x > lo.x + 3.0f && x < hi.x - 3.0f && z > lo.y + 3.0f && z < hi.y - 3.0f;
    }

    /**
     * @brief A stand fits: every place in it is free, the ground is even enough, no other stand is near.
     * @param[in,out] s  its middle, yaw and half width; the height is set
     * @return it fits
     */
    bool fits( CrowdStandS &s, const std::vector<CrowdStandS> &taken ) const
    {
        const float c = std::cos( s.m_yaw ), k = std::sin( s.m_yaw );
        float       lo = 1e9f, hi = -1e9f;
        const float hx = s.m_halfX + 0.2f;
        for ( float u = -1.0f; u < 1.01f; u += 0.25f )
            for ( const float z : { -s.m_halfZ - 0.2f, 0.0f, s.m_halfZ + 0.2f } )
            {
                const float x = u * hx, px = s.m_at.x + x * c + z * k, pz = s.m_at.z - x * k + z * c;
                if ( !room( px, pz ) ) return false;
                const float y = m_t.heightAt( px, pz );
                lo = std::min( lo, y ), hi = std::max( hi, y );
            }
        if ( hi - lo > 1.1f ) return false;
        s.m_at.y = hi;
        for ( const CrowdStandS &o : taken )
            if ( std::hypot( o.m_at.x - s.m_at.x, o.m_at.z - s.m_at.z ) < o.m_halfX + s.m_halfX + 1.0f ) return false;
        return true;
    }

    /** @return a point on the ground */
    Vector3 ground( float x, float z ) const { return { x, m_t.heightAt( x, z ), z }; }

private:
    const Terrain                &m_t;
    GroundSpots                   m_spots;
    const std::vector<ObstacleS> &m_others;
    Vector3                       m_boardAt{};       ///< the master hole's board (Master.h)
    bool                          m_board = false;   ///< ... there is one
};

/** @return a place of a stand (x to its left, z ahead) in the world */
Vector2 inStand( const CrowdStandS &s, float x, float z )
{
    const float c = std::cos( s.m_yaw ), k = std::sin( s.m_yaw );
    return { s.m_at.x + x * c + z * k, s.m_at.z - x * k + z * c };
}

/** @brief Fills a stand with two rows of people. */
void fill( const Usher &usher, CrowdPlanS &p, int stand, DiceS &dice, Vector3 look )
{
    CrowdStandS &s = p.m_stands[static_cast<size_t>( stand )];
    const int    front = std::max( 2, static_cast<int>( std::lround( 2.0f * s.m_halfX / Spacing ) ) );
    int          rank = 0;
    auto         add = [&]( float x, float z, bool back )
    {
        CrowdPersonS  q;
        const Vector2 at = inStand( s, x, z );
        q.m_at = usher.ground( at.x, at.y );
        q.m_yaw = std::atan2( look.x - at.x, look.z - at.y );
        q.m_child = !back && dice.roll() < 0.34f;
        q.m_size = q.m_child ? dice.range( 0.66f, 0.80f ) : dice.range( 0.93f, 1.07f ) + ( back ? 0.04f : 0.0f );
        q.m_seed = static_cast<unsigned>( dice.roll() * 16383.0f ) * 31u + static_cast<unsigned>( p.m_people.size() );
        q.m_stand = stand;
        q.m_rank = rank++;
        const float h = dice.roll();
        q.m_hold = h < ( q.m_child ? 0.6f : 0.22f ) ? CrowdHoldE::FLAG
                   : h > 0.90f && !q.m_child        ? CrowdHoldE::CUP
                                                    : CrowdHoldE::NOTHING;
        p.m_people.push_back( q );
    };
    for ( int i = 0; i < front; ++i )
        add( ( static_cast<float>( i ) - 0.5f * static_cast<float>( front - 1 ) ) * Spacing +
                 dice.range( -0.09f, 0.09f ),
             0.18f + dice.range( -0.06f, 0.06f ), false );
    for ( int i = 0; i + 1 < front; ++i )
        if ( dice.roll() < 0.6f )
            add( ( static_cast<float>( i ) - 0.5f * static_cast<float>( front - 2 ) ) * Spacing +
                     dice.range( -0.1f, 0.1f ),
                 0.18f - RowBack + dice.range( -0.05f, 0.05f ), true );
}

/** @brief Somebody's dog sits at a stand's end, in front of its people. */
void bringDog( const Usher &usher, CrowdStandS &s, bool left, Vector3 look )
{
    const Vector2 at = inStand( s, ( left ? 1.0f : -1.0f ) * ( s.m_halfX - 0.05f ), s.m_picnic ? 0.75f : 0.52f );
    s.m_dog = true;
    s.m_dogAt = usher.ground( at.x, at.y );
    s.m_dogYaw = std::atan2( look.x - at.x, look.z - at.y );
}

/** @brief The stands round the green. */
void roundTheGreen( const Terrain &t, const Usher &usher, CrowdPlanS &p, int level, DiceS &dice )
{
    const Vector3 pin = t.pin();
    const float   len = t.centreLine().empty() ? 0.0f : t.centreLine().back().m_along;
    const Vector2 from = len > 60.0f ? t.centreAt( len - 45.0f ) : Vector2{ t.tee().x, t.tee().z };
    const Vector2 back = Vector2Normalize( { from.x - pin.x, from.y - pin.z } );   // where the approach comes from
    const float   sg = dice.roll() < 0.5f ? 1.0f : -1.0f;
    // Beside the green and behind it. Not at 120 to 150 degrees: the greenside camera likes to stand there.
    const float slots[] = { 78.0f * sg,   180.0f,     -78.0f * sg, 160.0f * sg, -160.0f * sg, 100.0f * sg,
                            -100.0f * sg, 60.0f * sg, -60.0f * sg, 135.0f,      -135.0f };
    const int   want = level >= CROWD_FULL ? 4 : level;
    int         have = 0;
    for ( const float half : { 2.1f, 1.45f } )
        for ( const float slot : slots )
        {
            if ( have >= want ) return;
            CrowdStandS best;
            float       bestScore = 1e9f;
            for ( const float off : { 0.0f, 4.0f, -4.0f, 8.0f, -8.0f } )
            {
                const Vector2 d = turned( back, ( slot + off ) * DegToRad );
                float         edge = 2.0f;
                while ( edge < 45.0f )
                {
                    const SurfaceE s = t.surfaceAt( pin.x + d.x * edge, pin.z + d.y * edge );
                    if ( s != SurfaceE::PUTTING_GREEN && s != SurfaceE::FRINGE ) break;
                    edge += 0.5f;
                }
                for ( float r = edge + GreenOff; r < edge + 13.0f; r += 0.5f )
                {
                    CrowdStandS s;
                    s.m_at = { pin.x + d.x * r, 0.0f, pin.z + d.y * r };
                    s.m_yaw = std::atan2( -d.x, -d.y );
                    s.m_halfX = half, s.m_halfZ = 0.62f;
                    const float score = r - edge + std::fabs( off ) * 0.15f;
                    if ( score >= bestScore ) break;
                    if ( !usher.fits( s, p.m_stands ) ) continue;
                    if ( s.m_at.y < pin.y - 2.2f || s.m_at.y > pin.y + 4.5f ) continue;
                    best = s, bestScore = score;
                    break;
                }
            }
            if ( bestScore > 1e8f ) continue;
            p.m_stands.push_back( best );
            fill( usher, p, static_cast<int>( p.m_stands.size() ) - 1, dice, pin );
            ++have;
        }
}

/** @brief A few friends beside the tee, ahead of the golfer. */
void besideTheTee( const Terrain &t, const Usher &usher, CrowdPlanS &p, DiceS &dice )
{
    const bool first = dice.roll() < 0.5f || usher.board();   // on a master hole not before its board
    for ( const bool left : { first, !first } )
        for ( const float along : { 7.0f, 9.0f, 11.0f, 13.0f, 16.0f } )
            for ( const float outside : { 4.6f, 5.6f, 6.6f } )
            {
                Vector3 at;
                if ( !decorNearTee( t, along, outside, left, at ) ) continue;
                const Vector3 tee = t.tee();
                CrowdStandS   s;
                s.m_at = at;
                s.m_yaw = std::atan2( tee.x - at.x, tee.z - at.z );
                s.m_halfX = 1.0f, s.m_halfZ = 0.62f;
                if ( !usher.fits( s, p.m_stands ) ) continue;
                p.m_stands.push_back( s );
                fill( usher, p, static_cast<int>( p.m_stands.size() ) - 1, dice, tee );
                return;
            }
}

/** @brief A picnic blanket by the fairway: two or three sit on it, with the dog. */
void picnic( const Terrain &t, const Usher &usher, CrowdPlanS &p, DiceS &dice )
{
    const float len = t.centreLine().empty() ? 0.0f : t.centreLine().back().m_along;
    if ( len < 150.0f ) return;
    const float sg = dice.roll() < 0.5f ? 1.0f : -1.0f;
    for ( const float k : { 0.80f, 0.86f, 0.74f, 0.68f, 0.62f } )
        for ( const float side : { sg, -sg } )
        {
            const float   along = len * k;
            const Vector2 c = t.centreAt( along ), dir = Vector2Normalize( t.centreAt( along + 3.0f ) - c );
            for ( float off = 6.0f; off < 32.0f; off += 0.5f )
            {
                const Vector2 at = { c.x + dir.y * side * off, c.y - dir.x * side * off };
                if ( t.fairwayEdgeAt( at.x, at.y ) < 4.0f ) continue;
                if ( t.fairwayEdgeAt( at.x, at.y ) > 13.0f ) break;
                CrowdStandS s;
                s.m_at = { at.x, 0.0f, at.y };
                s.m_yaw = std::atan2( c.x - at.x, c.y - at.y );
                s.m_halfX = 1.15f, s.m_halfZ = 0.85f, s.m_top = 0.85f;
                s.m_rope = false, s.m_picnic = true;
                if ( !usher.fits( s, p.m_stands ) ) continue;
                p.m_stands.push_back( s );
                CrowdStandS &mine = p.m_stands.back();
                const int    n = dice.roll() < 0.5f ? 2 : 3, stand = static_cast<int>( p.m_stands.size() ) - 1;
                for ( int i = 0; i < n; ++i )
                {
                    CrowdPersonS  q;
                    const float   x = ( static_cast<float>( i ) - 0.5f * static_cast<float>( n - 1 ) ) * 0.72f;
                    const Vector2 w = inStand( mine, x, i == 1 && n == 3 ? -0.25f : 0.0f );
                    q.m_at = usher.ground( w.x, w.y );
                    q.m_yaw = mine.m_yaw + x * -0.25f;
                    q.m_child = i == 1 && dice.roll() < 0.6f;
                    q.m_size = q.m_child ? 0.76f : dice.range( 0.95f, 1.04f );
                    q.m_seed = static_cast<unsigned>( dice.roll() * 16383.0f ) * 31u + 7u + static_cast<unsigned>( i );
                    q.m_sits = true, q.m_stand = stand, q.m_rank = i;
                    q.m_hold = i == 0 ? CrowdHoldE::CUP : CrowdHoldE::NOTHING;
                    p.m_people.push_back( q );
                }
                bringDog( usher, mine, dice.roll() < 0.5f, { c.x, 0.0f, c.y } );
                return;
            }
        }
}

}   // namespace

int crowdLevel( const CrowdWishS &w )
{
    if ( w.m_never || w.m_show == static_cast<int>( CrowdShowE::OFF ) || w.m_hole < 0 || w.m_hole >= w.m_holes )
        return CROWD_NONE;
    const int  left = w.m_holes - 1 - w.m_hole;   // holes still to come after this one
    const bool always = w.m_show == static_cast<int>( CrowdShowE::ALWAYS );
    int        level = CROWD_NONE;
    if ( w.m_event )
        level = left == 0                                      ? CROWD_FULL
                : left == 1                                    ? CROWD_SOME
                : left == 2 || ( left < 5 && w.m_holes >= 18 ) ? CROWD_FEW
                                                               : CROWD_NONE;
    else if ( always )
        level = left == 0 ? CROWD_FULL : CROWD_FEW;
    return always ? std::max<int>( level, CROWD_FEW ) : level;
}

CrowdPlanS crowdPlan( const Terrain &t, int level, const std::vector<ObstacleS> &others )
{
    CrowdPlanS p;
    if ( level <= CROWD_NONE || t.hole().m_garden ) return p;
    const Vector3 pin = t.pin(), tee = t.tee();
    DiceS dice{ static_cast<unsigned>( std::lround( std::fabs( pin.x * 13.0f + pin.z * 7.0f + tee.x * 3.0f ) ) ) *
                    2654435u +
                97u };
    for ( int i = 0; i < 3; ++i ) dice.roll();
    const Usher usher( t, others );
    roundTheGreen( t, usher, p, level, dice );
    if ( !p.m_stands.empty() )
    {
        // The rival's place: in the first row of the first stand. One of the stands brought the dog.
        size_t best = 0;
        float  mid = 1e9f;
        for ( size_t i = 0; i < p.m_people.size(); ++i )
        {
            const CrowdPersonS &q = p.m_people[i];
            const Vector2       c = inStand( p.m_stands[0], 0.0f, 0.18f );
            const float         d = std::hypot( q.m_at.x - c.x, q.m_at.z - c.y );
            if ( q.m_stand == 0 && d < mid ) mid = d, best = i;
        }
        p.m_people[best].m_rival = true;
        p.m_people[best].m_rank = 0;
        bringDog( usher, p.m_stands[p.m_stands.size() > 1 ? 1 : 0], dice.roll() < 0.5f, pin );
    }
    if ( level >= CROWD_SOME ) besideTheTee( t, usher, p, dice );
    picnic( t, usher, p, dice );
    return p;
}

float crowdHeight( const CrowdPersonS &p )
{
    return p.m_size * ( p.m_sits ? 0.84f : 1.14f );
}

void crowdObstacles( const CrowdPlanS &p, std::vector<ObstacleS> &out )
{
    for ( size_t i = 0; i < p.m_stands.size(); ++i )
    {
        const CrowdStandS &s = p.m_stands[i];
        ObstacleS          o;
        o.m_kind = ObstacleKindE::CROWD;
        o.m_at = s.m_at, o.m_yaw = s.m_yaw;
        o.m_halfX = s.m_halfX, o.m_halfZ = s.m_halfZ;
        o.m_top = s.m_top - 0.25f, o.m_round = 0.25f;
        o.m_group = { s.m_at.x, s.m_at.z };
        o.m_thing = 200 + static_cast<int>( i );   // apart from the feasts' things
        out.push_back( o );
    }
}

bool crowdBlocks( Vector3 at, float height, Vector3 eye, Vector3 what )
{
    // The person as an upright line, the look as another: how near do they pass, seen from the eye?
    const float dx = what.x - eye.x, dz = what.z - eye.z, l2 = dx * dx + dz * dz;
    const float near = std::hypot( at.x - eye.x, at.z - eye.z );
    if ( near < 0.9f && eye.y < at.y + height + 0.6f ) return true;   // the camera stands in them
    if ( l2 < 1e-4f ) return false;
    const float k = ( ( at.x - eye.x ) * dx + ( at.z - eye.z ) * dz ) / l2;
    if ( k <= 0.0f || k >= 1.0f ) return false;
    const float x = eye.x + dx * k, z = eye.z + dz * k, y = eye.y + ( what.y - eye.y ) * k;
    // Some air round what is looked at, less the nearer it is to the person.
    const float air = 0.34f + 0.9f * ( 1.0f - k );
    return std::hypot( at.x - x, at.z - z ) < air && y < at.y + height + 0.25f + 0.5f * ( 1.0f - k );
}

bool crowdBegin( int hole, int level, int rival )
{
    g_guests[hole] = { level, rival };
    return level != g_here.m_level || rival != g_here.m_rival;
}

void crowdRoundStart()
{
    g_guests.clear();
}

int crowdLevelAt( int hole )
{
    const auto it = g_guests.find( hole );
    return it == g_guests.end() ? 0 : it->second.m_level;
}

int crowdLevelLoaded()
{
    return g_here.m_level;
}

int crowdRival()
{
    return g_here.m_rival;
}

void crowdFlags( Color a, Color b )
{
    g_flag[0] = a, g_flag[1] = b;
}

void crowdFlagsNow( Color &a, Color &b )
{
    a = g_flag[0], b = g_flag[1];
}

void crowdGround( const Terrain &t, int hole, std::vector<ObstacleS> &list )
{
    const auto it = g_guests.find( hole );
    g_here = it == g_guests.end() ? GuestsS{} : it->second;   // a best shot is looked at with the guests of its own hole
    const int level = g_here.m_level;
    if ( level <= CROWD_NONE ) return;
    const std::vector<ObstacleS> others = list;
    crowdObstacles( crowdPlan( t, level, others ), list );
}

}   // namespace evergreen
