/**
 * @file FigureShaders.h
 * @brief The golfers' cel shading: two or three light steps, a soft rim, a dark outline (an inverted hull: the same
 *        mesh drawn again, pushed out along its normals, back faces only), the clothes painted by zones of the base
 *        body's rest pose (a T-pose, 1.8 m), the cartoon face. Written for both dialects like Shaders.h (put through
 *        shaderSource()); the sun's shadow map and the frame's light come from Renderer::addLitShader().
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

/// The varyings of the figures' vertex stages.
#define EVERGREEN_FIGURE_VARYINGS "out vec3 fragPos;\nout vec3 fragNormal;\nout vec4 fragColor;\nout vec2 fragUv;\nout vec3 objPos;\n"

/// The outline: pushed out along the normal, a little wider with the distance so it stays visible.
#define EVERGREEN_FIGURE_OUTLINE                                                                                       \
    "    if ( outline > 0.0 ) wp.xyz += wn * outline * ( 1.0 + length( camPos - wp.xyz ) * 0.035 );\n"

/** @brief Vertex stage of the skinned body (ES: the bone array fits GLES 3's uniform minimum, see SkinVs). */
inline const char *FigureSkinVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexBoneIds;
in vec4 vertexBoneWeights;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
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
uniform float outline;
uniform vec3 camPos;
uniform vec4 face;
)" EVERGREEN_FIGURE_VARYINGS R"(
void main()
{
    mat4 skin = bone( int( vertexBoneIds.x ) ) * vertexBoneWeights.x + bone( int( vertexBoneIds.y ) ) * vertexBoneWeights.y +
                bone( int( vertexBoneIds.z ) ) * vertexBoneWeights.z + bone( int( vertexBoneIds.w ) ) * vertexBoneWeights.w;
    // Cloth hangs smoother than the muscles under it: the normals of the torso, the arms and the legs are drawn
    // towards a round tube's about each limb (the rest pose's axes), keeping their own slope along it.
    vec3 p = vertexPosition, n0 = vertexNormal;
    float ax = abs( p.x );
    // A cartoon face: the nose and the lips pressed flat (in front of face.y).
    if ( p.y > 1.55 && p.z > face.y ) p.z = face.y + ( p.z - face.y ) * 0.35;
    if ( p.y > 0.15 && p.y < 1.47 && ax < 0.69 )
    {
        vec3 tube = n0;
        if ( p.y > 1.30 && ax > 0.17 )
        {
            vec2 r = normalize( vec2( p.y - 1.455, p.z + 0.07 ) + vec2( 1e-4 ) ) * sqrt( max( 1.0 - n0.x * n0.x, 0.0 ) );
            tube = vec3( n0.x, r.x, r.y );
        }
        else
        {
            vec2 c = p.y > 0.95 ? vec2( 0.0, -0.01 ) : vec2( sign( p.x ) * 0.10, -0.03 );
            vec2 r = normalize( vec2( p.x, p.z ) - c + vec2( 1e-4 ) ) * sqrt( max( 1.0 - n0.y * n0.y, 0.0 ) );
            tube = vec3( r.x, n0.y, r.y );
        }
        n0 = normalize( mix( n0, tube, 0.6 ) );
    }
    vec4 wp = matModel * ( skin * vec4( p, 1.0 ) );
    vec3 wn = normalize( mat3( matModel ) * ( mat3( skin ) * n0 ) );
)" EVERGREEN_FIGURE_OUTLINE R"(
    fragPos = wp.xyz;
    fragNormal = wn;
    fragColor = vec4( 1.0 );
    fragUv = vertexTexCoord;
    objPos = vertexPosition;
    gl_Position = matProjection * matView * wp;
}
)";

/** @brief Vertex stage of the rigid parts (hair, headwear, eyes, the club): vertex colours. */
inline const char *FigureRigidVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
uniform float outline;
uniform vec3 camPos;
)" EVERGREEN_FIGURE_VARYINGS R"(
void main()
{
    vec4 wp = matModel * vec4( vertexPosition, 1.0 );
    vec3 wn = normalize( mat3( matModel ) * vertexNormal );
)" EVERGREEN_FIGURE_OUTLINE R"(
    fragPos = wp.xyz;
    fragNormal = wn;
    fragColor = vertexColor;
    fragUv = vertexTexCoord;
    objPos = vertexPosition;
    gl_Position = matProjection * matView * wp;
}
)";

/**
 * @brief Fragment stage of the figures. part: 0 the body (zones), 1 vertex colour times the tint, 2 hair (the tint,
 *        with strands), 3 flat (the eyes: barely shaded, no outline). outfit: x top (TopE), y pattern, z legwear
 *        (LegwearE), w the head's measured eye height; face: x mouth height, y the face's front (z), z freckles,
 *        w the eyes' distance from the middle.
 */
inline const char *FigureFs = R"(
in vec3 fragPos;
in vec3 fragNormal;
in vec4 fragColor;
in vec2 fragUv;
in vec3 objPos;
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
uniform vec3 cSkin;
uniform vec3 cTop;
uniform vec3 cTop2;
uniform vec3 cLegs;
uniform vec3 cShoes;
uniform vec3 cSocks;
uniform vec3 cGlove;
uniform vec3 cHair;
uniform vec4 outfit;
uniform vec4 face;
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
            // A wider bias than the scenery's: the figure shades itself by its light steps already.
            float bias = 0.0008 + 0.002 * ( 1.0 - max( dot( n, sunDir ), 0.0 ) );
            float z = q.z - bias, o = 1.2 * shadowTexel;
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

// A soft-edged band for painting: 1 inside [a, b].
float band( float x, float a, float b, float w ) { return smoothstep( a - w, a + w, x ) * ( 1.0 - smoothstep( b - w, b + w, x ) ); }

// The top's pattern on a colour: stripes across, or argyle diamonds.
vec3 pattern( vec3 c, vec3 c2, vec2 p )
{
    if ( outfit.y > 1.5 )
    {
        float u = p.x * 7.0 + p.y * 5.0, w = p.x * 7.0 - p.y * 5.0;
        float checker = mod( floor( u ) + floor( w ), 2.0 );
        float line = min( abs( fract( u + 0.5 ) - 0.5 ), abs( fract( w + 0.5 ) - 0.5 ) );
        return mix( mix( c, c * 0.74, checker ), c2, 1.0 - smoothstep( 0.03, 0.06, line ) );
    }
    if ( outfit.y > 0.5 ) return mix( c, c2, smoothstep( 0.45, 0.55, abs( fract( p.y * 9.0 ) - 0.5 ) * 2.0 ) );
    return c;
}

vec3 bodyColour( out float ink )
{
    // The rest pose: arms out along x at 1.455 m, the neck at 1.52, the waist at 0.97, the knees at 0.54.
    ink = 0.0;
    float x = objPos.x, y = objPos.y, z = objPos.z, ax = abs( x );
    float top = outfit.x, legs = outfit.z;
    float fine = 0.95 + 0.07 * noise( objPos.xy * 140.0 );
    // The head and the neck.
    if ( y > 1.50 + 0.6 * max( ax - 0.07, 0.0 ) || ( y > 1.45 && ax < 0.07 && ( top < 0.5 || top > 1.5 ) && z > -0.02 && y > 1.47 ) )
    {
        vec3 c = cSkin;
        float eyeY = outfit.w, mouthY = face.x, front = face.y;
        if ( z > front - 0.045 && y > 1.55 )
        {
            // Rosy cheeks, a smile, freckles.
            vec2 ch = vec2( ax - face.w - 0.012, y - ( eyeY - 0.036 ) );
            c = mix( c, c * vec3( 1.08, 0.80, 0.78 ), ( 1.0 - smoothstep( 0.008, 0.02, length( ch ) ) ) * 0.55 );
            if ( face.z > 0.5 )
            {
                vec2 fp = vec2( ax - face.w, y - ( eyeY - 0.028 ) ) * 260.0;
                float dot3 = 1.0 - smoothstep( 0.18, 0.32, length( fract( fp ) - 0.5 ) );
                c = mix( c, c * vec3( 0.78, 0.6, 0.5 ), dot3 * step( length( fp ), 4.2 ) * step( hash( floor( fp ) ), 0.55 ) );
            }
            float smile = abs( y - ( mouthY + 38.0 * x * x ) );
            if ( ax < 0.021 && smile < 0.0026 ) { c = vec3( 0.36, 0.16, 0.14 ); ink = 1.0; }
        }
        return c;
    }
    // Hands: the left (lead) one in its glove.
    if ( ax > 0.69 ) return x > 0.0 ? cGlove * fine : cSkin;
    // The arms: sleeves, short or long, with a hem.
    if ( ax > 0.17 && y > 1.30 )
    {
        float sleeve = top > 0.5 && top < 1.5 ? 0.66 : 0.355;
        vec3 sc = top > 1.5 ? cTop2 : cTop;
        if ( ax < sleeve - 0.025 ) return pattern( sc, cTop2, objPos.xy ) * fine;
        if ( ax < sleeve ) return mix( sc, top > 0.5 && top < 1.5 ? sc * 0.8 : cTop2, 0.7 ) * fine;
        return cSkin;
    }
    // The torso: polo (collar and buttons), sweater (a rib at the neck and the waist), vest (a V over the polo).
    if ( y > 0.965 )
    {
        if ( y > 1.43 && y < 1.51 && length( vec2( x, z + 0.025 ) ) < 0.088 )
            return top > 0.5 && top < 1.5 ? cTop * 0.82 : ( top > 1.5 ? cTop2 : cTop2 );
        if ( top > 1.5 )
        {
            float v = z > 0.0 && ax < ( y - 1.18 ) * 0.42 ? 1.0 : 0.0;
            if ( v > 0.5 ) return cTop2 * fine;
            if ( y < 1.0 ) return cTop * 0.82;
            return pattern( cTop, cTop2, objPos.xy ) * fine;
        }
        if ( top > 0.5 && y < 1.0 ) return cTop * 0.82;
        vec3 c = pattern( cTop, cTop2, objPos.xy ) * fine;
        if ( top < 0.5 && z > 0.05 && ax < 0.007 && y > 1.37 && y < 1.44 ) c = mix( c, cTop2, 0.85 );
        return c;
    }
    // The belt.
    if ( y > 0.935 ) return legs > 1.5 && legs < 2.5 ? cLegs * 0.85 : vec3( 0.22, 0.16, 0.12 );
    // Shoes with a light sole.
    if ( y < 0.13 )
    {
        if ( y < 0.010 ) return cShoes * 0.6 + 0.25;
        return cShoes * ( z > 0.06 ? 1.06 : 1.0 );
    }
    // Trousers, shorts, the skirt's colour on the thighs, plus fours.
    float hem = legs < 0.5 ? 0.13 : legs < 1.5 ? 0.60 : legs < 2.5 ? 0.66 : 0.42;
    if ( y > hem ) return cLegs * ( 0.94 + 0.08 * noise( objPos.xy * 80.0 ) ) * ( legs < 0.5 && y < 0.16 ? 0.9 : 1.0 );
    float sock = legs > 2.5 ? 0.42 : 0.25;
    if ( y < sock )
    {
        vec3 s = cSocks;
        if ( legs > 2.5 ) s = mix( s, cTop, step( 0.5, fract( y * 22.0 ) ) * 0.35 );
        return s * ( y > sock - 0.02 ? 0.9 : 1.0 );
    }
    return cSkin;
}

void main()
{
    vec3 n = normalize( fragNormal );
    if ( !gl_FrontFacing ) n = -n;
    vec3 v = normalize( camPos - fragPos );
    float ink = 0.0;
    vec3 base;
    if ( part == 0 ) base = bodyColour( ink );
    else if ( part == 2 ) base = colDiffuse.rgb * ( 0.9 + 0.16 * noise( vec2( objPos.x * 260.0, objPos.y * 50.0 + objPos.z * 260.0 ) ) );
    else base = fragColor.rgb * colDiffuse.rgb;

    float dist = length( fragPos - camPos );
    float fogF = clamp( 1.0 - exp( -dist * fogDensity ), 0.0, 1.0 );
    if ( outline > 0.0 )
    {
        // The outline: a deep, warm version of the colour under it.
        vec3 c = mix( vec3( 0.10, 0.07, 0.06 ), base * 0.28, 0.45 );
        finalColor = vec4( mix( c, fogColor, fogF ), 1.0 );
        return;
    }
    float sh = sunShadow( n );
    float l = dot( n, sunDir ) * sh;
    // Three steps: shade, half light, full light; the steps' edges a little soft.
    float lv = smoothstep( -0.04, 0.04, l ) * 0.55 + smoothstep( 0.38, 0.46, l ) * 0.45;
    vec3 amb = mix( groundAmbient, skyAmbient, n.y * 0.5 + 0.5 );
    vec3 col;
    if ( part == 3 ) col = base * ( amb * 0.7 + sunColor * ( 0.45 + 0.15 * sh ) );
    else col = base * ( amb * 1.1 + sunColor * ( 0.12 + 0.78 * lv ) );
    // A soft rim against the sky, stronger on the lit side.
    float rim = smoothstep( 0.62, 0.92, 1.0 - max( dot( n, v ), 0.0 ) );
    col += ( sunColor * 0.16 + skyAmbient * 0.12 ) * rim * ( 0.4 + 0.6 * lv ) * ( part == 3 ? 0.0 : 1.0 );
    // A small cartoon highlight on hair and shoes.
    vec3 h = normalize( v + sunDir );
    float spec = step( 0.94, dot( n, h ) ) * sh;
    if ( part == 2 ) col += sunColor * spec * 0.12;
    if ( ink > 0.5 ) col = base * 0.8;
    vec3 haze = fogColor + sunColor * 0.12 * pow( max( dot( -v, sunDir ), 0.0 ), 6.0 );
    finalColor = vec4( mix( col, haze, fogF ), 1.0 );
}
)";

}   // namespace evergreen
