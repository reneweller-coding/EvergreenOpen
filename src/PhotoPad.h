/**
 * @file PhotoPad.h
 * @brief The photo mode's touch controls: a stick for walking at the bottom left, two zoom buttons under the button column,
 *        a finger anywhere else looks around, two of them zoom (pinch). Works on given fingers, without a window
 *        (suite touch); the Showcase feeds it and moves the camera.
 * @author Rene Weller
 */
#pragma once

#include "Touch.h"

#include <raylib.h>

#include <vector>

namespace evergreen
{

/** @brief What the fingers want this frame. */
struct PhotoPadOutS
{
    Vector2 m_walk = { 0, 0 };   ///< the stick, -1..1: x to the right, y forward
    Vector2 m_look = { 0, 0 };   ///< radians at a normal lens: x turns right, y looks up
    float   m_zoom = 1.0f;       ///< the factor on the picture's width (below 1: closer)
    int     m_button = -1;       ///< the button of the column a finger went down on, -1 none
};

/** @brief Where the controls are (the HUD's coordinates: inside the safe area). */
struct PhotoPadLayoutS
{
    Vector2 m_stick = { 0, 0 };                        ///< the stick's middle
    float   m_stickR = 0.0f;                           ///< its rim
    Vector2 m_wider = { 0, 0 }, m_closer = { 0, 0 };   ///< the zoom buttons
    float   m_zoomR = 0.0f;                            ///< their radius
};

/** @brief The photo mode's touch controls. */
class PhotoPad
{
public:
    /** @brief The photo mode opens: fingers that are down already do nothing until they lift. */
    void reset();

    /**
     * @brief Where the controls are.
     * @param[in] width    the HUD's width in pixels
     * @param[in] height   the HUD's height in pixels
     * @param[in] dpi      pixels per inch
     * @param[in] hud      the HUD's scale (Ui::scale())
     * @param[in] buttons  the button column (photoButton())
     */
    static PhotoPadLayoutS layout( float width, float height, float dpi, float hud,
                                   const std::vector<Rectangle> &buttons );

    /**
     * @brief A frame.
     * @param[in] fingers  the fingers down now, in the HUD's coordinates
     * @param[in] place    layout()
     * @param[in] dpi      pixels per inch
     * @param[in] buttons  the button column
     * @param[in] dt       seconds
     * @return what they want
     */
    PhotoPadOutS process( const std::vector<PointerS> &fingers, const PhotoPadLayoutS &place, float dpi,
                          const std::vector<Rectangle> &buttons, float dt );

    /**
     * @brief Draws the stick and the zoom buttons.
     * @param[in] ui     text
     * @param[in] place  layout()
     */
    void draw( const Ui &ui, const PhotoPadLayoutS &place ) const;

private:
    /** @brief What a finger does until it lifts. */
    enum class HoldE
    {
        NOTHING,
        STICK,
        WIDER,
        CLOSER,
        LOOK
    };

    /** @brief A finger. */
    struct TrackS
    {
        int     m_id = 0;
        HoldE   m_hold = HoldE::NOTHING;
        Vector2 m_last = { 0, 0 };   ///< its position last frame
    };

    std::vector<TrackS> m_tracks;
    Vector2             m_knob = { 0, 0 };   ///< the stick now, -1..1 (y down)
    bool                m_widerHeld = false, m_closerHeld = false;
    bool                m_opening = true;   ///< the first frame
};

}   // namespace evergreen
