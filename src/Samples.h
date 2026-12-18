/**
 * @file Samples.h
 * @brief The generated short sounds: assets/sound/sfx/<name>_<n>.ogg (tools/make_sfx.py, kept only where CLAP judged
 *        them clearly more natural than the synthesized recipe), decoded once and kept as mono at the engine's rate.
 *        A sound without files plays its synthesized recipe (Sfx.cpp, Ambience.cpp).
 * @author Rene Weller
 */
#pragma once

#include "Synth.h"

#include <memory>
#include <string>
#include <vector>

namespace evergreen
{

/** @brief The variants of one sound. */
using SampleSet = std::vector<std::shared_ptr<const synth::Mono>>;

/**
 * @brief The variants of a sound, loaded the first time they are asked for (thread-safe; the set never changes after).
 * @param[in] name  the file's stem: sound/sfx/<name>_1.ogg, _2 ...
 * @return the variants (empty: no files, or the samples are switched off)
 */
const SampleSet &samples( const std::string &name );

/** @brief Loads every generated sound up front (the sound builder's thread does it at the start). */
void preloadSamples();

/**
 * @brief Plays the synthesized recipes even where files exist (--audio-test renders both).
 * @param[in] on  use the files
 */
void setSamplesEnabled( bool on );

/**
 * @brief One variant, a little detuned (a resampling by `pitch`), never the same one twice in a row for one name.
 * @param[in] name   the file's stem
 * @param[in] seed   the choice
 * @param[in] pitch  playback rate (1 as it is, 1.05 a little higher and shorter)
 * @return the sound, or empty when there are no files
 */
synth::Mono pickSample( const std::string &name, uint32_t seed, float pitch );

/**
 * @brief A generated loop (assets/sound/<name>.ogg, stereo, a seamless loop), loaded once.
 * @param[in] name  the file's stem (e.g. "rain")
 * @return the loop at the engine's rate, or nullptr without the file or with the samples switched off
 */
std::shared_ptr<const synth::Stereo> sampleLoop( const std::string &name );

/** @return the generated short sounds' names (for preloading and --audio-test) */
const std::vector<std::string> &sampleNames();

}   // namespace evergreen
