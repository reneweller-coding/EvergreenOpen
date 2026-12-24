/**
 * @file Critters.h
 * @brief Cute life on the course (PLAN section 2b): squirrels, sparrows, ducks and a swan, moles, rabbits, a
 *        hedgehog, frogs, fish, butterflies, dragonflies, fireflies and a caddie dachshund everywhere; deer, a heron,
 *        gulls, a fox, sheep, marmots, bees, a cat and an owl where the course's landscape suits them. Each animal is
 *        a few soft, toy-like parts (sculpted smooth meshes, CritterSculpt.h) hung in a tiny rig of its own (a tree
 *        of NodeS), cel-shaded with an outline (CritterShaders.h), moved by procedural animation and a small state
 *        machine. They live in one DecorLayer (Critters.cpp); the kinds sit in Critter_Ground.cpp, Critter_Wild.cpp,
 *        Critter_Birds.cpp and Critter_Small.cpp. They never touch the ball or the score.
 *
 * Models face +z, y is up, x is the animal's left. A positive x rotation tips the nose down (and swings a hanging leg
 * backwards).
 *
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Decor.h"
#include "CritterSculpt.h"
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
    DEER,
    HERON,
    GULL,
    FOX,
    SHEEP,
    MARMOT,
    BEE,
    CAT,
    OWL,
    BADGER,   ///< at the forest edge (and a companion, Critter_Caddie.cpp)
    COUNT
};

/** @brief The most nodes of a rig. */
constexpr int MaxNodes = 48;

/** @brief One part of a rig: where it hangs on its parent and how it is turned. */
struct NodeS
{
    int     m_parent = -1;           ///< the node it hangs on (-1: the animal's root)
    int     m_mesh = -1;             ///< the mesh (-1: only a joint)
    Vector3 m_pos{};                 ///< where its joint is (in the parent)
    Vector3 m_rot{};                 ///< turned about x, y, z (rad, applied in this order)
    Vector3 m_scale{ 1, 1, 1 };      ///< scaled
    bool    m_on = true;             ///< drawn (children too)
    int     m_part = 0;              ///< shading: 0 fur, 1 eye (glossy, no outline), 2 wood
};

/** @brief A kind's meshes and its rig at rest (GPU side). */
struct ModelS
{
    std::vector<Mesh>  m_meshes;   ///< one per part
    std::vector<Mesh>  m_lod;      ///< the same, coarser (far away; empty mesh: use m_meshes)
    std::vector<NodeS> m_nodes;    ///< the rig at rest
    float              m_outline = 0.004f;   ///< outline width (m, in the model's units)
    float              m_shadow = 0.1f;      ///< contact shadow radius (model units; 0: none)

    /**
     * @brief Adds a part to the rig.
     * @param[in] parent  the node it hangs on
     * @param[in] mb      its triangles (in the joint's frame)
     * @param[in] pos     the joint in the parent
     * @param[in] rot     turned
     * @return the node's index
     */
    int add( int parent, const MeshBuilder &mb, Vector3 pos = {}, Vector3 rot = {} );

    /**
     * @brief Adds a sculpted part (a fine and a coarse mesh).
     * @param[in] parent  the node it hangs on
     * @param[in] s       its shape (in the joint's frame)
     * @param[in] pos     the joint in the parent
     * @param[in] rot     turned
     * @param[in] cells   detail (grid cells along its longest side)
     * @param[in] part    shading (0 fur, 1 eye, 2 wood)
     * @return the node's index
     */
    int add( int parent, const Sculpt &s, Vector3 pos = {}, Vector3 rot = {}, int cells = 30, int part = 0 );

    /**
     * @brief Adds a pair of big, glossy toy eyes (a dark iris with a sparkle painted on) on the head.
     * @param[in] head    the head's node
     * @param[in] pos     the left eye's place (x > 0; the right one mirrored)
     * @param[in] r       radius
     * @param[in] yaw     turned outwards (rad)
     * @param[in] iris    the eye's colour (dark brown by default)
     * @return the left eye's node (the right one is the next)
     */
    int eyes( int head, Vector3 pos, float r, float yaw = 0.35f, Color iris = { 34, 24, 22, 255 } );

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

/** @brief A little heart puffing up or a drop shaken off (the companion's effects). */
struct CaddieFxS
{
    Vector3 m_pos{};          ///< where
    Vector3 m_vel{};          ///< moving
    float   m_age = -1.0f;    ///< seconds (negative: unused)
    float   m_life = 1.0f;    ///< seconds it lasts
    float   m_size = 0.05f;   ///< metres
    int     m_kind = 0;       ///< 0 heart, 1 drop, 2 flower, 3 leaf, 4 crumb (CompanionRig.h)
    float   m_yaw = 0.0f;     ///< a flower or a leaf lies on the ground turned like this
};

/** @brief The caddie companion's own state (Critter_Caddie.cpp). */
struct CaddieStateS
{
    int             m_job = 0;        ///< what it does for the player (CaddieJobE)
    float           m_jobT = 0.0f;    ///< seconds in the job
    int             m_act = 0;        ///< what it shows (CaddieActE: pet, comfort, happy, shake, bark, sniff, the tricks)
    float           m_actT = 0.0f;    ///< seconds in the act
    CompanionPhaseE m_phase = CompanionPhaseE::NONE;   ///< the round's phase last frame
    int             m_shot = 0;       ///< shots set up (one hint each at most)
    bool            m_barked = false; ///< the hint was given for this shot
    float           m_hintT = 0.0f;   ///< seconds the hint's reason held
    float           m_swapT = -1.0f;  ///< another player's turn, another companion: seconds since this one began to hop out (negative: none)
    float           m_inT = -1.0f;    ///< the new companion: seconds since it came in (negative: none)
    float           m_sniffT = 4.0f;  ///< seconds to the next sniff into the wind
    float           m_rain = 0.0f;    ///< the rain it got (slowly forgotten): a shake when it stops
    float           m_aside = -1.0f;  ///< a putt: seconds until it steps aside from the flag (negative: none)
    Vector3         m_spot{};         ///< where the job wants it
    Vector3         m_ballRest{};     ///< where the ball came to rest
    float           m_roll = 0.0f;    ///< the hedgehog's roll / the duck's flight 0..1
    float           m_rollAngle = 0.0f;   ///< the rolled hedgehog's turn (rad)
    float           m_heartT = 0.0f;  ///< seconds to the next heart / drop
    int             m_demo = -1;      ///< --critter-closeup caddie:<id>: the act shown over and over (CaddieDemoE)
    float           m_wiggle = 0.0f;  ///< the hip wiggle's phase
    float           m_stride = 0.0f;  ///< the stride of this frame (model units; the legs' sweep matches it)
    float           m_demoYaw = 0.0f; ///< the close-up's facing at its start
    float           m_demoT = 0.0f;   ///< the close-up's pause between two acts
    CaddieFxS       m_fx[16];         ///< hearts and drops
    // The tricks it shows its friends (Friends.h, Critter_Tricks.cpp).
    float             m_trickT = 9.0f;   ///< seconds to the next trick by itself
    int               m_trickShot = -1;  ///< the shot at which it showed one last (at most one a shot by itself)
    int               m_lastTrick = -1;  ///< the last one shown
    int               m_next = 0;        ///< an act that follows when the present one ends (0: none)
    float             m_blendT = 0.0f;   ///< a trick was broken off: seconds left of easing out of its pose
    std::vector<NodeS> m_was;            ///< ... that pose
    float           m_rodDown = 0.0f; ///< the lantern festival: 0 its lantern on its back .. 1 stuck in the ground beside it (a trick)
    Vector3         m_rodAt{};        ///< ... where
    float           m_rodYaw = 0.0f;  ///< ... its turn
    Vector2         m_lampSwing{};    ///< ... how its little lantern swings (rad)
    Vector2         m_lampV{};        ///< ... how fast (rad/s)
    Vector3         m_lampAt{};       ///< ... the companion's place a frame ago
    float           m_lampSpeed = 0.0f;   ///< ... its speed then
    bool            m_second = false; ///< a team round: the partner's companion (it follows DecorContextS::m_partner)
    bool            m_deck = false;   ///< a jetty's planks carry it (fishing on the walk), from m_deckA to m_deckB
    Vector3         m_deckA{};        ///< ... their start
    Vector3         m_deckB{};        ///< ... their end
};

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
    float        m_pop = 1.0f;      ///< drawn at this share of its size (the companion's change: hopping out, popping in)
    float        m_hop = 0.0f;      ///< drawn this high above where it stands (m; the same)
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
    float   m_spring = 0.0f;        ///< follow-through: a lagging value for ears and tails (rad-ish)
    float   m_springV = 0.0f;       ///< ... its velocity
    float   m_prevY = 0.0f;         ///< last frame's height (for the follow-through)
    float   m_prevYaw = 0.0f;       ///< last frame's yaw
    float   m_swing = 0.0f;         ///< sideways follow-through from turning
    float   m_swingV = 0.0f;        ///< ... its velocity
    float   m_breath = 0.0f;        ///< breathing phase
    Rng     m_rng;                  ///< its dice
    bool    m_seen = false;         ///< noted in the album
    int     m_companion = -1;       ///< the caddie: which companion it is (CompanionE; -1: an ordinary critter)
    CaddieStateS m_caddie;          ///< the caddie's own state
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
    ThemeE         m_theme = ThemeE::PARKLAND;   ///< the course's landscape
    bool           m_evening = false;     ///< evening light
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

/**
 * @brief Builds another kind's variant (the lamb: SHEEP 1, the fawn: DEER 1).
 * @param[out] m  the model
 * @param[in]  k  the kind
 * @param[in]  v  the variant
 */
void buildCritterVariant( ModelS &m, CritterKindE k, int v );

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

/**
 * @brief The follow-through springs (ears, tails): driven by the body's bobbing and turning. Call once per update
 *        after the critter has moved; read m_spring (up-down, positive when the body drops) and m_swing (sideways).
 * @param[in,out] c      the critter
 * @param[in]     dt     seconds
 * @param[in]     stiff  spring rate (1/s)
 */
void followThrough( CritterS &c, float dt, float stiff = 16.0f );

/**
 * @brief One leg's step cycle without sliding: a linear sweep back on the ground (stance), a lifted swing forward.
 * @param[in]  phase  0..1 of the cycle (0: the foot touches down in front)
 * @param[in]  amp    the hip's half sweep (rad)
 * @param[out] lift   0..1 how far the foot is lifted (swing)
 * @return the hip angle (rad; positive swings the leg back)
 */
float legCycle( float phase, float amp, float &lift );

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

/**
 * @brief The photo mode (Showcase.h): the animals near the camera turn their heads to it; while the golfer poses,
 *        the caddie dachshund sits down beside it. The layer's update then runs with dt 0 (nothing walks off).
 * @param[in] on         the photo mode is on
 * @param[in] camera     the photo camera
 * @param[in] dt         real seconds (the heads turn at their pace)
 * @param[in] posing     the pose button is on
 * @param[in] golfer     the golfer's feet
 * @param[in] golferYaw  the way the golfer faces (rad)
 */
void critterPhotoLook( bool on, Vector3 camera, float dt, bool posing, Vector3 golfer, float golferYaw );

/** @return the photo mode looks at the hole right now (critterPhotoLook()) */
bool critterPhotoOn();

/** @return the close-up's kind ("" in normal play; "decor:hut" ... asks the furniture layer for a look at a thing) and angle */
const std::string &critterCloseupKind( float *angleDeg = nullptr );

/**
 * @brief Starts sculpting every kind's model (and the variants) on a worker thread, so the first hole's animals are
 *        ready when it is shown (the start: about a second on the Steam Deck). The critter layer takes them when it
 *        first spawns, waiting for the worker if it is not done; the meshes are uploaded then, on the main thread.
 */
void critterPrebuildStart();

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
std::vector<CritterPlanS> planCritters( const Terrain &terrain, int graphics, bool evening, const std::string &only = {},
                                        ThemeE theme = ThemeE::PARKLAND );

/** @return a kind that lives on the water (ducks, swans, frogs, fish) */
bool critterAquatic( CritterKindE k );

/** @return a kind that flies about (insects; may be anywhere above the ground) */
bool critterFlier( CritterKindE k );

/** @return a kind that is placed off the ground by design (the flag sparrow, the owl in its tree, gulls on posts) */
bool critterPerched( const CritterPlanS &p );

/**
 * @brief The toy shading for critters and their decor: meshes collected for a frame and drawn in two passes (fill,
 *        then the outline of back faces pushed out). In the shadow pass they go straight to the renderer.
 */
class ToonList
{
public:
    /**
     * @brief Adds a mesh.
     * @param[in] mesh     the mesh
     * @param[in] at       model matrix
     * @param[in] part     0 fur, 1 eye, 2 wood
     * @param[in] outline  outline width (m; 0 none)
     */
    void add( const Mesh &mesh, const Matrix &at, int part, float outline )
    {
        m_items.push_back( { &mesh, at, part, outline } );
    }

    /**
     * @brief Draws what was added and empties the list.
     * @param[in,out] r  the renderer
     */
    void flush( Renderer &r );

private:
    struct ItemS
    {
        const Mesh *m_mesh;
        Matrix      m_at;
        int         m_part;
        float       m_outline;
    };
    std::vector<ItemS> m_items;
};

/**
 * @brief Makes a critter from a plan (no GPU: the model is set apart).
 * @param[in] p  the plan
 * @param[in] w  the world
 * @return the critter
 */
CritterS makeCritter( const CritterPlanS &p, const WorldS &w );

// ---- The caddie companions (Critter_Caddie.cpp, Companion.h) ----

/**
 * @brief Builds a companion's meshes and rig (needs the GPU).
 * @param[out] m          the model
 * @param[in]  companion  CompanionE
 * @param[in]  winter     the winter's look (only the hedgehog has one: a knitted cap and a scarf)
 */
void buildCompanion( ModelS &m, int companion, bool winter = false );

/**
 * @brief Christmas time's pointed cap for a companion (Xmas.h): one mesh in its head's frame, fitted between its ears.
 * @param[out] m          the cap (one node)
 * @param[in]  companion  the companion
 * @return the companion's head node (the cap is drawn with its transform)
 */
int buildCompanionCap( ModelS &m, int companion );

/**
 * @brief The lantern festival (Feasts.h): a bent willow rod on a ribbon round the companion's shoulders; a small paper
 *        lantern hangs from its tip (drawn upright by the critters' layer, wherever the body leans).
 * @param[out] rod        the rod, in the body node's frame (node 0)
 * @param[out] ribbon     the ribbon (it stays on while the rod stands in the ground)
 * @param[out] foot       the rod's lower end in the same frame
 * @param[in]  companion  the companion
 * @return the rod's tip in the same frame
 */
Vector3 buildCompanionRod( Mesh &rod, Mesh &ribbon, Vector3 &foot, int companion );

/** @return a companion's size (the model's scale) */
float companionScale( int companion );

/**
 * @brief Makes the caddie critter a companion (another one when the player changes), placed at heel.
 * @param[in,out] c          the caddie critter
 * @param[in]     companion  CompanionE
 * @param[in]     w          the world
 * @param[in]     f          the frame (the ball, the aim)
 * @param[in]     comeFrom   how far out it starts (1: a few metres off, more: it runs in from further away)
 */
void companionStart( CritterS &c, int companion, const WorldS &w, const CompanionFrameS &f, float comeFrom = 1.0f );

/**
 * @brief The companion's frame: its jobs (heel, the flag on putts, sitting by a ball in the rough), its acts (petting,
 *        comfort, joy, shaking off the rain, a sniff into the wind, the hint's call) and its pose.
 * @param[in,out] c   the caddie critter
 * @param[in]     dt  seconds
 * @param[in,out] w   the world
 * @param[in]     f   what the game says
 */
void companionUpdate( CritterS &c, float dt, WorldS &w, const CompanionFrameS &f );

/**
 * @brief The companion hears of an event (a shot, the ball resting, a splash, holed).
 * @param[in,out] c  the caddie critter
 * @param[in]     e  the event
 * @param[in,out] w  the world
 * @param[in]     f  what the game said last
 */
void companionEvent( CritterS &c, const DecorEventS &e, WorldS &w, const CompanionFrameS &f );

/**
 * @brief --critter-closeup caddie:<id>: the companion shows one act over and over (env EVERGREEN_CADDIE_ACT = walk, trot,
 *        sit, happy, pet, comfort, shake, sniff, flag, bark; walk by default).
 * @param[in,out] c    the caddie critter
 * @param[in]     act  the act's name
 * @return the frame the companion gets meanwhile (filled once; the layer updates its golfer and pin)
 */
CompanionFrameS companionDemo( CritterS &c, const std::string &act );

/**
 * @brief Builds the companion's effects: node 0 a heart, node 1 a drop.
 * @param[out] m  the model
 */
void buildCaddieFx( ModelS &m );

/**
 * @brief Where the companion is (for a tap on it; set by the critter layer each frame).
 * @param[out] pos     its middle
 * @param[out] radius  about how big it is (m)
 * @return there is a companion on the hole
 */
bool companionPlace( Vector3 &pos, float &radius );

/** @brief The critter layer tells where its companion is (see companionPlace()). */
void companionSetPlace( bool on, Vector3 pos, float radius );

/**
 * @brief The rules a companion's place must keep while a shot is played (the sim suite "companions" and the game).
 * @param[in] t       the hole
 * @param[in] pos     where it stands
 * @param[in] f       the frame (ball, aim, golfer, pin, putt)
 * @param[in] what    out: what is wrong ("water", "line", "swing"), may be null
 * @return it stands where it may
 */
bool companionPlaceOk( const Terrain &t, Vector3 pos, const CompanionFrameS &f, const char **what = nullptr );

}   // namespace evergreen
