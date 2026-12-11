/**
 * @file Golfer.h
 * @brief The golfer: a skinned Quaternius body (CC0) in comic proportions (FigureS: a big head, big hands and shoes,
 *        short legs, a sturdy torso, all applied to the skeleton and the skin matrices), cel shaded with an outline
 *        (FigureShaders.h), with hair, headwear, eyes and brows riding on the head bone. The swing is set on the
 *        skeleton procedurally, as Cold Gold sets its sport postures: the hips placed and turned, the spine bent
 *        towards the ball and turned about its own axis, the head kept on the ball, the arms and legs reaching their
 *        targets by two-bone IK (the hands' targets are taken relative to the shoulders, so they fit any proportions),
 *        both hands closed round the grip, the club drawn from the lead hand. Around the swing: fidgets at address
 *        (a waggle, a look at the target), a small settle at the top, the held finish, watching the ball fly with a
 *        hand over the eyes, and a reaction after each shot (ReactionE).
 *
 * Model space: x towards the target (the golfer's left, as the Quaternius rig's +x is its left), y up, z towards the
 * ball (the way the body faces). The feet's middle is the origin.
 *
 * @author Rene Weller
 */
#pragma once

#include "Characters.h"
#include "Outfit.h"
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
    SCRATCH     ///< scratching the head (the rough, the sand)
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
};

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
     * @brief Draws the golfer and the club (cel shaded with outlines; plain depth in the shadow pass).
     * @param[in,out] r       the renderer
     * @param[in]     world   model to world
     * @param[in]     golfer  the character (colours, outfit)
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

    /** @return loaded */
    bool ready() const { return m_ready; }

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

private:
    /** @brief What a character's figure needs, made once per character. */
    struct FigureCacheS
    {
        std::vector<Matrix> m_scales;          ///< per bone, in its rest frame
        Mesh                m_headwear = {};   ///< cap, visor, hat (rest space, on the head bone)
        Mesh                m_face = {};       ///< eyes (rest space, on the head bone)
        Mesh                m_brows[2] = {};   ///< the left and right brow (rest space, on the head bone, moved by the mood)
        Vector3             m_browAt[2] = {};  ///< their middles (rest space)
        Mesh                m_extra = {};      ///< glasses, ponytail (head bone)
        Mesh                m_skirt = {};      ///< a skirt (rest space, on the pelvis)
        int                 m_hair = -1;       ///< the hair model (-1 none)
        int                 m_beard = -1;      ///< the beard model (-1 none)
        std::map<int, std::pair<Vector3, float>> m_address;   ///< per club (lie, putt): the ball and the drawn length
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
    /** @brief A hair style (or the beard), modelled on one of the bodies in its rest pose. */
    struct HairS
    {
        Model       m_model = {};   ///< the meshes
        int         m_body = 0;     ///< 0 the male body, 1 the female one
        BoundingBox m_box = {};     ///< its extent (rest space)
    };
    std::vector<HairS>     m_hair;              ///< HairE - 1 in order, then the beard
    std::map<std::string, FigureCacheS> m_figures;
    const FigureCacheS    *m_current = nullptr;
    Shader                 m_skinShader = {}, m_rigidShader = {};
    mutable bool           m_registered = false;
    float                  m_time = 0.0f;
    float                  m_addressTime = 0.0f, m_topTime = 0.0f, m_finishTime = 0.0f, m_reactTime = 0.0f;
    float                  m_lastPhase = 0.0f, m_mood = 0.0f;
    ReactionE              m_lastReaction = ReactionE::NONE;
    Mesh                   m_shaft = {}, m_heads[4] = {};
    Matrix                 m_clubAt{};
    int                    m_kind = 1;
    Vector3                m_head{};
    float                  m_clubLen = 0.9f;
    float                  m_moodNow = 0.0f;     ///< -1 worried .. 1 beaming (brows, mouth) this frame

    HeadShapeS             m_dims[2];            ///< per body: the head, measured from its meshes
};

}   // namespace evergreen
