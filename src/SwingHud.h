/**
 * @file SwingHud.h
 * @brief The swing's own parts of the HUD, both elements of the registry (GameHud.h):
 *
 * On the slim display the first is a star in the club's piece and a slip under the hole's line, the second a lane over the
 * bar and, after the strike, a piece where the club's was. On the detailed one:
 *
 *  - "favourite" (order 31): a slip over the shot panel: the star, the shot's name, three dots that fill with clean strikes;
 *    ready it wears its key, chosen it says in one sentence what it does. With the touch buttons it moves to where none is.
 *  - "stroke" (order 51), only with the drawn swing: a slip right of the meter with the club's way: the mark of the pin, the
 *    club, and after the strike in words how even and how straight it was. With a finger it is drawn at the finger.
 *
 * @author Rene Weller
 */
#pragma once

#include "GameHud.h"

#include <string>

namespace evergreen
{

/**
 * @param[in] h  the snapshot
 * @return the hint line's words while the drawn swing is under way, "" otherwise
 */
std::string strokeHint( const HudContextS &h );

/**
 * @brief The verdict on a drawn swing.
 * @param[in] tempo  the tempo's part of the error (windows, positive: hasty)
 * @return "ruhig", "etwas hastig" ...
 */
const char *tempoWord( float tempo );

/** @return the same for the line (positive: to the left) */
const char *lineWord( float line );

}   // namespace evergreen
