/**
 * @file Shaders.h
 * @brief Every GLSL program of the game, written once for both dialects: GLSL 330 (desktop) and GLSL ES 3.00
 *        (Android). shaderSource() puts the prelude (#version, precision) in front of a body; the bodies use only
 *        what both dialects have (in/out, texture(), fwidth, gl_FrontFacing, int uniforms, constant arrays,
 *        mat4 instance attributes). Notes where a fallback is needed are marked "ES:".
 *
 * Programs: the lit vertex stages (plain, instanced, skinned) share one fragment stage with modes (LitMode in
 * Renderer.h); the sky; the depth pass; the post-processing (bright pass, blur, composite with tone curve).
 *
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace evergreen
{

/** @brief The dialect the shaders are compiled for. */
enum class GlslE
{
    DESKTOP_330,   ///< #version 330 (Windows, Linux, the Steam Deck)
    ES_300         ///< #version 300 es (Android, GLES 3)
};

/**
 * @brief A complete shader source: the prelude for the dialect, then the body.
 * @param[in] dialect  which GLSL
 * @param[in] body     the program's text without a #version line
 * @return the source
 */
inline std::string shaderSource( GlslE dialect, const char *body )
{
    std::string s = dialect == GlslE::ES_300 ? "#version 300 es\nprecision highp float;\nprecision highp int;\n"
                                             : "#version 330\n";
    return s + body;
}

/// The varyings every lit vertex stage writes and the lit fragment stage reads.
#define EVERGREEN_LIT_VARYINGS                                                                                         \
    "out vec3 fragPos;\nout vec3 fragNormal;\nout vec4 fragColor;\nout vec2 fragUv;\nout vec2 fragUv2;\nout vec3 "     \
    "objPos;\nout float fragTint;\n"

/** @brief Vertex stage of the scenery (mode 6: the flag's cloth waves). */
inline const char *LitVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
in vec2 vertexTexCoord2;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform int mode;
uniform float time;
uniform vec3 windSway;
)" EVERGREEN_LIT_VARYINGS R"(
void main()
{
    vec3 p = vertexPosition;
    vec3 nrm = vertexNormal;
    if ( mode == 6 )
    {
        // The flag: waves run from the pole (uv.x 0) to the free end, stronger with the wind.
        float u = vertexTexCoord.x;
        float w = 0.25 + windSway.z;
        p.z += sin( time * 7.0 - u * 6.0 ) * 0.06 * u * w + sin( time * 11.0 - u * 9.0 + vertexTexCoord.y * 2.0 ) * 0.02 * u * w;
        p.y += sin( time * 5.0 - u * 4.0 ) * 0.015 * u;
    }
    vec4 wp = matModel * vec4( p, 1.0 );
    fragPos = wp.xyz;
    objPos = vertexPosition;
    fragNormal = normalize( mat3( matNormal ) * nrm );
    fragColor = vertexColor;
    fragUv = vertexTexCoord;
    fragUv2 = vertexTexCoord2;
    fragTint = 0.0;
    gl_Position = mvp * vec4( p, 1.0 );
}
)";

/**
 * @brief Vertex stage of instanced meshes (the trees): one transform per instance; they sway in the wind, the higher
 *        the more, each on its own beat; fragTint gives each its own shade.
 */
inline const char *InstVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
in mat4 instanceTransform;
uniform mat4 mvp;
uniform mat4 matModel;
uniform float time;
uniform vec3 windSway;
)" EVERGREEN_LIT_VARYINGS R"(
void main()
{
    vec4 wp = instanceTransform * vec4( vertexPosition, 1.0 );
    vec3 base = instanceTransform[3].xyz;
    float h = max( vertexPosition.y, 0.0 );
    float phase = base.x * 0.13 + base.z * 0.07;
    float gust = 0.6 + 0.4 * sin( time * 0.35 - ( base.x * windSway.x + base.z * windSway.y ) * 0.02 );
    float swing = sin( time * 1.3 + phase ) * 0.7 + sin( time * 2.3 + phase * 1.7 ) * 0.3;
    float bend = h * h * ( 0.25 + 0.75 * windSway.z ) * 0.35;
    wp.xz += windSway.xy * bend * gust * ( 0.6 + 0.4 * swing );
    wp.x += sin( time * 2.7 + phase * 3.0 + vertexPosition.x * 4.0 ) * 0.04 * h;
    fragPos = wp.xyz;
    objPos = vertexPosition;
    fragNormal = normalize( mat3( instanceTransform ) * vertexNormal );
    fragColor = vertexColor;
    fragUv = vertexTexCoord;
    fragUv2 = vec2( 0.0 );
    fragTint = fract( sin( dot( base.xz, vec2( 12.9898, 78.233 ) ) ) * 43758.5453 );
    gl_Position = mvp * vec4( wp.xyz, 1.0 );
}
)";

/** @brief Vertex stage of the golfer: skinned by the bones (ES: 128 mat4 uniforms fit GLES 3's minimum of 256 vec4s
 *         only with fewer bones; the Quaternius rig has 65, so the array could shrink to 72 there). */
inline const char *SkinVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
in vec4 vertexBoneIds;
in vec4 vertexBoneWeights;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 boneMatrices[72];
)" EVERGREEN_LIT_VARYINGS R"(
void main()
{
    mat4 skin = boneMatrices[int( vertexBoneIds.x )] * vertexBoneWeights.x +
                boneMatrices[int( vertexBoneIds.y )] * vertexBoneWeights.y +
                boneMatrices[int( vertexBoneIds.z )] * vertexBoneWeights.z +
                boneMatrices[int( vertexBoneIds.w )] * vertexBoneWeights.w;
    vec4 pos = skin * vec4( vertexPosition, 1.0 );
    vec3 nrm = normalize( mat3( skin ) * vertexNormal );
    objPos = vertexPosition;
    fragPos = vec3( matModel * pos );
    fragNormal = normalize( mat3( matNormal ) * nrm );
    fragColor = vec4( 1.0 );
    fragUv = vertexTexCoord;
    fragUv2 = vec2( 0.0 );
    fragTint = 0.0;
    gl_Position = mvp * pos;
}
)";

/**
 * @brief Fragment stage of everything lit. Modes (LitModeE): 0 plain, 1 terrain (grass, stripes, sand), 2 the golfer's
 *        body (clothes by the rest pose's position, the face from the texture), 3 foliage and bark, 4 water, 5 unlit
 *        (markers), 6 the flag's cloth, 7 a soft dark decal (the ball's shadow).
 */
inline const char *LitFs = R"(
in vec3 fragPos;
in vec3 fragNormal;
in vec4 fragColor;
in vec2 fragUv;
in vec2 fragUv2;
in vec3 objPos;
in float fragTint;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform int mode;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform vec3 camPos;
uniform float time;
uniform vec3 skyZenith;
uniform vec3 skyHorizon;
uniform vec3 shirtColor;
uniform vec3 trousersColor;
uniform vec3 shoesColor;
uniform vec3 skinColor;
uniform sampler2D shadowMap;
uniform mat4 lightVP;
uniform float shadowOn;
uniform float shadowTexel;
uniform vec3 cloudShadow;
out vec4 finalColor;

float hash( vec2 p ) { return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 ); }
float noise( vec2 p )
{
    vec2 i = floor( p ), f = fract( p );
    f = f * f * ( 3.0 - 2.0 * f );
    return mix( mix( hash( i ), hash( i + vec2( 1.0, 0.0 ) ), f.x ), mix( hash( i + vec2( 0.0, 1.0 ) ), hash( i + vec2( 1.0, 1.0 ) ), f.x ), f.y );
}
float shadowTap( vec2 uv, float z )
{
    vec2 t = uv / shadowTexel - 0.5;
    vec2 f = fract( t );
    vec2 b = ( floor( t ) + 0.5 ) * shadowTexel;
    float s00 = z > texture( shadowMap, b ).r ? 0.0 : 1.0;
    float s10 = z > texture( shadowMap, b + vec2( shadowTexel, 0.0 ) ).r ? 0.0 : 1.0;
    float s01 = z > texture( shadowMap, b + vec2( 0.0, shadowTexel ) ).r ? 0.0 : 1.0;
    float s11 = z > texture( shadowMap, b + vec2( shadowTexel ) ).r ? 0.0 : 1.0;
    return mix( mix( s00, s10, f.x ), mix( s01, s11, f.x ), f.y );
}
float sunShadow( vec3 n )
{
    float sh = 1.0;
    if ( shadowOn > 0.5 )
    {
        vec4 lp = lightVP * vec4( fragPos, 1.0 );
        vec3 q = lp.xyz / lp.w * 0.5 + 0.5;
        if ( q.x > 0.0 && q.x < 1.0 && q.y > 0.0 && q.y < 1.0 && q.z < 1.0 )
        {
            float bias = 0.00025 + 0.0012 * ( 1.0 - max( dot( n, sunDir ), 0.0 ) );
            float z = q.z - bias, o = 0.9 * shadowTexel;
            float lit = shadowTap( q.xy + vec2( -o, -o ), z ) + shadowTap( q.xy + vec2( o, -o ), z ) +
                        shadowTap( q.xy + vec2( -o, o ), z ) + shadowTap( q.xy + vec2( o, o ), z );
            vec2 e = min( q.xy, 1.0 - q.xy );
            sh = mix( 1.0, lit * 0.25, smoothstep( 0.0, 0.15, min( e.x, e.y ) ) );
        }
    }
    if ( cloudShadow.z > 0.0 )
    {
        vec2 cp = fragPos.xz * 0.005 + cloudShadow.xy;
        float c = noise( cp ) * 0.65 + noise( cp * 2.7 + 3.0 ) * 0.35;
        sh *= 1.0 - cloudShadow.z * smoothstep( 0.45, 0.7, c );
    }
    return sh;
}

void main()
{
    if ( mode == 5 )
    {
        finalColor = vec4( fragColor.rgb * colDiffuse.rgb, fragColor.a * colDiffuse.a );
        return;
    }
    if ( mode == 7 )
    {
        // A soft round shadow: uv from -1 to 1 across the disc.
        float r = length( fragUv * 2.0 - 1.0 );
        finalColor = vec4( 0.0, 0.0, 0.0, ( 1.0 - smoothstep( 0.3, 1.0, r ) ) * colDiffuse.a );
        return;
    }
    vec3 n = normalize( fragNormal );
    if ( !gl_FrontFacing ) n = -n;
    vec3 v = normalize( camPos - fragPos );
    vec3 base = fragColor.rgb * colDiffuse.rgb;
    float spec = 0.0;
    float specPow = 16.0;
    float wrap = 0.0;

    if ( mode == 1 )
    {
        // Grass: blotches of lighter and darker green at three sizes, the mowing stripes (uv: stripe coordinate,
        // how much they show), sand with grain (uv2.x), the green's fine short grass (uv2.y).
        vec2 p = fragPos.xz;
        float g = noise( p * 0.06 ) * 0.5 + noise( p * 0.45 ) * 0.3 + noise( p * 3.1 ) * 0.2;
        float sand = fragUv2.x, fine = fragUv2.y;
        base *= mix( 0.86 + 0.24 * g, 0.95 + 0.08 * g, fine );
        float s = fragUv.x;
        float fw = max( fwidth( s ), 1e-4 );
        float band = smoothstep( -fw, fw, sin( s * 3.14159 ) );
        // Seen from the side the stripes are lighter and darker: the grass leans towards or away from the eye.
        float lean = 0.5 + 0.5 * abs( dot( normalize( vec2( v.x, v.z ) + vec2( 1e-4 ) ), vec2( 0.0, 1.0 ) ) );
        base *= 1.0 + ( band - 0.5 ) * 0.16 * fragUv.y * lean * ( 1.0 - sand );
        // Blades: a fine speckle that fades with distance.
        float d = length( camPos - fragPos );
        float blade = hash( floor( p * 22.0 ) );
        base *= 1.0 + ( blade - 0.5 ) * 0.12 * ( 1.0 - smoothstep( 6.0, 30.0, d ) ) * ( 1.0 - sand );
        if ( sand > 0.01 )
        {
            float grain = hash( floor( p * 40.0 ) ) * 0.5 + noise( p * 1.7 ) * 0.5;
            vec3 sandCol = vec3( 0.93, 0.84, 0.66 ) * ( 0.92 + 0.12 * grain );
            base = mix( base, sandCol, sand );
            spec = 0.05 * sand;
        }
        wrap = 0.15;
    }
    if ( mode == 2 )
    {
        // The golfer: a cap of skin where the face is (the texture), shirt on the chest and upper arms, the forearms
        // and hands in skin, trousers, shoes. Positions are the rest pose's (a T-pose, 1.8 m).
        float y = objPos.y, ax = abs( objPos.x );
        vec3 tex = texture( texture0, fragUv ).rgb;
        if ( y > 1.50 + 0.6 * max( ax - 0.07, 0.0 ) )
            base = tex;
        else if ( ax > 0.42 )
            base = skinColor * ( 0.92 + 0.1 * tex.r );
        else if ( y < 0.15 )
            base = shoesColor;
        else if ( y < 0.98 )
            base = trousersColor * ( 0.94 + 0.08 * noise( objPos.xy * 80.0 ) );
        else
        {
            base = shirtColor * ( 0.94 + 0.08 * noise( objPos.xy * 90.0 ) );
            if ( y > 1.44 && ax < 0.06 && objPos.z > 0.02 ) base = mix( base, vec3( 1.0 ), 0.6 );   // the collar
        }
        spec = 0.12;
        specPow = 24.0;
        wrap = 0.25;
    }
    if ( mode == 3 )
    {
        // Foliage: each tree its own shade, sunlit tops warmer; light shines through the leaves' edges.
        base *= 0.85 + 0.3 * fragTint;
        base = mix( base, base * vec3( 1.08, 1.04, 0.82 ), fragTint * 0.5 );
        base *= 0.9 + 0.2 * noise( fragPos.xz * 1.3 + fragPos.y );
        wrap = 0.45;
    }
    if ( mode == 6 )
        wrap = 0.6;

    float ndl = max( ( dot( n, sunDir ) + wrap ) / ( 1.0 + wrap ), 0.0 );
    float sh = sunShadow( n );
    vec3 amb = mix( groundAmbient, skyAmbient, n.y * 0.5 + 0.5 );
    vec3 col = base * ( amb * mix( 0.75, 1.0, sh ) + sunColor * ndl * sh );
    if ( mode == 3 )
    {
        float through = pow( max( dot( -v, sunDir ), 0.0 ), 4.0 ) * 0.35;
        col += base * sunColor * through * sh;
    }
    vec3 h = normalize( v + sunDir );
    col += sunColor * pow( max( dot( n, h ), 0.0 ), specPow ) * spec * sh;

    if ( mode == 4 )
    {
        // Water: ripples from two drifting noises; the sky mirrored by Fresnel; a sun glint that blooms; shallow at
        // the banks (uv.x: depth), where it turns see-through.
        vec2 p = fragPos.xz;
        float e = 0.15;
        float n0 = noise( p * 0.9 + vec2( time * 0.25, time * 0.18 ) ) + 0.5 * noise( p * 2.3 - vec2( time * 0.4, 0.0 ) );
        float nx = noise( ( p + vec2( e, 0.0 ) ) * 0.9 + vec2( time * 0.25, time * 0.18 ) ) + 0.5 * noise( ( p + vec2( e, 0.0 ) ) * 2.3 - vec2( time * 0.4, 0.0 ) );
        float nz = noise( ( p + vec2( 0.0, e ) ) * 0.9 + vec2( time * 0.25, time * 0.18 ) ) + 0.5 * noise( ( p + vec2( 0.0, e ) ) * 2.3 - vec2( time * 0.4, 0.0 ) );
        vec3 wn = normalize( vec3( ( n0 - nx ) * 0.35, 1.0, ( n0 - nz ) * 0.35 ) );
        float depth = fragUv.x;
        float fres = 0.04 + 0.96 * pow( 1.0 - max( dot( wn, v ), 0.0 ), 5.0 );
        vec3 r = reflect( -v, wn );
        vec3 sky = mix( mix( skyZenith, skyHorizon, 0.45 ), skyZenith, clamp( r.y * 2.0, 0.0, 1.0 ) ) * 0.9;
        vec3 deep = vec3( 0.04, 0.17, 0.22 ), shallow = vec3( 0.16, 0.36, 0.32 );
        vec3 body = mix( shallow, deep, smoothstep( 0.0, 1.4, depth ) ) * ( amb + sunColor * 0.5 * sh );
        col = mix( body, sky, fres * 0.75 );
        float glint = pow( max( dot( r, sunDir ), 0.0 ), 220.0 );
        col += sunColor * glint * 5.0 * sh;
        float alpha = clamp( smoothstep( 0.0, 0.5, depth ) * 0.85 + fres * 0.3, 0.0, 1.0 );
        float dist = length( fragPos - camPos );
        col = mix( col, fogColor, clamp( 1.0 - exp( -dist * fogDensity ), 0.0, 1.0 ) );
        finalColor = vec4( col, alpha );
        return;
    }
    float dist = length( fragPos - camPos );
    float f = 1.0 - exp( -dist * fogDensity );
    // The haze is lighter towards the sun.
    vec3 haze = fogColor + sunColor * 0.12 * pow( max( dot( -v, sunDir ), 0.0 ), 6.0 );
    col = mix( col, haze, clamp( f, 0.0, 1.0 ) );
    finalColor = vec4( col, fragColor.a * colDiffuse.a );
}
)";

/** @brief Vertex stage of the sky dome (centred on the camera). */
inline const char *SkyVs = R"(
in vec3 vertexPosition;
uniform mat4 mvp;
out vec3 dir;
void main()
{
    dir = vertexPosition;
    gl_Position = mvp * vec4( vertexPosition, 1.0 );
}
)";

/** @brief Fragment stage of the sky: a soft gradient, the sun with its warm halo, a few fair-weather clouds. */
inline const char *SkyFs = R"(
in vec3 dir;
uniform vec3 sunDir;
uniform vec3 zenith;
uniform vec3 horizon;
uniform vec3 fogColor;
uniform float clouds;
uniform vec2 drift;
out vec4 finalColor;
float hash( vec2 p ) { return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 ); }
float noise( vec2 p )
{
    vec2 i = floor( p ), f = fract( p );
    f = f * f * ( 3.0 - 2.0 * f );
    return mix( mix( hash( i ), hash( i + vec2( 1, 0 ) ), f.x ), mix( hash( i + vec2( 0, 1 ) ), hash( i + vec2( 1, 1 ) ), f.x ), f.y );
}
float fbm( vec2 p )
{
    float s = 0.0, a = 0.5;
    for ( int i = 0; i < 5; ++i ) { s += a * noise( p ); p = p * 2.03 + 7.1; a *= 0.5; }
    return s;
}
void main()
{
    vec3 d = normalize( dir );
    float h = max( d.y, 0.0 );
    vec3 col = mix( horizon, zenith, pow( h, 0.5 ) );
    float s = max( dot( d, sunDir ), 0.0 );
    col += vec3( 1.0, 0.85, 0.6 ) * ( pow( s, 1200.0 ) * 8.0 + pow( s, 60.0 ) * 0.35 + pow( s, 5.0 ) * 0.18 );
    if ( d.y > 0.0 )
    {
        vec2 uv = d.xz / ( d.y + 0.12 ) * 0.8 + drift;
        float c = smoothstep( 0.52 - 0.3 * clouds, 0.82 - 0.2 * clouds, fbm( uv ) );
        vec3 cloud = mix( vec3( 0.97, 0.93, 0.90 ), vec3( 1.0, 0.92, 0.78 ), pow( s, 3.0 ) );
        cloud *= 0.85 + 0.15 * fbm( uv * 2.0 + 3.0 );
        col = mix( col, cloud, c * 0.8 * smoothstep( 0.03, 0.25, d.y ) );
    }
    col = mix( col, fogColor, 1.0 - smoothstep( -0.03, 0.08, d.y ) );
    finalColor = vec4( col, 1.0 );
}
)";

/** @brief The shadow pass: depth only. */
inline const char *DepthFs = R"(
out vec4 finalColor;
void main()
{
    finalColor = vec4( 1.0 );
}
)";

/** @brief Post: the bloom's source at a quarter (soft knee over a threshold). */
inline const char *BrightFs = R"(
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec2 texel;
uniform float threshold;
void main()
{
    vec3 c = 0.25 * ( texture( texture0, fragTexCoord + vec2( -1.0, -1.0 ) * texel ).rgb + texture( texture0, fragTexCoord + vec2( 1.0, -1.0 ) * texel ).rgb +
                      texture( texture0, fragTexCoord + vec2( -1.0, 1.0 ) * texel ).rgb + texture( texture0, fragTexCoord + vec2( 1.0, 1.0 ) * texel ).rgb );
    float l = dot( c, vec3( 0.2126, 0.7152, 0.0722 ) );
    const float knee = 0.4;
    float soft = clamp( l - threshold + knee, 0.0, 2.0 * knee );
    soft = soft * soft / ( 4.0 * knee );
    finalColor = vec4( c * ( max( soft, l - threshold ) / max( l, 1e-4 ) ) * 0.6, 1.0 );
}
)";

/** @brief Post: a Gaussian blur in one direction (9 taps). */
inline const char *BlurFs = R"(
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec2 stepUv;
void main()
{
    const float w[5] = float[]( 0.227, 0.195, 0.122, 0.054, 0.016 );
    vec3 c = texture( texture0, fragTexCoord ).rgb * w[0];
    for ( int i = 1; i < 5; ++i )
        c += ( texture( texture0, fragTexCoord + stepUv * float( i ) ).rgb + texture( texture0, fragTexCoord - stepUv * float( i ) ).rgb ) * w[i];
    finalColor = vec4( c, 1.0 );
}
)";

/**
 * @brief Post: onto the screen: FXAA, the bloom, a gentle filmic tone curve, a warm grade and a soft vignette (the
 *        cosy look).
 */
inline const char *CompositeFs = R"(
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform sampler2D bloom;
uniform vec2 texel;
uniform float bloomStrength;
uniform float toneMap;
uniform vec3 grade;
vec3 tone( vec3 c )
{
    c *= 1.05;
    float l = dot( c, vec3( 0.2126, 0.7152, 0.0722 ) );
    const float k = 0.75;
    float lt = l < k ? l : k + ( 1.0 - k ) * ( 1.0 - exp( -( l - k ) / ( 1.0 - k ) ) );
    c *= lt / max( l, 1e-5 );
    float m = max( c.r, max( c.g, c.b ) );
    if ( m > 1.0 ) c = mix( c / m, vec3( 1.0 ), clamp( ( m - 1.0 ) * 0.6, 0.0, 1.0 ) );
    return c;
}
vec3 fxaa( vec2 uv )
{
    vec3 nw = texture( texture0, uv + vec2( -1.0, -1.0 ) * texel ).rgb;
    vec3 ne = texture( texture0, uv + vec2( 1.0, -1.0 ) * texel ).rgb;
    vec3 sw = texture( texture0, uv + vec2( -1.0, 1.0 ) * texel ).rgb;
    vec3 se = texture( texture0, uv + vec2( 1.0, 1.0 ) * texel ).rgb;
    vec3 m = texture( texture0, uv ).rgb;
    vec3 luma = vec3( 0.299, 0.587, 0.114 );
    float lnw = dot( nw, luma ), lne = dot( ne, luma ), lsw = dot( sw, luma ), lse = dot( se, luma ), lm = dot( m, luma );
    float lmin = min( lm, min( min( lnw, lne ), min( lsw, lse ) ) );
    float lmax = max( lm, max( max( lnw, lne ), max( lsw, lse ) ) );
    vec2 dir = vec2( -( ( lnw + lne ) - ( lsw + lse ) ), ( lnw + lsw ) - ( lne + lse ) );
    float reduce = max( ( lnw + lne + lsw + lse ) * 0.03125, 1.0 / 128.0 );
    float rcp = 1.0 / ( min( abs( dir.x ), abs( dir.y ) ) + reduce );
    dir = clamp( dir * rcp, vec2( -8.0 ), vec2( 8.0 ) ) * texel;
    vec3 a = 0.5 * ( texture( texture0, uv + dir * ( 1.0 / 3.0 - 0.5 ) ).rgb + texture( texture0, uv + dir * ( 2.0 / 3.0 - 0.5 ) ).rgb );
    vec3 b = a * 0.5 + 0.25 * ( texture( texture0, uv - dir * 0.5 ).rgb + texture( texture0, uv + dir * 0.5 ).rgb );
    float lb = dot( b, luma );
    return lb < lmin || lb > lmax ? a : b;
}
void main()
{
    vec2 uv = fragTexCoord;
    vec3 col = fxaa( uv );
    col += texture( bloom, uv ).rgb * bloomStrength;
    if ( toneMap > 0.5 ) col = tone( col );
    col *= grade;
    float l = dot( col, vec3( 0.2126, 0.7152, 0.0722 ) );
    col = mix( vec3( l ), col, 1.08 );
    vec2 q = uv - 0.5;
    col *= 1.0 - 0.28 * smoothstep( 0.35, 0.85, length( q * vec2( 1.2, 1.0 ) ) );
    finalColor = vec4( clamp( col, 0.0, 1.0 ), 1.0 );
}
)";

}   // namespace evergreen
