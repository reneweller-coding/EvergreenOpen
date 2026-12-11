/**
 * @file ShaderCheck.h
 * @brief --shader-check: compiles and links every program of the game in a chosen GLSL dialect and prints the driver's
 *        complaints. With GLSL ES 3.00 on a desktop driver that accepts "#version 300 es" (ARB_ES3_compatibility) this
 *        tests the Android path without a phone; in an EVERGREEN_GLES build the same check runs on a real ES context.
 * @author Rene Weller
 */
#pragma once

#include "Config.h"

namespace evergreen
{

/**
 * @brief Opens a hidden window, compiles every program in the dialect, prints the result.
 * @param[in] launch  the command line (--glsl es|desktop picks the dialect; default: this build's)
 * @return 0 when every program compiled and linked
 */
int runShaderCheck( const LaunchS &launch );

}   // namespace evergreen
