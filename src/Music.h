/**
 * @file Music.h
 * @brief The game's own music, composed in code: a small score format (a mode, a tempo, chord degrees a bar, a melody
 *        in scale degrees) and a band of modelled instruments (nylon guitar, marimba, flute, electric piano, bells,
 *        a soft bass, a pad) that plays it, with a reverb. The pieces: the title theme, one light piece for each
 *        course theme, the round-won fanfare and the short stingers (par, birdie, eagle, hole-in-one, bogey, a new
 *        hole, an unlock).
 *
 * Looping pieces are rendered with their ring-out folded onto their beginning, so the loop has no seam.
 *
 * @author Rene Weller
 */
#pragma once

#include "Synth.h"

#include <cstdint>
#include <string>

namespace evergreen
{

/** @brief A piece of music. The course themes follow ThemeE's order (PARKLAND = THEME_BASE + 0 ...). */
enum class PieceE : int
{
    TITLE = 0,         ///< the title / menu theme (D major, 92 bpm)
    PARKLAND,          ///< Lindenhain (G major)
    LAKES,             ///< Silbersee (A Lydian)
    LINKS,             ///< Duenenkamm (E major)
    AUTUMN,            ///< Goldbuche (F major)
    ALPINE,            ///< Almwiese (C major, in three)
    ORCHARD,           ///< Kirschgarten (B flat Lydian)
    FANFARE,           ///< the round won
    STING_PAR,         ///< a par
    STING_BIRDIE,      ///< a birdie
    STING_EAGLE,       ///< an eagle or better
    STING_ACE,         ///< a hole in one
    STING_BOGEY,       ///< a bogey: a soft, kind "aw"
    STING_HOLE,        ///< a new hole
    STING_UNLOCK,      ///< something unlocked
    COUNT              ///< how many
};

/**
 * @param[in] p  the piece
 * @return it repeats (a theme) rather than plays once (a fanfare, a stinger)
 */
bool pieceLoops( PieceE p );

/**
 * @param[in] p  the piece
 * @return its name (file names of --audio-test)
 */
const char *pieceName( PieceE p );

/**
 * @brief Plays the piece's score on the band.
 * @param[in] p     the piece
 * @param[in] seed  the little human timing and velocity differences
 * @param[in] parts  which players take part (bits: 1 guitar, 2 chord instruments, 4 bass, 8 melody, 16 bells); all by default,
 *                   fewer for looking at the balance (stems)
 * @return the finished stereo sound (a loop of exact length for the themes)
 */
synth::Stereo renderPiece( PieceE p, uint32_t seed = 1, int parts = 31 );

/** @return the length of the score's notes in seconds (without the ring-out) */
float pieceSeconds( PieceE p );

/** @return a list of mistakes in the scores (a bar of the wrong length ...), empty when all is well */
std::string checkScores();

}   // namespace evergreen
