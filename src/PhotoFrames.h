/**
 * @file PhotoFrames.h
 * @brief The photo mode's looks: filters (warm, pastel, evening) and frames (a polaroid with a caption, a postcard
 *        "Grüße vom Silbersee" / "Greetings from Silbersee" with a stamp, the gilded frame and the sticker frame of
 *        the sticker book's rewards), drawn over the picture so they are in the saved photo; the mode's buttons
 *        (filter, frame, pose, photo, back) for the mouse and touch.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <string>

namespace evergreen
{

class Ui;

/** @brief The filters. */
enum class PhotoFilterE : int
{
    NONE = 0,   ///< as it is
    WARM,       ///< warm, golden
    PASTEL,     ///< soft and light
    EVENING,    ///< an evening's glow, darker edges
    COUNT
};

/** @brief The frames. */
enum class PhotoFrameE : int
{
    NONE = 0,   ///< none
    POLAROID,   ///< a white instant photo with a handwritten caption
    POSTCARD,   ///< a postcard: greetings from the course, a stamp, a postmark
    GILDED,     ///< the gilded frame (REWARD_GOLD_FRAME)
    STICKERS,   ///< stickers all round (REWARD_STICKER_FRAME)
    COUNT
};

/**
 * @param[in] f  a filter
 * @return its name in the language in use
 */
const char *photoFilterName( int f );

/**
 * @param[in] f  a frame
 * @return its name in the language in use
 */
const char *photoFrameName( int f );

/**
 * @param[in] f  a frame
 * @return it may be used (the rewards' frames once earned or with everything unlocked)
 */
bool photoFrameOpen( int f );

/**
 * @param[in] f    a frame
 * @param[in] dir  -1 or +1
 * @return the next open frame that way
 */
int photoFrameNext( int f, int dir );

/**
 * @brief Draws a filter and a frame over the whole screen (after the 3D picture, before the help).
 * @param[in] ui        text
 * @param[in] filter    PhotoFilterE
 * @param[in] frame     PhotoFrameE
 * @param[in] courseId  the course's id (the postcard's grammar: "vom", "von der")
 * @param[in] course    the course's name in the language in use
 * @param[in] time      seconds (the stickers' little life)
 */
void drawPhotoLook( const Ui &ui, int filter, int frame, const std::string &courseId, const std::string &course, float time );

/** @brief The photo mode's buttons. */
enum class PhotoButtonE : int
{
    FILTER = 0,
    FRAME,
    POSE,
    SHOOT,
    BACK,
    COUNT
};

/**
 * @param[in] b  a button
 * @return where it is (view coordinates of the HUD: Ui::viewW() x Ui::viewH())
 */
Rectangle photoButton( PhotoButtonE b );

/**
 * @brief Draws the buttons with what they hold now.
 * @param[in] ui      text
 * @param[in] filter  the filter
 * @param[in] frame   the frame
 * @param[in] posing  the pose is on
 */
void drawPhotoButtons( const Ui &ui, int filter, int frame, bool posing );

}   // namespace evergreen
