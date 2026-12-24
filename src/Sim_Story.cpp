/**
 * @file Sim_Story.cpp
 * @brief The checks of the rivals' stories (Sim_Story.h).
 * @author Rene Weller
 */
#include "Sim_Story.h"

#include "Achievements.h"
#include "Characters.h"
#include "Config.h"
#include "Course.h"
#include "CritterAlbum.h"
#include "Events.h"
#include "Lang.h"
#include "MatchPlay.h"
#include "MathUtil.h"
#include "Rivals.h"
#include "Round.h"
#include "Stickers.h"
#include "Story.h"
#include "StoryGame.h"
#include "StoryStickers.h"
#include "Tournament.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace evergreen
{

namespace
{

/** @return how many sentences a text has: ends of sentences, but not the dots of initials ("H. K.") */
int sentences( const std::string &t )
{
    int n = 0;
    for ( size_t i = 0; i < t.size(); ++i )
    {
        if ( t[i] != '.' && t[i] != '!' && t[i] != '?' ) continue;
        if ( t[i] == '.' && i > 0 && std::isupper( static_cast<unsigned char>( t[i - 1] ) ) &&
             ( i < 2 || !std::isalnum( static_cast<unsigned char>( t[i - 2] ) ) ) )
            continue;
        // A quoted sentence in the middle of one goes on with a comma or a small letter.
        size_t k = i + 1;
        while ( k < t.size() && ( t[k] == '"' || static_cast<unsigned char>( t[k] ) >= 0x80 ) ) ++k;
        if ( k < t.size() && t[k] == ',' ) continue;
        if ( k + 1 < t.size() && t[k] == ' ' && std::islower( static_cast<unsigned char>( t[k + 1] ) ) ) continue;
        ++n;
    }
    return n;
}

/** @return a character the font does not hold (as Ui::init() loads it; tools/check_glyphs.py reads the same list), or 0 */
unsigned missingGlyph( const std::string &t )
{
    static const std::set<unsigned> extra = { 0x2013, 0x2212, 0x2026, 0x2039, 0x203A, 0x2018,
                                              0x2019, 0x201C, 0x201D, 0x201E, 0x2022 };
    for ( size_t i = 0; i < t.size(); )
    {
        const unsigned char c = static_cast<unsigned char>( t[i] );
        const int           len = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        unsigned            cp = c < 0x80 ? c : c & ( 0xFFu >> ( len + 1 ) );
        for ( int k = 1; k < len && i + static_cast<size_t>( k ) < t.size(); ++k )
            cp = ( cp << 6 ) | ( static_cast<unsigned char>( t[i + static_cast<size_t>( k )] ) & 0x3Fu );
        i += static_cast<size_t>( len );
        if ( !( ( cp >= 32 && cp < 127 ) || ( cp >= 0xA0 && cp <= 0xFF ) || extra.count( cp ) ) ) return cp;
    }
    return 0;
}

/** @return a text contains another */
bool has( const std::string &t, const char *part )
{
    return t.find( part ) != std::string::npos;
}

/** @brief Every text is there, in both languages, short enough for its place, drawable, with the marks it needs. */
void textChecks( SimLog &log )
{
    std::vector<std::string> bad;
    std::set<std::string>    seen;
    int                      count = 0, longest = 0, wrongSentences = 0;
    auto line = [&]( const RivalStoryS &s, const char *what, const StoryLineS &l, int most, const char *mark )
    {
        for ( const char *t0 : { l.m_de, l.m_en } )
        {
            const std::string t = t0;
            ++count;
            longest = std::max( longest, static_cast<int>( t.size() ) );
            const bool german = t0 == l.m_de;
            const bool ok = !t.empty() && static_cast<int>( t.size() ) <= most && missingGlyph( t ) == 0 &&
                            t.front() != ' ' && t.back() != ' ' && !has( t, "  " ) &&
                            ( german ? !has( t, "\"" ) : !has( t, "\xE2\x80\x9E" ) && !has( t, "\xE2\x80\x9C" ) ) &&
                            ( mark ? has( t, mark ) : !has( t, "{" ) ) &&
                            std::count( t.begin(), t.end(), '{' ) == ( mark ? 1 : 0 ) && seen.insert( t ).second;
            if ( !ok ) bad.push_back( std::string( s.m_id ) + " " + what + ( german ? " de" : " en" ) );
        }
        if ( std::strcmp( l.m_de, l.m_en ) == 0 )
            bad.push_back( std::string( s.m_id ) + " " + what + " the same in both languages" );
    };
    bool friends = storyTextCount() == rivalCount();
    for ( int r = 0; r < rivalCount(); ++r )
    {
        const RivalStoryS *s = storyTextOf( rival( r ).m_id.c_str() );
        friends =
            friends && s && storyFriend( r ) >= 0 && storyFriend( r ) != r && storyFriend( storyFriend( r ) ) == r;
        if ( !s ) continue;
        line( *s, "title", s->m_title, 48, nullptr );
        for ( const StoryLineS &l : s->m_step )
        {
            line( *s, "chapter", l, 290, nullptr );
            for ( const char *t : { l.m_de, l.m_en } )
                if ( const int n = sentences( t ); n < 2 || n > 3 )
                    ++wrongSentences, bad.push_back( std::string( s->m_id ) + " sentences: " + std::to_string( n ) +
                                                     ": " + std::string( t ).substr( 0, 40 ) );
        }
        for ( const StoryLineS &l : s->m_greeting ) line( *s, "greeting", l, 130, nullptr );
        line( *s, "beaten", s->m_beaten, 140, "{m}" );
        line( *s, "better", s->m_better, 140, "{m}" );
        line( *s, "even", s->m_even, 120, nullptr );
        line( *s, "birdies", s->m_birdies, 100, "{b}" );
        line( *s, "cup", s->m_cup, 130, nullptr );
    }
    for ( const std::string &b : bad ) log.info( "text: %s", b.c_str() );
    log.check( friends, "each of the %d rivals has a story and a friend, and the friend feels the same", rivalCount() );
    log.check(
        bad.empty() && count >= rivalCount() * 2 * ( 1 + StorySteps + StoryGreetings + 5 ),
        "%d texts, in both languages, none twice, none without its marks, a missing glyph or too long (longest %d)",
        count, longest );
    log.check( wrongSentences == 0, "every chapter has two or three sentences" );
}

/** @brief Told in order, one at a time, whatever happens; the settings file keeps it. */
void orderChecks( SimLog &log )
{
    SettingsS        s;
    std::vector<int> told( static_cast<size_t>( rivalCount() ), 0 ), met( told );
    bool             inOrder = true, hostIn = true, fair = true, kept = true;
    int              finished = -1, readAll = 0;
    unsigned         dice = 12345;
    auto             roll = [&]( int n )
    {
        dice = dice * 1664525u + 1013904223u;
        return static_cast<int>( ( dice >> 9 ) % static_cast<unsigned>( n ) );
    };
    auto tell = [&]( int r )
    {
        const size_t i = static_cast<size_t>( r );
        const int    before = storyTold( s, r ), c = storyTell( s, r, roll( 2 ) == 0 );
        inOrder = inOrder && before == told[i] && c == ( told[i] < StorySteps ? told[i] : -1 );
        told[i] = std::min( told[i] + 1, StorySteps ), ++met[i];
        inOrder = inOrder && storyTold( s, r ) == told[i] && storyMet( s, r ) == met[i] &&
                  storyAhead( s, r ) <= met[i] && ( c < 0 || storyUnread( s, r ) );
    };
    int events = 0;
    for ( ; events < 400 && finished < 0; ++events )
    {
        if ( roll( 3 ) == 0 )
            tell( roll( rivalCount() ) );   // a match
        else
        {
            const std::vector<int> field = pickField( roll( 3 ), 11, static_cast<unsigned>( events ) * 7919u + 3u );
            const int              host = storyHost( s, field, static_cast<unsigned>( events ) );
            const bool             open =
                std::any_of( field.begin(), field.end(), [&]( int r ) { return storyTold( s, r ) < StorySteps; } );
            hostIn = hostIn && std::find( field.begin(), field.end(), host ) != field.end();
            fair = fair && ( !open || storyTold( s, host ) < StorySteps );
            const int watcher = field[static_cast<size_t>( roll( static_cast<int>( field.size() ) ) )];
            if ( watcher != host ) tell( watcher );
            tell( host );
        }
        if ( events % 5 == 0 )
        {
            // The program ends and starts again; now and then somebody reads the page.
            std::stringstream io;
            writeSettings( io, s );
            SettingsS back;
            readSettings( io, back );
            for ( int r = 0; r < rivalCount(); ++r )
                kept = kept && storyTold( back, r ) == storyTold( s, r ) && storyMet( back, r ) == storyMet( s, r ) &&
                       storyAhead( back, r ) == storyAhead( s, r ) && storyUnread( back, r ) == storyUnread( s, r );
            s = back;
            const int r = roll( rivalCount() );
            readAll += storyUnread( s, r ) ? 1 : 0;
            storyMarkRead( s, r );
            kept = kept && !storyUnread( s, r ) && storyTold( s, r ) == told[static_cast<size_t>( r )];
        }
        if ( std::all_of( told.begin(), told.end(), []( int t ) { return t >= StorySteps; } ) ) finished = events + 1;
    }
    log.check( inOrder, "chapters are told one after the other, none skipped, none twice" );
    log.check( hostIn && fair, "the host is one of the field, and never somebody who is through while others are not" );
    log.check( kept && readAll > 0, "the settings file keeps every story, also in the middle" );
    log.check( finished > 0, "all sixteen stories are told to the end (after %d tournaments and matches)", finished );

    // A torn or edited file gives no nonsense.
    SettingsS   odd;
    const char *id = rival( 0 ).m_id.c_str();
    bool        calm = true;
    for ( float v :
          { -3.0f, 77.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 2.7f } )
    {
        for ( const char *k : { "", "met:", "won:", "read:" } ) odd.m_stats[std::string( "story:" ) + k + id] = v;
        calm = calm && storyTold( odd, 0 ) >= 0 && storyTold( odd, 0 ) <= StorySteps &&
               storyAhead( odd, 0 ) <= storyMet( odd, 0 ) && !storyGreeting( odd, 0 ).empty();
        storyTell( odd, 0, true );
        calm = calm && storyTold( odd, 0 ) >= 1 && storyTold( odd, 0 ) <= StorySteps;
    }
    calm = calm && storyTold( odd, -1 ) == 0 && storyTell( odd, 99, true ) == -1 && storyGreeting( odd, -1 ).empty() &&
           storyHost( odd, {}, 1 ) == -1;
    log.check( calm, "nonsense in the settings does no harm" );
}

/** @brief The lines around a round say what happened. */
void lineChecks( SimLog &log )
{
    const LangE before = language();
    SettingsS   s;
    bool        greet = true, after = true, stand = true, tour = true;
    int         longest = 0;
    for ( LangE lang : { LangE::DE, LangE::EN } )
    {
        setLanguage( lang );
        for ( int r = 0; r < rivalCount(); ++r )
        {
            // The first meeting has its own greeting, later two take turns.
            SettingsS             one;
            std::set<std::string> hello;
            for ( int k = 0; k < 5; ++k ) hello.insert( storyGreeting( one, r ) ), storyTell( one, r, false );
            greet = greet && hello.size() == static_cast<size_t>( StoryGreetings );
            for ( int margin = -20; margin <= 20; ++margin )
                for ( int birdies : { 0, 1, 2, 5, 13 } )
                    for ( bool cup : { false, true } )
                    {
                        StoryRoundS f;
                        f.m_margin = margin, f.m_birdies = birdies, f.m_cup = cup && margin >= 0;
                        const std::string t = storyAfter( r, f );
                        longest = std::max( longest, static_cast<int>( t.size() ) );
                        after = after && !t.empty() && !has( t, "{" ) && missingGlyph( t ) == 0 &&
                                has( t, storyBirdies( std::max( 1, birdies ) ).c_str() ) == ( birdies > 0 ) &&
                                ( f.m_cup || margin == 0 || has( t, storyStrokes( std::abs( margin ) ).c_str() ) );
                    }
            StoryRoundS m;
            m.m_match = true, m.m_margin = 3, m.m_result = "3 & 2";
            after = after && has( storyAfter( r, m ), "3 & 2" );
        }
        after = after && storyStrokes( 1 ) == L( "um einen Schlag", "by one stroke" ) &&
                storyStrokes( 3 ) == L( "um drei Schläge", "by three strokes" ) &&
                storyStrokes( 14 ) == L( "um 14 Schläge", "by 14 strokes" ) &&
                storyBirdies( 2 ) == L( "zwei Birdies", "two birdies" );
        // How it stands: a line exactly on the holes that can end the match.
        for ( int total : { 3, 9, 18 } )
            for ( int left = 1; left <= total; ++left )
                for ( int up = -total; up <= total; ++up )
                {
                    MatchS m;
                    m.m_total = total, m.m_played = total - left, m.m_up = up;
                    if ( std::abs( up ) > m.m_played || matchDecided( m ) ) continue;
                    bool ends = false;
                    for ( int v : { -1, 0, 1 } )
                    {
                        MatchS n = m;
                        ++n.m_played, n.m_up += v;
                        ends = ends || matchDecided( n );
                    }
                    const std::string t = storyStandMatch( up, left, 7 );
                    stand = stand && ends == !t.empty() && missingGlyph( t ) == 0 &&
                            ( up >= 0 || t.empty() || has( t, rivalName( 7 ) ) );
                }
        for ( int gap = -6; gap <= 6; ++gap )
            for ( int behind = 0; behind <= 6; ++behind )
            {
                if ( gap < 0 && behind < -gap )
                    continue;   // somebody ahead of the player: the leader is at least as far
                const std::string t = storyStandTour( behind == 0 ? 1 : 4, gap, 15, behind );
                tour = tour && has( t, rivalName( 15 ) ) && t.back() == '.' && missingGlyph( t ) == 0 &&
                       !has( t, "  " ) && !has( t, ".." );
            }
    }
    setLanguage( before );
    log.check( greet, "a first greeting, then two that take turns" );
    log.check( after, "the line after a round names the margin and the birdies, in words (longest %d)", longest );
    log.check( stand, "the state of a match is told exactly on the holes that can end it" );
    log.check( tour, "the state of a tournament names the closest rival" );
}

/** @return a tournament over three holes with made-up cards: the field level, the player better by `ahead` in all */
TournamentS sampleTournament( int ahead )
{
    TournamentS t;
    t.m_holes = { 0, 1, 2 };
    t.m_field = pickField( 1, 5, 9 );
    t.m_playerName = "Du";
    for ( size_t i = 0; i < t.m_field.size(); ++i )
    {
        std::vector<int> v;
        for ( int k = 0; k < 3; ++k ) v.push_back( t.parAt( k ) + ( k == 0 ? static_cast<int>( i ) : 0 ) );
        t.m_fieldStrokes.push_back( v );
    }
    for ( int k = 0; k < 3; ++k ) t.m_player.push_back( t.parAt( k ) - ( k == 2 ? ahead : 0 ) );
    return t;
}

/** @brief What a competition sets off: lines, chapters, stickers, the scarf; nothing in a demo. */
void eventChecks( SimLog &log )
{
    SettingsS s;
    achievementsBind( &s );
    TournamentS t = sampleTournament( 1 );
    RoundS      round;
    round.m_course = 0, round.m_players = 1, round.m_holes = t.m_holes;
    for ( int v : t.m_player )
    {
        HoleScoreS h;
        h.m_strokes = v;
        round.m_card[0].push_back( h );
    }
    EventResultS res;
    res.m_board = leaderboard( t, 3 );
    storyEventStart( s, t.m_field, 5 );
    storyTournamentOver( t, round, s, false, res );
    log.check( !res.m_says.empty() && res.m_sayer >= 0 && s.m_stats.empty() && !storyNews(),
               "a demo hears the line, but nothing is counted" );
    storyEventStart( s, t.m_field, 5 );
    storyTournamentOver( t, round, s, true, res );
    int told = 0;
    for ( int r = 0; r < rivalCount(); ++r ) told += storyTold( s, r );
    const int news = storyNews() ? storyTakeNews() : -1;
    log.check(
        ( told == 1 || told == 2 ) && news == res.m_sayer && storyTold( s, news ) == 1 && !storyNews() &&
            has( res.m_says, storyText( 0 ).m_id ) == false,
        "a tournament tells the host's chapter (and the one of whoever watched: %d in all), the page opens on the host",
        told );
    log.check( stickerFound( "moment:tour_story" ) && stickerFound( "moment:tour_last_green" ) &&
                   stickerFound( "moment:tour_applause" ) && !stickerFound( "moment:tour_friend" ),
               "... and finds the stickers that belong to it" );
    // A match turned round, to the last hole; then a whole story.
    MatchS m;
    m.m_total = 5;
    const int hisHoles[5] = { 3, 3, 5, 5, 5 };
    for ( int h : hisHoles ) matchAddHole( m, 4, h );
    const int who = rivalIndex( "kalle" );
    storyEventStart( s, { who }, 1 );
    for ( int k = 0; k < StorySteps; ++k ) storyMatchOver( m, who, round, s, true, res );
    log.check( storyTold( s, who ) == StorySteps && stickerFound( "moment:tour_comeback" ) &&
                   stickerFound( "moment:tour_distance" ) && stickerFound( "moment:tour_friend" ),
               "a match won from two down on the last hole, and a story to its end" );
    const int page = stickerPageIndex( "page:tour" );
    log.check( page >= 0 && stickerPage( page ).m_stickers.size() == 8 && stickerPage( page ).m_extra &&
                   !stickerPageComplete( page ) && !albumRewardEarned( REWARD_TOUR_SCARF ),
               "the page On the tour: eight stickers, an extra page, not full yet (%d)", stickerPageFound( page ) );
    for ( int r = 0; r < rivalCount(); ++r ) storyMatchOver( m, r, round, s, true, res );
    log.check( stickerPageComplete( page ) && albumRewardEarned( REWARD_TOUR_SCARF ) &&
                   static_cast<int>( REWARD_TOUR_SCARF ) == 18 && albumReward( REWARD_TOUR_SCARF ).m_nameDe[0] != '\0',
               "everybody met: the page is full and earns the tour scarf (18)" );
    bool worn = true;
    for ( int c = 0; c < builtinCharacterCount(); ++c )
    {
        int at = -1;
        for ( int o = 0; o < outfitCount( c ); ++o )
            if ( outfitReward( c, o ) == REWARD_TOUR_SCARF ) at = o;
        const CharacterS d = dressed( character( c ), at );
        worn = worn && at >= 0 && ( d.m_figure.m_accessories & ACC_SCARF ) != 0;
    }
    log.check( worn, "every built-in golfer can wear it" );
    // Left in the middle: nothing.
    const std::map<std::string, float> kept = s.m_stats;
    storyEventStart( s, t.m_field, 77 );
    storyEventQuit();
    log.check( s.m_stats == kept && !storyNews(), "a competition left early tells nothing" );
    while ( toastsPending() > 0 ) toastsUpdate( 10.0f );
    achievementsBind( nullptr );
}

}   // namespace

void storySuite( SimLog &log )
{
    textChecks( log );
    orderChecks( log );
    lineChecks( log );
    eventChecks( log );
}

}   // namespace evergreen
