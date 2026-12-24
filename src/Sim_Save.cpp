/**
 * @file Sim_Save.cpp
 * @brief The save suite: the backup's round trip, damaged, newer and malicious files, and that a restore that fails
 *        leaves what was there; the accessibility settings and the colour-blind palette.
 *
 * Everything happens in `savetest/` inside the test run's settings folder; the player's own files are never touched.
 *
 * @author Rene Weller
 */
#include "Config.h"
#include "Course.h"
#include "Daily.h"
#include "Ghost.h"
#include "Palette.h"
#include "SaveBackup.h"
#include "Sim.h"
#include "Stats.h"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <sstream>

namespace evergreen
{

namespace
{

namespace fs = std::filesystem;

void put( const fs::path &p, const std::string &data )
{
    std::error_code ec;
    fs::create_directories( p.parent_path(), ec );
    std::ofstream( p, std::ios::binary | std::ios::trunc ) << data;
}

std::string get( const fs::path &p )
{
    std::ifstream      in( p, std::ios::binary );
    std::ostringstream o;
    if ( in ) o << in.rdbuf();
    return o.str();
}

std::uint32_t crc32( const std::string &d )
{
    std::uint32_t c = 0xFFFFFFFFu;
    for ( unsigned char b : d )
    {
        c ^= b;
        for ( int k = 0; k < 8; ++k ) c = c & 1 ? 0xEDB88320u ^ ( c >> 1 ) : c >> 1;
    }
    return c ^ 0xFFFFFFFFu;
}

void num( std::string &o, std::uint64_t v, int bytes )
{
    for ( int i = 0; i < bytes; ++i ) o += static_cast<char>( ( v >> ( 8 * i ) ) & 255u );
}

/** @brief A backup put together by hand, with a right checksum: for names and versions the game never writes. */
std::string craft( const std::vector<SaveEntryS> &entries, std::uint32_t version = 1 )
{
    std::string body;
    for ( const SaveEntryS &e : entries )
    {
        num( body, e.m_name.size(), 2 );
        body += e.m_name;
        num( body, e.m_data.size(), 4 );
        body += e.m_data;
    }
    std::string out( "EVSAVE\x1a\n", 8 );
    num( out, version, 4 );
    num( out, 0, 4 );
    num( out, 1700000000, 8 );
    num( out, entries.size(), 4 );
    num( out, body.size(), 8 );
    out += body;
    num( out, crc32( out ), 4 );
    return out;
}

/** @return a colour as the eye with the missing cone sees it (Machado, Oliveira, Fernandes 2009, severity 1) */
Vector3 seen( Color c, VisionE v )
{
    auto        lin = []( int x ) { return std::pow( x / 255.0f, 2.2f ); };
    const float r = lin( c.r ), g = lin( c.g ), b = lin( c.b );
    if ( v == VisionE::RED_GREEN )   // deuteranopia
        return { 0.367f * r + 0.861f * g - 0.228f * b, 0.280f * r + 0.673f * g + 0.047f * b, -0.012f * r + 0.043f * g + 0.969f * b };
    return { 1.256f * r - 0.077f * g - 0.179f * b, -0.078f * r + 0.931f * g + 0.148f * b, 0.005f * r + 0.691f * g + 0.304f * b };
}

float apart( PaletteE a, PaletteE b, VisionE v )
{
    const Vector3 x = seen( paletteColor( a, v ), v ), y = seen( paletteColor( b, v ), v );
    auto          enc = []( float f ) { return std::pow( std::clamp( f, 0.0f, 1.0f ), 1.0f / 2.2f ) * 255.0f; };
    return std::hypot( enc( x.x ) - enc( y.x ), enc( x.y ) - enc( y.y ), enc( x.z ) - enc( y.z ) );
}

/** @return a short ghost of one hole */
GhostRunS smallGhost( const std::string &key, int strokes )
{
    GhostRecorder rec;
    rec.start( key, 20261223, 1 );
    rec.holeStart( 4, 3 );
    for ( int k = 0; k < strokes; ++k )
    {
        rec.strike( { 0.0f, 0.0f, 40.0f * k } );
        for ( int i = 1; i <= 20; ++i ) rec.step( 0.1f, { 0.1f * i, 1.0f, 40.0f * k + 2.0f * i } );
        rec.shotEnd( { 0.0f, 0.0f, 40.0f * ( k + 1 ) }, k + 1 == strokes, false );
    }
    rec.holeDone( strokes );
    return rec.run();
}

/** @return a course's index by its id, or 0 */
int indexOf( const char *id )
{
    for ( int c = 0; c < courseCount(); ++c )
        if ( course( c ).m_id == id ) return c;
    return 0;
}

/** @brief The statistics, the medals, the daily streak and the ghosts go into a backup and come back. */
void playerData( SimLog &log, const fs::path &game )
{
    std::error_code ec;
    SettingsS       s;
    for ( const auto &[key, value] : { std::pair{ "holes", 36.0f }, { "strokes", 160.0f }, { "putts", 66.0f }, { "birdies", 5.0f } } )
        s.m_stats[std::string( "cs:lindenhain:" ) + key] = value;
    s.m_best["medal:lindenhain"] = static_cast<int>( MedalE::SILVER );
    s.m_ghost = false;
    dailyRecord( s, 20261221, 4 );
    dailyRecord( s, 20261222, 5 );
    const CourseStatsS want = courseStats( s, indexOf( "lindenhain" ) );
    log.check( want.m_holes == 36 && want.m_birdies == 5, "the statistics are read from the keys the test sets" );

    std::vector<std::string> keys = { "daily" };
    for ( int c = 0; c < courseCount(); ++c )
        for ( const char *length : { "3", "9", "9b", "18" } ) keys.push_back( ghostKey( course( c ).m_id, length ) );
    bool safe = true;
    for ( const std::string &k : keys )
    {
        safe = safe && !k.empty() && saveSafeName( "ghosts/" + k + ".ghost" );
        put( game / "ghosts" / ( k + ".ghost" ), ghostPack( smallGhost( k, 3 ) ) );
    }
    log.check( safe, "every ghost's file name (%d) may go into a backup", static_cast<int>( keys.size() ) );
    const fs::path file = game / "player.evsave";
    put( file, savePack( s, game, 1700000000 ) );

    // Another state: other numbers, a worse ghost, one gone.
    SettingsS now;
    now.m_stats["cs:lindenhain:holes"] = 1.0f;
    dailyRecord( now, 20261222, 9 );
    put( game / "ghosts" / "daily.ghost", ghostPack( smallGhost( "daily", 6 ) ) );
    fs::remove( game / "ghosts" / ( keys[1] + ".ghost" ), ec );
    fs::path before;
    log.check( saveRestore( file, now, game, before ) == SaveErrorE::NONE, "a backup with statistics and ghosts is restored" );
    const CourseStatsS got = courseStats( now, indexOf( "lindenhain" ) );
    log.check( got.m_holes == want.m_holes && got.m_strokes == want.m_strokes && got.m_putts == want.m_putts && got.m_birdies == want.m_birdies &&
                   medalOf( now, indexOf( "lindenhain" ) ) == MedalE::SILVER && !now.m_ghost,
               "the statistics, the medal and the ghost's option come back" );
    log.check( dailyBest( now, 20261221 ) == 4 && dailyBest( now, 20261222 ) == 5 && dailyStreak( now, 20261222 ).m_current == 2, "the daily rounds and their streak come back" );
    bool ghosts = true;
    for ( const std::string &k : keys )
    {
        GhostRunS run;
        ghosts = ghosts && ghostUnpack( get( game / "ghosts" / ( k + ".ghost" ) ), run ) && run.m_key == k && run.strokes() == 3;
    }
    log.check( ghosts, "every ghost comes back whole" );
}

/** @brief Everything 0.7 added to the save goes into a backup and comes back the same, the friends' ghosts too. */
void newData( SimLog &log, const fs::path &game )
{
    std::error_code ec;
    SettingsS       s;
    s.m_teamMode = 2, s.m_teamSplit = !s.m_teamSplit, s.m_teamPartner = 3;
    s.m_feastAuto = 1 - s.m_feastAuto, s.m_feastPick = 2, s.m_birthDay = 24, s.m_birthMonth = 12;
    s.m_shareName = "J\xc3\xbcrgen", s.m_shareId = 0xABCDE, s.m_bestShots = !s.m_bestShots;
    s.m_playerChar[0] = 5, s.m_playerChar[1] = 2;
    s.m_companions["fox"] = 2, s.m_outfits["fox"] = 1;
    s.m_best["cup_late:20261220"] = 4, s.m_best["cup_par:20261220"] = 4;
    for ( const char *k : { "friend:start", "friend:2", "petted:2", "feast:newyear", "feast:lantern", "feast:eggs", "xmas:gift", "terrace_all", "terrace_own:gnome", "terrace_on:gnome", "fish_casts", "fish_n_pike" } )
        s.m_stats[k] = 7.0f;
    s.m_stats["fish_cm_pike"] = 71.5f;
    for ( const char *d : { "fish:pike", "sticker:feast_egg", "sticker:team_five", "sticker:cup_first" } ) s.m_discovered.insert( d );
    auto text = []( const SettingsS &x )
    {
        std::ostringstream o;
        writeSettings( o, x );
        return o.str();
    };
    const std::string friendly = std::string( "EVGHOST\0\x1a", 9 ) + "a friend's round";
    put( game / "Geister" / "Tilda-lindenhain-9-41.evghost", friendly );
    put( game / "Geister" / "notes.txt", "not a ghost" );
    const fs::path file = game / "new.evsave";
    put( file, savePack( s, game, 1766500000 ) );
    fs::remove_all( game / "Geister", ec );
    SettingsS now;
    fs::path  before;
    log.check( saveRestore( file, now, game, before ) == SaveErrorE::NONE && text( now ) == text( s ),
               "the team, the feasts, the terrace, the friendship, the cup, the fish and the sender come back, every line the same" );
    log.check( get( game / "Geister" / "Tilda-lindenhain-9-41.evghost" ) == friendly && !fs::exists( game / "Geister" / "notes.txt" ),
               "a friend's ghost comes back whole, another file in the folder is left alone" );
}

void saveSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    const std::string dir = dataDir();
    const fs::path    root = fs::path( std::u8string( dir.begin(), dir.end() ) ) / "savetest";
    std::error_code   ec;
    fs::remove_all( root, ec );
    const fs::path game = root / "game";
    fs::create_directories( game, ec );

    // The new settings in the file.
    SettingsS s;
    s.m_colorBlind = 2;
    s.m_textSize = 1;
    s.m_leftHanded[1] = true;
    s.m_touchMirror = true;
    s.m_best["course:lindenhain:3"] = 11;
    s.m_graphics = 2;
    s.m_fpsCap = 60;
    bindKey( s.m_bind, ActionE::LOOK, KEY_L );
    {
        std::stringstream io;
        writeSettings( io, s );
        SettingsS b;
        readSettings( io, b );
        log.check( b.m_colorBlind == 2 && b.m_textSize == 1 && b.m_leftHanded[1] && !b.m_leftHanded[0] && b.m_touchMirror, "the accessibility settings survive a round trip" );
    }

    // Round trip: pack, change everything, restore.
    put( game / "photos" / "evergreen_1.png", "picture one" );
    put( game / "ghosts" / "lindenhain_1.ghost", "ghost data" );
    put( game / "photos" / "notes.txt", "not a photo" );
    const std::string bytes = savePack( s, game, 1700000000 );
    SaveArchiveS      a;
    const bool        read = saveUnpack( bytes, a ) == SaveErrorE::NONE;
    log.check( read && a.m_written == 1700000000 && a.m_entries.size() == 3, "a backup reads back (%d files)", static_cast<int>( a.m_entries.size() ) );
    bool device = false;
    for ( const SaveEntryS &e : a.m_entries )
        if ( e.m_name == "settings.ini" ) device = e.m_data.find( "graphics=" ) != std::string::npos || e.m_data.find( "key_" ) != std::string::npos ||
                                                   e.m_data.find( "fps_cap=" ) != std::string::npos;
    log.check( !device, "the device's settings are not in the backup" );
    const fs::path file = root / "a.evsave";
    put( file, bytes );
    SettingsS now;
    now.m_graphics = 0;
    now.m_fpsCap = 30;
    now.m_textSize = 2;
    bindKey( now.m_bind, ActionE::LOOK, KEY_K );
    put( game / "photos" / "evergreen_1.png", "changed" );
    fs::remove( game / "ghosts" / "lindenhain_1.ghost", ec );
    put( game / "photos" / "evergreen_2.png", "newer picture" );
    fs::path before;
    log.check( saveRestore( file, now, game, before ) == SaveErrorE::NONE, "restoring works" );
    log.check( now.m_colorBlind == 2 && now.m_leftHanded[1] && now.m_best["course:lindenhain:3"] == 11, "the progress and the choices come back" );
    log.check( now.m_graphics == 0 && now.m_fpsCap == 30 && now.m_textSize == 2 && now.m_bind.m_key[static_cast<int>( ActionE::LOOK )] == KEY_K,
               "the device keeps its graphics, frame rate, text size and keys" );
    log.check( get( game / "photos" / "evergreen_1.png" ) == "picture one" && get( game / "ghosts" / "lindenhain_1.ghost" ) == "ghost data", "the files come back" );
    log.check( get( game / "photos" / "evergreen_2.png" ) == "newer picture", "a file that is not in the backup stays" );
    log.check( get( game / "settings.ini" ).find( "left1=1" ) != std::string::npos, "the settings file is written" );
    SaveArchiveS old;
    log.check( saveRead( before, old ) == SaveErrorE::NONE, "the state from before is saved and readable" );
    log.check( saveRestore( before, now, game, before ) == SaveErrorE::NONE && get( game / "photos" / "evergreen_1.png" ) == "changed" && now.m_colorBlind == 0,
               "the restore can be undone" );

    playerData( log, root / "player" );
    newData( log, root / "new" );

    // Bad files: nothing changes.
    const std::string settingsBefore = get( game / "settings.ini" );
    const auto        refused = [&]( const std::string &data, SaveErrorE want, const char *what )
    {
        const fs::path p = root / "bad.evsave";
        put( p, data );
        SettingsS        keep = now;
        fs::path         b;
        const SaveErrorE got = saveRestore( p, keep, game, b );
        log.check( got == want && get( game / "settings.ini" ) == settingsBefore && get( game / "photos" / "evergreen_1.png" ) == "changed" &&
                       keep.m_colorBlind == now.m_colorBlind && b.empty(),
                   "%s is refused and changes nothing (%d)", what, static_cast<int>( got ) );
    };
    bool cut = true;
    for ( size_t n = 0; n < bytes.size(); n += n < 64 ? 1 : 37 )
    {
        SaveArchiveS dummy;
        cut = cut && saveUnpack( bytes.substr( 0, n ), dummy ) != SaveErrorE::NONE;
    }
    log.check( cut, "a file cut off anywhere is refused" );
    bool flipped = true;
    for ( size_t n = 0; n < bytes.size(); n += 11 )
    {
        std::string bad = bytes;
        bad[n] = static_cast<char>( bad[n] ^ 0x20 );
        SaveArchiveS dummy;
        flipped = flipped && saveUnpack( bad, dummy ) != SaveErrorE::NONE;
    }
    log.check( flipped, "a changed byte anywhere is refused" );
    refused( bytes.substr( 0, bytes.size() / 2 ), SaveErrorE::DAMAGED, "half a file" );
    refused( bytes + "x", SaveErrorE::DAMAGED, "a file with something appended" );
    refused( "just a text", SaveErrorE::NOT_SAVE, "another file" );
    refused( craft( { { "settings.ini", "language=1\n" } }, 2 ), SaveErrorE::NEWER, "a newer version" );
    refused( craft( { { "photos/a.png", "x" } } ), SaveErrorE::DAMAGED, "a backup without settings" );
    for ( const char *name : { "../evil.ini", "photos/../../evil.png", "/etc/passwd", "C:/evil.png", "photos\\..\\evil.png", "ghosts/..", "ghosts/.hidden",
                               "ghosts/CON", "ghosts//a", "ghosts/a.", "ghosts/a:b" } )
    {
        SaveArchiveS dummy;
        log.check( !saveSafeName( name ) && saveUnpack( craft( { { "settings.ini", "language=1\n" }, { name, "x" } } ), dummy ) == SaveErrorE::BAD_PATH,
                   "the path \"%s\" is refused", name );
    }
    refused( craft( { { "settings.ini", "language=1\n" }, { "../evil.ini", "x" } } ), SaveErrorE::BAD_PATH, "a path out of the folder" );
    log.check( !fs::exists( root / "evil.ini" ), "nothing was written outside" );
    SaveArchiveS unknown;
    log.check( saveUnpack( craft( { { "settings.ini", "language=1\n" }, { "other.dat", "x" }, { "photos/a.exe", "x" } } ), unknown ) == SaveErrorE::NONE &&
                   unknown.m_entries.size() == 1 && unknown.m_skipped == 2,
               "files the table does not know are left out" );
    // An old, short settings file is read with today's defaults.
    const fs::path oldFile = root / "old.evsave";
    put( oldFile, craft( { { "settings.ini", "language=1\ncolor_blind=1\n" } } ) );
    SettingsS o = now;
    fs::path  b2;
    log.check( saveRestore( oldFile, o, game, b2 ) == SaveErrorE::NONE && o.m_language == 1 && o.m_colorBlind == 1 && !o.m_leftHanded[1],
               "a backup from an older version is restored" );

    // A write that fails half way: the photos already replaced go back.
    now = o;
    const std::string keepSettings = get( game / "settings.ini" );
    put( game / "photos" / "evergreen_1.png", "keep me" );
    put( game / "settings.ini.restore-old" / "block", "in the way" );   // settings.ini cannot be moved aside
    SettingsS  k = now;
    fs::path   b3;
    const auto failed = saveRestore( file, k, game, b3 );
    log.check( failed == SaveErrorE::WRITE && get( game / "photos" / "evergreen_1.png" ) == "keep me" && get( game / "settings.ini" ) == keepSettings &&
                   k.m_colorBlind == now.m_colorBlind,
               "a restore that fails half way leaves what was there" );
    fs::remove_all( game / "settings.ini.restore-old", ec );
    log.check( !fs::exists( game / "photos" / "evergreen_1.png.restore-new" ) && !fs::exists( game / "photos" / "evergreen_1.png.restore-old" ), "no left-overs" );

    // Export: a new file each time, nothing overwritten, listed.
    const std::vector<fs::path> folders = { root / "out" };
    fs::path                    one, two;
    log.check( saveExport( s, folders, one ) == SaveErrorE::NONE && saveExport( s, folders, two ) == SaveErrorE::NONE && one != two && fs::exists( one ) &&
                   fs::exists( two ) && one.extension() == ".evsave",
               "two backups on one day are two files" );
    put( root / "file-not-folder", "x" );
    fs::path none;
    log.check( saveExport( s, { root / "file-not-folder" }, none ) == SaveErrorE::WRITE, "an unwritable folder is reported" );

    // The palette: off is as before; the meanings stay apart for the eyes they are made for.
    const Color good = paletteColor( PaletteE::GOOD, VisionE::NORMAL ), bad = paletteColor( PaletteE::BAD, VisionE::NORMAL );
    log.check( good.r == 80 && good.g == 220 && good.b == 120 && bad.r == 240 && bad.g == 80 && bad.b == 70, "the normal colours are the old ones" );
    for ( VisionE v : { VisionE::RED_GREEN, VisionE::BLUE_YELLOW } )
    {
        const struct
        {
            PaletteE    m_a, m_b;
            const char *m_what;
        } pairs[] = { { PaletteE::GOOD, PaletteE::BAD, "good and bad" },       { PaletteE::SLOPE_HIGH, PaletteE::SLOPE_LOW, "high and low" },
                      { PaletteE::HEIGHT_UP, PaletteE::HEIGHT_DOWN, "up and down" }, { PaletteE::READ_ON, PaletteE::READ_OVER, "on and over" },
                      { PaletteE::ON_PIN, PaletteE::OFF_PIN, "on and off the pin" } };
        for ( const auto &p : pairs )
        {
            const float d = apart( p.m_a, p.m_b, v );
            log.check( d > 60.0f, "mode %d: %s stay apart (%.0f)", static_cast<int>( v ), p.m_what, d );
        }
    }
    fs::remove_all( root, ec );
}

const SimSuiteRegistrarS registrar( "save", saveSuite );

}   // namespace

}   // namespace evergreen
