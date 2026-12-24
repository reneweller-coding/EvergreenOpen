/**
 * @file CrowdWear.h
 * @brief What the spectators wear and carry: every one's own hair, clothes and face, dressed for the season, the weather,
 *        the night and the feasts (scarves, umbrellas, lanterns, pointed caps). Window-free; CrowdLayer.cpp turns it into
 *        a row of the crowd's palette and into the meshes to draw (CrowdMesh.h).
 * @author Rene Weller
 */
#pragma once

#include "Characters.h"
#include "Crowd.h"

namespace evergreen
{

/** @brief The hair's meshes. */
enum class CrowdHairE : int
{
    SHORT = 0,   ///< short, a side parting
    BOB,         ///< to the chin, a fringe
    LONG,        ///< to the shoulders
    BUNS,        ///< two buns
    TAIL,        ///< a ponytail
    CURLS,       ///< a cloud of curls
    RIM,         ///< bald on top, a wreath of hair
    COUNT        ///< how many
};

/** @brief The hats' meshes. */
enum class CrowdHatE : int
{
    NONE = 0,   ///< bare-headed
    CAP,        ///< a baseball cap
    BOBBLE,     ///< a knitted hat with a bobble
    STRAW,      ///< a straw hat
    BUCKET,     ///< a soft hat with a brim all round (rain, sun)
    FLATCAP,    ///< a flat cap
    POINTED,    ///< a pointed cap with a bobble (Christmas time)
    PARTY,      ///< a paper cone (New Year's Eve, the birthday)
    MUFFS,      ///< ear muffs
    COUNT       ///< how many
};

/** @brief From the hips down. */
enum class CrowdLegsE : int
{
    TROUSERS = 0,   ///< long trousers
    SHORTS,         ///< above the knee
    SKIRT,          ///< a flared skirt
    SITTING,        ///< cross-legged on the blanket
    COUNT           ///< how many
};

/** @brief What a hand carries. */
enum class CrowdPropE : int
{
    NONE = 0,   ///< nothing
    FLAG,       ///< a little flag
    CUP,        ///< a cup of tea
    UMBRELLA,   ///< an umbrella
    LANTERN,    ///< a small lantern (dusk, night)
    PAPER,      ///< a paper lantern on a stick (the lantern festival)
    COUNT       ///< how many
};

/// The palette's columns: a colour each, then the face's numbers (CrowdShaders.h reads them by these places).
enum CrowdRoleE : int
{
    ROLE_SKIN = 0,   ///< the skin
    ROLE_HAIR,       ///< hair, beard
    ROLE_TOP,        ///< the top
    ROLE_TOP2,       ///< its second colour
    ROLE_LEGS,       ///< trousers, skirt
    ROLE_SHOES,      ///< shoes
    ROLE_HAT,        ///< the hat
    ROLE_HAT2,       ///< its second colour
    ROLE_ACC,        ///< scarf, glasses
    ROLE_ACC2,       ///< the scarf's second colour
    ROLE_PROP,       ///< what the hand carries
    ROLE_PROP2,      ///< its second colour
    ROLE_IRIS,       ///< the eyes
    ROLE_BROW,       ///< the brows
    ROLE_HAND,       ///< the hands (mittens)
    ROLE_SHIN,       ///< bare legs, tights
    ROLE_DATA0,      ///< the eyes' size (128: 1), their shape, the mouth's style, sleepy lids
    ROLE_DATA1,      ///< freckles, wrinkles, lashes, the mouth's width (128: 1)
    ROLE_DATA2,      ///< the top's pattern, a rain jacket, a beard, lit by the own lantern (1) or a neighbour's (2)
    ROLE_COUNT       ///< the palette's width
};

/** @brief A spectator, dressed. */
struct CrowdWearS
{
    CrowdHairE m_hair = CrowdHairE::SHORT;      ///< the hair
    CrowdHatE  m_hat = CrowdHatE::NONE;         ///< on the head
    CrowdLegsE m_legs = CrowdLegsE::TROUSERS;   ///< from the hips down
    CrowdPropE m_prop = CrowdPropE::NONE;       ///< in the right hand
    bool       m_sleeves = false;               ///< long sleeves
    bool       m_scarf = false;                 ///< a scarf
    bool       m_glasses = false;               ///< glasses
    bool       m_beard = false;                 ///< a beard
    float      m_smile = 0.7f;                  ///< the smile at rest
    Color      m_colors[ROLE_COUNT] = {};       ///< the palette's row
};

/** @brief What the day asks for. */
struct CrowdDayS
{
    int   m_season = 1;                    ///< SeasonE as a number
    bool  m_rain = false;                  ///< it rains (or drizzles)
    bool  m_dark = false;                  ///< dusk or night: lanterns
    bool  m_xmas = false;                  ///< Christmas time in the snow: pointed caps
    bool  m_newYear = false;               ///< New Year's Eve: paper hats
    bool  m_easter = false;                ///< Easter: spring colours
    bool  m_lanterns = false;              ///< the lantern festival: paper lanterns
    bool  m_birthday = false;              ///< the player's birthday: paper hats
    Color m_flag{ 232, 96, 86, 255 };      ///< the flags' colour (the player's shirt)
    Color m_flag2{ 250, 246, 236, 255 };   ///< ... their second one

    bool operator==( const CrowdDayS &o ) const;
};

/** @return what is asked for now (Season.h, Weather.h, Feasts.h), without the flags' colours */
CrowdDayS crowdDay();

/**
 * @brief Dresses a spectator.
 * @param[in] p      the person
 * @param[in] day    the day
 * @param[in] rival  the rival standing in their place (rivalCharacter()), or nullptr
 * @return what they wear
 */
CrowdWearS crowdWear( const CrowdPersonS &p, const CrowdDayS &day, const CharacterS *rival );

/** @return a dog's coat and collar as a palette row */
CrowdWearS crowdDogWear( unsigned seed );

}   // namespace evergreen
