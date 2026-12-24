/**
 * @file CharacterEditor.h
 * @brief "Eigene Figur": the custom golfers. A custom golfer is a short list of choices (body, face, hair, clothes,
 *        habits, stats as points from a fixed budget) that builds a CharacterS from the same parameters the built-in
 *        golfers use. Up to four are kept in the settings (keys custom0..custom3, compact: "1|Name|3.2.0.1...", the
 *        choices in FieldE's order) and appended to the character registry after the built-in ones (ids custom0 ...).
 *
 * The menu's editor page (MenuEditor.cpp) shows one row per field; the album rewards (CritterAlbum.h) are choices of
 * the headwear, the pattern and the accessory, open when earned or with "Alles freigeschaltet".
 *
 * @author Rene Weller
 */
#pragma once

#include "Characters.h"
#include "Config.h"

#include <string>
#include <vector>

namespace evergreen
{

/// How many custom golfers can be kept.
constexpr int CustomSlots = 4;

/// The stats: each 0..StatMaxPoints points; one point is StatStep on top of StatBase; StatBudget points in all.
constexpr int   StatMaxPoints = 10;
constexpr int   StatBudget = 22;
constexpr float StatBase = 0.30f;
constexpr float StatStep = 0.04f;

/// The longest name.
constexpr int NameMax = 12;

/** @brief What the editor lets choose (the order is the saved form's: append, never reorder). */
enum class FieldE : int
{
    BUILD = 0,   ///< the skeleton: broad or slender
    HEIGHT,      ///< 5 steps
    ROUND,       ///< the girth, 5 steps
    HEAD,        ///< the head's size, 5 steps
    LIMBS,       ///< arms and legs shorter or longer, 5 steps
    BELLY,       ///< the tummy, 5 steps
    SKIN,        ///< a friendly palette
    EYES,        ///< the eyes' shape (with lashes, sleepy)
    EYE_SIZE,    ///< 5 steps
    IRIS,        ///< the eyes' colour
    BROWS,       ///< the brows' style
    MOUTH,       ///< the mouth's style
    SMILE,       ///< the smile at rest
    CHEEKS,      ///< rosy, freckles, dimples
    NOSE,        ///< the nose's style
    EARS,        ///< the ears' size
    GLASSES,     ///< none, round glasses, sunglasses up
    LINES,       ///< laugh lines
    HAIR,        ///< HairE
    HAIR_COLOR,  ///< the hair's (and brows', beard's) colour
    BEARD,       ///< none, short, full
    HEADWEAR,    ///< HeadwearE (the last three are album rewards)
    HAT_COLOR,   ///< the headwear's colour
    HAT_COLOR2,  ///< ... its second colour
    TOP,         ///< TopE
    PATTERN,     ///< 0..5 (5 the acorns, an album reward)
    TOP_COLOR,   ///< the top's colour
    TOP_COLOR2,  ///< ... its second colour
    LEGWEAR,     ///< LegwearE
    LEG_COLOR,   ///< trousers, shorts, skirt
    SOCKS,       ///< the socks' colour
    SHOES,       ///< the shoes' colour
    GLOVE,       ///< the glove's colour
    ACCESSORY,   ///< none, scarf, bow tie, neckerchief, edelweiss pin, blossom clip, tour scarf (the last three album rewards)
    ACC_COLOR,   ///< the accessory's colour
    BAG,         ///< the golf bag's colour
    HABIT,       ///< HabitE
    CELEBRATE,   ///< CelebrateE
    OHWELL,      ///< OhWellE
    POWER,       ///< points
    ACCURACY,    ///< points
    SPIN,        ///< points
    PUTTING,     ///< points
    FAVOURITE,   ///< the shot of its own: FavouriteE minus one (Favourite.h)
    COUNT        ///< how many
};

/// How many fields.
constexpr int FieldCount = static_cast<int>( FieldE::COUNT );

/** @brief A custom golfer as the editor keeps it. */
struct CustomS
{
    std::string m_name = "Kim";        ///< shown name (letters, digits, space, '-', '.')
    int         m_v[FieldCount] = {};  ///< the choice per field
};

/**
 * @param[in] f  a field
 * @return how many choices it has (points: StatMaxPoints + 1)
 */
int fieldChoices( FieldE f );

/**
 * @param[in] f  a field
 * @return its row's label (in the current language)
 */
std::string fieldLabel( FieldE f );

/**
 * @param[in] f  a field
 * @param[in] v  a choice
 * @return the choice's name (in the current language)
 */
std::string choiceName( FieldE f, int v );

/**
 * @param[in] f  a field
 * @param[in] v  a choice
 * @return the colour the choice shows as a chip (alpha 0: none)
 */
Color choiceColor( FieldE f, int v );

/**
 * @param[in] f  a field
 * @param[in] v  a choice
 * @return the album reward the choice is (AlbumRewardE), or -1
 */
int choiceReward( FieldE f, int v );

/**
 * @param[in] f  a field
 * @return a stat's field (POWER .. PUTTING)
 */
inline bool isStat( FieldE f )
{
    return f >= FieldE::POWER && f <= FieldE::PUTTING;
}

/**
 * @param[in] c  a custom golfer
 * @return the points not yet given to a stat
 */
int pointsLeft( const CustomS &c );

/**
 * @brief Steps a field: wraps round the choices, skips album rewards that are not open; a stat moves by one point
 *        within 0..StatMaxPoints and the budget.
 * @param[in,out] c  the custom golfer
 * @param[in]     f  the field
 * @param[in]     d  -1, 0 (= +1), +1
 * @return it changed
 */
bool stepField( CustomS &c, FieldE f, int d );

/**
 * @param[in] seed  any number
 * @return a random, well-matched golfer (colours that go together, the budget spent; no locked rewards)
 */
CustomS randomCustom( unsigned seed );

/**
 * @param[in] c  a custom golfer
 * @return the compact text kept in the settings ("1|Name|v0.v1...")
 */
std::string customToText( const CustomS &c );

/**
 * @brief Reads the compact text (choices clamped, the stats brought within the budget).
 * @param[in]  text  as customToText() writes it
 * @param[out] c     the custom golfer
 * @return the text was valid
 */
bool customFromText( const std::string &text, CustomS &c );

/**
 * @param[in] c   a custom golfer
 * @param[in] id  the id it gets ("custom0" ... or "draft" for the editor's preview)
 * @return the character
 */
CharacterS buildCustom( const CustomS &c, const std::string &id );

/**
 * @brief Puts the settings' custom golfers into the character registry (after the built-in ones; the slots in use
 *        are always the first ones).
 * @param[in] s  the settings
 */
void customLoadAll( const SettingsS &s );

/** @return how many custom golfers the settings keep */
int customCount( const SettingsS &s );

/**
 * @brief Removes a custom golfer: the later ones move up a slot (their ids with them), the players who had it get
 *        the first golfer, the others keep theirs.
 * @param[in,out] s     the settings
 * @param[in]     slot  0..CustomSlots - 1
 */
void customRemove( SettingsS &s, int slot );

/**
 * @brief Makes a name a valid one (allowed letters, at most NameMax, not empty).
 * @param[in] name  UTF-8
 * @return the name
 */
std::string cleanName( const std::string &name );

}   // namespace evergreen
