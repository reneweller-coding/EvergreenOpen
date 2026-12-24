/**
 * @file FeastHud.h
 * @brief The Easter basket's line, shared by the round's HUD (FeastHud.cpp registers it there) and the walk's (Walk.cpp).
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

class Ui;
struct HudContextS;

constexpr float FeastLineHeight = 48.0f;   ///< the room the line takes under the hole's panel (design pixels)

/** @return the line shows now (toasts go below it) */
bool feastBasketShown();

/**
 * @brief Draws the line ("Osterei! 3 von 8") for a few seconds at a hole's start and after every egg; nothing otherwise.
 * @param[in] ui      the text renderer
 * @param[in] x       its left edge, or its middle (HUD pixels)
 * @param[in] y       its top (HUD pixels)
 * @param[in] middle  x is its middle
 * @param[in] slim    the snapshot for the slim display, which gives it a place of its own (null: x and y)
 */
void feastBasketLine( const Ui &ui, float x, float y, bool middle, const HudContextS *slim = nullptr );

}   // namespace evergreen
