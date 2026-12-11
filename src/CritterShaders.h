/**
 * @file CritterShaders.h
 * @brief The critters' (and their decor's) toy look, matching the golfers' (FigureShaders.h): soft cel shading in
 *        three light steps, a floor of ambient light so an animal in a tree's shade never goes muddy, a warm fill,
 *        a soft rim, glossy eyes with a highlight, and a warm dark outline (an inverted hull: the mesh drawn again,
 *        pushed out along its normals, back faces only). Written for both dialects (put through shaderSource()); the
 *        frame's light and the shadow map come from Renderer::addLitShader().
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

/** @brief Vertex stage: vertex colours, the outline pushed out (a little wider with the distance). */
inline const char *CritterVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
uniform float outline;
uniform vec3 camPos;
out vec3 fragPos;
out vec3 fragNormal;
out vec4 fragColor;
void main()
{
    vec4 wp = matModel * vec4( vertexPosition, 1.0 );
    vec3 wn = normalize( mat3( matModel ) * vertexNormal );
    if ( outline > 0.0 ) wp.xyz += wn * outline * ( 1.0 + length( camPos - wp.xyz ) * 0.045 );
    fragPos = wp.xyz;
    fragNormal = wn;
    fragColor = vertexColor;
    gl_Position = matProjection * matView * wp;
}
)";

/**
 * @brief Fragment stage. part: 0 fur and feathers (cel), 1 eyes (glossy, a sparkle), 2 wood and cloth of the decor
 *        (cel, less rim).
 */
inline const char *CritterFs = R"(
in vec3 fragPos;
in vec3 fragNormal;
in vec4 fragColor;
uniform vec4 colDiffuse;
uniform int part;
uniform float outline;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform vec3 camPos;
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
            // A wide bias: small animals would shade themselves in blotches, their light steps do that job.
            float bias = 0.0012 + 0.0025 * ( 1.0 - max( dot( n, sunDir ), 0.0 ) );
            float z = q.z - bias, o = 1.5 * shadowTexel;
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
    vec3 n = normalize( fragNormal );
    if ( !gl_FrontFacing ) n = -n;
    vec3 v = normalize( camPos - fragPos );
    vec3 base = fragColor.rgb * colDiffuse.rgb;
    float dist = length( fragPos - camPos );
    float fogF = clamp( 1.0 - exp( -dist * fogDensity ), 0.0, 1.0 );
    if ( outline > 0.0 )
    {
        // A deep, warm version of the colour under it: soft, never black.
        vec3 c = mix( vec3( 0.16, 0.10, 0.08 ), base * 0.36, 0.5 );
        finalColor = vec4( mix( c, fogColor, fogF ), 1.0 );
        return;
    }
    float sh = sunShadow( n );
    float l = dot( n, sunDir ) * mix( 0.35, 1.0, sh );
    // Three soft steps: shade, half light, full light.
    float lv = smoothstep( -0.06, 0.06, l ) * 0.6 + smoothstep( 0.42, 0.52, l ) * 0.4;
    lv *= mix( 0.45, 1.0, sh );
    vec3 amb = mix( groundAmbient, skyAmbient, n.y * 0.5 + 0.5 );
    vec3 light = amb * 1.05 + sunColor * ( 0.2 + 0.72 * lv );
    // The floor: a toy in the shade is still a bright toy (a warm fill, never below this).
    light = max( light, vec3( 0.74, 0.70, 0.66 ) );
    vec3 col = base * light;
    if ( part == 1 )
    {
        // Eyes: dark and glossy, a sharp sparkle towards the sun and a soft one from the sky.
        col = base * ( 0.55 + 0.35 * lv );
        vec3 h = normalize( v + normalize( sunDir + vec3( 0.0, 0.6, 0.0 ) ) );
        float s = pow( max( dot( n, h ), 0.0 ), 60.0 );
        col += vec3( 1.0 ) * smoothstep( 0.35, 0.6, s ) * 0.9;
        finalColor = vec4( mix( col, fogColor, fogF ), 1.0 );
        return;
    }
    // A soft rim against the sky, stronger on the lit side.
    float rim = smoothstep( 0.6, 0.95, 1.0 - max( dot( n, v ), 0.0 ) );
    col += ( sunColor * 0.14 + skyAmbient * 0.12 ) * rim * ( 0.45 + 0.55 * lv ) * ( part == 2 ? 0.4 : 1.0 );
    vec3 haze = fogColor + sunColor * 0.12 * pow( max( dot( -v, sunDir ), 0.0 ), 6.0 );
    finalColor = vec4( mix( col, haze, fogF ), 1.0 );
}
)";

}   // namespace evergreen
