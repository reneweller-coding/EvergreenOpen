/**
 * @file Renderer.h
 * @brief The shaders and the per-frame light: a sun with a shadow map, the sky, haze, an HDR frame with bloom, a
 *        tone curve and a warm grade (taken over from Cold Gold's renderer and made softer for the cosy look).
 * @author Rene Weller
 */
#pragma once

#include "Course.h"
#include "LightPost.h"
#include "MathUtil.h"

#include <functional>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace evergreen
{

/** @brief Surface modes of the lit fragment stage (Shaders.h LitFs). */
enum class LitModeE : int
{
    PLAIN = 0,     ///< vertex colours, lit
    TERRAIN = 1,   ///< grass, stripes, sand
    BODY = 2,      ///< the golfer's body and clothes
    FOLIAGE = 3,   ///< trees (instanced: each its own shade)
    WATER = 4,     ///< water (blended)
    UNLIT = 5,     ///< markers, the preview
    CLOTH = 6,     ///< the flag
    DECAL = 7,     ///< a soft dark disc (blended)
    GROUND = 8,    ///< the hole's ground: masks from setGround(), baked tree shade (Scenery)
    LAMP = 9       ///< lit like PLAIN by day, glowing warm at dusk (lit windows, lanterns; LightS::m_dusk)
};

/** @brief The light of a scene. */
struct LightS
{
    Vector3 m_sunDir = { -0.45f, 0.55f, 0.70f };        ///< towards the sun (normalized on use)
    Vector3 m_sunColor = { 1.15f, 1.0f, 0.82f };        ///< sun
    Vector3 m_skyAmbient = { 0.42f, 0.50f, 0.62f };     ///< light from above
    Vector3 m_groundAmbient = { 0.30f, 0.30f, 0.20f };  ///< light from below (grass)
    Vector3 m_fogColor = { 0.78f, 0.82f, 0.84f };       ///< haze
    float   m_fogDensity = 0.0011f;                     ///< per metre
    Vector3 m_zenith = { 0.30f, 0.52f, 0.85f };         ///< sky overhead
    Vector3 m_horizon = { 0.86f, 0.86f, 0.82f };        ///< sky at the horizon
    float   m_clouds = 0.25f;                           ///< 0 clear .. 1 overcast
    float   m_wind = 0.3f;                              ///< how much the trees sway
    float   m_cloudShadow = 0.25f;                      ///< drifting cloud shadows on the ground
    Vector3 m_grade = { 1.03f, 1.0f, 0.95f };           ///< the final colour grade (warm)
    float   m_mist = 0.0f;                              ///< low mist in the hollows (morning), 0..1
    float   m_bloom = 1.0f;                             ///< bloom strength
    float   m_cloudSpeed = 1.0f;                        ///< how fast the clouds drift (windy coasts: faster)
    float   m_rain = 0.0f;                              ///< rain falling (rings on the water), 0..1 (Weather.h)
    float   m_wet = 0.0f;                               ///< wet grass: darker, with a sheen, 0..1
    float   m_rainbow = 0.0f;                           ///< a rainbow opposite the sun, 0..1
    float   m_mistHeight = 1.5f;                        ///< how high the mist lies over the hole's lowest ground (m)
    Vector3 m_figureSky = { 1.0f, 1.0f, 1.0f };         ///< factor on the sky light the figures get (a landscape that lifts
                                                        ///< its shade for the ground keeps the figures as they were)
    Vector3 m_figureGround = { 1.0f, 1.0f, 1.0f };      ///< factor on the light from below the figures get
    float   m_dusk = 0.0f;                              ///< the evening round's twilight 0..1: stars, lit windows (Weather.h)
    float   m_night = 0.0f;                             ///< the night 0..1: the moon instead of the sun (Night.h)
    float   m_rich = 0.0f;                              ///< the light's extras 0..1 (LightPost.h): contact shadows, sun shafts, heaped clouds
    float   m_shade = 0.0f;                             ///< lifts the sky's light in the sun's shade
    Vector3 m_lowTint = { 1.0f, 1.0f, 1.0f };           ///< tint of the picture's dark tones
    Vector3 m_highTint = { 1.0f, 1.0f, 1.0f };          ///< tint of its bright tones
    float   m_saturation = 1.08f;                       ///< its colours' strength
};

/** @brief The look of the ground and the water for a landscape (Renderer::setGroundLook()). */
struct GroundLookS
{
    Vector3 m_fairway = { 0.33f, 0.58f, 0.21f };   ///< mown fairway grass (linear 0..1)
    Vector3 m_green = { 0.34f, 0.62f, 0.23f };     ///< the putting green
    float   m_theme = 0.0f;                        ///< ThemeE as a number (the rough's flowers and plants)
    float   m_flowers = 1.0f;                      ///< flowers in the rough, 0 none .. 3 a flower meadow
    float   m_litter = 0.0f;                       ///< fallen leaves or petals on the ground 0..1
    float   m_heather = 0.0f;                      ///< heather patches in the rough 0..1
    Vector3 m_water = { 1.0f, 1.0f, 1.0f };        ///< multiplies the water's colour
    float   m_calm = 0.0f;                         ///< 0 rippled .. 1 a calm mirror
    float   m_backFog = 1.0f;                      ///< the backdrop's haze (1 as the light says, less: crisper far hills)
    float   m_snow = 0.0f;                         ///< winter: snow lying on the rough, the woods' floor, the trees 0..1
    float   m_frost = 0.0f;                        ///< winter: a frosty sheen on the cleared fairways and greens 0..1
    float   m_ice = 0.0f;                          ///< winter: ice along the ponds' banks (the water stays open) 0..1
    float   m_fresh = 0.0f;                        ///< spring: young, light green grass 0..1
    float   m_lawnSnow = 0.0f;                     ///< winter in the minigolf's garden: the mown lawn under snow 0..1
    float   m_bloom = 0.0f;                        ///< the heath: the heather in bloom 0 (green-brown) .. 1 (purple)
    float   m_russet = 0.0f;                       ///< the heath in autumn: the heather gone russet 0..1
    float   m_sandy = 0.0f;                        ///< the heath: sandy paths and natural sand scrapes instead of gravel and raked bunkers 0..1
    float   m_flow = 0.0f;                         ///< the river's current: ripples and sparkle drift downstream 0..1
    Vector2 m_flowDir = { 0.0f, 1.0f };            ///< the current's direction (x, z)
};

/**
 * @brief What the renderer spends on the high and medium levels on this machine: the desktop's full look, a cheaper
 *        mix for the Steam Deck, steps for phones by their memory and GPU (pickRenderProfile()). Debug override: the
 *        environment variable EVERGREEN_RP, e.g. "shadow=2048,rdiv=4,revery=2,lod=0.7,tuft=0.8,dens=0.7,hw=1,tex=256,fps=30,scale=0.8";
 *        srep: the shadow map drawn N times (measuring); leaf, ltex, ao, shafts, mood: the trees and the light (all but ltex at 0 is the look of 0.7).
 */
struct RenderProfileS
{
    const char *m_name = "desktop";   ///< for the log and --bench
    int         m_shadowRes = 4096;   ///< the shadow map's size on high (medium: at most 2048, low: none)
    int         m_reflectDiv = 2;     ///< the water's mirror: the frame's size divided by this
    int         m_reflectEvery = 1;   ///< the mirror is drawn every N frames; in between the last one is shown again
    float       m_lod = 1.0f;         ///< factor on the distance where the trees and vine rows turn into their far versions
    float       m_tuftReach = 1.0f;   ///< factor on how far from the camera grass tufts, flowers and heather are drawn
    float       m_tuftDensity = 1.0f; ///< share of the rough's grass tufts placed when a hole is built (0..1)
    float       m_grass = 1.0f;   ///< the blades' density on high (0: none; medium has half of it, low none; Grass.h)
    float       m_grassReach = 1.0f;   ///< factor on how far from the camera the blades stand
    bool        m_hwShadow = true;    ///< the shadow map's taps filtered by the hardware (one fetch instead of four)
    int         m_textureMax = 4096;  ///< the painted detail textures are halved until they fit (phones with little memory)
    int         m_fps = 0;            ///< a frame rate cap (0: none; phones may run at 30)
    float       m_renderScale = 1.0f; ///< the 3D scene's size against the screen (phones: smaller, scaled up; high/medium)
    float       m_leaves = 1.0f;      ///< the trees' crowns of leaf clusters on high and medium (Foliage.h); 0: the plain crowns
    int         m_shadowRepeat = 1;   ///< the shadow map drawn so many times over, every frame (EVERGREEN_RP srep: to measure it)
    int         m_leafTex = 1024;     ///< the leaf texture's size (phones: 512)
    float       m_contact = 1.0f;     ///< strength of the soft contact shadows on high and medium (LightPost.h), 0: none, no cost
    float       m_shafts = 1.0f;      ///< strength of the sun shafts on high, 0: none, no cost
    bool        m_moods = true;       ///< the courses' own moods (lightMood()); false: the plain light of 0.7
    float       m_crowd = 1.0f;       ///< the share of a stand's spectators that come (0: nobody, CrowdLayer.cpp)
    bool        m_meshes = true;      ///< tests only (EVERGREEN_RP=mesh=0): false leaves the scene empty, so the logic runs fast without a GPU
};

/** @brief What the grass's programs read this frame (Grass::bind(); the textures and values: GrassShaders.h). */
struct GrassFrameS
{
    bool      m_on = false;   ///< the hole has the new grass (GROUND is drawn with its program)
    Texture2D m_grid = {}, m_tone = {}, m_field = {};   ///< height, stripes, shade; the wild ground's colour; the edges
    Vector4   m_fair{}, m_tip{}, m_straw{}, m_bloom{};   ///< colours, each with a share or a strength in w
    Vector4   m_tall{};   ///< the fairway's and the collar's height, the wind's hold, the tufts' reach
    float     m_full = 8.0f, m_reach = 70.0f;   ///< full density up to here, the last blades (m)
    float     m_density = 1.0f;                 ///< share of the blades 0..1
    Vector4   m_flower[3]{}, m_leaf[3]{};       ///< the blossoms and the fallen leaves, their share in w
    Vector4   m_clump{};                        ///< the ground between the clumps, how much of it shows in w
    float     m_dew = 0.0f;                     ///< dew drops 0..1
    Vector3   m_calm{};                         ///< the calm ground round the ball: x, z, its radius
    Vector4   m_pressA[10]{}, m_pressB[10]{};   ///< the places pressed down (grassPress())
    Vector3   m_pressRound{};                   ///< a circle round them: its middle (x, z), its radius squared; 0: none
};

/** @brief One draw of drawGrass(): some of the instances of a buffer, with some of the mesh's triangles. */
struct GrassRunS
{
    int m_first = 0, m_count = 0;   ///< the instances
    int m_triangles = 0;            ///< the mesh's first triangles; 0: all
};

/** @brief The grass's instanced programs. */
enum class GrassProgramE : int
{
    BLADES = 0,   ///< the tile of blades, one transform a tile
    PLANTS        ///< tufts, flowers, heather: one transform a plant
};

/** @return the profile in use (Renderer::init() picks it) */
const RenderProfileS &renderProfile();

/**
 * @brief Picks the profile for this machine: the Steam Deck, Android by its memory and GPU, else the desktop.
 * @param[in] glRenderer  the GL_RENDERER string (the GPU's name), may be empty
 * @return the profile, with the EVERGREEN_RP override applied
 */
RenderProfileS pickRenderProfile( const char *glRenderer );

/**
 * @param[in] mood  a course's mood
 * @return its light
 */
LightS lightFor( MoodE mood );

/**
 * @param[in] mood  a course's mood
 * @param[in] look  its look: the landscape shifts the light (cool lakes, crisp mountains, warm autumn, windy coast),
 *                  m_skyTint tints the sky, m_mist adds mist, m_sunHeight scales the sun's elevation (0.5 leaves
 *                  the mood's, 0 half as high, 1 one and a half times)
 * @return its light
 */
LightS lightFor( MoodE mood, const CourseLookS &look );

/** @brief Draws with the game's shaders. */
class Renderer
{
public:
    /** @brief Compiles the shaders, makes the shadow map. */
    void init();

    /** @brief Frees them. */
    void shutdown();

    /**
     * @brief The graphics' quality.
     * @param[in] level  0 low (no shadow map, no post-processing), 1 medium (a smaller shadow map), 2 high
     */
    void setQuality( int level );

    /** @return the casters are being drawn into the shadow map */
    bool inShadowPass() const { return m_inShadowPass; }

    /**
     * @brief The shadow map for this frame: the casters drawn from the sun round a point. Call before begin().
     * @param[in] focus    the middle of the shadowed area
     * @param[in] radius   its half size (m)
     * @param[in] light    the light
     * @param[in] time     seconds (the trees sway in the shadow too)
     * @param[in] casters  draws the casters through draw(), drawInstanced(), drawSkinned()
     */
    void shadowPass( Vector3 focus, float radius, const LightS &light, float time, const std::function<void()> &casters );

    /**
     * @brief Starts a 3D frame: the uniforms, the sky.
     * @param[in] camera  the view
     * @param[in] light   the light
     * @param[in] time    seconds
     * @param[in] wind    the wind's direction (x, z) and strength 0..1 for the trees and the flag
     */
    void begin( const Camera3D &camera, const LightS &light, float time, Vector3 wind );

    /** @brief Ends the 3D frame and puts it on the screen (bloom, tone curve). */
    void end();

    /**
     * @brief Draws a mesh.
     * @param[in] mesh       the mesh
     * @param[in] mode       its surface
     * @param[in] transform  model matrix
     * @param[in] tint       colour factor (alpha for the blended modes)
     */
    void draw( const Mesh &mesh, LitModeE mode, const Matrix &transform = MatrixIdentity(), Color tint = WHITE );

    /**
     * @brief Draws a mesh many times (trees).
     * @param[in] mesh        the mesh
     * @param[in] mode        its surface
     * @param[in] transforms  one per instance
     * @param[in] count       how many
     */
    void drawInstanced( const Mesh &mesh, LitModeE mode, const Matrix *transforms, int count );

    /**
     * @brief Draws a tree of leaf clusters many times (Foliage.h; the shadow pass takes the same).
     * @param[in] mesh        the mesh (buildFoliage())
     * @param[in] transforms  one per instance
     * @param[in] count       how many
     */
    void drawFoliage( const Mesh &mesh, const Matrix *transforms, int count );

    /**
     * @brief Draws a skinned mesh (the golfer).
     * @param[in] mesh       the mesh (bind pose)
     * @param[in] material   its material (the albedo texture)
     * @param[in] bones      skin matrices
     * @param[in] count      how many
     * @param[in] transform  model matrix
     */
    void drawSkinned( const Mesh &mesh, const Material &material, const Matrix *bones, int count, const Matrix &transform );

    /**
     * @brief The golfer's clothes for the following skinned draws.
     * @param[in] shirt     shirt
     * @param[in] trousers  trousers
     * @param[in] shoes     shoes
     * @param[in] skin      arms and hands
     */
    void setOutfit( Color shirt, Color trousers, Color shoes, Color skin );

    /** @return the quality level (0 low, 1 medium, 2 high) */
    int quality() const { return m_quality; }

    /**
     * @brief The hole's ground masks for LitModeE::GROUND (bound until changed; Scenery calls it).
     * @param[in] mask         RGBA: fairway/tee, green (1) / fringe (0.5), sand, path; texel centres on the grid
     * @param[in] origin       world x, z of texel (0, 0)'s centre
     * @param[in] cell         metres per texel
     * @param[in] greenCentre  the green's middle (x, z)
     * @param[in] stripeDir    its mowing direction (x, z, unit)
     * @param[in] lowest       the hole's lowest ground (where the mist lies)
     */
    void setGround( const Texture2D &mask, Vector2 origin, float cell, Vector2 greenCentre, Vector2 stripeDir, float lowest );

    /**
     * @brief The landscape's ground and water colours for LitModeE::GROUND and WATER (Scenery calls it).
     * @param[in] look  the colours
     */
    void setGroundLook( const GroundLookS &look );

    /**
     * @brief The grass for the following GROUND and grass draws (Grass::bind() calls it).
     * @param[in] grass  what its programs read
     */
    void setGrass( const GrassFrameS &grass );

    /**
     * @brief Draws blades or plants of the grass (both sides; not into the shadow map or the mirror).
     * @param[in] mesh       the mesh
     * @param[in] program    which of them
     * @param[in] instances  the vertex buffer with the instances (BLADES: x, z, cosine, sine a tile; PLANTS: a matrix
     *                       by columns a plant)
     * @param[in] runs       what to draw of it
     * @param[in] count      how many runs
     */
    void drawGrass( const Mesh &mesh, GrassProgramE program, unsigned instances, const GrassRunS *runs, int count );

    /**
     * @brief How strongly the water near the line of play is marked this frame (a brighter, glinting shore band and a
     *        lighter surface at grazing angles; Scenery::drawWater() sets it from waterHint()).
     * @param[in] strength  0 the plain look .. 1 marked
     */
    void setWaterHint( float strength );

    /**
     * @brief A soft, unlit ribbon through points that faces the camera (blended; inside begin()/end()).
     * @param[in] points  the line
     * @param[in] count   how many points
     * @param[in] width   metres (scaled up with distance by grow per metre)
     * @param[in] color   colour and alpha
     * @param[in] grow    extra width per metre from the camera
     * @param[in] fadeIn  alpha factor at the first point (rising to 1 at the last)
     */
    void drawRibbon( const Vector3 *points, int count, float width, Color color, float grow = 0.0f, float fadeIn = 1.0f );

    /**
     * @brief A soft ring lying on the ground (blended; inside begin()/end()).
     * @param[in] centre  middle
     * @param[in] radius  metres
     * @param[in] width   band width (m)
     * @param[in] color   colour and alpha
     * @param[in] height  the ground's height at x, z
     */
    void drawGroundRing( Vector3 centre, float radius, float width, Color color, const std::function<float( float, float )> &height );

    /**
     * @brief Coloured triangles lying on the ground (blended, unlit, both sides; inside begin()/end()).
     * @param[in] points  three a triangle
     * @param[in] colors  one a point (they run into each other)
     * @param[in] count   how many points
     */
    void drawGroundTriangles( const Vector3 *points, const Color *colors, int count );

    /**
     * @brief A soft round dot facing the camera (blended; inside begin()/end()).
     * @param[in] p       where
     * @param[in] radius  metres
     * @param[in] color   colour and alpha
     */
    void drawSoftDot( Vector3 p, float radius, Color color );

    /**
     * @brief Many soft dots in one go (blended; inside begin()/end()).
     * @param[in] points  where
     * @param[in] colors  one colour each
     * @param[in] count   how many
     * @param[in] radius  metres
     */
    void drawSoftDots( const Vector3 *points, const Color *colors, int count, float radius );

    /**
     * @brief Another lit program (e.g. the figures' cel shaders, Golfer) that gets the frame's uniforms (sun, sky, fog,
     *        shadow map, time) like the built-in ones. The caller keeps owning it and unloads it.
     * @param[in] shader  the program (its fragment stage declares LitFs's uniforms it uses)
     */
    void addLitShader( Shader shader );

    /** @return the camera of this frame */
    Vector3 cameraPosition() const { return m_camPos; }

    /**
     * @brief Many soft dots, each its own size (blended; inside begin()/end()).
     * @param[in] points  where
     * @param[in] colors  one colour each
     * @param[in] radii   one radius each (m)
     * @param[in] count   how many
     * @param[in] light   they add their light instead of covering what is behind (sparks before a dark sky)
     */
    void drawSoftDots( const Vector3 *points, const Color *colors, const float *radii, int count, bool light = false );

    /**
     * @brief The lens for the next end(): depth of field round a distance (high and medium quality).
     * @param[in] focus     the sharp distance (m)
     * @param[in] aperture  0 everything sharp .. 1 strongly blurred away from the focus
     */
    void setLens( float focus, float aperture )
    {
        m_focus = focus;
        m_aperture = aperture;
    }

    /**
     * @brief The water's mirror for this frame: the scene drawn upside down about a water level into a texture the
     *        water reads (high quality only; call between shadowPass() and begin()).
     * @param[in] camera  the view
     * @param[in] light   the light
     * @param[in] time    seconds
     * @param[in] wind    as begin()
     * @param[in] level   the water's level (m)
     * @param[in] draw    draws what is mirrored (through draw(), drawInstanced()); the camera it gets is the mirrored one
     */
    void reflectionPass( const Camera3D &camera, const LightS &light, float time, Vector3 wind, float level,
                         const std::function<void( const Camera3D & )> &draw );

    /** @return the reflection pass is running */
    bool inReflection() const { return m_inReflection; }

    /** @return the painted detail textures are loaded (assets/textures) */
    bool hasDetail() const { return m_detail[0].id > 0; }

    /**
     * @brief Many soft streaks in one go (rain; blended, inside begin()/end()): each a camera-facing band from a to b.
     * @param[in] a      one end of each
     * @param[in] b      the other end
     * @param[in] count  how many
     * @param[in] width  metres
     * @param[in] color  colour and alpha (alpha fades towards a)
     */
    void drawStreaks( const Vector3 *a, const Vector3 *b, int count, float width, Color color );

    /** @return the view's frustum test for this frame: a sphere is at least partly in view (begin() sets it) */
    bool inView( Vector3 centre, float radius ) const;

    /**
     * @brief Whether a sphere is in a camera's view (the frustum without the far plane).
     * @param[in] camera  the view
     * @param[in] aspect  width / height
     * @param[in] centre  the sphere's middle
     * @param[in] radius  its radius
     * @return at least partly inside
     */
    static bool sphereInView( const Camera3D &camera, float aspect, Vector3 centre, float radius );

private:
    /**
     * @brief Draws many casters into the shadow map (with srep: each many times over, to measure the pass).
     * @param[in] mesh        the mesh
     * @param[in] material    the depth program's
     * @param[in] transforms  one per instance
     * @param[in] count       how many
     */
    void drawShadowed( const Mesh &mesh, const Material &material, const Matrix *transforms, int count );

    Shader   m_lit = {}, m_inst = {}, m_skin = {}, m_sky = {};
    Shader   m_depth = {}, m_depthInst = {}, m_depthSkin = {};
    Shader   m_foliage = {}, m_depthFoliage = {};   ///< the trees of leaf clusters (FoliageShaders.h)
    Material m_foliageMat = {}, m_depthFoliageMat = {};
    Texture2D m_leafTex = {};                       ///< the leaf texture (Foliage.h)
    Shader   m_bright = {}, m_blur = {}, m_composite = {};
    Material m_litMat = {}, m_instMat = {}, m_skyMat = {}, m_depthMat = {}, m_depthInstMat = {};
    Mesh     m_dome = {};
    std::vector<Shader> m_extra;   ///< the programs of addLitShader()
    Shader              m_ground = {}, m_blade = {}, m_plant = {};   ///< the grass's programs (GrassShaders.h)
    Material            m_groundMat = {};
    int                 m_grassMvp[2] = { -1, -1 },
                        m_grassAt[2] = { -1, -1 };   ///< where BLADES and PLANTS take the view and the instances
    bool                m_grassOn = false;           ///< setGrass(): GROUND is drawn with m_ground
    Vector2             m_gustAt = {};               ///< how far the gusts have drifted downwind (m)
    float               m_gustTime = -1.0f;          ///< ... when it was last moved on
    Vector2             m_gustDir = {};              ///< the way the fronts lie (kept while the wind only wavers)
    /** @brief A shared uniform (uniform()). */
    struct UniformS
    {
        std::vector<int> m_at;           ///< its place in every program
        float            m_value[4]{};   ///< what they hold
    };
    std::unordered_map<std::string_view, UniformS> m_uniforms;   ///< by name (literals, so the views stay good)
    int      m_litMode = -1, m_instMode = -1;
    Vector3  m_camPos = {};
    bool     m_ready = false;

    RenderTexture2D m_shadowMap = {};
    int             m_shadowRes = 2048;
    Matrix          m_lightVP{};
    bool            m_shadowsOn = true;
    bool            m_shadowValid = false;
    bool            m_inShadowPass = false;

    RenderTexture2D m_scene = {}, m_glowA = {}, m_glowB = {};
    int             m_rtW = 0, m_rtH = 0;
    bool            m_hdr = false;
    bool            m_postOn = true;
    bool            m_toTarget = false;
    LightPost       m_post;       ///< contact shadows, sun shafts, the sky with heaped clouds
    LightS          m_light;      ///< this frame's light, after the weather
    Vector3         m_fog = {};
    int             m_quality = 2;
    Texture2D       m_groundMask = {};
    float           m_mistBase = 0.0f;
    Texture2D       m_softLine = {}, m_softDot = {};

    /** @brief (Re)makes the shadow map. */
    void makeShadowMap( int size );
    /** @brief The render targets at the window's size. */
    void ensureTargets();
    /** @brief Bloom and tone curve onto the screen. */
    void composite();
    /** @brief Sets a uniform on the three lit programs. */
    void uniform( const char *name, const void *value, int type );
    /** @return the sky's material for this frame */
    const Material &skyMaterial() const { return m_light.m_rich > 0.0f && m_post.sky().shader.id > 0 ? m_post.sky() : m_skyMat; }
    /** @brief The frame's light, fog, sky and wind uniforms for a view from `eye`. */
    void frameUniforms( Vector3 eye, const LightS &light, float time, Vector3 wind );
    /** @brief Binds the frame's textures (shadow map, ground masks, details) to their slots, or unbinds them. */
    void bindTextures( bool on );

    float           m_focus = 50.0f, m_aperture = 0.0f;   ///< the lens (setLens)
    bool            m_depthTex = false;                   ///< the scene's depth is a texture (depth of field)
    RenderTexture2D m_reflect = {};                       ///< the water's mirror
    bool            m_reflectValid = false;               ///< drawn (or kept) for this frame
    bool            m_reflectHeld = false;                ///< the mirror's texture holds a picture that may be shown again
    int             m_reflectAge = 0;                     ///< frames since the mirror was drawn
    Camera3D        m_reflectCam = {};                    ///< the view it was drawn for
    bool            m_reflectAsked = false;               ///< reflectionPass() ran this frame
    unsigned        m_shadowSampler = 0;                  ///< the comparing, filtering sampler of the shadow map (slot 15)
    /** @return the shadow taps are filtered by the hardware */
    bool shadowHw() const { return m_shadowSampler != 0 && renderProfile().m_hwShadow; }
    bool            m_inReflection = false;
    float           m_reflectLevel = 0.0f;
    Texture2D       m_detail[2] = {};                     ///< ground_detail.png, nature_detail.png
    Camera3D        m_view = {};                          ///< this frame's camera (inView)
    Vector3         m_shadowFocus{};                      ///< where the shadow map was drawn last
    Vector3         m_shadowSun{};                        ///< ... for which sun
    float           m_shadowRadius = 0.0f;                ///< ... and size
    int             m_shadowAge = 99;                     ///< frames since it was drawn
    bool            m_shadowKept = false;                 ///< the last map still holds (begin() uses it)
};

}   // namespace evergreen
