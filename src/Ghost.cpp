/**
 * @file Ghost.cpp
 * @brief The ghost's paths: recording, playing, packing.
 * @author Rene Weller
 */
#include "Ghost.h"

#include "Ball.h"
#include "Config.h"
#include "Terrain.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

namespace evergreen
{

namespace
{

constexpr char     Magic[4] = { 'E', 'G', 'G', 'H' };   ///< the file's first bytes
constexpr uint64_t Version = 1;                         ///< the format's number

/** @brief A point in whole centimetres and milliseconds, as the file has it. */
struct CellS
{
    int64_t m_ms = 0;                ///< since the strike
    int64_t m_at[3] = { 0, 0, 0 };   ///< x, y, z
};

/** @return the checksum (FNV-1a, 32 bits) */
uint32_t checksum( const char *data, size_t n )
{
    uint32_t h = 2166136261u;
    for ( size_t i = 0; i < n; ++i ) h = ( h ^ static_cast<unsigned char>( data[i] ) ) * 16777619u;
    return h;
}

/** @brief Writes an unsigned number. */
void putU( std::string &out, uint64_t v )
{
    while ( v >= 128 )
    {
        out += static_cast<char>( ( v & 127 ) | 128 );
        v >>= 7;
    }
    out += static_cast<char>( v );
}

/** @brief Writes a signed number. */
void putS( std::string &out, int64_t v )
{
    putU( out, ( static_cast<uint64_t>( v ) << 1 ) ^ static_cast<uint64_t>( v >> 63 ) );
}

/** @brief Reads numbers; the first thing that does not fit makes every later one fail too. */
class Reader
{
public:
    /** @brief Reads the first n bytes. */
    Reader( const std::string &s, size_t n ) : m_s( s ), m_n( n ) {}

    /**
     * @param[in] most  the largest allowed
     * @return an unsigned number, 0 on failure
     */
    uint64_t u( uint64_t most )
    {
        uint64_t v = 0;
        for ( int shift = 0; shift < 63; shift += 7 )
        {
            if ( m_at >= m_n ) break;
            const unsigned char c = static_cast<unsigned char>( m_s[m_at++] );
            v |= static_cast<uint64_t>( c & 127 ) << shift;
            if ( c < 128 )
            {
                if ( v > most ) break;
                return m_ok ? v : 0;
            }
        }
        m_ok = false;
        return 0;
    }

    /**
     * @param[in] most  the largest amount allowed
     * @return a signed number, 0 on failure
     */
    int64_t s( int64_t most )
    {
        const uint64_t v = u( static_cast<uint64_t>( most ) * 2 + 1 );
        return static_cast<int64_t>( v >> 1 ) ^ -static_cast<int64_t>( v & 1 );
    }

    /** @return the next n bytes */
    std::string bytes( size_t n )
    {
        if ( !m_ok || n > m_n - m_at )
        {
            m_ok = false;
            return "";
        }
        m_at += n;
        return m_s.substr( m_at - n, n );
    }

    /** @brief Fails. */
    void fail() { m_ok = false; }

    /** @return nothing failed so far */
    bool ok() const { return m_ok; }

    /** @return everything was read */
    bool done() const { return m_ok && m_at == m_n; }

private:
    const std::string &m_s;
    size_t             m_n = 0, m_at = 0;
    bool               m_ok = true;
};

/** @return where the ball would be if it went on straight from the last two points (the packing's guess) */
int64_t guess( const CellS &before, const CellS &last, int64_t ms, int axis, int known )
{
    const int64_t span = last.m_ms - before.m_ms;
    if ( known < 2 || span <= 0 ) return last.m_at[axis];
    return last.m_at[axis] + ( last.m_at[axis] - before.m_at[axis] ) * ms / span;
}

/** @return the folder of the ghosts */
std::filesystem::path ghostFolder()
{
    const std::string d = dataDir();
    return std::filesystem::path( std::u8string( d.begin(), d.end() ) ) / "ghosts";
}

/** @return a key is made of harmless characters only (it names a file) */
bool cleanKey( const std::string &key )
{
    return !key.empty() && key.size() <= 48 &&
           std::all_of( key.begin(), key.end(), []( char c )
                        { return ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) || c == '_' || c == '-'; } );
}

}   // namespace

Vector3 GhostShotS::at( float t ) const
{
    if ( m_path.empty() ) return {};
    const float ms = t * 1000.0f;
    const auto  it = std::upper_bound( m_path.begin(), m_path.end(), ms,
                                       []( float v, const GhostPointS &p ) { return v < p.m_ms; } );
    if ( it == m_path.begin() ) return m_path.front().m_pos;
    if ( it == m_path.end() ) return m_path.back().m_pos;
    const GhostPointS &a = *( it - 1 ), &b = *it;
    return Vector3Lerp( a.m_pos, b.m_pos, ( ms - a.m_ms ) / static_cast<float>( std::max( 1, b.m_ms - a.m_ms ) ) );
}

int GhostRunS::strokes( size_t n ) const
{
    int sum = 0;
    for ( size_t i = 0; i < std::min( n, m_holes.size() ); ++i ) sum += m_holes[i].m_strokes;
    return sum;
}

const GhostHoleS *GhostRunS::hole( int index ) const
{
    for ( const GhostHoleS &h : m_holes )
        if ( h.m_hole == index ) return &h;
    return nullptr;
}

void GhostRecorder::start( const std::string &key, int date, int difficulty )
{
    m_run = GhostRunS{};
    m_run.m_key = key;
    m_run.m_date = date;
    m_run.m_difficulty = difficulty;
    m_flying = false;
}

void GhostRecorder::holeStart( int hole, int par )
{
    if ( !m_run.m_holes.empty() && m_run.m_holes.back().m_hole == hole ) m_run.m_holes.pop_back();   // begun again
    GhostHoleS h;
    h.m_hole = hole;
    h.m_par = par;
    m_run.m_holes.push_back( h );
    m_flying = false;
}

void GhostRecorder::strike( Vector3 from )
{
    if ( m_run.m_holes.empty() ) return;
    m_run.m_holes.back().m_shots.push_back( {} );
    m_time = 0.0f;
    m_flying = true;
    add( from );
}

void GhostRecorder::add( Vector3 pos )
{
    std::vector<GhostPointS> &path = m_run.m_holes.back().m_shots.back().m_path;
    const int                 ms = static_cast<int>( std::lround( m_time * 1000.0f ) );
    if ( !path.empty() && ms <= path.back().m_ms )
        path.back().m_pos = pos;
    else
        path.push_back( { ms, pos } );
}

void GhostRecorder::step( float dt, Vector3 pos, bool keep )
{
    if ( !m_flying ) return;
    m_time += dt;
    const std::vector<GhostPointS> &path = m_run.m_holes.back().m_shots.back().m_path;
    if ( static_cast<int>( path.size() ) >= GhostMaxPoints ) return;
    if ( keep || m_time * 1000.0f - path.back().m_ms >= GhostStep * 1000.0f - 1.0f ) add( pos );
}

void GhostRecorder::shotEnd( Vector3 pos, bool holed, bool lost )
{
    if ( !m_flying ) return;
    m_flying = false;
    add( pos );
    m_run.m_holes.back().m_shots.back().m_holed = holed;
    m_run.m_holes.back().m_shots.back().m_lost = lost;
}

void GhostRecorder::takeBack()
{
    m_flying = false;
    if ( !m_run.m_holes.empty() && !m_run.m_holes.back().m_shots.empty() ) m_run.m_holes.back().m_shots.pop_back();
}

void GhostRecorder::holeDone( int strokes )
{
    m_flying = false;
    if ( !m_run.m_holes.empty() ) m_run.m_holes.back().m_strokes = strokes;
}

std::string ghostPack( const GhostRunS &run )
{
    std::string out( Magic, 4 );
    putU( out, Version );
    putU( out, static_cast<uint64_t>( std::max( 0, run.m_date ) ) );
    putU( out, static_cast<uint64_t>( std::max( 0, run.m_difficulty ) ) );
    putU( out, run.m_key.size() );
    out += run.m_key;
    putU( out, run.m_holes.size() );
    for ( const GhostHoleS &h : run.m_holes )
    {
        for ( int v : { h.m_hole, h.m_par, h.m_strokes, static_cast<int>( h.m_shots.size() ) } )
            putU( out, static_cast<uint64_t>( std::max( 0, v ) ) );
        for ( const GhostShotS &s : h.m_shots )
        {
            putU( out, ( s.m_holed ? 1u : 0u ) | ( s.m_lost ? 2u : 0u ) );
            putU( out, s.m_path.size() );
            CellS before, last;
            int   known = 0;
            for ( const GhostPointS &p : s.m_path )
            {
                const float v[3] = { p.m_pos.x, p.m_pos.y, p.m_pos.z };
                CellS       now;
                now.m_ms = std::max<int64_t>( last.m_ms, p.m_ms );
                putU( out, static_cast<uint64_t>( now.m_ms - last.m_ms ) );
                for ( int a = 0; a < 3; ++a )
                {
                    now.m_at[a] = std::llround( v[a] * 100.0f );
                    putS( out, now.m_at[a] - guess( before, last, now.m_ms - last.m_ms, a, known ) );
                }
                before = last;
                last = now;
                ++known;
            }
        }
    }
    const uint32_t sum = checksum( out.data(), out.size() );
    for ( int i = 0; i < 4; ++i ) out += static_cast<char>( ( sum >> ( 8 * i ) ) & 255 );
    return out;
}

bool ghostUnpack( const std::string &bytes, GhostRunS &run )
{
    run = GhostRunS{};
    if ( bytes.size() < 12 || bytes.size() > GhostMaxBytes || bytes.compare( 0, 4, Magic, 4 ) != 0 ) return false;
    const size_t body = bytes.size() - 4;
    uint32_t     sum = 0;
    for ( int i = 0; i < 4; ++i )
        sum |= static_cast<uint32_t>( static_cast<unsigned char>( bytes[body + i] ) ) << ( 8 * i );
    if ( sum != checksum( bytes.data(), body ) ) return false;
    GhostRunS r;
    Reader    in( bytes, body );
    in.bytes( 4 );
    if ( in.u( 255 ) != Version ) return false;
    r.m_date = static_cast<int>( in.u( 99991231 ) );
    r.m_difficulty = static_cast<int>( in.u( 2 ) );
    r.m_key = in.bytes( static_cast<size_t>( in.u( 48 ) ) );
    const int holes = static_cast<int>( in.u( 36 ) );
    for ( int i = 0; i < holes && in.ok(); ++i )
    {
        GhostHoleS h;
        h.m_hole = static_cast<int>( in.u( 99 ) );
        h.m_par = static_cast<int>( in.u( 9 ) );
        h.m_strokes = static_cast<int>( in.u( 200 ) );
        const int shots = static_cast<int>( in.u( 200 ) );
        for ( int k = 0; k < shots && in.ok(); ++k )
        {
            GhostShotS     s;
            const uint64_t flags = in.u( 3 );
            s.m_holed = ( flags & 1 ) != 0;
            s.m_lost = ( flags & 2 ) != 0;
            const int points = static_cast<int>( in.u( GhostMaxPoints + 1 ) );
            CellS     before, last;
            for ( int n = 0; n < points && in.ok(); ++n )
            {
                CellS         now;
                const int64_t ms = static_cast<int64_t>( in.u( 600000 ) );
                now.m_ms = last.m_ms + ms;
                for ( int a = 0; a < 3; ++a )
                {
                    now.m_at[a] = guess( before, last, ms, a, n ) + in.s( 1000000 );
                    if ( std::llabs( now.m_at[a] ) > 1000000 ) in.fail();   // ten kilometres off is no golf shot
                }
                if ( now.m_ms > 3600000 ) in.fail();
                if ( !in.ok() ) break;
                s.m_path.push_back( { static_cast<int>( now.m_ms ),
                                      { now.m_at[0] / 100.0f, now.m_at[1] / 100.0f, now.m_at[2] / 100.0f } } );
                before = last;
                last = now;
            }
            h.m_shots.push_back( std::move( s ) );
        }
        r.m_holes.push_back( std::move( h ) );
    }
    if ( !in.done() ) return false;
    run = std::move( r );
    return true;
}

std::string ghostKey( const std::string &courseId, const std::string &length )
{
    if ( length != "3" && length != "9" && length != "9b" && length != "18" ) return "";
    return courseId + "_" + length;
}

bool ghostLoad( const std::string &key, GhostRunS &run )
{
    run = GhostRunS{};
    if ( !cleanKey( key ) ) return false;
    std::ifstream in( ghostFolder() / ( key + ".ghost" ), std::ios::binary );
    if ( !in ) return false;
    std::string bytes( GhostMaxBytes + 1, '\0' );
    in.read( bytes.data(), static_cast<std::streamsize>( bytes.size() ) );
    bytes.resize( static_cast<size_t>( in.gcount() ) );
    if ( !ghostUnpack( bytes, run ) || run.m_key != key )
    {
        run = GhostRunS{};
        return false;
    }
    return true;
}

bool ghostSave( const GhostRunS &run )
{
    const std::string bytes = ghostPack( run );
    if ( !cleanKey( run.m_key ) || bytes.size() > GhostMaxBytes ) return false;
    const std::filesystem::path dir = ghostFolder(), file = dir / ( run.m_key + ".ghost" ),
                                next = dir / ( run.m_key + ".tmp" );
    std::error_code ec;
    std::filesystem::create_directories( dir, ec );
    {
        std::ofstream out( next, std::ios::binary | std::ios::trunc );
        if ( !out ) return false;
        out.write( bytes.data(), static_cast<std::streamsize>( bytes.size() ) );
        out.close();
        if ( !out )
        {
            std::filesystem::remove( next, ec );
            return false;
        }
    }
    std::filesystem::rename( next, file, ec );   // takes the old file's place
    if ( ec )
    {
        std::error_code ignore;
        std::filesystem::remove( next, ignore );
        return false;
    }
    return true;
}

bool ghostBetter( const GhostRunS &run, const GhostRunS &old )
{
    if ( run.m_holes.empty() || run.strokes() <= 0 ) return false;
    if ( old.m_key != run.m_key || old.m_holes.empty() ) return true;
    if ( ( run.m_key == "daily" || run.m_key == "late" ) && old.m_date != run.m_date ) return true;
    return run.strokes() < old.strokes();
}

bool ghostFits( const GhostHoleS &hole, const Terrain &terrain )
{
    auto lies = [&]( Vector3 p ) { return std::fabs( p.y - BallRadius - terrain.heightAt( p.x, p.z ) ) < 0.5f; };
    for ( const GhostShotS &s : hole.m_shots )
    {
        if ( s.m_path.empty() ) continue;
        if ( !lies( s.m_path.front().m_pos ) ) return false;
        if ( !s.m_lost && !s.m_holed && !lies( s.m_path.back().m_pos ) ) return false;
    }
    return true;
}

}   // namespace evergreen
