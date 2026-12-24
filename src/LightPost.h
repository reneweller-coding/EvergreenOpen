/**
 * @file LightPost.h
 * @brief The light's extras: the moods of single courses, soft contact shadows, sun shafts, the sky with heaped clouds.
 *        All of it hangs on LightS::m_rich (which courses) and on RenderProfileS (which machines); the programs are in
 *        LightShaders.h, the composite (Shaders.h) puts the pictures made here over the scene.
 * @author Rene Weller
 */
#pragma once

#include "Course.h"

#include <raylib.h>

namespace evergreen
{

struct LightS;

/**
 * @brief A course's own mood: Lindenhain a golden green afternoon, Silbersee a clear silver morning (the other
 *        landscapes keep the light they have for now).
 * @param[in,out] light  its light so far (lightFor())
 * @param[in]     look   its look
 * @param[in]     mood   the time of day it is played at
 */
void lightMood( LightS &light, const CourseLookS &look, MoodE mood );

/**
 * @brief A uniform's place in a program, asked of the driver only once (a frame sets several hundred of them).
 * @param[in] shader  the program
 * @param[in] name    the uniform's name, a string literal (it is remembered by its address)
 * @return its location, -1 if the program has none
 */
int uniformAt( const Shader &shader, const char *name );

/** @brief Forgets the places: a program was made or freed, its number may belong to another one now. */
void uniformsForget();

/** @brief Makes the light's extra pictures; the renderer owns one. */
class LightPost
{
public:
    /** @brief Compiles the programs and bakes the clouds, each only if the profile asks for it (renderProfile()). */
    void init();
    /** @brief Frees all. */
    void shutdown();

    /**
     * @brief Draws the contact shadows and the sun shafts of a finished scene (outside of any texture mode).
     * @param[in] depth    the scene's depth
     * @param[in] camera   its view
     * @param[in] light    its light (after the weather)
     * @param[in] quality  2 high: all of it, 1 medium: no shafts
     */
    void render( const Texture2D &depth, const Camera3D &camera, const LightS &light, int quality );

    /** @return the contact shadows (r the light left, g one over the distance), id 0: none this frame */
    const Texture2D &contact() const { return m_contactOut; }
    /** @return the sun shafts (r their strength), id 0: none this frame */
    const Texture2D &shafts() const { return m_shaftOut; }
    /** @return the shafts' colour with their strength for this view */
    Vector3 shaftColor() const { return m_shaftColor; }
    /** @return the contact shadows' size in pixels */
    Vector2 contactSize() const
    {
        return { static_cast<float>( m_half.texture.width ), static_cast<float>( m_half.texture.height ) };
    }

    /** @return the sky with heaped clouds, shader id 0: not on this machine */
    const Material &sky() const { return m_sky; }

private:
    Shader          m_contact = {}, m_contactSoft = {}, m_shaft = {};
    Material        m_sky = {};   ///< the sky's program and the baked clouds
    Shader          m_distance = {};
    RenderTexture2D m_halfDistance = {};                ///< one over the distance
    RenderTexture2D m_halfRaw = {}, m_half = {};        ///< the contact shadows: raw, evened out
    RenderTexture2D m_quarterA = {}, m_quarterB = {};   ///< the shafts' two passes
    Texture2D       m_contactOut = {}, m_shaftOut = {};
    Vector3         m_shaftColor = {};

    /** @brief The targets at the scene's size. */
    void ensure( int w, int h );
    /** @brief Draws the clouds' noise into a texture that repeats. */
    void bakeClouds();
};

}   // namespace evergreen
