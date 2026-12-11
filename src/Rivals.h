/**
 * @file Rivals.h
 * @brief The computer rivals: sixteen friendly golfers with a name, a one-line personality, a skill level and a style
 *        (long hitter, short-game artist, steady, streaky), each wearing one of the eight characters' looks in their
 *        own colours. The tournament's field, the match-play opponent and the career's tour come from here.
 *
 * Adding rivals: a function returning a list of RivalS, registered with `const RivalRegistrarS g_x( &makeList );`.
 *
 * @author Rene Weller
 */
#pragma once

#include "Autopilot.h"
#include "Characters.h"

#include <string>
#include <vector>

namespace evergreen
{

/** @brief How a rival's game leans. */
enum class RivalStyleE : int
{
    LONG = 0,     ///< a long hitter: further off the tee, a little wilder
    SHORT_GAME,   ///< a short-game artist: soft hands round the green and on it
    STEADY,       ///< steady: hardly a mistake, never spectacular
    STREAKY,      ///< streaky: hot and cold from hole to hole
    COUNT         ///< how many
};

/**
 * @param[in] s  a style
 * @return its name (German or English by the language)
 */
const char *rivalStyleName( RivalStyleE s );

/** @brief A rival. */
struct RivalS
{
    std::string m_id;                ///< short id (settings, career)
    std::string m_nameDe;            ///< shown name (German)
    std::string m_nameEn;            ///< ... (English; mostly the same)
    std::string m_lineDe;            ///< a line about them (German)
    std::string m_lineEn;            ///< ... (English)
    std::string m_look;              ///< the character whose look they wear (its id)
    SkillLevelE m_level = SkillLevelE::CLUB;   ///< how well they play (also the career's tier)
    float       m_skillShift = 0.0f; ///< a little above or below the level's skill
    RivalStyleE m_style = RivalStyleE::STEADY; ///< how their game leans
    Color       m_shirt = { 200, 200, 200, 255 };     ///< their colours
    Color       m_trousers = { 80, 80, 90, 255 };     ///< ...
    Color       m_cap = { 240, 240, 240, 255 };       ///< ...
    Color       m_accent = { 250, 250, 250, 255 };    ///< collar, stripes, bobble
    int         m_order = 0;         ///< sorts the list
};

/** @brief Registers a list of rivals from a static object. */
struct RivalRegistrarS
{
    /**
     * @brief Registers.
     * @param[in] make  builds the list (called once, the first time the registry is used)
     */
    explicit RivalRegistrarS( std::vector<RivalS> ( *make )() );
};

/** @return how many rivals there are */
int rivalCount();

/**
 * @param[in] i  0 .. rivalCount() - 1 (clamped)
 * @return the rival
 */
const RivalS &rival( int i );

/**
 * @param[in] id  a rival's id
 * @return its index, or -1
 */
int rivalIndex( const std::string &id );

/**
 * @param[in] i  a rival
 * @return the shown name in the current language
 */
const char *rivalName( int i );

/**
 * @param[in] i  a rival
 * @return the golfer they play as: the look's character with their colours, name and stats leaning by style
 */
CharacterS rivalCharacter( int i );

/**
 * @param[in] i  a rival
 * @return their skill 0..1
 */
float rivalSkill( int i );

/**
 * @param[in] i     a rival
 * @param[in] seed  the errors' seed
 * @return their computer golfer (skill and style set)
 */
Autopilot rivalPilot( int i, unsigned seed );

/**
 * @param[in] id  a character's id
 * @return its index in the character registry, or -1
 */
int characterIndexOf( const std::string &id );

}   // namespace evergreen
