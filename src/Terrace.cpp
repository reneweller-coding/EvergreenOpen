/**
 * @file Terrace.cpp
 * @brief The terrace's places and pieces, the player's choice, the acorns worked out from the statistics.
 * @author Rene Weller
 */
#include "Terrace.h"

#include "Companion.h"
#include "Daily.h"
#include "Feasts.h"
#include "Stickers.h"
#include "Xmas.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <set>

namespace evergreen
{

namespace
{

constexpr float HalfTurn = 3.14159265f;

/** @return the yaw from (x, z) towards the terrace's camera */
float toCamera( float x, float z )
{
    return std::atan2( -1.3f - x, -2.6f - z );
}

/** @return the places */
const TerracePlaceS *places()
{
    // The rooms keep clear of the walls, the railing, the posts, the golfers, the chairs, the cat, the notice board and
    // the trophy shelf (Sim_Terrace.cpp checks it).
    // clang-format off
    static const TerracePlaceS list[TerracePlaces] = {
        { "basket", "Vorn auf den Dielen", "On the boards in front", { 1.45f, 0.0f, 3.55f }, toCamera( 1.45f, 3.55f ), 0.6f, {}, 0.0f, 1.05f, 8, TerraceItemE::NONE, { 0.35f, 1.55f, 1.05f }, 0.3f },
        { "board", "Neben der Pinnwand", "Beside the notice board", { 0.9f, 0.0f, 7.0f }, toCamera( 0.9f, 7.0f ), 0.36f, {}, 0.0f, 1.35f, 8, TerraceItemE::BUSH, { -0.15f, 1.6f, 4.75f }, 0.5f },
        { "lawn", "Auf dem Rasen", "On the lawn", { -0.1f, 0.3f, 10.4f }, toCamera( -0.1f, 10.4f ), 0.62f, {}, -0.06f, 1.35f, 8, TerraceItemE::NONE, { -0.75f, 2.2f, 6.55f }, 0.45f },
        { "railtop", "Auf dem Geländer", "On the railing", { -2.2f, 1.03f, 7.55f }, HalfTurn, 0.0f, { 0.56f, 0.0f, 0.13f }, 0.0f, 0.55f, 2, TerraceItemE::FLOWERBOX, { -2.75f, 1.75f, 4.9f }, 0.12f },
        { "table", "Auf dem Tisch", "On the table", { -3.9f, 0.74f, 5.9f }, toCamera( -3.9f, 5.9f ), 0.5f, {}, 0.0f, 0.62f, 8, TerraceItemE::TEA, { -3.35f, 1.7f, 3.7f }, 0.12f },
        { "bench", "Am Geländer", "At the railing", { -3.6f, 0.0f, 7.07f }, HalfTurn, 0.0f, { 0.95f, 0.0f, 0.33f }, 0.0f, 1.97f, 2, TerraceItemE::BENCH, { -3.3f, 2.75f, 3.3f }, 0.6f },
        { "sun", "Sonnenplatz", "The sunny spot", { -6.6f, 0.0f, 6.1f }, toCamera( -6.6f, 6.1f ), 1.15f, {}, 0.0f, 2.2f, 8, TerraceItemE::NONE, { -5.0f, 1.95f, 1.9f }, 0.75f },
        { "corner", "Ecke am Geländer", "The railing's corner", { -8.46f, 0.0f, 6.9f }, toCamera( -8.46f, 6.9f ), 0.5f, {}, 0.0f, 1.6f, 8, TerraceItemE::BUSH, { -6.7f, 1.7f, 4.2f }, 0.55f },
        { "eave", "Unter der Dachkante", "Under the eave", { 2.3f, 2.28f, 2.65f }, toCamera( 2.3f, 2.65f ), 0.3f, {}, -0.78f, 0.0f, 8, TerraceItemE::NONE, { 0.35f, 1.75f, 0.5f }, -0.5f },
        { "veranda", "Unter dem Vordach", "Under the veranda's roof", { 3.05f, 0.0f, 3.3f }, toCamera( 3.05f, 3.3f ), 0.47f, {}, 0.0f, 1.35f, 8, TerraceItemE::NONE, { 0.85f, 1.65f, 1.7f }, 0.45f },
        { "house", "An der Hauswand", "By the house's wall", { 3.6f, 0.0f, 2.6f }, toCamera( 3.6f, 2.6f ), 0.42f, {}, 0.0f, 1.6f, 8, TerraceItemE::BUSH, { 1.55f, 1.65f, 0.85f }, 0.55f },
        { "wall", "Über der Katzenbank", "Over the cat's bench", { 4.1f, 1.87f, 5.68f }, -HalfTurn * 0.5f, 0.0f, { 0.29f, 0.0f, 0.3f }, -0.45f, 0.5f, 1, TerraceItemE::NONE, { 1.35f, 1.85f, 5.85f }, 0.0f },
        { "niche", "Unter dem Pokalregal", "Under the trophy shelf", { 3.55f, 0.0f, 6.75f }, toCamera( 3.55f, 6.75f ), 0.42f, {}, 0.0f, 1.0f, 8, TerraceItemE::NONE, { 2.85f, 1.55f, 4.25f }, 0.4f },
        { "door", "Neben der Tür", "Beside the door", { 3.5f, 0.0f, -3.1f }, -HalfTurn * 0.5f, 0.5f, {}, 0.0f, 1.6f, 8, TerraceItemE::NONE, { 0.75f, 1.65f, -1.9f }, 0.5f },
    };
    // clang-format on
    return list;
}

/** @return the bits of places */
template <typename... T>
constexpr unsigned at( T... p )
{
    return ( ... | ( 1u << static_cast<int>( p ) ) );
}

using P = TerracePlaceE;
constexpr unsigned Pots = at( P::BOARD, P::CORNER, P::HOUSE, P::DOOR );   ///< what grows in a pot
constexpr unsigned Beds = at( P::BASKET, P::SUN, P::CORNER, P::DOOR );    ///< the companions' beds
constexpr int      Dog = static_cast<int>( CompanionE::DACHSHUND ), Badger = static_cast<int>( CompanionE::BADGER ),
                   Fox = static_cast<int>( CompanionE::FOX_CUB ), Hedgehog = static_cast<int>( CompanionE::HEDGEHOG ),
                   Duck = static_cast<int>( CompanionE::DUCK ), Lamb = static_cast<int>( CompanionE::LAMB );

// clang-format off
const TerraceItemS Items[TerraceItems] = {
    { "none", "frei", "free", "Ein bisschen Platz ist auch schön.", "A little room is nice, too.", 0, -1, ~0u },
    { "bench", "Gartenbank", "Garden bench", "Zum Hinsetzen und Zuschauen.", "To sit and watch.", 0, -1, at( P::BENCH ) },
    { "bush", "Buchskugel", "Round bush", "Rund, grün und immer gut gelaunt.", "Round, green and always in a good mood.", 0, -1, Pots | at( P::NICHE ) },
    { "tea", "Teegeschirr", "Tea set", "Der Tee ist noch warm.", "The tea is still warm.", 0, -1, at( P::TABLE ) },
    { "flowerbox", "Blumenkasten", "Flower box", "Blüht zu jeder Jahreszeit anders.", "In flower, different every season.", 0, -1, at( P::RAILTOP ) },
    { "lantern", "Windlicht", "Lantern", "Eine Kerze hinter Glas, für den Abend.", "A candle behind glass, for the evening.", 0, -1,
      Pots | at( P::NICHE, P::VERANDA, P::TABLE, P::BASKET ) },
    { "bed_dachshund", "Dackelkorb", "The dachshund's basket", "Ein Weidenkorb mit kariertem Kissen.", "A wicker basket with a chequered cushion.", 0, Dog, Beds },
    { "golfbag", "Altes Golfbag", "Old golf bag", "Hat schon viele Runden gesehen.", "Has seen many a round.", 0, -1, Pots | at( P::NICHE ) },
    { "walllamp", "Wandlaterne", "Wall lantern", "Leuchtet, wenn es dämmert.", "Glows when dusk falls.", 0, -1, at( P::WALL ) },
    { "hangbasket", "Blumenampel", "Hanging basket", "Ranken und Blüten, sanft im Wind.", "Trailing leaves and flowers in the breeze.", 0, -1, at( P::EAVE ) },
    { "deckchair", "Liegestuhl", "Deck chair", "Mit einem Glas Limonade in Reichweite.", "With a glass of lemonade within reach.", 0, -1, at( P::SUN ) },
    { "birdbath", "Vogeltränke", "Bird bath", "Die Spatzen kommen gern vorbei.", "The sparrows like to drop by.", 0, -1, at( P::LAWN, P::CORNER ) },
    { "rocker", "Schaukelstuhl", "Rocking chair", "Wippt noch ein wenig nach.", "Still rocking a little.", 30, -1, at( P::VERANDA, P::SUN ) },
    { "swingseat", "Hollywoodschaukel", "Swing seat", "Platz für zwei und ein Kissen.", "Room for two and a cushion.", 35, -1, at( P::SUN ) },
    { "strandkorb", "Strandkorb", "Hooded beach chair", "Ein Stück Küste für die Terrasse.", "A piece of the coast for the terrace.", 35, -1, at( P::SUN ) },
    { "parasol", "Sonnenschirm", "Parasol", "Schatten, ein Tischchen und zwei Gläser.", "Shade, a little table and two glasses.", 30, -1, at( P::SUN ) },
    { "hammock", "Hängematte", "Hammock", "Für das Schläfchen nach der Runde.", "For the nap after the round.", 30, -1, at( P::SUN, P::BENCH ) },
    { "barrel", "Fass mit Damebrett", "Barrel and draughts", "Wer ist am Zug?", "Whose turn is it?", 25, -1, at( P::VERANDA, P::NICHE, P::DOOR, P::CORNER ) },
    { "rosebench", "Rosenbank", "Rose bench", "Eine Bank unter einem Rosenbogen.", "A bench under an arch of roses.", 30, -1, at( P::BENCH ) },
    { "sunflowers", "Sonnenblumen", "Sunflowers", "Im Frühling wachsen hier Tulpen.", "In spring, tulips grow here.", 20, -1, Pots },
    { "lemon", "Zitronenbäumchen", "Little lemon tree", "Im Winter trägt es einen warmen Mantel.", "In winter it wears a warm coat.", 25, -1, Pots | at( P::VERANDA ) },
    { "lavender", "Lavendel", "Lavender", "Duftet bis hinüber zum ersten Tee.", "You can smell it from the first tee.", 20, -1, Pots | at( P::NICHE, P::VERANDA ) },
    { "herbs", "Kräuterkiste", "Crate of herbs", "Petersilie, Schnittlauch und Basilikum.", "Parsley, chives and basil.", 20, -1, at( P::RAILTOP, P::NICHE, P::VERANDA ) },
    { "bouquet", "Blumenstrauß", "Bunch of flowers", "Frisch gepflückt, passend zur Jahreszeit.", "Freshly picked, whatever the season.", 20, -1, at( P::TABLE ) },
    { "paperlamp", "Lampions", "Paper lanterns", "Zwei bunte Monde für laue Abende.", "Two bright moons for mild evenings.", 25, -1, at( P::EAVE ) },
    { "fireflies", "Glühwürmchenglas", "Jar of fireflies", "Der Deckel ist immer offen.", "The lid is always open.", 25, -1, at( P::TABLE, P::RAILTOP ) },
    { "firebowl", "Feuerschale", "Fire bowl", "Knistert, sobald es dunkel wird.", "Crackles as soon as it gets dark.", 30, -1, at( P::SUN, P::CORNER ) },
    { "moonlamp", "Mondlampe", "Moon lamp", "Ein kleiner Mond zum Anknipsen.", "A little moon to switch on.", 30, -1, Pots | at( P::VERANDA ) },
    { "bed_badger", "Dachsbau", "The badger's burrow", "Ein Erdhügel mit Moosbett.", "A mound of earth with a bed of moss.", 25, Badger, Beds },
    { "bed_fox", "Fuchszelt", "The fox cub's tent", "Ein kleines Zelt voller Abenteuer.", "A little tent full of adventures.", 25, Fox, Beds },
    { "bed_hedgehog", "Igelhäuschen", "The hedgehog's house", "Ein Holzhäuschen voller Laub.", "A wooden house full of leaves.", 25, Hedgehog, Beds },
    { "bed_duck", "Entennest", "The duck's nest", "Weiches Schilf und Rohrkolben.", "Soft reeds and bulrushes.", 25, Duck, Beds },
    { "bed_lamb", "Heubett", "The lamb's bed of hay", "Duftendes Heu hinter einem Zäunchen.", "Sweet hay behind a little fence.", 25, Lamb, Beds },
    { "gnome", "Gartenzwerg", "Garden gnome", "Übt heimlich seinen Abschlag.", "Secretly practises his tee shot.", 25, -1, Pots | at( P::LAWN, P::NICHE ) },
    { "windchime", "Windspiel", "Wind chime", "Klimpert, wenn der Wind vorbeischaut.", "Tinkles when the wind drops in.", 25, -1, at( P::EAVE ) },
    { "radio", "Altes Radio", "Old wireless", "Spielt am liebsten Walzer.", "Likes waltzes best.", 25, -1, at( P::TABLE ) },
    { "windmill", "Windmühle", "Little windmill", "Ihre Flügel drehen sich immer.", "Its sails are always turning.", 30, -1, at( P::LAWN, P::SUN, P::CORNER ) },
    { "telescope", "Fernrohr", "Telescope", "Für die Fahne am Horizont – und den Mond.", "For the flag on the horizon – and the moon.", 30, -1, at( P::CORNER, P::SUN ) },
    { "cuckoo", "Kuckucksuhr", "Cuckoo clock", "Geht fünf Minuten nach. Immer.", "Runs five minutes slow. Always.", 30, -1, at( P::WALL ) },
    { "picture", "Gemälde", "Painting", "Das erste Loch, in Öl.", "The first hole, in oils.", 20, -1, at( P::WALL ) },
    { "flamingo", "Flamingo", "Flamingo", "Steht auf einem Bein. Auch im Schnee.", "Stands on one leg. In the snow, too.", 20, -1, at( P::LAWN, P::CORNER, P::DOOR ) },
    { "barrow", "Blumenkarre", "Flower barrow", "Eine alte Schubkarre voller Blüten.", "An old wheelbarrow full of flowers.", 25, -1, at( P::LAWN, P::SUN ) },
    { "feeder", "Futterhäuschen", "Feeding house", "Eine Blaumeise ist schon da.", "A blue tit is there already.", 20, -1, at( P::EAVE ) },
    { "pinwheels", "Windrädchen", "Pinwheels", "Drei bunte Räder im Wind.", "Three bright wheels in the wind.", 20, -1, at( P::RAILTOP ) },
    { "cake", "Kirschkuchen", "Cherry cake", "Ein Stück fehlt schon.", "One slice is gone already.", 20, -1, at( P::TABLE ) },
};
// clang-format on

/** @return a counter */
float statOf( const SettingsS &s, const std::string &key )
{
    const auto it = s.m_stats.find( key );
    return it == s.m_stats.end() ? 0.0f : it->second;
}

/** @return a counter as a whole number */
int countOf( const SettingsS &s, const char *key )
{
    return std::max( 0, static_cast<int>( std::lround( statOf( s, key ) ) ) );
}

/** @return how many of the book's stickers were found (an animal on several pages counts once) */
int stickersFound( const SettingsS &s )
{
    std::set<std::string> ids;
    for ( int p = 0; p < stickerPageCount(); ++p )
        for ( const StickerS &k : stickerPage( p ).m_stickers )
            if ( s.m_discovered.count( k.m_id ) > 0 || statOf( s, k.m_id ) > 0.0f ) ids.insert( k.m_id );
    return static_cast<int>( ids.size() );
}

/**
 * @return the acorns of the daily rounds: every day played counts as one hole with its best score, however many tries it took,
 *         those of the weekly cup caught up later too (the bests "daily:<date>", "cup_late:<date>")
 */
int daysAcorns( const SettingsS &s )
{
    std::map<int, int> best;
    for ( const std::string prefix : { "daily:", "cup_late:" } )
        for ( auto it = s.m_best.lower_bound( prefix );
              it != s.m_best.end() && it->first.compare( 0, prefix.size(), prefix ) == 0; ++it )
            if ( const int date = parseDate( it->first.substr( prefix.size() ) ); date > 0 && it->second > 0 )
            {
                int &b = best[date];
                b = b > 0 ? std::min( b, it->second ) : it->second;
            }
    thread_local std::map<int, int> pars;   // a day's hole takes a shuffle to find out
    int                             n = 0;
    for ( const auto &[date, strokes] : best )
    {
        auto p = pars.find( date );
        if ( p == pars.end() ) p = pars.emplace( date, dailyPar( date ) ).first;
        n += terraceHoleAcorns( p->second, strokes, false );
    }
    return n;
}

std::string atKey( int place )
{
    return std::string( "terrace_at:" ) + terracePlace( place ).m_id;
}

std::string turnKey( int place )
{
    return std::string( "terrace_turn:" ) + terracePlace( place ).m_id;
}

std::string mineKey( int place )
{
    return std::string( "terrace_mine:" ) + terracePlace( place ).m_id;
}

constexpr int MineTurn = 1000;   ///< terrace_mine: the piece's number + 1000 for each step turned

std::string ownKey( int item )
{
    return std::string( "terrace_own:" ) + terraceItem( item ).m_id;
}

}   // namespace

const TerracePlaceS &terracePlace( int p )
{
    return places()[std::clamp( p, 0, TerracePlaces - 1 )];
}

const TerraceItemS &terraceItem( int i )
{
    return Items[std::clamp( i, 0, TerraceItems - 1 )];
}

bool terraceFits( int item, int place )
{
    if ( item < 0 || item >= TerraceItems || place < 0 || place >= TerracePlaces ) return false;
    return ( Items[item].m_places >> place & 1u ) != 0u;
}

unsigned terraceGuests( bool winter )
{
    unsigned g = winter && xmasActive() ? GUEST_SNOWMAN : 0u;
    for ( int f = 0; f < static_cast<int>( FeastE::COUNT ); ++f )
        if ( feastActive( static_cast<FeastE>( f ) ) ) g |= GUEST_FEAST;
    return g;
}

Vector3 terraceFoot( int place, unsigned guests )
{
    if ( ( guests & GUEST_SNOWMAN ) && place == static_cast<int>( TerracePlaceE::LAWN ) ) return { -2.1f, 0.3f, 10.4f };
    if ( ( guests & GUEST_FEAST ) && place == static_cast<int>( TerracePlaceE::BASKET ) ) return { 1.85f, 0.0f, 2.95f };
    return terracePlace( place ).m_at;
}

float terraceYaw( int place, int turn )
{
    const TerracePlaceS &p = terracePlace( place );
    return p.m_yaw + 2.0f * HalfTurn * static_cast<float>( turn ) / static_cast<float>( std::max( 1, p.m_turns ) );
}

TerraceLayoutS terraceDefault()
{
    TerraceLayoutS l;
    for ( int p = 0; p < TerracePlaces; ++p ) l.m_item[p] = static_cast<int>( terracePlace( p ).m_default );
    return l;
}

TerraceLayoutS terraceLayout( const SettingsS &s )
{
    TerraceLayoutS l = terraceDefault();
    for ( int p = 0; p < TerracePlaces; ++p )
    {
        const auto it = s.m_stats.find( atKey( p ) );
        if ( it == s.m_stats.end() ) continue;
        const int item = static_cast<int>( std::lround( it->second ) );
        if ( !terraceFits( item, p ) ) continue;   // a number of a later version: as it was
        l.m_item[p] = item;
        const int n = std::max( 1, terracePlace( p ).m_turns );
        l.m_turn[p] = ( ( countOf( s, turnKey( p ).c_str() ) % n ) + n ) % n;
    }
    return l;
}

void terraceSet( SettingsS &s, int place, int item, int turn )
{
    if ( !terraceFits( item, place ) ) return;
    const int n = std::max( 1, terracePlace( place ).m_turns );
    turn = ( ( turn % n ) + n ) % n;
    if ( item == static_cast<int>( terracePlace( place ).m_default ) && turn == 0 )
    {
        // as it was: nothing to keep
        s.m_stats.erase( atKey( place ) );
        s.m_stats.erase( turnKey( place ) );
        return;
    }
    s.m_stats[atKey( place )] = static_cast<float>( item );
    if ( turn == 0 )
        s.m_stats.erase( turnKey( place ) );
    else
        s.m_stats[turnKey( place )] = static_cast<float>( turn );
}

void terraceReset( SettingsS &s )
{
    const TerraceLayoutS mine = terraceLayout( s );
    if ( mine == terraceDefault() ) return;   // nothing to put away, what was put away before stays
    for ( int p = 0; p < TerracePlaces; ++p )
    {
        s.m_stats[mineKey( p )] = static_cast<float>( mine.m_item[p] + MineTurn * mine.m_turn[p] );
        s.m_stats.erase( atKey( p ) );
        s.m_stats.erase( turnKey( p ) );
    }
}

bool terraceHasMine( const SettingsS &s )
{
    return terraceIsDefault( s ) && s.m_stats.count( mineKey( 0 ) ) > 0;
}

void terraceMine( SettingsS &s )
{
    for ( int p = 0; p < TerracePlaces; ++p )
    {
        const auto it = s.m_stats.find( mineKey( p ) );
        if ( it == s.m_stats.end() ) continue;
        const int v = std::max( 0, static_cast<int>( std::lround( it->second ) ) );
        terraceSet( s, p, v % MineTurn, v / MineTurn );
        s.m_stats.erase( mineKey( p ) );
    }
}

bool terraceIsDefault( const SettingsS &s )
{
    return terraceLayout( s ) == terraceDefault();
}

bool terraceAll( const SettingsS &s )
{
    return statOf( s, "terrace_all" ) > 0.5f;
}

void setTerraceAll( SettingsS &s, bool on )
{
    if ( on )
        s.m_stats["terrace_all"] = 1.0f;
    else
        s.m_stats.erase( "terrace_all" );
}

bool terraceOwned( const SettingsS &s, int item )
{
    if ( item < 0 || item >= TerraceItems ) return false;
    return Items[item].m_cost == 0 || statOf( s, ownKey( item ) ) > 0.5f;
}

bool terraceOpen( const SettingsS &s, int item )
{
    return terraceOwned( s, item ) || ( item > 0 && item < TerraceItems && terraceAll( s ) );
}

int terraceEarned( const SettingsS &s )
{
    // "birdies" counts every hole under par but the aces, which have a counter of their own (Records.cpp).
    return countOf( s, "holes" ) * AcornsHole + countOf( s, "pars" ) * AcornsPar +
           ( countOf( s, "birdies" ) + countOf( s, "aces" ) ) * AcornsBirdie +
           countOf( s, "mini:rounds" ) * AcornsMini + stickersFound( s ) * AcornsSticker + daysAcorns( s ) +
           countOf( s, "terrace_team" );
}

int terraceSpent( const SettingsS &s )
{
    int n = 0;
    for ( int i = 1; i < TerraceItems; ++i )
        if ( Items[i].m_cost > 0 && terraceOwned( s, i ) ) n += Items[i].m_cost;
    return n;
}

int terraceAcorns( const SettingsS &s )
{
    return std::max( 0, terraceEarned( s ) - terraceSpent( s ) );
}

bool terraceTrade( SettingsS &s, int item )
{
    if ( item <= 0 || item >= TerraceItems || terraceOwned( s, item ) || terraceAcorns( s ) < Items[item].m_cost )
        return false;
    s.m_stats[ownKey( item )] = 1.0f;
    return true;
}

int terraceAffordable( const SettingsS &s )
{
    const int have = terraceAcorns( s );
    int       n = 0;
    for ( int i = 1; i < TerraceItems; ++i ) n += !terraceOwned( s, i ) && Items[i].m_cost <= have ? 1 : 0;
    return n;
}

int terraceOwnedCount( const SettingsS &s )
{
    int n = 0;
    for ( int i = 1; i < TerraceItems; ++i ) n += terraceOwned( s, i ) ? 1 : 0;
    return n;
}

std::vector<int> terraceChoices( const SettingsS &s, int place )
{
    std::vector<int> mine, others;
    for ( int i = 1; i < TerraceItems; ++i )
        if ( terraceFits( i, place ) ) ( terraceOwned( s, i ) ? mine : others ).push_back( i );
    std::stable_sort( others.begin(), others.end(), []( int a, int b ) { return Items[a].m_cost < Items[b].m_cost; } );
    std::vector<int> out = { static_cast<int>( TerraceItemE::NONE ) };
    out.insert( out.end(), mine.begin(), mine.end() );
    out.insert( out.end(), others.begin(), others.end() );
    return out;
}

int terraceHoleAcorns( int par, int strokes, bool pickedUp )
{
    if ( pickedUp ) return AcornsHole;
    return AcornsHole + ( strokes < par ? AcornsBirdie : strokes == par ? AcornsPar : 0 );
}

void terraceTeamHole( SettingsS &s, int par, int strokes, bool pickedUp )
{
    s.count( "terrace_team", static_cast<float>( terraceHoleAcorns( par, strokes, pickedUp ) ) );
}

}   // namespace evergreen
