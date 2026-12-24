/**
 * @file CrowdMesh.h
 * @brief The spectators' pieces: small round toy figures in the golfers' make, a few hundred triangles a piece, drawn
 *        many at once (CrowdShaders.h). A vertex carries its palette column, a shade, the part it moves with and, on an
 *        arm, how far along it is; its texture coordinates are the shader's kind (FigureMesh.h KindE and two more) and the
 *        outline's width.
 * @author Rene Weller
 */
#pragma once

#include "CrowdWear.h"

#include <raylib.h>

#include <functional>

namespace evergreen
{

/** @brief What a vertex moves with. */
enum CrowdPartE : int
{
    PART_BODY = 0,   ///< the body (leans about the feet)
    PART_HEAD,       ///< turns about the neck
    PART_ARM_L,      ///< along the left arm (the person's own left, +x), then the hand
    PART_ARM_R,      ///< along the right arm
    PART_HELD        ///< carried by the right hand; a dog's tail: wags at its root
};

/// The crowd's own kinds beside FigureMesh.h's KindE.
constexpr float KindGlow = 6.0f;    ///< gives light (a lantern)
constexpr float KindCloth = 7.0f;   ///< a flag's cloth: waves

/// The person's build (m, a grown-up of size 1).
constexpr float CrowdHeadY = 0.925f;       ///< the head's middle
constexpr float CrowdHeadR = 0.19f;        ///< its radius
constexpr float CrowdNeckY = 0.745f;       ///< the head turns about this
constexpr float CrowdShoulderX = 0.128f;   ///< a shoulder off the middle
constexpr float CrowdShoulderY = 0.685f;   ///< ... its height
constexpr float CrowdArm = 0.345f;         ///< an arm's length
constexpr float CrowdSeat = 0.23f;         ///< sitting, the hips are this much lower
constexpr float CrowdRope = 0.62f;         ///< the rope this far in front of a stand's middle (Crowd.cpp: RopeOff)
constexpr float DogNeckY = 0.235f;         ///< a sitting dog's neck
constexpr float DogNeckZ = 0.075f;         ///< ...

/** @brief The meshes (one of each kind of piece). */
enum class CrowdPieceE : int
{
    TORSO = 0,               ///< chest, tummy, collar
    LEGS,                    ///< CrowdLegsE
    ARMS_SHORT = LEGS + 4,   ///< both arms, short sleeves
    ARMS_LONG,               ///< ... long ones
    HEAD,                    ///< the head's ball, ears, nose
    HAIR,                    ///< CrowdHairE
    HAT = HAIR + 7,          ///< CrowdHatE (from CAP on)
    BEARD = HAT + 8,         ///< a beard
    GLASSES,                 ///< round glasses
    SCARF,                   ///< a scarf
    PROP,                    ///< CrowdPropE (from FLAG on)
    DOG = PROP + 5,          ///< a sitting dog's body
    DOG_HEAD,                ///< ... its head
    DOG_TAIL,                ///< ... its tail
    COUNT                    ///< how many
};

/**
 * @brief Builds a piece.
 * @param[in] piece   which (CrowdPieceE, plus the variant)
 * @param[in] upload  to the GPU (the suite only counts)
 * @return the mesh, vertexCount 0 for an unknown one
 */
Mesh crowdPiece( int piece, bool upload );

/**
 * @brief What belongs to a stand and does not move: the rope on its little posts, or the blanket with the basket.
 * @param[in] s       the stand
 * @param[in] height  the ground's height at x, z
 * @param[in] upload  to the GPU
 * @return the mesh, its corners seen from the stand's middle (not turned: draw it with yaw 0)
 */
Mesh crowdStandMesh( const CrowdStandS &s, const std::function<float( float, float )> &height, bool upload );

/** @brief Frees a mesh that was built with upload = false. */
void crowdPieceFree( Mesh &m );

}   // namespace evergreen
