/**
 * @file WaterHint.h
 * @brief Water you can see: while a shot is set up, is there a pond or a lake within reach of the preview's landing
 *        zone and its roll that the camera does not see (behind a rise, behind trees, or only a thin sliver at a
 *        grazing angle)? Then the landing ring turns blue-ish (Game::drawPreview()) and a small water-drop pictogram
 *        with "Wasser" / "Water" marks the hidden water on the screen (the HUD element in HudWater.cpp). Water near the
 *        line of play also gets a brighter, gently glinting shore band in 3D while aiming (Scenery::drawWater()).
 *
 * Game calls waterHintUpdate() once a frame before the scene is drawn; everyone else reads waterHint().
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

namespace evergreen
{

class Terrain;

/** @brief The water hint of this frame. */
struct WaterHintS
{
    bool     m_show = false;     ///< hidden water within reach: the ring turns blue, the HUD shows the drop
    Vector3  m_water{};          ///< the hidden water's nearest point (on its surface)
    float    m_near = 0.0f;      ///< 0..1: water lies near the line of play while aiming (the 3D shore marking)
    float    m_visible = 1.0f;   ///< how much of the water the camera sees, 0..1 (the checks)
    Camera3D m_camera{};         ///< the camera it was judged from (the HUD projects m_water with it)
};

/**
 * @brief Judges the water for this frame.
 * @param[in] terrain  the hole
 * @param[in] camera   the view
 * @param[in] aiming   a shot is being set up with a preview (else everything is off)
 * @param[in] ball     where the ball lies
 * @param[in] landing  the preview's landing point
 * @param[in] rest     where the preview's roll ends
 */
void waterHintUpdate( const Terrain &terrain, const Camera3D &camera, bool aiming, Vector3 ball, Vector3 landing, Vector3 rest );

/** @return the hint of this frame */
const WaterHintS &waterHint();

}   // namespace evergreen
