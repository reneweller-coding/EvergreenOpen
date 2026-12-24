/**
 * @file HighlightShow.h
 * @brief "Die schönsten Schläge": the scorecard's button and the little show behind it (Highlights.h chooses the shots).
 *
 * Between the shots a card tells what comes; behind it the hole is built again (the ground and the cameras' places on a
 * worker, the scenery on the main thread) in the round's season, weather and light, with the pin where it stood. The
 * golfer swings, the ball flies its recorded way, slowly by the cup. Any press goes on to the next shot, Esc / B ends
 * the show, F12 / Select or the button opens the photo mode in the middle of a shot. It ends on the scorecard.
 *
 * Like the cosy modes (Cosy.h) it takes whole frames of the game while it runs.
 *
 * @author Rene Weller
 */
#pragma once

#include "Highlights.h"
#include "Showcase.h"

#include <raylib.h>

#include <future>
#include <vector>

namespace evergreen
{

class Game;

/** @brief The round's best shots, recorded, offered and shown. */
class HighlightShow
{
public:
    /**
     * @brief A round starts.
     * @param[in] on  its best shots are collected (SettingsS::m_bestShots)
     */
    void roundStart( bool on );

    /**
     * @brief A struck ball has come to its end (before Game::shotEnded()).
     * @param[in] g        the game
     * @param[in] outcome  how
     */
    void shotDone( const Game &g, OutcomeE outcome );

    /** @brief The player's last shot was taken back. */
    void takeBack( int player ) { m_best.takeBack( player ); }

    /** @brief A hole starts again from its tee. */
    void holeAgain( int hole ) { m_best.holeAgain( hole ); }

    /**
     * @brief On the scorecard: chooses the shots once, looks whether the button is pressed.
     * @param[in,out] g  the game
     * @return the show has started
     */
    bool offer( Game &g );

    /** @return there is something to show on the scorecard (the button is there) */
    bool offered() const { return m_offered && !m_shots.empty(); }

    /** @return where the scorecard draws the button (Scorecard.h fills it) */
    Rectangle *button() { return &m_button; }

    /**
     * @param[in] g  the game
     * @return the button's text with its key
     */
    std::string buttonText( const Game &g ) const;

    /** @return the show runs */
    bool active() const { return m_active; }

    /**
     * @brief A whole frame of the show.
     * @param[in,out] g       the game
     * @param[in]     dt      seconds
     * @param[in]     render  draw it
     */
    void frame( Game &g, float dt, bool render );

    /** @return the card between the shots hides the world (Game::draw() leaves it out: the hole is being built) */
    bool worldHidden() const { return m_active && m_cover >= 1.0f; }

    /**
     * @brief Draws the captions and the card over the picture (inside Game::draw()).
     * @param[in] g  the game
     */
    void drawOver( Game &g ) const;

    /** @brief Waits for the worker (before the game ends). */
    void shutdown();

    /** @return --soak and the tests (EVERGREEN_BEST=1): the show is still to come or running */
    bool pending() const;

private:
    /** @brief What the show does. */
    enum class StepE : int
    {
        COVER,   ///< the card comes over the picture
        BUILD,   ///< the hole is built behind it
        READ,    ///< the card stays long enough to be read
        PLAY,    ///< the shot
        LEAVE    ///< the card comes once more, then the scorecard
    };
    /** @brief The buttons at the bottom right. */
    enum class ButtonE : int
    {
        PHOTO,   ///< the photo mode
        NEXT,    ///< the next shot
        DONE,    ///< back to the scorecard
        COUNT
    };

    void step( StepE s );
    void begin( Game &g );
    void build( Game &g );
    void stage( Game &g );
    void finish( Game &g );
    void play( Game &g, float dt );
    void camera( Game &g, float dt );
    Rectangle buttonRect( ButtonE b, bool touch ) const;
    int clicked( bool touch ) const;
    const HighlightS &shot() const { return m_shots[static_cast<size_t>( m_at )]; }

    Highlights                 m_best;              ///< the round's shots
    bool                       m_on = false;        ///< they are collected
    bool                       m_offered = false;   ///< the scorecard has asked for them
    bool                       m_seen = false;      ///< the show has been watched (EVERGREEN_BEST)
    std::vector<HighlightS>    m_shots;             ///< those shown
    Rectangle                  m_button{};          ///< the scorecard's button (design coordinates of the inner screen)
    bool                       m_active = false;    ///< the show runs
    StepE                      m_step = StepE::COVER;
    int                        m_at = 0;                       ///< which shot
    float                      m_stepTime = 0.0f;              ///< seconds in this step
    float                      m_total = 0.0f;                 ///< seconds since the show began
    double                     m_askedAt = 0.0;                ///< when the hole's building began (GetTime())
    float                      m_longestWait = 0.0f;           ///< the longest building, for the soak run's line
    float                      m_longestStage = 0.0f;          ///< the longest part of it on the main thread
    float                      m_cover = 0.0f;                 ///< how much of the card is over the picture (0..1)
    float                      m_t = 0.0f;                     ///< the ball's time (negative: before the strike)
    bool                       m_struck = false;               ///< the strike was heard
    bool                       m_landed = false;               ///< ... the landing
    bool                       m_in = false;                   ///< ... the cup
    int                        m_cam = 0;                      ///< which camera
    std::vector<HighlightCamS> m_cams;                         ///< the shot's cameras
    std::future<std::vector<HighlightCamS>> m_job;             ///< the ground and the cameras on a worker
    int                                     m_player = 0;      ///< the game's player before the show
    Vector3                                 m_look{};          ///< where the camera looks (smoothed)
    float                                   m_fov = 30.0f;     ///< ... its angle
    bool                                    m_snap = true;     ///< the next camera frame jumps
    bool                                    m_photo = false;   ///< the photo mode is open
};

}   // namespace evergreen
