/**
 * @file GraphicsAuto.h
 * @brief The graphics level nobody chose: a guess from the GPU's name at the first start, and a watch that lowers it when the
 *        machine turns out to be too slow. "Grafik: automatisch" in the options; a level chosen there stays.
 *
 * It only ever goes down, at the next hole (whose woods are built anew anyway), and says so once.
 *
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace evergreen
{

/** @return the GPU shares the processor's memory (Intel's and AMD's built-in ones): the renderer gives it a cheaper profile */
bool integratedGpu( const std::string &gpu );

/**
 * @brief The level to begin with.
 * @param[in] gpu  the GPU's name (glRendererName())
 * @return 0 low, 1 medium, 2 high
 */
int graphicsGuess( const std::string &gpu );

/**
 * @brief How large the 3D scene is drawn, against the screen. The display and the menus are always sharp.
 * @param[in] level   0 low (648 lines), 1 medium (900 lines), 2 high (all of them)
 * @param[in] height  the screen's lines
 * @param[in] most    the profile's own share (RenderProfileS::m_renderScale)
 * @return 0.25 .. 1
 */
float sceneScale( int level, int height, float most );

/** @brief Watches the frame rate while the player plays. */
class GraphicsWatch
{
public:
    /**
     * @brief One frame of play (not of a menu, a loading hole or a window in the background).
     * @param[in] seconds  what it took, by the clock
     * @param[in] wanted   the frame rate aimed at (the cap or the screen's, at most 60)
     */
    void frame( float seconds, float wanted );

    /** @return how many levels to go down: 0 it runs well (or not enough seen), 1 slow, 2 very slow. Asking begins anew. */
    int verdict();

private:
    float m_time = 0.0f, m_wanted = 60.0f;   ///< the stretch being watched
    int   m_frames = 0;                      ///< its frames
    int   m_slow = 0, m_bad = 0, m_seen = 0; ///< stretches: too slow, much too slow, all
};

}   // namespace evergreen
