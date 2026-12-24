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
    // ES: sampler2D defaults to lowp in a fragment stage, which would crush the shadow map's depth and the masks.
    std::string s = dialect == GlslE::ES_300
                        ? "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp sampler2DShadow;\n#define EVERGREEN_PACKED_BONES\n"
                        : "#version 330\n";
    return s + body;
}

/** @return the dialect this build's raylib wants: GLSL ES 3.00 when raylib runs on GLES (Android, EVERGREEN_GLES) */
inline GlslE defaultGlsl()
{
#if defined( EVERGREEN_GLES )
    return GlslE::ES_300;
#else
    return GlslE::DESKTOP_330;
#endif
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
    float height = length( instanceTransform[1].xyz );
    float tall = clamp( height / 12.0, 0.12, 1.5 );
    float bend = h * h * ( 0.25 + 0.75 * windSway.z ) * 0.35 * tall;
    wp.xz += windSway.xy * bend * gust * ( 0.6 + 0.4 * swing );
    wp.x += sin( time * 2.7 + phase * 3.0 + vertexPosition.x * 4.0 ) * 0.04 * h * tall;
    if ( height < 1.2 )
    {
        // Grass, reeds, flowers: the blades lean with the wind and flutter in waves running downwind.
        float wave = sin( time * 2.1 - ( base.x * windSway.x + base.z * windSway.y ) * 0.35 + phase );
        wp.xz += windSway.xy * h * height * ( 0.08 + 0.32 * windSway.z ) * ( 0.75 + 0.25 * wave ) * gust;
        wp.xz += vec2( windSway.y, -windSway.x ) * sin( time * 4.3 + phase * 5.0 ) * 0.03 * h * height * windSway.z;
    }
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

/** @brief Vertex stage of the golfer: skinned by the bones (ES: packed as 3 rows per bone, see the prelude's define). */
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
#ifdef EVERGREEN_PACKED_BONES
// ES: the bones as 3 rows each (216 vec4s; 72 mat4s would be 288 and GLES 3 only promises 256). raylib's ES upload packs them.
uniform vec4 boneMatrices[216];
mat4 bone( int i )
{
    vec4 a = boneMatrices[i * 3], b = boneMatrices[i * 3 + 1], c = boneMatrices[i * 3 + 2];
    return mat4( a.x, b.x, c.x, 0.0, a.y, b.y, c.y, 0.0, a.z, b.z, c.z, 0.0, a.w, b.w, c.w, 1.0 );
}
#else
uniform mat4 boneMatrices[72];
mat4 bone( int i ) { return boneMatrices[i]; }
#endif
)" EVERGREEN_LIT_VARYINGS R"(
void main()
{
    mat4 skin = bone( int( vertexBoneIds.x ) ) * vertexBoneWeights.x + bone( int( vertexBoneIds.y ) ) * vertexBoneWeights.y +
                bone( int( vertexBoneIds.z ) ) * vertexBoneWeights.z + bone( int( vertexBoneIds.w ) ) * vertexBoneWeights.w;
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
 *        (markers), 6 the flag's cloth, 7 a soft dark decal (the ball's shadow), 8 the hole's ground (masks from a
 *        texture, baked tree shade), 9 a lamp (dark glass by day, lit warm at dusk: weatherFx.w). seasonLook brings
 *        winter's snow (ground, foliage), the frost on the mown grass, the ice at the ponds' banks and spring's fresh
 *        green; waterHint the brighter shore band while aiming near water.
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
uniform sampler2DShadow shadowCmp;   // the same map through a comparing, filtering sampler (Renderer: slot 15)
uniform float shadowHw;              // 1: shadowCmp is bound (one fetch a tap instead of four)
uniform mat4 lightVP;
uniform float shadowOn;
uniform float shadowTexel;
uniform vec3 cloudShadow;
uniform sampler2D groundMask;
uniform vec4 groundRect;
uniform vec4 greenFrame;
uniform float detail;
uniform vec2 mist;
uniform vec3 fairCol;
uniform vec3 greenCol;
uniform vec4 groundTheme;
uniform vec4 waterLook;
uniform vec2 clipPlane;      // x > 0.5: drop what lies under y (the water's mirror)
uniform float mirrored;      // the mirror pass: the faces' winding is turned round
uniform sampler2D reflectTex;
uniform vec4 reflectInfo;    // x the mirror is there, y its water level, zw 1 / the frame's size
uniform sampler2D detailTex; // painted brush detail: r turf, g meadow, b sand, a rock (tools/make_textures.py)
uniform sampler2D natureTex; // r bark, g leaves, b water ripples, a blossom
uniform float texDetail;     // the painted detail is loaded
uniform float backFog;       // the backdrop's haze factor
uniform float shadeLift;     // more of the sky's light where the sun does not reach (LightS::m_shade)
uniform vec4 weatherFx;      // x rain falling, y wet grass, z the rainbow, w the evening's dusk (Weather.h)
uniform vec4 seasonLook;     // x snow lying, y frost on the mown grass, z ice at the banks, w fresh spring green (Season.h)
uniform float lawnSnow;      // winter in the clubhouse garden: the mown lawn lies under snow too 0..1 (Season.h)
uniform float waterHint;     // water near the line of play while aiming: the shore band brighter, glinting (WaterHint.h)
uniform vec4 landLook;       // x the heather's bloom, y the heather russet (autumn), z sandy paths and sand scrapes (the heath), w the river's current
uniform vec2 flowDir;        // the current's direction (x, z)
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
    // The hardware compares the four texels round uv and filters them bilinearly: the same as the four taps below.
    if ( shadowHw > 0.5 ) return texture( shadowCmp, vec3( uv, z ) );
    vec2 t = uv / shadowTexel - 0.5;
    vec2 f = fract( t );
    vec2 b = ( floor( t ) + 0.5 ) * shadowTexel;
    float s00 = z > texture( shadowMap, b ).r ? 0.0 : 1.0;
    float s10 = z > texture( shadowMap, b + vec2( shadowTexel, 0.0 ) ).r ? 0.0 : 1.0;
    float s01 = z > texture( shadowMap, b + vec2( 0.0, shadowTexel ) ).r ? 0.0 : 1.0;
    float s11 = z > texture( shadowMap, b + vec2( shadowTexel ) ).r ? 0.0 : 1.0;
    return mix( mix( s00, s10, f.x ), mix( s01, s11, f.x ), f.y );
}
// The shadow map: x lit 0..1, y how much the map covers this point (it fades out at its border).
vec2 mapShadow( vec3 n )
{
    if ( shadowOn < 0.5 ) return vec2( 1.0, 0.0 );
    vec4 lp = lightVP * vec4( fragPos, 1.0 );
    vec3 q = lp.xyz / lp.w * 0.5 + 0.5;
    if ( q.x <= 0.0 || q.x >= 1.0 || q.y <= 0.0 || q.y >= 1.0 || q.z >= 1.0 ) return vec2( 1.0, 0.0 );
    float bias = 0.00025 + 0.0012 * ( 1.0 - max( dot( n, sunDir ), 0.0 ) );
    float z = q.z - bias;
    float lit = 0.0;
    if ( detail > 1.5 )
    {
        // Eight bilinear taps on a turned disc: soft edges, no blocks.
        const vec2 pd[8] = vec2[]( vec2( -0.613, 0.617 ), vec2( 0.170, -0.040 ), vec2( -0.299, -0.792 ), vec2( 0.645, 0.493 ),
                                   vec2( -0.651, 0.098 ), vec2( 0.421, -0.584 ), vec2( 0.035, 0.937 ), vec2( 0.932, -0.075 ) );
        float a = hash( fragPos.xz * 7.0 ) * 6.2832;
        mat2 rot = mat2( cos( a ), sin( a ), -sin( a ), cos( a ) );
        for ( int i = 0; i < 8; ++i ) lit += shadowTap( q.xy + rot * pd[i] * 2.2 * shadowTexel, z );
        lit *= 0.125;
    }
    else
    {
        float o = 0.9 * shadowTexel;
        lit = 0.25 * ( shadowTap( q.xy + vec2( -o, -o ), z ) + shadowTap( q.xy + vec2( o, -o ), z ) +
                       shadowTap( q.xy + vec2( -o, o ), z ) + shadowTap( q.xy + vec2( o, o ), z ) );
    }
    vec2 e = min( q.xy, 1.0 - q.xy );
    return vec2( lit, smoothstep( 0.0, 0.12, min( e.x, e.y ) ) );
}
float cloudShade()
{
    if ( cloudShadow.z <= 0.0 ) return 1.0;
    vec2 cp = fragPos.xz * 0.005 + cloudShadow.xy;
    float c = noise( cp ) * 0.65 + noise( cp * 2.7 + 3.0 ) * 0.35;
    return 1.0 - cloudShadow.z * smoothstep( 0.45, 0.7, c );
}
float sunShadow( vec3 n )
{
    vec2 m = mapShadow( n );
    return mix( 1.0, m.x, m.y ) * cloudShade();
}
// A soft round dot in a grid of cells (flowers, clover): coverage 0..1, fades out when smaller than a pixel.
float dots( vec2 p, float cellSize, float radius, float chance, float fw, out float pick )
{
    vec2 c = floor( p / cellSize );
    pick = hash( c + 0.37 );
    if ( hash( c ) > chance ) return 0.0;
    vec2 centre = ( c + 0.2 + 0.6 * vec2( hash( c + 3.1 ), hash( c + 7.7 ) ) ) * cellSize;
    float d = length( p - centre );
    float r = radius * ( 0.7 + 0.6 * hash( c + 1.9 ) );
    return ( 1.0 - smoothstep( r - fw, r + fw, d ) ) * clamp( r / max( fw, 1e-5 ) - 0.5, 0.0, 1.0 );
}

void main()
{
    if ( clipPlane.x > 0.5 && fragPos.y < clipPlane.y ) discard;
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
    bool front = gl_FrontFacing;
    if ( mirrored > 0.5 ) front = !front;
    if ( !front ) n = -n;
    vec3 v = normalize( camPos - fragPos );
    vec3 base = fragColor.rgb * colDiffuse.rgb;
    float spec = 0.0;
    float specPow = 16.0;
    float wrap = 0.0;
    float ao = 1.0;
    float baked = 1.0;
    float shadowDim = 0.75;
    float wetSheen = 0.0;

    if ( mode == 8 )
    {
#ifdef EVERGREEN_GRASS_GROUND
        // The hole's ground with the grass of Grass.h (GrassShaders.h: groundSource()).
        grassGround( length( camPos - fragPos ), n, v, base, spec, specPow, ao, baked, wetSheen );
#else
        // The hole's ground. The masks (fairway/tee, green/fringe, sand, path) come from a texture at the terrain's
        // 0.5 m grid, read with a little warp so the edges are soft and organic; the vertex colour is the rough
        // family (semirough, rough, forest floor), alpha the trees' baked sun shadow, uv2.x their ambient occlusion.
        vec2 p = fragPos.xz;
        float fw = max( length( fwidth( p ) ), 1e-4 );
        float near = 1.0 - smoothstep( 0.02, 0.09, fw );
        vec2 warp = vec2( noise( p * 1.1 ), noise( p * 1.1 + 17.0 ) ) - 0.5;
        vec4 m = texture( groundMask, ( p + warp * 0.45 - groundRect.xy ) * groundRect.zw );
        float mown = smoothstep( 0.38, 0.62, m.r );
        float green = smoothstep( 0.74, 0.9, m.g );
        float collar = smoothstep( 0.22, 0.42, m.g );
        float sand = smoothstep( 0.42, 0.58, m.b );
        float path = smoothstep( 0.4, 0.6, m.a );
        float wild = fragUv.y;
        float g = noise( p * 0.55 ) * 0.5 + noise( p * 2.1 ) * 0.3 + noise( p * 7.3 ) * 0.2;
        // The rough: big soft patches, clover, blades, a scatter of flowers.
        base = fragColor.rgb * ( 0.84 + 0.30 * g );
        base *= 0.9 + 0.2 * noise( p * 0.045 + 11.0 );
        // The painted brush detail of the meadow (its brightness only: the colours stay the course's).
        float paint = texDetail * ( 1.0 - smoothstep( 0.06, 0.35, fw ) );
        if ( paint > 0.0 ) base *= 1.0 + ( texture( detailTex, p * 0.29 ).g - 0.5 ) * 0.6 * paint * ( 0.4 + 0.6 * wild );
        if ( detail > 0.5 )
        {
            float streak = noise( vec2( p.x * 3.0 + p.y * 1.3, p.y * 34.0 - p.x * 8.0 ) );
            base *= 1.0 + ( streak - 0.5 ) * 0.22 * near * wild;
            float clover = smoothstep( 0.58, 0.72, noise( p * 0.11 + 5.3 ) ) * wild;
            float pk = 0.0;
            float leaf = dots( p, 0.14, 0.05, 0.75, fw, pk );
            base = mix( base, vec3( 0.20, 0.44, 0.22 ) * ( 0.9 + 0.25 * leaf ), clover * 0.55 );
            int theme = int( groundTheme.x + 0.5 );
            // The heath: heather cushions over the rough and the semirough, a green-brown undertone between them, purple in
            // late summer's bloom, russet in autumn.
            if ( theme == 6 && groundTheme.w > 0.0 )
            {
                float hp = clamp( smoothstep( 0.22, 0.7, wild ) * ( 0.72 + 0.4 * noise( p * 0.07 + 31.0 ) ), 0.0, 1.0 ) * groundTheme.w;
                float cush = noise( p * 1.6 ) * 0.6 + noise( p * 4.1 + 3.0 ) * 0.4;
                vec3 under = vec3( 0.27, 0.29, 0.16 );
                vec3 mauve = mix( vec3( 0.34, 0.30, 0.21 ), vec3( 0.44, 0.28, 0.40 ), landLook.x );
                mauve = mix( mauve, vec3( 0.50, 0.30, 0.20 ), landLook.y );
                vec3 heath = mix( under, mauve, smoothstep( 0.32, 0.72, cush ) ) * ( 0.8 + 0.35 * noise( p * 9.0 ) );
                base = mix( base, heath, hp * 0.92 );
                float hb = dots( p, 0.1, 0.04, ( 0.7 * landLook.x + 0.25 * landLook.y ) * hp * smoothstep( 0.4, 0.7, cush ), fw, pk );
                base = mix( base, mix( vec3( 0.66, 0.40, 0.62 ), vec3( 0.62, 0.34, 0.24 ), landLook.y ), hb * 0.7 );
            }
            // Heather (the coast): low purple-brown cushions in big patches, speckled with bloom.
            else if ( groundTheme.w > 0.0 )
            {
                float hp = smoothstep( 0.48, 0.66, noise( p * 0.06 + 31.0 ) * 0.7 + noise( p * 0.3 ) * 0.3 ) * smoothstep( 0.5, 0.9, wild ) * groundTheme.w;
                vec3 heath = mix( vec3( 0.30, 0.22, 0.20 ), vec3( 0.52, 0.30, 0.48 ), noise( p * 2.3 ) ) * ( 0.85 + 0.3 * noise( p * 7.0 ) );
                base = mix( base, heath, hp * 0.9 );
                float hb = dots( p, 0.12, 0.045, 0.8 * hp, fw, pk );
                base = mix( base, vec3( 0.72, 0.42, 0.70 ), hb * 0.8 );
            }
            float blossoms = smoothstep( 0.5 - 0.08 * groundTheme.y, 0.7 - 0.08 * groundTheme.y, noise( p * 0.07 + 2.0 ) ) * smoothstep( 0.45, 0.85, wild );
            float fl = dots( p, 0.45 / sqrt( max( groundTheme.y, 0.3 ) ), 0.04, min( 0.55 * blossoms * groundTheme.y, 0.95 ), fw, pk );
            vec3 flower = pk < 0.45 ? vec3( 0.98, 0.97, 0.92 ) : pk < 0.8 ? vec3( 1.0, 0.86, 0.25 ) : vec3( 0.86, 0.55, 0.78 );
            if ( theme == 1 ) flower = pk < 0.6 ? vec3( 0.97, 0.97, 0.95 ) : vec3( 0.55, 0.62, 0.95 );
            if ( theme == 2 ) flower = pk < 0.5 ? vec3( 0.98, 0.86, 0.30 ) : vec3( 0.95, 0.80, 0.86 );
            if ( theme == 3 ) flower = pk < 0.6 ? vec3( 0.80, 0.62, 0.86 ) : vec3( 0.96, 0.92, 0.84 );
            if ( theme == 4 ) flower = pk < 0.2 ? vec3( 0.98, 0.97, 0.92 ) : pk < 0.4 ? vec3( 1.0, 0.84, 0.18 ) : pk < 0.6 ? vec3( 0.62, 0.38, 0.86 ) : pk < 0.8 ? vec3( 0.36, 0.52, 0.96 ) : vec3( 0.98, 0.42, 0.52 );
            if ( theme == 5 ) flower = pk < 0.55 ? vec3( 0.99, 0.98, 0.94 ) : vec3( 1.0, 0.82, 0.12 );
            if ( theme == 6 ) flower = pk < 0.5 ? vec3( 0.98, 0.84, 0.28 ) : vec3( 0.96, 0.95, 0.90 );   // tormentil, yarrow
            if ( theme == 7 ) flower = pk < 0.4 ? vec3( 0.88, 0.20, 0.14 ) : pk < 0.7 ? vec3( 0.40, 0.54, 0.94 ) : vec3( 0.98, 0.96, 0.90 );   // poppies, cornflowers
            base = mix( base, flower, fl );
            base = mix( base, base * vec3( 1.08, 1.06, 1.0 ), blossoms * ( 1.0 - near ) * 0.6 );
            float wf = dots( p, 0.3, 0.035, 0.35 * clover, fw, pk );
            base = mix( base, vec3( 0.95, 0.9, 0.95 ), wf );
            // Fallen leaves or petals: thick under the trees (their occlusion), thinner in the open, none on mown grass.
            if ( groundTheme.z > 0.0 )
            {
                float under = 1.0 - smoothstep( 0.55, 0.95, fragUv2.x );
                float lit = groundTheme.z * ( 0.25 + 0.75 * under ) * ( 0.35 + 0.65 * wild ) * ( 0.5 + noise( p * 0.25 + 7.0 ) );
                float lf = dots( p + 0.37, 0.11, 0.05, min( lit, 0.95 ), fw, pk );
                vec3 leafCol = pk < 0.35 ? vec3( 0.86, 0.56, 0.16 ) : pk < 0.6 ? vec3( 0.74, 0.30, 0.12 ) : pk < 0.85 ? vec3( 0.90, 0.74, 0.30 ) : vec3( 0.48, 0.32, 0.18 );
                if ( theme == 5 ) leafCol = pk < 0.6 ? vec3( 1.0, 0.92, 0.94 ) : vec3( 0.98, 0.76, 0.84 );
                if ( theme == 1 || theme == 4 ) leafCol = vec3( 0.50, 0.38, 0.24 ) * ( 0.8 + 0.4 * pk );
                base = mix( base, leafCol, lf );
                base = mix( base, base * vec3( 1.06, 0.92, 0.78 ), under * groundTheme.z * 0.35 * ( theme == 5 ? 0.0 : 1.0 ) );
            }
        }
        // Spring: young, light green grass in the rough.
        if ( seasonLook.w > 0.0 ) base = mix( base, base * vec3( 1.03, 1.08, 0.9 ), seasonLook.w * 0.6 * wild );
        if ( seasonLook.x > 0.0 )
        {
            // Winter: light snow on the rough and the woods' floor, thinner under the trees, on steep banks and towards
            // the cleared fairway, the grass poking through; a glitter of ice crystals close by.
            float drift = noise( p * 0.21 + 3.0 ) * 0.6 + noise( p * 1.3 ) * 0.4;
            float cover = seasonLook.x * clamp( 0.5 + 0.55 * wild + ( drift - 0.5 ) * 0.9, 0.0, 1.0 );
            cover *= mix( 0.55, 1.0, smoothstep( 0.45, 0.9, fragUv2.x ) );
            cover *= 1.0 - 0.7 * smoothstep( 0.08, 0.45, m.r );
            cover *= smoothstep( 0.3, 0.62, n.y );
            cover *= 1.0 - 0.45 * smoothstep( 0.55, 0.75, noise( p * 6.5 ) ) * near;
            vec3 snowCol = vec3( 0.86, 0.89, 0.94 ) * ( 0.95 + 0.07 * noise( p * 0.9 ) );
            base = mix( base, snowCol, cover );
            float glit = step( 0.985, hash( floor( p * 30.0 ) ) ) * near * cover;
            spec = max( spec, glit * 0.9 );
            specPow = mix( specPow, 120.0, glit );
        }
        // Mown grass: the fairway's and tee's stripes; seen from the side lighter and darker (the blades lean).
        float lean = 0.5 + 0.5 * abs( dot( normalize( vec2( v.x, v.z ) + vec2( 1e-4 ) ), vec2( 0.0, 1.0 ) ) );
        float s = fragUv.x;
        float sw = max( fwidth( s ), 1e-4 );
        float band = smoothstep( -sw, sw, sin( s * 3.14159 ) );
        vec3 fair = fairCol * ( 0.93 + 0.14 * g ) * ( 1.0 + ( band - 0.5 ) * 0.15 * lean );
        if ( paint > 0.0 ) fair *= 1.0 + ( texture( detailTex, p * 0.37 ).r - 0.5 ) * 0.32 * paint;
        base = mix( base, fair, mown );
        // The collar and the green: a fine even surface, mown in a checker.
        vec2 gp = p - greenFrame.xy;
        float a1 = dot( gp, greenFrame.zw ) / 2.2, a2 = dot( gp, vec2( -greenFrame.w, greenFrame.z ) ) / 2.2;
        float w1 = max( fwidth( a1 ), 1e-4 ), w2 = max( fwidth( a2 ), 1e-4 );
        float b1 = smoothstep( -w1, w1, sin( a1 * 3.14159 ) ), b2 = smoothstep( -w2, w2, sin( a2 * 3.14159 ) );
        float chk = b1 + b2 - 2.0 * b1 * b2;
        float gfine = noise( p * 1.7 ) * 0.6 + noise( p * 6.0 ) * 0.4;
        vec3 fringe = mix( fairCol, greenCol, 0.4 ) * vec3( 0.98, 1.0, 0.9 ) * ( 0.95 + 0.1 * gfine ) * ( 1.0 + ( b1 - 0.5 ) * 0.1 * lean );
        // The green's stripes read from every side (a lighter and a darker band), the checker more faintly.
        vec3 gcol = greenCol * ( 0.96 + 0.08 * gfine ) * ( 1.0 + ( b1 - 0.5 ) * ( 0.10 + 0.12 * lean ) + ( chk - 0.5 ) * 0.07 );
        if ( paint > 0.0 ) gcol *= 1.0 + ( texture( detailTex, p * 0.8 ).r - 0.5 ) * 0.16 * paint;
        base = mix( base, fringe, collar * ( 1.0 - green ) );
        base = mix( base, gcol, green );
        if ( seasonLook.y > 0.0 )
        {
            // Winter: the cleared fairways, tees and greens keep a fine frosty sheen.
            float fr = seasonLook.y * max( mown, max( green, collar ) ) * ( 0.75 + 0.25 * noise( p * 2.3 ) );
            base = mix( base, base * vec3( 0.94, 1.0, 1.04 ) + vec3( 0.05, 0.06, 0.08 ), 0.5 * fr );
            wetSheen = max( wetSheen, 0.45 * fr );
            spec = max( spec, 0.1 * fr );
        }
        if ( lawnSnow > 0.0 )
        {
            // Winter in the clubhouse garden: the mown lawn lies under snow like the rough, a little grass showing in
            // the drifts' gaps and at the edge of the paths; a glitter of ice crystals close by.
            float lawn = max( mown, max( green, collar ) );
            float drift = noise( p * 0.21 + 3.0 ) * 0.6 + noise( p * 1.3 ) * 0.4;
            float lc = lawnSnow * lawn * clamp( 0.9 + ( drift - 0.5 ) * 0.8, 0.0, 1.0 );
            lc *= 1.0 - 0.3 * smoothstep( 0.55, 0.75, noise( p * 6.5 ) ) * near;
            lc *= smoothstep( 0.3, 0.62, n.y );
            vec3 lawnCol = vec3( 0.86, 0.89, 0.94 ) * ( 0.95 + 0.07 * noise( p * 0.9 ) );
            base = mix( base, lawnCol, lc );
            wetSheen = max( wetSheen, 0.2 * lc );
            float lglit = step( 0.985, hash( floor( p * 30.0 ) ) ) * near * lc;
            spec = max( spec, lglit * 0.9 );
            specPow = mix( specPow, 120.0, lglit );
        }
        // The gravel path (the heath's: pale sand, soft and trodden).
        if ( path > 0.0 )
        {
            float pk = 0.0;
            float pebble = dots( p, 0.09, 0.03, 0.6 * ( 1.0 - landLook.z ), fw, pk );
            vec3 grav = vec3( 0.82, 0.74, 0.60 ) * ( 0.9 + 0.15 * noise( p * 3.0 ) ) * ( 1.0 + ( pk - 0.5 ) * 0.35 * pebble );
            vec3 sandy = vec3( 0.88, 0.81, 0.64 ) * ( 0.88 + 0.12 * noise( p * 0.7 ) + 0.06 * noise( p * 5.0 ) ) * ( 1.0 + ( hash( floor( p * 30.0 ) ) - 0.5 ) * 0.08 * near );
            grav = mix( grav, sandy, landLook.z );
            float worn = smoothstep( 0.4, 0.9, m.a + ( noise( p * 0.9 ) - 0.5 ) * 0.4 );
            grav = mix( grav, vec3( 0.84, 0.86, 0.9 ), 0.45 * seasonLook.x * noise( p * 1.7 + 4.0 ) );   // winter: a dusting of snow
            base = mix( base, mix( base * vec3( 1.1, 1.0, 0.85 ), grav, worn ), path );
        }
        // Sand: rake lines, grain, a darker lip in the shade of the bank.
        if ( sand > 0.0 )
        {
            float rk = dot( p, vec2( 0.6, 0.8 ) ) * 14.0 + noise( p * 0.6 ) * 7.0;
            float rw = max( fwidth( rk ), 1e-4 );
            float rake = sin( rk ) * ( 1.0 - smoothstep( 0.5, 2.0, rw ) );
            float grain = noise( p * 18.0 ) * near;
            vec3 sandCol = vec3( 0.93, 0.85, 0.67 ) * ( 0.95 + 0.05 * rake * near * ( 1.0 - landLook.z ) + 0.06 * grain );
            if ( paint > 0.0 ) sandCol *= 1.0 + ( texture( detailTex, p * 0.33 ).b - 0.5 ) * 0.4 * paint;
            float lip = 1.0 - smoothstep( 0.45, 0.95, m.b );
            if ( landLook.z > 0.0 )
            {
                // The heath's sand: a natural scrape, unraked, pale and patchy, wind ripples close by, heather at the ragged lip.
                float ripple = sin( dot( p, vec2( 0.8, 0.6 ) ) * 9.0 + noise( p * 0.8 ) * 6.0 ) * ( 1.0 - smoothstep( 0.5, 2.0, max( fwidth( dot( p, vec2( 0.8, 0.6 ) ) * 9.0 ), 1e-4 ) ) );
                vec3 scrape = vec3( 0.90, 0.84, 0.70 ) * ( 0.86 + 0.16 * noise( p * 0.35 + 2.0 ) + 0.04 * ripple * near + 0.05 * grain );
                scrape = mix( scrape, vec3( 0.62, 0.52, 0.40 ), lip * 0.5 * smoothstep( 0.4, 0.7, noise( p * 2.5 ) ) );
                sandCol = mix( sandCol, scrape, landLook.z );
            }
            sandCol *= 1.0 - 0.22 * lip * ( 1.0 - 0.6 * landLook.z );
            base = mix( base, sandCol, sand );
            spec = 0.05 * sand;
        }
        if ( weatherFx.y > 0.0 )
        {
            // Wet grass after the rain: the mown grass darker with a soft sheen, the rough a little darker; no puddles.
            float mownWet = max( mown, max( green, collar * 0.8 ) ) * ( 1.0 - sand ) * ( 1.0 - path );
            wetSheen = weatherFx.y * mownWet;
            base *= 1.0 - 0.10 * wetSheen - 0.05 * weatherFx.y * ( 1.0 - mownWet ) * ( 1.0 - sand );
            spec = max( spec, 0.28 * wetSheen * ( 0.7 + 0.3 * noise( p * 3.0 ) ) );
            specPow = mix( specPow, 60.0, wetSheen );
        }
        ao = fragUv2.x;
        baked = fragColor.a;
#endif
        wrap = 0.15;
        shadowDim = 0.7;
    }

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
        int theme1 = int( groundTheme.x + 0.5 );
        if ( theme1 != 7 ) base *= 1.0 + ( band - 0.5 ) * 0.16 * fragUv.y * lean * ( 1.0 - sand );
        if ( theme1 == 7 && fragUv.y > 0.01 )
        {
            // The vineyards on the hills: rows of vines down the slopes with soil between, evened out where the rows get
            // finer than a pixel.
            float rw = max( fwidth( s ), 1e-4 );
            float row = 1.0 - smoothstep( 0.24 - rw, 0.34 + rw, abs( fract( s ) - 0.5 ) );
            vec3 soil = mix( base, vec3( 0.48, 0.40, 0.30 ), 0.55 );
            vec3 rows = mix( soil, base * 1.06, row );
            vec3 even = mix( soil, base * 1.06, 0.55 );
            base = mix( base, mix( rows, even, smoothstep( 0.2, 0.6, rw ) ), clamp( fragUv.y, 0.0, 1.0 ) );
        }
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
        // The mountain valley's meadows: speckled with flowers near by (yellow, white, violet, blue).
        if ( int( groundTheme.x + 0.5 ) == 4 && detail > 0.5 )
        {
            vec2 mp = fragPos.xz;
            float mfw = max( length( fwidth( mp ) ), 1e-4 );
            float meadow = clamp( ( base.g - max( base.r, base.b ) ) * 6.0, 0.0, 1.0 );
            float pk = 0.0;
            float fl = dots( mp, 0.9, 0.16, 0.5 * meadow, mfw, pk );
            vec3 flower = pk < 0.3 ? vec3( 1.0, 0.86, 0.2 ) : pk < 0.55 ? vec3( 0.98, 0.97, 0.92 ) : pk < 0.8 ? vec3( 0.66, 0.42, 0.88 ) : vec3( 0.4, 0.56, 0.96 );
            base = mix( base, flower, fl * 0.85 );
        }
        // The backdrop's mountains: painted rock facets on the grey of the slopes and the snow.
        if ( texDetail > 0.5 && int( groundTheme.x + 0.5 ) == 4 )
        {
            float grey = 1.0 - clamp( ( max( base.r, max( base.g, base.b ) ) - min( base.r, min( base.g, base.b ) ) ) * 4.0, 0.0, 1.0 );
            float rk = texture( detailTex, fragPos.xz * 0.0045 ).a * 0.6 + texture( detailTex, fragPos.xz * 0.017 + 0.3 ).a * 0.4;
            base *= 1.0 + ( rk - 0.5 ) * 0.5 * grey;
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
        // Leaf clumps: a dapple in the mesh's own space (so it scales with the tree) that also tilts the normal.
        vec3 op = objPos * 11.0 + fragTint * 13.0;
        float c1 = noise( op.xz + op.y * 0.7 ), c2 = noise( op.zy * 1.3 + 4.0 );
        base *= 0.8 + 0.34 * c1 * ( 0.7 + 0.6 * c2 );
        n = normalize( n + ( vec3( c1, c2, c1 * c2 ) - 0.45 ) * 0.7 );
        if ( texDetail > 0.5 )
        {
            // Painted leaf clumps (blossom on the orchard's pale crowns), seen from above and from the sides.
            vec3 aw = abs( n );
            aw /= aw.x + aw.y + aw.z;
            vec2 ch = int( groundTheme.x + 0.5 ) == 5 ? vec2( 0.0, 1.0 ) : vec2( 1.0, 0.0 );
            vec4 tx = texture( natureTex, fragPos.zy * 0.42 ), ty = texture( natureTex, fragPos.xz * 0.42 ), tz = texture( natureTex, fragPos.xy * 0.42 );
            float lv = dot( vec2( tx.g, tx.a ), ch ) * aw.x + dot( vec2( ty.g, ty.a ), ch ) * aw.y + dot( vec2( tz.g, tz.a ), ch ) * aw.z;
            float fade = 1.0 - smoothstep( 25.0, 70.0, length( camPos - fragPos ) );
            base *= 1.0 + ( lv - 0.5 ) * 0.55 * fade;
        }
        if ( seasonLook.x > 0.0 )
        {
            // Winter: snow on the upward faces (the conifers' tiers, the tops of the twig tufts, the bushes), less low down.
            float up = normalize( fragNormal ).y + ( noise( objPos.xz * 23.0 + objPos.y * 7.0 ) - 0.5 ) * 0.35;
            float lay = smoothstep( 0.5, 0.85, up ) * ( 0.55 + 0.45 * smoothstep( 0.05, 0.6, objPos.y ) );
            base = mix( base, vec3( 0.88, 0.9, 0.95 ), lay * seasonLook.x * 0.9 );
        }
        ao = 0.75 + 0.25 * fragColor.a;
        wrap = 0.45;
    }
    if ( mode == 6 )
        wrap = 0.6;
    if ( mode == 9 )
    {
        // A window or a lamp's glass: dark by day (the glow comes after the light).
        base = vec3( 0.22, 0.21, 0.23 );
        spec = 0.3;
        specPow = 40.0;
    }

    float ndl = max( ( dot( n, sunDir ) + wrap ) / ( 1.0 + wrap ), 0.0 );
    vec2 ms = mapShadow( n );
    float sh = mix( baked, ms.x, ms.y ) * cloudShade();
    vec3 amb = mix( groundAmbient, skyAmbient, n.y * 0.5 + 0.5 ) * ao;
    if ( mode == 3 )
    {
        // Pale crowns (blossom) scatter light: brighter, less blue in the shade.
        float pale = smoothstep( 0.5, 0.75, min( fragColor.r, min( fragColor.g, fragColor.b ) ) );
        amb = mix( amb, vec3( dot( amb, vec3( 0.36, 0.4, 0.24 ) ) ) * 1.5, pale * 0.7 );
    }
    vec3 col = base * ( amb * mix( shadowDim + shadeLift, 1.0, sh ) + sunColor * ndl * sh );
    if ( mode == 3 )
    {
        float through = pow( max( dot( -v, sunDir ), 0.0 ), 4.0 ) * 0.35;
        col += base * sunColor * through * sh;
    }
    vec3 h = normalize( v + sunDir );
    col += sunColor * pow( max( dot( n, h ), 0.0 ), specPow ) * spec * sh;
    if ( wetSheen > 0.0 )
    {
        // The wet grass mirrors a little of the bright sky at a glancing view.
        float fr = pow( 1.0 - max( dot( n, v ), 0.0 ), 4.0 );
        col = mix( col, mix( skyHorizon, skyZenith, 0.35 ) * 0.85, fr * 0.3 * wetSheen );
    }
    if ( mode == 9 )
    {
        // Lit as the evening comes: windows warm (a few stay dark; alpha 255 marks a lantern, always lit).
        float keep = fragColor.a > 0.999 ? 1.0 : step( 0.3, hash( floor( fragPos.xz * 0.35 ) + floor( fragPos.y * 0.5 ) * 7.0 ) );
        col = mix( col, fragColor.rgb * ( 1.4 + 1.8 * min( weatherFx.w, 1.0 ) ), smoothstep( 0.05, 0.45, weatherFx.w ) * keep );
    }

    if ( mode == 4 )
    {
        // Water: ripples from two drifting noises; the sky mirrored by Fresnel; a sun glint that blooms; shallow at
        // the banks (uv.x: depth), where it turns see-through.
        vec2 p = fragPos.xz;
        float e = 0.2;
        vec2 t1 = vec2( time * 0.12, time * 0.09 ), t2 = vec2( -time * 0.2, time * 0.05 );
        // A river's current carries the ripples downstream (a band's or a brook's own current in uv2, else the landscape's).
        float flowK = length( fragUv2 );
        vec2 flowD = flowK > 0.01 ? fragUv2 / flowK : flowDir;
        flowK = flowK > 0.01 ? flowK : landLook.w;
        t1 -= flowD * time * 0.25 * flowK;
        t2 -= flowD * time * 0.45 * flowK;
        float n0 = noise( p * 0.55 + t1 ) + 0.5 * noise( p * 1.6 + t2 );
        float nx = noise( ( p + vec2( e, 0.0 ) ) * 0.55 + t1 ) + 0.5 * noise( ( p + vec2( e, 0.0 ) ) * 1.6 + t2 );
        float nz = noise( ( p + vec2( 0.0, e ) ) * 0.55 + t1 ) + 0.5 * noise( ( p + vec2( 0.0, e ) ) * 1.6 + t2 );
        bool sea = fragUv.y > 0.5;
        float calm = ( 1.0 - smoothstep( 20.0, 120.0, length( fragPos - camPos ) ) * 0.6 ) * ( 1.0 - 0.75 * waterLook.w );
        if ( sea ) calm = 1.6 - smoothstep( 50.0, 1500.0, length( fragPos - camPos ) ) * 1.2;
        vec3 wn = normalize( vec3( ( n0 - nx ) * 0.22 * calm, 1.0, ( n0 - nz ) * 0.22 * calm ) );
        if ( texDetail > 0.5 && !sea )
        {
            // Painted wavelets near the camera, drifting slowly.
            vec2 q = p * 0.16 + vec2( time * 0.006, time * 0.004 );
            float h0 = texture( natureTex, q ).b, hx = texture( natureTex, q + vec2( 0.006, 0.0 ) ).b, hz = texture( natureTex, q + vec2( 0.0, 0.006 ) ).b;
            float k = 0.5 * ( 1.0 - smoothstep( 15.0, 60.0, length( fragPos - camPos ) ) ) * ( 1.0 - 0.6 * waterLook.w );
            // Medium: no real mirror, the painted sky band would read the wavelets as stripes: softer there.
            if ( reflectInfo.x < 0.5 ) k *= 0.35;
            wn = normalize( wn + vec3( h0 - hx, 0.0, h0 - hz ) * k );
        }
        if ( weatherFx.x > 0.01 && !sea )
        {
            // Rain: little rings spreading where the drops fall (near the camera, where they can be seen).
            float near = 1.0 - smoothstep( 12.0, 45.0, length( fragPos - camPos ) );
            if ( near > 0.0 )
            {
                vec2 rp = p * 1.7;
                vec2 c0 = floor( rp - 0.5 );
                vec2 push = vec2( 0.0 );
                for ( int k = 0; k < 4; ++k )
                {
                    vec2 c = c0 + vec2( float( k - ( k / 2 ) * 2 ), float( k / 2 ) );
                    float beat = time * 1.3 + hash( c ) * 7.0;
                    vec2 cc = c + floor( beat ) * 0.37;
                    if ( hash( cc + 1.3 ) > weatherFx.x * 0.9 ) continue;
                    vec2 centre = c + 0.2 + 0.6 * vec2( hash( cc + 3.1 ), hash( cc + 7.7 ) );
                    float age = fract( beat );
                    vec2 d = rp - centre;
                    float l = length( d );
                    float ring = exp( -pow( ( l - age * 0.55 ) * 16.0, 2.0 ) ) * ( 1.0 - age );
                    push += d / max( l, 1e-3 ) * ring;
                }
                wn = normalize( wn + vec3( push.x, 0.0, push.y ) * 0.45 * near );
            }
        }
        float depth = fragUv.x;
        float fres = 0.04 + 0.96 * pow( 1.0 - max( dot( wn, v ), 0.0 ), 5.0 );
        vec3 r = reflect( -v, wn );
        vec3 sky = mix( mix( skyZenith, skyHorizon, 0.45 ), skyZenith, clamp( r.y * 2.0, 0.0, 1.0 ) ) * 0.9;
        // The far bank mirrored: a band of dark woods along the horizon, with crowns, lit by the sun.
        float az = atan( r.z, r.x );
        float tree = 0.035 + 0.035 * noise( vec2( az * 9.0, 0.0 ) ) + 0.02 * noise( vec2( az * 31.0, 3.0 ) );
        // Without the real mirror (medium, low) the band is read off a calm surface with a soft edge: the ripples
        // would break it into stripes.
        bool painted = reflectInfo.x < 0.5;
        float ry = painted ? reflect( -v, vec3( 0.0, 1.0, 0.0 ) ).y + ( wn.x + wn.z ) * 0.008 : r.y + ( wn.x + wn.z ) * 0.04;
        float wood = painted ? 1.0 - smoothstep( tree - 0.05, tree + 0.04, ry ) : 1.0 - smoothstep( tree - 0.02, tree + 0.01, ry );
        if ( !sea ) sky = mix( sky, vec3( 0.15, 0.25, 0.12 ) * ( skyAmbient + sunColor * 0.5 ), wood * ( painted ? 0.6 : 0.85 ) );
        if ( reflectInfo.x > 0.5 && abs( fragPos.y - reflectInfo.y ) < 0.08 )
        {
            // The real mirror (high quality): the trees, the banks and the sky turned over, rippled a little.
            vec2 ruv = gl_FragCoord.xy * reflectInfo.zw + wn.xz * ( 0.03 + 0.02 * calm );
            sky = texture( reflectTex, clamp( ruv, vec2( 0.001 ), vec2( 0.999 ) ) ).rgb;
        }
        // Seen at a glancing angle (a low camera over flat water) a pond reads by its brightness: more of the bright
        // horizon sky, a soft glitter towards the sun.
        float grazing = 1.0 - smoothstep( 0.04, 0.34, v.y );
        if ( !sea )
        {
            sky = mix( sky, skyHorizon * 1.08 + sunColor * 0.04, grazing * ( 0.5 + 0.2 * waterHint ) );
            sky += sunColor * grazing * 0.18 * pow( max( dot( r, sunDir ), 0.0 ), 6.0 ) * sh;
        }
        vec3 deep = vec3( 0.05, 0.19, 0.21 ), shallow = vec3( 0.20, 0.38, 0.28 );
        if ( sea ) deep = vec3( 0.06, 0.22, 0.34 ), shallow = vec3( 0.22, 0.50, 0.50 );
        vec3 body = mix( shallow, deep, smoothstep( 0.0, sea ? 6.0 : 1.4, depth ) ) * ( amb + sunColor * 0.5 * sh ) * waterLook.rgb;
        col = mix( body, sky * mix( vec3( 1.0 ), waterLook.rgb, 0.5 ), fres * 0.85 );
        float glint = pow( max( dot( r, sunDir ), 0.0 ), 220.0 );
        float sparkle = smoothstep( 0.86, 0.97, noise( p * 5.0 + vec2( time * 0.8, -time * 0.6 ) ) ) * pow( max( dot( r, sunDir ), 0.0 ), 24.0 );
        if ( flowK > 0.0 )
        {
            // The current's glitter: little streaks drifting downstream.
            vec2 fd = normalize( flowD + vec2( 1e-4 ) );
            vec2 q = vec2( dot( p, fd ), dot( p, vec2( -fd.y, fd.x ) ) );
            float streak = smoothstep( 0.8, 0.95, noise( vec2( q.x * 0.9 - time * 1.1, q.y * 5.0 ) ) );
            sparkle = max( sparkle, streak * flowK * 0.7 * pow( max( dot( r, sunDir ), 0.0 ), 10.0 ) );
        }
        col += sunColor * ( glint * 5.0 + sparkle * 2.0 ) * sh;
        // Foam and a pale rim where the water meets the bank.
        float foam = ( 1.0 - smoothstep( 0.02, 0.16, depth ) ) * ( 0.55 + 0.45 * noise( p * 3.0 + vec2( time * 0.3, 0.0 ) ) );
        if ( sea )
        {
            // The surf: lines of breaking waves running in over the shallows, a wet band at the beach.
            float k = depth * 1.6 - time * 0.9 + noise( p * 0.02 ) * 4.0;
            float wave = smoothstep( 0.75, 0.95, sin( k ) ) * ( 1.0 - smoothstep( 0.3, 4.0, depth ) ) * smoothstep( 0.0, 0.25, depth );
            float edge = 1.0 - smoothstep( 0.0, 0.5, depth + 0.25 * sin( time * 0.7 + noise( p * 0.05 ) * 6.0 ) );
            foam = clamp( wave * ( 0.6 + 0.4 * noise( p * 0.6 + time * 0.2 ) ) + edge, 0.0, 1.0 );
            float cap = smoothstep( 0.78, 0.9, noise( p * 0.08 + vec2( time * 0.05, time * 0.03 ) ) ) * smoothstep( 6.0, 20.0, depth ) * ( 1.0 - smoothstep( 300.0, 900.0, length( fragPos - camPos ) ) );
            foam = max( foam, cap * 0.5 );
        }
        col = mix( col, vec3( 0.92, 0.94, 0.90 ) * ( amb + sunColor * 0.6 * sh ), foam * 0.55 );
        if ( !sea )
        {
            // The shoreline: a pale band of shallows along the bank, wider far away so the outline reads from the tee.
            // While aiming near water the band is wider and brighter and glints gently (waterHint).
            float shoreW = ( 0.25 + length( fragPos - camPos ) * 0.006 ) * ( 1.0 + 0.6 * waterHint );
            float shore = ( 1.0 - smoothstep( 0.0, shoreW, depth ) ) * smoothstep( 0.0, 0.03, depth );
            float glintBand = 1.0 + waterHint * ( 0.3 + 0.3 * sin( time * 1.6 + p.x * 0.45 + p.y * 0.3 ) );
            vec3 shoreCol = mix( vec3( 0.70, 0.80, 0.74 ), vec3( 0.80, 0.86, 0.92 ), seasonLook.z );   // icy in winter
            shoreCol = mix( shoreCol, vec3( 0.52, 0.46, 0.34 ), landLook.z * ( 1.0 - seasonLook.z ) );   // the moor pond's peaty edge
            col = mix( col, shoreCol * ( amb + sunColor * 0.55 * sh ) * glintBand, shore * ( 0.4 + 0.3 * waterHint ) );
        }
        float ice = 0.0;
        if ( seasonLook.z > 0.0 && !sea )
        {
            // Winter: a rim of ice along the banks, whiter where snow lies on it; the middle stays open water.
            float edge = depth + ( noise( p * 0.7 ) - 0.5 ) * 0.14 + ( noise( p * 3.1 ) - 0.5 ) * 0.04;
            ice = seasonLook.z * ( 1.0 - smoothstep( 0.2, 0.3, edge ) );
            float crack = 1.0 - smoothstep( 0.0, 0.035, abs( noise( p * 1.9 + 5.0 ) - 0.5 ) );
            vec3 iceCol = mix( vec3( 0.66, 0.76, 0.84 ), vec3( 0.90, 0.92, 0.96 ), clamp( 1.0 - edge / 0.1 + 0.3 * noise( p * 4.0 ), 0.0, 1.0 ) );
            iceCol *= 1.0 - 0.12 * crack;
            iceCol = iceCol * ( amb + sunColor * 0.6 * sh ) + sunColor * pow( max( dot( reflect( -v, vec3( 0.0, 1.0, 0.0 ) ), sunDir ), 0.0 ), 40.0 ) * 0.3 * sh;
            col = mix( col, iceCol, ice );
        }
        // At night the water keeps a moonlit sheen and a clear pale edge: where it begins must read in the dark.
        float moonlit = clamp( weatherFx.w - 1.0, 0.0, 1.0 );
        float nightRim = ( 1.0 - smoothstep( 0.0, ( 0.4 + length( fragPos - camPos ) * 0.01 ), depth ) ) * smoothstep( 0.0, 0.03, depth );
        col += vec3( 0.16, 0.25, 0.42 ) * moonlit * ( 0.22 + nightRim );
        float alpha = clamp( smoothstep( 0.0, 0.35, depth ) * 0.88 + fres * 0.3 + foam * 0.3, 0.0, 1.0 );
        if ( sea ) alpha = clamp( smoothstep( 0.0, 0.6, depth ) + foam, 0.0, 1.0 );
        alpha = max( alpha, ice * 0.97 );
        float dist = length( fragPos - camPos );
        float drift = mist.x > 0.0 ? 0.7 + 0.6 * noise( fragPos.xz * 0.012 + vec2( time * 0.012, time * 0.007 ) ) : 1.0;
        float wf = max( 1.0 - exp( -dist * fogDensity ), mist.x * drift * ( 1.0 - exp( -dist * 0.006 ) ) * exp( -max( fragPos.y - mist.y, 0.0 ) / 7.0 ) );
        col = mix( col, fogColor, clamp( wf, 0.0, 1.0 ) );
        finalColor = vec4( col, alpha );
        return;
    }
    float dist = length( fragPos - camPos );
    float f = 1.0 - exp( -dist * fogDensity * ( mode == 1 ? backFog : 1.0 ) );
    // The haze is lighter towards the sun.
    vec3 haze = fogColor + sunColor * 0.12 * pow( max( dot( -v, sunDir ), 0.0 ), 6.0 );
    // Low mist in the hollows, in drifting banks.
    float drift = mist.x > 0.0 ? 0.7 + 0.6 * noise( fragPos.xz * 0.012 + vec2( time * 0.012, time * 0.007 ) ) : 1.0;
    f = max( f, mist.x * drift * ( 1.0 - exp( -dist * 0.006 ) ) * exp( -max( fragPos.y - mist.y, 0.0 ) / 7.0 ) );
    col = mix( col, haze, clamp( f, 0.0, 1.0 ) );
    finalColor = vec4( col, mode == 8 || mode == 3 || mode == 9 ? 1.0 : fragColor.a * colDiffuse.a );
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
uniform vec4 weatherFx;   // x rain, y wet, z the rainbow, w the evening's dusk
out vec4 finalColor;
float hash( vec2 p ) { return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 ); }
// The rainbow's colours across its band, t 0 inside (violet) .. 1 outside (red).
vec3 bowColor( float t )
{
    float hue = ( 1.0 - clamp( t, 0.0, 1.0 ) ) * 0.78;
    vec3 k = clamp( abs( fract( hue + vec3( 0.0, 2.0 / 3.0, 1.0 / 3.0 ) ) * 6.0 - 3.0 ) - 1.0, 0.0, 1.0 );
    return k * k * ( 3.0 - 2.0 * k );
}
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
    vec3 col = mix( horizon, zenith, pow( h, 0.55 ) );
    float s = max( dot( d, sunDir ), 0.0 );
    // A warm glow low in the sun's direction, the sun and its halo.
    float az = max( dot( normalize( d.xz + vec2( 1e-4 ) ), normalize( sunDir.xz + vec2( 1e-4 ) ) ), 0.0 );
    col += vec3( 1.0, 0.78, 0.55 ) * pow( az, 3.0 ) * ( 1.0 - smoothstep( 0.0, 0.35, h ) ) * 0.12 * ( 1.0 - clamp( weatherFx.w - 1.0, 0.0, 1.0 ) );
    float night = clamp( weatherFx.w - 1.0, 0.0, 1.0 );
    col += vec3( 1.0, 0.85, 0.6 ) * ( pow( s, 1200.0 ) * 8.0 + pow( s, 60.0 ) * 0.35 + pow( s, 5.0 ) * 0.18 ) * ( 1.0 - night );
    // At night the moon stands in the sun's place: a pale disc with soft seas and a cool halo.
    float moon = smoothstep( 0.99962, 0.99974, s ) * night;
    col = mix( col, vec3( 0.93, 0.95, 1.0 ) * ( 1.25 - 0.3 * smoothstep( 0.45, 0.75, noise( d.xy * 240.0 ) ) ), moon );
    col += vec3( 0.55, 0.66, 0.95 ) * ( pow( s, 700.0 ) * 0.22 + pow( s, 30.0 ) * 0.07 ) * night;
    if ( d.y > 0.0 )
    {
        // Painted cumulus: soft heaps, lit from the sun's side, grey-violet underneath; thin veils higher up.
        vec2 uv = d.xz / ( d.y + 0.12 ) * 0.7 + drift;
        float base = fbm( uv );
        float c = smoothstep( 0.50 - 0.3 * clouds, 0.74 - 0.2 * clouds, base );
        float lit = clamp( ( base - fbm( uv + normalize( sunDir.xz + vec2( 1e-4 ) ) * 0.12 ) ) * 4.0 + 0.55, 0.0, 1.0 );
        vec3 shade = mix( horizon * vec3( 0.78, 0.78, 0.86 ), zenith * 0.4 + vec3( 0.5, 0.5, 0.55 ), 0.35 );
        vec3 bright = mix( vec3( 1.0, 0.98, 0.95 ), vec3( 1.0, 0.9, 0.74 ), pow( s, 3.0 ) * 0.8 + ( 1.0 - sunDir.y ) * 0.25 );
        bright = mix( bright, horizon * vec3( 0.85, 0.8, 0.95 ), 0.55 * min( weatherFx.w, 1.0 ) );
        bright = mix( bright, horizon * 1.25, night );   // the evening's clouds take the dusk's colours
        vec3 cloud = mix( shade, bright, lit );
        cloud += vec3( 1.0, 0.85, 0.65 ) * pow( s, 8.0 ) * ( 1.0 - c ) * 0.6 * ( 1.0 - night );
        col = mix( col, cloud, c * 0.92 * smoothstep( 0.02, 0.2, d.y ) );
        float veil = smoothstep( 0.55, 0.8, fbm( vec2( uv.x * 0.35, uv.y * 1.4 ) * 1.3 + 9.0 + drift * 0.5 ) );
        col = mix( col, bright, veil * 0.25 * ( 1.0 - c ) * smoothstep( 0.05, 0.4, d.y ) );
        // Rain: a soft, light grey veil hangs under the clouds, thickest towards the horizon.
        col = mix( col, mix( horizon, vec3( 0.82, 0.84, 0.88 ), 0.5 ), weatherFx.x * 0.35 * ( 1.0 - smoothstep( 0.0, 0.5, d.y ) ) );
        // The evening round: stars come out faintly overhead on the last holes, twinkling softly between the clouds.
        float st = smoothstep( 0.55, 1.0, weatherFx.w ) * smoothstep( 0.12, 0.45, d.y ) * ( 1.0 - c );
        if ( st > 0.0 )
        {
            vec2 sp = vec2( atan( d.z, d.x ), asin( clamp( d.y, -1.0, 1.0 ) ) ) * 120.0;
            vec2 cell = floor( sp );
            float hs = hash( cell );
            vec2 at = ( vec2( hash( cell + 3.1 ), hash( cell + 7.7 ) ) - 0.5 ) * 0.6;
            float star = step( 0.972, hs ) * ( 1.0 - smoothstep( 0.06, 0.22, length( fract( sp ) - 0.5 - at ) ) );
            star *= 0.65 + 0.35 * sin( drift.x * 900.0 + hs * 60.0 );
            col += vec3( 1.0, 0.96, 0.88 ) * star * st * ( 0.6 + 0.8 * hash( cell + 1.3 ) ) * ( 1.0 + 0.5 * night );
        }
    }
    // The setting sun: a warmer, wider glow along the horizon on its side as the evening goes on.
    col += vec3( 1.0, 0.55, 0.35 ) * pow( az, 2.0 ) * ( 1.0 - smoothstep( 0.0, 0.25, h ) ) * 0.22 * min( weatherFx.w, 1.0 ) * ( 1.0 - night );
    if ( weatherFx.z > 0.001 )
    {
        // The rainbow opposite the sun (its centre held a little under the horizon so the bow always stands tall),
        // a faint second bow outside it with the colours turned round.
        vec3 anti = normalize( vec3( -sunDir.x, -min( sunDir.y, 0.16 ), -sunDir.z ) );
        float ang = acos( clamp( dot( d, anti ), -1.0, 1.0 ) ) * 57.2958;
        float fade = smoothstep( -0.01, 0.06, d.y ) * ( 1.0 - smoothstep( 0.55, 0.9, d.y ) ) * weatherFx.z;
        float t1 = ( ang - 40.2 ) / 2.6;
        float b1 = smoothstep( -0.35, 0.1, t1 ) * ( 1.0 - smoothstep( 0.9, 1.3, t1 ) );
        float t2 = ( 53.6 - ang ) / 3.6;
        float b2 = smoothstep( -0.3, 0.1, t2 ) * ( 1.0 - smoothstep( 0.9, 1.3, t2 ) ) * 0.35;
        col += ( bowColor( t1 ) * b1 + bowColor( t2 ) * b2 ) * 0.32 * fade;
        // Inside the bow the sky is a touch brighter.
        col += vec3( 0.05 ) * ( 1.0 - smoothstep( 36.0, 40.0, ang ) ) * fade;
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
uniform sampler2D depthTex;
uniform float focusDist;
uniform float aperture;
uniform vec4 lowTint;         // the dark tones' tint, w the colours' strength
uniform vec3 highTint;        // the bright tones' tint
uniform sampler2D contactTex; // the contact shadows at half size: r the light left, g one over the distance (LightShaders.h)
uniform vec3 contact;         // x their strength (0: none), yz 1 / their size
uniform sampler2D shaftTex;   // the sun shafts
uniform vec3 shaftColor;      // their colour (0: none)
// The distance of what a pixel shows (the view's clip planes 0.05 .. 6000 m).
float linearDepth( vec2 uv )
{
    float z = texture( depthTex, uv ).r * 2.0 - 1.0;
    const float n = 0.05, f = 6000.0;
    return 2.0 * n * f / ( f + n - z * ( f - n ) );
}
// The contact shadow at a pixel: four soft fetches between the texels of its smaller picture take in just its 4 x 4
// pattern, so it needs no pass of its own to even it out; what lies at another distance is left out.
float contactAt( vec2 uv )
{
    float far = linearDepth( uv );
    if ( far > 110.0 ) return 1.0;   // ContactFs has none there: the sky and the far woods cost one fetch
    vec2 o = contact.yz;
    uv = floor( uv / o + 0.5 ) * o;
    vec2 a = texture( contactTex, uv + vec2( -o.x, -o.y ) ).rg, b = texture( contactTex, uv + vec2( o.x, -o.y ) ).rg;
    vec2 c = texture( contactTex, uv + vec2( -o.x, o.y ) ).rg, d = texture( contactTex, uv + vec2( o.x, o.y ) ).rg;
    float here = 1.0 / far;
    vec4 w = 1.0 / ( 0.06 + abs( vec4( a.g, b.g, c.g, d.g ) / here - 1.0 ) );
    return dot( vec4( a.r, b.r, c.r, d.r ), w ) / dot( w, vec4( 1.0 ) );
}
// How blurred a distance is, 0 .. 1 of the largest blur.
float coc( float d ) { return clamp( aperture * abs( d - focusDist ) / max( d, 0.01 ), 0.0, 1.0 ); }
// The depth of field as a lens does it (from Cold Gold): a sample counts where its own blur reaches this pixel;
// behind this pixel only as far as this pixel's blur reaches (a sharp subject keeps its edge).
vec3 dof( vec2 uv, vec3 sharp )
{
    float d0 = linearDepth( uv ), c0 = coc( d0 );
    float maxPx = 10.0 / ( 720.0 * texel.y );
    vec3  acc = sharp;
    float wsum = 1.0;
    for ( int i = 0; i < 24; ++i )
    {
        float r = sqrt( ( float( i ) + 0.5 ) / 24.0 );
        float a = float( i ) * 2.39996;
        vec2  suv = uv + vec2( cos( a ), sin( a ) ) * r * maxPx * texel;
        float ds = linearDepth( suv ), cs = coc( ds );
        float w = smoothstep( r - 0.15, r, cs ) * ( ds < d0 ? 1.0 : smoothstep( r - 0.15, r, c0 ) );
        acc += texture( texture0, suv ).rgb * w;
        wsum += w;
    }
    return acc / wsum;
}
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
    if ( lmax - lmin < 0.012 + 0.03 * lmax ) return m;   // no edge here: done after five fetches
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
    if ( aperture > 0.001 ) col = dof( uv, col );
    if ( contact.x > 0.0 ) col *= mix( 1.0, contactAt( uv ), contact.x );
    if ( shaftColor.r > 0.0 )
    {
        // The shafts show before what is dark; the bright sky round the sun keeps its colours.
        float ray = texture( shaftTex, uv ).r;
        col += shaftColor * ray * ( 0.4 + 0.6 * smoothstep( 0.1, 0.6, ray ) ) * ( 1.0 - 0.9 * smoothstep( 0.05, 0.75, dot( col, vec3( 0.3, 0.6, 0.1 ) ) ) );
    }
    col += texture( bloom, uv ).rgb * bloomStrength;
    if ( toneMap > 0.5 ) col = tone( col );
    col *= grade;
    float l = dot( col, vec3( 0.2126, 0.7152, 0.0722 ) );
    col = mix( vec3( l ), col, lowTint.w ) * mix( lowTint.rgb, highTint, smoothstep( 0.05, 0.65, l ) );
    vec2 q = uv - 0.5;
    col *= 1.0 - 0.28 * smoothstep( 0.35, 0.85, length( q * vec2( 1.2, 1.0 ) ) );
    // Half a step of grain: the clear sky's gradient without bands.
    if ( contact.x > 0.0 ) col += ( fract( 52.9829 * fract( dot( gl_FragCoord.xy, vec2( 0.06711, 0.00584 ) ) ) ) - 0.5 ) / 255.0;
    finalColor = vec4( clamp( col, 0.0, 1.0 ), 1.0 );
}
)";

}   // namespace evergreen
