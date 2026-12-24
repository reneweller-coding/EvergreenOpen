/**
 * @file Friends.cpp
 * @brief Friendship with the companions: points, hearts and which trick each heart brings (Friends.h).
 * @author Rene Weller
 */
#include "Friends.h"

#include "Characters.h"
#include "Companion.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @brief Points for one to five hearts: the first after one round's start, the fifth after a dozen rounds. */
constexpr int Needs[FriendHearts + 1] = { 0, 4, 14, 32, 60, 100 };
constexpr int StartMost =
    60;   ///< the most the holes from before give: four hearts, one is always left to win together

const FriendTrickS Tricks[][FriendHearts] = {
    // dachshund
    { { TrickE::PAW, "Pfote geben", "Shake a paw", "Setzt sich und reicht dir die Pfote.",
        "Sits down and gives you its paw." },
      { TrickE::BEG, "Männchen", "Sit up", "Macht sich ganz lang und hoch.", "Makes itself very long and tall." },
      { TrickE::ROLL, "Rolle", "Roll over", "Einmal herum und wieder zurück.", "Once over and back again." },
      { TrickE::BRING, "Blume bringen", "Bring a flower", "Legt dir ein Gänseblümchen hin.",
        "Lays a daisy at your feet." },
      { TrickE::DANCE, "Dackeltanz", "Dachshund dance", "Auf zwei Beinen, nach einem Birdie.",
        "On two legs, after a birdie." } },
    // badger
    { { TrickE::GREET, "Schnuppergruß", "Sniffing hello", "Beschnuppert dich und stupst dich an.",
        "Sniffs at you and gives you a nudge." },
      { TrickE::DIG, "Buddeln", "Dig", "Gräbt, dass die Krümel fliegen.", "Digs until the crumbs fly." },
      { TrickE::BELLY, "Bauch kraulen", "Belly rub", "Legt sich auf den Rücken.", "Lies down on its back." },
      { TrickE::BRING, "Blume bringen", "Bring a flower", "Legt dir ein Gänseblümchen hin.",
        "Lays a daisy at your feet." },
      { TrickE::DANCE, "Dachstanz", "Badger dance", "Wiegt sich nach einem Birdie.", "Sways after a birdie." } },
    // fox cub
    { { TrickE::PAW, "Pfote geben", "Shake a paw", "Setzt sich und reicht dir die Pfote.",
        "Sits down and gives you its paw." },
      { TrickE::CHASE, "Schwanz fangen", "Chase its tail", "Rundherum, bis ihm schwindlig ist.",
        "Round and round until it is dizzy." },
      { TrickE::POUNCE, "Mäusesprung", "Mouse leap", "Duckt sich, springt und landet auf der Nase.",
        "Crouches, leaps and lands nose first." },
      { TrickE::BRING, "Blume bringen", "Bring a flower", "Legt dir ein Gänseblümchen hin.",
        "Lays a daisy at your feet." },
      { TrickE::DANCE, "Fuchstanz", "Fox dance", "Dreht sich nach einem Birdie.", "Twirls after a birdie." } },
    // hedgehog
    { { TrickE::GREET, "Nasenstups", "Nose nudge", "Reckt die Nase und stupst dich an.",
        "Stretches its nose and nudges you." },
      { TrickE::BALL, "Kuckuck", "Peekaboo", "Rollt sich ein und lugt heraus.", "Curls up and peeks out." },
      { TrickE::TUMBLE, "Purzelbaum", "Somersault", "Einmal vor und einmal zurück.", "Once forward and once back." },
      { TrickE::BRING, "Blatt bringen", "Bring a leaf", "Legt dir sein schönstes Blatt hin.",
        "Lays its finest leaf at your feet." },
      { TrickE::DANCE, "Igelpirouette", "Pirouette", "Dreht sich nach einem Birdie.", "Spins after a birdie." } },
    // duck
    { { TrickE::WAVE, "Winken", "Wave", "Winkt dir mit einem Flügel.", "Waves at you with a wing." },
      { TrickE::BOW, "Verbeugung", "Bow", "Verneigt sich tief.", "Bows deeply." },
      { TrickE::FLUTTER, "Flatterhüpfer", "Flutter up", "Flattert hoch und schwebt herunter.",
        "Flutters up and floats down." },
      { TrickE::BRING, "Blume bringen", "Bring a flower", "Legt dir ein Gänseblümchen hin.",
        "Lays a daisy at your feet." },
      { TrickE::WADDLE, "Watscheltanz", "Waddle dance", "Links, rechts, nach einem Birdie.",
        "Left, right, after a birdie." } },
    // lamb
    { { TrickE::RUB, "Köpfchen geben", "Rub its head", "Reibt den Kopf an dir.", "Rubs its head on you." },
      { TrickE::BUCK, "Bocksprung", "Buck", "Schlägt hinten aus vor Freude.", "Kicks its heels for joy." },
      { TrickE::TWIST, "Drehsprung", "Spin jump", "Springt und dreht sich dabei.", "Jumps and turns in the air." },
      { TrickE::BRING, "Blume bringen", "Bring a flower", "Legt dir ein Gänseblümchen hin.",
        "Lays a daisy at your feet." },
      { TrickE::RING, "Reigen", "Ring dance", "Tänzelt im Kreis nach einem Birdie.",
        "Prances round after a birdie." } },
};
static_assert( sizeof( Tricks ) / sizeof( Tricks[0] ) == static_cast<size_t>( CompanionE::COUNT ),
               "a row of tricks per companion" );

/** @return the settings' key of a companion */
std::string key( const char *what, int companion )
{
    return std::string( "friend:" ) + what + companionInfo( companion ).m_id;
}

/** @brief Adds a point. @return the heart just won, 0 none */
int add( SettingsS &s, int companion )
{
    const int before = friendHearts( s, companion );
    s.count( key( "", companion ) );
    const int now = friendHearts( s, companion );
    return now > before ? now : 0;
}

/** @return a statistic (0: none) */
float statOf( const SettingsS &s, const std::string &k )
{
    const auto it = s.m_stats.find( k );
    return it == s.m_stats.end() || !std::isfinite( it->second ) ? 0.0f : it->second;
}

}   // namespace

const FriendTrickS &friendTrick( int companion, int heart )
{
    return Tricks[std::clamp( companion, 0, companionCount() - 1 )][std::clamp( heart, 0, FriendHearts - 1 )];
}

int friendPoints( const SettingsS &s, int companion )
{
    if ( companion < 0 || companion >= companionCount() ) return 0;
    return static_cast<int>( std::clamp( statOf( s, key( "", companion ) ), 0.0f, 1e6f ) );
}

int friendNeeds( int hearts )
{
    return Needs[std::clamp( hearts, 0, FriendHearts )];
}

int friendHeartsOf( int points )
{
    int h = 0;
    while ( h < FriendHearts && points >= Needs[h + 1] ) ++h;
    return h;
}

float friendProgress( const SettingsS &s, int companion )
{
    const int p = friendPoints( s, companion ), h = friendHeartsOf( p );
    if ( h >= FriendHearts ) return 1.0f;
    return static_cast<float>( p - Needs[h] ) / static_cast<float>( Needs[h + 1] - Needs[h] );
}

int friendHole( SettingsS &s, int companion )
{
    if ( companion < 0 || companion >= companionCount() ) return 0;
    s.m_stats.erase( key( "petted:", companion ) );
    return add( s, companion );
}

int friendPet( SettingsS &s, int companion )
{
    if ( companion < 0 || companion >= companionCount() ) return 0;
    float &petted = s.m_stats[key( "petted:", companion )];
    if ( petted > 0.0f ) return 0;
    petted = 1.0f;
    return add( s, companion );
}

void friendStart( SettingsS &s )
{
    float &done = s.m_stats["friend:start"];
    if ( done > 0.0f ) return;
    done = 1.0f;
    const int holes = static_cast<int>( std::clamp( statOf( s, "holes" ), 0.0f, 1e6f ) );
    const int credit = std::min( StartMost, holes / 2 );
    if ( credit <= 0 ) return;
    for ( int c : s.m_playerChar )
    {
        const int who = companionOf( s, character( std::clamp( c, 0, std::max( 0, characterCount() - 1 ) ) ).m_id );
        float    &p = s.m_stats[key( "", who )];
        p = std::max( p, static_cast<float>( credit ) );
    }
}

int friendPick( int hearts, int last, float dice, bool dance )
{
    const int n = std::min( std::clamp( hearts, 0, FriendHearts ), dance ? FriendHearts : FriendHearts - 1 );
    if ( n <= 0 ) return -1;
    if ( n == 1 ) return 0;
    // one ticket each, two for the newest, none for the last one shown
    float sum = 0.0f;
    for ( int i = 0; i < n; ++i ) sum += i == last ? 0.0f : i == n - 1 ? 2.0f : 1.0f;
    float at = std::clamp( dice, 0.0f, 0.9999f ) * sum;
    for ( int i = 0; i < n; ++i )
    {
        const float w = i == last ? 0.0f : i == n - 1 ? 2.0f : 1.0f;
        if ( w > 0.0f && ( at -= w ) < 0.0f ) return i;
    }
    return last == 0 ? 1 : 0;
}

}   // namespace evergreen
