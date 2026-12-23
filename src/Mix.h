/**
 * @file Mix.h
 * @brief The levels of the mix, in one place: what Audio plays each group and each sound with. The files are never
 *        changed; tools/loudness.py measures them with these weights (docs/AUDIO.md has the targets and the table).
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"

#include <string>

namespace evergreen
{

constexpr float MixMusic = 1.0f;      ///< the generated and synthesized music
constexpr float MixBed = 1.0f;        ///< the landscape's generated bed
constexpr float MixAmbience = 1.0f;   ///< the synthesized ambience: wind, water, birds, rain
constexpr float MixVoice = 0.79f;     ///< the spoken lines (-2 dB)

/**
 * @param[in] s  a sound
 * @return the gain it is mixed with (1: as it is made)
 */
float soundGain( SoundE s );

/** @return every weight as "name value" lines (--audio-test writes them for tools/loudness.py) */
std::string mixReport();

}   // namespace evergreen
