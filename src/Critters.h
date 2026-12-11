/**
 * @file Critters.h
 * @brief Cute life on the course (PLAN section 2b): squirrels, sparrows, ducks and a swan, moles, rabbits, a
 *        hedgehog, frogs, fish, butterflies, dragonflies, fireflies and a caddie dachshund. Each animal is a few
 *        soft, rounded parts (ellipsoids from MeshBuilder) hung in a tiny rig of its own (a tree of NodeS), moved by
 *        procedural animation and a small state machine. They live in one DecorLayer (Critters.cpp); the kinds sit in
 *        Critter_Ground.cpp, Critter_Birds.cpp and Critter_Small.cpp. They never touch the ball or the score.
 *
 * Models face +z, y is up, x is the animal's left. A positive x rotation tips the nose down (and swings a hanging leg
 * backwards).
 *
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Decor.h"
#include "MeshBuilder.h"
#include "Rng.h"

#include <string>
#include <vector>

namespace evergreen
{

/** @brief The kinds of animals (each one an entry of the album). */
enum class CritterKindE : int
{
    SQUIRREL = 0,
    SPARROW,
    DUCK,
    SWAN,
    MOLE,
    RABBIT,
    HEDGEHOG,
    FROG,
    FISH,
    DACHSHUND,
    BUTTERFLY,
    DRAGONFLY,
    FIREFLY,
    COUNT
};

/** @brief The most nodes of a rig. */
constexpr int MaxNodes = 40;

/** @brief One part of a rig: where it hangs on its parent and how it is turned. */
struct NodeS
{
    int     m_parent = -1;           ///< the node it hangs on (-1: the animal's root)
    int     m_mesh = -1;             ///< the mesh (-1: only a joint)
    Vector3 m_pos{};                 ///< where its joint is (in the parent)
    Vector3 m_rot{};                 ///< turned about x, y, z (rad, applied in this order)
    Vector3 m_scale{ 1, 1, 1 };      ///< scaled
    bool    m_on = true;             ///< drawn (children too)
};

/** @brief A kind's meshes and its rig at rest (GPU side). */
struct ModelS
{
    std::vector<Mesh>  m_meshes;   ///< one per part
    std::vector<NodeS> m_nodes;    ///< the rig at rest

    /**
     * @brief Adds a part to the rig.
     * @param[in] parent  the node it hangs on
     * @param[in] mb      its triangles (in the joint's frame)
     * @param[in] pos     the joint in the parent
     * @param[in] rot     turned
     * @return the node's index
     */
    int add( int parent, const MeshBuilder &mb, Vector3 pos = {}, Vector3 rot = {} );

    /** @brief A joint without a mesh. */
    int joint( int parent, Vector3 pos = {}, Vector3 rot = {} );

    /** @brief Frees the meshes. */
    void release();
};

/**
 * @brief Adds an ellipsoid with smooth normals and a colour fading from its bottom to its top.
 * @param[in,out] mb      the builder
 * @param[in]     centre  centre
 * @param[in]     radii   radii (x, y, z)
 * @param[in]     top     colour at the top
 * @param[in]     bottom  colour at the bottom
 * @param[in]     seg     segments round
 * @param[in]     rings   rings from top to bottom
 */
void blob( MeshBuilder &mb, Vector3 centre, Vector3 radii, Color top, Color bottom, int seg = 10, int rings = 6 );

/** @brief A soft ellipsoid of one colour. */
inline void blob( MeshBuilder &mb, Vector3 centre, Vector3 radii, Color c, int seg = 10, int rings = 6 )
{
    blob( mb, centre, radii, c, scaleColor( c, 0.82f ), seg, rings );
}

class WorldS;

/** @brief One animal. */
struct CritterS
{
    CritterKindE m_kind = CritterKindE::SQUIRREL;   ///< which
    int          m_variant = 0;     ///< colours / role (kind's own)
    const ModelS *m_model = nullptr;   ///< its meshes (null in the sim)
    NodeS        m_pose[MaxNodes];     ///< the rig as posed this frame
    Vector3      m_pos{};           ///< where its root stands (on the ground, or the water)
    float        m_yaw = 0.0f;      ///< facing (rad about y, 0 towards +z)
    float        m_pitch = 0.0f;    ///< whole body tipped (rad, negative: nose up; the climbing squirrel)
    float        m_scale = 1.0f;    ///< size
    bool         m_visible = true;  ///< drawn
    bool         m_stage = false;   ///< the close-up's animal: stays near its place

    int     m_state = 0;            ///< the kind's state
    float   m_t = 0.0f;             ///< seconds in the state
    float   m_age = 0.0f;           ///< seconds of life
    float   m_phase = 0.0f;         ///< gait / flap phase (cycles)
    float   m_hopT = 0.0f;          ///< hop cycle 0..1
    float   m_lift = 0.0f;          ///< height of the hop above the ground (m)
    float   m_gait = 0.0f;          ///< 0 standing .. 1 moving (smoothed)
    float   m_airK = -1.0f;         ///< 0..1 through the air, -1 on the ground
    float   m_crouch = 0.0f;        ///< 0..1 landing squat
    float   m_blink = 2.0f;         ///< seconds to the next blink (negative: lids shut)
    float   m_headYaw = 0.0f;       ///< the head turned (rad)
    float   m_headPitch = 0.0f;     ///< the head tipped (rad)
    float   m_sit = 0.0f;           ///< 0 on all fours .. 1 sitting up
    float   m_react = 0.0f;         ///< seconds of a reaction left
    float   m_wait = 0.0f;          ///< a timer of the kind's
    Vector3 m_home{};               ///< where it belongs
    Vector3 m_target{};             ///< where it goes
    Vector3 m_vel{};                ///< flying / jumping velocity
    float   m_radius = 6.0f;        ///< how far it roams from home (m)
    int     m_tree = -1;            ///< squirrel: the tree it is at
    int     m_other = -1;           ///< a second tree / the mother (ducklings) / the pad
    int     m_carry = 0;            ///< carrying a nut
    float   m_aux[4] = { 0, 0, 0, 0 };   ///< the kind's own
    Rng     m_rng;                  ///< its dice
    bool    m_seen = false;         ///< noted in the album
};

/** @brief What a critter sees of the world: the terrain, the ball, the moods of the moment and a few helpers. */
class WorldS
{
public:
    const Terrain *m_terrain = nullptr;   ///< the hole
    Vector3        m_ball{};              ///< the ball
    Vector3        m_ballVel{};           ///< its velocity
    bool           m_ballFlying = false;  ///< it is in the air
    Vector3        m_golfer{};            ///< the golfer's feet
    Vector3        m_camera{};            ///< the camera
    Vector3        m_pin{};               ///< the pin
    float          m_time = 0.0f;         ///< seconds
    float          m_cheer = 0.0f;        ///< seconds of applause left (a birdie or better)
    float          m_sad = 0.0f;          ///< seconds of sympathy left (a bogey or worse)
    float          m_since = 99.0f;       ///< seconds since the last shot / landing near anything
    Audio         *m_audio = nullptr;     ///< the sound
    const std::vector<CritterS> *m_all = nullptr;   ///< all the critters of the hole (ducklings follow their mother)

    /** @return the ground's height */
    float ground( float x, float z ) const { return m_terrain ? m_terrain->heightAt( x, z ) : 0.0f; }

    /**
     * @brief Whether a land animal may stand here: no water, sand, tee box, green or apron.
     * @param[in] x  x
     * @param[in] z  z
     * @return it may
     */
    bool walkable( float x, float z ) const;

    /**
     * @brief Whether a water bird may swim here: deep enough water around, at the home's level.
     * @param[in] x      x
     * @param[in] z      z
     * @param[in] level  the pond's water level
     * @return it may
     */
    bool swimmable( float x, float z, float level ) const;

    /**
     * @brief Plays a sound from a place (quieter with distance to the camera, none when far).
     * @param[in] s         the sound
     * @param[in] at        where
     * @param[in] strength  0..1
     */
    void sound( SoundE s, Vector3 at, float strength = 1.0f ) const;
};

/** @brief The functions of a kind. */
struct KindOpsS
{
    const char *m_id;        ///< short id (settings key)
    const char *m_nameDe;    ///< name (German)
    const char *m_nameEn;    ///< name (English)
    const char *m_descDe;    ///< a line about it (German)
    const char *m_descEn;    ///< ... (English)
    float       m_scale;     ///< model scale (a little over life size: cute)
    float       m_camDist;   ///< --critter-closeup: camera distance (m)
    float       m_camLift;   ///< ... and the height of the look-at point above its root (m)
    void ( *m_build )( ModelS &m );   ///< builds the meshes and the rig (needs the GPU)
    void ( *m_update )( CritterS &c, float dt, WorldS &w );   ///< state machine, motion and pose
    void ( *m_event )( CritterS &c, const DecorEventS &e, WorldS &w );   ///< reacts to an event
};

/**
 * @brief Builds a duck's variant: 0 hen, 1 drake, 2 duckling.
 * @param[out] m  the model
 * @param[in]  v  the variant
 */
void buildDuckVariant( ModelS &m, int v );

/** @return the kind's functions */
const KindOpsS &kindOps( CritterKindE k );

// ---- Shared by the kinds ----

/** @return an angle wrapped to -pi .. pi */
float wrapAngle( float a );

/** @return the yaw turned towards a target at a rate (rad/s) */
float turnYaw( float yaw, float target, float rate, float dt );

/** @return the yaw that looks along (dx, dz) */
inline float yawOf( float dx, float dz ) { return std::atan2( dx, dz ); }

/** @brief Resets the pose to the rest rig of the model (all parts on) and counts the blink. */
void poseRest( CritterS &c, float dt );

/**
 * @brief Turns the head's yaw and pitch towards a point (the eyes follow the ball), clamped.
 * @param[in,out] c       the critter
 * @param[in]     eye     where its head is
 * @param[in]     target  what it looks at
 * @param[in]     dt      seconds
 * @param[in]     limit   most the head turns on the body (rad)
 * @param[in]     bodyTurn  the body turns after it at this rate (rad/s; 0: it does not)
 */
void watchPoint( CritterS &c, Vector3 eye, Vector3 target, float dt, float limit = 1.2f, float bodyTurn = 0.0f );

/** @brief The head returns to straight ahead (with a little idle sway). */
void headIdle( CritterS &c, float dt, float sway );

/**
 * @brief Moves a hopping animal on towards a target, in hops that only advance in the air (no sliding feet).
 * @param[in,out] c       the critter
 * @param[in]     w       the world
 * @param[in]     target  where to (x, z)
 * @param[in]     dt      seconds
 * @param[in]     hopLen  metres per hop
 * @param[in]     period  seconds per hop
 * @param[in]     height  hop height (m)
 * @return it has arrived (or is blocked)
 */
bool hopTowards( CritterS &c, const WorldS &w, Vector3 target, float dt, float hopLen, float period, float height );

/** @brief Stands the hop down (no motion). */
void hopRest( CritterS &c, float dt );

/**
 * @brief Walks towards a target; the phase advances with the distance so the feet do not slide.
 * @param[in,out] c       the critter
 * @param[in]     w       the world
 * @param[in]     target  where to (x, z)
 * @param[in]     dt      seconds
 * @param[in]     speed   m/s
 * @param[in]     stride  metres per phase cycle
 * @param[in]     turn    turn rate (rad/s)
 * @return it has arrived (or is blocked)
 */
bool walkTowards( CritterS &c, const WorldS &w, Vector3 target, float dt, float speed, float stride, float turn = 6.0f );

/** @brief Puts the root on the ground. */
void settle( CritterS &c, const WorldS &w );

/** @return the distance in xz between two points */
inline float dist2( Vector3 a, Vector3 b ) { return std::hypot( a.x - b.x, a.z - b.z ); }

/** @brief Where the critter's head is (for watching). */
inline Vector3 headAt( const CritterS &c, float h ) { return { c.m_pos.x, c.m_pos.y + h * c.m_scale, c.m_pos.z }; }

/** @brief Records the album's discoveries (CritterAlbum.cpp). */
void critterDiscover( CritterKindE k, SettingsS *s );

/**
 * @brief Asks the critter layer for the close-up of one kind (the launch option).
 * @param[in] kind      "squirrel", "sparrow" ... (empty: normal play)
 * @param[in] angleDeg  where the camera stands round the animal (the --angle option)
 */
void critterSetCloseup( const std::string &kind, float angleDeg );

/** @brief What the layer plans for a hole: where each animal starts. */
struct CritterPlanS
{
    CritterKindE m_kind;       ///< which
    Vector3      m_pos;        ///< where (on the ground / the water)
    float        m_yaw = 0.0f; ///< facing
    int          m_variant = 0;///< the kind's own
    int          m_tree = -1;  ///< a tree it belongs to
    int          m_parent = -1;///< another plan's index (ducklings follow their mother)
    float        m_radius = 6.0f;   ///< how far it roams
};

/**
 * @brief Plans the animals of a hole from its terrain (seeded by the hole, no GPU needed).
 * @param[in] terrain   the hole
 * @param[in] graphics  0 low .. 2 high
 * @param[in] evening   the mood is evening (fireflies)
 * @param[in] only      only this kind (the close-up; empty: all)
 * @return the plans
 */
std::vector<CritterPlanS> planCritters( const Terrain &terrain, int graphics, bool evening, const std::string &only = {} );

/**
 * @brief Makes a critter from a plan (no GPU: the model is set apart).
 * @param[in] p  the plan
 * @param[in] w  the world
 * @return the critter
 */
CritterS makeCritter( const CritterPlanS &p, const WorldS &w );

}   // namespace evergreen
