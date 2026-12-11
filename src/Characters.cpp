/**
 * @file Characters.cpp
 * @brief The character registry and the eight golfers.
 * @author Rene Weller
 */
#include "Characters.h"

#include <algorithm>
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

/** @return the characters, built on first use, sorted */
const std::vector<CharacterS> &characters()
{
    static std::vector<CharacterS> c;
    static bool                    built = false;
    if ( !built )
    {
        built = true;
        for ( auto make : makers() ) c.push_back( make() );
        std::stable_sort( c.begin(), c.end(), []( const CharacterS &a, const CharacterS &b ) { return a.m_order < b.m_order; } );
    }
    return c;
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
    c.m_shirt = { 238, 128, 142, 255 };
    c.m_trousers = { 108, 86, 140, 255 };
    c.m_cap = { 252, 252, 248, 255 };
    c.m_shoes = { 150, 92, 120, 255 };
    c.m_skin = { 228, 178, 140, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 1.0f, f.m_build = 0.92f, f.m_legs = 0.46f, f.m_torso = 0.64f, f.m_arms = 0.74f, f.m_hands = 0.92f, f.m_feet = 0.85f;
    f.m_hair = HairE::PONYTAIL, f.m_hairColor = { 112, 64, 38, 255 };
    f.m_headwear = HeadwearE::CAP, f.m_headwear2 = { 238, 128, 142, 255 };
    f.m_top2 = { 252, 252, 248, 255 }, f.m_legwear = LegwearE::SKIRT;
    f.m_freckles = true, f.m_iris = { 84, 120, 70, 255 };
    f.m_eyes = 1.05f;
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
    c.m_shirt = { 64, 112, 84, 255 };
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
    c.m_shirt = { 96, 178, 112, 255 };
    c.m_trousers = { 70, 96, 150, 255 };
    c.m_cap = { 222, 70, 64, 255 };
    c.m_shoes = { 236, 236, 232, 255 };
    c.m_skin = { 242, 204, 172, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 0.96f, f.m_build = 0.86f, f.m_legs = 0.36f, f.m_torso = 0.54f, f.m_arms = 0.62f, f.m_hands = 0.9f, f.m_feet = 0.85f;
    f.m_hair = HairE::PARTED, f.m_hairColor = { 232, 190, 100, 255 };
    f.m_headwear = HeadwearE::CAP, f.m_headwear2 = { 250, 250, 250, 255 };
    f.m_pattern = 1, f.m_top2 = { 250, 248, 236, 255 }, f.m_legwear = LegwearE::SHORTS;
    f.m_freckles = true, f.m_iris = { 70, 120, 170, 255 };
    f.m_eyes = 1.12f;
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
    c.m_shirt = { 64, 170, 176, 255 };
    c.m_trousers = { 246, 244, 236, 255 };
    c.m_cap = { 40, 52, 80, 255 };
    c.m_shoes = { 250, 210, 80, 255 };
    c.m_skin = { 178, 122, 86, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 0.98f, f.m_build = 0.9f, f.m_legs = 0.50f, f.m_torso = 0.66f, f.m_arms = 0.76f;
    f.m_hair = HairE::LONG, f.m_hairColor = { 44, 32, 30, 255 };
    f.m_headwear = HeadwearE::VISOR, f.m_headwear2 = { 40, 52, 80, 255 };
    f.m_top2 = { 40, 52, 80, 255 }, f.m_legwear = LegwearE::SHORTS, f.m_socks = { 250, 250, 250, 255 };
    f.m_iris = { 70, 44, 30, 255 };
    f.m_eyes = 1.06f;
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
    c.m_shirt = { 52, 70, 112, 255 };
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
    c.m_shirt = { 120, 190, 160, 255 };
    c.m_trousers = { 96, 80, 62, 255 };
    c.m_cap = { 176, 140, 70, 255 };
    c.m_shoes = { 70, 50, 40, 255 };
    c.m_skin = { 240, 206, 180, 255 };
    FigureS &f = c.m_figure;
    f.m_head = 1.0f, f.m_build = 0.98f, f.m_legs = 0.50f, f.m_torso = 0.70f, f.m_arms = 0.78f;
    f.m_hair = HairE::LONG, f.m_hairColor = { 160, 70, 42, 255 };
    f.m_headwear = HeadwearE::NONE;
    f.m_top = TopE::SWEATER, f.m_pattern = 1, f.m_top2 = { 236, 240, 226, 255 };
    f.m_iris = { 70, 120, 90, 255 };
    f.m_eyes = 1.0f;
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

const CharacterS &character( int i )
{
    static const CharacterS none = averageCharacter();
    const std::vector<CharacterS> &c = characters();
    if ( c.empty() ) return none;
    return c[std::clamp( i, 0, static_cast<int>( c.size() ) - 1 )];
}

CharacterS averageCharacter()
{
    CharacterS c;
    c.m_id = "average";
    c.m_name = "Average";
    return c;
}

}   // namespace evergreen
