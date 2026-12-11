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
    DECAL = 7      ///< a soft dark disc (blended)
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
};

/**
 * @param[in] mood  a course's mood
 * @return its light
 */
LightS lightFor( MoodE mood );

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
