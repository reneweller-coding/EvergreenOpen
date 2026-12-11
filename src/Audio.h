/**
 * @file Audio.h
 * @brief The sound: a small event API (play a SoundE), ambience levels (birds, breeze, water) and a music hook. All
 *        synthesized in the audio thread; these are simple placeholders for the sound agent to replace behind the
 *        same calls.
 *
 * Adding a sound: append to SoundE (before COUNT), give it a voice in Audio.cpp's trigger(), call play() where it
 * happens.
 *
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

/** @brief The game's sound events. */
enum class SoundE : int
{
    SWING = 0,     ///< the club's whoosh
    HIT_WOOD,      ///< a driver or wood strikes the ball
    HIT_IRON,      ///< an iron or wedge
    HIT_PUTT,      ///< a putt's tock
    PERFECT,       ///< a perfect strike's chime
    BOUNCE,        ///< the ball lands on grass
    BOUNCE_HARD,   ///< on the path
    SAND,          ///< into a bunker
    SPLASH,        ///< into the water
    LEAVES,        ///< through a tree's crown
    TRUNK,         ///< off a trunk
    FLAGSTICK,     ///< off the flagstick
    CUP,           ///< drops into the cup
    LIP_OUT,       ///< over the lip
    METER,         ///< the meter's click
    MENU_MOVE,     ///< a menu step
    MENU_SELECT,   ///< a menu choice
    CHEER,         ///< friendly applause
    AWW,           ///< a soft, sympathetic sigh (never mocking)
    CHIRP,         ///< a small bird's chirp
    QUACK,         ///< a duck's quack
    PLOP,          ///< a frog or fish into the water
    SQUEAK,        ///< a squirrel's or mole's squeak
    COUNT          ///< how many
};

/** @brief Background music. */
enum class MusicE : int
{
    NONE = 0,   ///< silence
    TITLE,      ///< the menu's gentle tune
    ROUND       ///< (not yet: the course's ambience only)
};

/** @brief The game's sound. */
class Audio
{
public:
    /**
     * @brief Opens the audio device and starts the stream.
     * @return false without a device (the game runs silent)
     */
    bool init();

    /** @brief Stops it. */
    void shutdown();

    /**
     * @brief Plays an event.
     * @param[in] s         the sound
     * @param[in] strength  0..1 (loudness, brightness)
     */
    void play( SoundE s, float strength = 1.0f );

    /**
     * @brief The course's ambience.
     * @param[in] birds  0..1 birdsong
     * @param[in] wind   0..1 a breeze in the trees
     * @param[in] water  0..1 water nearby
     */
    void setAmbience( float birds, float wind, float water );

    /**
     * @brief The music.
     * @param[in] m  which
     */
    void setMusic( MusicE m );

    /**
     * @brief Master volume.
     * @param[in] v  0..1
     */
    void setVolume( float v );

private:
    bool m_ready = false;   ///< the stream runs
};

}   // namespace evergreen
