/**
 * @file FaceSheet.cpp
 * @brief The contact sheet of the faces (see FaceSheet.h).
 * @author Rene Weller
 */
#include "FaceSheet.h"

#include "Characters.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace evergreen
{

namespace
{

/** @brief A row of the sheet: a moment and from where the face is seen. */
struct RowS
{
    float     m_phase;      ///< the swing's phase
    bool      m_carry;      ///< at ease, as on the walk
    ReactionE m_reaction;   ///< the reaction
    float     m_clock;      ///< seconds into it
    float     m_angle;      ///< the camera's side (deg from the way the body faces, + towards the target)
};

const RowS Rows[] = {
    { 0.0f, true, ReactionE::NONE, 0.0f, 12.0f },        // at ease
    { 0.0f, false, ReactionE::NONE, 0.0f, 0.0f },        // at address: the eyes on the ball
    { 0.55f, false, ReactionE::NONE, 0.0f, -8.0f },      // swinging: concentration
    { 3.0f, false, ReactionE::NONE, 0.0f, 70.0f },       // watching the ball fly
    { 0.0f, false, ReactionE::HOP, 1.2f, 20.0f },        // joy (the character's own celebration)
    { 0.0f, false, ReactionE::FOREHEAD, 2.1f, 10.0f },   // taken aback, then sorry
    { 0.0f, false, ReactionE::SHRUG, 1.2f, 10.0f },      // "oh well", the character's own
    { 0.0f, false, ReactionE::SCRATCH, 1.2f, 10.0f },    // a wry look
    { 0.0f, false, ReactionE::NOD, 1.0f, 10.0f },        // content
};
constexpr int   RowCount = static_cast<int>( sizeof( Rows ) / sizeof( Rows[0] ) );
constexpr float RowTime = 4.0f, Settle = 2.0f, Each = 0.2f;

/** @return the row shown at a time */
const RowS &rowAt( float time )
{
    return Rows[std::clamp( static_cast<int>( time / RowTime ), 0, RowCount - 1 )];
}

const char *sheet()
{
    static const char *env = std::getenv( "EVERGREEN_FACESHEET" );
    return env;
}

}   // namespace

bool faceSheetOn()
{
    return sheet() != nullptr;
}

void faceSheetPose( float time, int &character, SwingPoseS &pose )
{
    const RowS &r = rowAt( time );
    const float in = std::fmod( time, RowTime ) - Settle;
    character =
        std::clamp( static_cast<int>( std::floor( std::max( in, 0.0f ) / Each + 0.01f ) ), 0, characterCount() - 1 );
    pose.m_phase = r.m_phase;
    pose.m_top = 1.0f;
    pose.m_carry = r.m_carry;
    pose.m_reaction = r.m_reaction;
    pose.m_react = r.m_reaction == ReactionE::NONE ? 0.0f : 1.0f;
    pose.m_reactClock = r.m_reaction == ReactionE::NONE ? -1.0f : r.m_clock;
}

void faceSheetCamera( float time, Vector3 feet, float yaw, Vector3 head, CamInputS &in )
{
    const float   a = yaw + rowAt( time ).m_angle * DegToRad;
    const float   dist = std::string( sheet() ) == "far" ? 8.0f : 1.7f;
    const Vector3 z = { std::sin( yaw ), 0.0f, std::cos( yaw ) }, x = { z.z, 0.0f, -z.x };
    const Vector3 at = feet + x * head.x + z * head.z + Vector3{ 0.0f, head.y, 0.0f };
    in.m_freeTarget = at;
    in.m_freePos = at + Vector3{ std::sin( a ), 0.10f, std::cos( a ) } * dist;
    in.m_freeFov = 40.0f;
    in.m_freeRate = 0.0f;
}

}   // namespace evergreen
