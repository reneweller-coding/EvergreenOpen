/**
 * @file Platform.h
 * @brief What differs on Android: the app's data folder, the screen's density, the safe area (display cutouts, system
 *        bars), the immersive fullscreen. On other systems these are neutral defaults.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace evergreen
{

/** @brief Pixels at each screen edge that the system may cover (a camera cut-out, rounded corners, the gesture bar). */
struct SafeAreaS
{
    float m_left = 0.0f;     ///< pixels
    float m_top = 0.0f;      ///< pixels
    float m_right = 0.0f;    ///< pixels
    float m_bottom = 0.0f;   ///< pixels
};

/** @return the program runs on Android */
bool onAndroid();

/** @return the app's private data folder on Android (internal storage), else "" */
std::string androidDataDir();

/** @return the app's own folder on the shared storage on Android (readable over USB, no permission needed), else "" */
std::string androidExternalDir();

/**
 * @brief A debug switch: the environment variable EVERGREEN_<NAME> (upper case), on Android the system property
 *        debug.ev.<name> (`adb shell setprop debug.ev.rp hw=0`; an app cannot be given an environment from outside).
 * @param[in] name  lower case, short (a property name is 31 characters)
 * @return its value, "" if not set
 */
std::string debugSwitch( const char *name );

/**
 * @brief The screen's density.
 * @return pixels per inch: Android's configured density; elsewhere a phone-like guess (the window's short side
 *         standing for 68 mm), so a window on the desktop tests a phone's layout
 */
float screenDpi();

/** @brief Desktop test: pretends the screen has this safe area (--safe-inset). Ignored on Android. */
void setFakeSafeArea( const SafeAreaS &area );

/** @return the screen's safe area (refreshed about once a second; zero where the system reports none) */
SafeAreaS safeArea();

/** @brief Android: hides the system bars (sticky immersive) and lets the content run under a camera cut-out. No-op elsewhere. */
void enterImmersive();

/** @return the machine's physical memory in MB (0 where unknown: Windows) */
int deviceMemoryMb();

/**
 * @brief A GL or GLES function of the current context that raylib does not wrap (sampler objects, timer queries).
 * @param[in] name  e.g. "glGenSamplers"
 * @return its address, or nullptr
 */
void *glFunction( const char *name );

/** @return the GPU's name (GL_RENDERER), "" before the window opened */
const char *glRendererName();

}   // namespace evergreen
