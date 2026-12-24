/**
 * @file StoryStickers.h
 * @brief The sticker page "Auf der Tour" / "On the tour" (`page:tour`): eight moments with the rivals (Story.h). A full page
 *        earns the tour scarf (CritterAlbum.h: REWARD_TOUR_SCARF). None of them needs the spectators to be switched on.
 * @author Rene Weller
 */
#pragma once

#include "StickerPen.h"
#include "Stickers.h"

#include <vector>

namespace evergreen
{

/** @brief The page's stickers (the numbers are StickerS::m_kind). */
enum class TourStickerE : int
{
    STORY = 0,    ///< a rival told a first chapter
    PAIR,         ///< two who are friends both met
    EIGHT,        ///< eight rivals met
    FRIEND,       ///< a whole story heard
    LAST_GREEN,   ///< the closest rival watched at the last green
    APPLAUSE,     ///< the last hole of a competition played under par
    DISTANCE,     ///< a match that went to the last hole
    COMEBACK,     ///< a match won after being two holes behind
    COUNT         ///< how many
};

/**
 * @brief Adds the page's stickers.
 * @param[in,out] out  the page
 */
void tourStickers( std::vector<StickerS> &out );

/**
 * @brief A moment has come: its sticker is found (once), with a toast; a full page earns its reward.
 * @param[in] k  which
 * @return it is new
 */
bool tourMoment( TourStickerE k );

/**
 * @brief Draws one.
 * @param[in] p     the pen
 * @param[in] kind  TourStickerE
 * @param[in] time  seconds (a little life)
 */
void tourSticker( const PenS &p, int kind, float time );

/**
 * @param[in] kind  TourStickerE
 * @return its badge's colour
 */
Color tourStickerColor( int kind );

}   // namespace evergreen
