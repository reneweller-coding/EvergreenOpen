/**
 * @file Fishing.cpp
 * @brief Fishing without a window: the table of the catches, the album's source "fish", where a golfer can sit by the
 *        water, what bites, the calm game's steps, the records.
 * @author Rene Weller
 */
#include "Fishing.h"

#include "Album.h"
#include "Config.h"
#include "CritterAlbum.h"
#include "Decor.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Stickers.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr unsigned AllYear = 15, AllDay = 15;   ///< every season, every time of day
constexpr unsigned Spring = 1, Summer = 2, Autumn = 4, Winter = 8;
constexpr unsigned Morning = 1, Midday = 2, Afternoon = 4, Evening = 8;

/// The twelve of the page "Am Wasser" (FishE's order).
const FishS Fish[FishCount] = {
    { "roach", "Rotauge", "Roach", "Teich und Bach, das ganze Jahr.", "Ponds and brooks, all year round.",
      WATER_POND | WATER_BROOK, -1, AllYear, AllDay, 13.0f, 34.0f, 3.0f, 2.3f, 0.15f, false },
    { "perch", "Flussbarsch", "Perch", "Teich und Fluss, mittags und nachmittags.",
      "Ponds and the river, midday and afternoon.", WATER_POND | WATER_RIVER, -1, AllYear, Midday | Afternoon, 16.0f,
      43.0f, 2.4f, 1.9f, 0.4f, false },
    { "carp", "Karpfen", "Carp", "Teich, im Sommer und Herbst, nachmittags und abends.",
      "Ponds in summer and autumn, afternoon and evening.", WATER_POND, -1, Summer | Autumn, Afternoon | Evening, 38.0f,
      88.0f, 1.8f, 1.8f, 0.55f, false },
    { "pike", "Hecht", "Pike", "Teich, im Herbst und Winter, morgens und abends.",
      "Ponds in autumn and winter, morning and evening.", WATER_POND, -1, Autumn | Winter, Morning | Evening, 48.0f,
      112.0f, 1.8f, 1.5f, 0.8f, false },
    { "trout", "Bachforelle", "Brown trout", "Bach, vom Frühling bis Herbst, morgens und abends.",
      "Brooks from spring to autumn, morning and evening.", WATER_BROOK, -1, Spring | Summer | Autumn,
      Morning | Evening, 18.0f, 52.0f, 2.4f, 1.6f, 0.7f, false },
    { "catfish", "Wels", "Catfish", "Im Fluss am Rebenhang, abends im Sommer und Herbst.",
      "The river at Rebenhang, summer and autumn evenings.", WATER_RIVER, -1, Summer | Autumn, Evening, 85.0f, 184.0f,
      2.0f, 2.0f, 0.75f, false },
    { "koi", "Koi", "Koi", "In den Teichen im Kirschgarten, außer im Winter.",
      "The ponds of Kirschgarten, except in winter.", WATER_POND, static_cast<int>( ThemeE::ORCHARD ),
      Spring | Summer | Autumn, AllDay, 30.0f, 72.0f, 2.2f, 2.0f, 0.45f, false },
    { "mackerel", "Makrele", "Mackerel", "Im Meer am Dünenkamm, morgens und mittags im Sommer.",
      "The sea at Dünenkamm, summer mornings and middays.", WATER_SEA, -1, Summer, Morning | Midday, 24.0f, 47.0f, 2.6f,
      1.6f, 0.65f, false },
    { "flounder", "Flunder", "Flounder", "Im Meer am Dünenkamm, das ganze Jahr.",
      "The sea at Dünenkamm, all year round.", WATER_SEA, -1, AllYear, AllDay, 17.0f, 45.0f, 2.8f, 2.2f, 0.25f, false },
    { "shoe", "Alter Schuh", "Old shoe", "Liegt in jedem Gewässer. Größe 43, links.",
      "Lies in any water. Size 9, the left one.", WATER_ANY, -1, AllYear, AllDay, 29.0f, 29.0f, 0.7f, 2.6f, 0.0f,
      true },
    { "golf_ball", "Verlorener Golfball", "Lost golf ball", "In Teich, Bach und Fluss. Irgendwem fehlt er.",
      "Ponds, brooks and the river. Somebody misses it.", WATER_POND | WATER_BROOK | WATER_RIVER, -1, AllYear, AllDay,
      4.3f, 4.3f, 0.8f, 2.6f, 0.0f, true },
    { "bottle", "Flaschenpost", "Message in a bottle", "Im Meer oder im Fluss, zu jeder Zeit.",
      "In the sea or the river, at any time.", WATER_SEA | WATER_RIVER, -1, AllYear, AllDay, 26.0f, 26.0f, 0.8f, 2.6f,
      0.0f, true },
};

/** @return the catches as album entries */
int fishEntries()
{
    return FishCount;
}

/** @return one of them */
AlbumEntryS fishEntry( int i )
{
    const FishS &f = fishInfo( i );
    return {
        std::string( "fish:" ) + f.m_id, "Am Wasser", "By the water", f.m_nameDe, f.m_nameEn, f.m_howDe, f.m_howEn
    };
}

const AlbumRegistrarS g_fish( "fish", &fishEntries,
                              &fishEntry );   ///< the catches in the album (kept like the animals)

/** @return the water's depth at a point (m; 0 on dry ground) */
float depthAt( const Terrain &t, float x, float z )
{
    const float l = t.waterLevelAt( x, z );
    return l == Terrain::NoWater ? 0.0f : std::max( 0.0f, l - t.heightAt( x, z ) );
}

/** @return a soft 0..1 step */
float soft( float x )
{
    x = clampf( x, 0.0f, 1.0f );
    return x * x * ( 3.0f - 2.0f * x );
}

/** @return which water lies at a wet point */
unsigned waterKind( const Terrain &t, Vector2 p )
{
    if ( !t.hole().m_bands.empty() && t.bandDistance( p.x, p.y ) < 0.5f )
        return t.seaAt( p.x, p.y ) ? WATER_SEA : WATER_RIVER;
    // a pond's hollow covers its place; anything else that is wet is a brook
    for ( const PondS &q : t.hole().m_ponds )
        if ( outlineMeasure( p, q.m_centre, q.m_radii, q.m_angle, q.m_lobe ) < 1.12f ) return WATER_POND;
    return WATER_BROOK;
}

constexpr float FloatDepth = 0.16f;   ///< the float needs this much water (m)
constexpr float LongCast = 7.0f;      ///< nobody casts farther (m; the float stays well in sight)

/** @brief How far the open water goes from a seat: the shortest and the longest cast. */
bool openWater( const Terrain &t, Vector2 seat, Vector2 dir, float first, float &nearest, float &farthest )
{
    nearest = farthest = 0.0f;
    float shore = 0.0f, level = Terrain::NoWater;
    for ( float u = first; u < LongCast + 1.2f; u += 0.1f )
    {
        const Vector2 p = { seat.x + dir.x * u, seat.y + dir.y * u };
        const float   lv = t.waterLevelAt( p.x, p.y );
        bool          open = depthAt( t, p.x, p.y ) > FloatDepth;
        if ( open && level == Terrain::NoWater ) level = lv;
        open = open && std::fabs( lv - level ) < 0.06f;   // a brook's next step lies lower
        if ( open && nearest == 0.0f ) nearest = u;
        if ( open ) shore = u;
        if ( nearest > 0.0f && !open ) break;
    }
    if ( nearest == 0.0f ) return false;
    nearest = std::max( nearest + 0.35f, 2.0f );
    farthest = std::min( shore - 0.4f, LongCast );
    return farthest - nearest > 0.5f;
}

/** @return nothing built stands at a bank seat (benches, bridges, jetties have their own places) */
bool seatClear( const Terrain &t, Vector2 p )
{
    for ( const DecorSpotS &d : t.hole().m_decor )
    {
        const float keep = d.m_kind == "bridge" ? 5.0f : d.m_kind == "jetty" || d.m_kind == "pond_bank" ? 1.8f : 1.5f;
        if ( Vector2Distance( d.m_pos, p ) < keep ) return false;
    }
    static thread_local std::vector<int> near;
    t.treesNear( p.x, p.y, 2.0f, near );
    for ( int i : near )
        if ( Vector2Distance( { t.trees()[i].m_pos.x, t.trees()[i].m_pos.z }, p ) < t.trees()[i].m_trunk + 0.9f )
            return false;
    // A feast's snowmen, posts and presents: room to get past them.
    return t.obstacles().empty() || obstacleDistance( t.obstacles(), p.x, p.y ) > 1.3f;
}

/** @brief The companion's place beside a bank seat: as far down as it stays dry around it. @return there is one */
bool petSeat( const Terrain &t, Vector3 seat, Vector2 ahead, Vector2 side, Vector3 &out )
{
    for ( float back = 0.05f; back < 1.0f; back += 0.15f )
    {
        const Vector2 p = { seat.x + side.x * 0.92f - ahead.x * back,
                            seat.z + side.y * 0.92f - ahead.y * back };   // room for a hop of joy
        out = { p.x, seat.y, p.y };
        bool dry = t.waterLevelAt( p.x, p.y ) == Terrain::NoWater;
        if ( !t.obstacles().empty() && obstacleDistance( t.obstacles(), p.x, p.y ) < 0.35f ) continue;   // a feast's thing
        for ( float a = 0.0f; a < 6.2f; a += 0.785f )
            dry = dry && t.waterLevelAt( p.x + std::sin( a ) * 0.4f, p.y + std::cos( a ) * 0.4f ) == Terrain::NoWater;
        if ( dry ) return std::fabs( t.heightAt( p.x, p.y ) - seat.y ) < 0.6f;
    }
    return false;
}

/** @brief A seat on the bank for a shore in a direction: a step back from the edge, the ground neither steep nor high. */
bool bankSeat( const Terrain &t, Vector2 from, float yaw, float reach, FishSpotS &out )
{
    const Vector2 d = { std::sin( yaw ), std::cos( yaw ) };
    float         edge = -1.0f;
    for ( float u = 0.0f; u < reach + 0.2f && edge < 0.0f; u += 0.1f )
        if ( depthAt( t, from.x + d.x * u, from.y + d.y * u ) > 0.02f ) edge = u;
    if ( edge < 0.0f ) return false;
    // The seat: as near the edge as it stays dry under the hips and the ground is not a wall.
    for ( float back = 0.55f; back < 1.25f; back += 0.1f )
    {
        const Vector2 s = { from.x + d.x * ( edge - back ), from.y + d.y * ( edge - back ) };
        const float   y = t.heightAt( s.x, s.y ),
                    lv = t.waterLevelAt( from.x + d.x * ( edge + 0.3f ), from.y + d.y * ( edge + 0.3f ) );
        if ( lv == Terrain::NoWater || y - lv < 0.06f || y - lv > 0.95f ) continue;
        const SurfaceE g = t.surfaceAt( s.x, s.y );
        if ( g == SurfaceE::WATER || g == SurfaceE::BUNKER || g == SurfaceE::PUTTING_GREEN || g == SurfaceE::FRINGE ||
             g == SurfaceE::TEE || g == SurfaceE::OB )
            continue;
        const float drop = y - t.heightAt( s.x + d.x * 0.4f, s.y + d.y * 0.4f );   // under the feet
        const float tilt = std::fabs( t.heightAt( s.x + d.y * 0.3f, s.y - d.x * 0.3f ) -
                                      t.heightAt( s.x - d.y * 0.3f, s.y + d.x * 0.3f ) );
        if ( drop > 0.34f || drop < -0.06f || tilt > 0.22f || !seatClear( t, s ) ) continue;
        if ( Vector3 pet; !petSeat( t, { s.x, y, s.y }, d, { d.y, -d.x }, pet ) ||
                          !petSeat( t, { s.x, y, s.y }, d, { -d.y, d.x }, pet ) )
            continue;
        float lo = 0.0f, hi = 0.0f;
        if ( !openWater( t, s, d, back, lo, hi ) ) continue;
        out = FishSpotS{};
        out.m_seat = { s.x, y, s.y };
        out.m_from = out.m_seat;
        out.m_yaw = yaw;
        out.m_level = lv;
        out.m_near = lo, out.m_far = hi;
        const Vector2 w = { s.x + d.x * ( lo + hi ) * 0.5f, s.y + d.y * ( lo + hi ) * 0.5f };
        out.m_water = waterKind( t, w );
        out.m_level = t.waterLevelAt( w.x, w.y );
        if ( out.m_level > y - 0.06f || out.m_level < y - 1.05f )
            continue;   // a brook's step: the water there lies otherwise
        return true;
    }
    return false;
}

/** @brief The end of a jetty as a seat. */
bool jettySeat( const Terrain &t, const DecorSpotS &s, FishSpotS &out )
{
    if ( s.m_kind != "jetty" && s.m_kind != "pond_bank" ) return false;
    const JettyS j = jettyAt( t, s );
    if ( !j.m_ok ) return false;
    const Vector2 seat = { j.m_bank.x + j.m_dir.x * ( j.m_len - 0.36f ), j.m_bank.y + j.m_dir.y * ( j.m_len - 0.36f ) };
    if ( depthAt( t, seat.x + j.m_dir.x * 0.5f, seat.y + j.m_dir.y * 0.5f ) < 0.1f ) return false;
    if ( depthAt( t, j.m_bank.x, j.m_bank.y ) > 0.02f || j.m_deck - j.m_level > 1.1f ) return false;
    float lo = 0.0f, hi = 0.0f;
    if ( !openWater( t, seat, j.m_dir, 0.7f, lo, hi ) ) return false;
    out = FishSpotS{};
    out.m_seat = { seat.x, j.m_deck, seat.y };
    out.m_from = { j.m_bank.x, t.heightAt( j.m_bank.x, j.m_bank.y ), j.m_bank.y };
    out.m_yaw = std::atan2( j.m_dir.x, j.m_dir.y );
    out.m_jetty = true;
    out.m_level = j.m_level;
    out.m_near = lo, out.m_far = hi;
    out.m_water = waterKind( t, { seat.x + j.m_dir.x * lo, seat.y + j.m_dir.y * lo } );
    return true;
}

/** @brief Turns towards the open water: the direction of the nearest shore, or one beside it with more water ahead. */
bool bankNear( const Terrain &t, Vector2 at, float reach, FishSpotS &out )
{
    // the nearest shore
    float best = reach + 0.01f, yaw = 0.0f;
    for ( int k = 0; k < 32; ++k )
    {
        const float   a = 2.0f * Pi * k / 32.0f;
        const Vector2 d = { std::sin( a ), std::cos( a ) };
        for ( float u = 0.0f; u < best; u += 0.1f )
            if ( depthAt( t, at.x + d.x * u, at.y + d.y * u ) > 0.02f )
            {
                best = u, yaw = a;
                break;
            }
    }
    if ( best > reach ) return false;
    bool  found = false;
    float score = -1.0f;
    for ( int k = -4; k <= 4; ++k )
    {
        FishSpotS s;
        if ( !bankSeat( t, at, yaw + k * 0.17f, reach + 0.6f, s ) ) continue;
        const float w = std::min( s.m_far, 5.5f ) - 0.35f * std::abs( k );
        if ( w > score ) score = w, out = s, found = true;
    }
    return found;
}

}   // namespace

const FishS &fishInfo( int f )
{
    return Fish[std::clamp( f, 0, FishCount - 1 )];
}

const char *fishName( int f )
{
    return L( fishInfo( f ).m_nameDe, fishInfo( f ).m_nameEn );
}

bool fishBites( int f, const FishTimeS &w )
{
    if ( f < 0 || f >= FishCount ) return false;
    const FishS &k = Fish[f];
    return ( k.m_water & w.m_water ) && ( k.m_theme < 0 || k.m_theme == static_cast<int>( w.m_theme ) ) &&
           ( k.m_seasons >> std::clamp( w.m_season, 0, 3 ) & 1u ) && ( k.m_moods >> std::clamp( w.m_mood, 0, 3 ) & 1u );
}

Vector3 FishSpotS::forward() const
{
    return { std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
}

Vector3 FishSpotS::floatAt( float cast ) const
{
    const Vector3 p = m_seat + forward() * lerpf( m_near, m_far, clampf( cast, 0.0f, 1.0f ) );
    return { p.x, m_level, p.z };
}

bool fishSpotNear( const Terrain &t, Vector2 at, float reach, FishSpotS &out )
{
    // A jetty's start close by goes first (the walk leads along its planks).
    for ( const DecorSpotS &s : t.hole().m_decor )
        if ( FishSpotS j; ( s.m_kind == "jetty" || s.m_kind == "pond_bank" ) &&
                          Vector2Distance( s.m_pos, at ) < 24.0f && jettySeat( t, s, j ) &&
                          Vector2Distance( { j.m_from.x, j.m_from.z }, at ) < reach + 0.4f )
        {
            out = j;
            return true;
        }
    return bankNear( t, at, reach, out );
}

FishSpotS fishSeated( const FishSpotS &s, Vector3 lead )
{
    FishSpotS q = s;
    if ( s.m_jetty ) q.m_seat = s.m_seat + s.forward() * 0.19f + lead * 0.20f;
    return q;
}

Vector3 fishPetSeat( const Terrain &t, const FishSpotS &s, Vector3 trail )
{
    const Vector3 F = s.forward();
    if ( s.m_jetty ) return s.m_seat - F * 0.12f + trail * 0.54f;
    Vector3 p = s.m_seat;
    petSeat( t, s.m_seat, { F.x, F.z }, { trail.x, trail.z }, p );
    return p;
}

bool fishLane( const std::vector<FishSpotS> &places, float x, float z )
{
    for ( const FishSpotS &s : places )
    {
        const Vector3 F = s.forward(), d = { x - s.m_seat.x, 0.0f, z - s.m_seat.z };
        const float   ahead = d.x * F.x + d.z * F.z, side = std::fabs( d.x * F.z - d.z * F.x );
        if ( ahead > -0.8f && ahead < s.m_far + 1.0f && side < 1.25f ) return true;
    }
    return false;
}

std::vector<FishSpotS> fishPlaces( const Terrain &t )
{
    struct PlaceS
    {
        FishSpotS m_spot;
        float     m_cost;    ///< metres from the line of play, a jetty 25 less
        float     m_along;   ///< along the hole
    };
    std::vector<PlaceS> all;
    const HoleSpecS    &h = t.hole();
    if ( h.m_ponds.empty() && h.m_streams.empty() && h.m_bands.empty() ) return {};
    auto add = [&]( const FishSpotS &s, float bonus )
    {
        const float   a = t.alongOf( { s.m_seat.x, s.m_seat.z } );
        const Vector2 c = t.centreAt( a );
        all.push_back( { s, Vector2Distance( c, { s.m_seat.x, s.m_seat.z } ) - bonus, a } );
    };
    for ( const DecorSpotS &s : h.m_decor )
        if ( FishSpotS j; jettySeat( t, s, j ) ) add( j, 25.0f );
    // Banks: from the line of play out to both sides, the first water met.
    const std::vector<CentreS> &line = t.centreLine();
    for ( size_t i = 4; i + 2 < line.size(); i += 5 )
    {
        const Vector2 c = line[i].m_pos, n = line[i + 1].m_pos, along = Vector2Normalize( { n.x - c.x, n.y - c.y } );
        for ( float sd : { -1.0f, 1.0f } )
            for ( float u = 0.0f; u < 70.0f; u += 1.0f )
            {
                const Vector2 p = { c.x + along.y * u * sd, c.y - along.x * u * sd };
                if ( depthAt( t, p.x, p.y ) < 0.02f ) continue;
                // back a little onto the bank, then the seat
                const float b = std::max( 0.0f, u - 1.2f );
                if ( FishSpotS s; bankNear( t, { c.x + along.y * b * sd, c.y - along.x * b * sd }, 1.8f, s ) )
                    add( s, s.m_far > 4.5f ? 5.0f : 0.0f );
                break;
            }
    }
    std::sort( all.begin(), all.end(), []( const PlaceS &a, const PlaceS &b ) { return a.m_cost < b.m_cost; } );
    std::vector<PlaceS> chosen;
    for ( const PlaceS &p : all )
    {
        bool apart = p.m_cost < 60.0f;
        for ( const PlaceS &q : chosen ) apart = apart && Vector3Distance( p.m_spot.m_seat, q.m_spot.m_seat ) > 45.0f;
        if ( apart ) chosen.push_back( p );
        if ( chosen.size() >= 3 ) break;
    }
    std::sort( chosen.begin(), chosen.end(), []( const PlaceS &a, const PlaceS &b ) { return a.m_along < b.m_along; } );
    std::vector<FishSpotS> out;
    for ( PlaceS &p : chosen ) p.m_spot.m_marked = true, out.push_back( p.m_spot );
    return out;
}

int fishChoose( const FishTimeS &when, const SettingsS *settings, Rng &rng )
{
    float w[FishCount] = {}, sum = 0.0f;
    for ( int f = 0; f < FishCount; ++f )
    {
        if ( !fishBites( f, when ) ) continue;
        const bool missing = settings && !settings->m_discovered.count( std::string( "fish:" ) + Fish[f].m_id );
        sum += w[f] = Fish[f].m_weight * ( missing ? 2.5f : 1.0f );
    }
    float r = rng.uniform() * sum;
    for ( int f = 0; f < FishCount; ++f )
        if ( w[f] > 0.0f && ( r -= w[f] ) < 0.0f ) return f;
    return static_cast<int>( FishE::SHOE );
}

namespace
{

/** @brief Into a step. */
void enter( FishingS &s, FishStepE step )
{
    s.m_step = step;
    s.m_time = 0.0f;
}

/** @brief The waiting begins (again): what comes, when, the twitches before it. */
void wait( FishingS &s, const FishTimeS &when, const SettingsS *settings, bool again )
{
    enter( s, FishStepE::WAIT );
    if ( !again )
    {
        s.m_fish = fishChoose( when, settings, s.m_rng );
        const FishS &f = Fish[s.m_fish];
        // Mostly middling ones, seldom a big one; a cast from the bar's middle helps a little.
        const float u = 0.5f * ( s.m_rng.uniform() + s.m_rng.uniform() );
        s.m_cm = f.m_min + ( f.m_max - f.m_min ) * clampf( u * 0.86f + 0.14f * s.m_good, 0.0f, 1.0f );
        s.m_note = s.m_rng.below( 1000 );
    }
    s.m_biteAt = s.m_rng.range( again ? 2.4f : 3.6f, again ? 4.8f : 7.4f );
    const int n = 1 + s.m_rng.below( again ? 1 : 3 );
    for ( int i = 0; i < 3; ++i )
        s.m_nibble[i] = i < n ? s.m_biteAt * ( i + 1.0f ) / ( n + 1.0f ) + s.m_rng.range( -0.25f, 0.25f ) : 0.0f;
}

/** @brief The catch is in the hands: the album, the record, the counters ("fish_..." in the stats). */
void keep( FishingS &s, SettingsS *settings )
{
    s.m_new = s.m_record = false;
    ++s.m_catches;
    if ( !settings ) return;
    const FishS &f = Fish[s.m_fish];
    s.m_new = settings->m_discovered.insert( std::string( "fish:" ) + f.m_id ).second;
    settings->count( std::string( "fish_n_" ) + f.m_id );
    if ( !f.m_find )
    {
        float      &best = settings->m_stats[std::string( "fish_cm_" ) + f.m_id];
        const float cm = std::round( s.m_cm );
        s.m_record = !s.m_new && cm > best;
        best = std::max( best, cm );
    }
    if ( s.m_new ) albumRewardsCheck();   // the page may be full now
}

}   // namespace

void fishStart( FishingS &s, uint64_t seed )
{
    s = FishingS{};
    s.m_rng.reseed( seed );
}

unsigned fishUpdate( FishingS &s, const FishTimeS &when, SettingsS *settings, float dt, bool press, bool hold )
{
    using R = FishRulesS;
    unsigned    ev = 0;
    const float t0 = s.m_time;
    s.m_time += dt;
    s.m_clock += dt;
    const float t = s.m_time;
    auto        passed = [&]( float at ) { return t0 < at && t >= at; };
    s.m_hold = false;
    switch ( s.m_step )
    {
    case FishStepE::READY:
    {
        // A calm swing to and fro, slower at the ends (a sine), starting on the left.
        s.m_dip = 0.0f;
        s.m_bar = 0.5f - 0.5f * std::cos( t * Pi / R::BarTime );
        if ( press && t > 0.35f )
        {
            // How far: the bar's right half throws farther; the middle is the good one. Any press casts.
            s.m_cast = s.m_bar;
            s.m_good = clampf( 1.0f - std::fabs( s.m_bar - 0.5f ) / 0.5f, 0.0f, 1.0f );
            enter( s, FishStepE::CAST );
            ev |= FISH_EV_CAST;
        }
        break;
    }
    case FishStepE::CAST:
        if ( t >= R::CastTime )
        {
            s.m_misses = 0;
            wait( s, when, settings, false );
            ev |= FISH_EV_SPLASH;
        }
        break;
    case FishStepE::WAIT:
    {
        float dip = 0.0f;
        for ( float n : s.m_nibble )
            if ( n > 0.0f )
            {
                if ( passed( n ) ) ev |= FISH_EV_NIBBLE;
                // two quick little tugs
                const float a = t - n;
                if ( a >= 0.0f && a < 0.55f )
                    dip = std::max( dip, 0.42f * std::fabs( std::sin( a / 0.55f * 2.0f * Pi ) ) );
            }
        s.m_dip = dip;
        if ( press && t > 0.4f && t < s.m_biteAt - 0.05f )
        {
            // Too early: only a startled moment, the fish comes back a little later.
            ev |= FISH_EV_EARLY;
            const float later = 1.1f;
            s.m_biteAt = std::max( s.m_biteAt, t + 0.9f ) + later;
            for ( float &n : s.m_nibble ) n = n > t ? n + later : n;
        }
        else if ( t >= s.m_biteAt )
        {
            enter( s, FishStepE::BITE );
            ev |= FISH_EV_BITE;
        }
        break;
    }
    case FishStepE::BITE:
    {
        s.m_dip = soft( t / 0.16f );
        const float under =
            Fish[s.m_fish].m_bite + 0.5f * std::min( s.m_misses, 3 );   // missed: the next one stays longer
        if ( press )
        {
            enter( s, FishStepE::REEL );
            s.m_mark = 0.42f, s.m_zone = 0.5f, s.m_home = 0.0f, s.m_out = 0.0f;
            s.m_inside = true;
            s.m_misses = 0;
            ev |= FISH_EV_HOOK;
        }
        else if ( t > under )
        {
            ++s.m_misses;
            wait( s, when, settings, true );
            ev |= FISH_EV_MISS;
        }
        break;
    }
    case FishStepE::REEL:
    {
        const FishS &f = Fish[s.m_fish];
        // The marker rises while held and sinks when let go, softly; the zone wanders slowly, more for a lively fish.
        s.m_hold = hold;
        s.m_mark = clampf( s.m_mark + ( hold ? R::Rise : -R::Fall ) * dt, 0.0f, 1.0f );
        s.m_zone = 0.5f + ( 0.06f + 0.16f * f.m_lively ) * std::sin( t * ( 0.55f + 0.35f * f.m_lively ) + s.m_cm );
        s.m_inside = std::fabs( s.m_mark - s.m_zone ) <= R::ZoneHalf;
        s.m_dip = 0.75f + 0.2f * std::sin( t * 7.0f ) * f.m_lively;
        if ( s.m_inside )
            s.m_home += dt / R::ReelTime, s.m_out = 0.0f;
        else if ( t > 1.5f )
            s.m_out += dt;
        if ( s.m_home >= 1.0f )
        {
            s.m_home = 1.0f;
            enter( s, FishStepE::LAND );
            ev |= FISH_EV_LAND;
        }
        else if ( s.m_out > R::SlipTime )
        {
            enter( s, FishStepE::READY );
            ev |= FISH_EV_SLIP;
        }
        break;
    }
    case FishStepE::LAND:
        s.m_dip = 1.0f;
        if ( t >= R::LandTime )
        {
            keep( s, settings );
            enter( s, FishStepE::SHOW );
            ev |= FISH_EV_SHOW;
        }
        break;
    case FishStepE::SHOW:
        if ( press && t > 0.7f )
        {
            enter( s, FishStepE::RELEASE );
            ev |= FISH_EV_RELEASE;
        }
        break;
    case FishStepE::RELEASE:
        if ( passed( R::GiveTime * R::GiveAt + 0.12f ) ) ev |= FISH_EV_HOME;
        if ( t >= R::GiveTime ) enter( s, FishStepE::READY );
        break;
    }
    return ev;
}

void fishHands( const FishingS &s, bool &press, bool &hold )
{
    press = hold = false;
    switch ( s.m_step )
    {
    case FishStepE::READY: press = s.m_time > 1.2f && std::fabs( s.m_bar - 0.55f ) < 0.06f; break;
    case FishStepE::BITE: press = s.m_time > 0.45f; break;
    case FishStepE::REEL: hold = s.m_mark < s.m_zone + ( s.m_mark > s.m_zone - 0.03f ? 0.03f : -0.03f ); break;
    case FishStepE::SHOW: press = s.m_time > 3.2f; break;
    default: break;
    }
}

float fishRecord( const SettingsS &s, int f )
{
    const auto it = s.m_stats.find( std::string( "fish_cm_" ) + fishInfo( f ).m_id );
    return it == s.m_stats.end() ? 0.0f : it->second;
}

int fishFound( const SettingsS &s )
{
    int n = 0;
    for ( const FishS &f : Fish ) n += s.m_discovered.count( std::string( "fish:" ) + f.m_id ) ? 1 : 0;
    return n;
}

std::string fishLength( int f, float cm )
{
    if ( f == static_cast<int>( FishE::SHOE ) ) return L( "Größe 43", "size 9" );
    if ( f == static_cast<int>( FishE::GOLF_BALL ) ) return L( "4,3 cm", "1.7 inches" );
    if ( fishInfo( f ).m_find ) return "";
    return std::to_string( static_cast<int>( std::lround( cm ) ) ) + " cm";
}

void fishStickers( std::vector<StickerS> &out )
{
    for ( int f = 0; f < FishCount; ++f )
    {
        const FishS &i = fishInfo( f );
        StickerS     s;
        s.m_id = std::string( "fish:" ) + i.m_id;
        s.m_nameDe = i.m_nameDe, s.m_nameEn = i.m_nameEn;
        s.m_howDe = i.m_howDe, s.m_howEn = i.m_howEn;
        s.m_icon = StickerIconE::FISH;
        s.m_kind = f;
        out.push_back( s );
    }
}

std::string fishBookLine( const std::string &sticker, const SettingsS &s )
{
    for ( int f = 0; f < FishCount; ++f )
    {
        const FishS &i = fishInfo( f );
        if ( sticker != std::string( "fish:" ) + i.m_id ) continue;
        const auto        it = s.m_stats.find( std::string( "fish_n_" ) + i.m_id );
        const int         n = it == s.m_stats.end() ? 1 : std::max( 1, static_cast<int>( it->second + 0.5f ) );
        const std::string often =
            n == 1 ? L( "einmal gefangen", "once" ) : std::to_string( n ) + L( "-mal gefangen", " times" );
        return fishRecord( s, f ) > 0.0f
                   ? std::string( L( "Rekord: ", "Record: " ) ) + fishLength( f, fishRecord( s, f ) ) + " · " + often
                   : often;
    }
    return "";
}

const char *fishNote( int n )
{
    switch ( ( n % 5 + 5 ) % 5 )
    {
    case 0:
        return L( "„Falls jemand meinen Ball findet: Er war gut geschlagen.“",
                  "\"Should anyone find my ball: it was well struck.\"" );
    case 1:
        return L( "„Heute nichts gefangen. Es war trotzdem herrlich.“",
                  "\"Caught nothing today. It was lovely all the same.\"" );
    case 2: return L( "„Grüße von der anderen Seite des Wassers!“", "\"Greetings from the other side of the water!\"" );
    case 3: return L( "„Gutschein für eine Pause. Gilt jetzt.“", "\"Good for one break. Valid now.\"" );
    default:
        return L( "„Wer das liest, hat Geduld. Glückwunsch!“",
                  "\"Whoever reads this has patience. Congratulations!\"" );
    }
}

}   // namespace evergreen
