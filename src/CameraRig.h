/**
 * @file CameraRig.h
 * @brief The cameras: behind the golfer while aiming, chasing the ball in flight, waiting at the landing, low behind
 *        the ball on the green, a flyover of the hole at its start, a close orbit round the golfer (--closeup), a
 *        slow turn over the green for the title.
 * @author Rene Weller
 */
#pragma once

#include "Terrain.h"

namespace evergreen
{

/** @brief Which camera. */
enum class CamModeE
{
    AIM,       ///< behind the ball, looking down the aim line
    FLIGHT,    ///< following the ball
    LANDING,   ///< standing near where it comes down
    PUTT,      ///< low behind the ball on the green
    FLYOVER,   ///< over the hole from the tee to the green
    CLOSEUP,   ///< close beside the golfer
    TITLE,     ///< a slow turn over the green
    FREE       ///< where m_freePos / m_freeTarget say (the critter close-up)
};

/** @brief What the cameras look at this frame. */
struct CamInputS
{
    Vector3 m_ball{};            ///< the ball
    Vector3 m_ballVel{};         ///< its velocity
    Vector3 m_aimDir{ 0, 0, 1 }; ///< the aim (horizontal unit)
    Vector3 m_focus{};           ///< what to keep in view ahead (the landing point, the pin)
    Vector3 m_landing{};         ///< where the ball will come down (LANDING)
    Vector3 m_golfer{};          ///< the golfer's feet
    float   m_golferYaw = 0.0f;  ///< the golfer's facing (rad about y; model +z)
    float   m_closeAngle = 180.0f;///< CLOSEUP: from where (deg: 0 behind the golfer, 180 face-on)
    float   m_closeDist = 3.4f;   ///< CLOSEUP: how far away (m)
    float   m_closeHeight = 0.95f;///< CLOSEUP: the height looked at (m)
    float   m_flyover = 0.0f;    ///< FLYOVER: 0 .. 1 along the hole
    float   m_time = 0.0f;       ///< seconds (TITLE)
    Vector3 m_freePos{};         ///< FREE: the camera
    Vector3 m_freeTarget{};      ///< FREE: what it looks at
};

/** @brief Moves the camera. */
class CameraRig
{
public:
    /** @brief The next update jumps straight to its place. */
    void snap() { m_snap = true; }

    /**
     * @brief Moves the camera on.
     * @param[in] mode     which camera
     * @param[in] in       what it looks at
     * @param[in] terrain  the hole (to stay above the ground)
     * @param[in] dt       seconds
     */
    void update( CamModeE mode, const CamInputS &in, const Terrain &terrain, float dt );

    /** @return the camera */
    const Camera3D &camera() const { return m_cam; }

private:
    Camera3D m_cam = {};
    Vector3  m_pos{}, m_target{};
    float    m_fov = 50.0f;
    bool     m_snap = true;
    CamModeE m_mode = CamModeE::AIM;
};

}   // namespace evergreen
