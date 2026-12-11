/**
 * @file FigureBody.h
 * @brief The golfers' own stylised bodies: soft, rounded toy figures built procedurally as one skinned mesh on the
 *        Quaternius skeleton (so the swing, the IK and the mocap clips drive them as before). A bean-shaped torso, short
 *        tapering limbs, mitten hands (the lead one gloved), rounded golf shoes with a sole, a big round head with small
 *        ears and a button nose (the face itself is painted by the shader, see FigureShaders.h), soft procedural
 *        hair and beards, and clothes as shapes: shirt hems and collars, sleeves, trousers, shorts, a skirt, socks, a
 *        belt. Every vertex carries its colour, a kind for the shader (plain, pattern, face, hair, socks) and how wide
 *        its outline is drawn.
 *
 * The mesh is built in the figure's own rest pose: the skeleton's bind pose with its joints moved to the character's
 * proportions (Golfer). Its skin matrices map that rest pose onto the posed skeleton (SkinModel::skin with a rest pose).
 *
 * @author Rene Weller
 */
#pragma once

#include "Characters.h"
#include "Skin.h"

#include <raylib.h>

#include <vector>

namespace evergreen
{

/** @brief The head's ball in the rest pose: the face is painted on it, the hair and the headwear sit on it. */
struct HeadBallS
{
    Vector3 m_centre{};    ///< its middle (rest space)
    Vector3 m_radii{};     ///< its semi-axes: across (x), up (y), forward (z)
    float   m_hair = 1.0f; ///< the hair's outer scale over the radii (1: no hair)
    float   m_top = 1.0f;  ///< how far the hair rises over the crown, as a scale on the radii (a bun, a tuft)
};

/** @brief A figure's body: the mesh and the measures the posing and the drawing need. */
struct FigureBodyS
{
    Mesh      m_mesh = {};       ///< body, clothes, shoes, hair, beard: one skinned mesh
    HeadBallS m_head;            ///< the head
    Vector3   m_vee{};           ///< a vest's V-neck: the point's height, the slope (x per y), the chest's front (z)
    float     m_belly = 0.0f;    ///< the torso's half depth at the belly (rest; the arms keep clear of it)
    float     m_bellyX = 0.0f;   ///< ... its half width
    float     m_bellyH = 0.0f;   ///< ... the half height of the tummy's ellipsoid
    float     m_chest = 0.0f;    ///< the torso's half depth at the chest
    float     m_chestX = 0.0f;   ///< ... its half width
    float     m_chestH = 0.0f;   ///< ... the half height of the chest's ellipsoid
    float     m_bellyY = 0.0f;   ///< the belly's height (rest)
    float     m_chestY = 0.0f;   ///< the chest's height (rest)
    float     m_bellyZ = 0.0f;   ///< the belly's middle (z, rest)
    float     m_arm = 0.05f;     ///< the arms' radius (with the sleeves)
    float     m_stripes = 12.0f; ///< stripes per metre on the top
    int       m_sway[2] = { -1, -1 };   ///< free bones that sway (0 the ponytail, 1 the hat's bobble; -1 none)
    Vector3   m_swayRoot[2]{};          ///< where each hangs from (rest space)
    int       m_triangles = 0;   ///< how many
};

/**
 * @brief Builds a character's body.
 * @param[in] m     the skeleton (bone names)
 * @param[in] rest  the figure's rest pose: each bone's place, its joints moved to the character's proportions
 * @param[in] g     the character (proportions, colours, outfit)
 * @return the body (its mesh uploaded)
 */
FigureBodyS buildFigureBody( const SkinModel &m, const std::vector<Transform> &rest, const CharacterS &g );

/**
 * @brief Where a point on the head's ball lies.
 * @param[in] h      the head
 * @param[in] u      the angle across the face from its middle (rad, + towards the figure's left, +x)
 * @param[in] v      the angle up from the eyes' level (rad)
 * @param[in] scale  over the radii (1: on the skin)
 * @return the point (rest space)
 */
Vector3 onFace( const HeadBallS &h, float u, float v, float scale );

/// Where the painted face's features sit on the head's ball (angles in rad, see onFace(); shared with the shader).
constexpr float FaceEyeU = 0.35f;     ///< the eyes' distance from the middle
constexpr float FaceEyeV = -0.12f;    ///< the eyes' height
constexpr float FaceEyeRx = 0.122f;   ///< the eyes' half width
constexpr float FaceEyeRy = 0.155f;   ///< the eyes' half height
constexpr float FaceNoseV = -0.245f;   ///< the nose
constexpr float FaceMouthV = -0.375f;  ///< the mouth

}   // namespace evergreen
