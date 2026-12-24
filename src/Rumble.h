/**
 * @file Rumble.h
 * @brief A gamepad's rumble. raylib's SetGamepadVibration() is empty on the desktop (GLFW cannot rumble) and on Android, so
 *        the motors are asked directly: XInput on Windows, the kernel's force feedback on Linux and the Steam Deck (Steam's
 *        virtual gamepad has it). On Android there is none yet. Without a gamepad that can, nothing happens.
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

/**
 * @brief The motors run for a moment; a new call replaces the last one.
 * @param[in] low      the heavy motor (0..1)
 * @param[in] high     the light one (0..1)
 * @param[in] seconds  how long (at most 1)
 */
void rumblePlay( float low, float high, float seconds );

/** @brief Every frame: stops the motors when their time is over. */
void rumbleUpdate( float dt );

/** @brief Stops them (the game ends or loses the focus). */
void rumbleStop();

}   // namespace evergreen
