/**
 * @file LightTest.h
 * @brief A camera anywhere, for judging trees and light: EVERGREEN_CAM="x,h,z,yaw,pitch[,fov]" (metres from the tee, h
 *        above the ground there, yaw 0 along +z and 90 along +x, pitch down negative; with --closeup no HUD is drawn).
 * @author Rene Weller
 */
#pragma once

#include "Terrain.h"

#include <raylib.h>

namespace evergreen
{

/**
 * @brief Puts the camera where EVERGREEN_CAM says (nothing without it).
 * @param[in,out] cam      the view
 * @param[in]     terrain  the hole
 */
void testCamera( Camera3D &cam, const Terrain &terrain );

}   // namespace evergreen
