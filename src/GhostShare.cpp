/**
 * @file GhostShare.cpp
 * @brief The `.evghost` files: packing, the checks, the folder.
 * @author Rene Weller
 */
#include "GhostShare.h"

#include "CharacterEditor.h"
#include "Characters.h"
#include "Course.h"
#include "Daily.h"
#include "Lang.h"
#include "Platform.h"
#include "Round.h"
#include "SaveBackup.h"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <random>
#include <system_error>

namespace evergreen
{

namespace fs = std::filesystem;

namespace
{

constexpr char          Mark[8] = { 'E', 'V', 'G', 'H', 'O', 'S', 'T', '\x1a' };
constexpr std::uint32_t Version = 1;                ///< the newest layout this build reads and the one it writes
constexpr size_t        HeadSize = 8 + 4 + 4 + 2;   ///< up to the name
constexpr size_t        MaxName = 64;               ///< a name's bytes in the file
constexpr float         Beyond = 200.0f;            ///< a ball flies at most this far past out of bounds (m)
constexpr float         MaxHeight = 400.0f;         ///< ... and this far up or down
constexpr float         MaxSpeed = 140.0f;          ///< no ball is faster (m/s; the hardest drive starts at about 80)

bool g_test = false;   ///< shareTestRun()

/** @return the CRC-32 of n bytes */
std::uint32_t crc32( const char *data, size_t n )
{
    static const std::array<std::uint32_t, 256> table = []()
    {
        std::array<std::uint32_t, 256> t{};
        for ( std::uint32_t i = 0; i < 256; ++i )
        {
            std::uint32_t c = i;
            for ( int k = 0; k < 8; ++k ) c = c & 1 ? 0xEDB88320u ^ ( c >> 1 ) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    std::uint32_t c = 0xFFFFFFFFu;
    for ( size_t i = 0; i < n; ++i ) c = table[( c ^ static_cast<unsigned char>( data[i] ) ) & 255u] ^ ( c >> 8 );
    return c ^ 0xFFFFFFFFu;
}

/** @brief Writes a number, the lowest byte first. */
void put( std::string &out, std::uint32_t v, int bytes )
{
    for ( int i = 0; i < bytes; ++i ) out += static_cast<char>( ( v >> ( 8 * i ) ) & 255u );
}

/** @return a number; the caller has checked that its bytes are there */
std::uint32_t get( const std::string &in, size_t at, int bytes )
{
    std::uint32_t v = 0;
    for ( int i = 0; i < bytes; ++i )
        v |= static_cast<std::uint32_t>( static_cast<unsigned char>( in[at + i] ) ) << ( 8 * i );
    return v;
}

/** @return UTF-8 as a path */
fs::path fromUtf8( const std::string &s )
{
    return fs::path( std::u8string( s.begin(), s.end() ) );
}

/** @return a letter the names may have (and the font has) */
bool nameLetter( int cp )
{
    return ( cp >= 'A' && cp <= 'Z' ) || ( cp >= 'a' && cp <= 'z' ) || ( cp >= '0' && cp <= '9' ) || cp == ' ' ||
           cp == '-' || cp == '.' || ( cp >= 0xC0 && cp <= 0x17F && cp != 0xD7 && cp != 0xF7 );
}

/** @brief Reads a file of at most so many bytes. @return all of it was read */
bool readAll( const fs::path &file, std::string &out, size_t limit )
{
    out.clear();
    std::error_code ec;
    if ( !fs::is_regular_file( file, ec ) ) return false;
    const std::uintmax_t size = fs::file_size( file, ec );
    if ( ec || size > limit ) return false;
    std::ifstream in( file, std::ios::binary );
    if ( !in ) return false;
    out.resize( static_cast<size_t>( size ) );
    if ( size > 0 ) in.read( out.data(), static_cast<std::streamsize>( size ) );
    return static_cast<bool>( in );   // a file that shrank meanwhile is not read
}

/** @brief The lengths that keep a ghost. */
struct LengthS
{
    const char *m_name;    ///< roundLength()
    int         m_from;    ///< the first hole
    int         m_count;   ///< how many
};

constexpr LengthS Lengths[] = { { "3", 0, 3 }, { "9", 0, 9 }, { "9b", 9, 9 }, { "18", 0, 18 } };

/** @brief Which round a key stands for. */
struct RoundOfS
{
    int            m_course = -1;        ///< the course (-1: none of ours)
    const LengthS *m_length = nullptr;   ///< the length (nullptr: a daily hole)
};

/** @return the round of a key, looked up among this version's own */
RoundOfS roundOf( const GhostRunS &run )
{
    RoundOfS r;
    if ( run.m_key == "daily" || run.m_key == "late" )
    {
        if ( parseDate( std::to_string( run.m_date ) ) == run.m_date && run.m_date > 0 )
            r.m_course = dailyPlace( run.m_date ).m_course;
        return r;
    }
    for ( int c = 0; c < courseCount(); ++c )
        for ( const LengthS &l : Lengths )
            if ( run.m_key == ghostKey( course( c ).m_id, l.m_name ) &&
                 static_cast<int>( course( c ).m_holes.size() ) >= l.m_from + l.m_count )
            {
                r.m_course = c;
                r.m_length = &l;
                return r;
            }
    return r;
}

/** @return a hole's recorded shots stay where a ball can be */
bool pathsFit( const GhostHoleS &h, const HoleSpecS &spec )
{
    Vector2 lo = { 1e9f, 1e9f }, hi = { -1e9f, -1e9f };
    auto    grow = [&]( Vector2 p )
    {
        lo = { std::min( lo.x, p.x ), std::min( lo.y, p.y ) };
        hi = { std::max( hi.x, p.x ), std::max( hi.y, p.y ) };
    };
    for ( const FairwayPointS &p : spec.m_fairway ) grow( p.m_pos );
    for ( const TeeS &t : spec.m_tees ) grow( t.m_pos );
    grow( spec.m_green.m_centre );
    const float room = std::clamp( spec.m_bounds, 0.0f, 300.0f ) + Beyond;
    for ( const GhostShotS &s : h.m_shots )
    {
        if ( s.m_path.empty() ) return false;
        const GhostPointS *last = nullptr;
        for ( const GhostPointS &p : s.m_path )
        {
            const Vector3 v = p.m_pos;
            if ( !std::isfinite( v.x ) || !std::isfinite( v.y ) || !std::isfinite( v.z ) ||
                 std::fabs( v.y ) > MaxHeight )
                return false;
            if ( v.x < lo.x - room || v.x > hi.x + room || v.z < lo.y - room || v.z > hi.y + room ) return false;
            if ( last && ( p.m_ms < last->m_ms ||
                           Vector3Distance( v, last->m_pos ) > 6.0f + MaxSpeed * ( p.m_ms - last->m_ms ) / 1000.0f ) )
                return false;
            last = &p;
        }
    }
    return true;
}

/** @return a name in letters every file system has ("Jörg" -> "Joerg") */
std::string plainName( const std::string &name )
{
    static const struct
    {
        const char *m_from;
        const char *m_to;
    } umlauts[] = { { "ä", "ae" }, { "ö", "oe" }, { "ü", "ue" }, { "Ä", "Ae" }, { "Ö", "Oe" }, { "Ü", "Ue" },
                    { "ß", "ss" }, { "é", "e" },  { "è", "e" },  { "á", "a" },  { "à", "a" } };
    std::string out;
    for ( size_t i = 0; i < name.size(); )
    {
        bool done = false;
        for ( const auto &u : umlauts )
            if ( name.compare( i, std::strlen( u.m_from ), u.m_from ) == 0 )
            {
                out += u.m_to;
                i += std::strlen( u.m_from );
                done = true;
                break;
            }
        if ( done ) continue;
        const char c = name[i++];
        if ( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) ) out += c;
    }
    return out.empty() ? std::string( "Ghost" ) : out;
}

/** @return the file's name without its ending: letters, digits and '-' only, from the game's own lists */
std::string fileStem( const ShareGhostS &g )
{
    const RoundOfS    r = roundOf( g.m_run );
    const std::string who = plainName( g.m_name ) + "-";
    const int         date = g.m_run.m_date;
    const std::string day = TextFormat( "%04d-%02d-%02d", date / 10000, date / 100 % 100, date % 100 );
    if ( !r.m_length ) return who + "daily-" + day + "-" + std::to_string( g.m_run.strokes() );
    return who + course( r.m_course ).m_id + "-" + r.m_length->m_name + "-" + std::to_string( g.m_run.strokes() );
}

/** @brief Writes a file through a temporary one, read back and checked. @return written */
bool writeChecked( const fs::path &target, const std::string &bytes )
{
    std::error_code ec;
    fs::path        tmp = target;
    tmp += ".tmp";
    bool ok = false;
    {
        std::ofstream out( tmp, std::ios::binary | std::ios::trunc );
        if ( out ) out.write( bytes.data(), static_cast<std::streamsize>( bytes.size() ) );
        out.close();
        ok = !out.fail();
    }
    std::string back;
    ok = ok && readAll( tmp, back, ShareMaxBytes ) && back == bytes;
    if ( ok ) fs::rename( tmp, target, ec );
    if ( !ok || ec )
    {
        std::error_code ignore;
        fs::remove( tmp, ignore );
        return false;
    }
    return true;
}

}   // namespace

std::string shareName( const std::string &raw )
{
    std::string out;
    int         count = 0;
    for ( size_t i = 0; i < raw.size() && i < 4 * MaxName && count < NameMax; )
    {
        const unsigned char c = static_cast<unsigned char>( raw[i] );
        const int           len = c < 0x80               ? 1
                                  : ( c & 0xE0 ) == 0xC0 ? 2
                                  : ( c & 0xF0 ) == 0xE0 ? 3
                                  : ( c & 0xF8 ) == 0xF0 ? 4
                                                         : 0;
        int                 cp = len == 1 ? c : len > 1 ? c & ( 0x7F >> len ) : -1;
        bool                whole = len > 0 && i + static_cast<size_t>( len ) <= raw.size();
        for ( int k = 1; whole && k < len; ++k )
        {
            const unsigned char n = static_cast<unsigned char>( raw[i + static_cast<size_t>( k )] );
            whole = ( n & 0xC0 ) == 0x80;
            cp = ( cp << 6 ) | ( n & 0x3F );
        }
        if ( !whole )
        {
            ++i;   // a stray byte
            continue;
        }
        const bool shortest =
            len == 1 || ( len == 2 && cp >= 0x80 ) || len > 2;   // no letter in more bytes than it needs
        if ( shortest && nameLetter( cp ) && !( cp == ' ' && ( out.empty() || out.back() == ' ' ) ) )
        {
            out += raw.substr( i, static_cast<size_t>( len ) );
            ++count;
        }
        i += static_cast<size_t>( len );
    }
    while ( !out.empty() && out.back() == ' ' ) out.pop_back();
    return out.empty() ? std::string( L( "Freund", "Friend" ) ) : out;
}

std::string sharePack( const ShareGhostS &g )
{
    const std::string name = shareName( g.m_name ), ghost = ghostPack( g.m_run );
    std::string       out( Mark, sizeof( Mark ) );
    put( out, Version, 4 );
    put( out, g.m_sender, 4 );
    put( out, static_cast<std::uint32_t>( name.size() ), 2 );
    out += name;
    put( out, static_cast<std::uint32_t>( ghost.size() ), 4 );
    out += ghost;
    put( out, crc32( out.data(), out.size() ), 4 );
    return out;
}

bool shareCheckRun( GhostRunS &run )
{
    const RoundOfS r = roundOf( run );
    if ( r.m_course < 0 || run.m_difficulty < 0 || run.m_difficulty > 2 ) return false;
    if ( parseDate( std::to_string( run.m_date ) ) != run.m_date || run.m_date <= 0 ) return false;
    const CourseSpecS &c = course( r.m_course );
    const int          from = r.m_length ? r.m_length->m_from : dailyPlace( run.m_date ).m_hole,
                       count = r.m_length ? r.m_length->m_count : 1;
    if ( static_cast<int>( run.m_holes.size() ) != count ) return false;
    for ( int i = 0; i < count; ++i )
    {
        const GhostHoleS &h = run.m_holes[static_cast<size_t>( i )];
        if ( h.m_hole != from + i || h.m_hole >= static_cast<int>( c.m_holes.size() ) ) return false;
        const HoleSpecS &spec = c.m_holes[static_cast<size_t>( h.m_hole )];
        const int        shots = static_cast<int>( h.m_shots.size() );
        // A card has at least a stroke, and one for every shot (penalties and given putts come on top).
        if ( h.m_par != spec.m_par || h.m_strokes < 1 || h.m_strokes > 99 || shots > h.m_strokes ||
             !pathsFit( h, spec ) )
            return false;
    }
    // From here on the round goes by the game's own name for it.
    run.m_key = r.m_length ? ghostKey( c.m_id, r.m_length->m_name ) : "daily";
    return true;
}

ShareErrorE shareUnpack( const std::string &bytes, ShareGhostS &g )
{
    g = ShareGhostS{};
    if ( bytes.size() < sizeof( Mark ) || std::memcmp( bytes.data(), Mark, sizeof( Mark ) ) != 0 )
        return ShareErrorE::NOT_GHOST;
    if ( bytes.size() < 12 ) return ShareErrorE::DAMAGED;
    const std::uint32_t version = get( bytes, 8, 4 );
    if ( version > Version && version < 1000 )
        return ShareErrorE::NEWER;   // before everything else: a newer layout need not fit this one
    if ( version != Version || bytes.size() > ShareMaxBytes || bytes.size() < HeadSize + 4 + 4 )
        return ShareErrorE::DAMAGED;
    const size_t end = bytes.size() - 4;
    if ( get( bytes, end, 4 ) != crc32( bytes.data(), end ) ) return ShareErrorE::DAMAGED;
    const size_t nameLen = get( bytes, 16, 2 );
    if ( nameLen > MaxName || HeadSize + nameLen + 4 > end ) return ShareErrorE::DAMAGED;
    const size_t ghostLen = get( bytes, HeadSize + nameLen, 4 ), at = HeadSize + nameLen + 4;
    if ( ghostLen > GhostMaxBytes || ghostLen != end - at ) return ShareErrorE::DAMAGED;
    ShareGhostS r;
    r.m_sender = get( bytes, 12, 4 );
    r.m_name = shareName( bytes.substr( HeadSize, nameLen ) );
    if ( !ghostUnpack( bytes.substr( at, ghostLen ), r.m_run ) ) return ShareErrorE::DAMAGED;
    if ( !shareCheckRun( r.m_run ) ) return ShareErrorE::FOREIGN;
    g = std::move( r );
    return ShareErrorE::NONE;
}

ShareErrorE shareRead( const fs::path &file, ShareGhostS &g )
{
    g = ShareGhostS{};
    std::string bytes;
    if ( !readAll( file, bytes, ShareMaxBytes ) ) return ShareErrorE::UNREADABLE;
    return shareUnpack( bytes, g );
}

void shareTestRun()
{
    g_test = true;
}

bool shareTesting()
{
    return g_test;
}

std::vector<fs::path> shareFolders()
{
    if ( settingsDirOverridden() ) return { fromUtf8( dataDir() ) / "Geister" };
    if ( g_test )
    {
        std::error_code ec;
        return { fs::temp_directory_path( ec ) / "evergreen-test" / "Geister" };
    }
    std::vector<fs::path> out;
    if ( onAndroid() )
    {
        const std::string ext = androidExternalDir();
        if ( !ext.empty() ) out.push_back( fromUtf8( ext ) / "Geister" );
    }
    if ( const fs::path docs = documentsFolder(); !docs.empty() ) out.push_back( docs / "EvergreenOpen" / "Geister" );
    if ( out.empty() ) out.push_back( fromUtf8( dataDir() ) / "Geister" );
    return out;
}

std::vector<ShareFileS> shareList( std::uint32_t sender )
{
    struct FoundS
    {
        fs::path           m_path;
        fs::file_time_type m_time;
    };
    std::vector<FoundS> found;
    for ( const fs::path &folder : shareFolders() )
    {
        std::error_code ec;
        fs::create_directories( folder, ec );
        ec.clear();
        int seen = 0;
        for ( fs::directory_iterator it( folder, ec ), end; !ec && it != end && seen < 5000;
              it.increment( ec ), ++seen )
        {
            std::error_code e2;
            std::string     ext = it->path().extension().string();
            for ( char &c : ext ) c = c >= 'A' && c <= 'Z' ? static_cast<char>( c + 32 ) : c;
            if ( ext != ".evghost" || it->is_symlink( e2 ) || !it->is_regular_file( e2 ) ) continue;
            found.push_back( { it->path(), it->last_write_time( e2 ) } );
        }
    }
    std::stable_sort( found.begin(), found.end(),
                      []( const FoundS &a, const FoundS &b ) { return a.m_time > b.m_time; } );
    if ( found.size() > static_cast<size_t>( ShareMaxFiles ) ) found.resize( static_cast<size_t>( ShareMaxFiles ) );
    std::vector<ShareFileS>  out;
    std::vector<std::string> had;   // Android's two folders: the same file once
    for ( const FoundS &f : found )
    {
        ShareFileS s;
        s.m_path = f.m_path;
        s.m_error = shareRead( f.m_path, s.m_ghost );
        if ( s.m_error == ShareErrorE::NONE )
        {
            const std::string bytes = sharePack( s.m_ghost );
            if ( std::find( had.begin(), had.end(), bytes ) != had.end() ) continue;
            had.push_back( bytes );
            s.m_own = sender != 0 && s.m_ghost.m_sender == sender;
        }
        out.push_back( std::move( s ) );
    }
    auto rank = []( const ShareFileS &s ) { return s.m_error != ShareErrorE::NONE ? 2 : s.m_own ? 1 : 0; };
    std::stable_sort( out.begin(), out.end(),
                      [&]( const ShareFileS &a, const ShareFileS &b ) { return rank( a ) < rank( b ); } );
    return out;
}

std::vector<GhostRunS> shareOwn()
{
    std::vector<GhostRunS> out;
    GhostRunS              run;
    for ( const char *key : { "daily", "late" } )
        if ( ghostLoad( key, run ) && shareCheckRun( run ) ) out.push_back( run );
    for ( int c = 0; c < courseCount(); ++c )
        for ( const LengthS &l : Lengths )
            if ( ghostLoad( ghostKey( course( c ).m_id, l.m_name ), run ) && shareCheckRun( run ) )
                out.push_back( run );
    return out;
}

ShareErrorE shareExport( const ShareGhostS &g, const std::vector<fs::path> &folders, fs::path &written )
{
    written.clear();
    GhostRunS run = g.m_run;
    if ( !shareCheckRun( run ) ) return ShareErrorE::FOREIGN;
    ShareGhostS send = g;
    send.m_run = run;
    const std::string bytes = sharePack( send ), stem = fileStem( send );
    if ( bytes.size() > ShareMaxBytes ) return ShareErrorE::WRITE;
    for ( const fs::path &folder : folders )
    {
        std::error_code ec;
        fs::create_directories( folder, ec );
        fs::path target;
        bool     there = false;
        for ( int n = 1; n < 1000 && target.empty(); ++n )
        {
            const fs::path p = folder / ( stem + ( n > 1 ? "-" + std::to_string( n ) : "" ) + ".evghost" );
            std::string    has;
            if ( !fs::exists( p, ec ) )
                target = p;
            else if ( readAll( p, has, ShareMaxBytes ) && has == bytes )
                target = p, there = true;   // sent before
        }
        if ( target.empty() || ( !there && !writeChecked( target, bytes ) ) ) continue;
        if ( written.empty() ) written = target;
        if ( !onAndroid() ) break;
    }
    return written.empty() ? ShareErrorE::WRITE : ShareErrorE::NONE;
}

int shareCourse( const GhostRunS &run )
{
    return std::max( 0, roundOf( run ).m_course );
}

std::string shareRoundText( const GhostRunS &run )
{
    const RoundOfS r = roundOf( run );
    if ( r.m_course < 0 ) return "";
    if ( !r.m_length )
    {
        static const char *en[12] = {
            "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
        };
        const int m = std::clamp( run.m_date / 100 % 100, 1, 12 ), d = run.m_date % 100;
        return language() == LangE::DE ? TextFormat( "Tagesrunde %d.%d.", d, m )
                                       : TextFormat( "Daily round %d %s", d, en[m - 1] );
    }
    const std::string l = r.m_length->m_name;
    const char       *len = l == "3"    ? L( "3 Loch", "3 holes" )
                            : l == "9"  ? L( "Vordere 9", "Front 9" )
                            : l == "9b" ? L( "Hintere 9", "Back 9" )
                                        : L( "18 Loch", "18 holes" );
    return std::string( courseName( course( r.m_course ) ) ) + ", " + len;
}

std::string shareScoreText( const GhostRunS &run )
{
    int par = 0;
    for ( const GhostHoleS &h : run.m_holes ) par += h.m_par;
    const int n = run.strokes(), d = n - par;
    return d == 0 ? TextFormat( "%d (E)", n ) : TextFormat( "%d (%+d)", n, d );
}

const char *shareErrorText( ShareErrorE e )
{
    switch ( e )
    {
    case ShareErrorE::UNREADABLE: return L( "Die Datei lässt sich nicht lesen.", "The file cannot be read." );
    case ShareErrorE::NOT_GHOST: return L( "Das ist keine Geist-Datei.", "This is not a ghost file." );
    case ShareErrorE::NEWER:
        return L( "Die Datei stammt aus einer neueren Version des Spiels.",
                  "The file comes from a newer version of the game." );
    case ShareErrorE::DAMAGED:
        return L( "Die Datei ist beschädigt – lass sie dir noch einmal schicken.",
                  "The file is damaged – ask for it once more." );
    case ShareErrorE::FOREIGN:
        return L( "Diese Runde passt zu keinem Platz in deiner Version.",
                  "This round fits no course in your version." );
    case ShareErrorE::WRITE: return L( "Die Datei konnte nicht geschrieben werden.", "The file could not be written." );
    default: return "";
    }
}

std::string shareOwnName( const SettingsS &s )
{
    if ( !s.m_shareName.empty() ) return shareName( s.m_shareName );
    return characterCount() > 0
               ? shareName( character( std::clamp( s.m_playerChar[0], 0, characterCount() - 1 ) ).m_name )
               : shareName( "" );
}

std::uint32_t shareOwnId( SettingsS &s )
{
    if ( s.m_shareId == 0 )
        s.m_shareId = static_cast<int>( std::random_device{}() & 0xFFFFFFu ) |
                      1;   // 24 bits: the settings read numbers as floats
    return static_cast<std::uint32_t>( s.m_shareId );
}

}   // namespace evergreen
