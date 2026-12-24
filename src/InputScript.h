/**
 * @file InputScript.h
 * @brief `--script FILE|"COMMANDS"`: a hidden test run that plays the player: real key presses, clicks and taps go through
 *        raylib's input state (so Input.cpp, the menus, the photo mode and the touch layer read them as from a device).
 *
 * Commands, one a line or separated by ';', '#' starts a comment:
 *
 *     key NAME [N]        press a key N times (up down left right enter esc space tab ... or one letter or digit, f12)
 *     hold NAME S         hold it S seconds
 *     goto TEXT           walk down the menu page to the row whose label or value contains TEXT (fails when there is none)
 *     choose TEXT         goto, then Enter
 *     page NAME           fails unless the page on top is that one (pageFromName())
 *     expect TEXT         fails unless a row of the page or the backup page's message contains TEXT
 *     rows                prints the page's rows
 *     wait S              S seconds; until SCREEN S: until the screen (AIM, SCORECARD, TITLE ...), at most S seconds
 *     swing               a whole swing with the space bar: the power mark's power, the accuracy click at the line; with
 *                         the drawn swing (swing_mode 1, 2) drawn with the mouse or the finger
 *     draw [P [X [T]]]    a drawn swing: power P (0: the mark's), X beside the line (0.1: a tenth of the range to the right),
 *                         T seconds on the way through (0.34 is even); "draw P 0 0" is led slowly back
 *     pad on|off          a gamepad is there: "draw" and "swing" draw with its stick (swing_mode 1 the right, 2 the left one)
 *     stick X Y S [lb]    its right stick held at X (right), Y (back) for S seconds, with LB
 *     play N              N holes with swings like that, on to the next hole (the round counts: records, medals, ghost);
 *                         New Year's fireworks after the last hole are left to the script
 *     tap X Y, drag X Y X2 Y2   the mouse, or with --touch the finger, in pixels
 *     set KEY=VALUE       a line of settings.ini into the settings in memory
 *     shot NAME           a picture into --out (default: the settings folder), NAME.png
 *     dump NAME           the settings in memory into --out, NAME.ini
 *     quit                the game ends as a player would end it (the settings are saved)
 *
 * The run needs a settings folder of its own (--settings-dir or EVERGREEN_SETTINGS_DIR) and refuses to start without:
 * unlike other hidden runs it saves. Exit code 4 when a command failed.
 *
 * @author Rene Weller
 */
#pragma once

#include "SwingStick.h"

#include <string>
#include <vector>

namespace evergreen
{

class Game;

/** @brief A script of player input. */
class InputScript
{
public:
    /**
     * @brief Reads the script.
     * @param[in] spec  a file, or the commands themselves
     * @param[in] out   the folder for pictures and dumps
     * @return it has commands and no unknown ones
     */
    bool load( const std::string &spec, const std::string &out );

    /** @return there is a script */
    bool active() const { return !m_steps.empty(); }

    /**
     * @brief Before a frame of the game: presses and releases what the script wants.
     * @param[in,out] game  the game
     */
    void step( Game &game );

    /** @return the script is over (it said quit, came to its end or failed) */
    bool done() const { return m_done; }

    /** @return a command failed */
    bool failed() const { return m_failed; }

private:
    /** @brief One command. */
    struct StepS
    {
        std::string m_name;       ///< the command
        std::string m_text;       ///< the rest of the line
        int         m_line = 0;   ///< for the messages
    };

    std::vector<StepS> m_steps;               ///< the script
    std::string        m_out;                 ///< where pictures and dumps go
    size_t             m_at = 0;              ///< the command under way
    int                m_phase = 0;           ///< frames or tries within it
    int                m_idle = 30;           ///< frames to wait before the next
    int                m_downKey = 0;         ///< a key to let go of
    int                m_downFor = 0;         ///< ... in so many frames
    bool               m_mouseDown = false;   ///< the button or finger is down
    int                m_holesLeft = -1;      ///< play N
    bool               m_pad = false;         ///< a gamepad is there
    float              m_strokeTime = -1.0f;  ///< a drawn swing: seconds since it began (< 0: not yet)
    StrokeCurveS       m_curve;               ///< ... its movement
    Vector2            m_strokeFrom{};        ///< ... where the button went down
    bool               m_done = false;
    bool               m_failed = false;

    void press( int key, int frames = 1 );
    void fail( const std::string &why );
    void next( int idle = 8 );
    bool swingStep( Game &game );
    bool drawStep( Game &game, float power, float side, float through );
    void letGo();
};

}   // namespace evergreen
