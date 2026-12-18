/**
 * @file StickerArt.h
 * @brief The stickers drawn in code, in the game's toy style: round die-cut badges with a white rim and a soft
 *        shadow; on them an animal's face (every critter kind) or a moment's little icon. 2D, raylib's shapes only.
 * @author Rene Weller
 */
#pragma once

#include "Stickers.h"

#include <raylib.h>

namespace evergreen
{

class Ui;

/** @brief How a sticker is drawn this time. */
struct StickerLookS
{
    Vector2 m_centre{};       ///< where (pixels)
    float   m_radius = 40.0f; ///< the badge's radius (pixels)
    float   m_rot = 0.0f;     ///< turned (rad)
    float   m_lift = 0.0f;    ///< 0 pressed flat .. 1 held up (a bigger, softer shadow)
    float   m_peel = 0.0f;    ///< 0 .. 1 its lower right edge peeled back (the backing's colour shows)
    float   m_alpha = 1.0f;   ///< 0..1
    float   m_time = 0.0f;    ///< seconds (a little life: blinks, twinkles)
};

/**
 * @brief Draws a sticker.
 * @param[in] ui  text (the numbers on some icons)
 * @param[in] s   the sticker
 * @param[in] l   how
 */
void drawSticker( const Ui &ui, const StickerS &s, const StickerLookS &l );

/**
 * @brief Draws a sticker's empty place: a dashed ring, a faint question mark.
 * @param[in] ui      text
 * @param[in] centre  where
 * @param[in] radius  the badge's radius
 * @param[in] ink     the page's line colour
 */
void drawStickerSlot( const Ui &ui, Vector2 centre, float radius, Color ink );

/**
 * @param[in] s  a sticker
 * @return its badge's background colour
 */
Color stickerColor( const StickerS &s );

}   // namespace evergreen
