/**
 * @file Cosy.h
 * @brief "Gemütlich spielen" / "Cosy play": the modes beside the rounds. Minigolf in the clubhouse garden (nine lanes,
 *        the putter and the swing meter, hot seat for one to four, a scorecard), the walk (a course without counting:
 *        the golfer walks, the companion follows, benches and picnic blankets to sit on, a ball dropped and played
 *        anywhere, the photo mode) and the target games (Training.h's DrillE::TARGET and NEAREST, started from the same
 *        page; they play through the game's ordinary round).
 *
 * The game hands a whole frame to an active cosy mode (Game::frame(): input read, then Cosy::frame()); Cosy is a friend
 * of Game and drives its renderer, scenery, golfer, camera, companion and decor directly. Minigolf is in
 * MinigolfPlay.cpp and MinigolfScene.cpp, the walk in Walk.cpp, the target games in TargetGames.cpp.
 *
 * @author Rene Weller
 */
#pragma once

#include "Characters.h"
#include "Minigolf.h"

#include <functional>
#include <future>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace evergreen
{

class Game;
struct SettingsS;
struct CharacterS;
struct SwingPoseS;
struct CompanionFrameS;
struct CamInputS;
struct WalkFishingS;
struct HudContextS;

/** @brief A cosy mode. */
enum class CosyModeE : int
{
    NONE = 0,    ///< none
    MINIGOLF,    ///< minigolf in the clubhouse garden
    WALK         ///< the walk on a course
};

/**
 * @brief Asks for a cosy mode (the menu; Game::handleMenu() starts it on MenuEventE::START_COSY).
 * @param[in] mode    the mode
 * @param[in] course  the course (the walk's; minigolf: the garden takes the course's landscape)
 */
void cosyRequest( CosyModeE mode, int course );

/**
 * @brief Remembers that the next event (a target game) was asked for from the cosy page: the menu goes back there.
 * @param[in] on  it was
 */
void cosySetReturn( bool on );

/** @return the last event came from the cosy page (and forgets it) */
bool cosyTakeReturn();

/**
 * @param[in] s  the settings
 * @return the record line of minigolf ("Bestwert 21 Schläge" ...), empty when there is none
 */
std::string minigolfRecordText( const SettingsS &s );

/** @brief The garden's things that need the GPU (MinigolfScene.cpp). */
struct MiniSceneS;

/** @brief The cosy modes' state. */
class Cosy
{
public:
    Cosy();
    ~Cosy();

    /** @return a cosy mode runs */
    bool active() const { return m_mode != CosyModeE::NONE; }

    /** @return the mode */
    CosyModeE mode() const { return m_mode; }

    /**
     * @brief Starts the mode the menu asked for (cosyRequest()).
     * @param[in,out] g  the game
     * @return one was started
     */
    bool startPending( Game &g );

    /**
     * @brief Starts a mode named by the environment variable EVERGREEN_EVENT (minigolf, walk) for test runs.
     * @param[in,out] g  the game
     * @return one was started
     */
    bool startFromEnv( Game &g );

    /**
     * @brief A whole frame of the mode: input, update, drawing, the screenshot.
     * @param[in,out] g       the game
     * @param[in]     dt      seconds
     * @param[in]     render  draw it
     */
    void frame( Game &g, float dt, bool render );

    /**
     * @brief Frees what the mode built (before the window closes).
     * @param[in,out] g  the game
     */
    void shutdown( Game &g );

private:
    /** @brief A minigolf player's lane. */
    struct MiniCardS
    {
        int m_strokes[MiniHoleCount] = {};   ///< strokes per lane (0: not played yet)
        int total() const;
    };
    /** @brief The minigolf game's steps. */
    enum class MiniStepE : int
    {
        INTRO,      ///< the camera comes to the lane
        AIM,        ///< aiming
        SWING,      ///< the meter runs
        ROLL,       ///< the ball rolls
        RESULT,     ///< a moment after it stopped
        LANE_DONE,  ///< the lane's scores
        CARD,       ///< the final card
        PAUSE       ///< the little pause menu
    };
    /** @return somebody sits (or walks to the seat) by the water, the pause menu over it or not */
    bool fishSits() const;
    /** @brief The walk's steps. */
    enum class WalkStepE : int
    {
        WALK,       ///< walking about
        SIT,        ///< sitting on a bench or a blanket
        SHOT,       ///< a ball is played (the game's own shot screens)
        PAUSE,      ///< the little pause menu
        FISH        ///< sitting by the water with the rod (WalkFishing.cpp)
    };

    CosyModeE m_mode = CosyModeE::NONE;
    int       m_course = 0;
    float     m_clock = 0.0f;         ///< the mode's clock (s; the windmill turns with it)
    float     m_stepTime = 0.0f;      ///< seconds in this step
    int       m_pauseSel = 0;         ///< the pause menu's line
    float     m_soakSince = 0.0f;     ///< --soak: when the step last changed
    int       m_soakStep = -1;        ///< --soak: the step the watchdog saw last
    bool      m_demo = false;         ///< the computer plays (--demo)
    std::string m_banner, m_sub;      ///< a message
    float     m_bannerAge = 99.0f;

    // Minigolf.
    std::vector<MiniHoleS> m_lanes;          ///< the garden's lanes, standing on the ground
    MiniSceneS            *m_scene = nullptr;///< their meshes
    MiniStepE m_mini = MiniStepE::INTRO;
    MiniStepE m_miniPaused = MiniStepE::AIM; ///< the step under the pause
    int       m_lane = 0;                    ///< the lane played
    int       m_players = 1;                 ///< 1..4
    int       m_player = 0;                  ///< whose turn it is
    int       m_character[4] = {};           ///< each player's character
    CharacterS m_looks[4];                   ///< each player's golfer (hot seat: two alike wear different outfits)
    float     m_follow = 0.0f;               ///< seconds since the strike (the follow-through)
    float     m_resultTimer = 0.0f;          ///< the result's moment left
    bool      m_overview = false;            ///< the camera looks at the whole lane (C / Y)
    int       m_sailIdx = 0;                 ///< the sails' quarter turns so far (their sound)
    Vector2   m_rollDir{ 0.0f, 1.0f };       ///< the rolling ball's way, smoothed (the camera)
    float     m_accum = 0.0f;                ///< physics time not stepped yet
    MiniCardS m_card[4];                     ///< the scorecard
    int       m_strokes = 0;                 ///< the player's strokes on this lane
    MiniBallS m_ball;                        ///< the ball rolling
    Vector2   m_from{};                      ///< where the stroke was played from
    float     m_aim = 0.0f;                  ///< the aim (rad, lane frame)
    float     m_markPower = -1.0f;           ///< the power mark (negative: none)
    float     m_markAim = 1e9f;              ///< the aim it was worked out for
    float     m_markWait = 0.0f;             ///< seconds the aim stood still
    std::vector<Vector3> m_line;             ///< the putt line (assist)
    std::future<std::pair<MiniPlanS, float>> m_planJob;   ///< the computer's stroke and when to strike, planned on a worker
    MiniPlanS m_plan;                        ///< ... when it came
    bool      m_planned = false;
    float     m_strikeAt = -1.0f;            ///< the computer strikes at this clock time
    float     m_aiError = 0.0f;              ///< the computer's timing error (windows)
    float     m_sailNext = 0.0f;             ///< the next sail sweep's sound (clock)
    Vector3   m_camPos{}, m_camTarget{};     ///< the camera's wish
    float     m_camRate = 3.0f;              ///< how fast the camera follows
    BallS     m_ctxBall;                     ///< the ball as the critters and the companion see it
    Vector3   m_compBall{};                  ///< the companion's last spot (the photo mode keeps it there)
    float     m_compAim = 0.0f;              ///< ... and the aim beside it
    bool      m_posed = false;               ///< the photo mode's pose was shown last frame
    bool      m_recorded = false;            ///< the round's records were written

    // The walk.
    WalkStepE m_walkStep = WalkStepE::WALK;
    WalkStepE m_walkPaused = WalkStepE::WALK;
    int       m_hole = 0;                    ///< the course's hole walked on
    Vector3   m_at{};                        ///< the golfer's feet
    float     m_yaw = 0.0f;                  ///< the golfer faces
    float     m_speed = 0.0f;                ///< walking speed now (m/s)
    float     m_stride = 0.0f;               ///< the gait's phase
    float     m_camYaw = 0.0f;               ///< the camera's heading
    float     m_camTurn = 0.0f;              ///< the player's turn of the camera on top
    float     m_sit = 0.0f;                  ///< the seat's height while sitting
    Vector3   m_seat{};                      ///< where the golfer sits
    float     m_seatYaw = 0.0f;
    bool      m_ballOut = false;             ///< a ball lies on the course (played or dropped)
    int       m_walkShots = 0;               ///< balls played on this walk (the soak run ends after the demo's first)
    Vector2   m_touchFrom{};                 ///< a touch drag's start
    bool      m_touchDrag = false;
    float     m_touchTime = 0.0f;

    std::shared_ptr<WalkFishingS> m_fish;    ///< the fishing (WalkFishing.cpp)
    std::function<void()> m_afterWater;      ///< drawn after the water (the fishing's rings and drops)

    // Common.
    void leave( Game &g );
    void loadGarden( Game &g );
    void drawWorld( Game &g, const Camera3D &cam, const CharacterS *golfer, const Matrix &golferAt, float shadowRadius, const std::function<void()> &extra );
    void beginHud( Game &g );
    void endHud( Game &g );
    void drawBanner( Game &g );
    void companion( Game &g, Vector3 ball, float aim, bool pet, float dt, const CharacterS &who );
    bool pauseMenu( Game &g, const char *const *lines, int count, int &chosen );
    void drawPause( Game &g, const char *const *lines, int count );
    void say( const std::string &text, const std::string &sub );
    void soak( Game &g, int step, bool done );
    bool photo( Game &g, float dt, const CharacterS &who );
    float photoYaw( const Game &g, float yaw ) const;
    void photoHud( Game &g );
    HudContextS slimContext( Game &g ) const;   ///< what the slim display's pieces ask for (CosyHud.cpp)
    bool m_toasted = false;                     ///< the slim display has drawn the messages already in this picture

    // Minigolf (MinigolfPlay.cpp).
    void miniStart( Game &g );
    void miniFrame( Game &g, float dt, bool render );
    void miniBeginLane( Game &g );
    void miniBeginTurn( Game &g );
    void miniStrikeNow( Game &g );
    void miniEndStroke( Game &g );
    void miniNextTurn( Game &g );
    void miniPlaceGolfer( Game &g );
    void miniUpdateMark( int bounceLimit );
    void miniDraw( Game &g );
    void miniHud( Game &g );
    void miniPanels( Game &g );   ///< the detailed display
    void miniSlim( Game &g );     ///< the slim one (CosyHud.cpp)
    void miniCardDraw( Game &g, bool final );
    Vector3 miniWorld( Vector2 p, float lift = 0.0f ) const;
    void miniRecords( Game &g );
    int  miniBallLook( const Game &g, int p ) const;
    Color miniBallColour( const Game &g, int p ) const;

    // The walk (Walk.cpp).
    void walkStart( Game &g );
    void walkFrame( Game &g, float dt, bool render );
    void walkLoadHole( Game &g, int hole );
    void walkMove( Game &g, float dt );
    void walkDraw( Game &g );
    void walkHud( Game &g );
    void walkSlim( Game &g, const std::string &act );   ///< the slim display (CosyHud.cpp)
    bool walkFree( const Game &g, Vector3 p ) const;
    void walkBasket( const Game &g ) const;   ///< Easter: eggs are found on foot (Feasts.h)

    // Fishing on the walk (WalkFishing.cpp).
    void fishLoadHole( Game &g );
    bool fishNear( Game &g );
    void fishSit( Game &g );
    void fishStand( Game &g );
    void fishFrame( Game &g, float dt, bool action );
    void fishPose( Game &g, SwingPoseS &pose, float dt );
    void fishMotion( Game &g, const Matrix &gm, float dt );
    void fishCompanion( const Game &g, CompanionFrameS &f );
    void fishCamera( const Game &g, CamInputS &ci ) const;
    void fishDraw( Game &g, const Camera3D &cam, const Matrix &gm );
    bool fishHud( Game &g );
    Rectangle fishSlim( Game &g, const char *water, const std::vector<std::pair<std::string, bool>> &list );   ///< what bites here, slim (CosyHud.cpp)
    void fishFree();
    bool fishMayStand() const;
    bool fishDemoWants() const;
    bool fishSoakDone() const;
    int fishSoakStep() const;
    Vector3 bucketAt( const Game &g ) const;
    Rectangle fishUpButton() const;
    Matrix walkMatrix( const Game &g, float yaw ) const;
};

/**
 * @param[in] t  the hole
 * @param[in] p  a point (x, z)
 * @return the walk's golfer can stand there: inside the hole, dry, not in a trunk (Walk.cpp; the suite "fishing" too)
 */
bool walkGround( const Terrain &t, Vector3 p );

}   // namespace evergreen
