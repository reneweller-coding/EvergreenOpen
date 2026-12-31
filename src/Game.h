/**
 * @file Game.h
 * @brief The game's flow: title and options, a round hole by hole (flyover, aim, swing, flight, result), the
 *        scorecard; the computer playing in --demo; screenshots and timed quits for the test runs.
 *
 * Adding a game mode: register a GameModeS (Round.h) in its own file; the title menu lists the modes. A mode that
 * needs more than a list of holes (match play, rivals) extends RoundS and the result step in Game::finishHole().
 *
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Autopilot.h"
#include "CameraRig.h"
#include "Clubhouse.h"
#include "Config.h"
#include "Cosy.h"
#include "Decor.h"
#include "Film.h"
#include "GameHud.h"
#include "GameTeam.h"
#include "Golfer.h"
#include "GraphicsAuto.h"
#include "HighlightShow.h"
#include "Input.h"
#include "Menu.h"
#include "Renderer.h"
#include "Round.h"
#include "Scenery.h"
#include "Touch.h"
#include "Showcase.h"
#include "SwingStage.h"
#include "Ui.h"

#include <future>
#include <memory>
#include <string>
#include <vector>

namespace evergreen
{

/** @brief The game's screens and phases. */
enum class ScreenE
{
    TITLE,       ///< a menu page over the course (title, main menu, setup, options ... see Menu.h)
    INTRO,       ///< the hole's flyover
    AIM,         ///< setting up a shot
    SWING,       ///< the meter runs
    FLIGHT,      ///< the ball moves
    RESULT,      ///< a moment after the ball stopped
    HOLE_DONE,   ///< the hole's score
    SCORECARD,   ///< the round's final card
    PAUSE,       ///< paused (the pause menu, or the how-to cards)
    CHOICE       ///< a team chooses the ball it plays on (GameTeam.cpp)
};

/** @brief The game. */
class Game
{
public:
    /**
     * @brief Creates the game.
     * @param[in,out] settings  the settings (changed by the options, saved by main)
     * @param[in]     launch    the command line
     */
    Game( SettingsS &settings, const LaunchS &launch );

    /** @brief Loads everything (the window exists). */
    void init();

    /**
     * @brief One frame: input, update, drawing, screenshots.
     * @param[in] dt      seconds since the last frame
     * @param[in] render  draw it (--demo-speed N steps N - 1 frames without drawing)
     */
    void frame( float dt, bool render = true );

    /** @return the process's exit code (0; a soak test's failure: 2 stuck, 3 not finished in time) */
    int exitCode() const { return m_exitCode; }

    /** @brief Frees everything (before the window closes). */
    void shutdown();

    /** @return the game wants to end */
    bool wantsQuit() const { return m_quit; }

private:
    friend class InputScript;   ///< --script: the test runs' player reads the screen and the meter (InputScript.h)
    std::string m_scriptShot;   ///< --script: a picture to take at the end of the next drawn frame
    friend class HighlightShow;   ///< the best shots after a round (HighlightShow.h) use the game's renderer, scenery and golfer
    friend class Cosy;   ///< the cosy modes (minigolf, the walk) drive the game's renderer, scenery, golfer and camera
    SettingsS &m_settings;
    LaunchS    m_launch;
    bool       m_quit = false;
    int        m_exitCode = 0;            ///< see exitCode()
    ScreenE    m_soakScreen = ScreenE::TITLE;   ///< --soak: the screen the watchdog saw last
    float      m_soakSince = 0.0f;        ///< --soak: when it changed (simulated seconds)
    bool       m_soakDone = false;        ///< --soak: the round or event came to its end

    /** @brief --soak: ends the run when the round or event is over; the watchdog fails a screen held 60 s (GameSoak.cpp). */
    void soakCheck();
    ScreenE    m_screen = ScreenE::TITLE;
    ScreenE    m_paused = ScreenE::AIM;   ///< the screen under the pause
    float      m_time = 0.0f;             ///< seconds since the start
    float      m_screenTime = 0.0f;       ///< seconds on this screen
    int        m_menu = 0;                ///< the menu's selected line
    bool       m_shotTaken = false;
    int        m_shotCount = 0;
    std::vector<float> m_frameTimes;      ///< --bench
    GraphicsWatch      m_watch;           ///< "Grafik: automatisch": how smoothly it runs (GraphicsAuto.h)

    Renderer  m_renderer;
    Ui        m_ui;
    Input     m_input;
    Touch     m_touch;      ///< the on-screen controls (Android, --touch)
    InputS    m_in;
    Audio     m_audio;
    Film      m_film;   ///< --film
    CameraRig m_camera;
    Golfer    m_golfer;
    Terrain   m_terrain;
    Scenery   m_scenery;
    Showcase  m_show;                    ///< the presentation: shot cameras, slow motion, replays, banners
    HolePlay  m_play;                    ///< the player whose turn it is (saved to m_plays on a change)
    HolePlay  m_plays[4];                ///< every player's hole
    int       m_player = 0;              ///< whose turn it is
    int       m_powerLeft[4] = {};       ///< each player's power shots
    Menu      m_menuUi;                  ///< the menu pages
    Clubhouse m_clubhouse;               ///< the title's and the main menu's terrace (Clubhouse.h)
    /** @return the clubhouse's terrace is the scene now (the title's screen, no golfer preview) */
    bool      clubhouseShown() const;
    std::string m_note;                  ///< a standing note under the hole panel (penalty explanations)
    bool      m_tutorialPending = false; ///< the how-to cards come at the first aim
    bool      m_tutorialRun = false;     ///< this round is the how-to round (no records)
    RoundS    m_round;
    LightS    m_light;
    Texture2D m_minimap = {};
    Mesh      m_ballMesh = {};    ///< the ball
    Mesh      m_discMesh = {};    ///< a unit disc (the ball's shadow)
    std::vector<std::unique_ptr<DecorLayer>> m_decor;
    bool      m_holeLoaded = false;
    int       m_loadedHole = -1;
    std::future<void> m_groundJob;           ///< the title hole's Terrain built on a worker while the golfers load (init())
    int               m_groundHole = -1;     ///< ... for this hole index (-1: none)
    int               m_groundCourse = -1;   ///< ... of this course
    int       m_loadedCourse = -1;   ///< the course the loaded hole belongs to

    // The shot.
    ShotSetupS   m_setup;
    SwingMeter   m_meter;
    Autopilot    m_pilot;
    ShotPlanS    m_plan;
    SwingResultS m_aiSwing;
    bool         m_demo = false;
    int          m_powerShots = 3;
    bool         m_look = false;               ///< the camera looks ahead to the landing
    float        m_idle = 0.0f;                ///< seconds since the player last did something about the shot (the key hints)
    float        m_spinBudget = 1.0f;          ///< seconds of in-flight spin left
    std::vector<Vector3> m_preview;            ///< the preview's path
    size_t       m_previewLand = 0;            ///< where in it the ball first lands
    /** @brief Works out where the pin is on the power meter (powerToPin()) for the setup as it is. */
    void updatePinPower();
    PinPowerS    m_pinPower;                   ///< the pin on the power meter
    Vector2      m_pinPowerImpact{};           ///< the impact point it was worked out for
    PuttAimS     m_puttAim;                    ///< the putt's aim point (assist; worked out with the mark's power)
    void updatePuttAim();
    void drawPuttAim();
    SwingStageS  m_swing;                      ///< the favourite shots, the drawn swing, the strike's effects (GameSwing.cpp)
    int  favouriteClubHere( int from = -1 ) const;   ///< the club for the golfer's favourite from here (from: instead of the one chosen; -1: not from here)
    void favouriteCheck();                     ///< the setup changed: does the favourite still fit, can it be chosen?
    void favouriteAim();                       ///< its start line (the curve, the wind)
    void favouritePlanned( const Vector3 &rest );   ///< the aim is the planned line, which ends there
    void favouriteSet( int side );             ///< chooses it (+1 / -1: the curve's side) or lays it aside (0)
    void favouriteKeys();                      ///< the power shot's and the favourite's buttons
    void favouriteStruck( const SwingResultS &r );   ///< counts a strike for it, or uses it up
    void favouriteTakeBack( int player );      ///< a shot taken back gives the charge back as it was
    void strokeFrame( float dt );              ///< before the input is read: what draws the club
    bool strokeAim( float dt );                ///< aiming: the drawn swing begins. @return it has
    bool strokeSwing( float dt );              ///< the drawn swing goes on. @return it is one
    bool spinSettled();                        ///< after a drawn swing the stick was in the middle again
    void strikeFelt( const SwingResultS &r, SurfaceE lie );   ///< the strike's sound, sparks, rumble, hold
    void holedFelt();                          ///< the ball is in: its own moment
    void rumbleWith( const RumbleS &r ) const;   ///< both motors
    Camera3D nudged( Camera3D cam ) const;     ///< the camera with the strike's nudge
    float        m_shotWindTime = 0.0f;        ///< the wind's clock when the shot was set up (the mark's wind: no gusts later)
    bool         m_previewDirty = true;
    Vector3      m_aimFocus{};                 ///< the aim camera's focus (the preview's landing, kept still while the marker rises)
    std::vector<Vector3> m_trail;             ///< the ball's recent path in flight
    Vector3      m_landing{};                  ///< where the struck ball will come down
    bool         m_landingCam = false;
    float        m_resultTimer = 0.0f;
    OutcomeE     m_outcome = OutcomeE::NONE;

    // The golfer.
    SwingPoseS m_pose;
    Vector3    m_golferAt{};
    float      m_golferYaw = 0.0f;
    std::vector<int> m_lineup;                 ///< `--page lineup`: these characters side by side on the tee (screenshots)
    float      m_follow = 0.0f;                ///< the follow-through's time
    float      m_react = 0.0f;                 ///< the reaction's target (-1 .. 1)
    bool       m_posed = false;                ///< the photo mode's pose was on last frame

    // Messages.
    std::string m_banner, m_subBanner;
    float       m_bannerAge = 99.0f;
    Color       m_bannerColor = WHITE;

    /** @brief Starts a round of the chosen mode. */
    void startRound();
    /** @brief Builds the current hole. */
    void loadHole();
    /** @brief The frame rate's cap from the setting or the render profile (SetTargetFPS). */
    void applyFrameRate();
    /** @brief Sets up the next shot. */
    void beginShot();
    /** @brief The golfer's eyes follow the struck ball (SwingPoseS::m_gaze), in play and in the show of the best shots. */
    void gazeAtBall( bool follow, Vector3 ball );
    /** @brief The lantern festival's evening rounds: dark enough for paper lanterns from the first tee on. */
    void lanternDusk( MoodE mood ) const;
    /** @brief Recomputes the trajectory preview. */
    void updatePreview();
    /** @brief Keeps the aim camera's focus where the preview lands, except while the marker rises. */
    void updatePreviewFocus();
    /** @brief The swing is over: hits the ball. */
    void strike();
    /** @brief A shot ended. */
    void shotEnded( OutcomeE o );
    /** @brief The hole is over. */
    void finishHole();
    /** @brief After a restored backup (GameSave.cpp): everything kept from the settings is read again. */
    void applyRestored();
    /** @return the golfer whose turn it is swings left-handed (the player's choice; a computer rival never) */
    bool leftHanded() const;
    /** @brief Places the golfer at the ball for the aim. */
    void placeGolfer();
    /** @brief The club changed: type, range, preview. */
    void clubChanged();
    /** @brief Turns the aim back to the pin (or, with the aim assists, to the planned line). */
    void aimAtPin();
    /** @return the character in use */
    const CharacterS &golfer() const;
    /** @return a player's golfer (a match's rival wears their own look) */
    const CharacterS &lookOf( int p ) const;
    /** @return the wind seed of the loaded hole (an event may have its own) */
    unsigned holeSeed() const;
    /** @return the computer plays this turn (the demo, or a match's rival) */
    bool computerTurn() const;
    /** @return the distance from the ball to its target along the aim (for the club and the power mark) */
    float targetDistance() const;

    /** @brief Updates by screen. */
    void updateAim( float dt );
    void updateSwing( float dt );
    void updateFlight( float dt );
    void updateCamera( float dt );

    /** @brief Draws. */
    void draw();
    void drawScene();
    void drawPreview();
    /** @brief The green's slope for a putt: heights against the hole as colours, arrows wandering downhill. */
    void drawSlopeGrid();
    /** @brief The colour-blind modes' plus and minus on the green (higher and lower than the hole). */
    void drawSlopeMarks( Vector3 mid, float reach );
    /** @brief Works out the colours of drawSlopeGrid() for the ball's place. */
    void buildSlopeMap();
    std::vector<Vector3> m_slopePoints;   ///< its triangles
    std::vector<Color>   m_slopeColors;   ///< their colours
    Vector3              m_slopeFor{};    ///< the ball's place they were built for
    /** @brief The dashed guide line on the ground from the ball to the pin (aiming only). */
    void drawGuideLine();
    void drawOtherBalls( const Camera3D &cam );

    // Hot seat, menus, records.
    /** @brief Every player's hole starts (after loadHole's m_play.start). */
    void beginHolePlayers();
    /** @brief Makes another player the one whose turn it is. */
    void selectPlayer( int p );
    /** @brief A turn is over: the next player (the farthest from the cup), or the hole is finished. */
    void endTurn();
    /** @brief Takes the player's last shot back (a mulligan) if possible. */
    void doTakeBack();
    /** @return a mulligan is possible now */
    bool canTakeBack() const;
    /** @brief The hole's result is in: the card, the records. */
    void advanceAfterHole();
    /** @return the run writes personal records and achievements (no demo, no screenshot run, no practice, no team round) */
    bool recording() const;
    /** @return the run writes anything (as recording(), a team round too: it has records and stickers of its own) */
    bool keeping() const;
    /** @return the character of a player */
    int characterOf( int p ) const;
    /** @return what the menu needs */
    MenuEnvS menuEnv();
    /** @brief Does what the menu asked. */
    void handleMenu( const MenuOutS &o );
    /** @brief Back to the main menu (the course behind it reloaded). */
    void returnToMenu();
    /** @brief The course or the tee time changed in the setup: the backdrop. */
    void refreshBackdrop();
    /** @brief Opens the pause menu (or a page over the round). */
    void openMenuOver( PageE page );
    /** @brief The light of a course (the setup's tee time overrides). */
    MoodE moodFor( const CourseSpecS &c ) const;

    /** @return true when the round, the walk or the minigolf is wished for at night (Night.h; never the daily round) */
    bool nightWished() const;
    /** @brief Rumbles the gamepad a moment. */
    void rumble( float strength, float seconds ) const;
    /** @brief Fills the settings and a round with sample data (--page screenshots). */
    void preparePage();
    /** @return the camera for the characters page */
    Camera3D characterCamera() const;

    /** @brief Shows a message. */
    void say( const std::string &text, const std::string &sub, Color c );
    /** @brief Saves the screenshot when it is time. */
    void takeScreenshot();
    /** @brief Tells the caddie companion what goes on (GameCompanion.cpp). */
    void companionFrame( DecorContextS &ctx );

    // The friendship with the companions and the terrace's acorns (GameFriends.cpp).
    void friendsHole();                 ///< a hole was finished together: hearts, a team's acorns
    bool teamOfPlayers( int team ) const;   ///< somebody at the controls is in this team
    void friendsPet( int companion );   ///< a pat
    void acornsRound();                 ///< the round's acorns, told at its end
    void acornToast( int n );           ///< ... that note

    // A team round (TeamPlay.h): the turns, the choice, the partner who stands by, the high five (all in GameTeam.cpp).
    TeamStageS m_team;   ///< what it shows
    /** @return a player's golfer swings left-handed */
    bool leftHandedOf( int p ) const;
    /** @brief The turn goes to a player, whose ball the rules have put in place. */
    void teamSelect( int p );
    /** @brief What comes next: a shot, the choice, the hole's end. */
    void teamGoOn( const TeamStepS &step );
    /** @brief A shot's result has shown. */
    void teamEndTurn();
    /** @brief The last shot is taken back. */
    void teamTakeBack();
    /** @brief The choice of the best ball: left/right, confirm, a tap. */
    void updateChoice( float dt );
    /** @return the marked ball can be taken back */
    bool teamChoiceTakesBack() const;
    /** @brief Finds the choice's camera: all balls ahead of it, the way to the hole behind them. */
    void teamChoiceCamera();
    /** @brief A shot is set up: who stands by, and where. */
    void teamShotBegins();
    /** @brief ... it has ended: glad or comforting, a high five to come. */
    void teamShotEnded( OutcomeE o );
    /** @brief Finds the high five's places and its camera. @return there are some */
    bool teamPlanFive();
    /** @return a standing figure's pose with a reaction */
    SwingPoseS teamPose( ReactionE r, float weight, float clock ) const;
    /** @brief Poses the partner for this frame. @return the player's own pose */
    const SwingPoseS &teamFigures( float dt );
    /** @brief New Year's fireworks begin: the partner stands beside the player, seen from the finale's camera (Feasts.h). */
    void teamFinale();
    /** @brief Draws the partner (in the shadow pass too). */
    void teamDraw();
    /** @brief The choice's and the high five's camera. @return it is one of them */
    bool teamCamera( CamInputS &in, CamModeE &mode ) const;
    /** @brief The photo mode's team picture: the partner poses beside the player. */
    void teamPhoto( const SwingPoseS &pose );
    /** @brief The partner's companion. */
    void teamCompanion( DecorContextS &ctx );
    /** @return a player's ball is not shown on its own (it is the team's one ball) */
    bool teamBallHidden( int p ) const;
    /** @brief What the HUD says of the team; the choice's panel. */
    void teamHudFrame( HudContextS &h );
    void teamDrawChoice();
    /** @brief A hole, the round is over. */
    void teamHoleFinished();
    void teamRoundOver();
    /** @brief A team page for --page (teamsetup, teamcard, teaminterim, teamhud, teamchoice). @return it is one */
    bool teamSamplePage( const std::string &name );
    Cosy m_cosy;   ///< the cosy modes (Cosy.h), outside the rounds
    HighlightShow m_best;      ///< the round's best shots (HighlightShow.h), offered on the scorecard
    bool m_cosyShot = false;   ///< a ball played on the walk: no stroke count, no score banners or calls
};

}   // namespace evergreen
