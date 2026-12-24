/**
 * @file SaveBackup.cpp
 * @brief The save backup's file, its folders, export and restore.
 * @author Rene Weller
 */
#include "SaveBackup.h"

#include "GhostShare.h"
#include "Lang.h"
#include "Platform.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <map>
#include <sstream>

namespace evergreen
{

namespace fs = std::filesystem;

const std::vector<SaveRuleS> &saveRules()
{
    // Add the game's new files and folders here (statistics, ghosts, ...); only what is named is backed up and restored.
    static const std::vector<SaveRuleS> rules = {
        { "settings.ini", "" },   // the settings, progress, albums, stickers, records, statistics, medals, daily rounds
        { "ghosts/", "" },        // the ghosts (Ghost.h: <course>_<length>.ghost, daily.ghost, late.ghost)
        { "Geister/", ".evghost" },   // the friends' ghosts and one's own to send (GhostShare.h; see placeOf())
        { "photos/", ".png" },    // the photo mode's pictures (the clubhouse's polaroids)
    };
    return rules;
}

namespace
{

constexpr char          Mark[8] = { 'E', 'V', 'S', 'A', 'V', 'E', '\x1a', '\n' };
constexpr std::uint32_t Version = 1;                        ///< the newest layout this build reads and the one it writes
constexpr size_t        HeaderSize = 8 + 4 + 4 + 8 + 4 + 8;
constexpr size_t        MaxFile = 32u << 20;                ///< one file in a backup
constexpr size_t        MaxTotal = 384u << 20;              ///< the whole backup
constexpr int           BeforeKept = 5;                     ///< how many "before restoring" copies are kept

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

void put( std::string &out, std::uint64_t v, int bytes )
{
    for ( int i = 0; i < bytes; ++i ) out += static_cast<char>( ( v >> ( 8 * i ) ) & 255u );
}

std::uint64_t get( const std::string &in, size_t at, int bytes )
{
    std::uint64_t v = 0;
    for ( int i = 0; i < bytes; ++i ) v |= static_cast<std::uint64_t>( static_cast<unsigned char>( in[at + i] ) ) << ( 8 * i );
    return v;
}

std::string utf8( const fs::path &p )
{
    const std::u8string u = p.generic_u8string();
    return std::string( u.begin(), u.end() );
}

fs::path fromUtf8( const std::string &s )
{
    return fs::path( std::u8string( s.begin(), s.end() ) );
}

bool readAll( const fs::path &file, std::string &out, size_t limit )
{
    std::error_code ec;
    if ( !fs::is_regular_file( file, ec ) ) return false;
    const std::uintmax_t size = fs::file_size( file, ec );
    if ( ec || size > limit ) return false;
    std::ifstream in( file, std::ios::binary );
    if ( !in ) return false;
    out.resize( static_cast<size_t>( size ) );
    if ( size > 0 ) in.read( out.data(), static_cast<std::streamsize>( size ) );
    return static_cast<bool>( in );
}

bool writeAll( const fs::path &file, const std::string &data )
{
    std::ofstream out( file, std::ios::binary | std::ios::trunc );
    if ( !out ) return false;
    out.write( data.data(), static_cast<std::streamsize>( data.size() ) );
    out.close();
    return !out.fail();
}

/**
 * @return where a name from a backup lives. All in the settings folder, except the friends' ghosts: they are among the
 *         player's documents (shareFolders()), unless the folder is a test's own
 */
fs::path placeOf( const fs::path &folder, const std::string &name )
{
    static const std::string friends = "Geister/";
    if ( name.compare( 0, friends.size(), friends ) == 0 && !settingsDirOverridden() && folder == fromUtf8( dataDir() ) )
        return shareFolders().front() / fromUtf8( name.substr( friends.size() ) );
    return folder / fromUtf8( name );
}

/** @return the table knows the (safe) name */
bool known( const std::string &name )
{
    for ( const SaveRuleS &r : saveRules() )
    {
        const std::string rule = r.m_name;
        if ( rule.back() != '/' )
        {
            if ( name == rule ) return true;
            continue;
        }
        if ( name.size() <= rule.size() || name.compare( 0, rule.size(), rule ) != 0 ) continue;
        const std::string ext = r.m_extension;
        if ( ext.empty() || ( name.size() > ext.size() && name.compare( name.size() - ext.size(), ext.size(), ext ) == 0 ) ) return true;
    }
    return false;
}

/** @return the settings' lines without (or only with) this device's keys */
std::string settingsLines( const std::string &text, bool device )
{
    std::istringstream in( text );
    std::string        line, out;
    while ( std::getline( in, line ) )
    {
        if ( !line.empty() && line.back() == '\r' ) line.pop_back();
        const size_t eq = line.find( '=' );
        if ( eq != std::string::npos && saveDeviceKey( line.substr( 0, eq ) ) == device ) out += line + "\n";
    }
    return out;
}

std::string settingsText( const SettingsS &s )
{
    std::ostringstream o;
    writeSettings( o, s );
    return o.str();
}

/** @return evergreen-save-2026-12-23.evsave, then -2, -3 ...: nothing is ever overwritten */
fs::path freeName( const fs::path &folder, const std::string &stem, const std::string &ext )
{
    std::error_code ec;
    fs::path        p = folder / ( stem + ext );
    for ( int n = 2; fs::exists( p, ec ) && n < 1000; ++n ) p = folder / ( stem + "-" + std::to_string( n ) + ext );
    return p;
}

std::tm localTime( std::int64_t when )
{
    const std::time_t t = static_cast<std::time_t>( when );
    std::tm           tmv{};
#ifdef _WIN32
    localtime_s( &tmv, &t );
#else
    localtime_r( &t, &tmv );
#endif
    return tmv;
}

/** @brief Writes bytes through a temporary file, reads them back and checks them, then renames. */
bool writeChecked( const fs::path &target, const std::string &bytes )
{
    std::error_code ec;
    fs::path        tmp = target;
    tmp += ".tmp";
    std::string  back;
    SaveArchiveS dummy;
    const bool   ok = writeAll( tmp, bytes ) && readAll( tmp, back, MaxTotal + ( 1u << 20 ) ) && back == bytes && saveUnpack( back, dummy ) == SaveErrorE::NONE;
    if ( ok ) fs::rename( tmp, target, ec );
    if ( !ok || ec )
    {
        fs::remove( tmp, ec );
        return false;
    }
    return true;
}

}   // namespace

bool saveDeviceKey( const std::string &key )
{
    for ( const char *k : { "graphics", "graphics_auto", "fullscreen", "window_width", "window_height", "show_fps", "fps_cap", "vibration", "text_size", "hud_style", "touch_mirror", "swing_mode" } )
        if ( key == k ) return true;
    return key.compare( 0, 4, "key_" ) == 0 || key.compare( 0, 4, "pad_" ) == 0;
}

bool saveSafeName( const std::string &name )
{
    if ( name.empty() || name.size() > 200 || name.front() == '/' || name.back() == '/' ) return false;
    std::istringstream in( name );
    std::string        part;
    int                parts = 0;
    size_t             seen = 0;
    while ( std::getline( in, part, '/' ) )
    {
        seen += part.size() + 1;
        if ( ++parts > 4 || part.empty() || part.size() > 100 || part.front() == '.' || part.back() == '.' || part.back() == ' ' ) return false;
        for ( char c : part )
            if ( !( std::isalnum( static_cast<unsigned char>( c ) ) && static_cast<unsigned char>( c ) < 128 ) && !std::strchr( "._- ()+,=@", c ) ) return false;
        if ( std::strlen( part.c_str() ) != part.size() ) return false;   // a zero byte
        // Windows' device names, with or without an extension.
        std::string base = part.substr( 0, part.find( '.' ) );
        for ( char &c : base ) c = static_cast<char>( std::toupper( static_cast<unsigned char>( c ) ) );
        if ( base == "CON" || base == "PRN" || base == "AUX" || base == "NUL" ||
             ( base.size() == 4 && ( base.compare( 0, 3, "COM" ) == 0 || base.compare( 0, 3, "LPT" ) == 0 ) && std::isdigit( static_cast<unsigned char>( base[3] ) ) ) )
            return false;
    }
    return seen == name.size() + 1;
}

std::string savePack( const SettingsS &s, const fs::path &folder, std::int64_t written )
{
    std::vector<SaveEntryS> entries;
    entries.push_back( { "settings.ini", settingsLines( settingsText( s ), false ) } );
    size_t total = entries[0].m_data.size();
    for ( const SaveRuleS &r : saveRules() )
    {
        const std::string rule = r.m_name;
        std::error_code   ec;
        std::vector<std::string> names;
        if ( rule.back() != '/' )
        {
            if ( rule != "settings.ini" && fs::is_regular_file( folder / rule, ec ) ) names.push_back( rule );
        }
        else
        {
            const fs::path dir = placeOf( folder, rule + "x" ).parent_path();
            for ( fs::recursive_directory_iterator it( dir, ec ), end; !ec && it != end; it.increment( ec ) )
            {
                std::error_code e2;
                if ( it->is_symlink( e2 ) || !it->is_regular_file( e2 ) ) continue;
                const std::string name = rule + utf8( it->path().lexically_relative( dir ) );
                if ( saveSafeName( name ) && known( name ) && it->path().extension() != ".tmp" ) names.push_back( name );
            }
        }
        // The newest first (the names carry the dates), should the whole thing grow too large.
        std::sort( names.rbegin(), names.rend() );
        for ( const std::string &name : names )
        {
            SaveEntryS e{ name, "" };
            if ( !readAll( placeOf( folder, name ), e.m_data, MaxFile ) || total + e.m_data.size() > MaxTotal ) continue;
            total += e.m_data.size();
            entries.push_back( std::move( e ) );
        }
    }
    std::string body;
    for ( const SaveEntryS &e : entries )
    {
        put( body, e.m_name.size(), 2 );
        body += e.m_name;
        put( body, e.m_data.size(), 4 );
        body += e.m_data;
    }
    std::string out( Mark, sizeof( Mark ) );
    put( out, Version, 4 );
    put( out, 0, 4 );
    put( out, static_cast<std::uint64_t>( written ), 8 );
    put( out, entries.size(), 4 );
    put( out, body.size(), 8 );
    out += body;
    put( out, crc32( out.data(), out.size() ), 4 );
    return out;
}

SaveErrorE saveUnpack( const std::string &bytes, SaveArchiveS &out )
{
    if ( bytes.size() < sizeof( Mark ) || std::memcmp( bytes.data(), Mark, sizeof( Mark ) ) != 0 ) return SaveErrorE::NOT_SAVE;
    if ( bytes.size() < 12 ) return SaveErrorE::DAMAGED;
    const std::uint64_t version = get( bytes, 8, 4 );
    if ( version > Version ) return SaveErrorE::NEWER;   // before everything else: a newer layout need not fit this one
    if ( version < 1 || bytes.size() < HeaderSize + 4 ) return SaveErrorE::DAMAGED;
    const std::int64_t  written = static_cast<std::int64_t>( get( bytes, 16, 8 ) );
    const std::uint64_t count = get( bytes, 24, 4 ), length = get( bytes, 28, 8 );
    if ( length != bytes.size() - HeaderSize - 4 ) return SaveErrorE::DAMAGED;
    if ( get( bytes, bytes.size() - 4, 4 ) != crc32( bytes.data(), bytes.size() - 4 ) ) return SaveErrorE::DAMAGED;
    SaveArchiveS a;
    a.m_written = written;
    size_t       at = HeaderSize;
    const size_t end = bytes.size() - 4;
    bool         settings = false;
    for ( std::uint64_t i = 0; i < count; ++i )
    {
        if ( end - at < 2 ) return SaveErrorE::DAMAGED;
        const size_t nameLen = static_cast<size_t>( get( bytes, at, 2 ) );
        at += 2;
        if ( end - at < nameLen + 4 ) return SaveErrorE::DAMAGED;
        SaveEntryS e;
        e.m_name = bytes.substr( at, nameLen );
        at += nameLen;
        const size_t dataLen = static_cast<size_t>( get( bytes, at, 4 ) );
        at += 4;
        if ( end - at < dataLen || dataLen > MaxFile ) return SaveErrorE::DAMAGED;
        if ( !saveSafeName( e.m_name ) ) return SaveErrorE::BAD_PATH;
        if ( known( e.m_name ) )
        {
            for ( const SaveEntryS &o : a.m_entries )
                if ( o.m_name == e.m_name ) return SaveErrorE::DAMAGED;
            e.m_data = bytes.substr( at, dataLen );
            settings = settings || e.m_name == "settings.ini";
            a.m_entries.push_back( std::move( e ) );
        }
        else
            ++a.m_skipped;
        at += dataLen;
    }
    if ( at != end || !settings ) return SaveErrorE::DAMAGED;
    out = std::move( a );
    return SaveErrorE::NONE;
}

SaveErrorE saveRead( const fs::path &file, SaveArchiveS &out )
{
    std::string bytes;
    if ( !readAll( file, bytes, MaxTotal + ( 1u << 20 ) ) ) return SaveErrorE::NOT_FOUND;
    return saveUnpack( bytes, out );
}

std::vector<fs::path> saveFolders()
{
    const fs::path own = fromUtf8( dataDir() ) / "saves";
    if ( settingsDirOverridden() ) return { own };
    std::vector<fs::path> out;
    const fs::path        docs = documentsFolder();
    if ( onAndroid() )
    {
        const std::string ext = androidExternalDir();
        if ( !ext.empty() ) out.push_back( fromUtf8( ext ) / "saves" );
    }
    if ( !docs.empty() ) out.push_back( docs / "EvergreenOpen" );
    out.push_back( own );
    return out;
}

std::vector<SaveListS> saveList()
{
    std::vector<SaveListS> out;
    for ( const fs::path &folder : saveFolders() )
    {
        std::error_code ec;
        for ( fs::directory_iterator it( folder, ec ), end; !ec && it != end; it.increment( ec ) )
        {
            std::error_code e2;
            if ( !it->is_regular_file( e2 ) || it->path().extension() != ".evsave" ) continue;
            std::ifstream in( it->path(), std::ios::binary );
            std::string   head( HeaderSize, '\0' );
            SaveListS     l{ it->path(), 0 };
            if ( in.read( head.data(), static_cast<std::streamsize>( head.size() ) ) && std::memcmp( head.data(), Mark, sizeof( Mark ) ) == 0 )
                l.m_written = static_cast<std::int64_t>( get( head, 16, 8 ) );
            out.push_back( l );
        }
    }
    std::stable_sort( out.begin(), out.end(), []( const SaveListS &a, const SaveListS &b ) { return a.m_written > b.m_written; } );
    return out;
}

SaveErrorE saveExport( const SettingsS &s, const std::vector<fs::path> &folders, fs::path &written )
{
    const std::int64_t now = static_cast<std::int64_t>( std::time( nullptr ) );
    const std::string  bytes = savePack( s, fromUtf8( dataDir() ), now );
    const std::tm      t = localTime( now );
    char               stem[48];
    std::snprintf( stem, sizeof( stem ), "evergreen-save-%04d-%02d-%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday );
    bool done = false;
    for ( const fs::path &folder : folders )
    {
        std::error_code ec;
        fs::create_directories( folder, ec );
        const fs::path target = freeName( folder, stem, ".evsave" );
        if ( fs::exists( target, ec ) || !writeChecked( target, bytes ) ) continue;
        if ( !done ) written = target;
        done = true;
        // Android: a second copy in Documents, if it may (it survives uninstalling the app). Elsewhere one is enough.
        if ( !onAndroid() || folder.filename() == "EvergreenOpen" ) break;
    }
    return done ? SaveErrorE::NONE : SaveErrorE::WRITE;
}

SaveErrorE saveRestore( const fs::path &file, SettingsS &s, const fs::path &folder, fs::path &before )
{
    // 1. The whole file, checked, before anything is touched.
    SaveArchiveS a;
    if ( const SaveErrorE e = saveRead( file, a ); e != SaveErrorE::NONE ) return e;

    // 2. What is there now, saved away.
    std::error_code    ec;
    const std::int64_t now = static_cast<std::int64_t>( std::time( nullptr ) );
    const fs::path     keep = folder / "backup";
    fs::create_directories( keep, ec );
    const std::tm t = localTime( now );
    char          stem[64];
    std::snprintf( stem, sizeof( stem ), "before-restore-%04d%02d%02d-%02d%02d%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec );
    before = freeName( keep, stem, ".evsave.bak" );
    if ( !writeChecked( before, savePack( s, folder, now ) ) ) return SaveErrorE::WRITE;

    // 3. The restored settings: the backup's lines, this device's own kept.
    std::string merged;
    for ( const SaveEntryS &e : a.m_entries )
        if ( e.m_name == "settings.ini" ) merged = settingsLines( e.m_data, false );
    merged += settingsLines( settingsText( s ), true );

    // 4. Every file written beside its target first; only then are they renamed over, the settings last. A failure puts
    //    the old ones back.
    struct StepS
    {
        fs::path m_target, m_new, m_old;
        bool     m_had = false, m_done = false;
    };
    std::vector<StepS> steps;
    std::stable_partition( a.m_entries.begin(), a.m_entries.end(), []( const SaveEntryS &e ) { return e.m_name != "settings.ini"; } );
    bool ok = true;
    for ( const SaveEntryS &e : a.m_entries )
    {
        StepS st;
        st.m_target = placeOf( folder, e.m_name );
        st.m_new = st.m_target;
        st.m_new += ".restore-new";
        st.m_old = st.m_target;
        st.m_old += ".restore-old";
        fs::create_directories( st.m_target.parent_path(), ec );
        steps.push_back( st );
        ok = !fs::is_directory( st.m_target, ec ) && writeAll( st.m_new, e.m_name == "settings.ini" ? merged : e.m_data );
        if ( !ok && st.m_target.parent_path() != ( folder / fromUtf8( e.m_name ) ).parent_path() )
        {
            // The documents cannot be written: the friends' ghosts stay away, everything else comes back.
            fs::remove( st.m_new, ec );
            steps.pop_back();
            ok = true;
        }
        if ( !ok ) break;
    }
    for ( StepS &st : steps )
    {
        if ( !ok ) break;
        st.m_had = fs::exists( st.m_target, ec );
        if ( st.m_had )
        {
            fs::remove( st.m_old, ec );
            fs::rename( st.m_target, st.m_old, ec );
            ok = !ec;
            if ( !ok ) break;
        }
        fs::rename( st.m_new, st.m_target, ec );
        ok = !ec;
        st.m_done = ok;
        if ( !ok && st.m_had ) fs::rename( st.m_old, st.m_target, ec );
    }
    for ( StepS &st : steps )
    {
        if ( !ok && st.m_done )
        {
            if ( st.m_had ) fs::rename( st.m_old, st.m_target, ec );
            else fs::remove( st.m_target, ec );
        }
        fs::remove( st.m_new, ec );
        if ( ok ) fs::remove( st.m_old, ec );
    }
    // Only the newest few "before restoring" copies are kept.
    std::vector<fs::path> old;
    for ( fs::directory_iterator it( keep, ec ), end; !ec && it != end; it.increment( ec ) )
        if ( utf8( it->path().filename() ).rfind( "before-restore-", 0 ) == 0 && it->path().extension() == ".bak" ) old.push_back( it->path() );
    std::sort( old.begin(), old.end() );
    for ( size_t i = 0; i + BeforeKept < old.size(); ++i ) fs::remove( old[i], ec );
    if ( !ok ) return SaveErrorE::WRITE;

    SettingsS           fresh;
    std::istringstream  in( merged );
    readSettings( in, fresh );
    s = std::move( fresh );
    return SaveErrorE::NONE;
}

const char *saveErrorText( SaveErrorE e )
{
    switch ( e )
    {
    case SaveErrorE::NONE: return L( "In Ordnung.", "All well." );
    case SaveErrorE::NOT_FOUND: return L( "Die Datei lässt sich nicht lesen.", "The file cannot be read." );
    case SaveErrorE::NOT_SAVE: return L( "Das ist keine Sicherungsdatei.", "That is not a save file." );
    case SaveErrorE::NEWER: return L( "Die Datei stammt aus einer neueren Version des Spiels.", "The file comes from a newer version of the game." );
    case SaveErrorE::DAMAGED: return L( "Die Datei ist beschädigt. Nichts wurde geändert.", "The file is damaged. Nothing was changed." );
    case SaveErrorE::BAD_PATH: return L( "Die Datei enthält unerlaubte Pfade. Nichts wurde geändert.", "The file holds paths it must not. Nothing was changed." );
    case SaveErrorE::WRITE: return L( "Schreiben nicht möglich. Nichts wurde geändert.", "Could not write. Nothing was changed." );
    }
    return "";
}

std::string saveDateText( std::int64_t written )
{
    if ( written <= 0 ) return L( "unbekanntes Datum", "unknown date" );
    const std::tm t = localTime( written );
    char          b[32];
    if ( language() == LangE::DE ) std::snprintf( b, sizeof( b ), "%02d.%02d.%04d, %02d:%02d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900, t.tm_hour, t.tm_min );
    else std::snprintf( b, sizeof( b ), "%04d-%02d-%02d %02d:%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min );
    return b;
}

}   // namespace evergreen
