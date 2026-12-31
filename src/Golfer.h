/**
 * @file Golfer.h
 * @brief The golfer: a soft, round toy figure of our own (FigureBody.h: a bean torso, short limbs, mitten hands, a big
 *        round head with a painted face) skinned to the Quaternius skeleton (CC0), whose joints are moved to the
 *        character's proportions; cel shaded with an outline (FigureShaders.h). The swing is set on the skeleton
 *        procedurally, as the winter sports game sets its sport postures: the hips placed and turned, the spine bent towards the
 *        ball and turned about its own axis, the head kept on the ball, the arms and legs reaching their targets by
 *        two-bone IK (the hands' targets are taken relative to the shoulders, so they fit any proportions, and pushed
 *        clear of the round head and tummy), both mittens round the grip, the club drawn from the lead hand. Around the
 *        swing: fidgets at address (a waggle, a look at the target), a small settle at the top, the held finish,
 *        watching the ball fly with a hand over the eyes, and a reaction after each shot (ReactionE), with a face to
 *        match (focused, hopeful, happy, oops, sad but sweet) and a blink now and then.
 *
 * Model space: x towards the target (the golfer's left, as the Quaternius rig's +x is its left), y up, z towards the
 * ball (the way the body faces). The feet's middle is the origin.
 *
 * @author Rene Weller
 */
#pragma once

#include "Characters.h"
#include "FigureBody.h"
#include "Renderer.h"
#include "Skin.h"

#include <map>
#include <string>
#include <vector>

namespace evergreen
{

/** @brief How the golfer reacts to a shot (always kind, never mocking). */
enum class ReactionE : int
{
    NONE = 0,   ///< none (the clip weight m_react alone: > 0 a nod, < 0 a shrug)
    NOD,        ///< a content nod (a solid shot)
    FIST,       ///< a small fist pump (a good shot, a par)
    HOP,        ///< a hop for joy (a birdie or better, a chip-in)
    SHRUG,      ///< a shrug with open hands (a so-so shot)
    FOREHEAD,   ///< a hand to the forehead (water, out of bounds, a short miss)
    SCRATCH,    ///< scratching the head (the rough, the sand)
    WAVE,       ///< a friendly wave over the head (the clubhouse's terrace)
    HIGH_FIVE = 8   ///< two partners clap their free hands together (GameTeam.cpp; the hand goes to SwingPoseS::m_handAt)
};

/** @brief Fishing by the water (the cosy walk, GolferFishing.cpp): how far each part of it goes; all 0: the rod ready. */
struct FishPoseS
{
    bool  m_on = false;      ///< sitting by the water, a rod in both hands instead of the club (which is not drawn)
    bool  m_edge = false;    ///< on a jetty's edge, the legs hanging over the water (else on the bank, the knees up)
    float m_down = 1.0f;     ///< sitting down: 0 standing .. 1 sitting
    float m_take = 1.0f;     ///< the hands: 0 hanging free .. 1 on the rod
    float m_back = 0.0f;     ///< the rod swung back beside the head (0 .. 1)
    float m_out = 0.0f;      ///< ... and thrown out over the water
    float m_pull = 0.0f;     ///< leaning back, the rod up
    float m_reel = 0.0f;     ///< the trail hand at the reel's crank
    float m_crank = 0.0f;    ///< ... its turn (rad)
    float m_show = 0.0f;     ///< the catch in both hands, the rod laid aside
    float m_give = 0.0f;     ///< ... leaning down to the water with it
    float m_tall = 0.1f;     ///< the catch's height over the palms (m): the face stays above it
    float m_span = 0.3f;     ///< ... its length (m)
    float m_turn = 0.0f;     ///< the head turned (deg, + to the lead side), to whoever looks on
    float m_tense = 0.0f;    ///< the face: set on it
    float m_wow = 0.0f;      ///< ... astonished
    float m_joy = 0.0f;      ///< ... beaming
    float m_wry = 0.0f;      ///< ... a wry smile (an old shoe, one that got away)
};

/** @brief Where the golfer is in a swing. */
struct SwingPoseS
{
    float     m_phase = 0.0f;        ///< 0 address, 1 top of the backswing, 2 impact, 3 finish
    float     m_top = 1.0f;          ///< how far the backswing goes (0.3 .. 1; the power)
    bool      m_putt = false;        ///< a putting stroke (a pendulum) instead of a swing
    bool      m_chip = false;        ///< a chip: quiet body, short finish
    float     m_clubLength = 1.0f;   ///< the club's length (m; the stance and the bend)
    float     m_clubLie = 62.0f;     ///< the shaft's angle to the ground at address (deg; the ball's place and the drawn length)
    int       m_clubKind = 1;        ///< 0 wood, 1 iron, 2 wedge, 3 putter (the head's shape)
    float     m_react = 0.0f;        ///< -1 disappointed .. 0 none .. 1 joyful (the reaction's weight)
    ReactionE m_reaction = ReactionE::NONE;   ///< which reaction (NONE: by the sign of m_react)
    float     m_groundL = 0.0f;      ///< the ground under the left (target side) foot, relative to the origin
    float     m_groundR = 0.0f;      ///< ... under the right foot
    bool      m_tee = false;         ///< a tee shot: the ball sits on a tee peg
    bool      m_habitNow = false;    ///< at address: the character's habit now (the editor's preview button)
    bool      m_carry = false;       ///< upright, the club carried in the lead hand (the cosy walk): no address, no swing
    float     m_walk = 0.0f;         ///< with m_carry: walking, 0 standing .. 1 a brisk walk (the stride's length)
    float     m_stride = 0.0f;       ///< with m_carry: the gait's phase (rad; one step of each foot per 2 pi)
    float     m_sit = 0.0f;          ///< with m_carry: sitting, the seat's height over the ground at the feet (m; 0 standing)
    float     m_reactClock = -1.0f;  ///< >= 0: the reaction's clock is this (several figures posed by one Golfer: the clubhouse)
    bool      m_carryReact = false;  ///< with m_carry: the reaction blends over the standing figure by m_react, the feet stay (a team's partners)
    float     m_headYaw = 0.0f;      ///< with m_carry: the head turned on top of the pose (deg, + to the figure's left)
    float     m_headPitch = 0.0f;    ///< ... and up (deg)
    float     m_handW = 0.0f;        ///< 0..1: the free (trail) hand's palm goes to m_handAt, the fingers up, the palm forward
    Vector3   m_handAt{};            ///< ... that place (model space)
    Vector3   m_gaze{};              ///< what the eyes follow, in model space (the ball in flight, a float on the water)
    float     m_gazeW = 0.0f;        ///< ... how much (0 the face looks as it likes .. 1)
    FishPoseS m_fish;                ///< with m_carry and m_sit: fishing
};

/** @brief A figure as posed, to be drawn later (Golfer::swapPose()): several figures at once from one Golfer. */
struct FigurePoseS;

/** @brief The skinned golfer. */
class Golfer
{
public:
    /**
     * @brief Loads both bodies, the hair and the clips, builds the club and compiles the cel shaders.
     * @param[in] assets  the assets folder
     * @return false if they are missing
     */
    bool load( const std::string &assets );

    /**
     * @brief Starts reading the clip libraries on worker threads (before the window opens: load() then waits less).
     * @param[in] assets  the assets folder
     */
    static void prefetch( const std::string &assets );

    /** @brief Frees everything. */
    void unload();

    /**
     * @brief Poses the golfer.
     * @param[in] pose    where in the swing
     * @param[in] golfer  the character (body, proportions)
     * @param[in] dt      seconds
     */
    void update( const SwingPoseS &pose, const CharacterS &golfer, float dt );

    /**
     * @brief Poses another figure with this Golfer for a moment (the clubhouse terrace's figures, the hot seat's lineup):
     *        as update() with no time passing, but this golfer's own clocks (address, top, finish, reaction, habit) and
     *        its ponytail's swing stay as they were, so the player's next update() goes on without a jump. The skeleton
     *        and the face are the other figure's until the next update().
     * @param[in] pose    the other figure's pose
     * @param[in] figure  the other character
     */
    void poseOther( const SwingPoseS &pose, const CharacterS &figure );

    /** @brief The free arm of a posed figure (where the hand can reach). */
    struct ArmS
    {
        Vector3 m_shoulder{};       ///< the trail shoulder (model space)
        float   m_reach = 0.5f;     ///< shoulder to wrist, the arm straight (m)
        float   m_hand = 1.0f;      ///< the hand's size
        float   m_top = 1.3f;       ///< the head's top (m)
        float   m_front = 0.2f;     ///< how far the figure reaches forward (the tummy, the head; m)
        Vector3 m_palm{};           ///< the free hand's palm now (model space)
    };

    /**
     * @brief Poses a figure (as poseOther()) and measures its free arm.
     * @param[in] pose    the pose
     * @param[in] figure  the character
     * @return the measures
     */
    ArmS armOf( const SwingPoseS &pose, const CharacterS &figure );

    /**
     * @brief Exchanges the figure as posed now with a kept one (cheap): pose the partner, swap it out, pose the player;
     *        then draw the player, swap, draw the partner, swap back.
     * @param[in,out] kept  the kept figure (valid after the first swap)
     */
    void swapPose( FigurePoseS &kept );

    /**
     * @brief Draws the golfer and the club (cel shaded with outlines; plain depth in the shadow pass).
     * @param[in,out] r       the renderer
     * @param[in]     world   model to world
     * @param[in]     golfer  the character (its colours and outfit come from the figure update() made for it, as dressed
     *                        for the season)
     */
    void draw( Renderer &r, const Matrix &world, const CharacterS &golfer ) const;

    /**
     * @brief Where the ball lies at address for the average figure, in model space (see addressBall()).
     * @param[in] lie   the club's lie angle (deg)
     * @param[in] putt  a putt
     * @return the ball's centre
     */
    static Vector3 ballOffset( float lie, bool putt );

    /**
     * @brief Where the ball lies at address for a character: below the lead hand of its address pose, down the club's
     *        lie angle (cached per character and club).
     * @param[in] lie     the club's lie angle (deg)
     * @param[in] putt    a putt
     * @param[in] golfer  the character
     * @return the ball's centre in model space
     */
    Vector3 addressBall( float lie, bool putt, const CharacterS &golfer );

    /**
     * @brief How long the club is drawn for the average figure (the club fits the body, not the real length).
     * @param[in] lie   the club's lie angle (deg)
     * @param[in] putt  a putt
     * @return metres from the butt to the head
     */
    static float drawnLength( float lie, bool putt );

    /** @return the club head's position in model space this frame */
    Vector3 clubHead() const { return m_head; }

    /** @return the club's frame in model space this frame: its butt, y up the shaft (fishing: the rod's grip) */
    const Matrix &clubFrame() const { return m_clubAt; }

    /**
     * @param[in] lead  the lead (left) hand, else the trail hand
     * @return the middle of its palm in model space this frame (what it holds lies there)
     */
    Vector3 palm( bool lead ) const { return m_palm[lead ? 0 : 1]; }

    /** @return the middle of the head in model space this frame (the faces' contact sheet, who looks at whom) */
    Vector3 headPoint() const;

    /** @return loaded */
    bool ready() const { return m_ready; }

    /**
     * @brief Dresses the golfers for a season over their outfits from now on (seasonDressed(): winter's knitted set,
     *        autumn's light jacket); each dress is built once and kept.
     * @param[in] season  SeasonE as a number (-1: as chosen, e.g. in the editor and on the characters page)
     */
    void setSeasonDress( int season ) { m_dressSeason = season; }

    /** @return the season the golfers are dressed for (-1: as chosen) */
    int seasonDress() const { return m_dressSeason; }

    /** @brief Party hats from now on (the terrace on the player's birthday); each figure is built once and kept. */
    void setParty( bool on ) { m_party = on; }

    /// How high a teed ball sits over the ground (m; the game draws the ball that much higher on the tee).
    static constexpr float TeeLift = 0.016f;

    /** @brief The pieces the swing is made of for one moment (public for the pose functions in Golfer.cpp). */
    struct KeyS
    {
        float   m_at;          ///< phase
        Vector3 m_hands;       ///< the lead (left) wrist, for the base body
        Vector3 m_dir;         ///< from the hands to the club head (zero: towards the ball)
        float   m_shoulders;   ///< turn of the shoulders (deg, - away from the target)
        float   m_hips;        ///< turn of the hips (deg)
        float   m_weight;      ///< the pelvis's shift towards the target (m)
        float   m_heel;        ///< the right heel lifted 0..1
        float   m_look;        ///< 1 the head stays on the ball .. 0 it turns with the shoulders
        float   m_lean;        ///< share of the forward bend (1 address, 0 upright)
        float   m_tilt;        ///< the spine's tilt away from the target (- right shoulder low)
    };

    /** @brief The face's expression (public for the face presets in Golfer.cpp) (see FigureFs: expr0..2). */
    struct ExprS
    {
        float m_open = 1.0f;       ///< the eyes open (0 shut .. 1)
        float m_shape = 0.0f;      ///< 0 ovals, 1 happy arcs, 2 squeezed shut
        float m_browUp = 0.0f;     ///< the brows up (-1 .. 1)
        float m_worry = 0.0f;      ///< the brows' inner ends up (-1 set on it .. 1 worried)
        float m_smile = 0.4f;      ///< -1 a frown .. 1 a big smile
        float m_mouthOpen = 0.0f;  ///< 0 .. 1
        float m_round = 0.0f;      ///< 0 .. 1 an "o"
        float m_blush = 0.2f;      ///< 0 .. 1
        float m_lookX = 0.0f;      ///< the eyes to the left (+) / right
        float m_lookY = 0.0f;      ///< ... up (+) / down
        float m_browAsym = 0.0f;   ///< one brow up
        float m_mouthSide = 0.0f;  ///< the mouth to one side
    };

private:
    /** @brief What a character's figure needs, made once per character (and look revision). */
    struct FigureCacheS
    {
        unsigned               m_rev = 0;  ///< the look's revision it was made for (CharacterS::m_rev)
        std::vector<Matrix>    m_scales;   ///< per bone, in its rest frame (moves the joints to the proportions)
        std::vector<Transform> m_rest;     ///< the figure's rest pose: the bind pose in these proportions
        FigureBodyS            m_body;     ///< the mesh and its measures
        std::map<int, std::pair<Vector3, float>> m_address;   ///< per club (lie, putt): the ball and the drawn length
        Mesh                   m_bag = {};  ///< the golf bag (rigid)
        Mesh                   m_tee = {};  ///< the tee peg (rigid)
        CharacterS             m_dressed;   ///< the golfer as dressed for the season (the outfit's uniforms)
    };

    /** @brief The extras on top of the swing this frame. */
    struct ExtrasS
    {
        float     m_waggle = 0.0f;    ///< the club waggled (-1 .. 1)
        float     m_lookTarget = 0.0f;   ///< 0..1 the head turned to the target at address
        float     m_settle = 0.0f;    ///< 0..1 the settle at the top
        float     m_watch = 0.0f;     ///< 0..1 watching the ball (after the finish)
        float     m_react = 0.0f;     ///< 0..1 the reaction's weight
        ReactionE m_reaction = ReactionE::NONE;   ///< which
        float     m_reactTime = 0.0f; ///< seconds into it
        float     m_time = 0.0f;      ///< the clock (breathing)
        float     m_habitW = 0.0f;    ///< 0..1 the character's habit at address
        float     m_habitTime = 0.0f; ///< seconds into it
    };

    /**
     * @brief Poses the figure: the skeleton (m_posed), the club (m_clubAt, m_head) and the skin matrices (m_bones).
     * @param[in] pose   where in the swing
     * @param[in] golfer the character
     * @param[in] ex     the extras
     * @param[in] ball   the ball (model space)
     * @param[in] club   the drawn club length (<= 0: none yet, the grip only)
     */
    void solve( const SwingPoseS &pose, const CharacterS &golfer, const ExtrasS &ex, Vector3 ball, float club );

    /** @return the cache of a character (made on first use) */
    FigureCacheS &figure( const CharacterS &golfer );

    SkinModel              m_body[2];
    bool                   m_ready = false;
    int                    m_which = 0;
    int                    m_idle[2] = { -1, -1 }, m_tpose[2] = { -1, -1 };
    std::vector<Transform> m_posed;
    std::vector<Matrix>    m_bones;
    std::map<std::string, FigureCacheS> m_figures;
    const FigureCacheS    *m_current = nullptr;
    int                    m_dressSeason = -1;   ///< the season the golfers are dressed for (-1: as chosen)
    bool                   m_party = false;      ///< they wear party hats
    Shader                 m_skinShader = {}, m_rigidShader = {};
    Material               m_material = {};      ///< the body's material (its shader set when drawn)
    mutable bool           m_registered = false;
    float                  m_time = 0.0f;
    float                  m_addressTime = 0.0f, m_topTime = 0.0f, m_finishTime = 0.0f, m_reactTime = 0.0f;
    float                  m_lastPhase = 0.0f;
    Mesh                   m_shaft = {}, m_heads[4] = {};
    Matrix                 m_clubAt{};
    int                    m_kind = 1;
    Vector3                m_head{};
    Vector3                m_palm[2]{};          ///< the palms' middles, lead and trail (model space)
    bool                   m_noClub = false;     ///< this frame without a club (fishing)
    float                  m_clubLen = 0.9f;
    ExprS                  m_expr;               ///< the face this frame
    float                  m_squash = 0.0f;      ///< squash (+) and stretch (-) of the whole figure this frame
    float                  m_spin = 0.0f;        ///< the whole figure turned about its feet this frame (deg)
    float                  m_habitClock = 0.0f;  ///< the habits' clock at address
    bool                   m_habitAsked = false; ///< m_habitNow last frame (a new ask starts the habit)
    bool                   m_putt = false;       ///< this frame's stroke is a putt (no bag beside it)
    bool                   m_tee = false;        ///< a tee shot: the tee peg under the ball
    float                  m_phase = 0.0f;       ///< this frame's swing phase (the tee knocked over after impact)
    Vector3                m_ballAt{};           ///< the ball at address (model space)
    /** @brief A swaying thing (the ponytail, a bobble): its tip's offset from where the head would carry it. */
    struct SwayS
    {
        Vector3 m_off{};       ///< the tip's offset (model space)
        Vector3 m_vel{};       ///< ... its speed
        Vector3 m_root{};      ///< the root last frame (posed, model space)
        Vector3 m_rootVel{};   ///< ... its speed
        bool    m_valid = false;   ///< has a last frame
    };
    SwayS                  m_sway[2];            ///< the ponytail's and the bobble's
    std::string            m_swayOwner;          ///< whose figure the sway belongs to
    friend struct FigurePoseS;
};

struct FigurePoseS
{
    std::vector<Matrix>         m_bones;               ///< the skin matrices (empty: nothing kept yet)
    const Golfer::FigureCacheS *m_current = nullptr;   ///< the figure
    Matrix                      m_clubAt{};            ///< its club
    Vector3                     m_head{};              ///< ... the club's head
    int                         m_kind = 1;            ///< ... which
    Golfer::ExprS               m_expr;                ///< its face
    float                       m_squash = 0.0f;       ///< its squash
    float                       m_spin = 0.0f;         ///< its turn
    bool                        m_putt = true;         ///< no bag beside it
    bool                        m_tee = false;         ///< a tee peg
    float                       m_phase = 0.0f;        ///< the swing's phase
    Vector3                     m_ballAt{};            ///< the ball at address
};

}   // namespace evergreen
