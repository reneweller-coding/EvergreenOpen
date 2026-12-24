/**
 * @file CameraRig.h
 * @brief The cameras: behind the golfer while aiming (a step aside, so that the golfer stands whole in the lower corner
 *        and the line of play is free: standPlace()); for the ball in flight a choice of follow-behind, a fixed
 *        camera near the landing looking back, a side tracking shot and a low camera by the green; low behind the ball
 *        on the green (rising as it nears the cup); a flyover of the hole at its start (from behind the green back
 *        along the fairway to the tee); a close orbit round the golfer (--closeup); a slow turn over the green for
 *        the title; a free camera (critter close-ups, replays, the photo mode).
 * @author Rene Weller
 */
#pragma once

#include "Terrain.h"

#include <vector>

namespace evergreen
{

/** @brief Which camera. */
enum class CamModeE
{
    AIM,         ///< behind the ball and a step aside, looking down the aim line, the golfer whole in the lower corner
    FLIGHT,      ///< following the ball from behind
    LANDING,     ///< standing near where it comes down, looking back at it
    PUTT,        ///< the same behind the ball on the green, closer; low behind it as it rolls up to the cup
    FLYOVER,     ///< over the hole: from behind the green along the fairway back to the tee
    CLOSEUP,     ///< close beside the golfer
    TITLE,       ///< a slow turn over the green
    FREE,        ///< where m_freePos / m_freeTarget say (the critter close-up, replays, photos)
    SIDE,        ///< beside the flight, moving along with the ball
    GREENSIDE    ///< low by the green, looking at the ball coming in
};

/** @brief What the cameras look at this frame. */
struct CamInputS
{
    Vector3 m_ball{};            ///< the ball
    Vector3 m_ballVel{};         ///< its velocity
    Vector3 m_aimDir{ 0, 0, 1 }; ///< the aim (horizontal unit)
    Vector3 m_focus{};           ///< what to keep in view ahead (the landing point, the pin)
    Vector3 m_landing{};         ///< where the ball will come down (LANDING)
    Vector3 m_rest{};            ///< where it will lie in the end, as foreseen (LANDING, GREENSIDE; all 0: not known)
    Vector3 m_origin{};          ///< where the shot began (SIDE, GREENSIDE)
    Vector3 m_pin{};             ///< the pin (GREENSIDE, PUTT)
    Vector3 m_golfer{};          ///< the golfer's feet
    float   m_golferYaw = 0.0f;  ///< the golfer's facing (rad about y; model +z)
    float   m_closeAngle = 180.0f;///< CLOSEUP: from where (deg: 0 behind the golfer, 180 face-on)
    float   m_closeDist = 3.4f;   ///< CLOSEUP: how far away (m)
    float   m_closeHeight = 0.95f;///< CLOSEUP: the height looked at (m)
    float   m_flyover = 0.0f;    ///< FLYOVER: 0 .. 1 along the hole
    float   m_time = 0.0f;       ///< seconds (TITLE)
    Vector3 m_freePos{};         ///< FREE: the camera
    Vector3 m_freeTarget{};      ///< FREE: what it looks at
    float   m_freeFov = 42.0f;   ///< FREE: the field of view (deg)
    float   m_freeRate = 6.0f;   ///< FREE: how fast it follows (0: at once)
    bool    m_rolling = false;   ///< PUTT: the putt is under way
    int     m_cut = 0;           ///< a new value: a cut (the fixed cameras choose their place again, no smoothing)
    int     m_side = 0;          ///< SIDE / GREENSIDE: which side to try first (0 or 1)
    float   m_hand = 1.0f;       ///< AIM, PUTT: the golfer's side of the line: 1 left of it (right-handed), -1 right of it
    float   m_corner = 0.41f;    ///< AIM, PUTT: how far beside the picture's middle the golfer stands: 0 there .. 1 at the edge (nearer with touch buttons)
    float   m_footLine = 0.72f;  ///< AIM, PUTT: where the shoes stand in the picture: 0 the middle .. 1 the lower edge (over the HUD's panels: hudFootLine())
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
     * @param[in] terrain  the hole (to stay above the ground, out of the crowns)
     * @param[in] dt       seconds
     */
    void update( CamModeE mode, const CamInputS &in, const Terrain &terrain, float dt );

    /** @return the camera */
    const Camera3D &camera() const { return m_cam; }

    /** @return the mode of the last update */
    CamModeE mode() const { return m_mode; }

    /**
     * @param[in] terrain  the hole
     * @return how long its flyover takes (s): 4.5 .. 6, longer for long holes
     */
    static float flyoverTime( const Terrain &terrain );

    /**
     * @brief Whether a straight line of sight is free of the ground and the trees' crowns.
     * @param[in] terrain  the hole
     * @param[in] a        one end
     * @param[in] b        the other
     * @param[in] margin   the clearance to keep (m)
     * @return nothing in between
     */
    static bool clearView( const Terrain &terrain, Vector3 a, Vector3 b, float margin = 0.4f );

    /**
     * @brief Whether a ball (or a spot on the turf) shows from a camera: the ground, the crowns, the trunks.
     * @param[in] terrain  the hole
     * @param[in] eye      the camera
     * @param[in] p        the ball
     * @return nothing stands before it
     */
    static bool sees( const Terrain &terrain, Vector3 eye, Vector3 p );

private:
    Camera3D m_cam = {};
    Vector3  m_pos{}, m_target{};
    float    m_fov = 50.0f;
    bool     m_snap = true;
    CamModeE m_mode = CamModeE::AIM;
    int      m_cut = 0;                 ///< the last cut seen
    Vector3  m_fixed{};                 ///< LANDING, GREENSIDE: the chosen place
    bool     m_fixedValid = false;      ///< m_fixed is chosen
    float    m_rise = 0.0f;             ///< LANDING, GREENSIDE, SIDE: how much higher it stands to see the ball over a tree or a rise (m)
    float    m_riseTo = 0.0f;           ///< ... and shall stand
    float    m_hidden = 0.0f;           ///< how long the ball has been hidden (s)
    float    m_chosen = 0.0f;           ///< how long ago the fixed place was chosen (s)
    std::vector<Vector3> m_path;        ///< FLYOVER: the camera's path (green to tee)
    std::vector<float>   m_pathAlong;   ///< arc length at each point
    std::vector<Vector3> m_pathLook;    ///< FLYOVER: what the camera looks at from each point (the fairway ahead, in view)
    float    m_teeAlong = 0.0f;         ///< FLYOVER: the arc length where the path passes the tee
    float    m_turnSign = 1.0f;         ///< FLYOVER: which way the view turns round over the tee (the side with a free view)
    bool     m_puttFollow = false;      ///< PUTT: the rolling putt's camera has cut to its place past the golfer
    int      m_stand = 0;               ///< AIM, PUTT: which of the places it stands at (kept while it is free: no hopping)
    const Terrain *m_pathFor = nullptr; ///< the hole the path was made for
    Vector3  m_pathPin{};               ///< ... and its pin

    /** @brief Makes the flyover's path. */
    void buildFlyover( const Terrain &terrain );
    /** @return a point on the flyover's path at an arc length */
    Vector3 pathAt( float along ) const;
    /** @return what the flyover looks at from the path at an arc length */
    Vector3 lookAt( float along ) const;
    /** @brief Chooses the fixed place of LANDING or GREENSIDE. */
    void chooseFixed( CamModeE mode, const CamInputS &in, const Terrain &terrain );
    /**
     * @brief Keeps the ball in sight of LANDING, GREENSIDE and SIDE: up over what hides it, or a cut to another place.
     * @param[in] mode     which camera
     * @param[in] in       what it looks at
     * @param[in] terrain  the hole
     * @param[in] place    where the camera stands without rising
     * @param[in] dt       seconds
     */
    void keepInSight( CamModeE mode, const CamInputS &in, const Terrain &terrain, Vector3 place, float dt );
};

}   // namespace evergreen
