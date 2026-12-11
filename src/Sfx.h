/**
 * @file Sfx.h
 * @brief The one-shot sounds of the game (SoundE), each built from filtered noise, decaying partials, gliding tones
 *        and the instrument models of Synth.h.
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Synth.h"

#include <cstdint>

namespace evergreen
{

/**
 * @param[in] s  the sound
 * @return its name (file names of --audio-test)
 */
const char *soundName( SoundE s );

/**
 * @brief Builds a sound.
 * @param[in] s         which
 * @param[in] strength  0..1: the loudness and brightness (the club's speed for SWING, the pitch step for METER)
 * @param[in] seed      the variant: the same seed gives the same sound
 * @return the stereo sound at its own level (the master and the mixer come later)
 */
synth::Stereo renderSfx( SoundE s, float strength, uint32_t seed );

}   // namespace evergreen
