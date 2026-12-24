/**
 * @file Tournament.cpp
 * @brief The field, its simulation, the leaderboard, the podium.
 * @author Rene Weller
 */
#include "Tournament.h"

#include "Clubs.h"
#include "Course.h"
#include "Lang.h"
#include "Rivals.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

namespace evergreen
{

int TournamentS::holeAt( int k ) const
{
    if ( m_holes.empty() ) return 0;
    const int n = static_cast<int>( m_holes.size() );
    return m_holes[std::clamp( k, 0, holesTotal() - 1 ) % n];
}

int TournamentS::parAt( int k ) const
{
    const CourseSpecS &c = course( m_course );
    if ( c.m_holes.empty() ) return 4;
    return c.m_holes[std::clamp( holeAt( k ), 0, static_cast<int>( c.m_holes.size() ) - 1 )].m_par;
}

std::vector<int> pickField( int difficulty, int size, unsigned seed, int maxLevel )
{
    const int lo = std::clamp( difficulty, 0, 2 ), hi = lo + 1;   // the field's two main levels
    std::vector<int> main, rest;
    for ( int i = 0; i < rivalCount(); ++i )
    {
        const int lv = static_cast<int>( rival( i ).m_level );
        if ( lv > maxLevel ) continue;
        ( lv == lo || lv == hi ? main : rest ).push_back( i );
    }
    Rng  rng( seed * 2654435761u + 17u );
    auto shuffle = [&]( std::vector<int> &v )
    {
        for ( int i = static_cast<int>( v.size() ) - 1; i > 0; --i ) std::swap( v[i], v[rng.below( i + 1 )] );
    };
    shuffle( main );
    // The rest: the nearest levels first.
    shuffle( rest );
    std::stable_sort( rest.begin(), rest.end(), [&]( int a, int b )
                      {
                          auto gap = [&]( int r )
                          {
                              const int lv = static_cast<int>( rival( r ).m_level );
                              return lv < lo ? lo - lv : lv - hi;
                          };
                          return gap( a ) < gap( b );
                      } );
    std::vector<int> f;
    for ( int r : main )
        if ( static_cast<int>( f.size() ) < size ) f.push_back( r );
    for ( int r : rest )
        if ( static_cast<int>( f.size() ) < size ) f.push_back( r );
    std::stable_sort( f.begin(), f.end(), []( int a, int b ) { return rivalSkill( a ) > rivalSkill( b ); } );
    return f;
}

std::vector<LeaderRowS> leaderboard( const TournamentS &t, int holes )
{
    std::vector<LeaderRowS> rows;
    auto                    add = [&]( int who, const std::string &name, const std::vector<int> &strokes )
    {
        LeaderRowS r;
        r.m_who = who;
        r.m_name = name;
        r.m_thru = std::min( holes, static_cast<int>( strokes.size() ) );
        int par = 0;
        for ( int k = 0; k < r.m_thru; ++k )
        {
            r.m_strokes += strokes[k];
            par += t.parAt( k );
        }
        r.m_toPar = r.m_strokes - par;
        r.m_last = r.m_thru > 0 ? strokes[r.m_thru - 1] - t.parAt( r.m_thru - 1 ) : 0;
        rows.push_back( r );
    };
    add( -1, t.m_playerName.empty() ? std::string( L( "Du", "You" ) ) : t.m_playerName, t.m_player );
    for ( size_t i = 0; i < t.m_field.size(); ++i )
        add( static_cast<int>( i ), rivalName( t.m_field[i] ), i < t.m_fieldStrokes.size() ? t.m_fieldStrokes[i] : std::vector<int>{} );
    std::stable_sort( rows.begin(), rows.end(), []( const LeaderRowS &a, const LeaderRowS &b )
                      {
                          if ( a.m_toPar != b.m_toPar ) return a.m_toPar < b.m_toPar;
                          if ( ( a.m_who < 0 ) != ( b.m_who < 0 ) ) return a.m_who < 0;
                          return a.m_name < b.m_name;
                      } );
    for ( size_t i = 0; i < rows.size(); ++i )
    {
        int better = 0, same = 0;
        for ( const LeaderRowS &o : rows )
        {
            better += o.m_toPar < rows[i].m_toPar;
            same += o.m_toPar == rows[i].m_toPar;
        }
        rows[i].m_pos = better + 1;
        rows[i].m_tied = same > 1;
    }
    return rows;
}

std::string placeText( const LeaderRowS &row )
{
    return ( row.m_tied ? "T" : "" ) + std::to_string( row.m_pos );
}

std::string toParText( int d )
{
    if ( d == 0 ) return "E";
    char buf[16];
    std::snprintf( buf, sizeof( buf ), "%+d", d );
    return buf;
}

std::vector<std::string> podiumLines( const std::vector<LeaderRowS> &board, bool places )
{
    std::vector<std::string> out;
    if ( board.empty() ) return out;
    const LeaderRowS *me = nullptr;
    for ( const LeaderRowS &r : board )
        if ( r.m_who < 0 ) me = &r;
    char buf[256];
    if ( me && me->m_pos == 1 && !me->m_tied )
        out.push_back( L( "Du gewinnst das Turnier – herzlichen Glückwunsch!", "You win the tournament – congratulations!" ) );
    else if ( me && me->m_pos == 1 )
        out.push_back( L( "Geteilter Sieg – ein Pokal für jeden!", "A shared win – a trophy for each of you!" ) );
    else
    {
        std::string names;
        for ( const LeaderRowS &r : board )
            if ( r.m_pos == 1 ) names += ( names.empty() ? "" : ", " ) + r.m_name;
        std::snprintf( buf, sizeof( buf ), board[0].m_tied ? L( "%s teilen sich den Sieg mit %s.", "%s share the win at %s." ) : L( "%s gewinnt mit %s.", "%s wins at %s." ),
                       names.c_str(), toParText( board[0].m_toPar ).c_str() );
        out.push_back( buf );
    }
    // The podium: up to three places (ties share one).
    for ( int place = 1; places && place <= 3; ++place )
    {
        std::string names;
        int         toPar = 0;
        for ( const LeaderRowS &r : board )
            if ( r.m_pos == place )
            {
                names += ( names.empty() ? "" : ", " ) + r.m_name;
                toPar = r.m_toPar;
            }
        if ( names.empty() ) continue;
        std::snprintf( buf, sizeof( buf ), L( "%d. Platz: %s (%s)", "Place %d: %s (%s)" ), place, names.c_str(), toParText( toPar ).c_str() );
        out.push_back( buf );
    }
    if ( me && me->m_pos > 3 )
    {
        std::snprintf( buf, sizeof( buf ), L( "Du wirst %s. mit %s – schön gespielt!", "You finish %s at %s – nicely played!" ), placeText( *me ).c_str(),
                       toParText( me->m_toPar ).c_str() );
        out.push_back( buf );
    }
    if ( places ) out.push_back( L( "Bei Tee und Kuchen werden die Pokale überreicht.", "The trophies are handed out over tea and cake." ) );
    return out;
}

std::vector<Autopilot> fieldPilots( const TournamentS &t )
{
    std::vector<Autopilot> p;
    for ( size_t i = 0; i < t.m_field.size(); ++i ) p.push_back( rivalPilot( t.m_field[i], t.m_seed * 7907u + static_cast<unsigned>( t.m_field[i] ) * 613u + 11u ) );
    return p;
}

std::vector<int> playFieldHole( const TournamentS &t, int k, const Terrain &terrain, std::vector<Autopilot> &pilots, const std::atomic<bool> *stop )
{
    std::vector<int> s( t.m_field.size(), 0 );
    for ( size_t i = 0; i < t.m_field.size() && i < pilots.size(); ++i )
    {
        if ( stop && stop->load() ) break;
        const unsigned   seed = t.m_seed * 7919u + static_cast<unsigned>( k ) * 31u + static_cast<unsigned>( i ) * 1009u + 1u;
        const CharacterS golfer = rivalCharacter( t.m_field[i] );
        s[i] = pilotPlayHole( terrain, pilots[i], golfer, seed, t.m_windScale ).m_score.m_strokes;
    }
    return s;
}

void FieldSim::start( const TournamentS &t )
{
    stop();
    m_t = t;
    m_t.m_fieldStrokes.assign( t.m_field.size(), {} );
    m_ready = 0;
    m_stop = false;
    m_done = false;
    (void)club( 0 );          // the club table and the registries are built here, not on the worker
    (void)course( t.m_course );
    (void)rivalCount();
    (void)characterCount();
    m_thread = std::thread( [this]()
                            {
                                std::vector<Autopilot> pilots = fieldPilots( m_t );
                                Terrain                terrain;
                                int                    built = -1;
                                for ( int k = 0; k < m_t.holesTotal() && !m_stop; ++k )
                                {
                                    const int idx = m_t.holeAt( k );
                                    if ( idx != built ) terrain.build( course( m_t.m_course ).m_holes[idx] ), built = idx;
                                    const std::vector<int> s = playFieldHole( m_t, k, terrain, pilots, &m_stop );
                                    if ( m_stop ) break;   // an unfinished hole is not kept
                                    {
                                        std::lock_guard<std::mutex> lock( m_mutex );
                                        for ( size_t i = 0; i < s.size(); ++i ) m_t.m_fieldStrokes[i].push_back( s[i] );
                                    }
                                    m_ready = k + 1;
                                }
                                m_done = true;
                            } );
}

void FieldSim::stop()
{
    m_stop = true;
    if ( m_thread.joinable() ) m_thread.join();
    m_thread = std::thread();
}

void FieldSim::waitFor( int holes ) const
{
    while ( m_ready.load() < holes && m_thread.joinable() && !m_stop && !m_done ) std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
}

void FieldSim::copyInto( TournamentS &t ) const
{
    std::lock_guard<std::mutex> lock( m_mutex );
    t.m_fieldStrokes = m_t.m_fieldStrokes;
}

void FieldSim::runAll( TournamentS &t )
{
    t.m_fieldStrokes.assign( t.m_field.size(), {} );
    std::vector<Autopilot> pilots = fieldPilots( t );
    Terrain                terrain;
    int                    built = -1;
    for ( int k = 0; k < t.holesTotal(); ++k )
    {
        const int idx = t.holeAt( k );
        if ( idx != built ) terrain.build( course( t.m_course ).m_holes[idx] ), built = idx;
        const std::vector<int> s = playFieldHole( t, k, terrain, pilots );
        for ( size_t i = 0; i < s.size(); ++i ) t.m_fieldStrokes[i].push_back( s[i] );
    }
}

}   // namespace evergreen
