/**
 * @file Ambience.h
 * @brief The soundscape of a course: wind in the leaves following the hole's wind, several kinds of birds with random
 *        phrases, water lapping at ponds, a brook's babble, the sea and gulls, cowbells and a marmot in the mountains,
 *        bees in the orchard, dry leaves in autumn, crickets and an owl in the evening, and the ball rolling. It is
 *        generated sample by sample (continuous layers) and in little pre-rendered events (a bird's phrase), so it never
 *        loops: every phrase, pitch, pause and pan is random.
 *
 * The same class runs live in the audio callback and offline in --audio-test.
 *
 * @author Rene Weller
 */
#pragma once

#include "Synth.h"

#include <functional>
#include <memory>

namespace evergreen
{

/** @brief What the ambience needs to know about the place. */
struct AmbienceSceneS
{
    int   m_theme = 0;       ///< ThemeE
    int   m_mood = 2;        ///< MoodE
    float m_wind = 0.4f;     ///< 0..1
    float m_pond = 0.0f;     ///< 0..1 water nearby (the sea on a links)
    float m_stream = 0.0f;   ///< 0..1 a brook nearby
    float m_rain = 0.0f;     ///< 0..1 how hard it rains now (patter on leaves and grass; the birds hush)
    bool  m_drizzle = false; ///< the rain is a fine drizzle (lighter, finer, more hiss than drops)
    float m_breeze = 0.0f;   ///< 0..1 breezy weather: stronger, livelier gusts
    float m_bow = 0.0f;      ///< 0..1 a rainbow shows (the birds come back)
};

/** @brief The generator. */
class Ambience
{
public:
    /** @param[in] seed  the random seed */
    explicit Ambience( uint32_t seed = 1u );
    ~Ambience();
    Ambience( const Ambience & ) = delete;
    Ambience &operator=( const Ambience & ) = delete;

    /**
     * @brief Sets the place.
     * @param[in] scene      the scene
     * @param[in] immediate  jump there (else the levels glide over a couple of seconds)
     */
    void setScene( const AmbienceSceneS &scene, bool immediate = false );

    /**
     * @brief The ball rolling.
     * @param[in] speed  0..1 (0 silent)
     * @param[in] hard   the ground is hard (a path) rather than grass; 1 rough or sand
     */
    void setRoll( float speed, int hard );

    /**
     * @brief Adds `frames` stereo frames of the ambience to an interleaved buffer.
     * @param[in,out] interleaved  left, right, left, right ...
     * @param[in]     frames       how many
     */
    void process( float *interleaved, unsigned frames );

    /**
     * @brief Renders the events (a bird's phrase ...) process() has asked for. Call it now and then from a thread other
     *        than the audio thread (every 10 ms or so): rendering a phrase takes longer than a block of sound is worth.
     */
    void service();

    /**
     * @brief Renders seconds of the ambience offline.
     * @param[in] scene    the scene
     * @param[in] seconds  length
     * @param[in] seed     the seed
     * @return the sound
     */
    static synth::Stereo render( const AmbienceSceneS &scene, float seconds, uint32_t seed );

    /** @return how many kinds of creature events there are */
    static int speciesCount();

    /**
     * @brief Renders seconds of the ambience while the weather changes (a summer shower's cycle).
     * @param[in] scene    the place (rain, breeze, rainbow are overwritten by the profile)
     * @param[in] seconds  length
     * @param[in] seed     the seed
     * @param[in] weather  called every 0.1 s with the time; sets scene.m_rain, m_breeze, m_bow
     * @return the sound
     */
    static synth::Stereo renderWeather( const AmbienceSceneS &scene, float seconds, uint32_t seed,
                                        const std::function<void( float, AmbienceSceneS & )> &weather );

    /**
     * @param[in] species  0..speciesCount()-1
     * @return the creature's name (blackbird, tit, bluetit, cuckoo, woodpecker, gull, marmot, cowbell, bee)
     */
    static const char *speciesName( int species );

    /**
     * @brief Renders a few events of one creature, a second apart, at the level they have in the ambience.
     * @param[in] species  0..speciesCount()-1
     * @param[in] count    how many
     * @param[in] seed     the seed
     * @return the sound
     */
    static synth::Stereo renderSpecies( int species, int count, uint32_t seed );

private:
    struct Impl;
    std::unique_ptr<Impl> m_p;   ///< the state
};

}   // namespace evergreen
