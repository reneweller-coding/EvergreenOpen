/**
 * @file CompanionRig.h
 * @brief The companions' rigs and helpers shared by the files that pose them: the round's behaviour (Critter_Caddie.cpp),
 *        the tricks they show their friends (Critter_Tricks.cpp) and the terrace (TerraceMates.cpp).
 * @author Rene Weller
 */
#pragma once

#include "Critters.h"
#include "CritterQuad.h"

namespace evergreen
{

/** @brief The companion duck's nodes. */
enum DuckNodeE : int
{
    D_BODY = 0,
    D_NECK,
    D_HEAD,
    D_TAIL,
    D_WINGL,
    D_WINGR,
    D_LEGL,
    D_LEGR,
    D_EYEL,
    D_EYER
};

/** @brief The companion duck's proportions (model units). */
constexpr Vector3 DuckBody = { 0.07f, 0.06f, 0.1f };
constexpr float   DuckLeg = 0.045f;
constexpr float   DuckBodyY = DuckLeg + 0.006f + DuckBody.y * 0.7f;
constexpr float   DuckStride = 0.08f;

/** @brief The small things that fly about or are carried (buildCaddieFx()'s meshes, CaddieFxS::m_kind). */
enum CaddieFxE : int
{
    FX_HEART = 0,
    FX_DROP,
    FX_FLOWER,
    FX_LEAF,
    FX_CRUMB
};

/** @return the companion is a quadruped (all but the duck) */
bool companionIsQuad( int k );

/** @return a quadruped companion's proportions */
const QuadP &companionQuad( int k );

/** @brief Puffs a small thing (CaddieFxE) into the air. */
void companionPuff( CritterS &c, Vector3 at, Vector3 vel, float size, float life, int kind, float yaw = 0.0f );

/** @brief Moves the small things on. */
void companionMoveFx( CritterS &c, float dt );

/**
 * @brief The companion's small things in the air and on the ground (popping in, shrinking away; hearts face the camera).
 * @param[in,out] toon    collects them
 * @param[in]     fx      buildCaddieFx()'s model
 * @param[in]     c       the companion
 * @param[in]     camera  the camera, in the frame the companion is in
 * @param[in]     world   that frame to the world
 */
void companionDrawFx( ToonList &toon, const ModelS &fx, const CritterS &c, Vector3 camera, const Matrix &world );

/** @brief What it carries in its mouth (c.m_carry), given its head's transform and its size. */
void companionDrawCarried( ToonList &toon, const ModelS &fx, const CritterS &c, const Matrix &head, float size );

/** @return the head's height above the root (model units) */
float companionHeadHeight( int k );

/** @brief The hedgehog curled as a ball (amount 0..1) and rolled by an angle. */
void companionCurl( CritterS &c, const QuadP &p, float amount, float angle );

/** @brief The duck standing or sitting (c.m_sit), with no act. */
void companionDuckRest( CritterS &c, float dt );

// ---- The tricks (Critter_Tricks.cpp; which companion has which: Friends.h) ----

/** @return the trick a companion shows on the course just now (0 .. FriendHearts - 1), or -1 */
int companionTrickNow( const CritterS &c );

/** @return how long a companion's trick takes (s); heart 0 .. 4 */
float companionTrickLen( int companion, int heart );

/** @return the trick is done sitting */
bool companionTrickSits( int companion, int heart );

/** @return the companion walks to the golfer with something in its mouth for this trick */
bool companionTrickBrings( int companion, int heart );

/** @return how far the trick leads it away from its place (m; it comes back by itself) */
float companionTrickReach( int companion, int heart );

/**
 * @brief The trick's motion: turns, hops, rolls to the side and back. Call before the pose.
 * @param[in,out] c      the companion (m_pos.x/z, m_yaw, m_lift, m_phase, m_gait, m_carry)
 * @param[in]     heart  0 .. 4
 * @param[in]     at     seconds in it
 * @param[in]     dt     seconds
 */
void companionTrickMove( CritterS &c, int heart, float at, float dt );

/**
 * @brief The trick's pose, over the standing or sitting pose; also its little puffs. Call after the pose.
 * @param[in,out] c      the companion
 * @param[in]     heart  0 .. 4
 * @param[in]     at     seconds in it
 * @param[in]     dt     seconds
 */
void companionTrickPose( CritterS &c, int heart, float at, float dt );

/** @brief What the companion on the terrace does. */
enum class CompanionStageE : int
{
    SLEEP = 0,
    SIT,
    TRICK
};

/**
 * @brief A companion apart from any hole (the terrace): asleep in its bed, sitting, or showing a trick over and over.
 *        It stays at c.m_home (its height, too) and faces c.m_caddie.m_demoYaw.
 * @param[in,out] c      the companion (c.m_companion, c.m_model, c.m_scale set)
 * @param[in]     mode   what it does
 * @param[in]     heart  TRICK: which (0 .. 4)
 * @param[in]     dt     seconds
 * @param[in]     look   what it looks at when awake
 */
void companionStage( CritterS &c, CompanionStageE mode, int heart, float dt, Vector3 look );

/** @return where the mouth is in the head's frame (what it carries is drawn there) */
Vector3 companionMouth( int companion );

/** @return the head's node */
inline int companionHeadNode( int k )
{
    return companionIsQuad( k ) ? static_cast<int>( Q_HEAD ) : static_cast<int>( D_HEAD );
}

}   // namespace evergreen
