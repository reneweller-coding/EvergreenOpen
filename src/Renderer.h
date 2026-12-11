/**
 * @file Renderer.h
 * @brief The shaders and the per-frame light: a sun with a shadow map, the sky, haze, an HDR frame with bloom, a
 *        tone curve and a warm grade (taken over from Cold Gold's renderer and made softer for the cosy look).
 * @author Rene Weller
 */
#pragma once

#include "Course.h"
#include "MathUtil.h"

#include <functional>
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
    GROUND = 8     ///< the hole's ground: masks from setGround(), baked tree shade (Scenery)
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
};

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

private:
    Shader   m_lit = {}, m_inst = {}, m_skin = {}, m_sky = {};
    Shader   m_depth = {}, m_depthInst = {}, m_depthSkin = {};
    Shader   m_bright = {}, m_blur = {}, m_composite = {};
    Material m_litMat = {}, m_instMat = {}, m_skyMat = {}, m_depthMat = {}, m_depthInstMat = {};
    Mesh     m_dome = {};
    std::vector<Shader> m_extra;   ///< the programs of addLitShader()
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
    Vector3         m_grade = { 1, 1, 1 };
    Vector3         m_fog = {};
    int             m_quality = 2;
    float           m_bloom = 1.0f;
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
};

}   // namespace evergreen
