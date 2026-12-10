/**
 * @file Characters.cpp
 * @brief The character registry and the two placeholder golfers of the foundation.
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

/** @return a calm all-rounder who hits it a long way */
CharacterS ole()
{
    CharacterS c;
    c.m_id = "ole";
    c.m_name = "Ole";
    c.m_blurbDe = "Gemütlicher Riese mit dem langen Drive";
    c.m_blurbEn = "A gentle giant with a long drive";
    c.m_order = 0;
    c.m_female = false;
    c.m_power = 0.62f;
    c.m_accuracy = 0.45f;
    c.m_spin = 0.45f;
    c.m_putting = 0.5f;
    c.m_shirt = { 74, 140, 210, 255 };
    c.m_trousers = { 236, 228, 206, 255 };
    c.m_cap = { 240, 186, 60, 255 };
    c.m_shoes = { 250, 250, 248, 255 };
    c.m_skin = { 232, 190, 152, 255 };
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
    c.m_accuracy = 0.62f;
    c.m_spin = 0.58f;
    c.m_putting = 0.62f;
    c.m_shirt = { 236, 120, 130, 255 };
    c.m_trousers = { 60, 80, 120, 255 };
    c.m_cap = { 250, 250, 245, 255 };
    c.m_shoes = { 250, 250, 248, 255 };
    c.m_skin = { 206, 156, 118, 255 };
    return c;
}

const CharacterRegistrarS g_ole( &ole );       ///< registers Ole
const CharacterRegistrarS g_tilda( &tilda );   ///< registers Tilda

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
