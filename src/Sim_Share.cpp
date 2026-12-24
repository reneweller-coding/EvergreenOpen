/**
 * @file Sim_Share.cpp
 * @brief The share suite: ghosts as files for friends (GhostShare.h). A file from a friend is untrusted: names, whole and
 *        damaged files, files cut short, flipped bits, garbage with right checksums, rounds that no course has, the
 *        folder; and a round against a friend's ghost.
 * @author Rene Weller
 */
#include "CharacterEditor.h"
#include "Course.h"
#include "Daily.h"
#include "GhostPlay.h"
#include "GhostShare.h"
#include "Rng.h"
#include "Sim.h"
#include "SimRound.h"

#include <cmath>
#include <fstream>
#include <functional>
#include <limits>
#include <system_error>

namespace evergreen
{

namespace fs = std::filesystem;

namespace
{

/** @return a round of straight shots, as any stretch of a course can have it */
GhostRunS plainRun( int c, const char *length, int from, int count, int over )
{
    GhostRecorder rec;
    rec.start( ghostKey( course( c ).m_id, length ), 20261223, 1 );
    for ( int h = from; h < from + count; ++h )
    {
        const HoleSpecS &spec = course( c ).m_holes[static_cast<size_t>( h )];
        const Vector2    tee = spec.m_tees.front().m_pos, pin = spec.m_green.m_pin;
        rec.holeStart( h, spec.m_par );
        const int shots = std::max( 1, spec.m_par - 1 );
        for ( int k = 0; k < shots; ++k )
        {
            auto at = [&]( float f )
            { return Vector3{ tee.x + ( pin.x - tee.x ) * f, 1.0f, tee.y + ( pin.y - tee.y ) * f }; };
            const float a = static_cast<float>( k ) / shots, b = static_cast<float>( k + 1 ) / shots;
            rec.strike( at( a ) );
            for ( int i = 1; i <= 60; ++i ) rec.step( 0.1f, at( a + ( b - a ) * i / 60.0f ) );
            rec.shotEnd( at( b ), k + 1 == shots, false );
        }
        rec.holeDone( spec.m_par + ( h == from ? over : 0 ) );
    }
    return rec.run();
}

/** @brief Puts the right checksum behind a file's bytes (the last four). */
void sealed( std::string &bytes )
{
    std::uint32_t c = 0xFFFFFFFFu;
    for ( size_t i = 0; i + 4 < bytes.size(); ++i )
    {
        c ^= static_cast<unsigned char>( bytes[i] );
        for ( int k = 0; k < 8; ++k ) c = c & 1 ? 0xEDB88320u ^ ( c >> 1 ) : c >> 1;
    }
    c ^= 0xFFFFFFFFu;
    for ( int i = 0; i < 4; ++i )
        bytes[bytes.size() - 4 + static_cast<size_t>( i )] = static_cast<char>( ( c >> ( 8 * i ) ) & 255u );
}

/** @brief Puts the right checksum behind a ghost's bytes inside a file, then behind the file's. */
void sealedAll( std::string &bytes, size_t ghostAt )
{
    if ( bytes.size() < ghostAt + 12 ) return;
    std::uint32_t sum = 2166136261u;
    const size_t  end = bytes.size() - 8;
    for ( size_t i = ghostAt; i < end; ++i ) sum = ( sum ^ static_cast<unsigned char>( bytes[i] ) ) * 16777619u;
    for ( int i = 0; i < 4; ++i )
        bytes[end + static_cast<size_t>( i )] = static_cast<char>( ( sum >> ( 8 * i ) ) & 255u );
    sealed( bytes );
}

/** @return a round that was let in is one that the game can play against */
bool harmless( const ShareGhostS &g )
{
    if ( g.m_name.empty() || g.m_name.size() > 2 * static_cast<size_t>( NameMax ) || g.m_run.m_holes.empty() ||
         g.m_run.m_holes.size() > 18 )
        return false;
    for ( char c : g.m_name )
        if ( static_cast<unsigned char>( c ) < 32 || c == 127 || c == '/' || c == '\\' || c == ':' ) return false;
    for ( const GhostHoleS &h : g.m_run.m_holes )
    {
        if ( h.m_hole < 0 || h.m_hole > 17 || h.m_strokes < 1 || h.m_strokes > 99 ||
             static_cast<int>( h.m_shots.size() ) > h.m_strokes )
            return false;
        for ( const GhostShotS &s : h.m_shots )
            for ( const GhostPointS &p : s.m_path )
                if ( !std::isfinite( p.m_pos.x + p.m_pos.y + p.m_pos.z ) || std::fabs( p.m_pos.x ) > 5000.0f ||
                     std::fabs( p.m_pos.z ) > 5000.0f )
                    return false;
    }
    return true;
}

/** @brief The names. */
void names( SimLog &log )
{
    log.check( shareName( "Mia" ) == "Mia" && shareName( "Jörg-Uwe 2." ) == "Jörg-Uwe 2." &&
                   shareName( "Čeněk" ) == "Čeněk",
               "plain names stay" );
    log.check( shareName( "  A   B  " ) == "A B" &&
                   shareName( "Mi\na\r\t\x01" + std::string( 1, static_cast<char>( 127 ) ) + "\x1b[31m" ) == "Mia31m",
               "line ends and control characters go" );
    log.check( shareName( "../../etc/passwd" ) == "....etcpassw" && shareName( "C:\\x|y*?<>" ) == "Cxy",
               "nothing of a path but letters" );
    log.check( shareName( std::string( "a\0b", 3 ) ) == "ab", "a zero byte does not end it" );
    log.check( shareName( std::string( 100000, 'x' ) ).size() == static_cast<size_t>( NameMax ), "a long one is cut" );
    // Damaged UTF-8: a lead byte before a control character, stray bytes, an overlong slash, a right-to-left mark.
    log.check( shareName( "\xC3\nA" ) == "A" &&
                   shareName( "\x80\xBF\xFF"
                              "B" ) == "B" &&
                   shareName( "\xC0\xAF"
                              "C" ) == "C" &&
                   shareName( "\xE2"
                              "\x80\xAE"
                              "D" ) == "D" &&
                   shareName( "E\xC3" ) == "E" &&
                   shareName( "\xF0\x9F"
                              "\x90\xBF"
                              "F" ) == "F",
               "broken and invisible characters go" );
    log.check( !shareName( "" ).empty() &&
                   shareName( "" ) == shareName( "\xF0\x9F"
                                                 "\x90\xBF" ) &&
                   shareName( "\n" ) == shareName( "" ),
               "nothing left: a friend (\"%s\")", shareName( "" ).c_str() );
    log.check( cleanName( "\xC3\nA" ) == "A", "the golfers' names are as strict" );
}

/** @brief Whole files, the computer's rounds on every course. */
std::string wholeFiles( SimLog &log, unsigned seed )
{
    int         fine = 0, bytesMost = 0;
    std::string sample;
    float       worst = 0.0f, off = 0.0f;
    for ( int c = 0; c < courseCount(); ++c )
    {
        GhostRecorder rec;
        rec.start( ghostKey( course( c ).m_id, "3" ), 20261223, 1 );
        for ( int h = 0; h < 3; ++h )
        {
            Terrain t;
            t.build( course( c ).m_holes[static_cast<size_t>( h )] );
            simRecordHole( rec, t, h, seed * 17u + static_cast<unsigned>( c * 3 + h ), worst );
        }
        const ShareGhostS g = { "Mia", 77u, rec.run() };
        const std::string bytes = sharePack( g );
        ShareGhostS       back;
        const ShareErrorE e = shareUnpack( bytes, back );
        const bool        ok = e == ShareErrorE::NONE && back.m_name == "Mia" && back.m_sender == 77u &&
                               simSameRun( g.m_run, back.m_run, off ) && harmless( back );
        if ( !ok ) log.info( "%s: error %d", course( c ).m_id.c_str(), static_cast<int>( e ) );
        fine += ok;
        bytesMost = std::max( bytesMost, static_cast<int>( bytes.size() ) );
        if ( c == 0 ) sample = bytes;
    }
    log.check( fine == courseCount() && off < 0.011f,
               "a computer's round of three holes on every course goes out and comes back (%d of %d, %d bytes at most)",
               fine, courseCount(), bytesMost );
    int lengths = 0;
    for ( const auto &l : { std::pair<const char *, std::pair<int, int>>{ "3", { 0, 3 } },
                            { "9", { 0, 9 } },
                            { "9b", { 9, 9 } },
                            { "18", { 0, 18 } } } )
    {
        ShareGhostS back;
        lengths += shareUnpack( sharePack( { "Bo", 1u, plainRun( 1, l.first, l.second.first, l.second.second, 2 ) } ),
                                back ) == ShareErrorE::NONE &&
                   back.m_run.m_key == ghostKey( course( 1 ).m_id, l.first );
    }
    log.check( lengths == 4, "all four lengths" );
    // A daily hole, today's and one caught up (which the friend knows as that day's hole).
    const int         date = 20261224;
    const DailyPlaceS at = dailyPlace( date );
    GhostRunS         day = plainRun( at.m_course, "3", at.m_hole, 1, 0 );
    day.m_key = "late";
    day.m_date = date;
    ShareGhostS back;
    log.check( shareUnpack( sharePack( { "Bo", 1u, day } ), back ) == ShareErrorE::NONE &&
                   back.m_run.m_key == "daily" && shareCourse( back.m_run ) == at.m_course,
               "a daily hole's try" );
    return sample;
}

/** @brief Damage. */
void damage( SimLog &log, const std::string &bytes, unsigned seed )
{
    ShareGhostS g;
    int         taken = 0, tried = 0;
    for ( size_t n = 0; n < bytes.size(); ++n, ++tried )
        taken += shareUnpack( bytes.substr( 0, n ), g ) == ShareErrorE::NONE;
    log.check( taken == 0 && g.m_run.m_holes.empty() && g.m_name.empty(),
               "cut short anywhere it is refused and leaves nothing (%d lengths)", tried );
    tried = 0;
    for ( size_t i = 0; i < bytes.size(); ++i )
        for ( int b = 0; b < 8; b += i < 64 ? 1 : 3 )
        {
            std::string x = bytes;
            x[i] = static_cast<char>( x[i] ^ ( 1 << b ) );
            taken += shareUnpack( x, g ) == ShareErrorE::NONE;
            ++tried;
        }
    log.check( taken == 0, "with one bit flipped anywhere it is refused (%d tried)", tried );
    taken += shareUnpack( bytes + "x", g ) == ShareErrorE::NONE;
    taken += shareUnpack( bytes + bytes, g ) == ShareErrorE::NONE;
    log.check( taken == 0, "with something behind it, too" );
    // Pure garbage, with and without the mark, of every size.
    Rng rng( seed + 11u );
    for ( int k = 0; k < 6000; ++k )
    {
        std::string x( static_cast<size_t>( rng.below( k % 10 == 0 ? 20000 : 400 ) ), '\0' );
        for ( char &c : x ) c = static_cast<char>( rng.below( 256 ) );
        if ( k % 2 )
        {
            x.insert( 0, bytes.substr( 0, 12 ) );
            if ( k % 4 == 1 && x.size() > 8 ) sealed( x );
        }
        taken += shareUnpack( x, g ) == ShareErrorE::NONE;
    }
    log.check( taken == 0, "6000 random files are none" );
    // The lengths in the file lie, the checksum is right: nothing is taken or set aside for them.
    const size_t ghostAt = 8 + 4 + 4 + 2 + 3 + 4;   // behind the name "Mia"
    auto         with = [&]( size_t at, std::initializer_list<int> v )
    {
        std::string x = bytes;
        for ( int b : v ) x[at++] = static_cast<char>( b );
        sealed( x );
        return shareUnpack( x, g );
    };
    log.check( with( 16, { 255, 255 } ) == ShareErrorE::DAMAGED && with( 16, { 65, 0 } ) == ShareErrorE::DAMAGED &&
                   with( 16, { 0, 0 } ) == ShareErrorE::DAMAGED,
               "a name's length that lies" );
    log.check( with( ghostAt - 4, { 255, 255, 255, 255 } ) == ShareErrorE::DAMAGED &&
                   with( ghostAt - 4, { 0, 0, 0, 0 } ) == ShareErrorE::DAMAGED &&
                   with( ghostAt - 4, { 255, 255, 255, 127 } ) == ShareErrorE::DAMAGED,
               "a ghost's length that lies" );
    log.check( with( 8, { 2, 0, 0, 0 } ) == ShareErrorE::NEWER && with( 8, { 0, 0, 0, 0 } ) == ShareErrorE::DAMAGED &&
                   shareUnpack( "EVSAVE\x1a\n and more", g ) == ShareErrorE::NOT_GHOST &&
                   shareUnpack( "", g ) == ShareErrorE::NOT_GHOST,
               "a newer version's file, a backup and an empty file are told apart" );
    // Garbage inside, all checksums right: only the limits and the check of the round hold it back.
    int let = 0, bad = 0;
    for ( int k = 0; k < 20000; ++k )
    {
        std::string x = bytes;
        for ( int n = 0; n < 1 + k % 5; ++n )
            x[ghostAt + static_cast<size_t>( rng.below( static_cast<int>( x.size() - ghostAt - 8 ) ) )] =
                static_cast<char>( rng.below( 256 ) );
        sealedAll( x, ghostAt );
        if ( shareUnpack( x, g ) != ShareErrorE::NONE ) continue;
        ++let;
        bad += !harmless( g );
    }
    log.check( bad == 0,
               "20000 rounds changed at random with right checksums: %d still are possible rounds, none does harm",
               let );
}

/** @brief Rounds with right checksums that no course has. */
void foreignRounds( SimLog &log )
{
    const GhostRunS good = plainRun( 0, "3", 0, 3, 1 );
    auto            refused = [&]( const std::function<void( GhostRunS & )> &change )
    {
        GhostRunS r = good;
        change( r );
        ShareGhostS g;
        return shareUnpack( sharePack( { "Bo", 1u, r } ), g ) != ShareErrorE::NONE && g.m_run.m_holes.empty();
    };
    log.check( !refused( []( GhostRunS & ) {} ), "a good one, for comparison" );
    bool all = true;
    for ( const char *key : { "", "atlantis_18", "../../evil_3", "..\\evil", "daily/../x", "CON", "lindenhain",
                              "lindenhain_7", "lindenhain_18", "LINDENHAIN_3" } )
        all = all && refused( [&]( GhostRunS &r ) { r.m_key = key; } );
    log.check( all, "courses and lengths that there are not" );
    log.check( refused( []( GhostRunS &r ) { r.m_holes.pop_back(); } ) &&
                   refused( []( GhostRunS &r ) { r.m_holes.push_back( r.m_holes[0] ); } ) &&
                   refused( []( GhostRunS &r ) { r.m_holes.clear(); } ) &&
                   refused( []( GhostRunS &r ) { std::swap( r.m_holes[0], r.m_holes[1] ); } ) &&
                   refused( []( GhostRunS &r ) { r.m_holes[2].m_hole = 77; } ),
               "holes missing, too many, out of order, none" );
    log.check( refused( []( GhostRunS &r ) { r.m_holes[0].m_par = 9; } ) &&
                   refused( []( GhostRunS &r ) { r.m_holes[0].m_strokes = 0; } ) &&
                   refused( []( GhostRunS &r ) { r.m_holes[0].m_strokes = 150; } ) &&
                   refused( []( GhostRunS &r ) { r.m_holes[1].m_strokes = 1; } ),
               "a wrong par, no strokes, too many, fewer than shots" );
    log.check( refused( []( GhostRunS &r ) { r.m_date = 20261340; } ) &&
                   refused( []( GhostRunS &r ) { r.m_date = 0; } ),
               "a day that the calendar has not" );
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    bool        numbers = true, inMemory = true;
    for ( float v : { nan, inf, -inf, 1e30f, 9000.0f, -9000.0f } )
        for ( int axis = 0; axis < 3; ++axis )
        {
            auto change = [&]( GhostRunS &r )
            {
                Vector3 &p = r.m_holes[1].m_shots[0].m_path[20].m_pos;
                ( axis == 0 ? p.x : axis == 1 ? p.y : p.z ) = v;
            };
            // A file holds whole centimetres: a value that is none cannot be written into it (it becomes 0), one that is
            // merely far away can, and is refused.
            GhostRunS   sent = good;
            ShareGhostS came;
            change( sent );
            const bool taken = shareUnpack( sharePack( { "Bo", 1u, sent } ), came ) == ShareErrorE::NONE;
            if ( taken && ( std::fabs( v ) == 9000.0f || !harmless( came ) ) )
            {
                numbers = false;
                log.info( "let in from a file: %g on axis %d", static_cast<double>( v ), axis );
            }
            GhostRunS r = good;
            change( r );
            if ( shareCheckRun( r ) )
            {
                inMemory = false;
                log.info( "let in from memory: %g on axis %d", static_cast<double>( v ), axis );
            }
        }
    log.check( numbers, "from a file comes no NaN, no infinity and no place kilometres away" );
    log.check( inMemory, "a round in memory with one of them is refused, so it is never sent" );
    log.check( refused( []( GhostRunS &r ) { r.m_holes[1].m_shots[0].m_path[20].m_pos.x += 150.0f; } ) &&
                   refused( []( GhostRunS &r ) { r.m_holes[1].m_shots[0].m_path.clear(); } ),
               "a ball that jumps, a shot without a path" );
    // The check itself, on a round in memory (no packing in between).
    GhostRunS odd = good;
    odd.m_holes[0].m_shots[0].m_path[3].m_pos.y = nan;
    log.check( !shareCheckRun( odd ), "the round's own check finds a number that is none" );
    GhostRunS day = good;
    day.m_key = "daily";
    day.m_date = 20261224;
    day.m_holes.resize( 1 );
    day.m_holes[0].m_hole = ( dailyPlace( 20261224 ).m_hole + 1 ) % 18;
    log.check( !shareCheckRun( day ), "a daily hole that was not that day's" );
}

/** @return how many files lie in a folder and below */
int filesIn( const fs::path &dir )
{
    std::error_code ec;
    int             n = 0;
    for ( fs::recursive_directory_iterator it( dir, ec ), end; !ec && it != end; it.increment( ec ) )
        n += it->is_regular_file();
    return n;
}

/** @brief The folder, the page's list, sending. */
void folder( SimLog &log, const std::string &whole )
{
    const fs::path  scratch = fs::temp_directory_path() / "evergreen-sim-share";
    std::error_code ec;
    fs::remove_all( scratch, ec );
    setSettingsDir( scratch.string() );
    const std::vector<fs::path> where = shareFolders();
    log.check( where.size() == 1 && where[0].parent_path() == scratch,
               "a test's folder is its own, not the player's documents" );
    log.check( shareList( 0 ).empty() && fs::is_directory( where[0] ),
               "looking makes the folder: there is a place for a friend's file" );
    SettingsS s;
    log.check( shareOwn().empty(), "no ghosts yet, none to send" );
    ghostSave( plainRun( 0, "9", 0, 9, 2 ) );
    ghostSave( plainRun( 2, "18", 0, 18, 0 ) );
    {
        std::ofstream junk( scratch / "ghosts" / ( course( 1 ).m_id + "_3.ghost" ), std::ios::binary );
        junk << "nothing";
    }
    std::vector<GhostRunS> own = shareOwn();
    log.check( own.size() == 2 && own[0].m_key == course( 0 ).m_id + "_9", "the own ghosts, without a broken one" );
    s.m_shareName = "Jörg / X";
    const std::uint32_t me = shareOwnId( s );
    log.check( me != 0 && shareOwnId( s ) == me && shareOwnName( s ) == "Jörg X",
               "the player's number stays, the name is made safe" );
    fs::path          a, b, c;
    const ShareErrorE first = shareExport( { shareOwnName( s ), me, own[0] }, where, a );
    log.check( first == ShareErrorE::NONE && a.parent_path() == where[0], "written: %s",
               a.filename().string().c_str() );
    log.check( shareExport( { shareOwnName( s ), me, own[0] }, where, b ) == ShareErrorE::NONE && a == b &&
                   filesIn( where[0] ) == 1,
               "sent again: the same file, not a second one" );
    GhostRunS better = own[0];
    better.m_date = 20261224;
    const ShareErrorE other = shareExport( { shareOwnName( s ), me, better }, where, c );
    log.check( other == ShareErrorE::NONE && c != a && filesIn( where[0] ) == 2,
               "another round of the same score does not overwrite it: %s", c.filename().string().c_str() );
    // What friends send, whatever their files are called.
    auto drop = [&]( const std::string &name, const std::string &data )
    {
        std::ofstream o( where[0] / fs::path( std::u8string( name.begin(), name.end() ) ), std::ios::binary );
        o << data;
    };
    drop( "von Mia.evghost", whole );
    drop( "GROSS.EVGHOST", sharePack( { "Bo", 5u, plainRun( 1, "9b", 9, 9, -1 ) } ) );
    drop( "kaputt.evghost", whole.substr( 0, whole.size() / 2 ) );
    drop( "bild.evghost", "\x89PNG and so on" );
    drop( "zu-gross.evghost", std::string( ShareMaxBytes + 1, 'x' ) );
    drop( "leer.evghost", "" );
    drop( "notizen.txt", whole );
    fs::create_directories( where[0] / "ordner.evghost", ec );
    const std::vector<ShareFileS> list = shareList( me );
    int                           friends = 0, mine = 0, broken = 0;
    bool                          order = true;
    for ( size_t i = 0; i < list.size(); ++i )
    {
        const int rank = list[i].m_error != ShareErrorE::NONE ? 2 : list[i].m_own ? 1 : 0;
        ( rank == 2 ? broken : rank == 1 ? mine : friends )++;
        if ( i > 0 )
            order = order && rank >= ( list[i - 1].m_error != ShareErrorE::NONE ? 2 : list[i - 1].m_own ? 1 : 0 );
    }
    log.check( friends == 2 && mine == 2 && broken == 4 && order,
               "the list: %d from friends, %d own, %d that do not work, in that order", friends, mine, broken );
    ShareGhostS g;
    log.check( shareRead( where[0] / "zu-gross.evghost", g ) == ShareErrorE::UNREADABLE &&
                   shareRead( where[0] / "gibtsnicht.evghost", g ) == ShareErrorE::UNREADABLE &&
                   shareRead( where[0] / "ordner.evghost", g ) == ShareErrorE::UNREADABLE,
               "a file far too large is not even read, nor one that is not there, nor a folder" );
    log.check( filesIn( scratch ) == 2 + 7 + 3, "nothing was written anywhere else (%d files)", filesIn( scratch ) );
    log.check( shareExport( { "x", me, GhostRunS{} }, where, c ) != ShareErrorE::NONE && c.empty(),
               "no round, no file" );
    {
        std::ofstream block( scratch / "besetzt" );
        block << "a file where a folder should be";
    }
    log.check( shareExport( { "x", me, own[0] }, { scratch / "besetzt" }, c ) == ShareErrorE::WRITE && c.empty(),
               "a folder that cannot be made is reported" );

    // A round against a friend's ghost: it flies, the own one is still kept.
    GhostRunS   nine = plainRun( 0, "9", 0, 9, 3 );
    ShareGhostS mia = { "Mia", 5u, nine };
    RoundS      round;
    round.m_course = 0;
    for ( int h = 0; h < 9; ++h ) round.m_holes.push_back( h );
    round.begin( 0 );
    s.m_ghost = false;
    ghostChallenge( mia );
    log.check( ghostChallengeOn(), "a friend's ghost is asked for" );
    ghostRoundStart( round, s, true, false );
    log.check( !ghostChallengeOn() && ghostShown() && ghostFriendLine( round ).find( "Mia" ) != std::string::npos,
               "it plays in this round: \"%s\"", ghostFriendLine( round ).c_str() );
    for ( int h = 0; h < 9; ++h )
    {
        const int par = course( 0 ).m_holes[static_cast<size_t>( h )].m_par;
        ghostHoleStart( h, par );
        ghostStrike( 0, { 0, 0, 0 } );
        ghostFlight( 0, 0.5f, { 0, 0, 5 }, {}, OutcomeE::HOLED );
        ghostHoleDone( 0, par );
        HoleScoreS score;
        score.m_strokes = par;
        round.m_card[0].push_back( score );
        if ( h == 0 )
            log.check( ghostFriendLine( round ).find( "3" ) != std::string::npos, "after a hole: \"%s\"",
                       ghostFriendLine( round ).c_str() );
    }
    ghostRoundDone();
    GhostRunS  kept;
    const bool loaded = ghostLoad( ghostKey( course( 0 ).m_id, "9" ), kept );
    log.check( loaded && kept.strokes() == nine.strokes() - 3 && !ghostShown(),
               "the own best round is kept, not the friend's (%d)", kept.strokes() );
    // Another course than the friend's: no friend, and the wish is gone.
    ghostChallenge( mia );
    round.m_course = 1;
    ghostRoundStart( round, s, true, false );
    log.check( ghostFriendLine( round ).empty() && !ghostChallengeOn(), "in another round it is forgotten" );
    ghostRoundEnd();
    fs::remove_all( scratch, ec );
    setSettingsDir( "" );
}

void shareSuite( SimLog &log, unsigned seed )
{
    names( log );
    const std::string bytes = wholeFiles( log, seed );
    damage( log, bytes, seed );
    foreignRounds( log );
    folder( log, bytes );
}

const SimSuiteRegistrarS g_share( "share", &shareSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
