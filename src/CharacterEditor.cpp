/**
 * @file CharacterEditor.cpp
 * @brief The custom golfers: the fields and their choices, the stats' budget, random golfers, the compact settings
 *        form, building a CharacterS, the registry's custom slots.
 * @author Rene Weller
 */
#include "CharacterEditor.h"

#include "CritterAlbum.h"
#include "Lang.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace evergreen
{

namespace
{

/** @brief A named colour. */
struct SwatchS
{
    const char *m_de, *m_en;   ///< its name
    Color       m_c;           ///< the colour
};

/// The clothes' palette.
const SwatchS Cloth[] = { { "Schneeweiß", "Snow white", { 250, 248, 242, 255 } },  { "Creme", "Cream", { 242, 228, 200, 255 } },
                          { "Sonnengelb", "Sunny yellow", { 250, 204, 64, 255 } },  { "Senf", "Mustard", { 214, 164, 60, 255 } },
                          { "Aprikose", "Apricot", { 244, 160, 100, 255 } },        { "Tomate", "Tomato", { 222, 84, 66, 255 } },
                          { "Himbeere", "Raspberry", { 214, 72, 120, 255 } },       { "Rosa", "Pink", { 242, 150, 172, 255 } },
                          { "Flieder", "Lilac", { 170, 140, 210, 255 } },           { "Pflaume", "Plum", { 112, 72, 112, 255 } },
                          { "Himmelblau", "Sky blue", { 120, 180, 232, 255 } },     { "Marine", "Navy", { 52, 66, 108, 255 } },
                          { "Petrol", "Teal", { 48, 132, 140, 255 } },              { "Minze", "Mint", { 150, 214, 180, 255 } },
                          { "Grasgrün", "Grass green", { 96, 168, 84, 255 } },      { "Tannengrün", "Fir green", { 52, 96, 70, 255 } },
                          { "Haselnuss", "Hazelnut", { 150, 104, 66, 255 } },       { "Schokolade", "Chocolate", { 92, 60, 42, 255 } },
                          { "Steingrau", "Stone grey", { 150, 148, 144, 255 } },    { "Anthrazit", "Charcoal", { 60, 60, 66, 255 } } };
constexpr int ClothCount = static_cast<int>( sizeof( Cloth ) / sizeof( Cloth[0] ) );

/// Skin tones.
const SwatchS Skin[] = { { "Porzellan", "Porcelain", { 244, 214, 190, 255 } }, { "Pfirsich", "Peach", { 238, 200, 170, 255 } },
                         { "Honig", "Honey", { 232, 188, 152, 255 } },         { "Sand", "Sand", { 224, 176, 138, 255 } },
                         { "Karamell", "Caramel", { 200, 146, 104, 255 } },    { "Zimt", "Cinnamon", { 178, 122, 86, 255 } },
                         { "Kakao", "Cocoa", { 148, 100, 70, 255 } },          { "Espresso", "Espresso", { 122, 80, 56, 255 } } };
constexpr int SkinCount = static_cast<int>( sizeof( Skin ) / sizeof( Skin[0] ) );

/// Hair colours.
const SwatchS Hair[] = { { "Schwarz", "Black", { 40, 30, 26, 255 } },          { "Dunkelbraun", "Dark brown", { 72, 46, 32, 255 } },
                         { "Braun", "Brown", { 112, 64, 38, 255 } },           { "Haselnuss", "Hazel", { 150, 96, 56, 255 } },
                         { "Rotblond", "Ginger", { 196, 104, 52, 255 } },      { "Kupfer", "Copper", { 160, 70, 42, 255 } },
                         { "Blond", "Blond", { 232, 190, 100, 255 } },         { "Hellblond", "Fair", { 240, 220, 160, 255 } },
                         { "Grau", "Grey", { 170, 170, 174, 255 } },           { "Weiß", "White", { 232, 230, 226, 255 } },
                         { "Rosa", "Pink", { 236, 140, 170, 255 } },           { "Blau", "Blue", { 90, 140, 210, 255 } } };
constexpr int HairCount = static_cast<int>( sizeof( Hair ) / sizeof( Hair[0] ) );

/// The eyes' colours.
const SwatchS Iris[] = { { "Braun", "Brown", { 92, 64, 40, 255 } },     { "Haselnuss", "Hazel", { 120, 90, 50, 255 } },
                         { "Grün", "Green", { 84, 120, 70, 255 } },     { "Blau", "Blue", { 70, 110, 150, 255 } },
                         { "Grau", "Grey", { 100, 110, 120, 255 } },    { "Dunkel", "Dark", { 50, 40, 36, 255 } } };
constexpr int IrisCount = static_cast<int>( sizeof( Iris ) / sizeof( Iris[0] ) );

/** @brief A field's description. */
struct FieldS
{
    const char  *m_de, *m_en;                    ///< the label
    int          m_n;                            ///< choices (0: a palette, see below)
    const char *const *m_names;                  ///< the choices' names: pairs de, en (nullptr: a palette or a step)
    const SwatchS     *m_palette;                ///< a palette
};

// The named choices, German and English in turn.
const char *const BuildN[] = { "breit", "broad", "schmal", "slender" };
const char *const StepN[] = { "sehr wenig", "very little", "wenig", "a little", "mittel", "medium", "viel", "a lot", "sehr viel", "very much" };
const char *const HeightN[] = { "winzig", "tiny", "klein", "small", "mittel", "medium", "groß", "tall", "riesig", "very tall" };
const char *const RoundN[] = { "zart", "slight", "schlank", "slim", "mittel", "medium", "rundlich", "roundish", "kugelrund", "very round" };
const char *const SizeN[] = { "sehr klein", "very small", "klein", "small", "mittel", "medium", "groß", "big", "sehr groß", "very big" };
const char *const LimbN[] = { "kurz", "short", "kürzer", "shorter", "mittel", "medium", "länger", "longer", "lang", "long" };
const char *const BellyN[] = { "flach", "flat", "ein bisschen", "a little", "rund", "round", "kugelig", "big", "riesig", "huge" };
const char *const EyesN[] = { "oval", "oval", "oval mit Wimpern", "oval with lashes", "Knöpfe", "buttons", "Knöpfe mit Wimpern", "buttons with lashes",
                              "Perlen", "beads", "verschlafen", "sleepy" };
const char *const BrowsN[] = { "sanft", "soft", "kräftig", "strong", "gewölbt", "arched", "gerade", "straight", "buschig", "bushy", "fein", "fine" };
const char *const MouthN[] = { "sanft", "soft", "breit", "wide", ":3", ":3", "Zahnlücke", "gap tooth", "Kussmund", "rosebud" };
const char *const SmileN[] = { "ruhig", "calm", "fröhlich", "cheerful", "strahlend", "beaming", "Grinsen", "grin" };
const char *const CheeksN[] = { "rosig", "rosy", "Sommersprossen", "freckles", "Grübchen", "dimples", "beides", "both", "zart", "pale" };
const char *const NoseN[] = { "Stupsnase", "snub", "Knopf", "button", "rund", "round", "lang", "long", "Knolle", "big round" };
const char *const EarsN[] = { "klein", "small", "mittel", "medium", "groß", "big" };
const char *const GlassesN[] = { "keine", "none", "Brille", "glasses", "Sonnenbrille", "sunglasses" };
const char *const LinesN[] = { "keine", "none", "ein paar", "a few", "viele", "many" };
const char *const HairN[] = { "keine", "none", "kurz", "cropped", "Seitenscheitel", "side parting", "lang", "long", "zwei Dutts", "two buns", "Pferdeschwanz",
                              "ponytail" };
const char *const BeardN[] = { "keiner", "none", "kurz", "short", "Vollbart", "full" };
const char *const HatN[] = { "keine", "none", "Kappe", "cap", "Schirm", "visor", "Bommelmütze", "bobble hat", "Schiebermütze", "flat cap",
                             "Fischerhut", "bucket hat", "Kappe verkehrt", "cap backwards", "Eichhörnchenmütze", "squirrel-ear hat",
                             "Regenhut", "rain hat", "Möwenkappe", "gull-white cap", "Schafwollmütze", "sheep-wool beanie", "Weinblatt-Strohhut",
                             "grape-leaf straw hat", "Ohrenschützer", "ear muffs", "Zipfelmütze", "pointed cap", "Anglerhut",
                             "angler's hat" };
const char *const TopN[] = { "Polo", "polo", "Pulli", "jumper", "Pullunder", "sweater vest", "Regenjacke", "rain jacket" };
const char *const PatternN[] = { "einfarbig", "plain", "Streifen", "stripes", "Karo", "argyle", "Vichy", "gingham", "Zopfmuster", "cable knit", "Eicheln", "acorns" };
const char *const LegN[] = { "lange Hose", "trousers", "kurze Hose", "shorts", "Rock", "skirt", "Knickerbocker", "plus fours" };
const char *const AccN[] = { "keins", "none", "Schal", "scarf", "Fliege", "bow tie", "Halstuch", "neckerchief", "Edelweiß-Anstecker", "edelweiss pin",
                             "Kirschblüten-Spange", "blossom clip", "Tour-Schal", "tour scarf" };
const char *const HabitN[] = { "keine", "none", "Mütze zurechtrücken", "tugs the hat", "Brille hochschieben", "pushes up the glasses", "wippt", "bounces",
                               "streicht den Bart", "strokes the beard", "Haar hinters Ohr", "tucks the hair", "lockert den Nacken", "rolls the neck",
                               "tätschelt den Bauch", "pats the tummy", "prüft den Wind", "tests the wind" };
const char *const CelebN[] = { "Hüpfer", "hops", "Bauchtanz", "belly wobble", "Pirouette", "twirl", "Verbeugung", "bow", "Hackenklacken", "heel click",
                               "Tänzchen", "step dance", "Luftsprung", "leap", "Lachanfall", "big laugh", "Pokal-Pose", "champion" };
const char *const OhWellN[] = { "Achselzucken", "shrug", "Seufzer", "sigh", "Hand an die Wange", "hand to the cheek", "weises Nicken", "wise nod", "kickt ins Gras",
                                "kicks the turf", "Kopfschütteln", "head shake", "Backen aufblasen", "puffed cheeks", "Nacken reiben", "neck rub",
                                "Hände in die Hüften", "hands on hips" };

/** @return the field's description */
const FieldS &fieldOf( FieldE f )
{
    static const FieldS list[FieldCount] = {
        { "Gestalt", "Build", 2, BuildN, nullptr },
        { "Größe", "Height", 5, HeightN, nullptr },
        { "Rundlichkeit", "Roundness", 5, RoundN, nullptr },
        { "Kopfgröße", "Head size", 5, SizeN, nullptr },
        { "Arme & Beine", "Arms & legs", 5, LimbN, nullptr },
        { "Bauch", "Tummy", 5, BellyN, nullptr },
        { "Hautton", "Skin tone", SkinCount, nullptr, Skin },
        { "Augen", "Eyes", 6, EyesN, nullptr },
        { "Augengröße", "Eye size", 5, SizeN, nullptr },
        { "Augenfarbe", "Eye colour", IrisCount, nullptr, Iris },
        { "Augenbrauen", "Brows", 6, BrowsN, nullptr },
        { "Mund", "Mouth", 5, MouthN, nullptr },
        { "Lächeln", "Smile", 4, SmileN, nullptr },
        { "Wangen", "Cheeks", 5, CheeksN, nullptr },
        { "Nase", "Nose", 5, NoseN, nullptr },
        { "Ohren", "Ears", 3, EarsN, nullptr },
        { "Brille", "Glasses", 3, GlassesN, nullptr },
        { "Lachfältchen", "Laugh lines", 3, LinesN, nullptr },
        { "Frisur", "Hair style", 6, HairN, nullptr },
        { "Haarfarbe", "Hair colour", HairCount, nullptr, Hair },
        { "Bart", "Beard", 3, BeardN, nullptr },
        { "Kopfbedeckung", "Headwear", static_cast<int>( HeadwearE::COUNT ), HatN, nullptr },
        { "Hutfarbe", "Hat colour", ClothCount, nullptr, Cloth },
        { "Hutfarbe 2", "Hat colour 2", ClothCount, nullptr, Cloth },
        { "Oberteil", "Top", 4, TopN, nullptr },
        { "Muster", "Pattern", PatternCount, PatternN, nullptr },
        { "Farbe Oberteil", "Top colour", ClothCount, nullptr, Cloth },
        { "Zweitfarbe", "Second colour", ClothCount, nullptr, Cloth },
        { "Beinkleid", "Legwear", 4, LegN, nullptr },
        { "Farbe Hose/Rock", "Legwear colour", ClothCount, nullptr, Cloth },
        { "Socken", "Socks", ClothCount, nullptr, Cloth },
        { "Schuhe", "Shoes", ClothCount, nullptr, Cloth },
        { "Handschuh", "Glove", ClothCount, nullptr, Cloth },
        { "Accessoire", "Accessory", 7, AccN, nullptr },
        { "Accessoire-Farbe", "Accessory colour", ClothCount, nullptr, Cloth },
        { "Golftasche", "Golf bag", ClothCount, nullptr, Cloth },
        { "Angewohnheit", "Habit", 9, HabitN, nullptr },
        { "Jubel", "Celebration", 9, CelebN, nullptr },
        { "Oh je", "Oh well", 9, OhWellN, nullptr },
        { "Weite", "Power", StatMaxPoints + 1, nullptr, nullptr },
        { "Präzision", "Accuracy", StatMaxPoints + 1, nullptr, nullptr },
        { "Spin", "Spin", StatMaxPoints + 1, nullptr, nullptr },
        { "Putten", "Putting", StatMaxPoints + 1, nullptr, nullptr },
        { "Lieblingsschlag", "Favourite shot", static_cast<int>( FavouriteE::COUNT ) - 1, nullptr, nullptr } };
    return list[std::clamp( static_cast<int>( f ), 0, FieldCount - 1 )];
}

/** @return the field's value */
int val( const CustomS &c, FieldE f )
{
    return c.m_v[static_cast<int>( f )];
}

/** @brief A favourite shot that suits the best stat: random golfers, and those kept before there were any (0.7). */
void suitFavourite( CustomS &c )
{
    static const struct
    {
        FieldE     m_stat;
        FavouriteE m_favourite;
    } suits[4] = { { FieldE::POWER, FavouriteE::BIG_DRIVE }, { FieldE::ACCURACY, FavouriteE::STRAIGHT }, { FieldE::SPIN, FavouriteE::STOPPER }, { FieldE::PUTTING, FavouriteE::CALM_PUTT } };
    int best = 0;
    for ( int i = 1; i < 4; ++i )
        if ( val( c, suits[i].m_stat ) > val( c, suits[best].m_stat ) ) best = i;
    c.m_v[static_cast<int>( FieldE::FAVOURITE )] = static_cast<int>( suits[best].m_favourite ) - 1;
}

/** @return a cloth colour */
Color cloth( int i )
{
    return Cloth[std::clamp( i, 0, ClothCount - 1 )].m_c;
}

/** @return a choice is allowed (an album reward only when open) */
bool allowed( FieldE f, int v )
{
    const int r = choiceReward( f, v );
    return r < 0 || albumRewardOpen( r );
}

/** @brief A tiny random source (the editor's dice). */
struct DiceS
{
    unsigned m_s;   ///< state (xorshift32, never 0)
    /** @return 0 .. n - 1 */
    int below( int n )
    {
        m_s ^= m_s << 13, m_s ^= m_s >> 17, m_s ^= m_s << 5;
        return static_cast<int>( ( ( m_s >> 4 ) * 2654435761u >> 8 ) % static_cast<unsigned>( std::max( 1, n ) ) );
    }
    /** @return a well-mixed start from a seed (murmur3's finaliser) */
    static unsigned mix( unsigned h )
    {
        h ^= h >> 16, h *= 0x85ebca6bu, h ^= h >> 13, h *= 0xc2b2ae35u, h ^= h >> 16;
        return h == 0 ? 0x9e3779b9u : h;
    }
};

/** @return a 32-bit hash of a text (FNV-1a), never 0 */
unsigned hashOf( const std::string &t )
{
    unsigned h = 2166136261u;
    for ( unsigned char ch : t ) h = ( h ^ ch ) * 16777619u;
    return h == 0 ? 1u : h;
}

/** @brief Gives the stats' points: the budget spread from a lean. */
void spreadPoints( CustomS &c, DiceS &d )
{
    int pts[4] = { 0, 0, 0, 0 };
    for ( int k = 0; k < StatBudget; ++k )
    {
        for ( int tries = 0; tries < 16; ++tries )
        {
            const int s = d.below( 4 );
            if ( pts[s] < StatMaxPoints )
            {
                ++pts[s];
                break;
            }
        }
    }
    for ( int s = 0; s < 4; ++s ) c.m_v[static_cast<int>( FieldE::POWER ) + s] = pts[s];
}

const char *const Names[] = { "Kim", "Lotte", "Pepe", "Ida", "Fiete", "Mila", "Jonte", "Rosa", "Theo", "Elli", "Paul", "Wilma", "Henni", "Bo", "Lenni", "Greta",
                              "Anton", "Nele", "Ruben", "Smilla" };

}   // namespace

int fieldChoices( FieldE f )
{
    return fieldOf( f ).m_n;
}

std::string fieldLabel( FieldE f )
{
    const FieldS &d = fieldOf( f );
    return L( d.m_de, d.m_en );
}

std::string choiceName( FieldE f, int v )
{
    const FieldS &d = fieldOf( f );
    v = std::clamp( v, 0, d.m_n - 1 );
    if ( d.m_palette ) return L( d.m_palette[v].m_de, d.m_palette[v].m_en );
    if ( d.m_names ) return L( d.m_names[v * 2], d.m_names[v * 2 + 1] );
    if ( f == FieldE::FAVOURITE ) return favouriteName( static_cast<FavouriteE>( v + 1 ) );
    return TextFormat( "%d", v );
}

Color choiceColor( FieldE f, int v )
{
    const FieldS &d = fieldOf( f );
    if ( !d.m_palette ) return BLANK;
    return d.m_palette[std::clamp( v, 0, d.m_n - 1 )].m_c;
}

int choiceReward( FieldE f, int v )
{
    switch ( f )
    {
    case FieldE::HEADWEAR:
        if ( v == static_cast<int>( HeadwearE::EARHAT ) ) return REWARD_EARHAT;
        if ( v == static_cast<int>( HeadwearE::SOUWESTER ) ) return REWARD_SOUWESTER;
        if ( v == static_cast<int>( HeadwearE::SKIPPER ) ) return REWARD_SKIPPER;
        if ( v == static_cast<int>( HeadwearE::WOOLHAT ) ) return REWARD_WOOLHAT;
        if ( v == static_cast<int>( HeadwearE::STRAWHAT ) ) return REWARD_STRAWHAT;
        if ( v == static_cast<int>( HeadwearE::ANGLER ) ) return REWARD_ANGLER_HAT;
        return -1;
    case FieldE::PATTERN: return v == 5 ? REWARD_ACORNS : -1;
    case FieldE::ACCESSORY: return v == 4 ? REWARD_EDELWEISS : v == 5 ? REWARD_BLOSSOM : v == 6 ? REWARD_TOUR_SCARF : -1;
    default: return -1;
    }
}

int pointsLeft( const CustomS &c )
{
    int used = 0;
    for ( FieldE f : { FieldE::POWER, FieldE::ACCURACY, FieldE::SPIN, FieldE::PUTTING } ) used += val( c, f );
    return StatBudget - used;
}

bool stepField( CustomS &c, FieldE f, int d )
{
    int &v = c.m_v[static_cast<int>( f )];
    if ( isStat( f ) )
    {
        const int to = v + ( d == 0 ? 1 : d );
        if ( to < 0 || to > StatMaxPoints || ( to > v && pointsLeft( c ) <= 0 ) ) return false;
        v = to;
        return true;
    }
    const int n = fieldChoices( f );
    for ( int k = 1; k < n; ++k )
    {
        const int to = ( ( v + ( d == 0 ? 1 : d ) * k ) % n + n ) % n;
        if ( allowed( f, to ) )
        {
            v = to;
            return true;
        }
    }
    return false;
}

CustomS randomCustom( unsigned seed )
{
    DiceS   d{ DiceS::mix( seed * 2654435761u + 12345u ) };
    CustomS c;
    for ( int i = 0; i < 5; ++i ) d.below( 7 );   // stir
    for ( int i = 0; i < FieldCount; ++i )
    {
        const FieldE f = static_cast<FieldE>( i );
        if ( isStat( f ) || f == FieldE::FAVOURITE ) continue;
        for ( int tries = 0; tries < 8; ++tries )
        {
            const int v = d.below( fieldChoices( f ) );
            if ( allowed( f, v ) )
            {
                c.m_v[i] = v;
                break;
            }
        }
    }
    auto set = [&]( FieldE f, int v ) { c.m_v[static_cast<int>( f )] = v; };
    // A little sense: most golfers in the middle, beards only now and then, hats on more often than not.
    set( FieldE::HEIGHT, 1 + d.below( 3 ) );
    set( FieldE::ROUND, d.below( 5 ) );
    set( FieldE::HEAD, 1 + d.below( 3 ) );
    set( FieldE::LIMBS, 1 + d.below( 3 ) );
    set( FieldE::BELLY, d.below( 4 ) );
    set( FieldE::EYE_SIZE, 1 + d.below( 3 ) );
    set( FieldE::SMILE, d.below( 3 ) );
    if ( d.below( 3 ) != 0 ) set( FieldE::BEARD, 0 );
    if ( d.below( 4 ) != 0 ) set( FieldE::GLASSES, d.below( 5 ) == 0 ? 1 : 0 );
    if ( d.below( 3 ) == 0 ) set( FieldE::LINES, 0 );
    if ( d.below( 2 ) == 0 ) set( FieldE::ACCESSORY, 0 );
    if ( val( c, FieldE::HAIR ) == 0 && d.below( 2 ) == 0 ) set( FieldE::HAIR, 2 );
    if ( d.below( 4 ) == 0 ) set( FieldE::HAIR_COLOR, d.below( 8 ) );
    // Colours that go together: the top and its second colour apart, the legs darker or plain.
    const int top = d.below( ClothCount );
    set( FieldE::TOP_COLOR, top );
    int second = d.below( ClothCount );
    if ( second == top ) second = top < 2 ? 11 : 0;
    set( FieldE::TOP_COLOR2, second );
    static const int legs[] = { 0, 1, 11, 15, 16, 17, 18, 19, 9, 12 };
    set( FieldE::LEG_COLOR, legs[d.below( 10 )] );
    set( FieldE::HAT_COLOR, d.below( 2 ) == 0 ? top : d.below( ClothCount ) );
    set( FieldE::HAT_COLOR2, d.below( 2 ) == 0 ? second : 0 );
    set( FieldE::SOCKS, d.below( 2 ) == 0 ? 0 : second );
    static const int shoes[] = { 0, 17, 16, 19, 11, 5 };
    set( FieldE::SHOES, shoes[d.below( 6 )] );
    set( FieldE::GLOVE, d.below( 3 ) == 0 ? top : 0 );
    if ( d.below( 2 ) == 0 ) set( FieldE::PATTERN, 0 );
    spreadPoints( c, d );
    suitFavourite( c );
    c.m_name = Names[d.below( static_cast<int>( sizeof( Names ) / sizeof( Names[0] ) ) )];
    return c;
}

std::string customToText( const CustomS &c )
{
    std::string t = "1|" + cleanName( c.m_name ) + "|";
    for ( int i = 0; i < FieldCount; ++i )
    {
        if ( i > 0 ) t += ".";
        t += std::to_string( c.m_v[i] );
    }
    return t;
}

bool customFromText( const std::string &text, CustomS &c )
{
    c = CustomS{};
    const size_t a = text.find( '|' ), b = a == std::string::npos ? a : text.find( '|', a + 1 );
    if ( a == std::string::npos || b == std::string::npos || std::atoi( text.substr( 0, a ).c_str() ) < 1 ) return false;
    c.m_name = cleanName( text.substr( a + 1, b - a - 1 ) );
    std::stringstream in( text.substr( b + 1 ) );
    std::string       part;
    int               i = 0;
    while ( i < FieldCount && std::getline( in, part, '.' ) )
    {
        const int n = fieldChoices( static_cast<FieldE>( i ) );
        c.m_v[i] = std::clamp( std::atoi( part.c_str() ), 0, n - 1 );
        ++i;
    }
    // Stats over the budget (an edited file): taken back from the largest.
    while ( pointsLeft( c ) < 0 )
    {
        int *big = &c.m_v[static_cast<int>( FieldE::POWER )];
        for ( FieldE f : { FieldE::ACCURACY, FieldE::SPIN, FieldE::PUTTING } )
            if ( c.m_v[static_cast<int>( f )] > *big ) big = &c.m_v[static_cast<int>( f )];
        --*big;
    }
    if ( i <= static_cast<int>( FieldE::FAVOURITE ) ) suitFavourite( c );   // kept before 0.8
    return i > 0;
}

CharacterS buildCustom( const CustomS &c, const std::string &id )
{
    auto       v = [&]( FieldE f ) { return val( c, f ); };
    CharacterS g;
    g.m_id = id;
    g.m_name = cleanName( c.m_name );
    g.m_custom = true;
    g.m_order = 100;
    g.m_female = v( FieldE::BUILD ) == 1;
    g.m_power = StatBase + StatStep * v( FieldE::POWER );
    g.m_accuracy = StatBase + StatStep * v( FieldE::ACCURACY );
    g.m_spin = StatBase + StatStep * v( FieldE::SPIN );
    g.m_putting = StatBase + StatStep * v( FieldE::PUTTING );
    g.m_favourite = static_cast<FavouriteE>( v( FieldE::FAVOURITE ) + 1 );
    // A line about them from their best stat.
    const float best = std::max( std::max( g.m_power, g.m_accuracy ), std::max( g.m_spin, g.m_putting ) );
    if ( best == g.m_power ) g.m_blurbDe = "Eigene Figur – schlägt den Ball gern weit", g.m_blurbEn = "Your own golfer – likes to hit it a long way";
    else if ( best == g.m_accuracy ) g.m_blurbDe = "Eigene Figur – trifft gern genau", g.m_blurbEn = "Your own golfer – likes to hit it straight";
    else if ( best == g.m_spin ) g.m_blurbDe = "Eigene Figur – zaubert mit Spin", g.m_blurbEn = "Your own golfer – works magic with spin";
    else g.m_blurbDe = "Eigene Figur – ein feines Händchen auf dem Grün", g.m_blurbEn = "Your own golfer – a fine touch on the greens";
    // Colours.
    g.m_skin = Skin[std::clamp( v( FieldE::SKIN ), 0, SkinCount - 1 )].m_c;
    g.m_shirt = cloth( v( FieldE::TOP_COLOR ) );
    g.m_trousers = cloth( v( FieldE::LEG_COLOR ) );
    g.m_cap = cloth( v( FieldE::HAT_COLOR ) );
    g.m_shoes = cloth( v( FieldE::SHOES ) );
    FigureS &f = g.m_figure;
    // Body.
    static const float legs[5] = { 0.36f, 0.40f, 0.45f, 0.49f, 0.52f }, torso[5] = { 0.54f, 0.61f, 0.66f, 0.70f, 0.74f }, arms[5] = { 0.62f, 0.69f, 0.75f, 0.78f, 0.81f };
    static const float build[5] = { 0.86f, 0.93f, 1.0f, 1.12f, 1.28f }, head[5] = { 0.92f, 0.96f, 1.0f, 1.04f, 1.08f }, belly[5] = { 0.0f, 0.25f, 0.5f, 0.72f, 0.95f };
    static const float limb[5] = { 0.92f, 0.96f, 1.0f, 1.04f, 1.08f };
    const int h = v( FieldE::HEIGHT ), r = v( FieldE::ROUND ), l = v( FieldE::LIMBS );
    f.m_legs = legs[h] * limb[l];
    f.m_torso = torso[h];
    f.m_arms = arms[h] * ( 0.5f + 0.5f * limb[l] );
    f.m_build = build[r];
    f.m_head = head[v( FieldE::HEAD )];
    f.m_belly = belly[v( FieldE::BELLY )];
    f.m_hands = 0.9f + 0.06f * r;
    f.m_feet = 0.84f + 0.04f * r;
    // Face.
    FaceS &fc = f.m_face;
    static const EyeE eyes[6] = { EyeE::OVAL, EyeE::OVAL, EyeE::ROUND, EyeE::ROUND, EyeE::BEADY, EyeE::OVAL };
    const int         e = v( FieldE::EYES );
    fc.m_eye = eyes[e];
    fc.m_lashes = e == 1 || e == 3;
    fc.m_lids = e == 5 ? 0.3f : 0.0f;
    static const float eyeSize[5] = { 0.82f, 0.9f, 1.0f, 1.08f, 1.16f };
    f.m_eyes = eyeSize[v( FieldE::EYE_SIZE )];
    f.m_iris = Iris[std::clamp( v( FieldE::IRIS ), 0, IrisCount - 1 )].m_c;
    switch ( v( FieldE::BROWS ) )
    {
    case 1: fc.m_browThick = 1.45f, fc.m_browArch = 0.2f; break;
    case 2: fc.m_browThick = 0.9f, fc.m_browArch = 0.65f, fc.m_browTilt = 0.08f, fc.m_browY = 0.02f; break;
    case 3: fc.m_browThick = 1.2f, fc.m_browArch = -0.1f, fc.m_browTilt = 0.06f; break;
    case 4: fc.m_browThick = 1.7f, fc.m_browArch = 0.3f, fc.m_browTilt = -0.12f, fc.m_browLen = 1.15f; break;
    case 5: fc.m_browThick = 0.7f, fc.m_browArch = 0.45f, fc.m_browLen = 0.9f; break;
    default: fc.m_browThick = 1.0f, fc.m_browArch = 0.25f; break;
    }
    static const MouthE mouths[5] = { MouthE::SOFT, MouthE::WIDE, MouthE::CAT, MouthE::GAP, MouthE::BUD };
    fc.m_mouth = mouths[v( FieldE::MOUTH )];
    static const float smile[4] = { 0.3f, 0.45f, 0.6f, 0.62f };
    fc.m_smile = smile[v( FieldE::SMILE )];
    fc.m_grin = v( FieldE::SMILE ) == 3 ? 0.35f : 0.0f;
    fc.m_mouthW = fc.m_mouth == MouthE::WIDE ? 1.1f : 1.0f;
    const int ch = v( FieldE::CHEEKS );
    f.m_freckles = ch == 1 || ch == 3;
    fc.m_dimples = ch == 2 || ch == 3;
    fc.m_blush = ch == 4 ? 0.55f : 1.15f;
    static const float nose[5] = { 0.75f, 0.9f, 1.15f, 0.95f, 1.35f }, noseLong[5] = { 0.85f, 1.0f, 1.0f, 1.35f, 1.1f };
    fc.m_nose = nose[v( FieldE::NOSE )];
    fc.m_noseLong = noseLong[v( FieldE::NOSE )];
    static const float ears[3] = { 0.88f, 1.0f, 1.14f };
    fc.m_ears = ears[v( FieldE::EARS )];
    f.m_glasses = v( FieldE::GLASSES ) == 1;
    static const float lines[3] = { 0.0f, 0.25f, 0.55f };
    fc.m_wrinkles = lines[v( FieldE::LINES )];
    // Hair.
    f.m_hair = static_cast<HairE>( v( FieldE::HAIR ) );
    f.m_hairColor = Hair[std::clamp( v( FieldE::HAIR_COLOR ), 0, HairCount - 1 )].m_c;
    static const float beard[3] = { 0.0f, 0.45f, 1.0f };
    f.m_beard = beard[v( FieldE::BEARD )];
    // Clothes.
    f.m_headwear = static_cast<HeadwearE>( v( FieldE::HEADWEAR ) );
    f.m_headwear2 = cloth( v( FieldE::HAT_COLOR2 ) );
    f.m_top = static_cast<TopE>( v( FieldE::TOP ) );
    f.m_pattern = v( FieldE::PATTERN );
    f.m_top2 = cloth( v( FieldE::TOP_COLOR2 ) );
    f.m_legwear = static_cast<LegwearE>( v( FieldE::LEGWEAR ) );
    f.m_socks = cloth( v( FieldE::SOCKS ) );
    f.m_glove = cloth( v( FieldE::GLOVE ) );
    static const unsigned acc[7] = { ACC_NONE, ACC_SCARF, ACC_BOWTIE, ACC_BANDANA, ACC_EDELWEISS, ACC_BLOSSOM, ACC_SCARF };
    f.m_accessories = acc[v( FieldE::ACCESSORY )] | ( v( FieldE::GLASSES ) == 2 ? ACC_SUNGLASSES : ACC_NONE );
    f.m_accessory = v( FieldE::GLASSES ) == 2 && v( FieldE::ACCESSORY ) == 0 ? Color{ 44, 44, 52, 255 } : cloth( v( FieldE::ACC_COLOR ) );
    f.m_accessory2 = { 250, 246, 236, 255 };
    if ( v( FieldE::ACCESSORY ) == 6 ) f.m_accessory = { 40, 118, 84, 255 }, f.m_accessory2 = { 250, 206, 92, 255 };   // the tour's own colours
    f.m_bag = cloth( v( FieldE::BAG ) );
    f.m_bag2 = { 246, 236, 214, 255 };
    f.m_towel = f.m_top2;
    // Moves.
    g.m_style.m_habit = static_cast<HabitE>( v( FieldE::HABIT ) );
    g.m_style.m_celebrate = static_cast<CelebrateE>( v( FieldE::CELEBRATE ) );
    g.m_style.m_ohWell = static_cast<OhWellE>( v( FieldE::OHWELL ) );
    g.m_style.m_tempo = 0.85f + 0.06f * ( 4 - h );   // little ones are brisk
    g.m_style.m_backswing = 0.95f + 0.025f * v( FieldE::POWER ) / 2.0f;
    OutfitS o = outfitOf( g );
    o.m_nameDe = "Eigenes Outfit", o.m_nameEn = "Own outfit";
    g.m_outfits = { o };
    g.m_rev = hashOf( customToText( c ) );
    return g;
}

void customLoadAll( const SettingsS &s )
{
    std::vector<CharacterS> list;
    for ( int i = 0; i < CustomSlots; ++i )
    {
        CustomS c;
        if ( s.m_custom[i].empty() || !customFromText( s.m_custom[i], c ) ) continue;
        list.push_back( buildCustom( c, "custom" + std::to_string( list.size() ) ) );
    }
    setCustomCharacters( list );
}

int customCount( const SettingsS &s )
{
    int n = 0;
    for ( const std::string &t : s.m_custom ) n += t.empty() ? 0 : 1;
    return n;
}

void customRemove( SettingsS &s, int slot )
{
    if ( slot < 0 || slot >= CustomSlots ) return;
    // The slots in use are packed to the front (customLoadAll() numbers them so), the removed one's followers move up.
    std::vector<std::string> keep;
    for ( int i = 0; i < CustomSlots; ++i )
        if ( !s.m_custom[i].empty() ) keep.push_back( s.m_custom[i] );
    if ( slot >= static_cast<int>( keep.size() ) ) return;
    keep.erase( keep.begin() + slot );
    for ( int i = 0; i < CustomSlots; ++i ) s.m_custom[i] = i < static_cast<int>( keep.size() ) ? keep[i] : "";
    const int gone = builtinCharacterCount() + slot;
    auto fix = [&]( int &c )
    {
        if ( c == gone ) c = 0;
        else if ( c > gone ) --c;
    };
    for ( int &c : s.m_playerChar ) fix( c );
    fix( s.m_teamPartner );
    fix( s.m_character );
    s.m_outfits.erase( "custom" + std::to_string( slot ) );
    customLoadAll( s );
}

std::string cleanName( const std::string &name )
{
    std::string out;
    int         count = 0;
    for ( size_t i = 0; i < name.size() && count < NameMax; )
    {
        const unsigned char ch = static_cast<unsigned char>( name[i] );
        int                 cp = -1, len = 1;
        if ( ch < 0x80 ) cp = ch;
        else if ( ( ch & 0xE0 ) == 0xC0 && i + 1 < name.size() && ( name[i + 1] & 0xC0 ) == 0x80 ) cp = ( ( ch & 0x1F ) << 6 ) | ( name[i + 1] & 0x3F ), len = 2;
        else len = ( ch & 0xF0 ) == 0xE0 ? 3 : ( ch & 0xF8 ) == 0xF0 ? 4 : 1;
        const bool ok = ( cp >= 'A' && cp <= 'Z' ) || ( cp >= 'a' && cp <= 'z' ) || ( cp >= '0' && cp <= '9' ) || cp == ' ' || cp == '-' || cp == '.' ||
                        ( cp >= 0xC0 && cp <= 0xFF && cp != 0xD7 && cp != 0xF7 );
        if ( ok && !( cp == ' ' && ( out.empty() || out.back() == ' ' ) ) )
        {
            out += name.substr( i, static_cast<size_t>( len ) );
            ++count;
        }
        i += static_cast<size_t>( len );
    }
    while ( !out.empty() && out.back() == ' ' ) out.pop_back();
    return out.empty() ? std::string( "Kim" ) : out;
}

}   // namespace evergreen
