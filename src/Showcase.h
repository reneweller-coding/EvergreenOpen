/**
 * @file Showcase.h
 * @brief The round's presentation: which camera watches each shot (the director), slow motion near the cup, the
 *        instant replay of great shots, the banners and shot tags, the distance read-outs, the longest-drive markers,
 *        confetti and sparkles, a divot on iron shots, the depth of field and the result's vignette, the photo mode.
 *
 * Game feeds it the shot's moments (shotStruck(), flight(), shotEnded()) and asks it for the camera, the time scale
 * and the replay's ball; the HUD (GameHud.cpp) draws from its read-only state.
 *
 * @author Rene Weller
 */
#pragma once

#include "Ball.h"
#include "CameraRig.h"
#include "Clubs.h"
#include "PhotoPad.h"
#include "Renderer.h"
#include "Round.h"
#include "Shot.h"

#include <string>
#include <vector>

namespace evergreen
{

/** @brief What kind of banner shows. */
enum class BannerE
{
    NONE,      ///< nothing
    MESSAGE,   ///< a friendly line ("Auf dem Grün!")
    SCORE      ///< the hole's score ("Birdie!"), with a ribbon and a little dance
};

/** @brief A screen-space bit of confetti or a sparkle in the HUD. */
struct ConfettiS
{
    Vector2 m_pos{};     ///< 0..1 of the screen
    Vector2 m_vel{};     ///< per second
    float   m_spin = 0.0f;
    float   m_angle = 0.0f;
    float   m_age = 0.0f;
    float   m_life = 3.0f;
    float   m_size = 1.0f;   ///< design pixels / 10
    Color   m_color = WHITE;
    bool    m_star = false;  ///< a sparkle (a four-pointed star) instead of a paper strip
};

/** @brief The facts of a shot when it is struck. */
struct ShotFactsS
{
    Vector3      m_origin{};                     ///< where it starts
    SurfaceE     m_lie = SurfaceE::TEE;          ///< from where
    ClubKindE    m_club = ClubKindE::IRON;       ///< with what
    ShotTypeE    m_type = ShotTypeE::NORMAL;     ///< how
    SwingResultS m_swing;                        ///< the meter's result
    int          m_stroke = 1;                   ///< the stroke's number on the hole
    int          m_par = 4;                      ///< the hole's par
    float        m_toPin = 0.0f;                 ///< distance to the pin before the shot (m)
    float        m_aim = 0.0f;                   ///< the aim (rad)
    bool         m_leftHanded = false;           ///< a left-hander struck it (hook and slice swap names)
    bool         m_glitter = true;               ///< 0.7's glitter and divots (false: the strike has its own sparks, Impact.h)
};

/** @brief The round's presentation. */
class Showcase
{
public:
    /**
     * @brief Makes the meshes, reads the debug wishes.
     * @param[in] show  --show: "slowmo" forces slow motion near the end of each shot, "replay" an instant replay of
     *                  each shot, "banners" cycles every banner while aiming, "fx" puffs, splashes and divots in front
     *                  of the camera every 2 s, "photo" opens the photo mode at once
     * @param[in] cam   --cam: follow | landing | side | green (every long shot with that camera)
     */
    void init( const std::string &show, const std::string &cam );

    /** @brief Frees the meshes. */
    void shutdown();

    /**
     * @brief A hole starts.
     * @param[in] terrain       the hole
     * @param[in] recordDrive   the course's longest drive (m; 0: none)
     */
    void holeStart( const Terrain &terrain, float recordDrive );

    /**
     * @brief A shot was struck (after HolePlay::hit()).
     * @param[in] play   the hole (the ball just launched)
     * @param[in] facts  how
     */
    void shotStruck( const HolePlay &play, const ShotFactsS &facts );

    /**
     * @brief The ball moved on (FLIGHT): records it, looks for slow-motion moments, cuts the cameras.
     * @param[in] play    the hole
     * @param[in] events  this step's ball events
     */
    void flight( const HolePlay &play, const std::vector<BallEventS> &events );

    /**
     * @brief The shot is over.
     * @param[in] o     how it ended
     * @param[in] play  the hole
     * @return the seconds the result should stay longer (a replay)
     */
    float shotEnded( OutcomeE o, const HolePlay &play );

    /**
     * @brief The hole's score banner.
     * @param[in] strokes  strokes
     * @param[in] par      par
     * @param[in] sub      the line under it
     */
    void score( int strokes, int par, const std::string &sub );

    /**
     * @brief A friendly message.
     * @param[in] text  the big line
     * @param[in] sub   the line under it
     * @param[in] c     its colour
     */
    void say( const std::string &text, const std::string &sub, Color c );

    /**
     * @brief Moves time on (real seconds).
     * @param[in] dt        seconds
     * @param[in] aiming    the player sets up a shot
     * @param[in] result    the result screen shows
     * @param[in] camera    the frame's camera
     */
    void update( float dt, bool aiming, bool result, const Camera3D &camera );

    /** @return how fast the ball's time runs (slow motion < 1) */
    float timeScale() const { return m_scale; }

    /** @return slow motion is on (for the HUD) */
    bool slowMotion() const { return m_scale < 0.8f; }

    /**
     * @brief The camera for the ball's flight and the result.
     * @param[in,out] in    the camera's input (origin, landing, side, cut set here)
     * @param[in]     putt  the shot is a putt
     * @return the mode
     */
    CamModeE shotCamera( CamInputS &in, bool putt ) const;

    /** @brief Starts the replay of the last shot (from the result screen). */
    bool startReplay();
    /** @return a recorded shot can be replayed */
    bool canReplay() const { return m_frames.size() > 10 && !m_replay; }
    /** @return the replay runs */
    bool replaying() const { return m_replay; }
    /** @brief Stops the replay. */
    void stopReplay() { m_replay = false; }
    /** @return the replayed ball */
    Vector3 replayBall() const { return m_replayBall; }
    /** @return the last shot's facts */
    const ShotFactsS &facts() const { return m_facts; }
    /**
     * @brief Goes through the last shot's recorded frames (the best shots, HighlightShow.h).
     * @param[in] f  called with the ball's time and place
     */
    template <class F> void eachFrame( F f ) const
    {
        for ( const FrameS &m : m_frames ) f( m.m_t, m.m_pos );
    }
    /**
     * @brief The best shots' show moves the replay's ball itself.
     * @param[in] on    it runs
     * @param[in] ball  the ball
     */
    void bestBall( bool on, Vector3 ball ) { m_replay = on, m_replayBall = ball, m_replayNear = false; }
    /** @return the replay is over or cut short (a replay ran and ended this frame) */
    bool replayDone() const { return m_replayEnded; }
    /**
     * @brief The replay's camera.
     * @param[out] in  free position, target, field of view
     */
    void replayCamera( CamInputS &in ) const;

    /** @return the photo mode is on */
    bool photo() const { return m_photo; }
    /**
     * @brief The photo mode's frame: the free camera moves, a picture is taken.
     * @param[in] dt      seconds
     * @param[in] start   where the camera starts when the mode opens
     * @param[in] target  what it looks at then
     * @param[in] terrain the hole (stays above the ground)
     * @return the photo mode is still on
     */
    bool photoUpdate( float dt, Vector3 start, Vector3 target, const Terrain &terrain );
    /** @brief Draws the photo mode's touch controls (nothing without touch). */
    void drawPhotoPad( const Ui &ui ) const;
    /** @return true when the photo key went down (opens the mode) */
    bool photoKey() const;
    /**
     * @brief Holds the test hook back (`--show photo` opens the mode by itself): the walk and the minigolf hold it until
     *        the figure stands in the picture. Keys, the pad and the pause menu's row are not held.
     * @param[in] hold  keep the hook from opening the mode this frame
     */
    void holdPhotoHook( bool hold ) { m_photoHookHeld = hold; }
    /**
     * @brief The photo mode's camera.
     * @param[out] in  free position, target, field of view
     */
    void photoCamera( CamInputS &in ) const;
    /** @brief Saves the frame if a photo was asked for (after EndDrawing). */
    void afterFrame();
    /** @return the file the last photo went to ("" none) */
    const std::string &lastPhoto() const { return m_lastPhoto; }
    /** @return a photo is being taken this frame (no hints on it) */
    bool capturing() const { return m_capture; }
    /** @return the photo mode's filter (PhotoFilterE, PhotoFrames.h; settings stat "photo:filter") */
    int photoFilter() const { return m_photoFilter; }
    /** @return the photo mode's frame (PhotoFrameE; settings stat "photo:frame") */
    int photoFrame() const { return m_photoFrame; }
    /** @return seconds since the pose began (the golfer cheers, the companion sits by; the animals look), -1 none */
    float photoPose() const { return m_photo && m_poseOn ? m_poseT : -1.0f; }
    /** @return a picture was asked for since the last call (the shutter's sound), once */
    bool takeShutter()
    {
        const bool s = m_shutter;
        m_shutter = false;
        return s;
    }
    /**
     * @brief What the photo is of (the golfer): the lens focuses there when it is near the picture's middle.
     * @param[in] at  the subject's middle
     */
    void setPhotoSubject( Vector3 at ) { m_subject = at, m_hasSubject = true; }
    /** @brief Opens the photo mode with the next photoUpdate() (the pause menu's row, touch). */
    void askPhoto() { m_photoAsked = true; }
    /** @return the photo mode was asked for (askPhoto()) and not yet opened */
    bool photoAsked() const { return m_photoAsked; }

    /**
     * @brief Draws the 3D parts: markers, sparkles, the divot (inside Renderer::begin()/end()).
     * @param[in,out] r       the renderer
     * @param[in]     terrain the hole
     */
    void draw3D( Renderer &r, const Terrain &terrain ) const;

    /**
     * @brief Sets the lens for the frame: depth of field in replays and photos.
     * @param[in,out] r       the renderer
     * @param[in]     camera  the frame's camera
     */
    void lens( Renderer &r, const Camera3D &camera ) const;

    // What the HUD reads.
    BannerE            bannerKind() const { return m_bannerKind; }
    const std::string &bannerText() const { return m_banner; }
    const std::string &bannerSub() const { return m_bannerSub; }
    Color              bannerColor() const { return m_bannerColor; }
    float              bannerAge() const { return m_bannerAge; }
    int                bannerScore() const { return m_bannerScore; }   ///< strokes - par of a SCORE banner
    const std::string &tagText() const { return m_tag; }
    const std::string &tagSub() const { return m_tagSub; }
    Color              tagColor() const { return m_tagColor; }
    float              tagAge() const { return m_tagAge; }
    bool               tagPerfect() const { return m_tagPerfect; }
    const std::vector<ConfettiS> &confetti() const { return m_confetti; }
    float              vignette() const { return m_vignette; }
    /** @brief The distance read-out: carry, total, to go. */
    struct ReadoutS
    {
        bool  m_show = false;     ///< anything to show
        bool  m_flying = false;   ///< the ball is still in the air (the carry counts up)
        bool  m_landed = false;   ///< it touched down
        bool  m_rest = false;     ///< it lies still
        bool  m_putt = false;     ///< a putt (only "to go")
        float m_carry = 0.0f;     ///< m
        float m_total = 0.0f;     ///< m
        float m_toGo = 0.0f;      ///< m to the pin
        float m_age = 0.0f;       ///< seconds since the shot
        bool  m_holed = false;    ///< in the cup
        float m_along = 0.0f;     ///< where it lies against the pin along the line of play: m past it (negative: short)
        float m_right = 0.0f;     ///< m to the right of the line to the pin (negative: left)
    };
    const ReadoutS    &readout() const { return m_readout; }
    /** @brief A marker in the world with its label (projected each frame). */
    struct MarkerS
    {
        bool        m_on = false;
        Vector3     m_pos{};
        Vector2     m_screen{};     ///< where it shows (pixels)
        bool        m_visible = false;
        bool        m_close = false;    ///< right before the camera (the ball is that very drive): not drawn, it would stand in the golfer
        std::string m_label;
        Color       m_color = WHITE;
    };
    const MarkerS     &driveMarker() const { return m_drive; }
    const MarkerS     &recordMarker() const { return m_record; }
    bool               replayBadge() const { return m_replay; }
    float              replayAge() const { return m_replayT - m_replayFrom; }
    float              slowAge() const { return m_slowAge; }
    /**
     * @return the HUD should keep quiet: a replay (or one about to start), a banner, slow motion or the photo mode is
     *         on. Small pop-ups (toasts, discoveries) wait meanwhile; hudQuiet() gives the same to code without a Showcase.
     */
    bool               quiet() const;

private:
    /** @brief A recorded moment of the shot. */
    struct FrameS
    {
        float   m_t;     ///< the ball's own time
        Vector3 m_pos;   ///< the ball
    };
    /** @brief A 3D bit (sparkle, divot, soil). */
    struct BitS
    {
        Vector3 m_pos{}, m_vel{};
        float   m_age = 0.0f, m_life = 1.0f, m_size = 0.05f, m_fall = 9.81f, m_drag = 0.5f;
        Color   m_color = WHITE;
        bool    m_glow = false;   ///< a sparkle (additive look: bright, no shadow)
    };

    // Debug wishes.
    bool        m_forceSlow = false, m_forceReplay = false, m_cycleBanners = false, m_fx = false, m_photoAtStart = false;
    std::string m_forceCam;

    // The shot.
    const Terrain *m_terrain = nullptr;
    ShotFactsS m_facts;
    bool       m_inShot = false;
    CamModeE   m_plan = CamModeE::FLIGHT;    ///< the camera after the first moment
    CamModeE   m_cam = CamModeE::FLIGHT;     ///< the camera now
    int        m_cut = 0;                    ///< counts the cuts
    int        m_side = 0;                   ///< which side the side and green cameras try first
    float      m_shotTime = 0.0f;            ///< seconds since the strike (real)
    float      m_camSince = 0.0f;            ///< seconds on this camera
    Vector3    m_predLanding{}, m_predRest{};
    float      m_predLandTime = 0.0f;        ///< the ball's time at the predicted landing (s)
    float      m_predApex = 0.0f;            ///< the predicted highest point (m)
    bool       m_predHoled = false;
    float      m_predNear = 1e9f;            ///< the predicted path's nearest pass at the cup (m)
    int        m_shots = 0;                  ///< shots so far (variety)

    // Slow motion.
    float m_scale = 1.0f, m_scaleTarget = 1.0f, m_slowAge = 0.0f;
    bool  m_slowUsed = false;                ///< this shot had its slow motion
    bool  m_slowTrig = false;                ///< a slow-motion moment this frame
    float m_slowWant = 1.0f;                 ///< how slow it wants
    float m_slowStart = 0.0f;                ///< --show slowmo: when it began
    float m_slowHold = 0.0f;                 ///< seconds the slow motion stays after the moment
    float m_slowSpent = 0.0f;                ///< seconds of slow motion this shot has had by the cup (SlowMost)
    float m_replaySlow = 0.0f;               ///< the same in the replay

    // Replay.
    std::vector<FrameS> m_frames;
    bool    m_replay = false, m_replayEnded = false;
    float   m_replayPending = -1.0f;         ///< seconds until the replay starts (< 0: none)
    float   m_replayT = 0.0f, m_replayFrom = 0.0f, m_replayTo = 0.0f;
    Vector3 m_replayBall{};
    Vector3 m_replayCam{}, m_replayLook{}, m_replayChase{};
    bool    m_replayNear = false;                ///< the replay's second camera (by the end) is on
    float   m_replayFov = 30.0f;
    int     m_replayStyle = 0;               ///< 0 the cup camera, 1 a side camera
    bool    m_replayGreat = false;           ///< this shot earned a replay
    bool    m_resultShown = false;           ///< the result screen showed at the last update (quiet())

    // Banners and read-outs.
    BannerE     m_bannerKind = BannerE::NONE;
    std::string m_banner, m_bannerSub;
    Color       m_bannerColor = WHITE;
    float       m_bannerAge = 99.0f;
    int         m_bannerScore = 0;
    std::string m_tag, m_tagSub;
    Color       m_tagColor = WHITE;
    float       m_tagAge = 99.0f;
    bool        m_tagPerfect = false;
    float       m_cycle = 0.0f;
    int         m_cycleIndex = -1;
    ReadoutS    m_readout;
    std::vector<ConfettiS> m_confetti;
    float       m_vignette = 0.0f, m_vignetteTarget = 0.0f;

    // Markers.
    MarkerS m_drive, m_record;
    float   m_bestDrive = 0.0f;
    Mesh    m_pennant = {};

    // 3D bits.
    std::vector<BitS> m_bits;
    float             m_fxClock = 0.0f;

    // Photo mode.
    bool        m_photo = false, m_capture = false, m_wantPhoto = false, m_photoOpened = false;
    Vector3     m_photoPos{};
    float       m_photoYaw = 0.0f, m_photoPitch = 0.0f, m_photoFov = 45.0f, m_photoDof = 1.0f;
    PhotoPad    m_photoPad;            ///< the fingers: walking, zoom, looking around (PhotoPad.h)
    bool        m_photoDrag = false;   ///< a finger (the left button) that went down beside the buttons turns the camera
    float       m_flash = 0.0f;
    std::string m_lastPhoto;
    int         m_photoFilter = 0, m_photoFrame = 0;   ///< PhotoFrames.h
    bool        m_poseOn = false;                      ///< the pose button is on
    float       m_poseT = 0.0f;                        ///< seconds into the pose
    bool        m_shutter = false;                     ///< a picture was asked for (takeShutter())
    bool        m_photoAsked = false;                  ///< askPhoto()
    bool        m_photoHookHeld = false;               ///< holdPhotoHook(): `--show photo` waits
    Vector3     m_subject{};                           ///< setPhotoSubject()
    bool        m_hasSubject = false;

    /** @brief Throws confetti from the top of the screen. */
    void throwConfetti( int count, bool stars );
    /** @brief Sparkles round a point. */
    void sparkle( Vector3 at, int count, Color c );
    /** @brief A divot and a spray of soil from the strike. */
    void divot( Vector3 at, float aim, SurfaceE lie );
    /** @brief Cuts to another camera. */
    void cutTo( CamModeE c );
    /** @brief The debug's banner parade. */
    void cycleBanners( float dt, bool aiming );
};

/**
 * @return the presentation wants the HUD quiet this frame (Showcase::quiet() of the last update): toasts and other small
 *         pop-ups hold back while a replay, a banner, slow motion or the photo mode is on
 */
bool hudQuiet();

}   // namespace evergreen
