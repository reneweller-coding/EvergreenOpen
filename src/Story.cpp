/**
 * @file Story.cpp
 * @brief The stories' rules (Story.h).
 * @author Rene Weller
 */
#include "Story.h"

#include "Lang.h"
#include "Rivals.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return a counter of the settings as a whole number within 0 .. most (a torn file gives no nonsense) */
int counter( const SettingsS &s, const std::string &key, int most )
{
    const auto it = s.m_stats.find( key );
    if ( it == s.m_stats.end() || !std::isfinite( it->second ) ) return 0;
    return static_cast<int>( std::clamp( it->second, 0.0f, static_cast<float>( most ) ) );
}

/** @return a rival's key: `story:<what><id>` */
std::string keyOf( const char *what, int r )
{
    return std::string( "story:" ) + what + rival( r ).m_id;
}

/** @return the rival exists */
bool known( int r )
{
    return r >= 0 && r < rivalCount();
}

constexpr int MostRounds = 99999;   ///< more rounds are not counted

/** @return a small number in words, a larger one in digits */
std::string numberWord( int n )
{
    static const char *const de[] = { "null",   "einen", "zwei", "drei", "vier", "fünf", "sechs",
                                      "sieben", "acht",  "neun", "zehn", "elf",  "zwölf" };
    static const char *const en[] = { "no",    "one",   "two",  "three", "four",   "five",  "six",
                                      "seven", "eight", "nine", "ten",   "eleven", "twelve" };
    if ( n < 0 || n > 12 ) return std::to_string( n );
    return L( de[n], en[n] );
}

/** @return a text with a mark replaced by its value */
std::string filled( std::string text, const char *mark, const std::string &value )
{
    const std::string m = mark;
    for ( size_t at = text.find( m ); at != std::string::npos; at = text.find( m, at + value.size() ) )
        text.replace( at, m.size(), value );
    return text;
}

}   // namespace

int storyTold( const SettingsS &s, int r )
{
    return known( r ) ? counter( s, keyOf( "", r ), StorySteps ) : 0;
}

int storyMet( const SettingsS &s, int r )
{
    return known( r ) ? counter( s, keyOf( "met:", r ), MostRounds ) : 0;
}

int storyAhead( const SettingsS &s, int r )
{
    return known( r ) ? std::min( counter( s, keyOf( "won:", r ), MostRounds ), storyMet( s, r ) ) : 0;
}

bool storyUnread( const SettingsS &s, int r )
{
    return known( r ) && storyTold( s, r ) > counter( s, keyOf( "read:", r ), StorySteps );
}

int storyUnreadCount( const SettingsS &s )
{
    int n = 0;
    for ( int r = 0; r < rivalCount(); ++r ) n += storyUnread( s, r ) ? 1 : 0;
    return n;
}

void storyMarkRead( SettingsS &s, int r )
{
    if ( known( r ) && storyUnread( s, r ) ) s.m_stats[keyOf( "read:", r )] = static_cast<float>( storyTold( s, r ) );
}

int storyTell( SettingsS &s, int r, bool ahead )
{
    if ( !known( r ) || !storyTextOf( rival( r ).m_id.c_str() ) ) return -1;
    const int met = storyMet( s, r ), won = storyAhead( s, r ), told = storyTold( s, r );
    s.m_stats[keyOf( "met:", r )] = static_cast<float>( std::min( met + 1, MostRounds ) );
    if ( ahead ) s.m_stats[keyOf( "won:", r )] = static_cast<float>( std::min( won + 1, MostRounds ) );
    if ( told >= StorySteps ) return -1;
    s.m_stats[keyOf( "", r )] = static_cast<float>( told + 1 );
    return told;
}

int storyHost( const SettingsS &s, const std::vector<int> &field, unsigned seed )
{
    // Three rounds in five a story that has begun goes on, else a new one begins: the player gets to the end of some
    // stories soon and still meets everybody.
    std::vector<int> begun, fresh, done;
    for ( int r : field )
    {
        if ( !known( r ) ) continue;
        const int told = storyTold( s, r );
        ( told >= StorySteps ? done : told > 0 ? begun : fresh ).push_back( r );
    }
    unsigned h = seed * 2654435761u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 13;
    const bool              goOn = !begun.empty() && ( fresh.empty() || h % 5u < 3u );
    const std::vector<int> &from = goOn ? begun : !fresh.empty() ? fresh : done;
    return from.empty() ? -1 : from[( h / 5u ) % from.size()];
}

int storyFriend( int r )
{
    const RivalStoryS *t = known( r ) ? storyTextOf( rival( r ).m_id.c_str() ) : nullptr;
    return t ? rivalIndex( t->m_friend ) : -1;
}

std::string storyGreeting( const SettingsS &s, int r )
{
    const RivalStoryS *t = known( r ) ? storyTextOf( rival( r ).m_id.c_str() ) : nullptr;
    if ( !t ) return "";
    const int met = storyMet( s, r );
    return t->m_greeting[met == 0 ? 0 : 1 + ( met - 1 ) % ( StoryGreetings - 1 )].text();
}

std::string storyAfter( int r, const StoryRoundS &round )
{
    const RivalStoryS *t = known( r ) ? storyTextOf( rival( r ).m_id.c_str() ) : nullptr;
    if ( !t ) return "";
    const std::string by = storyStrokes( std::max( 1, std::abs( round.m_margin ) ) );
    const bool        up = round.m_margin > 0;
    // In a tournament somebody else may have won it: "besser", not "gewonnen".
    const std::string margin =
        round.m_match
            ? ( up ? L( "Du hast ", "You won " ) : L( "Ich habe ", "I won " ) ) + round.m_result + L( " gewonnen", "" )
            : ( up ? L( "Du warst ", "You beat me by " ) : L( "Ich war ", "I beat you by " ) ) + by +
                  L( " besser", "" );
    std::string text = round.m_cup          ? t->m_cup.text()
                       : round.m_margin > 0 ? t->m_beaten.text()
                       : round.m_margin < 0 ? t->m_better.text()
                                            : t->m_even.text();
    if ( round.m_birdies > 0 ) text += std::string( " " ) + t->m_birdies.text();
    return filled( filled( text, "{m}", margin ), "{b}", storyBirdies( std::max( 1, round.m_birdies ) ) );
}

std::string storyStrokes( int n )
{
    return numberWord( n ) + ( n == 1 ? L( " Schlag", " stroke" ) : L( " Schläge", " strokes" ) );
}

std::string storyBirdies( int n )
{
    return n == 1 ? std::string( L( "ein Birdie", "a birdie" ) ) : numberWord( n ) + L( " Birdies", " birdies" );
}

std::string storyStandMatch( int up, int left, int r )
{
    const std::string who = rivalName( r );
    if ( left < 1 || std::abs( up ) > left || std::abs( up ) + 1 < left ) return "";
    if ( up == 0 )
        return std::string(
            L( "Gleichstand. Dieses Loch entscheidet das Match!", "All square. This hole decides the match!" ) );
    if ( up > 0 )
        return up == left ? L( "Du liegst vorn. Ein geteiltes Loch reicht zum Sieg.",
                               "You're ahead. A halved hole is enough to win." )
                          : L( "Du liegst vorn. Mit diesem Loch gewinnst du das Match.",
                               "You're ahead. Win this hole and the match is yours." );
    if ( left == 1 )
        return who + L( " liegt vorn. Hol dir dieses Loch, dann endet das Match geteilt.",
                        " is ahead. Take this hole and the match ends halved." );
    return who + ( -up == left ? L( " liegt vorn. Hol dir dieses Loch, dann geht es weiter.",
                                    " is ahead. Take this hole and the match goes on." )
                               : L( " liegt vorn. Hol dir dieses Loch, dann ist alles wieder offen.",
                                    " is ahead. Take this hole and it's all open again." ) );
}

std::string storyStandTour( int pos, int gap, int r, int behind )
{
    auto strokes = []( int n )
    {
        return n == 1 ? std::string( L( "einen Schlag", "one stroke" ) )
                      : numberWord( n ) + L( " Schläge", " strokes" );
    };
    const std::string who = known( r ) ? rivalName( r ) : "";
    if ( who.empty() ) return behind == 0 ? L( "Du liegst vorn!", "You're in the lead!" ) : "";
    if ( behind == 0 )
        return gap == 0
                   ? L( "Du liegst vorn, zusammen mit ", "You share the lead with " ) + who + "."
                   : L( "Du liegst vorn, ", "You lead, " ) + strokes( gap ) + L( " vor ", " ahead of " ) + who + ".";
    std::string text = L( "Platz ", "Place " ) + std::to_string( pos );
    if ( gap == 0 )
        text += L( ", gleichauf mit ", ", level with " ) + who;
    else
        text += ", " + strokes( std::abs( gap ) ) +
                ( gap > 0 ? L( " vor ", " ahead of " ) : L( " hinter ", " behind " ) ) + who;
    if ( gap < 0 && -gap == behind ) return text + ".";   // that rival leads
    return text + ( behind == 1
                        ? std::string( L( ". An die Spitze fehlt ein Schlag.", ". The lead is one stroke away." ) )
                        : L( ". An die Spitze fehlen ", ". The lead is " ) + strokes( behind ) + L( ".", " away." ) );
}

}   // namespace evergreen
