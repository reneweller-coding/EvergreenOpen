/**
 * @file Sim_Fishing.cpp
 * @brief The fishing suite ("fishing"): the places on every hole (dry seats, open water where the float lands, a dry
 *        spot for the companion), every one of the page's twelve really caught with the game's own steps at a place, a
 *        season and a time of day the game offers, a slow and a clumsy hand, that a miss costs nothing, the records and
 *        the full page's rewards, all of it through the settings file.
 * @author Rene Weller
 */
#include "Achievements.h"
#include "BallLook.h"
#include "Cosy.h"
#include "CritterAlbum.h"
#include "FeastDecor.h"
#include "Fishing.h"
#include "Season.h"
#include "Sim.h"
#include "Stickers.h"
#include "XmasDecor.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <set>
#include <sstream>
#include <thread>

namespace evergreen
{

namespace
{

constexpr float Step = 1.0f / 60.0f;   ///< a frame (s)

/** @brief A fishing place and where it lies. */
struct PlaceS
{
    int       m_course = 0, m_hole = 0;
    FishSpotS m_spot;
    bool      m_dry = false, m_open = false, m_pet = false, m_found = false, m_near = false;
};

/** @return what is wrong with a seat ("" nothing): the ground, the water before it */
bool seatDry( const Terrain &t, const FishSpotS &s )
{
    const SurfaceE f = t.surfaceAt( s.m_from.x, s.m_from.z );
    if ( f == SurfaceE::WATER || f == SurfaceE::OB ) return false;
    if ( s.m_seat.y < s.m_level + 0.05f ) return false;
    return s.m_jetty || t.waterLevelAt( s.m_seat.x, s.m_seat.z ) == Terrain::NoWater;
}

/** @return a float lies on open water however far it is cast, and level with what the seat says */
bool castOpen( const Terrain &t, const FishSpotS &s )
{
    if ( s.m_far < s.m_near + 0.4f || s.m_near < 1.0f ) return false;
    for ( float c = 0.0f; c <= 1.0f; c += 0.1f )
    {
        const Vector3 p = s.floatAt( c );
        const float   lv = t.waterLevelAt( p.x, p.z );
        if ( lv == Terrain::NoWater || std::fabs( lv - s.m_level ) > 0.12f || t.heightAt( p.x, p.z ) > lv - 0.04f )
            return false;
    }
    return true;
}

/** @return the companion sits dry (or on the planks), for right- and left-handers */
bool petDry( const Terrain &t, const FishSpotS &s )
{
    for ( float sd : { 1.0f, -1.0f } )
    {
        const Vector3   lead = { std::cos( s.m_yaw ) * sd, 0.0f, -std::sin( s.m_yaw ) * sd };
        const FishSpotS q = fishSeated( s, lead );
        const Vector3   p = fishPetSeat( t, q, lead * -1.0f );
        if ( Vector2Distance( { p.x, p.z }, { q.m_seat.x, q.m_seat.z } ) < 0.5f ) return false;   // never in the figure
        if ( !s.m_jetty && t.waterLevelAt( p.x, p.z ) != Terrain::NoWater ) return false;
        // on the planks: beside the middle by less than their half width
        const Vector3 F = s.forward(), d = p - s.m_seat;
        if ( s.m_jetty && std::fabs( d.x * F.z - d.z * F.x ) > 0.5f ) return false;
    }
    return true;
}

/** @brief Where the walk's golfer gets to from the tee (steps of 0.8 m, as Cosy::walkMove() lets them). */
struct ReachS
{
    static constexpr float Cell = 0.8f;   ///< m
    Vector2                m_lo{};
    int                    m_nx = 0, m_nz = 0;
    std::vector<char>      m_seen;

    /** @brief Floods the hole from its tee. */
    explicit ReachS( const Terrain &t )
    {
        m_lo = t.gridMin();
        const Vector2 hi = t.gridMax();
        m_nx = static_cast<int>( ( hi.x - m_lo.x ) / Cell ) + 1,
        m_nz = static_cast<int>( ( hi.y - m_lo.y ) / Cell ) + 1;
        m_seen.assign( static_cast<size_t>( m_nx ) * static_cast<size_t>( m_nz ), 0 );
        std::vector<int> open = { cell( t.tee() ) };
        while ( !open.empty() )
        {
            const int c = open.back();
            open.pop_back();
            for ( const auto &[dx, dz] :
                  { std::pair{ 1, 0 }, std::pair{ -1, 0 }, std::pair{ 0, 1 }, std::pair{ 0, -1 } } )
            {
                const int x = c % m_nx + dx, z = c / m_nx + dz, n = z * m_nx + x;
                if ( x < 0 || z < 0 || x >= m_nx || z >= m_nz || m_seen[static_cast<size_t>( n )] ) continue;
                if ( !walkGround( t, { m_lo.x + x * Cell, 0.0f, m_lo.y + z * Cell } ) ) continue;
                m_seen[static_cast<size_t>( n )] = 1;
                open.push_back( n );
            }
        }
    }
    /** @return the cell of a point */
    int cell( Vector3 p ) const
    {
        return std::clamp( static_cast<int>( ( p.z - m_lo.y ) / Cell + 0.5f ), 0, m_nz - 1 ) * m_nx +
               std::clamp( static_cast<int>( ( p.x - m_lo.x ) / Cell + 0.5f ), 0, m_nx - 1 );
    }
    /** @return the golfer gets within a step of p */
    bool near( Vector3 p ) const
    {
        for ( float dx : { -Cell, 0.0f, Cell } )
            for ( float dz : { -Cell, 0.0f, Cell } )
                if ( m_seen[static_cast<size_t>( cell( p + Vector3{ dx, 0.0f, dz } ) )] ) return true;
        return false;
    }
};

/** @return every hole's places, looked at by four threads */
std::vector<PlaceS> allPlaces( int &banks, int &bad )
{
    std::vector<std::pair<int, int>> holes;
    for ( int c = 0; c < courseCount(); ++c )
        for ( int h = 0; h < static_cast<int>( course( c ).m_holes.size() ); ++h ) holes.push_back( { c, h } );
    std::vector<std::vector<PlaceS>> found( holes.size() );
    std::atomic<int>                 next{ 0 }, seats{ 0 }, wrong{ 0 };
    auto                             work = [&]()
    {
        for ( int i = next++; i < static_cast<int>( holes.size() ); i = next++ )
        {
            Terrain t;
            t.build( course( holes[i].first ).m_holes[static_cast<size_t>( holes[i].second )] );
            const std::vector<FishSpotS> places = fishPlaces( t );
            if ( places.empty() ) continue;
            const ReachS reach( t );
            for ( const FishSpotS &s : places )
            {
                PlaceS p;
                p.m_course = holes[i].first, p.m_hole = holes[i].second, p.m_spot = s;
                p.m_dry = seatDry( t, s ), p.m_open = castOpen( t, s ), p.m_pet = petDry( t, s );
                p.m_near = reach.near( s.m_from );
                FishSpotS q;   // the key works where the bucket stands
                p.m_found = fishSpotNear( t, { s.m_from.x, s.m_from.z }, 2.0f, q );
                found[static_cast<size_t>( i )].push_back( p );
                // Anywhere else along this bank: what the walk offers there is as good.
                for ( int k = 0; k < 24; ++k )
                {
                    const float a = 2.0f * Pi * k / 24.0f, r = k % 2 ? 4.0f : 9.0f;
                    if ( !fishSpotNear( t, { s.m_from.x + std::sin( a ) * r, s.m_from.z + std::cos( a ) * r }, 2.0f,
                                        q ) )
                        continue;
                    ++seats;
                    if ( !seatDry( t, q ) || !castOpen( t, q ) || !petDry( t, q ) ) ++wrong;
                }
            }
        }
    };
    std::vector<std::thread> pool;
    for ( int i = 0; i < 4; ++i ) pool.emplace_back( work );
    for ( std::thread &th : pool ) th.join();
    std::vector<PlaceS> all;
    for ( const std::vector<PlaceS> &f : found ) all.insert( all.end(), f.begin(), f.end() );
    banks = seats, bad = wrong;
    return all;
}

/** @brief A hand that fishes: when it answers a bite, how late it follows the zone. */
struct HandS
{
    float m_answer = 0.45f;   ///< seconds after the float went down
    float m_late = 0.0f;      ///< ... it notices the zone's place this much later (s)
    float m_slack = 0.03f;    ///< how far off the zone's middle it lets the marker run
};

/** @brief What came of a session. */
struct SessionS
{
    float m_time = 0.0f;       ///< seconds until the catch was shown
    int   m_presses = 0;       ///< presses in all
    int   m_slips = 0;         ///< slipped off
    float m_fastest = 99.0f;   ///< the shortest time between two presses while reeling in (s)
};

/** @brief Fishes until something is held up (at most ten minutes). */
SessionS fishOne( FishingS &s, const FishTimeS &when, SettingsS *set, const HandS &hand )
{
    SessionS           r;
    std::vector<float> zone;   // the zone as it was
    bool               was = false;
    float              last = -99.0f;
    if ( s.m_step == FishStepE::SHOW ) fishUpdate( s, when, set, Step * 60, true, false );
    while ( r.m_time < 600.0f )
    {
        bool press = false, hold = false;
        fishHands( s, press, hold );
        if ( s.m_step == FishStepE::BITE ) press = s.m_time > hand.m_answer;
        if ( s.m_step == FishStepE::REEL )
        {
            zone.push_back( s.m_zone - s.m_mark );
            const size_t back = static_cast<size_t>( hand.m_late / Step );
            const float  off = zone[zone.size() > back ? zone.size() - 1 - back : 0];
            hold = was ? off > -hand.m_slack : off > hand.m_slack;
        }
        else
            zone.clear();
        if ( press || ( hold && !was ) )
        {
            ++r.m_presses;
            if ( hold && s.m_step == FishStepE::REEL && s.m_time > 0.5f )
                r.m_fastest = std::min( r.m_fastest, r.m_time - last );
            last = r.m_time;
        }
        was = hold;
        const unsigned ev = fishUpdate( s, when, set, Step, press, hold );
        r.m_time += Step;
        r.m_slips += ev & FISH_EV_SLIP ? 1 : 0;
        if ( ev & FISH_EV_SHOW ) break;
    }
    return r;
}

/** @brief The table: names, sizes, comfortable times. */
void tableChecks( SimLog &log )
{
    std::set<std::string> ids;
    bool                  whole = true;
    float                 bite = 99.0f;
    int                   finds = 0;
    for ( int f = 0; f < FishCount; ++f )
    {
        const FishS &i = fishInfo( f );
        ids.insert( i.m_id );
        whole = whole && *i.m_nameDe && *i.m_nameEn && *i.m_howDe && *i.m_howEn && i.m_water && i.m_seasons &&
                i.m_moods && i.m_max >= i.m_min && i.m_weight > 0.0f;
        bite = std::min( bite, i.m_bite );
        finds += i.m_find ? 1 : 0;
    }
    log.check( whole && static_cast<int>( ids.size() ) == 12 && FishCount == 12 && finds == 3,
               "twelve catches, three of them finds, each with names, a place and a time" );
    log.check( bite >= 1.5f, "the float stays under for at least %.1f s: time to see it and press", bite );
    bool shoe = true;
    for ( unsigned w : { 1u, 2u, 4u, 8u } )
        for ( int se = 0; se < 4; ++se )
            for ( int m = 0; m < 4; ++m )
            {
                Rng rng( w * 100u + se * 10u + m );
                int n = 0;
                for ( int f = 0; f < FishCount; ++f ) n += fishBites( f, { w, ThemeE::PARKLAND, se, m } ) ? 1 : 0;
                shoe = shoe && n >= 2;
                for ( int k = 0; k < 50; ++k )
                    shoe = shoe && fishBites( fishChoose( { w, ThemeE::PARKLAND, se, m }, nullptr, rng ),
                                              { w, ThemeE::PARKLAND, se, m } );
            }
    log.check( shoe, "in every water, season and time of day at least two kinds bite, and only what lives there" );
}

/** @brief The holes' places. */
std::vector<PlaceS> placeChecks( SimLog &log )
{
    int                       banks = 0, bad = 0;
    const std::vector<PlaceS> all = allPlaces( banks, bad );
    int                       wrong = 0, jetties = 0;
    std::set<int>             courses;
    for ( const PlaceS &p : all )
    {
        jetties += p.m_spot.m_jetty ? 1 : 0;
        courses.insert( p.m_course );
        if ( p.m_dry && p.m_open && p.m_pet && p.m_found && p.m_near ) continue;
        ++wrong;
        log.info(
            "%s hole %d at %.0f %.0f: dry %d, open water %d, companion %d, found again %d, on foot from the tee %d",
            course( p.m_course ).m_id.c_str(), p.m_hole + 1, p.m_spot.m_seat.x, p.m_spot.m_seat.z, p.m_dry, p.m_open,
            p.m_pet, p.m_found, p.m_near );
    }
    log.check(
        wrong == 0 && all.size() > 60,
        "%d fishing places (%d jetties): on foot from the tee, a dry seat, open water for every cast, a dry spot for the companion",
        static_cast<int>( all.size() ), jetties );
    log.check( static_cast<int>( courses.size() ) == courseCount(), "every course has one (%d of %d)",
               static_cast<int>( courses.size() ), courseCount() );
    log.check( bad == 0 && banks > 300, "%d other seats along those banks are as good (%d are not)", banks, bad );
    return all;
}

/** @brief The feasts by the water: what stands on the ground leaves room for the angler and the companion. */
void feastChecks( SimLog &log )
{
    std::vector<std::pair<int, int>> holes;
    for ( int c = 0; c < courseCount(); ++c )
        for ( int h = 0; h < static_cast<int>( course( c ).m_holes.size() ); ++h ) holes.push_back( { c, h } );
    std::atomic<int> next{ 0 }, places{ 0 }, beside{ 0 }, close{ 0 }, lost{ 0 };
    auto             work = [&]()
    {
        for ( int i = next++; i < static_cast<int>( holes.size() ); i = next++ )
        {
            Terrain t;
            t.build( course( holes[i].first ).m_holes[static_cast<size_t>( holes[i].second )] );
            const size_t plain = fishPlaces( t ).size();
            if ( plain == 0 ) continue;
            for ( int f = 0; f < static_cast<int>( FeastE::COUNT ); ++f )
            {
                FeastStateS on;
                on.m_on[f] = true;
                on.m_xmas = static_cast<FeastE>( f ) == FeastE::NEW_YEAR;   // New Year's Eve lies in Christmas time
                std::vector<ObstacleS> things;
                if ( on.m_xmas ) xmasObstacles( xmasPlan( t, 0 ), things );
                feastObstacles( feastPlan( t, on ), things );
                t.setObstacles( things );
                const std::vector<FishSpotS> now = fishPlaces( t );
                lost += now.empty() ? 1 : 0;
                std::vector<FishSpotS> seats = now;
                for ( const ObstacleS &o : things )   // whoever walks up to one of the things and sits down there
                    for ( int k = 0; k < 12; ++k )
                        if ( FishSpotS q; fishSpotNear( t, { o.m_at.x + 1.5f * std::sin( k * Pi / 6.0f ),
                                                             o.m_at.z + 1.5f * std::cos( k * Pi / 6.0f ) },
                                                        2.0f, q ) )
                            seats.push_back( q ), ++beside;
                places += static_cast<int>( now.size() );
                for ( const FishSpotS &s : seats )
                {
                    float near = std::min( obstacleDistance( things, s.m_seat.x, s.m_seat.z ),
                                           obstacleDistance( things, s.m_from.x, s.m_from.z ) );
                    for ( float sd : { 1.0f, -1.0f } )
                    {
                        const Vector3 trail = { std::cos( s.m_yaw ) * sd, 0.0f, -std::sin( s.m_yaw ) * sd },
                                      pet = fishPetSeat( t, s, trail );
                        near = std::min( near, obstacleDistance( things, pet.x, pet.z ) );
                    }
                    if ( near >= 0.3f ) continue;
                    ++close;
                    TraceLog( LOG_WARNING, "%s hole %d, feast %d: a seat at %.1f %.1f (jetty %d) is %.2f m from a thing",
                              course( holes[i].first ).m_id.c_str(), holes[i].second + 1, f, s.m_seat.x, s.m_seat.z,
                              s.m_jetty, near );
                }
            }
        }
    };
    std::vector<std::thread> pool;
    for ( int i = 0; i < 4; ++i ) pool.emplace_back( work );
    for ( std::thread &th : pool ) th.join();
    log.check( close == 0 && lost == 0 && places > 240,
               "with a feast's things on the ground: %d places and %d seats beside them, %d too close to one, %d holes without a place",
               places.load(), beside.load(), close.load(), lost.load() );
}

/** @brief Every catch, there and then where it lives, with the game's own steps. */
void catchChecks( SimLog &log, const std::vector<PlaceS> &all, unsigned seed )
{
    SettingsS s;
    achievementsBind( &s );
    log.check( fishFound( s ) == 0 && !stickerPageComplete( "page:fish" ) && !albumRewardEarned( REWARD_ANGLER_HAT ),
               "a new book knows no fish" );
    int   order = 0;
    float longest = 0.0f;
    for ( int f = 0; f < FishCount; ++f )
    {
        // Its places and times among those the game offers (the menu's rows: four seasons, four tee times).
        std::vector<FishTimeS> when;
        std::set<int>          courses;
        for ( const PlaceS &p : all )
            for ( int se = 0; se < seasonCount(); ++se )
                for ( int m = 0; m < 4; ++m )
                    if ( const FishTimeS w = { p.m_spot.m_water, course( p.m_course ).m_look.m_theme, se, m };
                         fishBites( f, w ) )
                        when.push_back( w ), courses.insert( p.m_course );
        if ( when.empty() )
        {
            log.check( false, "%s: no place, season and time of day on any course", fishInfo( f ).m_nameEn );
            continue;
        }
        // The rarest case counts: at the time with the most others biting.
        FishTimeS w = when.front();
        int       most = 0;
        for ( const FishTimeS &k : when )
        {
            int n = 0;
            for ( int o = 0; o < FishCount; ++o ) n += fishBites( o, k ) ? 1 : 0;
            if ( n > most ) most = n, w = k;
        }
        // Twenty new books: how long this one lets wait.
        const std::string id = std::string( "fish:" ) + fishInfo( f ).m_id;
        int               tries = 0;
        float             time = 0.0f;
        bool              there = true;
        for ( int b = 0; b < 20; ++b )
        {
            SettingsS book;
            FishingS  g;
            fishStart( g, seed * 977u + static_cast<unsigned>( f * 131 + b * 17 ) + 5u );
            for ( int k = 0; k < 80 && !book.m_discovered.count( id ); ++k )
                time += fishOne( g, w, &book, HandS{} ).m_time / 20.0f, ++tries;
            there = there && book.m_discovered.count( id ) > 0;
        }
        longest = std::max( longest, time );
        // ... and into the one book that gets full.
        FishingS g;
        fishStart( g, seed * 977u + static_cast<unsigned>( f ) * 131u + 5u );
        for ( int k = 0; k < 80 && !s.m_discovered.count( id ); ++k ) fishOne( g, w, &s, HandS{} );
        there = there && s.m_discovered.count( id );
        order += there ? 1 : 0;
        log.check( there,
                   "%s: on %d courses, caught in twenty of twenty new books, after %.1f catches (%.0f s) on average",
                   fishInfo( f ).m_nameEn, static_cast<int>( courses.size() ), tries / 20.0f, time );
        if ( f + 1 < FishCount && fishFound( s ) < FishCount )
            log.check( !stickerPageComplete( "page:fish" ), "... the page is not full yet (%d of 12)", fishFound( s ) );
    }
    log.check( order == FishCount && fishFound( s ) == FishCount && stickerPageComplete( "page:fish" ),
               "all twelve caught, the page is full (the rarest one takes %.0f s on average)", longest );
    log.check( albumRewardEarned( REWARD_ANGLER_HAT ) && ballLookOpen( static_cast<int>( BallLookE::KOI ), s ),
               "... and gives the angler's hat and the koi ball" );
    // The file keeps it all.
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    bool same = fishFound( back ) == FishCount;
    for ( int f = 0; f < FishCount; ++f )
    {
        const FishS &i = fishInfo( f );
        const float  r = fishRecord( back, f );
        same = same && std::fabs( r - fishRecord( s, f ) ) < 0.01f &&
               ( i.m_find ? r == 0.0f : r >= std::floor( i.m_min ) && r <= std::ceil( i.m_max ) );
    }
    log.check( same, "the page and the records (within each kind's sizes) survive the settings file" );
    achievementsBind( &back );
    log.check( stickerPageComplete( "page:fish" ) && albumRewardEarned( REWARD_ANGLER_HAT ),
               "... and the rewards with them" );
    achievementsBind( nullptr );
    // The numbers kept for the branches: gaps do not hurt.
    log.check( static_cast<int>( REWARD_ANGLER_HAT ) == 16 && static_cast<int>( BallLookE::KOI ) == 14,
               "the saved numbers are the agreed ones (reward 16, ball 14)" );
}

/** @brief Records: only a longer one is a record, a shorter one never takes it. */
void recordChecks( SimLog &log )
{
    SettingsS       s;
    const FishTimeS w = { WATER_SEA, ThemeE::LINKS, 1, 1 };
    FishingS        g;
    fishStart( g, 99 );
    float best[FishCount] = {};
    int   records = 0, wrong = 0;
    for ( int k = 0; k < 120; ++k )
    {
        fishOne( g, w, &s, HandS{} );
        const int   f = g.m_fish;
        const float cm = std::round( g.m_cm );
        if ( fishInfo( f ).m_find )
        {
            wrong += g.m_record || fishRecord( s, f ) != 0.0f ? 1 : 0;
            continue;
        }
        const bool rec = best[f] > 0.0f && cm > best[f];
        records += rec ? 1 : 0;
        best[f] = std::max( best[f], cm );
        wrong += rec != g.m_record || std::fabs( fishRecord( s, f ) - best[f] ) > 0.01f ||
                         ( best[f] == cm && !rec &&
                           g.m_new != ( s.m_stats[std::string( "fish_n_" ) + fishInfo( f ).m_id] < 1.5f ) && g.m_new )
                     ? 1
                     : 0;
    }
    log.check( wrong == 0 && records > 2,
               "120 catches by the sea: %d records, each longer than the one before, none lost", records );
}

/** @brief The calm hand: slow answers do, nothing needs hammering, a miss costs nothing. */
void calmChecks( SimLog &log, unsigned seed )
{
    // A slow hand: answers a bite after 1.3 s, sees the zone 0.35 s late, lets the marker run.
    const HandS slow = { 1.3f, 0.35f, 0.08f };
    int         slips = 0, caught = 0, presses = 0;
    float       fastest = 99.0f, time = 0.0f;
    for ( unsigned water : { 1u, 2u, 4u, 8u } )
        for ( int se = 0; se < 4; ++se )
        {
            FishingS g;
            fishStart( g, seed + water * 31u + static_cast<unsigned>( se ) );
            for ( int k = 0; k < 8; ++k )
            {
                const SessionS r = fishOne( g, { water, ThemeE::ORCHARD, se, 3 }, nullptr, slow );
                slips += r.m_slips, presses += r.m_presses, time += r.m_time;
                caught += r.m_time < 600.0f ? 1 : 0;
                fastest = std::min( fastest, r.m_fastest );
            }
        }
    log.check( caught == 128 && slips <= 2,
               "a slow hand (1.3 s to answer, 0.35 s behind the zone) lands %d of 128, %d slipped off first", caught,
               slips );
    log.check( fastest > 0.45f && presses / 128.0f < 14.0f,
               "no hammering: %.1f presses a catch, never two within %.2f s; a catch takes %.0f s", presses / 128.0f,
               fastest, time / 128.0f );

    // Nobody presses: the float dives again and again, nothing runs out.
    FishingS g;
    fishStart( g, seed + 7u );
    const FishTimeS w = { WATER_POND, ThemeE::PARKLAND, 1, 2 };
    SettingsS       s;
    unsigned        ev = 0;
    int             misses = 0, bites = 0;
    bool            stays = true;
    for ( float t = 0.0f; t < 2.0f; t += Step )
        fishUpdate( g, w, &s, Step, t > 1.0f && g.m_step == FishStepE::READY, false );
    const int kind = [&]()
    {
        for ( float t = 0.0f; t < 1.0f; t += Step ) fishUpdate( g, w, &s, Step, false, false );
        return g.m_fish;
    }();
    for ( float t = 0.0f; t < 180.0f; t += Step )
    {
        ev = fishUpdate( g, w, &s, Step, false, false );
        misses += ev & FISH_EV_MISS ? 1 : 0, bites += ev & FISH_EV_BITE ? 1 : 0;
        stays = stays && ( g.m_step == FishStepE::WAIT || g.m_step == FishStepE::BITE ) && g.m_fish == kind;
    }
    log.check( stays && misses > 15 && bites >= misses,
               "three minutes without a press: %d bites let go, the same fish comes back every time", misses );
    // Always too early: startled, never gone.
    int early = 0;
    stays = true;
    for ( float t = 0.0f; t < 60.0f; t += Step )
    {
        ev = fishUpdate( g, w, &s, Step, g.m_step == FishStepE::WAIT && std::fmod( t, 0.8f ) < Step, false );
        early += ev & FISH_EV_EARLY ? 1 : 0;
        stays = stays && ( g.m_step == FishStepE::WAIT || g.m_step == FishStepE::BITE ) && g.m_fish == kind;
    }
    log.check( stays && early > 20, "pressed too early %d times: the fish waits all the same", early );
    // Never and always held: it slips off, and the next cast is there at once; nothing is counted.
    for ( bool hold : { false, true } )
    {
        fishStart( g, seed + 11u );
        bool  slipped = false, press = false, h = false;
        float t = 0.0f;
        for ( ; t < 120.0f && !slipped; t += Step )
        {
            fishHands( g, press, h );
            slipped = fishUpdate( g, w, &s, Step, press, hold ) & FISH_EV_SLIP;
        }
        const SessionS r = fishOne( g, w, nullptr, HandS{} );
        log.check( slipped && r.m_time < 60.0f,
                   "the button %s: the fish slips off, the next one is caught %.0f s later",
                   hold ? "always held" : "never held", r.m_time );
    }
    log.check( s.m_discovered.empty() && s.m_stats.empty(), "none of that wrote anything into the book" );
}

/** @brief What the walk pays: the hole's places once, a look for a seat every 0.15 m by the water. */
void costChecks( SimLog &log )
{
    Terrain t;
    t.build( course( 1 ).m_holes[1] );
    using ClockT = std::chrono::steady_clock;
    const auto                   t0 = ClockT::now();
    const std::vector<FishSpotS> places = fishPlaces( t );
    const auto                   t1 = ClockT::now();
    int                          n = 0, found = 0;
    for ( const FishSpotS &s : places )
        for ( int k = 0; k < 400; ++k, ++n )
        {
            FishSpotS q;
            found += fishSpotNear( t, { s.m_from.x + 0.05f * ( k % 20 - 10 ), s.m_from.z + 0.05f * ( k / 20 - 10 ) },
                                   2.0f, q )
                         ? 1
                         : 0;
        }
    const auto  t2 = ClockT::now();
    const float once = std::chrono::duration<float, std::milli>( t1 - t0 ).count();
    const float look = std::chrono::duration<float, std::milli>( t2 - t1 ).count() / std::max( 1, n );
    log.check( once < 60.0f && look < 3.0f,
               "the places of a hole cost %.1f ms once, a look round the bank %.3f ms (%d of %d found a seat)", once,
               look, found, n );
}

/** @brief The suite "fishing". */
void fishingSuite( SimLog &log, unsigned seed )
{
    costChecks( log );
    tableChecks( log );
    const std::vector<PlaceS> all = placeChecks( log );
    feastChecks( log );
    catchChecks( log, all, seed );
    recordChecks( log );
    calmChecks( log, seed );
}

const SimSuiteRegistrarS g_fishing( "fishing", &fishingSuite );

}   // namespace

}   // namespace evergreen
