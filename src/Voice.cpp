/**
 * @file Voice.cpp
 * @brief The spoken lines: the catalogue, the queue's rules, the classification of a shot and the game's hooks.
 * @author Rene Weller
 */
#include "Voice.h"

#include "Characters.h"
#include "Lang.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <mutex>
#include <sstream>

namespace evergreen
{

namespace
{

/** @return the catalogue's key */
std::string catKey( int lang, const std::string &who, const std::string &category )
{
    return std::string( lang == 1 ? "en " : "de " ) + who + " " + category;
}

/** @brief The animals the announcer greets when one is found for the first time (the cutest; the others stay quiet). */
const char *VoicedCritters[] = { "squirrel", "hedgehog", "rabbit", "duck", "fox", "deer", "marmot", "owl", "dachshund", "frog", "mole", "sheep" };

/** @brief The voice as the game and the engine share it. */
struct VoiceSystemS
{
    std::mutex m_lock;
    VoiceQueue m_queue{ 20261211u };
    bool       m_started = false;   ///< Audio started it
    bool       m_on = true;         ///< the setting
};

VoiceSystemS g_voice;   ///< the one voice

/** @return the language's index */
int langIndex()
{
    return language() == LangE::EN ? 1 : 0;
}

/**
 * @brief Asks the queue for a line (game thread).
 * @return it was taken
 */
bool say( const std::string &who, const std::string &category, VoicePrioE prio, float delay, float maxWait )
{
    if ( who.empty() || category.empty() ) return false;
    std::lock_guard<std::mutex> lock( g_voice.m_lock );
    if ( !g_voice.m_started || !g_voice.m_on ) return false;
    return g_voice.m_queue.request( who, category, prio, voiceClock(), langIndex(), delay, maxWait );
}

}   // namespace

// ---- VoiceCatalogue ----

int VoiceCatalogue::parse( const std::string &text )
{
    std::istringstream in( text );
    std::string        line;
    int                n = 0;
    while ( std::getline( in, line ) )
    {
        if ( !line.empty() && line.back() == '\r' ) line.pop_back();
        if ( line.empty() || line[0] == '#' ) continue;
        std::istringstream ls( line );
        std::string        lang, who, category;
        int                variants = 0;
        if ( !( ls >> lang >> who >> category >> variants ) || variants <= 0 ) continue;
        if ( lang != "de" && lang != "en" ) continue;
        set( lang == "en" ? 1 : 0, who, category, variants );
        ++n;
    }
    return n;
}

void VoiceCatalogue::set( int lang, const std::string &who, const std::string &category, int variants )
{
    if ( variants > 0 )
        m_count[catKey( lang, who, category )] = variants;
    else
        m_count.erase( catKey( lang, who, category ) );
}

int VoiceCatalogue::variants( int lang, const std::string &who, const std::string &category ) const
{
    const auto it = m_count.find( catKey( lang, who, category ) );
    return it == m_count.end() ? 0 : it->second;
}

// ---- VoiceQueue ----

uint32_t VoiceQueue::rnd()
{
    m_rng ^= m_rng << 13;
    m_rng ^= m_rng >> 17;
    m_rng ^= m_rng << 5;
    return m_rng;
}

bool VoiceQueue::chance( float p )
{
    return static_cast<float>( rnd() % 10000u ) < p * 10000.0f;
}

bool VoiceQueue::request( const std::string &who, const std::string &category, VoicePrioE prio, double now, int lang,
                          float delay, float maxWait )
{
    if ( m_cat.variants( lang, who, category ) <= 0 ) return false;
    // A routine comment right after another one is left out: the caddie does not chatter.
    if ( prio == VoicePrioE::COMMENT && now - m_commentAt < CommentPause ) return false;
    PendingS p{ who, category, prio, now + delay, now + delay + maxWait, lang, ++m_seq };
    // The same speaker and category waiting already: the newer request replaces it.
    for ( PendingS &q : m_pending )
        if ( q.m_who == who && q.m_category == category )
        {
            q = p;
            return true;
        }
    // A reaction or a comment is about the latest moment: an older one of the same speaker makes way.
    if ( prio == VoicePrioE::REACTION || prio == VoicePrioE::COMMENT )
        m_pending.erase( std::remove_if( m_pending.begin(), m_pending.end(), [&]( const PendingS &q ) { return q.m_who == who && q.m_prio == prio; } ),
                         m_pending.end() );
    if ( static_cast<int>( m_pending.size() ) >= MaxPending )
    {
        // Full: the least important, oldest line goes (or the new one, if it matters least).
        auto worst = std::min_element( m_pending.begin(), m_pending.end(), []( const PendingS &a, const PendingS &b )
                                       { return a.m_prio != b.m_prio ? a.m_prio < b.m_prio : a.m_seq < b.m_seq; } );
        if ( worst->m_prio > prio ) return false;
        m_pending.erase( worst );
    }
    if ( prio == VoicePrioE::COMMENT ) m_commentAt = now;
    m_pending.push_back( p );
    return true;
}

int VoiceQueue::pick( int lang, const std::string &who, const std::string &category )
{
    const int n = m_cat.variants( lang, who, category );
    if ( n <= 0 ) return 0;
    if ( n == 1 ) return 1;
    const std::string key = catKey( lang, who, category );
    std::vector<int> &bag = m_bags[key];
    if ( bag.empty() )
    {
        for ( int i = 1; i <= n; ++i ) bag.push_back( i );
        for ( int i = n - 1; i > 0; --i ) std::swap( bag[i], bag[rnd() % static_cast<uint32_t>( i + 1 )] );
        // The new bag does not start with the variant said last.
        if ( bag.back() == m_last[key] ) std::swap( bag.front(), bag.back() );
    }
    const int v = bag.back();
    bag.pop_back();
    m_last[key] = v;
    return v;
}

bool VoiceQueue::next( double now, bool busy, VoiceLineS &out )
{
    // Forget what waited too long (a comment about a shot long gone).
    m_pending.erase( std::remove_if( m_pending.begin(), m_pending.end(), [&]( const PendingS &p ) { return now > p.m_until; } ), m_pending.end() );
    if ( busy || now - m_endedAt < Gap ) return false;
    const PendingS *best = nullptr;
    for ( const PendingS &p : m_pending )
    {
        if ( now < p.m_from ) continue;
        if ( !best || p.m_prio > best->m_prio || ( p.m_prio == best->m_prio && p.m_seq < best->m_seq ) ) best = &p;
    }
    if ( !best ) return false;
    out.m_who = best->m_who;
    out.m_category = best->m_category;
    out.m_lang = best->m_lang;
    out.m_prio = best->m_prio;
    out.m_variant = pick( best->m_lang, best->m_who, best->m_category );
    m_pending.erase( m_pending.begin() + ( best - m_pending.data() ) );
    m_endedAt = 1e18;   // busy until finished() says otherwise
    return out.m_variant > 0;
}

// ---- the classification ----

void voiceClassify( const VoiceShotS &s, VoiceQueue &q, std::string &caller, VoicePrioE &callerPrio, std::string &golfer )
{
    caller.clear();
    golfer.clear();
    callerPrio = VoicePrioE::COMMENT;
    switch ( s.m_outcome )
    {
    case OutcomeE::HOLED:
    {
        callerPrio = VoicePrioE::RESULT;
        const int d = s.m_strokes - s.m_par;
        if ( s.m_gimme )
        {
            caller = "result_gimme", golfer = "thanks";
            return;
        }
        if ( s.m_strokes == 1 )
        {
            caller = "result_ace", golfer = "joy";
            return;
        }
        // A chip-in or a long putt is the moment of a par or worse; under par the score itself is.
        const bool special = s.m_chipIn || s.m_holedPutt >= 8.0f;
        if ( special && d >= 0 )
            caller = s.m_chipIn ? "shot_chipin" : "shot_longputt";
        else
            caller = d <= -3 ? "result_albatross" : d == -2 ? "result_eagle" : d == -1 ? "result_birdie" : d == 0 ? "result_par" : d == 1 ? "result_bogey"
                     : d == 2 ? "result_double" : "result_worse";
        golfer = d < 0 || special ? "joy" : d == 0 ? "nice" : "";
        return;
    }
    case OutcomeE::WATER: caller = "shot_water", golfer = "oops"; return;
    case OutcomeE::OB: caller = "shot_ob", golfer = "oops"; return;
    case OutcomeE::PICKUP: return;
    default: break;
    }
    // At rest: as Game::shotEnded()'s banners and the golfer's reaction.
    const bool onGreen = s.m_lie == SurfaceE::PUTTING_GREEN;
    if ( s.m_putt )
    {
        if ( s.m_toPin < 0.6f ) golfer = "oops";   // "So close!" (a lip-out has its own comment)
        return;
    }
    if ( onGreen )
    {
        if ( s.m_toPin < 2.0f )
            caller = "shot_close", golfer = "joy";
        else
        {
            if ( q.chance( 0.7f ) ) caller = "shot_green";
            if ( q.chance( 0.5f ) ) golfer = "nice";
        }
    }
    else if ( ( s.m_lie == SurfaceE::FAIRWAY || s.m_lie == SurfaceE::FRINGE ) && s.m_strokes == 1 )
    {
        if ( q.chance( 0.6f ) ) caller = "shot_fairway";
        if ( q.chance( 0.4f ) ) golfer = "nice";
    }
    else if ( s.m_lie == SurfaceE::BUNKER )
    {
        if ( q.chance( 0.8f ) ) caller = "shot_bunker";
        golfer = "oops";
    }
    else if ( s.m_lie == SurfaceE::ROUGH || s.m_lie == SurfaceE::FOREST )
    {
        if ( q.chance( 0.5f ) ) caller = "shot_rough";
        if ( q.chance( 0.5f ) ) golfer = "oops";
    }
}

const char *voiceRoundCategory( int relative, int holes )
{
    const float per = holes > 0 ? static_cast<float>( relative ) / static_cast<float>( holes ) : 0.0f;
    if ( relative < 0 ) return "round_under";
    if ( relative == 0 ) return "round_even";
    if ( per < 1.5f ) return "round_over";
    return "round_long";
}

std::string voiceFile( const VoiceLineS &line )
{
    return std::string( "voice/" ) + ( line.m_lang == 1 ? "en/" : "de/" ) + line.m_who + "/" + line.m_category + "_" + std::to_string( line.m_variant ) + ".ogg";
}

std::vector<std::pair<std::string, std::string>> voiceKeysUsed()
{
    std::vector<std::pair<std::string, std::string>> k;
    const char *announcer[] = { "welcome", "result_ace", "result_albatross", "result_eagle", "result_birdie", "result_par", "result_bogey",
                                "result_double", "result_worse", "result_gimme", "shot_perfect", "shot_fairway", "shot_green", "shot_close",
                                "shot_bunker", "shot_water", "shot_rough", "shot_lipout", "shot_longputt", "shot_chipin", "shot_ob",
                                "round_under", "round_even", "round_over", "round_long" };
    for ( const char *c : announcer ) k.emplace_back( "announcer", c );
    for ( int hole = 1; hole <= 18; ++hole )
        for ( int par = 3; par <= 5; ++par )
        {
            char cat[32];
            std::snprintf( cat, sizeof( cat ), "hole_%02d_par%d", hole, par );
            k.emplace_back( "announcer", cat );
        }
    for ( const char *c : VoicedCritters ) k.emplace_back( "announcer", std::string( "critter_" ) + c );
    for ( int i = 0; i < characterCount(); ++i )
        for ( const char *c : { "joy", "nice", "oops", "thanks" } ) k.emplace_back( character( i ).m_id, c );
    return k;
}

// ---- the engine's side ----

double voiceClock()
{
    static const auto t0 = std::chrono::steady_clock::now();
    return std::chrono::duration<double>( std::chrono::steady_clock::now() - t0 ).count();
}

int voiceStart( const std::string &listText )
{
    VoiceCatalogue c;
    const int      n = c.parse( listText );
    std::lock_guard<std::mutex> lock( g_voice.m_lock );
    g_voice.m_queue.setCatalogue( c );
    g_voice.m_queue.clear();
    g_voice.m_started = true;
    return n;
}

void voiceStop()
{
    std::lock_guard<std::mutex> lock( g_voice.m_lock );
    g_voice.m_started = false;
    g_voice.m_queue.clear();
}

void voiceEnable( bool on )
{
    std::lock_guard<std::mutex> lock( g_voice.m_lock );
    g_voice.m_on = on;
    if ( !on ) g_voice.m_queue.clear();
}

bool voiceActive()
{
    std::lock_guard<std::mutex> lock( g_voice.m_lock );
    return g_voice.m_started && g_voice.m_on && g_voice.m_queue.catalogue().size() > 0;
}

bool voiceNext( bool busy, VoiceLineS &out )
{
    std::lock_guard<std::mutex> lock( g_voice.m_lock );
    if ( !g_voice.m_started || !g_voice.m_on ) return false;
    return g_voice.m_queue.next( voiceClock(), busy, out );
}

void voiceFinished()
{
    std::lock_guard<std::mutex> lock( g_voice.m_lock );
    g_voice.m_queue.finished( voiceClock() );
}

// ---- the hooks ----

void voiceWelcome()
{
    say( "announcer", "welcome", VoicePrioE::RESULT, 1.5f, 4.0f );
}

void voiceHole( int number, int par )
{
    char cat[32];
    std::snprintf( cat, sizeof( cat ), "hole_%02d_par%d", number, par );
    // After the hole's little chime; the flyover lasts several seconds.
    say( "announcer", cat, VoicePrioE::CALL, 0.9f, 3.0f );
}

void voicePerfect( const std::string &golfer )
{
    (void)golfer;
    say( "announcer", "shot_perfect", VoicePrioE::COMMENT, 0.35f, 1.2f );
}

void voiceLipOut()
{
    say( "announcer", "shot_lipout", VoicePrioE::RESULT, 0.3f, 2.0f );
}

void voiceShotEnded( const VoiceShotS &s )
{
    std::string caller, golfer;
    VoicePrioE  prio = VoicePrioE::COMMENT;
    {
        std::lock_guard<std::mutex> lock( g_voice.m_lock );
        if ( !g_voice.m_started || !g_voice.m_on ) return;
        voiceClassify( s, g_voice.m_queue, caller, prio, golfer );
    }
    // The golfer first and at once (a reaction), the announcer a moment later (after the cup's rattle and the jingle's
    // first notes).
    if ( !golfer.empty() ) say( s.m_golfer, golfer, VoicePrioE::REACTION, 0.15f, 0.8f );
    if ( !caller.empty() ) say( "announcer", caller, prio, s.m_outcome == OutcomeE::HOLED ? 1.6f : 0.4f, prio == VoicePrioE::COMMENT ? 2.0f : 3.5f );
}

void voiceRoundEnd( int relative, int holes )
{
    // After the round's fanfare (7.7 s, its last second fading).
    say( "announcer", voiceRoundCategory( relative, holes ), VoicePrioE::RESULT, 6.8f, 6.0f );
}

void voiceCritter( const std::string &kind )
{
    if ( std::none_of( std::begin( VoicedCritters ), std::end( VoicedCritters ), [&]( const char *c ) { return kind == c; } ) ) return;
    say( "announcer", "critter_" + kind, VoicePrioE::RESULT, 0.2f, 4.0f );
}

// ---- the self test ----

int voiceSelfTest( std::string &report )
{
    int         broken = 0;
    char        buf[256];
    auto        note = [&]( bool ok, const char *what )
    {
        std::snprintf( buf, sizeof( buf ), "  %s %s\n", ok ? "ok  " : "FAIL", what );
        report += buf;
        broken += ok ? 0 : 1;
    };
    VoiceCatalogue c;
    c.parse( "# test\nde announcer result_birdie 3\nen announcer result_birdie 3\nde announcer hole_07_par3 1\n"
             "de announcer shot_green 3\nde announcer shot_fairway 3\nde mats joy 3\nde mats oops 3\nde announcer shot_water 3\n"
             "xx announcer junk 3\nde announcer broken\n" );
    note( c.size() == 8, "the list is read, bad lines skipped" );
    note( c.variants( 0, "announcer", "result_birdie" ) == 3 && c.variants( 1, "announcer", "result_birdie" ) == 3 &&
              c.variants( 1, "announcer", "hole_07_par3" ) == 0,
          "variants per language" );
    VoiceQueue q( 7u );
    q.setCatalogue( c );
    VoiceLineS l;
    double     t = 0.0;
    // Variants never repeat back to back.
    int  last = 0, repeats = 0, seen[4] = { 0, 0, 0, 0 };
    for ( int i = 0; i < 60; ++i )
    {
        q.request( "announcer", "result_birdie", VoicePrioE::RESULT, t, 0 );
        if ( q.next( t, false, l ) )
        {
            repeats += l.m_variant == last ? 1 : 0;
            last = l.m_variant;
            ++seen[std::clamp( l.m_variant, 0, 3 )];
            q.finished( t + 1.0 );
        }
        t += 2.0;
    }
    note( repeats == 0 && seen[1] == 20 && seen[2] == 20 && seen[3] == 20, "60 birdies: no variant twice in a row, each 20 times" );
    // A missing line is silent.
    note(!q.request( "announcer", "no_such_line", VoicePrioE::RESULT, t, 0 ), "a line without a file is turned down" );
    note( !q.request( "ole", "joy", VoicePrioE::REACTION, t, 0 ), "a golfer without files is silent" );
    // Never over itself: while busy nothing starts; after it ends a gap.
    t += 10.0;
    q.request( "announcer", "hole_07_par3", VoicePrioE::CALL, t, 0 );
    q.request( "mats", "joy", VoicePrioE::REACTION, t, 0, 0.0f, 0.8f );
    bool a = q.next( t, false, l ) && l.m_who == "mats";
    note( a, "the reaction goes first" );
    VoiceLineS l2;
    note( !q.next( t + 0.5, true, l2 ), "nothing starts while a line plays" );
    q.finished( t + 0.6 );
    note( !q.next( t + 0.7, false, l2 ), "a short gap after a line" );
    note( q.next( t + 0.9, false, l2 ) && l2.m_category == "hole_07_par3", "then the hole's call" );
    q.finished( t + 2.0 );
    // A stale line is forgotten.
    t += 10.0;
    q.request( "announcer", "shot_water", VoicePrioE::COMMENT, t, 0, 0.0f, 1.0f );
    note( !q.next( t + 0.2, true, l2 ) && !q.next( t + 1.5, false, l2 ), "a comment that waited too long is dropped" );
    // Routine comments do not pile up.
    t += 10.0;
    const bool first = q.request( "announcer", "shot_green", VoicePrioE::COMMENT, t, 0 );
    const bool second = q.request( "announcer", "shot_fairway", VoicePrioE::COMMENT, t + 1.0, 0 );
    note( first && !second, "a second comment within 5 s is left out" );
    q.next( t + 0.1, false, l2 );
    q.finished( t + 1.5 );
    // Priority: a result before a comment asked for earlier.
    t += 20.0;
    q.request( "announcer", "shot_green", VoicePrioE::COMMENT, t, 0, 0.0f, 5.0f );
    q.request( "announcer", "result_birdie", VoicePrioE::RESULT, t + 0.01, 0, 0.0f, 5.0f );
    q.request( "announcer", "hole_07_par3", VoicePrioE::CALL, t + 0.02, 0, 0.0f, 5.0f );
    note( q.next( t + 0.1, false, l2 ) && l2.m_category == "hole_07_par3", "the call first" );
    q.finished( t + 1.0 );
    note( q.next( t + 1.3, false, l2 ) && l2.m_category == "result_birdie", "then the result" );
    q.finished( t + 2.0 );
    note( q.next( t + 2.3, false, l2 ) && l2.m_category == "shot_green", "then the comment" );
    q.finished( t + 3.0 );
    // The queue is bounded.
    t += 20.0;
    for ( int i = 0; i < 10; ++i ) q.request( "announcer", i % 2 ? "hole_07_par3" : "result_birdie", VoicePrioE::CALL, t, 0, 0.0f, 30.0f );
    q.request( "mats", "oops", VoicePrioE::REACTION, t, 0 );
    q.request( "mats", "joy", VoicePrioE::REACTION, t, 0 );
    note( q.pending() <= VoiceQueue::MaxPending, "at most four lines wait" );
    q.clear();
    // The classification: the same outcomes as the banners.
    VoiceQueue  cq( 3u );
    std::string caller, golfer;
    VoicePrioE  prio;
    VoiceShotS  s;
    s.m_outcome = OutcomeE::HOLED, s.m_strokes = 3, s.m_par = 4;
    voiceClassify( s, cq, caller, prio, golfer );
    note( caller == "result_birdie" && golfer == "joy" && prio == VoicePrioE::RESULT, "a birdie" );
    s.m_strokes = 1, s.m_par = 3;
    voiceClassify( s, cq, caller, prio, golfer );
    note( caller == "result_ace", "a hole in one" );
    s.m_strokes = 6, s.m_par = 4;
    voiceClassify( s, cq, caller, prio, golfer );
    note( caller == "result_double" && golfer.empty(), "a double bogey: kind words, no cheer" );
    s.m_strokes = 4, s.m_par = 4, s.m_chipIn = true;
    voiceClassify( s, cq, caller, prio, golfer );
    note( caller == "shot_chipin" && golfer == "joy", "a chip-in for par" );
    s.m_chipIn = false, s.m_holedPutt = 12.0f, s.m_strokes = 5;
    voiceClassify( s, cq, caller, prio, golfer );
    note( caller == "shot_longputt", "a long putt for bogey" );
    s = VoiceShotS();
    s.m_outcome = OutcomeE::WATER;
    voiceClassify( s, cq, caller, prio, golfer );
    note( caller == "shot_water" && golfer == "oops", "water" );
    s.m_outcome = OutcomeE::REST, s.m_lie = SurfaceE::PUTTING_GREEN, s.m_toPin = 1.2f, s.m_strokes = 2;
    voiceClassify( s, cq, caller, prio, golfer );
    note( caller == "shot_close" && golfer == "joy", "close to the pin" );
    int bunkers = 0;
    for ( int i = 0; i < 100; ++i )
    {
        s.m_lie = SurfaceE::BUNKER;
        voiceClassify( s, cq, caller, prio, golfer );
        bunkers += caller == "shot_bunker" ? 1 : 0;
    }
    note( bunkers > 60 && bunkers < 97, "bunker comments now and then, not always" );
    s.m_putt = true, s.m_lie = SurfaceE::PUTTING_GREEN, s.m_toPin = 3.0f;
    voiceClassify( s, cq, caller, prio, golfer );
    note( caller.empty() && golfer.empty(), "a missed putt: quiet" );
    note( std::string( voiceRoundCategory( -2, 9 ) ) == "round_under" && std::string( voiceRoundCategory( 0, 9 ) ) == "round_even" &&
              std::string( voiceRoundCategory( 9, 9 ) ) == "round_over" && std::string( voiceRoundCategory( 20, 9 ) ) == "round_long",
          "round verdicts as the scorecard's" );
    VoiceLineS f{ "mats", "joy", 2, 1, VoicePrioE::REACTION };
    note( voiceFile( f ) == "voice/en/mats/joy_2.ogg", "file names" );
    return broken;
}

}   // namespace evergreen
