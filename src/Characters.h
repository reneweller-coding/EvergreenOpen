/**
 * @file Characters.h
 * @brief The golfers: names, stats and colours, in a registry that every character file adds to.
 *
 * Adding a character: in any .cpp (e.g. src/Characters_<Name>.cpp), define a function returning a CharacterS and a
 * static CharacterRegistrarS with it. The order field sorts the select screen.
 *
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <string>

namespace evergreen
{

/** @brief A golfer. */
struct CharacterS
{
    std::string m_id;                        ///< short id (settings, unlocks)
    std::string m_name;                      ///< shown name (the same in both languages)
    std::string m_blurbDe;                   ///< a line about them (German)
    std::string m_blurbEn;                   ///< ... (English)
    int         m_order = 0;                 ///< sorts the registry
    bool        m_female = false;            ///< which body
    float       m_power = 0.5f;              ///< 0..1: distance (0.5 average: the driver carries 230 m)
    float       m_accuracy = 0.5f;           ///< 0..1: the meter's window
    float       m_spin = 0.5f;               ///< 0..1: how much spin the impact point gives
    float       m_putting = 0.5f;            ///< 0..1: the putting window
    Color       m_shirt = { 70, 130, 200, 255 };     ///< shirt
    Color       m_trousers = { 230, 225, 210, 255 }; ///< trousers
    Color       m_cap = { 240, 240, 240, 255 };      ///< cap
    Color       m_shoes = { 245, 245, 245, 255 };    ///< shoes
    Color       m_skin = { 224, 178, 140, 255 };     ///< skin of the arms (the face keeps the body's texture)
};

/** @brief Registers a character from a static object. */
struct CharacterRegistrarS
{
    /**
     * @brief Registers.
     * @param[in] make  builds the character
     */
    explicit CharacterRegistrarS( CharacterS ( *make )() );
};

/** @return how many characters there are */
int characterCount();

/**
 * @param[in] i  0 .. characterCount() - 1 (clamped)
 * @return the character
 */
const CharacterS &character( int i );

/** @return the average golfer, for the checks */
CharacterS averageCharacter();

}   // namespace evergreen
