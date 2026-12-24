/**
 * @file WalkFishing.h
 * @brief The walk's fishing: the state Cosy keeps while somebody sits by the water (Cosy::fish...() in WalkFishing.cpp;
 *        the game itself is Fishing.h's).
 * @author Rene Weller
 */
#pragma once

#include "FishMesh.h"
#include "Fishing.h"
#include "Golfer.h"

#include <vector>

namespace evergreen
{

class Terrain;

/** @brief What the walk's fishing is doing around the game. */
enum class FishPhaseE : int
{
    NONE = 0,   ///< not fishing
    GO,         ///< walking to the seat (along the jetty)
    DOWN,       ///< sitting down
    PLAY,       ///< the game (Fishing.h)
    UP,         ///< getting up
    BACK        ///< walking back off the jetty
};

/** @brief A ring spreading on the water. */
struct FishRingS
{
    Vector3 m_at{};          ///< its middle
    float   m_age = 0.0f;    ///< seconds (negative: not yet)
    float   m_size = 0.4f;   ///< how wide it gets (m)
    float   m_life = 1.2f;   ///< seconds
};

/** @brief A drop in the air. */
struct FishDropS
{
    Vector3 m_at{};         ///< where
    Vector3 m_vel{};        ///< m/s
    float   m_r = 0.02f;    ///< radius (m)
    float   m_age = 0.0f;   ///< seconds
};

/** @brief The walk's fishing. */
struct WalkFishingS
{
    std::vector<FishSpotS> m_places;                     ///< the hole's marked places
    FishPhaseE             m_phase = FishPhaseE::NONE;   ///< what goes on
    float                  m_time = 0.0f;                ///< seconds in this phase
    FishSpotS              m_here;                       ///< the place in reach of the walking golfer
    bool                   m_near = false;               ///< ... there is one
    Vector3                m_asked{ 1e9f, 0, 1e9f };     ///< where that was looked up last
    FishSpotS              m_spot;                       ///< the place sat at
    FishTimeS              m_when;                       ///< what may bite here and now
    FishingS               m_game;                       ///< the game
    std::vector<Vector3>   m_way;                        ///< GO, BACK: the points still to walk to
    Vector3                m_stand{};                    ///< the feet before sitting down
    Vector3                m_feet{};                     ///< the figure's origin when sitting
    float                  m_down = 0.0f;                ///< 0 standing .. 1 sitting
    FishPoseS              m_pose;                       ///< the figure's pose, eased
    float   m_groundL = 0.0f, m_groundR = 0.0f;          ///< the ground under the feet on the bank, from the origin
    float   m_said = 99.0f;           ///< seconds since something was missed or startled (the wry face, the words)
    int     m_saidWhat = 0;           ///< which (FishEventE)
    float   m_beat = 99.0f;           ///< seconds since the last twitch or bite (the sign over the float)
    Vector3 m_float{};                ///< the float
    Vector3 m_floatVel{};             ///< ... its speed while it hangs from the rod
    Vector3 m_flyFrom{};              ///< where it left the rod's tip
    bool    m_hang = true;            ///< it hangs from the tip
    float   m_drift = 0.0f;           ///< how far the current took it (m)
    Vector3 m_hook{};                 ///< where the catch is while it comes in
    Vector3 m_catch{};                ///< the catch in the air, in the hands (its middle)
    float   m_bend = 0.0f;            ///< the rod's bend 0 .. 1
    bool    m_drawCatch = false;      ///< the catch is to be seen
    std::vector<FishRingS> m_rings;   ///< on the water
    std::vector<FishDropS> m_drops;   ///< in the air
    float                  m_orbit = 0.0f;           ///< the player's turn of the camera (rad)
    float                  m_camSide = 1.0f;         ///< the camera's side (+1 the golfer's left)
    int                    m_mood = 0;               ///< the companion's cue this frame (CompanionFrameS::m_sitCue)
    FishMeshS              m_fish[FishCount];        ///< the catches' meshes (made when first needed)
    bool                   m_made[FishCount] = {};   ///< ... they are
    TackleS                m_tackle;                 ///< the rod and the rest
    bool                   m_tackleMade = false;     ///< ... made
    bool                   m_left = false;           ///< the golfer is left-handed (the rod is on the other side)
    const Terrain         *m_terrain = nullptr;      ///< the hole
};

}   // namespace evergreen
