/**
 * @file Renderer.cpp
 * @brief Shaders, shadow map, post-processing.
 * @author Rene Weller
 */
#include "Renderer.h"
#include "GraphicsAuto.h"

#include "Bench.h"
#include "Config.h"
#include "Foliage.h"
#include "FoliageShaders.h"
#include "GrassShaders.h"
#include "Platform.h"
#include "Shaders.h"
#include "Weather.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>

namespace evergreen
{

namespace
{

/** @return a program in the desktop dialect (a GLES build passes GlslE::ES_300 here) */
Shader load( const char *vs, const char *fs )
{
    const GlslE       d = defaultGlsl();
    const std::string v = vs ? shaderSource( d, vs ) : std::string();
    const std::string f = shaderSource( d, fs );
    return LoadShaderFromMemory( vs ? v.c_str() : nullptr, f.c_str() );
}

/** @return a render target, in half floats where the driver has them (depth as a texture when asked: the depth of field) */
RenderTexture2D loadTarget( int w, int h, bool depth, bool hdr, bool depthTexture = false )
{
    RenderTexture2D t = {};
    t.id = rlLoadFramebuffer();
    if ( t.id == 0 ) return t;
    rlEnableFramebuffer( t.id );
    const int format = hdr ? PIXELFORMAT_UNCOMPRESSED_R16G16B16A16 : PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    t.texture.id = rlLoadTexture( nullptr, w, h, format, 1 );
    t.texture.width = w;
    t.texture.height = h;
    t.texture.format = format;
    t.texture.mipmaps = 1;
    rlFramebufferAttach( t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0 );
    if ( depth )
    {
        t.depth.id = rlLoadTextureDepth( w, h, !depthTexture );
        t.depth.width = w;
        t.depth.height = h;
        t.depth.format = 19;
        t.depth.mipmaps = 1;
        rlFramebufferAttach( t.id, t.depth.id, RL_ATTACHMENT_DEPTH, depthTexture ? RL_ATTACHMENT_TEXTURE2D : RL_ATTACHMENT_RENDERBUFFER, 0 );
    }
    const bool ok = t.texture.id > 0 && rlFramebufferComplete( t.id );
    rlDisableFramebuffer();
    if ( !ok )
    {
        if ( t.texture.id > 0 ) rlUnloadTexture( t.texture.id );
        if ( depthTexture && t.depth.id > 0 ) rlUnloadTexture( t.depth.id );
        rlUnloadFramebuffer( t.id );
        return {};
    }
    return t;
}

/** @return a colour as 0..1 */
Vector3 rgb( Color c )
{
    return { c.r / 255.0f, c.g / 255.0f, c.b / 255.0f };
}

RenderProfileS g_profile;   ///< renderProfile()

// GL 3.3 / GLES 3.0 sampler objects (raylib has no wrapper): the shadow map read through a comparing, filtering sampler.
using GenSamplersF = void ( * )( int, unsigned * );
using DeleteSamplersF = void ( * )( int, const unsigned * );
using BindSamplerF = void ( * )( unsigned, unsigned );
using SamplerParameteriF = void ( * )( unsigned, unsigned, int );
GenSamplersF       g_glGenSamplers = nullptr;
DeleteSamplersF    g_glDeleteSamplers = nullptr;
BindSamplerF       g_glBindSampler = nullptr;
SamplerParameteriF g_glSamplerParameteri = nullptr;

/** @brief Applies EVERGREEN_RP ("shadow=2048,rdiv=4,revery=2,lod=0.7,tuft=0.8,dens=0.7,hw=1,tex=256,fps=30,scale=0.8"; "leaf=0,ao=0,shafts=0,mood=0" the look of 0.7; "mesh=0" draws no scene). */
void overrideProfile( RenderProfileS &p )
{
    std::string s = debugSwitch( "rp" );   // EVERGREEN_RP, on Android the property debug.ev.rp
    if ( s.empty() ) return;
    size_t      at = 0;
    while ( at < s.size() )
    {
        size_t            end = s.find( ',', at );
        const std::string item = s.substr( at, end == std::string::npos ? std::string::npos : end - at );
        at = end == std::string::npos ? s.size() : end + 1;
        const size_t eq = item.find( '=' );
        if ( eq == std::string::npos ) continue;
        const std::string key = item.substr( 0, eq );
        const float       v = static_cast<float>( std::atof( item.c_str() + eq + 1 ) );
        if ( key == "shadow" ) p.m_shadowRes = std::clamp( static_cast<int>( v ), 256, 8192 );
        else if ( key == "rdiv" ) p.m_reflectDiv = std::clamp( static_cast<int>( v ), 1, 8 );
        else if ( key == "revery" ) p.m_reflectEvery = std::clamp( static_cast<int>( v ), 1, 4 );
        else if ( key == "lod" ) p.m_lod = std::clamp( v, 0.2f, 2.0f );
        else if ( key == "tuft" ) p.m_tuftReach = std::clamp( v, 0.0f, 2.0f );
        else if ( key == "dens" ) p.m_tuftDensity = std::clamp( v, 0.0f, 1.0f );
        else if ( key == "grass" )
            p.m_grass = std::clamp( v, 0.0f, 1.0f );
        else if ( key == "greach" )
            p.m_grassReach = std::clamp( v, 0.1f, 2.0f );
        else if ( key == "hw" ) p.m_hwShadow = v > 0.5f;
        else if ( key == "leaf" ) p.m_leaves = std::clamp( v, 0.0f, 1.0f );
        else if ( key == "ltex" ) p.m_leafTex = std::clamp( static_cast<int>( v ), 256, 2048 );
        else if ( key == "ao" ) p.m_contact = std::clamp( v, 0.0f, 2.0f );
        else if ( key == "shafts" ) p.m_shafts = std::clamp( v, 0.0f, 3.0f );
        else if ( key == "mood" ) p.m_moods = v > 0.5f;
        else if ( key == "srep" ) p.m_shadowRepeat = std::clamp( static_cast<int>( v ), 1, 200 );
        else if ( key == "mesh" ) p.m_meshes = v > 0.5f;
        else if ( key == "tex" ) p.m_textureMax = std::clamp( static_cast<int>( v ), 64, 8192 );
        else if ( key == "fps" ) p.m_fps = std::clamp( static_cast<int>( v ), 0, 240 );
        else if ( key == "crowd" ) p.m_crowd = std::clamp( v, 0.0f, 1.0f );
        else if ( key == "scale" ) p.m_renderScale = std::clamp( v, 0.25f, 1.0f );
    }
    p.m_name = "custom";
}

/** @return the name holds one of the words (case as the drivers write them) */
bool named( const std::string &name, std::initializer_list<const char *> words )
{
    for ( const char *w : words )
        if ( name.find( w ) != std::string::npos ) return true;
    return false;
}

}   // namespace

const RenderProfileS &renderProfile()
{
    return g_profile;
}

RenderProfileS pickRenderProfile( const char *glRenderer )
{
    RenderProfileS    p;
    const std::string gpu = glRenderer ? glRenderer : "";
    if ( runningOnSteamDeck() )
    {
        // The Deck (RDNA 2, 8 CUs, 1280x800): high keeps its look but spends less where it hardly shows: the shadow map
        // at 2048 (the screen has few pixels for its detail), the water's mirror at a quarter of the frame's size and
        // drawn every second frame (ripples blur it anyway), the far versions of the trees a little sooner, the grass
        // tufts not quite as far and not quite as dense.
        p.m_name = "deck";
        p.m_shadowRes = 2048;
        p.m_reflectDiv = 4;
        p.m_reflectEvery = 2;
        p.m_lod = 0.75f;
        p.m_tuftReach = 0.8f;
        p.m_tuftDensity = 0.75f;
        p.m_grass = 0.7f;
        p.m_grassReach = 0.8f;
    }
    else if ( !onAndroid() && integratedGpu( gpu ) )
    {
        // A GPU built into the processor: the Deck's savings, whatever the level.
        p.m_name = "integrated";
        p.m_shadowRes = 2048;
        p.m_reflectDiv = 4;
        p.m_reflectEvery = 2;
        p.m_lod = 0.75f;
        p.m_tuftReach = 0.8f;
        p.m_tuftDensity = 0.75f;
        p.m_grass = 0.6f;
        p.m_grassReach = 0.75f;
    }
    else if ( onAndroid() )
    {
        // Phones by their memory and their GPU's class: a weak or small one gets small textures and shadow map, a
        // cheap mirror, near far versions, few tufts and 30 frames a second (the settings' 30/60 row overrides it).
        const int  mb = deviceMemoryMb();
        p.m_grass = 0.0f;    // no blades: the ground and the tufts alone, as dear as before
        // The plain crowns, no contact shadows, no shafts: a phone's frame costs what it did in 0.7 (the courses' moods cost
        // nothing). To try the leafy crowns on a strong one: EVERGREEN_RP=leaf=1 (their texture at half the size).
        p.m_leaves = 0.0f;
        p.m_leafTex = 512;
        p.m_contact = 0.0f;
        p.m_shafts = 0.0f;
        const bool strongGpu = named( gpu, { "Adreno (TM) 7", "Adreno (TM) 8", "Immortalis", "Xclipse", "Mali-G710", "Mali-G715", "Mali-G720",
                                             "Mali-G610", "Mali-G615", "Mali-G78", "Mali-G77" } );
        const bool weakGpu = named( gpu, { "Adreno (TM) 5", "Adreno (TM) 4", "Mali-G5", "Mali-G3", "Mali-T", "PowerVR", "SwiftShader", "llvmpipe" } );
        if ( weakGpu || ( mb > 0 && mb < 3500 ) )
        {
            p.m_name = "phone-low";
            p.m_shadowRes = 1024;
            p.m_reflectDiv = 4;
            p.m_reflectEvery = 2;
            p.m_lod = 0.5f;
            p.m_tuftReach = 0.5f;
            p.m_tuftDensity = 0.4f;
            p.m_textureMax = 256;
            p.m_fps = 30;
            p.m_renderScale = 0.67f;
            p.m_crowd = 0.0f;
        }
        else if ( strongGpu && ( mb == 0 || mb >= 7000 ) )
        {
            p.m_name = "phone-high";
            p.m_shadowRes = 2048;
            p.m_reflectDiv = 4;
            p.m_reflectEvery = 2;
            p.m_lod = 0.75f;
            p.m_tuftReach = 0.8f;
            p.m_tuftDensity = 0.75f;
            p.m_fps = 60;
            p.m_crowd = 0.75f;
        }
        else
        {
            p.m_name = "phone-mid";
            p.m_shadowRes = 2048;
            p.m_reflectDiv = 4;
            p.m_reflectEvery = 2;
            p.m_lod = 0.6f;
            p.m_tuftReach = 0.6f;
            p.m_tuftDensity = 0.55f;
            p.m_textureMax = 512;
            p.m_fps = 30;
            p.m_renderScale = 0.8f;
            p.m_crowd = 0.5f;
        }
    }
    overrideProfile( p );
    return p;
}

LightS lightFor( MoodE mood )
{
    LightS l;
    switch ( mood )
    {
    case MoodE::MORNING:
        l.m_sunDir = { 0.6f, 0.30f, 0.6f };
        l.m_sunColor = { 1.08f, 0.96f, 0.84f };
        l.m_skyAmbient = { 0.44f, 0.52f, 0.66f };
        l.m_fogColor = { 0.82f, 0.86f, 0.90f };
        l.m_fogDensity = 0.0018f;
        l.m_horizon = { 0.90f, 0.88f, 0.84f };
        l.m_zenith = { 0.36f, 0.56f, 0.86f };
        l.m_mist = 0.55f;
        l.m_grade = { 1.0f, 1.0f, 1.0f };
        break;
    case MoodE::MIDDAY:
        l.m_sunDir = { -0.25f, 0.85f, 0.45f };
        l.m_sunColor = { 1.0f, 0.97f, 0.9f };
        l.m_skyAmbient = { 0.40f, 0.47f, 0.58f };
        l.m_grade = { 1.0f, 1.0f, 0.98f };
        break;
    case MoodE::EVENING:
        // Low and golden, but still light enough to read the ground: a strong warm sun and a fuller sky light.
        l.m_sunDir = { -0.55f, 0.22f, 0.82f };
        l.m_sunColor = { 1.45f, 1.0f, 0.68f };
        l.m_skyAmbient = { 0.54f, 0.52f, 0.66f };
        l.m_groundAmbient = { 0.36f, 0.32f, 0.22f };
        l.m_fogColor = { 0.90f, 0.72f, 0.62f };
        l.m_horizon = { 1.0f, 0.70f, 0.52f };
        l.m_zenith = { 0.26f, 0.36f, 0.66f };
        l.m_grade = { 1.06f, 0.98f, 0.9f };
        l.m_clouds = 0.4f;
        l.m_mist = 0.2f;
        l.m_bloom = 1.3f;
        break;
    default:   // the golden afternoon
        l.m_sunDir = { -0.50f, 0.42f, 0.75f };
        l.m_sunColor = { 1.20f, 1.0f, 0.76f };
        l.m_skyAmbient = { 0.44f, 0.52f, 0.66f };
        l.m_groundAmbient = { 0.30f, 0.29f, 0.19f };
        l.m_fogColor = { 0.84f, 0.84f, 0.80f };
        l.m_horizon = { 0.94f, 0.88f, 0.78f };
        l.m_zenith = { 0.30f, 0.52f, 0.86f };
        l.m_clouds = 0.35f;
        l.m_mist = 0.12f;
        break;
    }
    return l;
}

namespace
{

/** @return a colour times a tint */
Vector3 tinted( Vector3 c, Color t )
{
    return { c.x * t.r / 255.0f, c.y * t.g / 255.0f, c.z * t.b / 255.0f };
}

/** @return a mix of two colours */
Vector3 mix3( Vector3 a, Vector3 b, float t )
{
    return { lerpf( a.x, b.x, t ), lerpf( a.y, b.y, t ), lerpf( a.z, b.z, t ) };
}

}   // namespace

LightS lightFor( MoodE mood, const CourseLookS &look )
{
    LightS l = lightFor( mood );
    switch ( look.m_theme )
    {
    case ThemeE::LAKES:
        // Cool, clear morning light over the water; a silvery haze.
        l.m_sunColor = mix3( l.m_sunColor, { 1.06f, 1.0f, 0.92f }, 0.5f );
        l.m_skyAmbient = mix3( l.m_skyAmbient, { 0.46f, 0.55f, 0.70f }, 0.5f );
        l.m_fogColor = mix3( l.m_fogColor, { 0.80f, 0.86f, 0.90f }, 0.6f );
        l.m_horizon = mix3( l.m_horizon, { 0.88f, 0.90f, 0.90f }, 0.5f );
        l.m_grade = { 0.99f, 1.0f, 1.02f };
        break;
    case ThemeE::LINKS:
        // A wide sky, wind-driven clouds, a clear view to the sea's horizon.
        l.m_clouds = std::max( l.m_clouds, 0.45f );
        l.m_cloudSpeed = 3.0f;
        l.m_cloudShadow = 0.35f;
        l.m_wind = 0.6f;
        l.m_fogDensity *= 0.45f;
        l.m_fogColor = mix3( l.m_fogColor, { 0.80f, 0.86f, 0.90f }, 0.6f );
        l.m_horizon = mix3( l.m_horizon, { 0.86f, 0.90f, 0.92f }, 0.5f );
        l.m_zenith = mix3( l.m_zenith, { 0.26f, 0.50f, 0.84f }, 0.5f );
        l.m_mist *= 0.3f;
        break;
    case ThemeE::AUTUMN:
        // A low warm sun, golden haze in the valleys.
        l.m_sunColor = mix3( l.m_sunColor, { 1.32f, 0.98f, 0.66f }, 0.6f );
        l.m_fogColor = mix3( l.m_fogColor, { 0.90f, 0.82f, 0.68f }, 0.6f );
        l.m_horizon = mix3( l.m_horizon, { 0.98f, 0.86f, 0.70f }, 0.5f );
        l.m_fogDensity *= 1.25f;
        l.m_grade = { 1.05f, 1.0f, 0.92f };
        l.m_bloom = std::max( l.m_bloom, 1.15f );
        break;
    case ThemeE::ALPINE:
        // Crisp mountain air: little haze, a deep blue sky, a bright sun.
        l.m_fogDensity *= 0.42f;
        l.m_fogColor = mix3( l.m_fogColor, { 0.76f, 0.84f, 0.94f }, 0.6f );
        l.m_zenith = mix3( l.m_zenith, { 0.18f, 0.42f, 0.86f }, 0.6f );
        l.m_horizon = mix3( l.m_horizon, { 0.80f, 0.88f, 0.96f }, 0.6f );
        l.m_sunColor = l.m_sunColor * 1.05f;
        l.m_clouds = std::min( l.m_clouds, 0.3f );
        l.m_grade = { 1.0f, 1.0f, 1.0f };
        break;
    case ThemeE::ORCHARD:
        // Soft spring morning: pastel sky, gentle light.
        l.m_sunColor = mix3( l.m_sunColor, { 1.12f, 1.02f, 0.88f }, 0.5f );
        l.m_skyAmbient = mix3( l.m_skyAmbient, { 0.50f, 0.54f, 0.66f }, 0.5f );
        l.m_horizon = mix3( l.m_horizon, { 0.96f, 0.90f, 0.88f }, 0.5f );
        l.m_fogColor = mix3( l.m_fogColor, { 0.88f, 0.86f, 0.86f }, 0.5f );
        l.m_grade = { 1.02f, 1.0f, 0.99f };
        break;
    case ThemeE::HEATH:
        // Open heathland in late summer: a wide clear sky, a fresh breeze driving fair clouds and their shadows over
        // the heather, a soft warm sun, little haze.
        l.m_sunColor = mix3( l.m_sunColor, { 1.16f, 1.0f, 0.82f }, 0.5f );
        l.m_skyAmbient = mix3( l.m_skyAmbient, { 0.46f, 0.52f, 0.68f }, 0.5f );
        l.m_clouds = std::max( l.m_clouds, 0.4f );
        l.m_cloudSpeed = 2.2f;
        l.m_cloudShadow = 0.3f;
        l.m_wind = std::max( l.m_wind, 0.4f );
        l.m_fogDensity *= 0.7f;
        l.m_fogColor = mix3( l.m_fogColor, { 0.84f, 0.84f, 0.88f }, 0.5f );
        l.m_horizon = mix3( l.m_horizon, { 0.92f, 0.88f, 0.86f }, 0.5f );
        l.m_zenith = mix3( l.m_zenith, { 0.28f, 0.50f, 0.86f }, 0.5f );
        l.m_grade = { 1.02f, 1.0f, 0.99f };
        break;
    case ThemeE::VINEYARD:
        // A warm late afternoon over the river valley: a golden sun, a soft warm haze over the water, cosy grade.
        l.m_sunColor = mix3( l.m_sunColor, { 1.28f, 1.0f, 0.74f }, 0.4f );
        l.m_fogColor = mix3( l.m_fogColor, { 0.90f, 0.86f, 0.78f }, 0.45f );
        l.m_horizon = mix3( l.m_horizon, { 1.0f, 0.87f, 0.70f }, 0.5f );
        l.m_zenith = mix3( l.m_zenith, { 0.30f, 0.50f, 0.84f }, 0.4f );
        l.m_fogDensity *= 1.1f;
        l.m_clouds = std::min( l.m_clouds, 0.3f );
        l.m_grade = { 1.05f, 1.0f, 0.93f };
        l.m_bloom = std::max( l.m_bloom, 1.15f );
        break;
    default: break;
    }
    // The sun's height: 0.5 keeps the mood's elevation.
    if ( look.m_sunHeight >= 0.0f )
    {
        const Vector3 d = Vector3Normalize( l.m_sunDir );
        const float   elev = std::asin( clampf( d.y, -1.0f, 1.0f ) );
        const float   e = clampf( elev * ( 0.5f + look.m_sunHeight ), 10.0f * DegToRad, 70.0f * DegToRad );
        const Vector2 h = Vector2Normalize( { d.x, d.z } );
        l.m_sunDir = { h.x * std::cos( e ), std::sin( e ), h.y * std::cos( e ) };
    }
    {
        // A low sun leaves much of the ground in shade: more sky light then, so the shade stays readable.
        const float k = clampf( ( 0.42f - Vector3Normalize( l.m_sunDir ).y ) / 0.3f, 0.0f, 1.0f );
        l.m_skyAmbient = l.m_skyAmbient * ( 1.0f + 0.85f * k );
        l.m_groundAmbient = l.m_groundAmbient * ( 1.0f + 0.6f * k );
    }
    if ( look.m_theme == ThemeE::AUTUMN )
    {
        // Under the trees the low sun leaves the fairways in long shade: a warm, fuller sky and ground light keeps them
        // readable and cosy (the sun still throws its long golden shadows).
        l.m_skyAmbient = { l.m_skyAmbient.x * 1.6f, l.m_skyAmbient.y * 1.4f, l.m_skyAmbient.z * 1.12f };
        l.m_groundAmbient = { l.m_groundAmbient.x * 2.0f, l.m_groundAmbient.y * 1.7f, l.m_groundAmbient.z * 1.3f };
        // The golfers and the animals stand in the sun's full light: for them the lift is taken back, or faces and shirts
        // wash out to white in the warm evening light.
        l.m_figureSky = { 1.0f / 1.6f, 1.0f / 1.4f, 1.0f / 1.12f };
        l.m_figureGround = { 1.0f / 2.0f, 1.0f / 1.7f, 1.0f / 1.3f };
    }
    lightMood( l, look, mood );
    l.m_zenith = tinted( l.m_zenith, look.m_skyTint );
    l.m_horizon = tinted( l.m_horizon, look.m_skyTint );
    l.m_fogColor = mix3( l.m_fogColor, tinted( l.m_fogColor, look.m_skyTint ), 0.5f );
    l.m_mist = std::max( l.m_mist, look.m_mist );
    return l;
}

void Renderer::setGroundLook( const GroundLookS &g )
{
    const Vector4 theme = { g.m_theme, g.m_flowers, g.m_litter, g.m_heather };
    const Vector4 water = { g.m_water.x, g.m_water.y, g.m_water.z, g.m_calm };
    uniform( "fairCol", &g.m_fairway, SHADER_UNIFORM_VEC3 );
    uniform( "greenCol", &g.m_green, SHADER_UNIFORM_VEC3 );
    uniform( "groundTheme", &theme, SHADER_UNIFORM_VEC4 );
    uniform( "waterLook", &water, SHADER_UNIFORM_VEC4 );
    uniform( "backFog", &g.m_backFog, SHADER_UNIFORM_FLOAT );
    const Vector4 season = { g.m_snow, g.m_frost, g.m_ice, g.m_fresh };
    uniform( "seasonLook", &season, SHADER_UNIFORM_VEC4 );
    uniform( "lawnSnow", &g.m_lawnSnow, SHADER_UNIFORM_FLOAT );
    const Vector4 land = { g.m_bloom, g.m_russet, g.m_sandy, g.m_flow };
    uniform( "landLook", &land, SHADER_UNIFORM_VEC4 );
    uniform( "flowDir", &g.m_flowDir, SHADER_UNIFORM_VEC2 );
}

void Renderer::setWaterHint( float strength )
{
    uniform( "waterHint", &strength, SHADER_UNIFORM_FLOAT );
}

void Renderer::init()
{
    g_profile = pickRenderProfile( glRendererName() );
    TraceLog( LOG_INFO, "RENDER: profile %s (shadow %d, mirror 1/%d every %d, lod %.2f, tufts %.2f/%.2f) on %s", g_profile.m_name,
              g_profile.m_shadowRes, g_profile.m_reflectDiv, g_profile.m_reflectEvery, g_profile.m_lod, g_profile.m_tuftReach,
              g_profile.m_tuftDensity, glRendererName() );
    m_lit = load( LitVs, LitFs );
    m_inst = load( InstVs, LitFs );
    m_skin = load( SkinVs, LitFs );
    m_sky = load( SkyVs, SkyFs );
    m_inst.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib( m_inst, "instanceTransform" );
    m_ground = load( LitVs, groundSource( LitFs ).c_str() );
    m_blade = load( grassVertexSource( GrassBladeVs ).c_str(), GrassFs );
    m_plant = load( grassVertexSource( GrassPlantVs ).c_str(), GrassFs );
    m_grassMvp[0] = GetShaderLocation( m_blade, "mvp" ), m_grassMvp[1] = GetShaderLocation( m_plant, "mvp" );
    m_grassAt[0] = GetShaderLocationAttrib( m_blade, "grassTile" ),
    m_grassAt[1] = GetShaderLocationAttrib( m_plant, "instanceTransform" );
    m_groundMat = LoadMaterialDefault();
    m_groundMat.shader = m_ground;
    for ( Shader *s : { &m_skin } )
    {
        s->locs[SHADER_LOC_BONE_MATRICES] = uniformAt( *s, "boneMatrices" );
        s->locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( *s, "vertexBoneIds" );
        s->locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( *s, "vertexBoneWeights" );
    }
    m_litMode = uniformAt( m_lit, "mode" );
    m_instMode = uniformAt( m_inst, "mode" );
    const int body = static_cast<int>( LitModeE::BODY );
    SetShaderValue( m_skin, uniformAt( m_skin, "mode" ), &body, SHADER_UNIFORM_INT );
    m_litMat = LoadMaterialDefault();
    m_litMat.shader = m_lit;
    m_instMat = LoadMaterialDefault();
    m_instMat.shader = m_inst;
    m_skyMat = LoadMaterialDefault();
    m_skyMat.shader = m_sky;
    m_dome = GenMeshSphere( 1.0f, 24, 32 );

    m_depth = load( LitVs, DepthFs );
    m_depthInst = load( InstVs, DepthFs );
    m_depthInst.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib( m_depthInst, "instanceTransform" );
    m_depthSkin = load( SkinVs, DepthFs );
    m_depthSkin.locs[SHADER_LOC_BONE_MATRICES] = uniformAt( m_depthSkin, "boneMatrices" );
    m_depthSkin.locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( m_depthSkin, "vertexBoneIds" );
    m_depthSkin.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( m_depthSkin, "vertexBoneWeights" );
    m_depthMat = LoadMaterialDefault();
    m_depthMat.shader = m_depth;
    m_depthInstMat = LoadMaterialDefault();
    m_depthInstMat.shader = m_depthInst;
    if ( g_profile.m_leaves > 0.0f )
    {
        // The trees of leaf clusters: their programs and the leaf texture.
        m_leafTex = makeLeafTexture( g_profile.m_leafTex );
        m_foliage = load( FoliageVs, FoliageFs );
        m_depthFoliage = load( FoliageDepthVs, FoliageDepthFs );
        for ( auto [s, m] : { std::pair{ &m_foliage, &m_foliageMat }, std::pair{ &m_depthFoliage, &m_depthFoliageMat } } )
        {
            s->locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib( *s, "instanceTransform" );
            *m = LoadMaterialDefault();
            m->shader = *s;
            m->maps[MATERIAL_MAP_DIFFUSE].texture = m_leafTex;
        }
    }
    makeShadowMap( m_shadowRes );
    const int slot = 10, cmpSlot = 15;
    {
        const int gridSlot = 7, toneSlot = 8, fieldSlot = 9;
        uniform( "grassGrid", &gridSlot, SHADER_UNIFORM_INT );
        uniform( "grassTone", &toneSlot, SHADER_UNIFORM_INT );
        uniform( "grassField", &fieldSlot, SHADER_UNIFORM_INT );
    }
    uniform( "shadowMap", &slot, SHADER_UNIFORM_INT );
    uniform( "shadowCmp", &cmpSlot, SHADER_UNIFORM_INT );   // set always: two sampler types on one unit would fail to draw
    {
        g_glGenSamplers = reinterpret_cast<GenSamplersF>( glFunction( "glGenSamplers" ) );
        g_glDeleteSamplers = reinterpret_cast<DeleteSamplersF>( glFunction( "glDeleteSamplers" ) );
        g_glBindSampler = reinterpret_cast<BindSamplerF>( glFunction( "glBindSampler" ) );
        g_glSamplerParameteri = reinterpret_cast<SamplerParameteriF>( glFunction( "glSamplerParameteri" ) );
        if ( g_glGenSamplers && g_glDeleteSamplers && g_glBindSampler && g_glSamplerParameteri )
        {
            g_glGenSamplers( 1, &m_shadowSampler );
            g_glSamplerParameteri( m_shadowSampler, 0x884C /* COMPARE_MODE */, 0x884E /* COMPARE_REF_TO_TEXTURE */ );
            g_glSamplerParameteri( m_shadowSampler, 0x884D /* COMPARE_FUNC */, 0x0203 /* LEQUAL: lit */ );
            g_glSamplerParameteri( m_shadowSampler, 0x2801 /* MIN_FILTER */, 0x2601 /* LINEAR */ );
            g_glSamplerParameteri( m_shadowSampler, 0x2800 /* MAG_FILTER */, 0x2601 );
            g_glSamplerParameteri( m_shadowSampler, 0x2802 /* WRAP_S */, 0x812F /* CLAMP_TO_EDGE */ );
            g_glSamplerParameteri( m_shadowSampler, 0x2803 /* WRAP_T */, 0x812F );
        }
        TraceLog( LOG_INFO, "RENDER: shadow sampler %u", m_shadowSampler );
    }
    const float off = 0.0f;
    uniform( "shadowOn", &off, SHADER_UNIFORM_FLOAT );
    setOutfit( { 70, 130, 200, 255 }, { 230, 225, 210, 255 }, { 245, 245, 245, 255 }, { 224, 178, 140, 255 } );
    setGroundLook( GroundLookS{} );

    {
        // Soft profiles for ribbons and dots.
        Image line = GenImageColor( 64, 4, WHITE ), dot = GenImageColor( 64, 64, WHITE );
        for ( int x = 0; x < 64; ++x )
        {
            const float d = std::fabs( ( x + 0.5f ) / 32.0f - 1.0f );
            const unsigned char a = static_cast<unsigned char>( 255.0f * clampf( 1.0f - smooth01( ( d - 0.35f ) / 0.65f ), 0.0f, 1.0f ) );
            for ( int y = 0; y < 4; ++y ) ImageDrawPixel( &line, x, y, { 255, 255, 255, a } );
            for ( int y = 0; y < 64; ++y )
            {
                const float r = std::sqrt( d * d + std::pow( ( y + 0.5f ) / 32.0f - 1.0f, 2.0f ) );
                ImageDrawPixel( &dot, x, y, { 255, 255, 255, static_cast<unsigned char>( 255.0f * clampf( 1.0f - smooth01( ( r - 0.45f ) / 0.55f ), 0.0f, 1.0f ) ) } );
            }
        }
        m_softLine = LoadTextureFromImage( line );
        m_softDot = LoadTextureFromImage( dot );
        SetTextureFilter( m_softLine, TEXTURE_FILTER_BILINEAR );
        SetTextureFilter( m_softDot, TEXTURE_FILTER_BILINEAR );
        UnloadImage( line );
        UnloadImage( dot );
        const int gslot = 11;
        uniform( "groundMask", &gslot, SHADER_UNIFORM_INT );
    }
    {
        // The painted detail (tools/make_textures.py): brush texture for the turf, the meadows, the sand, the rocks,
        // the leaves and the water. Missing files: the procedural look alone.
        const char *names[2] = { "ground_detail.png", "nature_detail.png" };
        for ( int k = 0; k < 2; ++k )
        {
            const std::string path = assetsDir() + "/textures/" + names[k];
            const char       *noPaint = std::getenv( "EVERGREEN_NO_PAINT" );   // to compare with the procedural look alone
            if ( ( noPaint && *noPaint && *noPaint != '0' ) || !FileExists( path.c_str() ) ) continue;
            Image img = LoadImage( path.c_str() );
            if ( img.data == nullptr ) continue;
            while ( img.width > g_profile.m_textureMax || img.height > g_profile.m_textureMax )   // phones with little memory
                ImageResize( &img, std::max( 1, img.width / 2 ), std::max( 1, img.height / 2 ) );
            m_detail[k] = LoadTextureFromImage( img );
            UnloadImage( img );
            GenTextureMipmaps( &m_detail[k] );
            SetTextureFilter( m_detail[k], TEXTURE_FILTER_TRILINEAR );
            SetTextureWrap( m_detail[k], TEXTURE_WRAP_REPEAT );
        }
        const int rslot = 12, dslot = 13, nslot = 14;
        uniform( "reflectTex", &rslot, SHADER_UNIFORM_INT );
        uniform( "detailTex", &dslot, SHADER_UNIFORM_INT );
        uniform( "natureTex", &nslot, SHADER_UNIFORM_INT );
    }
    m_post.init();
    uniformsForget();
    m_bright = load( nullptr, BrightFs );
    m_blur = load( nullptr, BlurFs );
    m_composite = load( nullptr, CompositeFs );
    m_ready = true;
}

void Renderer::makeShadowMap( int size )
{
    if ( m_shadowMap.id > 0 )
    {
        rlUnloadTexture( m_shadowMap.depth.id );
        rlUnloadFramebuffer( m_shadowMap.id );
        m_shadowMap = {};
    }
    m_shadowRes = size;
    m_shadowKept = false;
    m_shadowMap.id = rlLoadFramebuffer();
    m_shadowMap.texture.width = m_shadowMap.texture.height = size;
    bool ok = m_shadowMap.id > 0;
    if ( ok )
    {
        rlEnableFramebuffer( m_shadowMap.id );
        m_shadowMap.depth.id = rlLoadTextureDepth( size, size, false );
        m_shadowMap.depth.width = m_shadowMap.depth.height = size;
        m_shadowMap.depth.format = 19;
        m_shadowMap.depth.mipmaps = 1;
        rlFramebufferAttach( m_shadowMap.id, m_shadowMap.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0 );
        ok = rlFramebufferComplete( m_shadowMap.id );
        rlDisableFramebuffer();
    }
    if ( !ok ) m_shadowMap.depth.id = 0;
    const float texel = 1.0f / static_cast<float>( size );
    uniform( "shadowTexel", &texel, SHADER_UNIFORM_FLOAT );
}

void Renderer::setQuality( int level )
{
    const int size = level >= 2 ? g_profile.m_shadowRes : std::min( 2048, g_profile.m_shadowRes );
    if ( level > 0 && size != m_shadowRes ) makeShadowMap( size );
    m_shadowsOn = level > 0 && m_shadowMap.depth.id > 0;
    m_quality = std::clamp( level, 0, 2 );
    m_shadowKept = false;
    const float detail = static_cast<float>( m_quality );
    uniform( "detail", &detail, SHADER_UNIFORM_FLOAT );
    const float painted = m_detail[0].id > 0 && m_detail[1].id > 0 ? 1.0f : 0.0f;
    uniform( "texDetail", &painted, SHADER_UNIFORM_FLOAT );
}

void Renderer::setGround( const Texture2D &mask, Vector2 origin, float cell, Vector2 greenCentre, Vector2 stripeDir, float lowest )
{
    m_groundMask = mask;
    const float   w = static_cast<float>( std::max( mask.width, 1 ) ), h = static_cast<float>( std::max( mask.height, 1 ) );
    // uv = ( p - origin + cell / 2 ) / ( cell * size ): written as ( p - rect.xy ) * rect.zw.
    const Vector4 rect = { origin.x - cell * 0.5f, origin.y - cell * 0.5f, 1.0f / ( cell * w ), 1.0f / ( cell * h ) };
    const Vector4 green = { greenCentre.x, greenCentre.y, stripeDir.x, stripeDir.y };
    uniform( "groundRect", &rect, SHADER_UNIFORM_VEC4 );
    uniform( "greenFrame", &green, SHADER_UNIFORM_VEC4 );
    m_mistBase = lowest;
    if ( mask.id > 0 )
    {
        rlActiveTextureSlot( 11 );
        rlEnableTexture( mask.id );
        rlActiveTextureSlot( 0 );
    }
}

void Renderer::ensureTargets()
{
    // Low and medium, and phones, may draw the 3D scene smaller than the screen (the composite scales it up; the HUD stays
    // sharp): the ground's pixels are the dearest of all.
    const float s = sceneScale( m_quality, GetRenderHeight(), g_profile.m_renderScale );
    const int   w = std::max( static_cast<int>( GetRenderWidth() * s ), 16 ), h = std::max( static_cast<int>( GetRenderHeight() * s ), 16 );
    if ( w == m_rtW && h == m_rtH && m_scene.id > 0 ) return;
    for ( RenderTexture2D *t : { &m_glowA, &m_glowB } )
        if ( t->id > 0 ) UnloadRenderTexture( *t );
    if ( m_scene.id > 0 )
    {
        if ( m_depthTex ) rlUnloadTexture( m_scene.depth.id ), m_scene.depth.id = 0;
        UnloadRenderTexture( m_scene );
    }
    if ( m_reflect.id > 0 ) UnloadRenderTexture( m_reflect );
    m_reflect = {};
    m_reflectHeld = false;
    // The depth as a texture where the driver allows it (the depth of field reads it), else a renderbuffer.
    m_scene = loadTarget( w, h, true, true, true );
    m_depthTex = m_scene.id > 0;
    if ( !m_depthTex ) m_scene = loadTarget( w, h, true, true );
    m_hdr = m_scene.id > 0;
    if ( !m_hdr ) m_scene = LoadRenderTexture( w, h );
    m_glowA = loadTarget( w / 4, h / 4, false, m_hdr );
    m_glowB = loadTarget( w / 4, h / 4, false, m_hdr );
    if ( m_glowA.id == 0 ) m_glowA = LoadRenderTexture( w / 4, h / 4 );
    if ( m_glowB.id == 0 ) m_glowB = LoadRenderTexture( w / 4, h / 4 );
    for ( RenderTexture2D *t : { &m_scene, &m_glowA, &m_glowB } )
    {
        SetTextureFilter( t->texture, TEXTURE_FILTER_BILINEAR );
        SetTextureWrap( t->texture, TEXTURE_WRAP_CLAMP );   // the lens's blur at the edge must not fetch the opposite one
    }
    m_rtW = w;
    m_rtH = h;
}

void Renderer::shadowPass( Vector3 focus, float radius, const LightS &holeLight, float time,
                           const std::function<void()> &casters )
{
    if ( !m_shadowsOn || !m_ready ) return;
    const LightS  light = weatherLight( holeLight );
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    {
        // Only when needed: a view that stays (aiming, the fixed cameras, a putt) keeps the map a few frames (the
        // trees' sway in it is slow); any move of the shadowed area or the sun draws it again.
        const int  keep = m_quality >= 2 ? 2 : 3;
        const bool same = g_profile.m_shadowRepeat <= 1 && m_shadowAge < keep && Vector3Distance( focus, m_shadowFocus ) < 0.6f &&
                          std::fabs( radius - m_shadowRadius ) < 0.5f && Vector3DotProduct( sun, m_shadowSun ) > 0.99999f;
        ++m_shadowAge;
        if ( same && m_shadowKept )
        {
            m_shadowValid = true;
            return;
        }
    }
    m_shadowFocus = focus;
    m_shadowRadius = radius;
    m_shadowSun = sun;
    m_shadowAge = 0;
    m_shadowKept = true;
    SetShaderValue( m_depthInst, uniformAt( m_depthInst, "time" ), &time, SHADER_UNIFORM_FLOAT );
    if ( m_depthFoliage.id > 0 )
    {
        const Vector4 facing = { sun.x, sun.y, sun.z, 0.0f };
        SetShaderValue( m_depthFoliage, uniformAt( m_depthFoliage, "time" ), &time, SHADER_UNIFORM_FLOAT );
        SetShaderValue( m_depthFoliage, uniformAt( m_depthFoliage, "facing" ), &facing, SHADER_UNIFORM_VEC4 );
    }
    Camera3D      lc = {};
    lc.target = focus;
    lc.position = focus + sun * 500.0f;
    lc.up = std::fabs( sun.y ) > 0.95f ? Vector3{ 0.0f, 0.0f, 1.0f } : Vector3{ 0.0f, 1.0f, 0.0f };
    lc.fovy = radius * 2.0f;
    lc.projection = CAMERA_ORTHOGRAPHIC;
    rlDrawRenderBatchActive();
    BeginTextureMode( m_shadowMap );
    ClearBackground( WHITE );
    rlSetClipPlanes( 1.0, 1000.0 );
    BeginMode3D( lc );
    m_lightVP = MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() );
    // The casters' cull: what the sun's box round the focus holds (Scenery reads inView()).
    m_view = lc;
    m_inShadowPass = true;
    rlDisableBackfaceCulling();
    casters();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    m_inShadowPass = false;
    EndMode3D();
    EndTextureMode();
    m_shadowValid = true;
}

void Renderer::composite()
{
    const float w = static_cast<float>( m_rtW ), h = static_cast<float>( m_rtH );
    const float qw = static_cast<float>( m_glowA.texture.width ), qh = static_cast<float>( m_glowA.texture.height );
    const bool glow = m_hdr && m_quality > 0;   // no bloom on low
    BeginTextureMode( m_glowA );
    ClearBackground( BLACK );
    if ( glow )
    {
        const Vector2 texel = { 1.0f / w, 1.0f / h };
        const float   threshold = 1.15f;
        SetShaderValue( m_bright, uniformAt( m_bright, "texel" ), &texel, SHADER_UNIFORM_VEC2 );
        SetShaderValue( m_bright, uniformAt( m_bright, "threshold" ), &threshold, SHADER_UNIFORM_FLOAT );
        BeginShaderMode( m_bright );
        DrawTexturePro( m_scene.texture, { 0, 0, w, -h }, { 0, 0, qw, qh }, { 0, 0 }, 0.0f, WHITE );
        EndShaderMode();
    }
    EndTextureMode();
    for ( int pass = 0; pass < ( glow ? 4 : 0 ); ++pass )
    {
        RenderTexture2D &from = pass % 2 == 0 ? m_glowA : m_glowB, &to = pass % 2 == 0 ? m_glowB : m_glowA;
        const float      reach = pass < 2 ? 1.2f : 2.6f;
        const Vector2    step = pass % 2 == 0 ? Vector2{ reach / qw, 0.0f } : Vector2{ 0.0f, reach / qh };
        SetShaderValue( m_blur, uniformAt( m_blur, "stepUv" ), &step, SHADER_UNIFORM_VEC2 );
        BeginTextureMode( to );
        ClearBackground( BLACK );
        BeginShaderMode( m_blur );
        DrawTexturePro( from.texture, { 0, 0, qw, -qh }, { 0, 0, qw, qh }, { 0, 0 }, 0.0f, WHITE );
        EndShaderMode();
        EndTextureMode();
    }
    const Vector2 texel = { 1.0f / w, 1.0f / h };
    const float   strength = glow ? m_light.m_bloom : 0.0f, tone = m_hdr ? 1.0f : 0.0f;
    SetShaderValue( m_composite, uniformAt( m_composite, "toneMap" ), &tone, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_composite, uniformAt( m_composite, "texel" ), &texel, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_composite, uniformAt( m_composite, "bloomStrength" ), &strength, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_composite, uniformAt( m_composite, "grade" ), &m_light.m_grade, SHADER_UNIFORM_VEC3 );
    const Vector4 low = { m_light.m_lowTint.x, m_light.m_lowTint.y, m_light.m_lowTint.z, m_light.m_saturation };
    const Vector3 rays = m_post.shafts().id > 0 ? m_post.shaftColor() : Vector3{};
    const Vector2 half = m_post.contactSize();
    const Vector3 near = { m_post.contact().id > 0 ? 0.85f * g_profile.m_contact * m_light.m_rich : 0.0f, 1.0f / std::max( half.x, 1.0f ), 1.0f / std::max( half.y, 1.0f ) };
    SetShaderValue( m_composite, uniformAt( m_composite, "lowTint" ), &low, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_composite, uniformAt( m_composite, "highTint" ), &m_light.m_highTint, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_composite, uniformAt( m_composite, "shaftColor" ), &rays, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_composite, uniformAt( m_composite, "contact" ), &near, SHADER_UNIFORM_VEC3 );
    const float aperture = m_depthTex && m_quality > 0 ? m_aperture : 0.0f;
    SetShaderValue( m_composite, uniformAt( m_composite, "aperture" ), &aperture, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_composite, uniformAt( m_composite, "focusDist" ), &m_focus, SHADER_UNIFORM_FLOAT );
    BeginShaderMode( m_composite );
    SetShaderValueTexture( m_composite, uniformAt( m_composite, "bloom" ), m_glowA.texture );
    if ( m_depthTex ) SetShaderValueTexture( m_composite, uniformAt( m_composite, "depthTex" ), m_scene.depth );
    if ( m_post.contact().id > 0 ) SetShaderValueTexture( m_composite, uniformAt( m_composite, "contactTex" ), m_post.contact() );
    if ( m_post.shafts().id > 0 ) SetShaderValueTexture( m_composite, uniformAt( m_composite, "shaftTex" ), m_post.shafts() );
    DrawTexturePro( m_scene.texture, { 0, 0, w, -h },
                    { 0, 0, static_cast<float>( GetScreenWidth() ), static_cast<float>( GetScreenHeight() ) }, { 0, 0 }, 0.0f,
                    WHITE );
    EndShaderMode();
}

void Renderer::shutdown()
{
    if ( !m_ready ) return;
    m_post.shutdown();
    uniformsForget();
    if ( m_depthTex && m_scene.depth.id > 0 ) rlUnloadTexture( m_scene.depth.id ), m_scene.depth.id = 0;
    for ( RenderTexture2D *t : { &m_scene, &m_glowA, &m_glowB, &m_reflect } )
        if ( t->id > 0 ) UnloadRenderTexture( *t );
    for ( Texture2D &t : m_detail )
        if ( t.id > 0 ) UnloadTexture( t );
    if ( m_shadowMap.id > 0 )
    {
        rlUnloadTexture( m_shadowMap.depth.id );
        rlUnloadFramebuffer( m_shadowMap.id );
    }
    for ( Shader *s : { &m_lit, &m_inst, &m_skin, &m_sky, &m_ground, &m_blade, &m_plant, &m_depth, &m_depthInst,
                        &m_depthSkin, &m_bright, &m_blur, &m_composite } )
        UnloadShader( *s );
    if ( m_foliage.id > 0 ) UnloadShader( m_foliage ), UnloadShader( m_depthFoliage ), UnloadTexture( m_leafTex );
    UnloadTexture( m_softLine );
    UnloadTexture( m_softDot );
    UnloadMesh( m_dome );
    if ( m_shadowSampler != 0 ) g_glDeleteSamplers( 1, &m_shadowSampler ), m_shadowSampler = 0;
    m_ready = false;
}

void Renderer::uniform( const char *name, const void *value, int type )
{
    // The names are literals: their places in the programs are looked up once (again when a program was added), and a
    // value the programs hold already is not sent again (most of them stay the same for a whole hole).
    UniformS    &u = m_uniforms[name];
    Shader      *own[] = { &m_lit, &m_inst, &m_skin, &m_ground, &m_blade, &m_plant, &m_foliage };
    const size_t n = std::size( own );
    const size_t bytes = type == SHADER_UNIFORM_VEC2   ? sizeof( Vector2 )
                         : type == SHADER_UNIFORM_VEC3 ? sizeof( Vector3 )
                         : type == SHADER_UNIFORM_VEC4 ? sizeof( Vector4 )
                                                       : sizeof( float );
    if ( u.m_at.size() != n + m_extra.size() )
    {
        u.m_at.clear();
        for ( Shader *s : own ) u.m_at.push_back( s->id > 0 ? uniformAt( *s, name ) : -1 );
        for ( Shader &s : m_extra ) u.m_at.push_back( GetShaderLocation( s, name ) );
    }
    else if ( std::memcmp( u.m_value, value, bytes ) == 0 )
        return;
    std::memcpy( u.m_value, value, bytes );
    for ( size_t k = 0; k < u.m_at.size(); ++k )
        if ( u.m_at[k] >= 0 ) SetShaderValue( k < n ? *own[k] : m_extra[k - n], u.m_at[k], value, type );
}

void Renderer::addLitShader( Shader shader )
{
    m_extra.push_back( shader );
    uniformsForget();
    const int   slot = 10;
    const float texel = 1.0f / static_cast<float>( m_shadowRes ), off = 0.0f;
    SetShaderValue( shader, uniformAt( shader, "shadowMap" ), &slot, SHADER_UNIFORM_INT );
    SetShaderValue( shader, uniformAt( shader, "shadowTexel" ), &texel, SHADER_UNIFORM_FLOAT );
    SetShaderValue( shader, uniformAt( shader, "shadowOn" ), &off, SHADER_UNIFORM_FLOAT );
}

void Renderer::setOutfit( Color shirt, Color trousers, Color shoes, Color skin )
{
    const Vector3 a = rgb( shirt ), b = rgb( trousers ), c = rgb( shoes ), d = rgb( skin );
    SetShaderValue( m_skin, uniformAt( m_skin, "shirtColor" ), &a, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_skin, uniformAt( m_skin, "trousersColor" ), &b, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_skin, uniformAt( m_skin, "shoesColor" ), &c, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_skin, uniformAt( m_skin, "skinColor" ), &d, SHADER_UNIFORM_VEC3 );
}

void Renderer::bindTextures( bool on )
{
    auto bind = [&]( int slot, unsigned id )
    {
        rlActiveTextureSlot( slot );
        if ( on ) rlEnableTexture( id );
        else rlDisableTexture();
    };
    if ( m_shadowValid ) bind( 10, m_shadowMap.depth.id );
    if ( m_shadowValid && shadowHw() )
    {
        bind( 15, m_shadowMap.depth.id );
        g_glBindSampler( 15, on ? m_shadowSampler : 0 );
    }
    if ( m_groundMask.id > 0 ) bind( 11, m_groundMask.id );
    if ( m_reflectValid && !m_inReflection ) bind( 12, m_reflect.texture.id );
    if ( m_detail[0].id > 0 ) bind( 13, m_detail[0].id );
    if ( m_detail[1].id > 0 ) bind( 14, m_detail[1].id );
    rlActiveTextureSlot( 0 );
}

void Renderer::frameUniforms( Vector3 eye, const LightS &light, float time, Vector3 wind )
{
    m_light = light;
    auto sky = [&]( const char *name, const void *value, int type )
    {
        const Shader &s = skyMaterial().shader;
        SetShaderValue( s, uniformAt( s, name ), value, type );
    };
    const float on = m_shadowValid ? 1.0f : 0.0f, hw = m_shadowValid && shadowHw() ? 1.0f : 0.0f;
    uniform( "shadowOn", &on, SHADER_UNIFORM_FLOAT );
    uniform( "shadowHw", &hw, SHADER_UNIFORM_FLOAT );
    if ( m_shadowValid )
    {
        for ( Shader *s : { &m_lit, &m_inst, &m_skin, &m_ground, &m_blade, &m_plant } )
            SetShaderValueMatrix( *s, uniformAt( *s, "lightVP" ), m_lightVP );
        for ( Shader &s : m_extra ) SetShaderValueMatrix( s, uniformAt( s, "lightVP" ), m_lightVP );
        if ( m_foliage.id > 0 ) SetShaderValueMatrix( m_foliage, uniformAt( m_foliage, "lightVP" ), m_lightVP );
    }
    const Vector2 mist = { light.m_mist, m_mistBase + light.m_mistHeight };
    uniform( "mist", &mist, SHADER_UNIFORM_VEC2 );
    const Vector4 fx = { light.m_rain, light.m_wet, light.m_rainbow, light.m_dusk + light.m_night };
    uniform( "weatherFx", &fx, SHADER_UNIFORM_VEC4 );
    sky( "weatherFx", &fx, SHADER_UNIFORM_VEC4 );
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    uniform( "sunDir", &sun, SHADER_UNIFORM_VEC3 );
    uniform( "sunColor", &light.m_sunColor, SHADER_UNIFORM_VEC3 );
    uniform( "skyAmbient", &light.m_skyAmbient, SHADER_UNIFORM_VEC3 );
    uniform( "groundAmbient", &light.m_groundAmbient, SHADER_UNIFORM_VEC3 );
    {
        // The figures (their own programs, addLitShader): never muddy in the shade. A floor under the sky light
        // they get, a little more light from below, so faces and clothes keep their colours under trees and in
        // the low evening sun.
        const Vector3 sky0 = Vector3Multiply( light.m_skyAmbient, light.m_figureSky );
        const float   l = 0.2126f * sky0.x + 0.7152f * sky0.y + 0.0722f * sky0.z;
        const float   k = std::max( 1.0f, 0.6f / std::max( l, 0.05f ) );
        const Vector3 above = sky0 * k, ground = Vector3Multiply( light.m_groundAmbient, light.m_figureGround ) * std::max( k, 1.25f );
        for ( Shader &s : m_extra )
        {
            SetShaderValue( s, uniformAt( s, "skyAmbient" ), &above, SHADER_UNIFORM_VEC3 );
            SetShaderValue( s, uniformAt( s, "groundAmbient" ), &ground, SHADER_UNIFORM_VEC3 );
        }
    }
    uniform( "shadeLift", &light.m_shade, SHADER_UNIFORM_FLOAT );
    uniform( "fogColor", &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    uniform( "fogDensity", &light.m_fogDensity, SHADER_UNIFORM_FLOAT );
    uniform( "camPos", &eye, SHADER_UNIFORM_VEC3 );
    uniform( "time", &time, SHADER_UNIFORM_FLOAT );
    uniform( "skyZenith", &light.m_zenith, SHADER_UNIFORM_VEC3 );
    uniform( "skyHorizon", &light.m_horizon, SHADER_UNIFORM_VEC3 );
    const Vector3 sway = { wind.x, wind.y, std::max( light.m_wind, wind.z ) };
    uniform( "windSway", &sway, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_depthInst, uniformAt( m_depthInst, "windSway" ), &sway, SHADER_UNIFORM_VEC3 );
    if ( m_foliage.id > 0 )
    {
        const Vector4 facing = { eye.x, eye.y, eye.z, 1.0f };
        SetShaderValue( m_foliage, uniformAt( m_foliage, "facing" ), &facing, SHADER_UNIFORM_VEC4 );
        SetShaderValue( m_depthFoliage, uniformAt( m_depthFoliage, "windSway" ), &sway, SHADER_UNIFORM_VEC3 );
    }
    // The gusts over the grass drift downwind (summed up, so a turning wind bends their way instead of shifting them all).
    if ( m_gustTime >= 0.0f && time > m_gustTime && time < m_gustTime + 0.5f )
        m_gustAt = m_gustAt + Vector2{ sway.x, sway.y } * ( ( 2.0f + 6.5f * sway.z ) * ( time - m_gustTime ) );
    m_gustTime = time;
    if ( sway.x * m_gustDir.x + sway.y * m_gustDir.y < 0.85f ) m_gustDir = { sway.x, sway.y };
    // A light breeze already runs over the grass to be seen; a calm stays a calm.
    const float   blow = std::min( 1.0f, sway.z + 0.3f * std::clamp( sway.z / 0.12f, 0.0f, 1.0f ) );
    const Vector4 gust = { m_gustAt.x, m_gustAt.y, blow, std::atan2( m_gustDir.y, m_gustDir.x ) };
    uniform( "gust", &gust, SHADER_UNIFORM_VEC4 );
    const float   drift = time * 0.01f * light.m_cloudSpeed;
    const Vector3 cloud = { 0.8f * drift, 0.6f * drift, light.m_cloudShadow };
    uniform( "cloudShadow", &cloud, SHADER_UNIFORM_VEC3 );
    sky( "sunDir", &sun, SHADER_UNIFORM_VEC3 );
    sky( "zenith", &light.m_zenith, SHADER_UNIFORM_VEC3 );
    sky( "horizon", &light.m_horizon, SHADER_UNIFORM_VEC3 );
    sky( "fogColor", &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    sky( "clouds", &light.m_clouds, SHADER_UNIFORM_FLOAT );
    const Vector2 skyDrift = { time * 0.004f * light.m_cloudSpeed, time * 0.003f * light.m_cloudSpeed };
    sky( "drift", &skyDrift, SHADER_UNIFORM_VEC2 );
}

void Renderer::reflectionPass( const Camera3D &camera, const LightS &holeLight, float time, Vector3 wind, float level,
                               const std::function<void( const Camera3D & )> &draw )
{
    m_reflectValid = false;
    if ( !m_ready || m_quality < 2 ) return;
    m_reflectAsked = true;
    const LightS light = weatherLight( holeLight );
    ensureTargets();
    {
        // A profile that draws the mirror every second frame shows the last one again in between, unless the view jumped
        // (a cut, a fast turn) or the water is another one: no reprojection, a frame's lag of a soft, rippled picture.
        ++m_reflectAge;
        const Vector3 f0 = Vector3Normalize( camera.target - camera.position ), f1 = Vector3Normalize( m_reflectCam.target - m_reflectCam.position );
        const bool    still = Vector3Distance( camera.position, m_reflectCam.position ) < 1.5f && Vector3DotProduct( f0, f1 ) > 0.9985f &&
                           std::fabs( camera.fovy - m_reflectCam.fovy ) < 0.5f;
        // A frame that drew the shadow map waits one more frame for the mirror: the two costly passes take turns.
        const int keep = g_profile.m_reflectEvery + ( g_profile.m_reflectEvery > 1 && m_shadowAge == 0 ? 1 : 0 );
        if ( m_reflectHeld && m_reflectAge < keep && std::fabs( level - m_reflectLevel ) < 0.01f && still )
        {
            m_reflectValid = true;
            return;
        }
    }
    const int rw = std::max( 16, m_rtW / g_profile.m_reflectDiv ), rh = std::max( 16, m_rtH / g_profile.m_reflectDiv );
    if ( m_reflect.id > 0 && ( m_reflect.texture.width != rw || m_reflect.texture.height != rh ) )
    {
        UnloadRenderTexture( m_reflect );
        m_reflect = {};
    }
    if ( m_reflect.id == 0 )
    {
        m_reflectHeld = false;
        m_reflect = loadTarget( rw, rh, true, m_hdr );
        if ( m_reflect.id == 0 ) return;
        SetTextureFilter( m_reflect.texture, TEXTURE_FILTER_BILINEAR );
    }
    // The eye mirrored under the water: what it sees of the world above the level is the reflection.
    Camera3D mc = camera;
    mc.position.y = 2.0f * level - camera.position.y;
    mc.target.y = 2.0f * level - camera.target.y;
    m_inReflection = true;
    m_fog = light.m_fogColor;
    rlDrawRenderBatchActive();
    BeginTextureMode( m_reflect );
    ClearBackground( { static_cast<unsigned char>( m_fog.x * 255 ), static_cast<unsigned char>( m_fog.y * 255 ),
                       static_cast<unsigned char>( m_fog.z * 255 ), 255 } );
    frameUniforms( mc.position, light, time, wind );
    bindTextures( true );
    const Vector2 clip = { 1.0f, level - 0.05f };
    uniform( "clipPlane", &clip, SHADER_UNIFORM_VEC2 );
    const float mirrored = 1.0f;
    uniform( "mirrored", &mirrored, SHADER_UNIFORM_FLOAT );
    rlSetClipPlanes( 0.05, 6000.0 );
    // The real view with the world turned over about the level first (an exact mirror, same projection).
    BeginMode3D( camera );
    const Matrix flip = { 1, 0, 0, 0, 0, -1, 0, 2.0f * level, 0, 0, 1, 0, 0, 0, 0, 1 };
    rlMultMatrixf( MatrixToFloat( flip ) );
    m_camPos = mc.position;
    m_view = mc;
    rlSetCullFace( RL_CULL_FACE_FRONT );
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    const Matrix dome = MatrixMultiply( MatrixScale( 5000.0f, 5000.0f, 5000.0f ), MatrixTranslate( mc.position.x, mc.position.y, mc.position.z ) );
    DrawMesh( m_dome, skyMaterial(), dome );
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
    draw( mc );
    rlDrawRenderBatchActive();
    rlSetCullFace( RL_CULL_FACE_BACK );
    EndMode3D();
    bindTextures( false );
    EndTextureMode();
    const Vector2 noClip = { 0.0f, 0.0f };
    uniform( "clipPlane", &noClip, SHADER_UNIFORM_VEC2 );
    const float plain = 0.0f;
    uniform( "mirrored", &plain, SHADER_UNIFORM_FLOAT );
    m_inReflection = false;
    m_reflectValid = true;
    m_reflectHeld = true;
    m_reflectAge = 0;
    m_reflectCam = camera;
    m_reflectLevel = level;
}

void Renderer::begin( const Camera3D &camera, const LightS &holeLight, float time, Vector3 wind )
{
    const LightS light = weatherLight( holeLight );
    m_view = camera;
    m_fog = light.m_fogColor;
    m_toTarget = true;
    const Color clear = { static_cast<unsigned char>( m_fog.x * 255 ), static_cast<unsigned char>( m_fog.y * 255 ),
                          static_cast<unsigned char>( m_fog.z * 255 ), 255 };
    if ( m_toTarget )
    {
        ensureTargets();
        BeginTextureMode( m_scene );
    }
    ClearBackground( clear );
    frameUniforms( camera.position, light, time, wind );
    bindTextures( true );
    const int     fw = m_toTarget ? m_rtW : GetRenderWidth(), fh = m_toTarget ? m_rtH : GetRenderHeight();   // gl_FragCoord's frame
    const Vector4 refl = { m_reflectValid ? 1.0f : 0.0f, m_reflectLevel, 1.0f / std::max( 1, fw ), 1.0f / std::max( 1, fh ) };
    uniform( "reflectInfo", &refl, SHADER_UNIFORM_VEC4 );
    rlSetClipPlanes( 0.05, 6000.0 );
    BeginMode3D( camera );
    m_camPos = camera.position;
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    const Matrix dome = MatrixMultiply( MatrixScale( 5000.0f, 5000.0f, 5000.0f ),
                                        MatrixTranslate( camera.position.x, camera.position.y, camera.position.z ) );
    DrawMesh( m_dome, skyMaterial(), dome );
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
}

void Renderer::end()
{
    rlDrawRenderBatchActive();
    EndMode3D();
    bindTextures( false );
    benchMark( BenchMarkE::SCENE );
    if ( m_toTarget )
    {
        EndTextureMode();
        m_post.render( m_depthTex ? m_scene.depth : Texture2D{}, m_view, m_light, m_quality );
        composite();
    }
    benchMark( BenchMarkE::POST );
    m_toTarget = false;
    m_shadowValid = false;
    m_reflectValid = false;
    if ( !m_reflectAsked ) m_reflectHeld = false;   // a frame without water in view: the next mirror is drawn afresh
    m_reflectAsked = false;
    m_aperture = 0.0f;
}

void Renderer::draw( const Mesh &mesh, LitModeE mode, const Matrix &transform, Color tint )
{
    if ( mesh.vertexCount == 0 || !g_profile.m_meshes ) return;
    if ( m_inShadowPass )
    {
        if ( mode == LitModeE::TERRAIN || mode == LitModeE::GROUND || mode == LitModeE::WATER || mode == LitModeE::UNLIT ||
             mode == LitModeE::DECAL )
            return;
        DrawMesh( mesh, m_depthMat, transform );
        return;
    }
    const bool blended = mode == LitModeE::WATER || mode == LitModeE::DECAL || tint.a < 255;
    if ( blended )
    {
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode( BLEND_ALPHA );
    }
    if ( mode == LitModeE::GROUND && m_grassOn )
    {
        DrawMesh( mesh, m_groundMat, transform );
        return;
    }
    const int m = static_cast<int>( mode );
    SetShaderValue( m_lit, m_litMode, &m, SHADER_UNIFORM_INT );
    m_litMat.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    DrawMesh( mesh, m_litMat, transform );
    if ( blended )
    {
        EndBlendMode();
        rlEnableDepthMask();
    }
}

void Renderer::drawShadowed( const Mesh &mesh, const Material &material, const Matrix *transforms, int count )
{
    if ( g_profile.m_shadowRepeat <= 1 )
    {
        DrawMeshInstanced( mesh, material, transforms, count );
        return;
    }
    // Only to measure the pass: the same instances many times over in one draw, so that the GPU's work shows.
    static std::vector<Matrix> many;
    many.clear();
    for ( int i = 0; i < g_profile.m_shadowRepeat; ++i ) many.insert( many.end(), transforms, transforms + count );
    DrawMeshInstanced( mesh, material, many.data(), static_cast<int>( many.size() ) );
}

void Renderer::drawInstanced( const Mesh &mesh, LitModeE mode, const Matrix *transforms, int count )
{
    if ( mesh.vertexCount == 0 || count <= 0 || !g_profile.m_meshes ) return;
    if ( m_inShadowPass )
    {
        drawShadowed( mesh, m_depthInstMat, transforms, count );
        return;
    }
    const int m = static_cast<int>( mode );
    SetShaderValue( m_inst, m_instMode, &m, SHADER_UNIFORM_INT );
    DrawMeshInstanced( mesh, m_instMat, transforms, count );
}

void Renderer::drawFoliage( const Mesh &mesh, const Matrix *transforms, int count )
{
    if ( mesh.vertexCount == 0 || count <= 0 || !g_profile.m_meshes || m_foliage.id == 0 ) return;
    // Cards and boughs show both their sides (in the shadow pass culling is off already).
    if ( m_inShadowPass )
    {
        drawShadowed( mesh, m_depthFoliageMat, transforms, count );
        return;
    }
    rlDisableBackfaceCulling();
    DrawMeshInstanced( mesh, m_foliageMat, transforms, count );
    rlEnableBackfaceCulling();
}

void Renderer::setGrass( const GrassFrameS &g )
{
    m_grassOn = g.m_on;
    if ( !g.m_on ) return;
    const Vector4 view = { g.m_full, g.m_reach,
                           2.0f * std::tan( m_view.fovy * 0.5f * DegToRad ) /
                               static_cast<float>( std::max( 1, m_toTarget ? m_rtH : GetRenderHeight() ) ),
                           g.m_density };
    uniform( "grassFair", &g.m_fair, SHADER_UNIFORM_VEC4 );
    uniform( "grassTip", &g.m_tip, SHADER_UNIFORM_VEC4 );
    uniform( "grassStraw", &g.m_straw, SHADER_UNIFORM_VEC4 );
    uniform( "grassBloom", &g.m_bloom, SHADER_UNIFORM_VEC4 );
    uniform( "grassTall", &g.m_tall, SHADER_UNIFORM_VEC4 );
    uniform( "grassView", &view, SHADER_UNIFORM_VEC4 );
    uniform( "grassFlower[0]", &g.m_flower[0], SHADER_UNIFORM_VEC4 );
    uniform( "grassFlower[1]", &g.m_flower[1], SHADER_UNIFORM_VEC4 );
    uniform( "grassFlower[2]", &g.m_flower[2], SHADER_UNIFORM_VEC4 );
    uniform( "grassLeaf[0]", &g.m_leaf[0], SHADER_UNIFORM_VEC4 );
    uniform( "grassLeaf[1]", &g.m_leaf[1], SHADER_UNIFORM_VEC4 );
    uniform( "grassLeaf[2]", &g.m_leaf[2], SHADER_UNIFORM_VEC4 );
    uniform( "grassClump", &g.m_clump, SHADER_UNIFORM_VEC4 );
    uniform( "grassDew", &g.m_dew, SHADER_UNIFORM_FLOAT );
    uniform( "grassCalm", &g.m_calm, SHADER_UNIFORM_VEC3 );
    const Vector2 under = { g.m_grid.id > 0 ? g.m_density : 0.0f, g.m_full };
    uniform( "grassUnder", &under, SHADER_UNIFORM_VEC2 );
    for ( Shader *s : { &m_blade, &m_plant } )
    {
        SetShaderValueV( *s, GetShaderLocation( *s, "pressA" ), g.m_pressA, SHADER_UNIFORM_VEC4, GrassPresses );
        SetShaderValueV( *s, GetShaderLocation( *s, "pressB" ), g.m_pressB, SHADER_UNIFORM_VEC4, GrassPresses );
        SetShaderValue( *s, GetShaderLocation( *s, "pressRound" ), &g.m_pressRound, SHADER_UNIFORM_VEC3 );
    }
    const std::pair<int, unsigned> slots[3] = { { 7, g.m_grid.id }, { 8, g.m_tone.id }, { 9, g.m_field.id } };
    for ( const auto &[slot, id] : slots )
    {
        rlActiveTextureSlot( slot );
        rlEnableTexture( id );
    }
    rlActiveTextureSlot( 0 );
}

void Renderer::drawGrass( const Mesh &mesh, GrassProgramE program, unsigned instances, const GrassRunS *runs,
                          int count )
{
    const int p = static_cast<int>( program ), at = m_grassAt[p];
    if ( mesh.vaoId == 0 || instances == 0 || count <= 0 || at < 0 || !g_profile.m_meshes || m_inShadowPass ||
         m_inReflection )
        return;
    // Not DrawMeshInstanced(): that makes a new buffer for every draw; here the instances lie in one for all of them.
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    rlEnableShader( program == GrassProgramE::BLADES ? m_blade.id : m_plant.id );
    rlSetUniformMatrix( m_grassMvp[p], MatrixMultiply( MatrixMultiply( rlGetMatrixTransform(), rlGetMatrixModelview() ),
                                                       rlGetMatrixProjection() ) );
    rlEnableVertexArray( mesh.vaoId );
    rlEnableVertexBuffer( instances );
    const int columns = program == GrassProgramE::BLADES ? 1 : 4,
              stride = columns * static_cast<int>( sizeof( Vector4 ) );
    for ( int k = 0; k < count; ++k )
    {
        for ( int c = 0; c < columns; ++c )
        {
            const unsigned loc = static_cast<unsigned>( at + c );
            rlEnableVertexAttribute( loc );
            rlSetVertexAttribute( loc, 4, RL_FLOAT, false, stride,
                                  runs[k].m_first * stride + c * static_cast<int>( sizeof( Vector4 ) ) );
            rlSetVertexAttributeDivisor( loc, 1 );
        }
        rlDrawVertexArrayElementsInstanced(
            0, ( runs[k].m_triangles > 0 ? runs[k].m_triangles : mesh.triangleCount ) * 3, nullptr, runs[k].m_count );
    }
    rlDisableVertexBuffer();
    rlDisableVertexArray();
    rlDisableShader();
    rlEnableBackfaceCulling();
}

void Renderer::drawSkinned( const Mesh &mesh, const Material &material, const Matrix *bones, int count,
                            const Matrix &transform )
{
    Mesh     m = mesh;
    Material mat = material;
    m.boneMatrices = const_cast<Matrix *>( bones );
    m.boneCount = count;
    mat.shader = m_inShadowPass ? m_depthSkin : m_skin;
    DrawMesh( m, mat, transform );
}

void Renderer::drawRibbon( const Vector3 *points, int count, float width, Color color, float grow, float fadeIn )
{
    if ( count < 2 || m_inShadowPass ) return;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    BeginBlendMode( BLEND_ALPHA );
    rlSetTexture( m_softLine.id );
    rlBegin( RL_QUADS );
    rlColor4ub( color.r, color.g, color.b, color.a );
    auto side = [&]( int i )
    {
        const Vector3 a = points[std::max( i - 1, 0 )], b = points[std::min( i + 1, count - 1 )];
        const Vector3 t = Vector3Normalize( b - a ), toCam = Vector3Normalize( m_camPos - points[i] );
        Vector3       s = Vector3CrossProduct( t, toCam );
        if ( Vector3Length( s ) < 1e-4f ) s = { 1, 0, 0 };
        const float w = width + grow * Vector3Distance( m_camPos, points[i] );
        return Vector3Normalize( s ) * ( w * 0.5f );
    };
    for ( int i = 0; i + 1 < count; ++i )
    {
        const Vector3 s0 = side( i ), s1 = side( i + 1 );
        const Vector3 p0 = points[i] - s0, p1 = points[i] + s0, p2 = points[i + 1] + s1, p3 = points[i + 1] - s1;
        const float   f0 = lerpf( fadeIn, 1.0f, static_cast<float>( i ) / ( count - 1 ) ), f1 = lerpf( fadeIn, 1.0f, static_cast<float>( i + 1 ) / ( count - 1 ) );
        const unsigned char a0 = static_cast<unsigned char>( color.a * f0 ), a1 = static_cast<unsigned char>( color.a * f1 );
        rlColor4ub( color.r, color.g, color.b, a0 ), rlTexCoord2f( 0, 0 ), rlVertex3f( p0.x, p0.y, p0.z );
        rlColor4ub( color.r, color.g, color.b, a1 ), rlTexCoord2f( 0, 1 ), rlVertex3f( p3.x, p3.y, p3.z );
        rlColor4ub( color.r, color.g, color.b, a1 ), rlTexCoord2f( 1, 1 ), rlVertex3f( p2.x, p2.y, p2.z );
        rlColor4ub( color.r, color.g, color.b, a0 ), rlTexCoord2f( 1, 0 ), rlVertex3f( p1.x, p1.y, p1.z );
    }
    rlEnd();
    rlSetTexture( 0 );
    rlDrawRenderBatchActive();
    EndBlendMode();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

void Renderer::drawGroundRing( Vector3 centre, float radius, float width, Color color,
                               const std::function<float( float, float )> &height )
{
    if ( m_inShadowPass ) return;
    const int n = 48;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    BeginBlendMode( BLEND_ALPHA );
    rlSetTexture( m_softLine.id );
    rlBegin( RL_QUADS );
    rlColor4ub( color.r, color.g, color.b, color.a );
    auto at = [&]( int k, float r, float &u )
    {
        const float a = 2.0f * Pi * k / n;
        const float x = centre.x + std::cos( a ) * r, z = centre.z + std::sin( a ) * r;
        u = r < radius ? 0.0f : 1.0f;
        return Vector3{ x, height( x, z ) + 0.06f, z };
    };
    for ( int k = 0; k < n; ++k )
    {
        float         u = 0;
        const Vector3 a = at( k, radius - width * 0.5f, u ), b = at( k, radius + width * 0.5f, u );
        const Vector3 c = at( k + 1, radius + width * 0.5f, u ), d = at( k + 1, radius - width * 0.5f, u );
        rlTexCoord2f( 0, 0 ), rlVertex3f( a.x, a.y, a.z );
        rlTexCoord2f( 0, 1 ), rlVertex3f( d.x, d.y, d.z );
        rlTexCoord2f( 1, 1 ), rlVertex3f( c.x, c.y, c.z );
        rlTexCoord2f( 1, 0 ), rlVertex3f( b.x, b.y, b.z );
    }
    rlEnd();
    rlSetTexture( 0 );
    rlDrawRenderBatchActive();
    EndBlendMode();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

void Renderer::drawGroundTriangles( const Vector3 *points, const Color *colors, int count )
{
    if ( m_inShadowPass || count < 3 ) return;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    BeginBlendMode( BLEND_ALPHA );
    for ( int i = 0; i + 2 < count; i += 3 )
    {
        // The batch flushes itself between whole triangles.
        if ( i % 3000 == 0 )
        {
            if ( i > 0 ) rlEnd();
            rlCheckRenderBatchLimit( 3000 );
            rlBegin( RL_TRIANGLES );
        }
        for ( int k = i; k < i + 3; ++k )
        {
            rlColor4ub( colors[k].r, colors[k].g, colors[k].b, colors[k].a );
            rlVertex3f( points[k].x, points[k].y, points[k].z );
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    EndBlendMode();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

void Renderer::drawSoftDot( Vector3 p, float radius, Color color )
{
    drawSoftDots( &p, &color, 1, radius );
}

void Renderer::drawSoftDots( const Vector3 *points, const Color *colors, int count, float radius )
{
    static std::vector<float> radii;
    radii.assign( static_cast<size_t>( std::max( count, 0 ) ), radius );
    drawSoftDots( points, colors, radii.data(), count );
}

void Renderer::drawSoftDots( const Vector3 *points, const Color *colors, const float *radii, int count, bool light )
{
    if ( m_inShadowPass || count <= 0 ) return;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    BeginBlendMode( light ? BLEND_ADDITIVE : BLEND_ALPHA );
    rlSetTexture( m_softDot.id );
    rlBegin( RL_QUADS );
    for ( int i = 0; i < count; ++i )
    {
        const Vector3 p = points[i];
        const Color   color = colors[i];
        const Vector3 toCam = Vector3Normalize( m_camPos - p );
        Vector3       right = Vector3CrossProduct( { 0, 1, 0 }, toCam );
        if ( Vector3Length( right ) < 1e-4f ) right = { 1, 0, 0 };
        right = Vector3Normalize( right ) * radii[i];
        const Vector3 up = Vector3Normalize( Vector3CrossProduct( toCam, right ) ) * radii[i];
        rlColor4ub( color.r, color.g, color.b, color.a );
        const Vector3 a = p - right - up, b = p + right - up, c = p + right + up, d = p - right + up;
        rlTexCoord2f( 0, 1 ), rlVertex3f( a.x, a.y, a.z );
        rlTexCoord2f( 1, 1 ), rlVertex3f( b.x, b.y, b.z );
        rlTexCoord2f( 1, 0 ), rlVertex3f( c.x, c.y, c.z );
        rlTexCoord2f( 0, 0 ), rlVertex3f( d.x, d.y, d.z );
    }
    rlEnd();
    rlSetTexture( 0 );
    rlDrawRenderBatchActive();
    EndBlendMode();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

void Renderer::drawStreaks( const Vector3 *a, const Vector3 *b, int count, float width, Color color )
{
    if ( m_inShadowPass || m_inReflection || count <= 0 ) return;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    BeginBlendMode( BLEND_ALPHA );
    rlSetTexture( m_softLine.id );
    rlBegin( RL_QUADS );
    for ( int i = 0; i < count; ++i )
    {
        const Vector3 p = a[i], q = b[i];
        const Vector3 t = q - p, toCam = m_camPos - p;
        Vector3       s = Vector3CrossProduct( t, toCam );
        const float   sl = Vector3Length( s );
        if ( sl < 1e-5f ) continue;
        s = s * ( width * 0.5f / sl );
        rlColor4ub( color.r, color.g, color.b, 0 ), rlTexCoord2f( 0, 0 ), rlVertex3f( p.x - s.x, p.y - s.y, p.z - s.z );
        rlColor4ub( color.r, color.g, color.b, color.a ), rlTexCoord2f( 0, 1 ), rlVertex3f( q.x - s.x, q.y - s.y, q.z - s.z );
        rlColor4ub( color.r, color.g, color.b, color.a ), rlTexCoord2f( 1, 1 ), rlVertex3f( q.x + s.x, q.y + s.y, q.z + s.z );
        rlColor4ub( color.r, color.g, color.b, 0 ), rlTexCoord2f( 1, 0 ), rlVertex3f( p.x + s.x, p.y + s.y, p.z + s.z );
    }
    rlEnd();
    rlSetTexture( 0 );
    rlDrawRenderBatchActive();
    EndBlendMode();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

bool Renderer::sphereInView( const Camera3D &camera, float aspect, Vector3 centre, float radius )
{
    const Vector3 f = Vector3Normalize( camera.target - camera.position );
    Vector3       r = Vector3CrossProduct( f, camera.up );
    if ( Vector3Length( r ) < 1e-4f ) r = { 1, 0, 0 };
    r = Vector3Normalize( r );
    const Vector3 u = Vector3CrossProduct( r, f );
    const Vector3 d = centre - camera.position;
    const float   z = Vector3DotProduct( d, f ), x = Vector3DotProduct( d, r ), y = Vector3DotProduct( d, u );
    if ( camera.projection == CAMERA_ORTHOGRAPHIC )
    {
        const float hh = camera.fovy * 0.5f, hw = hh * aspect;
        return std::fabs( x ) < hw + radius && std::fabs( y ) < hh + radius;
    }
    if ( z < -radius ) return false;
    // The side planes: the distance of the centre from each plane (inward normals) against the radius.
    const float ty = std::tan( camera.fovy * 0.5f * DegToRad ), tx = ty * aspect;
    const float cy = 1.0f / std::sqrt( 1.0f + ty * ty ), cx = 1.0f / std::sqrt( 1.0f + tx * tx );
    if ( ( z * tx - std::fabs( x ) ) * cx < -radius ) return false;
    if ( ( z * ty - std::fabs( y ) ) * cy < -radius ) return false;
    return true;
}

bool Renderer::inView( Vector3 centre, float radius ) const
{
    const float aspect = m_inShadowPass ? 1.0f : static_cast<float>( std::max( 1, GetRenderWidth() ) ) / static_cast<float>( std::max( 1, GetRenderHeight() ) );
    return sphereInView( m_view, aspect, centre, radius );
}

}   // namespace evergreen
