/**
 * @file CritterQuad.h
 * @brief The four-legged critters' shared toy body (squirrel, rabbit, hedgehog, dachshund, deer, fox, sheep,
 *        marmot, cat): one rig of nodes, a sculpted body with a lighter belly, a big head with a muzzle, cheeks, blush
 *        and big eyes, ears and tails of several kinds, tapered legs (one or two segments) with real paws; and one
 *        pose function for standing, walking and trotting without sliding feet, hopping with anticipation and settle,
 *        sitting and sitting up, breathing and follow-through.
 * @author Rene Weller
 */
#pragma once

#include "Critters.h"

namespace evergreen
{

/** @brief The nodes every quadruped has, in this order. */
enum QuadNodeE : int
{
    Q_BODY = 0,
    Q_HEAD,
    Q_EARL,
    Q_EARR,
    Q_TAIL,
    Q_TAIL2,
    Q_FL,    ///< fore left (upper)
    Q_FR,
    Q_BL,    ///< hind left (upper)
    Q_BR,
    Q_FLL,   ///< fore left lower (with the paw)
    Q_FRL,
    Q_BLL,
    Q_BRL,
    Q_EYEL,
    Q_EYER,
    Q_X1,    ///< extras of the kind
    Q_X2,
    Q_X3
};

/** @brief Ear shapes. */
enum class EarE : int { ROUND, POINTED, LONG, FLOPPY, SMALL, SIDEWAYS };

/** @brief Tail shapes. */
enum class TailE : int { NONE, PUFF, BUSHY, THIN, BRUSH, FLAT };

/** @brief How the animal moves. */
enum class GaitE : int { WALK, TROT, HOP };

/** @brief The proportions and colours of a quadruped (model units: metres before the kind's scale). */
struct QuadP
{
    Vector3 m_body = { 0.05f, 0.05f, 0.08f };     ///< torso radii
    float   m_chest = 1.0f;                       ///< the chest's size (relative)
    float   m_haunch = 0.0f;                      ///< hind haunches' radius (0: none)
    Color   m_fur = { 200, 120, 60, 255 };        ///< coat
    Color   m_belly = { 250, 236, 214, 255 };     ///< belly, muzzle, inner legs
    Color   m_inner = { 250, 180, 180, 255 };     ///< inside the ears
    Color   m_nose = { 60, 40, 40, 255 };         ///< nose
    Color   m_paw = { 0, 0, 0, 0 };               ///< paws (alpha 0: the coat's colour)
    Color   m_blush = { 255, 150, 150, 120 };     ///< cheeks' blush (alpha: how much)
    Vector3 m_head = { 0.05f, 0.05f, 0.05f };     ///< head radii
    float   m_neckY = 0.6f, m_neckZ = 0.85f;      ///< the neck joint on the body (in body radii)
    float   m_neckLen = 0.0f;                     ///< a neck between body and head (m; deer, sheep)
    float   m_muzzle = 1.0f;                      ///< muzzle length (1 normal, 2 a dog's)
    float   m_muzzleW = 1.0f;                     ///< muzzle width
    float   m_cheek = 0.5f;                       ///< cheek puffs 0..1
    EarE    m_ear = EarE::ROUND;                  ///< ears
    Vector3 m_earR = { 0.015f, 0.025f, 0.008f };  ///< ear size (half width, length, half thickness)
    float   m_earX = 0.55f, m_earTilt = 0.25f;    ///< ears' place (head radii) and outward tilt (rad)
    float   m_legUp = 0.03f, m_legLow = 0.03f;    ///< leg segments' lengths
    float   m_legR = 0.012f, m_pawR = 0.014f;     ///< leg radius at the top, paw size
    bool    m_twoSeg = true;                      ///< the legs bend at the knee
    float   m_hipX = 0.6f, m_hipFore = 0.6f, m_hipHind = 0.6f;   ///< hips' place (body radii)
    float   m_hindFoot = 1.0f;                    ///< hind paws' length (a rabbit's are long)
    TailE   m_tail = TailE::NONE;                 ///< tail
    float   m_tailLen = 0.1f;                     ///< tail length
    Color   m_tailC = { 0, 0, 0, 0 };             ///< tail colour (alpha 0: the coat's)
    Color   m_tailTip = { 0, 0, 0, 0 };           ///< tail tip (alpha 0: none)
    float   m_eye = 0.24f;                        ///< eye radius (head radii)
    float   m_eyeX = 0.5f, m_eyeY = 0.18f;        ///< eyes' place (head radii from its centre)
    Color   m_iris = { 36, 26, 24, 255 };         ///< eye colour
    float   m_stride = 0.12f;                     ///< metres per gait cycle (model units)
    float   m_sitPitch = 0.6f;                    ///< how far the body rises when sitting (rad)
    bool    m_upright = false;                    ///< sits up on its haunches (squirrel, rabbit, marmot)
    float   m_outline = 0.0032f;                  ///< outline width (model units)

    /** @return the leg's full length */
    float legLen() const { return m_legUp + m_legLow + m_pawR * 0.6f; }
    /** @return the body centre's height above the ground when standing */
    float bodyY() const { return legLen() + m_body.y * 0.35f; }
};

/**
 * @brief Builds the quadruped's sculpted parts and its rig (Q_X1.. are left for the kind).
 * @param[out] m  the model
 * @param[in]  p  the proportions
 * @param[in]  head  extra shapes on the head (in the head's frame), may be null
 * @param[in]  body  extra shapes on the body, may be null
 */
void buildQuad( ModelS &m, const QuadP &p, void ( *head )( Sculpt &, const QuadP & ) = nullptr, void ( *body )( Sculpt &, const QuadP & ) = nullptr );

/** @return the head's centre in the head joint's frame */
Vector3 quadHeadCentre( const QuadP &p );

/**
 * @param[in] p  the proportions
 * @return where the head's joint sits on the body (the body node's frame)
 */
Vector3 headJoint( const QuadP &p );

/**
 * @brief Poses the quadruped from the critter's state (call poseRest() first).
 * @param[in,out] c     the critter
 * @param[in]     p     the proportions
 * @param[in]     gait  how it moves
 */
void poseQuad( CritterS &c, const QuadP &p, GaitE gait );

/**
 * @brief Ears' life: a twitch now and then, the follow-through, drooping when sad, pricked when alert.
 * @param[in,out] c      the critter
 * @param[in]     p      the proportions
 * @param[in]     droop  0..1 sad
 * @param[in]     alert  0..1 pricked up
 */
void quadEars( CritterS &c, const QuadP &p, float droop, float alert );

/**
 * @brief The tail's life: sway, follow-through, wag.
 * @param[in,out] c     the critter
 * @param[in]     p     the proportions
 * @param[in]     up    its rest angle up (rad, positive raises it)
 * @param[in]     wag   sideways wag amplitude (rad)
 * @param[in]     rate  wag rate (rad/s)
 */
void quadTail( CritterS &c, const QuadP &p, float up, float wag, float rate );

/** @return a ground point near the critter's home in a random direction */
bool pickNear( CritterS &c, const WorldS &w, float minD, float maxD, Vector3 &out );

// The kinds' proportions and extra shapes, shared with the companions (Critter_Caddie.cpp).
const QuadP &dachshundQuad();                     ///< Critter_Ground.cpp
const QuadP &hedgehogQuad();                      ///< Critter_Ground.cpp
void         hedgehogCoat( Sculpt &s, const QuadP &p );   ///< the hedgehog's spines (a body extra)
const QuadP &foxQuad();                           ///< Critter_Wild.cpp
void         foxFace( Sculpt &s, const QuadP &p );        ///< the fox's white cheeks (a head extra)
const QuadP &lambQuad();                          ///< Critter_Wild.cpp
void         sheepFleece( Sculpt &s, const QuadP &p );    ///< the fleece (a body extra)
void         sheepFace( Sculpt &s, const QuadP &p );      ///< the topknot and the face (a head extra)

}   // namespace evergreen
