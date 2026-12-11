/**
 * @file AudioTest.h
 * @brief The offline render of all the sound: `Evergreen --audio-test NAME|all --out DIR` writes WAV files, so the sound
 *        can be checked with numbers (tools/audio_check.py) without opening an audio device.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace evergreen
{

/**
 * @brief Renders sounds to WAV files.
 * @param[in] what    "all", a group ("sfx", "amb", "music"), or a name or name prefix (e.g. "sfx_hit", "amb_links", "music_title")
 * @param[in] outDir  the folder (made if needed; empty: work/audio)
 * @return 0 when it went well (also when the scores have no mistakes), 1 otherwise
 */
int runAudioTest( const std::string &what, const std::string &outDir );

}   // namespace evergreen
