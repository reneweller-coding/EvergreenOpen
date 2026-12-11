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

/** @brief Hair styles (meshes riding on the head). */
enum class HairE : int
{
    NONE = 0,   ///< bald
    BUZZED,     ///< cropped short
    PARTED,     ///< short with a side parting
    LONG,       ///< long, to the shoulders
    BUNS,       ///< two buns
    PONYTAIL    ///< cropped (the female crop) with a ponytail
};

/** @brief What is on the head. */
enum class HeadwearE : int
{
    NONE = 0,   ///< nothing
    CAP,        ///< a baseball cap
    VISOR,      ///< a sun visor (the hair shows on top)
    BOBBLE,     ///< a knitted hat with a bobble
    FLATCAP     ///< a flat tweed cap
};

/** @brief The top. */
enum class TopE : int
{
    POLO = 0,   ///< short sleeves and a collar
    SWEATER,    ///< long sleeves
    VEST        ///< a sleeveless pullover over a polo
};

/** @brief The legs. */
enum class LegwearE : int
{
    TROUSERS = 0,   ///< long trousers
    SHORTS,         ///< above the knee, with socks
    SKIRT,          ///< a flared skirt, with socks
    PLUSFOURS       ///< knee breeches with long socks
};

/**
 * @brief How a golfer looks: a round toy figure (FigureBody.h) on the shared skeleton, its joints moved to these
 *        proportions ("length" factors on the skeleton's bones, "girth" across), and the outfit.
 */
struct FigureS
{
    float     m_head = 1.0f;      ///< the head's size (1: a ball of 0.2 m radius)
    float     m_hands = 1.0f;     ///< the mittens' size
    float     m_feet = 0.9f;      ///< the shoes' size
    float     m_legs = 0.46f;     ///< the legs' length (on the skeleton's)
    float     m_arms = 0.76f;     ///< the arms' length
    float     m_torso = 0.68f;    ///< the spine's length
    float     m_build = 1.0f;     ///< the torso's and limbs' girth (round > 1)
    float     m_belly = 0.0f;     ///< 0..1: a round tummy
    HairE     m_hair = HairE::PARTED;            ///< hair style
    float     m_beard = 0.0f;                    ///< a beard: 0 none .. 1 a full one from ear to ear
    Color     m_hairColor = { 92, 62, 40, 255 };  ///< hair, brows, beard
    HeadwearE m_headwear = HeadwearE::CAP;       ///< on the head
    Color     m_headwear2 = { 250, 250, 250, 255 }; ///< second colour of the headwear (bobble, peak, band)
    TopE      m_top = TopE::POLO;                ///< the top
    int       m_pattern = 0;                     ///< the top's pattern: 0 plain, 1 stripes, 2 argyle
    Color     m_top2 = { 250, 250, 250, 255 };    ///< the second colour of the top (collar, stripes, the polo under a vest)
    LegwearE  m_legwear = LegwearE::TROUSERS;    ///< the legs
    Color     m_socks = { 250, 250, 250, 255 };   ///< socks (with shorts, a skirt, plus fours)
    Color     m_glove = { 252, 252, 248, 255 };   ///< the glove on the lead hand
    Color     m_iris = { 92, 64, 40, 255 };       ///< the eyes
    bool      m_glasses = false;                 ///< round glasses
    bool      m_freckles = false;                ///< freckles on the cheeks
    float     m_eyes = 1.0f;                     ///< the eyes' size
};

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
    Color       m_skin = { 224, 178, 140, 255 };     ///< skin
    FigureS     m_figure;                            ///< proportions, hair, outfit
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
