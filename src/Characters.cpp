/**
 * @file Characters.cpp
 * @brief The character registry and the eight golfers.
 * @author Rene Weller
 */
#include "Characters.h"

#include "CritterAlbum.h"

#include <algorithm>
#include <initializer_list>
#include <vector>

namespace evergreen
{

namespace
{

/** @return the registered makers */
std::vector<CharacterS ( * )()> &makers()
{
    static std::vector<CharacterS ( * )()> m;
    return m;
}

unsigned g_customGen = 1;   ///< counts the changes of the custom golfers

/** @return the custom golfers (setCustomCharacters()) */
std::vector<CharacterS> &customs()
{
    static std::vector<CharacterS> c;
    return c;
}

/** @return the built-in characters, built on first use, sorted, each with the album rewards' outfits after its own */
const std::vector<CharacterS> &builtins()
{
    static std::vector<CharacterS> c;
    static bool                    built = false;
    if ( !built )
    {
        built = true;
        for ( auto make : makers() ) c.push_back( make() );
        std::stable_sort( c.begin(), c.end(), []( const CharacterS &a, const CharacterS &b ) { return a.m_order < b.m_order; } );
        for ( CharacterS &ch : c )
        {
            if ( ch.m_outfits.empty() ) ch.m_outfits.push_back( outfitOf( ch ) );
            const OutfitS first = ch.m_outfits.front();
            for ( int r = 0; r < REWARD_GOLDEN_TRAIL; ++r )
            {
                OutfitS o = first;
                wearReward( o, r );
                ch.m_outfits.push_back( o );
            }
            for ( int r : { REWARD_ANGLER_HAT, REWARD_TOUR_SCARF } )   // the sticker book's: new ones at the end, the choice is kept by number
            {
                OutfitS o = first;
                wearReward( o, r );
                ch.m_outfits.push_back( o );
            }
        }
    }
    return c;
}

/** @return all characters: the built-in ones, then the custom golfers */
std::vector<CharacterS> &characters()
{
    static std::vector<CharacterS> all;
    static unsigned                stamp = 0;
    const std::vector<CharacterS> &b = builtins();
    if ( stamp != g_customGen )
    {
        all = b;
        for ( const CharacterS &c : customs() ) all.push_back( c );
        stamp = g_customGen;
    }
    return all;
}

/** @return the selected outfit per character (by registry index) */
std::vector<int> &selected()
{
    static std::vector<int> s;
    return s;
}

/** @return the characters as they are dressed now (built on first use, kept in step with selected()) */
std::vector<CharacterS> &dressedAll()
{
    static std::vector<CharacterS> d;
    const std::vector<CharacterS> &c = characters();
    if ( d.size() != c.size() )
    {
        selected().resize( c.size(), 0 );
        d.clear();
        for ( size_t i = 0; i < c.size(); ++i ) d.push_back( dressed( c[i], selected()[i] ) );
    }
    return d;
}

/** @brief The registry's views are rebuilt (the custom golfers changed). */
void rebuildDressed()
{
    std::vector<CharacterS> &d = dressedAll();
    const std::vector<CharacterS> &c = characters();
    selected().resize( c.size(), 0 );
    d.clear();
    for ( size_t i = 0; i < c.size(); ++i ) d.push_back( dressed( c[i], std::clamp( selected()[i], 0, std::max( 0, static_cast<int>( c[i].m_outfits.size() ) - 1 ) ) ) );
}

/**
 * @brief The current clothes as the first outfit, then the others.
 * @param[in,out] c       the character
 * @param[in]     de, en  the first outfit's names
 * @param[in]     more    its other outfits
 */
void wardrobe( CharacterS &c, const char *de, const char *en, std::initializer_list<OutfitS> more )
{
    OutfitS first = outfitOf( c );
    first.m_nameDe = de, first.m_nameEn = en;
    c.m_outfits.clear();
    c.m_outfits.push_back( first );
    for ( const OutfitS &o : more ) c.m_outfits.push_back( o );
}

/** @return an outfit started from a character's first one, renamed */
OutfitS variant( const CharacterS &c, const char *de, const char *en )
{
    OutfitS o = outfitOf( c );
    o.m_nameDe = de, o.m_nameEn = en;
    o.m_accessories = ACC_NONE;
    return o;
}

/** @return a gentle giant who hits it a long way */
CharacterS ole()
{
    CharacterS c;
    c.m_id = "ole";
    c.m_name = "Ole";
    c.m_blurbDe = "Gemütlicher Riese mit dem langen Drive";
    c.m_blurbEn = "A gentle giant with a long drive";
    c.m_order = 0;
    c.m_power = 0.66f;
    c.m_accuracy = 0.44f;
    c.m_spin = 0.45f;
    c.m_putting = 0.48f;
    c.m_favourite = FavouriteE::STINGER;
    c.m_shirt = { 232, 124, 76, 255 };
    c.m_trousers = { 70, 88, 116, 255 };
    c.m_cap = { 246, 196, 72, 255 };
    c.m_shoes = { 92, 60, 42, 255 };
    c.m_skin = { 236, 196, 162, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 1.06f, f.m_build = 1.22f, f.m_belly = 0.7f, f.m_legs = 0.50f, f.m_torso = 0.74f, f.m_arms = 0.80f, f.m_hands = 1.1f, f.m_feet = 1.0f;
    f.m_hair = HairE::PARTED, f.m_beard = 1.0f, f.m_hairColor = { 196, 104, 52, 255 };
    f.m_headwear = HeadwearE::BOBBLE, f.m_headwear2 = { 250, 248, 240, 255 };
    f.m_top = TopE::SWEATER, f.m_pattern = 1, f.m_top2 = { 248, 214, 150, 255 };
    f.m_iris = { 70, 110, 150, 255 };
    f.m_eyes = 0.95f;
    // Kind, sleepy eyes under bushy ginger brows that droop at the ends, a big round nose, a wide smile in the beard.
    FaceS &fc = f.m_face;
    fc.m_eye = EyeE::OVAL, fc.m_lids = 0.16f, fc.m_browThick = 1.9f, fc.m_browTilt = -0.3f, fc.m_browArch = 0.35f, fc.m_browLen = 1.2f, fc.m_browY = 0.03f;
    fc.m_mouth = MouthE::WIDE, fc.m_mouthW = 1.0f, fc.m_smile = 0.65f, fc.m_nose = 1.55f, fc.m_noseLong = 1.15f, fc.m_ears = 1.12f, fc.m_blush = 1.35f;
    fc.m_wrinkles = 0.2f;
    f.m_bag = { 62, 112, 82, 255 }, f.m_bag2 = { 246, 232, 200, 255 }, f.m_towel = { 246, 160, 90, 255 };
    c.m_style = { 0.82f, 1.05f, 1.0f, HabitE::TUG_HAT, CelebrateE::WOBBLE, OhWellE::SIGH };
    OutfitS rain = variant( c, "Regentag", "Rainy day" );
    rain.m_top = TopE::JACKET, rain.m_pattern = 0, rain.m_shirt = { 250, 204, 64, 255 }, rain.m_top2 = { 52, 62, 92, 255 };
    rain.m_headwear = HeadwearE::BUCKET, rain.m_cap = { 250, 204, 64, 255 }, rain.m_headwear2 = { 226, 172, 46, 255 };
    rain.m_trousers = { 58, 70, 102, 255 }, rain.m_shoes = { 64, 96, 70, 255 };
    OutfitS summer = variant( c, "Sommerfrische", "Summer breeze" );
    summer.m_top = TopE::POLO, summer.m_pattern = 3, summer.m_shirt = { 214, 84, 70, 255 }, summer.m_top2 = { 250, 246, 236, 255 };
    summer.m_legwear = LegwearE::SHORTS, summer.m_trousers = { 196, 172, 122, 255 }, summer.m_socks = { 250, 250, 248, 255 };
    summer.m_headwear = HeadwearE::NONE, summer.m_accessories = ACC_SUNGLASSES, summer.m_accessory = { 44, 44, 52, 255 };
    summer.m_shoes = { 120, 78, 50, 255 };
    wardrobe( c, "Ringelpulli", "Striped jumper", { rain, summer } );
    return c;
}

/** @return a precise player with a soft touch on the greens */
CharacterS tilda()
{
    CharacterS c;
    c.m_id = "tilda";
    c.m_name = "Tilda";
    c.m_blurbDe = "Präzise, mit viel Gefühl auf dem Grün";
    c.m_blurbEn = "Precise, with a soft touch on the greens";
    c.m_order = 1;
    c.m_female = true;
    c.m_power = 0.42f;
    c.m_accuracy = 0.64f;
    c.m_spin = 0.56f;
    c.m_putting = 0.62f;
    c.m_favourite = FavouriteE::STOPPER;
    c.m_shirt = { 238, 128, 142, 255 };
    c.m_trousers = { 108, 86, 140, 255 };
    c.m_cap = { 238, 128, 142, 255 };
    c.m_shoes = { 150, 92, 120, 255 };
    c.m_skin = { 228, 178, 140, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 1.0f, f.m_build = 0.92f, f.m_legs = 0.46f, f.m_torso = 0.64f, f.m_arms = 0.74f, f.m_hands = 0.92f, f.m_feet = 0.85f;
    f.m_hair = HairE::PONYTAIL, f.m_hairColor = { 112, 64, 38, 255 };
    f.m_headwear = HeadwearE::CAP, f.m_headwear2 = { 252, 252, 248, 255 };   // pink with a white peak: hers from afar
    f.m_top2 = { 252, 252, 248, 255 }, f.m_legwear = LegwearE::SKIRT;
    f.m_freckles = true, f.m_iris = { 84, 120, 70, 255 };
    f.m_eyes = 1.05f;
    // Bright eyes with lashes, fine arched brows, a small rosebud mouth, a dainty nose.
    FaceS &fc = f.m_face;
    fc.m_eye = EyeE::OVAL, fc.m_lashes = true, fc.m_eyeGap = -0.01f, fc.m_browThick = 0.8f, fc.m_browArch = 0.85f, fc.m_browTilt = 0.15f, fc.m_browY = 0.025f;
    fc.m_mouth = MouthE::BUD, fc.m_smile = 0.6f, fc.m_nose = 0.78f, fc.m_noseLong = 0.9f, fc.m_ears = 0.9f, fc.m_blush = 1.2f;
    f.m_bag = { 238, 128, 142, 255 }, f.m_bag2 = { 252, 252, 248, 255 }, f.m_towel = { 252, 252, 248, 255 };
    c.m_style = { 1.0f, 0.95f, 1.06f, HabitE::TUCK_HAIR, CelebrateE::TWIRL, OhWellE::CHEEK };
    OutfitS club = variant( c, "Clubhaus", "Clubhouse" );
    club.m_top = TopE::VEST, club.m_pattern = 2, club.m_shirt = { 116, 188, 168, 255 }, club.m_top2 = { 252, 252, 248, 255 };
    club.m_trousers = { 246, 244, 238, 255 }, club.m_headwear = HeadwearE::VISOR, club.m_cap = { 252, 252, 248, 255 }, club.m_headwear2 = { 116, 188, 168, 255 };
    club.m_shoes = { 250, 250, 248, 255 };
    OutfitS knit = variant( c, "Strickzeit", "Knitwear" );
    knit.m_top = TopE::SWEATER, knit.m_pattern = 4, knit.m_shirt = { 242, 230, 208, 255 }, knit.m_top2 = { 214, 194, 162, 255 };
    knit.m_legwear = LegwearE::TROUSERS, knit.m_trousers = { 112, 72, 112, 255 }, knit.m_headwear = HeadwearE::BOBBLE, knit.m_cap = { 238, 128, 142, 255 };
    knit.m_headwear2 = { 250, 240, 226, 255 }, knit.m_accessories = ACC_SCARF, knit.m_accessory = { 238, 128, 142, 255 }, knit.m_accessory2 = { 250, 240, 226, 255 };
    wardrobe( c, "Sonnenschein", "Sunshine", { club, knit } );
    return c;
}

/** @return a retired teacher in plus fours who never misses a fairway */
CharacterS hinnerk()
{
    CharacterS c;
    c.m_id = "hinnerk";
    c.m_name = "Hinnerk";
    c.m_blurbDe = "Pensionierter Lehrer, trifft jedes Fairway";
    c.m_blurbEn = "A retired teacher who finds every fairway";
    c.m_order = 2;
    c.m_power = 0.34f;
    c.m_accuracy = 0.72f;
    c.m_spin = 0.5f;
    c.m_putting = 0.6f;
    c.m_favourite = FavouriteE::STRAIGHT;
    c.m_shirt = { 138, 58, 66, 255 };   // a wine-red argyle vest (the greens are Selma's and Mats's)
    c.m_trousers = { 150, 128, 96, 255 };
    c.m_cap = { 136, 116, 90, 255 };
    c.m_shoes = { 110, 62, 40, 255 };
    c.m_skin = { 238, 200, 178, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 0.98f, f.m_build = 1.0f, f.m_belly = 0.55f, f.m_legs = 0.42f, f.m_torso = 0.66f, f.m_arms = 0.74f;
    f.m_hair = HairE::BUZZED, f.m_beard = 0.45f, f.m_hairColor = { 228, 226, 220, 255 };
    f.m_headwear = HeadwearE::FLATCAP;
    f.m_top = TopE::VEST, f.m_pattern = 2, f.m_top2 = { 246, 240, 226, 255 };
    f.m_legwear = LegwearE::PLUSFOURS, f.m_socks = { 196, 60, 52, 255 };
    f.m_glasses = true, f.m_iris = { 90, 110, 130, 255 };
    f.m_eyes = 0.88f;
    // Small bright beads behind the glasses, big white brows tilted up like a professor's, a long nose, big ears,
    // laugh lines and crow's feet.
    FaceS &fc = f.m_face;
    fc.m_eye = EyeE::BEADY, fc.m_browThick = 2.1f, fc.m_browTilt = 0.45f, fc.m_browArch = 0.35f, fc.m_browLen = 1.25f, fc.m_browY = 0.05f, fc.m_brow = { 226, 224, 218, 255 };
    fc.m_mouth = MouthE::SOFT, fc.m_mouthW = 0.85f, fc.m_smile = 0.45f, fc.m_nose = 1.25f, fc.m_noseLong = 1.75f, fc.m_ears = 1.45f, fc.m_blush = 0.9f;
    fc.m_wrinkles = 1.0f;
    f.m_bag = { 136, 88, 56, 255 }, f.m_bag2 = { 236, 220, 186, 255 }, f.m_towel = { 196, 60, 52, 255 };
    c.m_style = { 0.9f, 0.88f, 0.84f, HabitE::BEARD, CelebrateE::BOW, OhWellE::GLASSES };
    OutfitS wax = variant( c, "Wachsjacke", "Waxed jacket" );
    wax.m_top = TopE::JACKET, wax.m_pattern = 0, wax.m_shirt = { 108, 116, 70, 255 }, wax.m_top2 = { 122, 84, 52, 255 };
    wax.m_legwear = LegwearE::TROUSERS, wax.m_trousers = { 118, 96, 72, 255 }, wax.m_cap = { 128, 104, 80, 255 };
    wax.m_accessories = ACC_SCARF, wax.m_accessory = { 182, 52, 48, 255 }, wax.m_accessory2 = { 232, 204, 120, 255 };
    OutfitS summer = variant( c, "Sommerfrische", "Summer best" );
    summer.m_top = TopE::POLO, summer.m_pattern = 0, summer.m_shirt = { 172, 204, 230, 255 }, summer.m_top2 = { 252, 252, 248, 255 };
    summer.m_legwear = LegwearE::SHORTS, summer.m_trousers = { 204, 184, 140, 255 }, summer.m_socks = { 60, 70, 110, 255 };
    summer.m_headwear = HeadwearE::BUCKET, summer.m_cap = { 242, 234, 212, 255 }, summer.m_headwear2 = { 52, 62, 104, 255 };
    summer.m_accessories = ACC_BOWTIE, summer.m_accessory = { 52, 62, 104, 255 }, summer.m_accessory2 = { 250, 246, 236, 255 };
    wardrobe( c, "Karo-Klassiker", "Argyle classic", { wax, summer } );
    return c;
}

/** @return a ten-year-old with a wild short game */
CharacterS mats()
{
    CharacterS c;
    c.m_id = "mats";
    c.m_name = "Mats";
    c.m_blurbDe = "Zehn Jahre alt, zaubert rund ums Grün";
    c.m_blurbEn = "Ten years old, a wizard around the green";
    c.m_order = 3;
    c.m_power = 0.36f;
    c.m_accuracy = 0.5f;
    c.m_spin = 0.7f;
    c.m_putting = 0.56f;
    c.m_favourite = FavouriteE::FLOP;
    c.m_shirt = { 246, 194, 58, 255 };   // sunny yellow stripes, a red cap worn backwards: the boy from afar
    c.m_trousers = { 70, 96, 150, 255 };
    c.m_cap = { 222, 70, 64, 255 };
    c.m_shoes = { 236, 236, 232, 255 };
    c.m_skin = { 242, 204, 172, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 0.96f, f.m_build = 0.86f, f.m_legs = 0.36f, f.m_torso = 0.54f, f.m_arms = 0.62f, f.m_hands = 0.9f, f.m_feet = 0.85f;
    f.m_hair = HairE::PARTED, f.m_hairColor = { 232, 190, 100, 255 };
    f.m_headwear = HeadwearE::CAPBACK, f.m_headwear2 = { 250, 250, 250, 255 };
    f.m_pattern = 1, f.m_top2 = { 250, 248, 236, 255 }, f.m_legwear = LegwearE::SHORTS;
    f.m_freckles = true, f.m_iris = { 70, 120, 170, 255 };
    f.m_eyes = 1.12f;
    // Big round button eyes, short brows, a gap-toothed grin, ears that stick out a little.
    FaceS &fc = f.m_face;
    fc.m_eye = EyeE::ROUND, fc.m_eyeGap = 0.015f, fc.m_browThick = 1.15f, fc.m_browLen = 0.75f, fc.m_browArch = 0.3f, fc.m_browY = 0.02f;
    fc.m_brow = { 172, 122, 50, 255 };
    fc.m_mouth = MouthE::GAP, fc.m_mouthW = 1.1f, fc.m_smile = 0.9f, fc.m_grin = 0.5f, fc.m_nose = 0.85f, fc.m_noseLong = 0.85f, fc.m_ears = 1.45f, fc.m_blush = 1.3f;
    f.m_bag = { 222, 70, 64, 255 }, f.m_bag2 = { 250, 250, 248, 255 }, f.m_towel = { 96, 178, 112, 255 };
    c.m_style = { 1.35f, 1.05f, 1.1f, HabitE::BOUNCE, CelebrateE::HEEL_CLICK, OhWellE::KICK };
    OutfitS rain = variant( c, "Pfützenspringer", "Puddle jumper" );
    rain.m_top = TopE::JACKET, rain.m_pattern = 0, rain.m_shirt = { 168, 206, 72, 255 }, rain.m_top2 = { 60, 96, 62, 255 };
    rain.m_legwear = LegwearE::TROUSERS, rain.m_trousers = { 70, 96, 150, 255 }, rain.m_headwear = HeadwearE::BUCKET, rain.m_cap = { 168, 206, 72, 255 };
    rain.m_headwear2 = { 140, 176, 56, 255 }, rain.m_shoes = { 250, 206, 72, 255 };
    OutfitS hol = variant( c, "Ferien", "Holidays" );
    hol.m_top = TopE::POLO, hol.m_pattern = 0, hol.m_shirt = { 246, 152, 62, 255 }, hol.m_top2 = { 252, 250, 244, 255 };
    hol.m_legwear = LegwearE::SHORTS, hol.m_trousers = { 60, 150, 162, 255 }, hol.m_headwear = HeadwearE::CAPBACK, hol.m_cap = { 62, 112, 194, 255 };
    hol.m_headwear2 = { 252, 252, 248, 255 }, hol.m_accessories = ACC_BANDANA, hol.m_accessory = { 212, 60, 56, 255 }, hol.m_accessory2 = { 252, 248, 240, 255 };
    wardrobe( c, "Lieblingsshirt", "Favourite shirt", { rain, hol } );
    return c;
}

/** @return a grandmother who has putted on every green in the land */
CharacterS frieda()
{
    CharacterS c;
    c.m_id = "frieda";
    c.m_name = "Frieda";
    c.m_blurbDe = "Oma mit dem ruhigsten Putter im Land";
    c.m_blurbEn = "A grandma with the calmest putter in the land";
    c.m_order = 4;
    c.m_female = true;
    c.m_power = 0.32f;
    c.m_accuracy = 0.62f;
    c.m_spin = 0.5f;
    c.m_putting = 0.76f;
    c.m_favourite = FavouriteE::CALM_PUTT;
    c.m_shirt = { 156, 128, 196, 255 };
    c.m_trousers = { 96, 120, 104, 255 };
    c.m_cap = { 240, 240, 240, 255 };
    c.m_shoes = { 120, 84, 62, 255 };
    c.m_skin = { 232, 190, 160, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 0.98f, f.m_build = 1.04f, f.m_belly = 0.45f, f.m_legs = 0.40f, f.m_torso = 0.64f, f.m_arms = 0.72f, f.m_feet = 0.85f;
    f.m_hair = HairE::BUNS, f.m_hairColor = { 210, 210, 216, 255 };
    f.m_headwear = HeadwearE::NONE;
    f.m_top = TopE::SWEATER, f.m_pattern = 2, f.m_top2 = { 250, 246, 236, 255 };
    f.m_glasses = true, f.m_iris = { 110, 84, 60, 255 };
    f.m_eyes = 0.9f;
    // Gentle eyes with lashes and a touch of lid, thin arched grey brows, a rosebud smile, rosy cheeks, laugh lines.
    FaceS &fc = f.m_face;
    fc.m_eye = EyeE::OVAL, fc.m_lashes = true, fc.m_lids = 0.2f, fc.m_browThick = 0.8f, fc.m_browArch = 0.9f, fc.m_browY = 0.045f;
    fc.m_brow = { 146, 142, 152, 255 };
    fc.m_mouth = MouthE::BUD, fc.m_smile = 0.6f, fc.m_nose = 0.95f, fc.m_ears = 1.0f, fc.m_blush = 1.5f, fc.m_wrinkles = 0.85f;
    f.m_bag = { 164, 132, 204, 255 }, f.m_bag2 = { 246, 238, 222, 255 }, f.m_towel = { 124, 156, 122, 255 };
    c.m_style = { 0.78f, 0.85f, 0.9f, HabitE::GLASSES, CelebrateE::STEP_DANCE, OhWellE::HEAD_SHAKE };
    OutfitS rain = variant( c, "Regenspaziergang", "Rainy stroll" );
    rain.m_top = TopE::JACKET, rain.m_pattern = 0, rain.m_shirt = { 178, 142, 208, 255 }, rain.m_top2 = { 250, 246, 240, 255 };
    rain.m_trousers = { 110, 130, 112, 255 }, rain.m_headwear = HeadwearE::BUCKET, rain.m_cap = { 178, 142, 208, 255 }, rain.m_headwear2 = { 250, 246, 240, 255 };
    OutfitS garden = variant( c, "Gartenfest", "Garden party" );
    garden.m_top = TopE::POLO, garden.m_pattern = 0, garden.m_shirt = { 250, 248, 242, 255 }, garden.m_top2 = { 156, 128, 196, 255 };
    garden.m_legwear = LegwearE::SKIRT, garden.m_trousers = { 142, 172, 142, 255 }, garden.m_socks = { 250, 250, 248, 255 };
    garden.m_headwear = HeadwearE::VISOR, garden.m_cap = { 252, 252, 248, 255 }, garden.m_headwear2 = { 156, 128, 196, 255 };
    garden.m_accessories = ACC_BANDANA, garden.m_accessory = { 156, 128, 196, 255 }, garden.m_accessory2 = { 252, 250, 246, 255 };
    wardrobe( c, "Sonntagspulli", "Sunday jumper", { rain, garden } );
    return c;
}

/** @return a teenager who swings with everything she has */
CharacterS juna()
{
    CharacterS c;
    c.m_id = "juna";
    c.m_name = "Juna";
    c.m_blurbDe = "Sechzehn, schwingt mit vollem Herzen";
    c.m_blurbEn = "Sixteen, swings with all her heart";
    c.m_order = 5;
    c.m_female = true;
    c.m_power = 0.6f;
    c.m_accuracy = 0.44f;
    c.m_spin = 0.56f;
    c.m_putting = 0.46f;
    c.m_favourite = FavouriteE::BEND;
    c.m_shirt = { 64, 170, 176, 255 };
    c.m_trousers = { 246, 244, 236, 255 };
    c.m_cap = { 40, 52, 80, 255 };
    c.m_shoes = { 250, 210, 80, 255 };
    c.m_skin = { 178, 122, 86, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 0.98f, f.m_build = 0.9f, f.m_legs = 0.50f, f.m_torso = 0.66f, f.m_arms = 0.76f;
    f.m_hair = HairE::LONG, f.m_hairColor = { 44, 32, 30, 255 };
    f.m_headwear = HeadwearE::VISOR, f.m_headwear2 = { 250, 206, 72, 255 };   // a navy band, a sunny peak (her shoes')
    f.m_top2 = { 40, 52, 80, 255 }, f.m_legwear = LegwearE::SHORTS, f.m_socks = { 250, 250, 250, 255 };
    f.m_iris = { 70, 44, 30, 255 };
    f.m_eyes = 1.06f;
    // Determined straight dark brows, lashes, a wide smile with dimples, a small nose.
    FaceS &fc = f.m_face;
    fc.m_eye = EyeE::OVAL, fc.m_lashes = true, fc.m_browThick = 1.45f, fc.m_browArch = 0.15f, fc.m_browTilt = 0.35f, fc.m_browLen = 1.15f, fc.m_browY = 0.02f;
    fc.m_mouth = MouthE::WIDE, fc.m_smile = 0.5f, fc.m_dimples = true, fc.m_nose = 0.8f, fc.m_noseLong = 0.9f, fc.m_ears = 0.95f, fc.m_blush = 0.85f;
    f.m_bag = { 40, 52, 80, 255 }, f.m_bag2 = { 64, 170, 176, 255 }, f.m_towel = { 250, 210, 80, 255 };
    c.m_style = { 1.2f, 1.08f, 1.1f, HabitE::NECK_ROLL, CelebrateE::LEAP, OhWellE::PUFF };
    OutfitS knit = variant( c, "Kuschelstrick", "Cosy knit" );
    knit.m_top = TopE::SWEATER, knit.m_pattern = 1, knit.m_shirt = { 40, 52, 80, 255 }, knit.m_top2 = { 242, 232, 212, 255 };
    knit.m_legwear = LegwearE::TROUSERS, knit.m_trousers = { 214, 162, 62, 255 }, knit.m_headwear = HeadwearE::BOBBLE, knit.m_cap = { 232, 182, 62, 255 };
    knit.m_headwear2 = { 40, 52, 80, 255 }, knit.m_accessories = ACC_SCARF, knit.m_accessory = { 232, 182, 62, 255 }, knit.m_accessory2 = { 40, 52, 80, 255 };
    knit.m_shoes = { 120, 78, 50, 255 };
    OutfitS tour = variant( c, "Turnier", "Tournament" );
    tour.m_top = TopE::POLO, tour.m_pattern = 0, tour.m_shirt = { 250, 250, 248, 255 }, tour.m_top2 = { 64, 170, 176, 255 };
    tour.m_legwear = LegwearE::TROUSERS, tour.m_trousers = { 40, 52, 80, 255 }, tour.m_headwear = HeadwearE::CAP, tour.m_cap = { 252, 252, 248, 255 };
    tour.m_headwear2 = { 64, 170, 176, 255 }, tour.m_accessories = ACC_SUNGLASSES, tour.m_accessory = { 40, 52, 80, 255 }, tour.m_shoes = { 252, 252, 248, 255 };
    wardrobe( c, "Sportlich", "Sporty", { knit, tour } );
    return c;
}

/** @return a baker with big arms and a bigger laugh */
CharacterS bruno()
{
    CharacterS c;
    c.m_id = "bruno";
    c.m_name = "Bruno";
    c.m_blurbDe = "Bäcker mit kräftigen Armen und großem Lachen";
    c.m_blurbEn = "A baker with strong arms and a big laugh";
    c.m_order = 6;
    c.m_power = 0.72f;
    c.m_accuracy = 0.4f;
    c.m_spin = 0.42f;
    c.m_putting = 0.5f;
    c.m_favourite = FavouriteE::BIG_DRIVE;
    c.m_shirt = { 222, 168, 64, 255 };   // a mustard vest (dark navy melted into his dark hair and skin from afar)
    c.m_trousers = { 84, 84, 92, 255 };
    c.m_cap = { 230, 230, 230, 255 };
    c.m_shoes = { 40, 36, 36, 255 };
    c.m_skin = { 128, 84, 58, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 1.02f, f.m_build = 1.32f, f.m_belly = 0.95f, f.m_legs = 0.46f, f.m_torso = 0.74f, f.m_arms = 0.80f, f.m_hands = 1.15f, f.m_feet = 1.0f;
    f.m_hair = HairE::BUZZED, f.m_hairColor = { 40, 30, 26, 255 };
    f.m_headwear = HeadwearE::NONE;
    f.m_top = TopE::VEST, f.m_top2 = { 246, 236, 214, 255 }, f.m_pattern = 0;
    f.m_iris = { 60, 40, 30, 255 };
    f.m_eyes = 0.94f;
    // Warm eyes, thick arched brows, a big wide smile with dimples and laugh lines, a round nose.
    FaceS &fc = f.m_face;
    fc.m_eye = EyeE::OVAL, fc.m_browThick = 1.6f, fc.m_browArch = 0.8f, fc.m_browTilt = -0.1f, fc.m_browLen = 1.15f, fc.m_browY = 0.06f;
    fc.m_mouth = MouthE::WIDE, fc.m_mouthW = 1.2f, fc.m_smile = 0.85f, fc.m_grin = 0.55f, fc.m_dimples = true, fc.m_nose = 1.55f, fc.m_noseLong = 0.95f, fc.m_ears = 1.05f;
    fc.m_blush = 0.75f, fc.m_wrinkles = 0.3f;
    f.m_bag = { 240, 232, 214, 255 }, f.m_bag2 = { 52, 70, 112, 255 }, f.m_towel = { 176, 64, 52, 255 };   // flour white, a navy trim
    c.m_style = { 0.95f, 0.92f, 0.86f, HabitE::PAT_TUMMY, CelebrateE::LAUGH, OhWellE::NECK_RUB };
    OutfitS rain = variant( c, "Regenzeug", "Rain gear" );
    rain.m_top = TopE::JACKET, rain.m_pattern = 0, rain.m_shirt = { 54, 102, 82, 255 }, rain.m_top2 = { 232, 202, 82, 255 };
    rain.m_headwear = HeadwearE::BUCKET, rain.m_cap = { 54, 102, 82, 255 }, rain.m_headwear2 = { 40, 76, 60, 255 };
    OutfitS bake = variant( c, "Backstubenpause", "Baker's break" );
    bake.m_top = TopE::POLO, bake.m_pattern = 3, bake.m_shirt = { 70, 112, 172, 255 }, bake.m_top2 = { 250, 248, 242, 255 };
    bake.m_legwear = LegwearE::SHORTS, bake.m_trousers = { 182, 172, 152, 255 }, bake.m_socks = { 250, 250, 248, 255 };
    bake.m_headwear = HeadwearE::CAP, bake.m_cap = { 252, 252, 248, 255 }, bake.m_headwear2 = { 70, 112, 172, 255 };
    bake.m_accessories = ACC_BOWTIE, bake.m_accessory = { 200, 56, 52, 255 }, bake.m_accessory2 = { 252, 248, 240, 255 };
    wardrobe( c, "Pullunder", "Sweater vest", { rain, bake } );
    return c;
}

/** @return a ranger who reads the wind like a book */
CharacterS selma()
{
    CharacterS c;
    c.m_id = "selma";
    c.m_name = "Selma";
    c.m_blurbDe = "Försterin, liest den Wind wie ein Buch";
    c.m_blurbEn = "A forest ranger who reads the wind like a book";
    c.m_order = 7;
    c.m_female = true;
    c.m_power = 0.52f;
    c.m_accuracy = 0.56f;
    c.m_spin = 0.52f;
    c.m_putting = 0.52f;
    c.m_favourite = FavouriteE::WIND_READER;
    c.m_shirt = { 120, 190, 160, 255 };
    c.m_trousers = { 96, 80, 62, 255 };
    c.m_cap = { 176, 140, 70, 255 };
    c.m_shoes = { 70, 50, 40, 255 };
    c.m_skin = { 240, 206, 180, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 1.0f, f.m_build = 0.98f, f.m_legs = 0.50f, f.m_torso = 0.70f, f.m_arms = 0.78f;
    f.m_hair = HairE::LONG, f.m_hairColor = { 160, 70, 42, 255 };
    f.m_headwear = HeadwearE::BUCKET, f.m_headwear2 = { 92, 120, 74, 255 };   // a ranger's tan hat with a green band
    f.m_top = TopE::SWEATER, f.m_pattern = 1, f.m_top2 = { 236, 240, 226, 255 };
    f.m_iris = { 70, 136, 92, 255 };
    f.m_eyes = 1.0f;
    // Calm eyes a little apart, auburn brows, freckles, a sly ":3" smile.
    f.m_freckles = true;
    FaceS &fc = f.m_face;
    fc.m_eye = EyeE::OVAL, fc.m_eyeGap = 0.012f, fc.m_lids = 0.14f, fc.m_browThick = 1.1f, fc.m_browArch = 0.5f, fc.m_browTilt = -0.15f, fc.m_browY = 0.04f;
    fc.m_mouth = MouthE::CAT, fc.m_smile = 0.6f, fc.m_nose = 0.95f, fc.m_ears = 0.95f, fc.m_blush = 1.05f;
    f.m_bag = { 184, 98, 58, 255 }, f.m_bag2 = { 236, 224, 196, 255 }, f.m_towel = { 236, 240, 226, 255 };   // rust (Ole's is green)
    c.m_style = { 1.0f, 1.0f, 1.0f, HabitE::WIND_FINGER, CelebrateE::CHAMPION, OhWellE::HANDS_HIPS };
    OutfitS ranger = variant( c, "Försterin", "Ranger" );
    ranger.m_top = TopE::POLO, ranger.m_pattern = 0, ranger.m_shirt = { 122, 132, 82, 255 }, ranger.m_top2 = { 92, 98, 62, 255 };
    ranger.m_trousers = { 112, 88, 62, 255 }, ranger.m_headwear = HeadwearE::CAP, ranger.m_cap = { 178, 152, 102, 255 }, ranger.m_headwear2 = { 122, 132, 82, 255 };
    ranger.m_accessories = ACC_BANDANA, ranger.m_accessory = { 202, 72, 58, 255 }, ranger.m_accessory2 = { 250, 240, 222, 255 };
    OutfitS knit = variant( c, "Zopfmuster", "Cable knit" );
    knit.m_top = TopE::SWEATER, knit.m_pattern = 4, knit.m_shirt = { 238, 230, 210, 255 }, knit.m_top2 = { 204, 192, 166, 255 };
    knit.m_trousers = { 72, 102, 74, 255 }, knit.m_headwear = HeadwearE::BOBBLE, knit.m_cap = { 82, 132, 92, 255 }, knit.m_headwear2 = { 242, 236, 220, 255 };
    knit.m_accessories = ACC_SCARF, knit.m_accessory = { 82, 132, 92, 255 }, knit.m_accessory2 = { 242, 236, 220, 255 };
    wardrobe( c, "Wald und Wiese", "Woods and meadows", { ranger, knit } );
    return c;
}

const CharacterRegistrarS g_ole( &ole );           ///< registers Ole
const CharacterRegistrarS g_tilda( &tilda );       ///< registers Tilda
const CharacterRegistrarS g_hinnerk( &hinnerk );   ///< registers Hinnerk
const CharacterRegistrarS g_mats( &mats );         ///< registers Mats
const CharacterRegistrarS g_frieda( &frieda );     ///< registers Frieda
const CharacterRegistrarS g_juna( &juna );         ///< registers Juna
const CharacterRegistrarS g_bruno( &bruno );       ///< registers Bruno
const CharacterRegistrarS g_selma( &selma );       ///< registers Selma

}   // namespace

CharacterRegistrarS::CharacterRegistrarS( CharacterS ( *make )() )
{
    makers().push_back( make );
}

int characterCount()
{
    return static_cast<int>( characters().size() );
}

int builtinCharacterCount()
{
    return static_cast<int>( builtins().size() );
}

void setCustomCharacters( const std::vector<CharacterS> &custom )
{
    // The outfit choices by id, kept over the change.
    std::vector<std::pair<std::string, int>> keep;
    {
        const std::vector<CharacterS> &c = characters();
        dressedAll();
        for ( size_t i = 0; i < c.size(); ++i ) keep.push_back( { c[i].m_id, selected()[i] } );
    }
    customs() = custom;
    ++g_customGen;
    for ( CharacterS &c : customs() )
    {
        c.m_custom = true;
        if ( c.m_outfits.empty() ) c.m_outfits.push_back( outfitOf( c ) );
    }
    const std::vector<CharacterS> &c = characters();
    selected().assign( c.size(), 0 );
    for ( size_t i = 0; i < c.size(); ++i )
        for ( const auto &[id, o] : keep )
            if ( id == c[i].m_id ) selected()[i] = o;
    rebuildDressed();
}

int baseOutfitCount( int c )
{
    const std::vector<CharacterS> &all = characters();
    if ( all.empty() ) return 1;
    const CharacterS &ch = all[std::clamp( c, 0, static_cast<int>( all.size() ) - 1 )];
    int n = 0;
    for ( const OutfitS &o : ch.m_outfits ) n += o.m_reward < 0 ? 1 : 0;
    return std::max( 1, n );
}

int outfitReward( int c, int outfit )
{
    const std::vector<CharacterS> &all = characters();
    if ( all.empty() ) return -1;
    const CharacterS &ch = all[std::clamp( c, 0, static_cast<int>( all.size() ) - 1 )];
    if ( outfit < 0 || outfit >= static_cast<int>( ch.m_outfits.size() ) ) return -1;
    return ch.m_outfits[outfit].m_reward;
}

bool outfitAvailable( int c, int outfit )
{
    const int r = outfitReward( c, outfit );
    return r < 0 || albumRewardOpen( r );
}

int nextOutfit( int c, int from, int d )
{
    const int n = outfitCount( c );
    int       o = std::clamp( from, 0, n - 1 );
    for ( int k = 0; k < n; ++k )
    {
        o = ( ( o + ( d == 0 ? 1 : d ) ) % n + n ) % n;
        if ( outfitAvailable( c, o ) ) return o;
    }
    return from;
}

void wearReward( OutfitS &o, int reward )
{
    const AlbumRewardS &w = albumReward( reward );
    o.m_nameDe = w.m_nameDe, o.m_nameEn = w.m_nameEn;
    o.m_reward = reward;
    switch ( reward )
    {
    case REWARD_EARHAT:
        o.m_headwear = HeadwearE::EARHAT, o.m_cap = { 178, 96, 52, 255 }, o.m_headwear2 = { 246, 226, 196, 255 };
        break;
    case REWARD_SOUWESTER:
        o.m_headwear = HeadwearE::SOUWESTER, o.m_cap = { 252, 206, 58, 255 }, o.m_headwear2 = { 232, 160, 48, 255 };
        break;
    case REWARD_SKIPPER:
        o.m_headwear = HeadwearE::SKIPPER, o.m_cap = { 248, 248, 244, 255 }, o.m_headwear2 = { 48, 62, 96, 255 };
        break;
    case REWARD_ACORNS:
        o.m_top = TopE::SWEATER, o.m_pattern = 5, o.m_shirt = { 222, 170, 84, 255 }, o.m_top2 = { 118, 78, 44, 255 };
        break;
    case REWARD_EDELWEISS: o.m_accessories |= ACC_EDELWEISS; break;
    case REWARD_BLOSSOM: o.m_accessories |= ACC_BLOSSOM; break;
    case REWARD_WOOLHAT:
        o.m_headwear = HeadwearE::WOOLHAT, o.m_cap = { 236, 228, 212, 255 }, o.m_headwear2 = { 170, 96, 160, 255 };
        break;
    case REWARD_STRAWHAT:
        o.m_headwear = HeadwearE::STRAWHAT, o.m_cap = { 232, 204, 136, 255 }, o.m_headwear2 = { 96, 140, 60, 255 };
        break;
    case REWARD_ANGLER_HAT:
        o.m_headwear = HeadwearE::ANGLER, o.m_cap = { 150, 146, 96, 255 }, o.m_headwear2 = { 96, 66, 44, 255 };
        break;
    case REWARD_TOUR_SCARF:
        o.m_accessories = ( o.m_accessories & ~( ACC_SCARF | ACC_BOWTIE | ACC_BANDANA ) ) | ACC_SCARF;
        o.m_accessory = { 40, 118, 84, 255 }, o.m_accessory2 = { 250, 206, 92, 255 };
        break;
    default: break;
    }
}

const CharacterS &character( int i )
{
    static const CharacterS none = averageCharacter();
    const std::vector<CharacterS> &c = dressedAll();
    if ( c.empty() ) return none;
    return c[std::clamp( i, 0, static_cast<int>( c.size() ) - 1 )];
}

CharacterS averageCharacter()
{
    CharacterS c;
    c.m_id = "average";
    c.m_name = "Average";
    c.m_outfits.push_back( outfitOf( c ) );
    return c;
}

int outfitCount( int c )
{
    const std::vector<CharacterS> &all = characters();
    if ( all.empty() ) return 1;
    return std::max( 1, static_cast<int>( all[std::clamp( c, 0, static_cast<int>( all.size() ) - 1 )].m_outfits.size() ) );
}

const std::string &outfitName( int c, int outfit, bool german )
{
    static const std::string none;
    const std::vector<CharacterS> &all = characters();
    if ( all.empty() ) return none;
    const CharacterS &ch = all[std::clamp( c, 0, static_cast<int>( all.size() ) - 1 )];
    if ( ch.m_outfits.empty() ) return none;
    const OutfitS &o = ch.m_outfits[std::clamp( outfit, 0, static_cast<int>( ch.m_outfits.size() ) - 1 )];
    return german ? o.m_nameDe : o.m_nameEn;
}

void setCharacterOutfit( int c, int outfit )
{
    std::vector<CharacterS> &d = dressedAll();
    if ( d.empty() ) return;
    c = std::clamp( c, 0, static_cast<int>( d.size() ) - 1 );
    outfit = std::clamp( outfit, 0, outfitCount( c ) - 1 );
    if ( !outfitAvailable( c, outfit ) ) outfit = 0;   // an album reward not (or no longer) open
    if ( selected()[c] == outfit ) return;
    selected()[c] = outfit;
    d[c] = dressed( characters()[c], outfit );
}

int characterOutfit( int c )
{
    dressedAll();
    if ( selected().empty() ) return 0;
    return selected()[std::clamp( c, 0, static_cast<int>( selected().size() ) - 1 )];
}

int playerOutfit( const int chars[4], const int wish[4], int p )
{
    p = std::clamp( p, 0, 3 );
    const int c = chars[p], n = outfitCount( c ), own = characterOutfit( c );
    if ( p == 0 ) return own;
    if ( wish[p] >= 0 ) return std::clamp( wish[p], 0, n - 1 );
    (void)n;
    int same = 0;
    for ( int q = 0; q < p; ++q ) same += chars[q] == c ? 1 : 0;
    if ( same == 0 ) return own;
    const int base = baseOutfitCount( c );   // the automatic choice stays among its own outfits
    return ( ( own < base ? own : 0 ) + same ) % base;
}

CharacterS dressed( const CharacterS &base, int outfit )
{
    CharacterS c = base;
    if ( c.m_outfits.empty() ) return c;
    outfit = std::clamp( outfit, 0, static_cast<int>( c.m_outfits.size() ) - 1 );
    const OutfitS &o = c.m_outfits[outfit];
    FigureS       &f = c.m_figure;
    c.m_outfit = outfit;
    c.m_shirt = o.m_shirt, c.m_trousers = o.m_trousers, c.m_cap = o.m_cap, c.m_shoes = o.m_shoes;
    f.m_headwear = o.m_headwear, f.m_headwear2 = o.m_headwear2, f.m_top = o.m_top, f.m_pattern = o.m_pattern, f.m_top2 = o.m_top2;
    f.m_legwear = o.m_legwear, f.m_socks = o.m_socks, f.m_glove = o.m_glove;
    f.m_accessories = o.m_accessories, f.m_accessory = o.m_accessory, f.m_accessory2 = o.m_accessory2;
    return c;
}

OutfitS outfitOf( const CharacterS &c )
{
    const FigureS &f = c.m_figure;
    OutfitS        o;
    if ( !c.m_outfits.empty() ) o.m_nameDe = c.m_outfits[0].m_nameDe, o.m_nameEn = c.m_outfits[0].m_nameEn;
    else o.m_nameDe = "Klassisch", o.m_nameEn = "Classic";
    o.m_shirt = c.m_shirt, o.m_trousers = c.m_trousers, o.m_cap = c.m_cap, o.m_shoes = c.m_shoes;
    o.m_headwear = f.m_headwear, o.m_headwear2 = f.m_headwear2, o.m_top = f.m_top, o.m_pattern = f.m_pattern, o.m_top2 = f.m_top2;
    o.m_legwear = f.m_legwear, o.m_socks = f.m_socks, o.m_glove = f.m_glove;
    o.m_accessories = f.m_accessories, o.m_accessory = f.m_accessory, o.m_accessory2 = f.m_accessory2;
    return o;
}

}   // namespace evergreen
