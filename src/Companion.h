/**
 * @file Companion.h
 * @brief The caddie companions (PLAN_0.5 1A): a dachshund, a badger, a fox cub, a hedgehog, a duck and a lamb, one
 *        chosen per character (settings "companion:<character id>"). The dachshund is always there; the others come
 *        when their kind is in the animal album (or with "Alles freigeschaltet"). What a companion does each frame is
 *        decided from a CompanionFrameS the game fills (Game::companionFrame(), GameCompanion.cpp) and carried out by
 *        the critter layer (Critter_Caddie.cpp). Pure presentation: a companion never touches the ball or the score.
 *
 * This header needs no GPU and no critter types: the menu, the settings and the decor seam include it.
 *
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Config.h"

#include <raylib.h>

#include <string>

namespace evergreen
{

/** @brief The companions, in the menu's order (the settings keep the number: append, never reorder). */
enum class CompanionE : int
{
    DACHSHUND = 0,   ///< the caddie dachshund (always there)
    BADGER,          ///< a round little badger
    FOX_CUB,         ///< a fox cub
    HEDGEHOG,        ///< a hedgehog
    DUCK,            ///< a duck that waddles along
    LAMB,            ///< a lamb
    COUNT            ///< how many
};

/** @brief What the menu and the album know of a companion. */
struct CompanionInfoS
{
    const char *m_id;        ///< short id ("dachshund", "badger" ...; --critter-closeup caddie:<id>)
    const char *m_nameDe;    ///< name (German)
    const char *m_nameEn;    ///< ... (English)
    const char *m_descDe;    ///< a line about it (German)
    const char *m_descEn;    ///< ... (English)
    const char *m_album;     ///< the album entry that brings it ("critter:fox"; null: always there)
};

/** @return how many companions there are */
inline int companionCount() { return static_cast<int>( CompanionE::COUNT ); }

/**
 * @param[in] i  a companion (clamped)
 * @return what is known of it
 */
const CompanionInfoS &companionInfo( int i );

/**
 * @param[in] s  the settings
 * @param[in] i  a companion
 * @return it may be chosen: the dachshund, a kind found in the album, or everything is unlocked
 */
bool companionUnlocked( const SettingsS &s, int i );

/**
 * @param[in] s  the settings
 * @param[in] i  a companion
 * @return it is open only because everything is unlocked (the menu marks it " · Album")
 */
bool companionFromUnlockAll( const SettingsS &s, int i );

/**
 * @param[in] s            the settings
 * @param[in] characterId  a character's id (CharacterS::m_id)
 * @return the companion that character walks with (settings "companion:<id>"; a locked one falls back to the dachshund)
 */
int companionOf( const SettingsS &s, const std::string &characterId );

/**
 * @brief Chooses the companion of a character.
 * @param[in,out] s            the settings
 * @param[in]     characterId  the character's id
 * @param[in]     i            the companion
 */
void setCompanionOf( SettingsS &s, const std::string &characterId, int i );

/**
 * @param[in] s    the settings
 * @param[in] cur  the companion now
 * @param[in] dir  -1 / +1
 * @return the next unlocked companion that way (cur when none other is open)
 */
int nextCompanion( const SettingsS &s, int cur, int dir );

/** @brief What a companion calls for. */
enum class CompanionCallE : int
{
    TIP = 0,   ///< the hint on "easy": club or aim clearly off
    HAPPY,     ///< joy (a birdie, a par)
    PET,       ///< petted (PET_HAPPY plays with it)
    COMFORT,   ///< comforting after a bad hole, a splash
    SNIFF      ///< sniffing the wind (only the hedgehog is heard)
};

/**
 * @brief The companion's voice (the sounds of the 0.5 sound pass: DOG_BARK, DOG_YIP, DOG_WHINE, BADGER_HUFF, FOX_YIP,
 *        HEDGEHOG_SNIFF, HEDGEHOG_HUFF, DUCK_QUACK, SHEEP_BLEAT).
 * @param[in]  i         the companion
 * @param[in]  call      what for
 * @param[out] strength  how loud (0..1; 0: it stays quiet for this)
 * @return the sound
 */
SoundE companionVoice( int i, CompanionCallE call, float *strength = nullptr );

/** @brief Where the round is, as far as the companion cares. */
enum class CompanionPhaseE : int
{
    NONE = 0,    ///< no hole (title, scorecard): it stays at heel
    INTRO,       ///< the hole's flyover
    AIM,         ///< a shot is set up
    SWING,       ///< the meter runs
    FLIGHT,      ///< the ball moves
    RESULT,      ///< the ball has stopped (a moment)
    HOLE_DONE    ///< the hole's score
};

/** @brief What the game tells the companion each frame (Game::companionFrame()). */
struct CompanionFrameS
{
    bool            m_on = false;        ///< the game filled it (else the caddie keeps the old dachshund's ways)
    int             m_companion = 0;     ///< which companion walks with the player whose turn it is (CompanionE)
    CompanionPhaseE m_phase = CompanionPhaseE::NONE;   ///< where the round is
    Vector3         m_ball{};            ///< the ball
    Vector3         m_golfer{};          ///< the golfer's feet
    float           m_side = 1.0f;       ///< 1 a right-handed golfer, -1 a left-handed one (the sides swap: heel, petting)
    Vector3         m_pin{};             ///< the pin
    float           m_aim = 0.0f;        ///< the shot's aim (yaw from +z towards +x)
    bool            m_putt = false;      ///< the shot set up is a putt
    bool            m_onGreen = false;   ///< the ball lies on the green
    Vector3         m_wind{};            ///< the wind (m/s, the shown one)
    float           m_rain = 0.0f;       ///< how hard it rains now 0..1
    bool            m_pet = false;       ///< the pet action this frame (key, pad, or a tap on the companion)
    bool            m_hint = false;      ///< "easy": the club or the aim is clearly off right now (Game decides)
    bool            m_computer = false;  ///< the computer plays this turn (no hints, no petting)
    bool            m_sitBy = false;     ///< somebody fishes (the walk): it sits by at m_sitAt and watches m_sitLook
    Vector3         m_sitAt{};           ///< ... its place
    Vector3         m_sitLook{};         ///< ... what it watches (the float, the catch)
    int             m_sitCue = 0;        ///< ... this frame: 1 a hop for joy, 2 a little call (what's that?)
    bool            m_deck = false;      ///< a jetty's planks to walk on (from m_deckA to m_deckB, both on the planks)
    Vector3         m_deckA{};           ///< ... its start on the bank
    Vector3         m_deckB{};           ///< ... its end
    bool            m_winter = false;    ///< the season shown is winter (the critter layer sets it: the hedgehog is sleepy)
    int             m_hearts = 0;        ///< the friendship's hearts (Friends.h): the tricks it has learned
    unsigned        m_salt = 0;          ///< changes from hole to hole: which trick comes when
};

}   // namespace evergreen
