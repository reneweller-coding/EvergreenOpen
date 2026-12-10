/**
 * @file Golfer.h
 * @brief The golfer: a skinned Quaternius body (CC0) whose swing is set on the skeleton procedurally, as Cold Gold
 *        sets its sport postures: the hips placed and turned, the spine bent towards the ball and turned about its
 *        own axis, the head kept on the ball, the arms and legs reaching their targets by two-bone IK, both hands
 *        closed round the grip, the club drawn from the lead hand. The idle clip's breathing lies under it all; the
 *        "Yes" and "Idle_No_Loop" clips are the joy and the disappointment.
 *
 * Model space: x towards the target (the golfer's left, as the Quaternius rig's +x is its left), y up, z towards the
 * ball (the way the body faces). The feet's middle is the origin. The interface is kept narrow on purpose (update,
 * draw, ballOffset): the characters agent replaces the looks (proportions, cel shading, outfits) behind it.
 *
 * @author Rene Weller
 */
#pragma once

#include "Characters.h"
#include "Renderer.h"
#include "Skin.h"

#include <string>
#include <vector>

namespace evergreen
{

/** @brief Where the golfer is in a swing. */
struct SwingPoseS
{
    float m_phase = 0.0f;        ///< 0 address, 1 top of the backswing, 2 impact, 3 finish
    float m_top = 1.0f;          ///< how far the backswing goes (0.3 .. 1; the power)
    bool  m_putt = false;        ///< a putting stroke (a pendulum) instead of a swing
    float m_clubLength = 1.0f;   ///< the club's length (m; the stance and the bend)
    float m_clubLie = 62.0f;     ///< the shaft's angle to the ground at address (deg; the ball's place and the drawn length)
    int   m_clubKind = 1;        ///< 0 wood, 1 iron, 2 wedge, 3 putter (the head's shape)
    float m_react = 0.0f;        ///< -1 disappointed .. 0 none .. 1 joyful (the clips' weight)
    float m_groundL = 0.0f;      ///< the ground under the left (target side) foot, relative to the origin
    float m_groundR = 0.0f;      ///< ... under the right foot
};

/** @brief The skinned golfer. */
class Golfer
{
public:
    /**
     * @brief Loads both bodies and the clips.
     * @param[in] assets  the assets folder
     * @return false if they are missing
     */
    bool load( const std::string &assets );

    /** @brief Frees everything. */
    void unload();

    /**
     * @brief Poses the golfer.
     * @param[in] pose    where in the swing
     * @param[in] golfer  the character (which body)
     * @param[in] dt      seconds
     */
    void update( const SwingPoseS &pose, const CharacterS &golfer, float dt );

    /**
     * @brief Draws the golfer and the club.
     * @param[in,out] r       the renderer
     * @param[in]     world   model to world
     * @param[in]     golfer  the character (colours)
     */
    void draw( Renderer &r, const Matrix &world, const CharacterS &golfer ) const;

    /**
     * @brief Where the ball lies at address, in model space.
     * @param[in] lie   the club's lie angle (deg)
     * @param[in] putt  a putt
     * @return the ball's centre
     */
    static Vector3 ballOffset( float lie, bool putt );

    /**
     * @brief How long the club is drawn: from the lead hand at address down its lie angle to the ball (the body's
     *        arms are short for real club lengths, so the club fits the body instead).
     * @param[in] lie   the club's lie angle (deg)
     * @param[in] putt  a putt
     * @return metres from the butt to the head
     */
    static float drawnLength( float lie, bool putt );

    /** @return the club head's position in model space this frame */
    Vector3 clubHead() const { return m_head; }

    /** @return loaded */
    bool ready() const { return m_ready; }

private:
    SkinModel              m_body[2];
    bool                   m_ready = false;
    int                    m_which = 0;
    int                    m_idle[2] = { -1, -1 }, m_tpose[2] = { -1, -1 }, m_joy[2] = { -1, -1 }, m_sad[2] = { -1, -1 };
    SkinState              m_state;
    std::vector<Transform> m_posed;
    std::vector<Matrix>    m_bones;
    float                  m_time = 0.0f;
    float                  m_reactTime = 0.0f;
    Mesh                   m_shaft = {}, m_heads[4] = {}, m_cap = {};
    Matrix                 m_clubAt{}, m_capAt{};
    int                    m_kind = 1;
    Vector3                m_head{};
};

}   // namespace evergreen
