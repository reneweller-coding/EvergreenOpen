/**
 * @file LightPost.cpp
 * @brief The courses' moods, contact shadows, sun shafts, the baked clouds.
 * @author Rene Weller
 */
#include "LightPost.h"

#include "LightShaders.h"
#include "MathUtil.h"
#include "Renderer.h"
#include "Shaders.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace evergreen
{

namespace
{

constexpr float NearPlane = 0.05f, FarPlane = 6000.0f;   // Renderer::begin()
constexpr int   CloudSize = 512;

std::unordered_map<std::uint64_t, int> g_places;   ///< uniformAt(): by the program's number and the name's address

/** @return a program; vs null: raylib's own vertex stage */
Shader load( const char *vs, const char *fs )
{
    const std::string v = vs ? shaderSource( defaultGlsl(), vs ) : std::string(), f = shaderSource( defaultGlsl(), fs );
    return LoadShaderFromMemory( vs ? v.c_str() : nullptr, f.c_str() );
}

/** @return a small target without depth, id 0 if the driver cannot draw into the format */
RenderTexture2D target( int w, int h, int format )
{
    RenderTexture2D t = {};
    t.id = rlLoadFramebuffer();
    rlEnableFramebuffer( t.id );
    t.texture = { rlLoadTexture( nullptr, w, h, format, 1 ), w, h, 1, format };
    rlFramebufferAttach( t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0 );
    const bool ok = t.texture.id > 0 && rlFramebufferComplete( t.id );
    rlDisableFramebuffer();
    if ( !ok )
    {
        if ( t.texture.id > 0 ) rlUnloadTexture( t.texture.id );
        rlUnloadFramebuffer( t.id );
        return {};
    }
    SetTextureFilter( t.texture, TEXTURE_FILTER_BILINEAR );
    SetTextureWrap( t.texture, TEXTURE_WRAP_CLAMP );
    return t;
}

/** @brief Fills a target through a program that reads one texture (textures here lie bottom up, as the scene does). */
void fill( const RenderTexture2D &to, const Shader &shader, const Texture2D &from )
{
    BeginTextureMode( to );
    rlDisableColorBlend();
    BeginShaderMode( shader );
    DrawTexturePro( from, { 0, 0, static_cast<float>( from.width ), -static_cast<float>( from.height ) },
                    { 0, 0, static_cast<float>( to.texture.width ), static_cast<float>( to.texture.height ) }, { 0, 0 },
                    0.0f, WHITE );
    EndShaderMode();
    rlEnableColorBlend();
    EndTextureMode();
}

/** @return a mix of two colours */
Vector3 mixed( Vector3 a, Vector3 b, float t )
{
    return Vector3Lerp( a, b, t );
}

/** @brief Lifts the sun to at least an angle over the horizon (rad), its direction kept. */
void liftSun( LightS &l, float least )
{
    const Vector3 d = Vector3Normalize( l.m_sunDir );
    const float   elev = std::max( std::asin( clampf( d.y, -1.0f, 1.0f ) ), least );
    const Vector2 h = Vector2Normalize( { d.x, d.z } );
    l.m_sunDir = { h.x * std::cos( elev ), std::sin( elev ), h.y * std::cos( elev ) };
}

/** @return the time of day a landscape's course is made for (its own mood shows in full then) */
MoodE homeMood( ThemeE theme )
{
    switch ( theme )
    {
    case ThemeE::LAKES:
    case ThemeE::ORCHARD: return MoodE::MORNING;
    case ThemeE::LINKS:
    case ThemeE::ALPINE: return MoodE::MIDDAY;
    case ThemeE::AUTUMN: return MoodE::EVENING;
    default: return MoodE::AFTERNOON;
    }
}

}   // namespace

int uniformAt( const Shader &shader, const char *name )
{
    const std::uint64_t key = ( static_cast<std::uint64_t>( shader.id ) << 48 ) ^
                              static_cast<std::uint64_t>( reinterpret_cast<std::uintptr_t>( name ) );
    const auto          it = g_places.find( key );
    if ( it != g_places.end() ) return it->second;
    return g_places[key] = GetShaderLocation( shader, name );
}

void uniformsForget()
{
    g_places.clear();
}

void lightMood( LightS &l, const CourseLookS &look, MoodE mood )
{
    if ( !renderProfile().m_moods ) return;
    // The course's own time of day; at another one (a chosen tee time) that one's colours lead.
    const bool  native = mood == homeMood( look.m_theme );
    const float own = native ? 1.0f : 0.2f;
    switch ( look.m_theme )
    {
    case ThemeE::PARKLAND:
        // The park on a golden afternoon: a warm sun, blue in the shade, light green thrown up by the lawns.
        l.m_rich = 1.0f;
        l.m_sunColor = mixed( l.m_sunColor, { 1.36f, 1.10f, 0.76f }, 0.85f * own );
        l.m_skyAmbient = mixed( l.m_skyAmbient, { 0.46f, 0.56f, 0.74f }, 0.8f * own );
        l.m_groundAmbient = mixed( l.m_groundAmbient, { 0.36f, 0.38f, 0.21f }, own );
        l.m_zenith = mixed( l.m_zenith, { 0.20f, 0.47f, 0.88f }, 0.8f * own );
        l.m_horizon = mixed( l.m_horizon, { 0.96f, 0.89f, 0.76f }, 0.7f * own );
        l.m_fogColor = mixed( l.m_fogColor, { 0.88f, 0.86f, 0.76f }, 0.7f * own );
        l.m_shade = 0.12f;
        l.m_lowTint = { 0.95f, 1.0f, 1.06f };
        l.m_highTint = { 1.03f, 1.0f, 0.95f };
        l.m_grade = mixed( l.m_grade, { 1.02f, 1.0f, 0.97f }, own );
        l.m_saturation = 1.16f;
        l.m_cloudShadow = 0.34f;
        break;
    case ThemeE::LAKES:
        // The lakes on a clear morning: a silver sun, crisp air, cool blue in the shade that never gets dark.
        l.m_rich = 1.0f;
        if ( native ) liftSun( l, 27.0f * DegToRad );
        l.m_sunColor = mixed( l.m_sunColor, { 1.26f, 1.13f, 0.93f }, 0.85f * own );
        l.m_skyAmbient = mixed( l.m_skyAmbient, { 0.54f, 0.68f, 0.86f }, 0.8f * own );
        l.m_groundAmbient = mixed( l.m_groundAmbient, { 0.34f, 0.40f, 0.30f }, own );
        l.m_zenith = mixed( l.m_zenith, { 0.22f, 0.51f, 0.88f }, 0.8f * own );
        l.m_horizon = mixed( l.m_horizon, { 0.88f, 0.92f, 0.94f }, 0.7f * own );
        l.m_fogColor = mixed( l.m_fogColor, { 0.80f, 0.88f, 0.93f }, 0.7f * own );
        l.m_fogDensity *= 0.85f;
        l.m_mist *= 0.75f;
        l.m_shade = 0.16f;
        l.m_lowTint = { 0.94f, 1.0f, 1.07f };
        l.m_highTint = { 1.03f, 1.01f, 0.96f };
        l.m_saturation = 1.15f;
        l.m_cloudShadow = 0.30f;
        break;
    case ThemeE::LINKS:
        // The coast at noon: white sun, a wide sky from deep blue to sea green, silver-blue shade, a view to the horizon.
        l.m_rich = 1.0f;
        l.m_sunColor = mixed( l.m_sunColor, { 1.30f, 1.20f, 1.00f }, 0.85f * own );
        l.m_skyAmbient = mixed( l.m_skyAmbient, { 0.48f, 0.62f, 0.80f }, 0.8f * own );
        l.m_groundAmbient = mixed( l.m_groundAmbient, { 0.44f, 0.42f, 0.28f }, own );
        l.m_zenith = mixed( l.m_zenith, { 0.13f, 0.44f, 0.86f }, 0.85f * own );
        l.m_horizon = mixed( l.m_horizon, { 0.80f, 0.94f, 0.96f }, 0.8f * own );
        l.m_fogColor = mixed( l.m_fogColor, { 0.74f, 0.88f, 0.95f }, 0.8f * own );
        l.m_shade = 0.12f;
        l.m_lowTint = { 0.94f, 1.0f, 1.07f };
        l.m_highTint = { 1.02f, 1.01f, 0.97f };
        l.m_saturation = 1.16f;
        l.m_cloudShadow = 0.34f;
        break;
    case ThemeE::AUTUMN:
        // The beech woods in the evening: a golden sun under a clear blue sky. The leaves are the fire; the air stays
        // clear, the far hills blue, so that they stand out against it (a castle too).
        l.m_rich = 1.0f;
        if ( native ) liftSun( l, 17.0f * DegToRad );
        l.m_sunColor = mixed( l.m_sunColor, { 1.50f, 1.12f, 0.70f }, 0.9f * own );
        l.m_skyAmbient = mixed( l.m_skyAmbient, { 0.72f, 0.80f, 1.00f }, 0.9f * own );
        l.m_groundAmbient = mixed( l.m_groundAmbient, { 0.62f, 0.50f, 0.28f }, 0.8f * own );
        l.m_zenith = mixed( l.m_zenith, { 0.16f, 0.46f, 1.0f }, 0.95f * own );
        l.m_horizon = mixed( l.m_horizon, { 0.90f, 0.95f, 1.0f }, 0.95f * own );
        l.m_fogColor = mixed( l.m_fogColor, { 0.70f, 0.82f, 1.0f }, 0.9f * own );
        if ( native )
            l.m_fogDensity *= 0.55f, l.m_mist *= 0.5f, l.m_bloom = 1.0f, l.m_clouds = std::min( l.m_clouds, 0.32f );
        l.m_grade = mixed( l.m_grade, { 1.02f, 1.0f, 0.97f }, own );
        l.m_shade = 0.10f;
        l.m_lowTint = { 0.97f, 0.99f, 1.05f };
        l.m_highTint = { 1.03f, 1.0f, 0.95f };
        l.m_saturation = 1.02f;
        l.m_cloudShadow = 0.28f;
        break;
    case ThemeE::ALPINE:
        // High in the mountains at noon: thin air, a deep blue sky, a hard white sun, emerald meadows, blue shade.
        l.m_rich = 1.0f;
        l.m_sunColor = mixed( l.m_sunColor, { 1.20f, 1.11f, 0.96f }, 0.9f * own );
        l.m_skyAmbient = mixed( l.m_skyAmbient, { 0.40f, 0.54f, 0.82f }, 0.8f * own );
        l.m_groundAmbient = mixed( l.m_groundAmbient, { 0.30f, 0.38f, 0.24f }, own );
        l.m_zenith = mixed( l.m_zenith, { 0.07f, 0.31f, 0.80f }, 0.85f * own );
        l.m_horizon = mixed( l.m_horizon, { 0.68f, 0.85f, 0.99f }, 0.8f * own );
        l.m_fogColor = mixed( l.m_fogColor, { 0.62f, 0.78f, 0.98f }, 0.8f * own );
        l.m_shade = 0.12f;
        l.m_lowTint = { 0.94f, 0.99f, 1.08f };
        l.m_highTint = { 1.01f, 1.01f, 0.98f };
        l.m_grade = mixed( l.m_grade, { 1.01f, 1.0f, 0.99f }, own );
        l.m_saturation = 1.06f;
        l.m_cloudShadow = 0.36f;
        break;
    case ThemeE::ORCHARD:
        // The cherry orchard on a spring morning: a soft, light sun, a powder blue sky blushing at the horizon, lilac shade.
        l.m_rich = 1.0f;
        if ( native ) liftSun( l, 26.0f * DegToRad );
        l.m_sunColor = mixed( l.m_sunColor, { 1.17f, 1.08f, 1.00f }, 0.9f * own );
        l.m_skyAmbient = mixed( l.m_skyAmbient, { 0.64f, 0.66f, 0.86f }, 0.8f * own );
        l.m_groundAmbient = mixed( l.m_groundAmbient, { 0.42f, 0.42f, 0.32f }, own );
        l.m_zenith = mixed( l.m_zenith, { 0.34f, 0.58f, 0.94f }, 0.85f * own );
        l.m_horizon = mixed( l.m_horizon, { 1.0f, 0.88f, 0.90f }, 0.8f * own );
        l.m_fogColor = mixed( l.m_fogColor, { 0.95f, 0.87f, 0.92f }, 0.8f * own );
        l.m_fogDensity *= 0.9f;
        l.m_shade = 0.18f;
        l.m_lowTint = { 0.99f, 0.98f, 1.06f };
        l.m_highTint = { 1.02f, 1.0f, 0.99f };
        l.m_saturation = 1.12f;
        l.m_cloudShadow = 0.26f;
        break;
    case ThemeE::HEATH:
        // The heath in the late afternoon: low honey light over purple heather, a lavender sky with an apricot rim, violet haze.
        l.m_rich = 1.0f;
        l.m_sunColor = mixed( l.m_sunColor, { 1.42f, 1.08f, 0.78f }, 0.9f * own );
        l.m_skyAmbient = mixed( l.m_skyAmbient, { 0.56f, 0.56f, 0.82f }, 0.85f * own );
        l.m_groundAmbient = mixed( l.m_groundAmbient, { 0.40f, 0.33f, 0.30f }, own );
        l.m_zenith = mixed( l.m_zenith, { 0.28f, 0.45f, 0.88f }, 0.9f * own );
        l.m_horizon = mixed( l.m_horizon, { 0.98f, 0.87f, 0.81f }, 0.85f * own );
        l.m_fogColor = mixed( l.m_fogColor, { 0.78f, 0.74f, 0.92f }, 0.85f * own );
        l.m_shade = 0.12f;
        l.m_lowTint = { 0.99f, 0.97f, 1.07f };
        l.m_highTint = { 1.04f, 1.0f, 0.94f };
        l.m_saturation = 1.08f;
        l.m_cloudShadow = 0.36f;
        break;
    case ThemeE::VINEYARD:
        // The vintage above the river: honey light on gold leaves, a turquoise sky, cream over the hills, the valley blue.
        l.m_rich = 1.0f;
        l.m_sunColor = mixed( l.m_sunColor, { 1.42f, 1.14f, 0.76f }, 0.85f * own );
        l.m_skyAmbient = mixed( l.m_skyAmbient, { 0.50f, 0.62f, 0.76f }, 0.85f * own );
        l.m_groundAmbient = mixed( l.m_groundAmbient, { 0.44f, 0.38f, 0.22f }, own );
        l.m_zenith = mixed( l.m_zenith, { 0.17f, 0.50f, 0.82f }, 0.9f * own );
        l.m_horizon = mixed( l.m_horizon, { 0.98f, 0.95f, 0.87f }, 0.85f * own );
        l.m_fogColor = mixed( l.m_fogColor, { 0.76f, 0.86f, 0.92f }, 0.8f * own );
        l.m_fogDensity *= 0.8f;
        l.m_shade = 0.12f;
        l.m_lowTint = { 0.96f, 1.0f, 1.04f };
        l.m_highTint = { 1.04f, 1.01f, 0.94f };
        l.m_grade = mixed( l.m_grade, { 1.03f, 1.0f, 0.96f }, own );
        l.m_saturation = 1.12f;
        l.m_cloudShadow = 0.30f;
        break;
    default: break;   // minigolf and practice grounds keep the plain light
    }
}

void LightPost::init()
{
    const RenderProfileS &p = renderProfile();
    if ( p.m_contact > 0.0f ) m_contact = load( nullptr, ContactFs ), m_contactSoft = load( nullptr, ContactSoftFs );
    if ( p.m_contact > 0.0f || p.m_shafts > 0.0f ) m_distance = load( nullptr, DistanceFs );
    if ( p.m_shafts > 0.0f ) m_shaft = load( nullptr, ShaftFs );
    if ( p.m_moods )
    {
        m_sky = LoadMaterialDefault();
        m_sky.shader = load( SkyVs, SkyHeapsFs );
        bakeClouds();
    }
}

void LightPost::bakeClouds()
{
    // Drawn once by the GPU, then left as a texture that repeats, with smaller copies.
    const Shader    bake = load( nullptr, CloudBakeFs );
    RenderTexture2D t = LoadRenderTexture( CloudSize, CloudSize );
    const Texture2D white = { rlGetTextureIdDefault(), 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    fill( t, bake, white );
    UnloadShader( bake );
    GenTextureMipmaps( &t.texture );
    SetTextureFilter( t.texture, TEXTURE_FILTER_TRILINEAR );
    SetTextureWrap( t.texture, TEXTURE_WRAP_REPEAT );
    m_sky.maps[MATERIAL_MAP_DIFFUSE].texture = t.texture;
    rlUnloadFramebuffer( t.id );   // frees its depth too; the texture stays
}

void LightPost::shutdown()
{
    for ( Shader *s : { &m_distance, &m_contact, &m_contactSoft, &m_shaft, &m_sky.shader } )
        if ( s->id > 0 ) UnloadShader( *s ), *s = {};
    if ( m_sky.maps ) UnloadTexture( m_sky.maps[MATERIAL_MAP_DIFFUSE].texture );
    m_sky.maps = nullptr;
    for ( RenderTexture2D *t : { &m_halfDistance, &m_halfRaw, &m_half, &m_quarterA, &m_quarterB } )
        if ( t->id > 0 ) UnloadRenderTexture( *t ), *t = {};
}

void LightPost::ensure( int w, int h )
{
    constexpr int Four = PIXELFORMAT_UNCOMPRESSED_R16G16B16A16, One = PIXELFORMAT_UNCOMPRESSED_R16,
                  Bytes = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    auto          make = [&]( RenderTexture2D &t, int tw, int th, int format )
    {
        tw = std::max( tw, 8 ), th = std::max( th, 8 );
        if ( t.id > 0 && t.texture.width == tw && t.texture.height == th ) return;
        if ( t.id > 0 ) UnloadRenderTexture( t );
        t = target( tw, th, format );
    };
    make( m_halfDistance, w / 2, h / 2, One );
    if ( m_halfDistance.id == 0 ) make( m_halfDistance, w / 2, h / 2, Four );
    SetTextureFilter( m_halfDistance.texture, TEXTURE_FILTER_POINT );
    if ( m_contact.id > 0 ) make( m_halfRaw, w / 2, h / 2, Four ), make( m_half, w / 2, h / 2, Four );
    if ( m_shaft.id > 0 ) make( m_quarterA, w / 4, h / 4, Bytes ), make( m_quarterB, w / 4, h / 4, Bytes );
}

void LightPost::render( const Texture2D &depth, const Camera3D &camera, const LightS &light, int quality )
{
    m_contactOut = m_shaftOut = {};
    if ( light.m_rich <= 0.0f || depth.id == 0 || quality < 1 ) return;
    if ( m_distance.id == 0 ) return;
    ensure( depth.width, depth.height );
    if ( m_halfDistance.id == 0 ) return;
    const float   aspect = static_cast<float>( depth.width ) / static_cast<float>( std::max( depth.height, 1 ) );
    const float   tanHalf = std::tan( camera.fovy * 0.5f * DegToRad );
    const Vector4 lens = { NearPlane, FarPlane, 0.5f / tanHalf, 1.0f / aspect };
    SetShaderValue( m_distance, uniformAt( m_distance, "lens" ), &lens, SHADER_UNIFORM_VEC4 );
    fill( m_halfDistance, m_distance, depth );
    if ( m_contact.id > 0 && m_halfRaw.id > 0 && m_half.id > 0 )
    {
        SetShaderValue( m_contact, uniformAt( m_contact, "lens" ), &lens, SHADER_UNIFORM_VEC4 );
        fill( m_halfRaw, m_contact, m_halfDistance.texture );
        fill( m_half, m_contactSoft, m_halfRaw.texture );
        m_contactOut = m_half.texture;
    }
    if ( quality < 2 || m_shaft.id == 0 || m_quarterA.id == 0 || m_quarterB.id == 0 ) return;
    // Where the sun stands in the picture; no shafts when it is far outside or behind.
    const Vector3 f = Vector3Normalize( camera.target - camera.position ),
                  r = Vector3Normalize( Vector3CrossProduct( f, camera.up ) ), u = Vector3CrossProduct( r, f ),
                  s = Vector3Normalize( light.m_sunDir );
    const float   ahead = Vector3DotProduct( s, f );
    if ( ahead < 0.1f ) return;
    const Vector2 at = { Vector3DotProduct( s, r ) / ( ahead * tanHalf * aspect ),
                         Vector3DotProduct( s, u ) / ( ahead * tanHalf ) };   // -1..1
    const float   beyond = std::max( std::max( std::fabs( at.x ), std::fabs( at.y ) ) - 1.0f, 0.0f );
    const float k = ( 1.0f - smooth01( beyond / 0.7f ) ) * ( 0.55f + 0.7f * std::min( light.m_mist, 1.0f ) ) *
                    ( 1.0f - 0.8f * light.m_rain ) * ( 1.0f - light.m_night ) * renderProfile().m_shafts * light.m_rich;
    if ( k < 0.02f ) return;
    const Vector3 sunAt = { 0.5f + 0.5f * at.x, 0.5f + 0.5f * at.y, 1.0f / aspect };
    float         second = 0.0f;
    SetShaderValue( m_shaft, uniformAt( m_shaft, "sunAt" ), &sunAt, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_shaft, uniformAt( m_shaft, "second" ), &second, SHADER_UNIFORM_FLOAT );
    fill( m_quarterA, m_shaft, m_halfDistance.texture );
    second = 1.0f;
    SetShaderValue( m_shaft, uniformAt( m_shaft, "second" ), &second, SHADER_UNIFORM_FLOAT );
    fill( m_quarterB, m_shaft, m_quarterA.texture );
    m_shaftOut = m_quarterB.texture;
    m_shaftColor = mixed( light.m_sunColor, { 1.12f, 1.08f, 0.98f }, 0.6f ) * ( 0.46f * k );
}

}   // namespace evergreen
