/**
 * @file CrowdSound.h
 * @brief The spectators' voice: the applause and the sighs the game has always had come from where they stand
 *        (Audio::setGallery()), a finished hole's jingle without the applause mixed into it.
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Synth.h"

#include <cstdint>

namespace evergreen
{

/** @return the sound comes from the spectators */
bool gallerySound( SoundE s );

/**
 * @brief How loud the spectators' sounds are on both sides.
 * @param[in]  pan      -1 left .. 1 right
 * @param[in]  nearness 1 close by .. 0 nobody is there: as without spectators, 1 on both sides
 * @param[out] l, r     the factors
 */
void galleryGains( float pan, float nearness, float &l, float &r );

/**
 * @brief A finished hole's jingle alone (the applause comes from the spectators).
 * @param[in] s     JINGLE_PAR .. JINGLE_ACE
 * @param[in] seed  the dice
 * @return the sound, as loud as the jingle is with its applause
 */
synth::Stereo jingleAlone( SoundE s, uint32_t seed );

}   // namespace evergreen
