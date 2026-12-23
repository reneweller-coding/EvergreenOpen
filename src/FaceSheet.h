/**
 * @file FaceSheet.h
 * @brief A look at the faces: with env `EVERGREEN_FACESHEET=near|far` (and `--play --start tee --no-intro --closeup`) the
 *        round's golfer becomes one figure after the other (the eight golfers and the custom ones), in one moment after
 *        the other (at ease, at address, swinging, watching the ball, happy, taken aback, sorry, with a wry smile, a
 *        content nod), the camera at a fixed distance from the face: 1.7 m or 8 m. tools/face_sheet.py runs it and puts
 *        the pictures together. Nothing of it runs without the variable.
 * @author Rene Weller
 */
#pragma once

#include "CameraRig.h"
#include "Golfer.h"

namespace evergreen
{

/** @return the sheet is asked for */
bool faceSheetOn();

/**
 * @brief The figure and the moment to show now: every row of the sheet takes 4 s (2 s to settle, then a figure every
 *        0.2 s).
 * @param[in]     time       the run's clock (s)
 * @param[out]    character  the registry's index
 * @param[in,out] pose       the golfer's pose
 */
void faceSheetPose( float time, int &character, SwingPoseS &pose );

/**
 * @brief The camera in front of the face.
 * @param[in]     time  the run's clock (s)
 * @param[in]     feet  where the golfer stands
 * @param[in]     yaw   where it faces
 * @param[in]     head  the head's middle in model space (Golfer::headPoint())
 * @param[in,out] in    the free camera's values
 */
void faceSheetCamera( float time, Vector3 feet, float yaw, Vector3 head, CamInputS &in );

}   // namespace evergreen
