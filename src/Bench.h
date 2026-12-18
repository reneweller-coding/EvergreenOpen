/**
 * @file Bench.h
 * @brief --bench: the frame's time per pass (shadow map, the water's mirror, the scene, the post-processing, the HUD
 *        and menus) on the GPU (timestamp queries, desktop GL only) and on the CPU (update, draw calls, the swap), and
 *        the time from the start to the first frame of the title or the round. Printed at the end of the run.
 * @author Rene Weller
 */
#pragma once

#include <cstdio>

namespace evergreen
{

/** @brief The marks of a frame, in the order they are passed. */
enum class BenchMarkE : int
{
    START = 0,   ///< Game::draw() begins (the update is done)
    SHADOW,      ///< the shadow map is drawn (or kept)
    REFLECT,     ///< the water's mirror is drawn (or skipped)
    SCENE,       ///< the 3D scene is drawn into the HDR target
    POST,        ///< bloom, tone curve and grade are on the screen
    HUD,         ///< the HUD, the menus and the touch layer are drawn
    COUNT
};

/** @brief Turns the measuring on (--bench). Call after the window opened. */
void benchEnable();

/** @return the measuring is on */
bool benchOn();

/**
 * @brief Marks a point of the frame (a no-op without --bench): the batch is flushed and a GPU timestamp taken.
 * @param[in] mark  which point
 */
void benchMark( BenchMarkE mark );

/** @brief The frame is on the screen (after EndDrawing). */
void benchFrameEnd();

/**
 * @brief Notes a moment of the start (a no-op without --bench): the time since the program started is kept under the
 *        name (the first note of a name counts).
 * @param[in] what  e.g. "window", "renderer", "golfer", "hole", "first frame"
 */
void benchStartup( const char *what );

/**
 * @brief Prints the medians and the 95 % values of every pass and the start's moments.
 * @param[in] out  where to
 */
void benchReport( std::FILE *out );

}   // namespace evergreen
