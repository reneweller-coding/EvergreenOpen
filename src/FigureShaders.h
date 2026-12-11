/**
 * @file FigureShaders.h
 * @brief The golfers' cel shading: soft light steps, a gentle rim, a dark warm outline (an inverted hull: the same
 *        mesh drawn again, pushed out along its normals, back faces only, as wide as each vertex asks), patterns on the
 *        clothes, and the painted cartoon face: big dark eyes with highlights that blink and turn into happy arcs or
 *        squeezed shut, small brows, a mouth from a little line to a wide open smile or an "o", rosy cheeks. Written for
 *        both dialects like Shaders.h (put through shaderSource()); the sun's shadow map and the frame's light come from
 *        Renderer::addLitShader().
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

/// The varyings of the figures' vertex stages.
#define EVERGREEN_FIGURE_VARYINGS "out vec3 fragPos;\nout vec3 fragNormal;\nout vec4 fragColor;\nout vec2 fragUv;\nout vec3 objPos;\n"

/// The outline: pushed out along the normal, a little wider with the distance so it stays visible.
#define EVERGREEN_FIGURE_OUTLINE                                                                                       \
    "    if ( outline > 0.0 ) wp.xyz += wn * outline * line * ( 1.0 + length( camPos - wp.xyz ) * 0.03 );\n"

/**
 * @brief Vertex stage of the skinned body (ES: the bone array fits GLES 3's uniform minimum, see SkinVs). The first
 *        texture coordinate holds the vertex's kind (FigureMesh.h) and its outline factor.
 */
inline const char *FigureSkinVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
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
)" EVERGREEN_FIGURE_VARYINGS R"(
void main()
{
<<<<<<< HEAD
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
=======
    mat4 skin = boneMatrices[int( vertexBoneIds.x )] * vertexBoneWeights.x +
                boneMatrices[int( vertexBoneIds.y )] * vertexBoneWeights.y +
                boneMatrices[int( vertexBoneIds.z )] * vertexBoneWeights.z +
                boneMatrices[int( vertexBoneIds.w )] * vertexBoneWeights.w;
    vec4 wp = matModel * ( skin * vec4( vertexPosition, 1.0 ) );
    vec3 wn = normalize( mat3( matModel ) * ( mat3( skin ) * vertexNormal ) );
    float line = vertexTexCoord.y;
>>>>>>> master
)" EVERGREEN_FIGURE_OUTLINE R"(
    fragPos = wp.xyz;
    fragNormal = wn;
    fragColor = vertexColor;
    fragUv = vertexTexCoord;
    objPos = vertexPosition;
    gl_Position = matProjection * matView * wp;
}
)";

/** @brief Vertex stage of the rigid parts (the club): vertex colours. */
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
    float line = 1.0;
)" EVERGREEN_FIGURE_OUTLINE R"(
    fragPos = wp.xyz;
    fragNormal = wn;
    fragColor = vertexColor;
    fragUv = vec2( 0.0, 1.0 );
    objPos = vertexPosition;
    gl_Position = matProjection * matView * wp;
}
)";

/**
 * @brief Fragment stage of the figures. part: 0 the skinned body (the vertex's kind: 0 plain, 1 the top's pattern, 2
 *        the face, 3 hair, 4 a sleeve's pattern, 5 ringed socks), 1 vertex colour times the tint. outfit: x top (TopE),
 *        y pattern, z legwear, w stripes per metre; vee: a vest's V (the point's height, slope, front); headC, headR: the
 *        head's ball (rest space); expr0: eyes open, eye shape (0 oval, 1 happy arcs, 2 squeezed), brows up, brows
 *        worried; expr1: smile (-1 .. 1), mouth open, mouth round, blush; expr2: look x, look y, brow asymmetry, mouth
 *        to the side; face: x freckles, y the eyes' size.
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
uniform vec3 cTop;
uniform vec3 cTop2;
uniform vec3 cHair;
uniform vec3 cIris;
uniform vec4 outfit;
uniform vec3 vee;
uniform vec3 headC;
uniform vec3 headR;
uniform vec4 expr0;
uniform vec4 expr1;
uniform vec4 expr2;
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
        // Looked up a little off the surface, towards the sun and along the normal: the round figure does not
        // shadow itself in speckles where its surface turns away from the light.
        vec3 p = fragPos + n * 0.03 + sunDir * 0.02;
        vec4 lp = lightVP * vec4( p, 1.0 );
        vec3 q = lp.xyz / lp.w * 0.5 + 0.5;
        if ( q.x > 0.0 && q.x < 1.0 && q.y > 0.0 && q.y < 1.0 && q.z < 1.0 )
        {
            float z = q.z - 0.0012, o = 1.5 * shadowTexel;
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

// The top's pattern on a colour: stripes (along t), or argyle diamonds (on p).
vec3 pattern( vec3 c, vec3 c2, vec2 p, float t )
{
    if ( outfit.y > 1.5 )
    {
        float u = p.x * 11.0 + p.y * 8.0, w = p.x * 11.0 - p.y * 8.0;
        float checker = mod( floor( u ) + floor( w ), 2.0 );
        float line = min( abs( fract( u + 0.5 ) - 0.5 ), abs( fract( w + 0.5 ) - 0.5 ) );
        float aa = fwidth( u ) + 1e-4;
        return mix( mix( c, c * 0.76, checker ), c2, 1.0 - smoothstep( 0.04, 0.04 + aa, line ) );
    }
    if ( outfit.y > 0.5 )
    {
        float s = abs( fract( t * outfit.w ) - 0.5 ) * 2.0;
        float aa = fwidth( t * outfit.w ) * 2.0 + 1e-4;
        return mix( c, c2, smoothstep( 0.5 - aa, 0.5 + aa, s ) );
    }
    return c;
}

float sdSeg( vec2 p, vec2 a, vec2 b )
{
    vec2 pa = p - a, ba = b - a;
    float h = clamp( dot( pa, ba ) / dot( ba, ba ), 0.0, 1.0 );
    return length( pa - ba * h );
}

// The distance to an arc y = k (1 - (x / w)^2) over |x| < w (round ends).
float sdArc( vec2 p, float w, float k )
{
    float x = clamp( p.x, -w, w );
    float y = k * ( 1.0 - ( x / w ) * ( x / w ) );
    float slope = -2.0 * k * x / ( w * w );
    return length( vec2( p.x - x, ( p.y - y ) / sqrt( 1.0 + slope * slope ) ) );
}

// The painted face on the head's ball; ink: how much of a feature (drawn unlit) covers the point.
vec3 paintFace( vec3 c, out float ink )
{
    ink = 0.0;
    vec3 d = normalize( ( objPos - headC ) / headR );
    if ( d.z < 0.1 ) return c;
    vec2 q = vec2( atan( d.x, d.z ), asin( clamp( d.y, -1.0, 1.0 ) ) );
    float aa = max( fwidth( q.x ), fwidth( q.y ) ) * 0.75 + 1e-4;
    float side = q.x >= 0.0 ? 1.0 : -1.0;
    vec2 look = expr2.xy * vec2( 0.035, 0.03 );

    // Rosy cheeks, freckles.
    vec2 ck = ( vec2( abs( q.x ), q.y ) - vec2( 0.46, -0.30 ) ) / vec2( 0.10, 0.062 );
    float blush = ( 1.0 - smoothstep( 0.2, 1.0, length( ck ) ) ) * ( 0.32 + 0.4 * expr1.w );
    c = mix( c, c * vec3( 1.06, 0.70, 0.70 ) + vec3( 0.07, 0.0, 0.01 ), blush );
    if ( face.x > 0.5 )
    {
        vec2 fp = ( vec2( abs( q.x ), q.y ) - vec2( 0.46, -0.25 ) ) * 48.0;
        float dots = 1.0 - smoothstep( 0.16, 0.30, length( fract( fp ) - 0.5 ) );
        c = mix( c, c * vec3( 0.80, 0.62, 0.52 ), dots * step( length( fp ), 3.2 ) * step( hash( floor( fp ) ), 0.5 ) );
    }

    // The mouth: a line that smiles or frowns, open into a D, or a round "o".
    vec2 mq = q - vec2( expr2.w * 0.04, -0.375 );
    float mw = 0.088;
    float smile = expr1.x, open = expr1.y, rnd = expr1.z;
    float mLine = 1.0 - smoothstep( -aa, aa, sdArc( mq, mw, -smile * 0.04 ) - 0.0125 );
    float x = mq.x / ( mw * 1.08 );
    float upper = -smile * 0.010 * ( 1.0 - x * x ) + 0.004;
    float lower = upper - open * 0.12 * sqrt( max( 1.0 - x * x, 0.0 ) );
    float dOpen = max( abs( mq.x ) - mw * 1.08, max( mq.y - upper, lower - mq.y ) );
    float mOpen = ( 1.0 - smoothstep( -aa, aa, dOpen ) ) * smoothstep( 0.04, 0.12, open );
    vec2 ro = vec2( 0.034, 0.042 ) * ( 0.6 + 0.6 * open );
    float mO = ( 1.0 - smoothstep( -aa, aa, ( length( mq / ro ) - 1.0 ) * ro.x ) ) * rnd;
    vec3 lips = vec3( 0.40, 0.14, 0.13 );
    vec3 inner = mix( vec3( 0.36, 0.10, 0.10 ), vec3( 0.92, 0.46, 0.50 ), smoothstep( lower + 0.04, lower + 0.01, mq.y ) );
    float mMain = max( mLine, mOpen ) * ( 1.0 - rnd );
    c = mix( c, mix( lips, inner, mOpen ), mMain );
    c = mix( c, vec3( 0.30, 0.09, 0.09 ), mO );
    ink = max( ink, max( mMain, mO ) );

    // The eyes: dark ovals with highlights; a line when closed; happy arcs; squeezed shut.
    float eyeOpen = clamp( expr0.x, 0.0, 1.25 ), shape = expr0.y;
    vec2 r = vec2( 0.122, 0.155 * max( eyeOpen, 0.08 ) ) * face.y;
    vec2 e = ( q - vec2( side * ( 0.33 + 0.02 * face.y ), -0.12 ) - look ) / face.y;
    r /= face.y;
    float aaE = aa / face.y;
    float fillOval = 1.0 - smoothstep( -aaE, aaE, ( length( e / r ) - 1.0 ) * min( r.x, r.y ) );
    float lid = 1.0 - smoothstep( -aaE, aaE, sdArc( e + vec2( 0.0, 0.01 ), 0.105, -0.03 ) - 0.014 );
    float closed = 1.0 - smoothstep( 0.12, 0.30, eyeOpen );
    float m0 = mix( fillOval, lid, closed );
    float m1 = 1.0 - smoothstep( -aaE, aaE, sdArc( e + vec2( 0.0, 0.04 ), 0.115, 0.075 ) - 0.021 );
    vec2 apex = vec2( -side * 0.05, 0.0 );
    float m2 = 1.0 - smoothstep( -aaE, aaE, min( sdSeg( e, apex, vec2( side * 0.07, 0.065 ) ), sdSeg( e, apex, vec2( side * 0.07, -0.065 ) ) ) - 0.019 );
    float w1 = clamp( shape, 0.0, 1.0 ), w2 = clamp( shape - 1.0, 0.0, 1.0 );
    float eye = mix( mix( m0, m1, w1 ), m2, w2 );
    vec3 dark = vec3( 0.08, 0.06, 0.07 ) + cIris * 0.10;
    float plain = ( 1.0 - closed ) * ( 1.0 - max( w1, w2 ) );
    vec3 ec = mix( dark, cIris * 0.9 + 0.05, smoothstep( 0.1, -0.95, e.y / r.y ) * 0.65 * plain );
    float k = r.y / 0.155;
    float hl = 1.0 - smoothstep( -aaE, aaE, length( e - vec2( 0.040, 0.056 * k ) ) - 0.040 * min( k * 1.2, 1.0 ) );
    float hl2 = 1.0 - smoothstep( -aaE, aaE, length( e - vec2( -0.042, -0.072 * k ) ) - 0.018 * min( k * 1.2, 1.0 ) );
    ec = mix( ec, vec3( 1.0 ), max( hl, hl2 * 0.9 ) * plain * fillOval );
    c = mix( c, ec, eye );
    ink = max( ink, eye );

    // The brows: short soft strokes, up when surprised, the inner ends up when worried (down when set on it).
    float raise = expr0.z + expr2.z * side, worry = expr0.w;
    vec2 bc = vec2( side * 0.35, 0.115 + 0.04 * raise ) + look * 0.5;
    float dB = sdSeg( q, bc + vec2( -side * 0.055, 0.034 * worry ), bc + vec2( side * 0.055, -0.014 * worry ) ) - 0.0165;
    float brow = 1.0 - smoothstep( -aa, aa, dB );
    c = mix( c, cHair * 0.62 + vec3( 0.04, 0.03, 0.02 ), brow );
    ink = max( ink, brow );
    return c;
}

void main()
{
    vec3 n = normalize( fragNormal );
    if ( !gl_FrontFacing ) n = -n;
    vec3 v = normalize( camPos - fragPos );
    float kind = part == 0 ? floor( fragUv.x + 0.5 ) : 0.0;
    vec3 base = fragColor.rgb * ( part == 0 ? vec3( 1.0 ) : colDiffuse.rgb );
    float ink = 0.0;
    if ( kind == 1.0 )
    {
        base = pattern( base, cTop2, objPos.xy, objPos.y );
        // A vest's V-neck shows the polo under it.
        if ( outfit.x > 1.5 && objPos.z > vee.z && abs( objPos.x ) < ( objPos.y - vee.x ) * vee.y ) base = cTop2;
    }
    else if ( kind == 4.0 ) base = pattern( base, cTop2, objPos.xy, abs( objPos.x ) );
    else if ( kind == 5.0 ) base = mix( base, cTop, step( 0.5, fract( objPos.y * 26.0 ) ) * 0.4 );
    else if ( kind == 2.0 ) base = paintFace( base, ink );
    else if ( kind == 3.0 )
    {
        vec3 d = normalize( ( objPos - headC ) / headR );
        float strands = noise( vec2( atan( d.x, d.z ) * 22.0, d.y * 3.0 ) );
        base *= 0.92 + 0.14 * strands;
    }

    float dist = length( fragPos - camPos );
    float fogF = clamp( 1.0 - exp( -dist * fogDensity ), 0.0, 1.0 );
    if ( outline > 0.0 )
    {
        // The outline: a deep, warm version of the colour under it.
        vec3 c = mix( vec3( 0.10, 0.07, 0.06 ), base * 0.30, 0.45 );
        finalColor = vec4( mix( c, fogColor, fogF ), 1.0 );
        return;
    }
    float sh = sunShadow( n );
    float l = dot( n, sunDir ) * sh;
    // Soft steps: shade, half light, full light; gentler on the face.
    float lv = smoothstep( -0.06, 0.06, l ) * 0.55 + smoothstep( 0.34, 0.48, l ) * 0.45;
    if ( kind == 2.0 ) lv = mix( lv, 1.0, 0.35 );
    vec3 amb = mix( groundAmbient, skyAmbient, n.y * 0.5 + 0.5 );
    vec3 col = base * ( amb * 1.15 + sunColor * ( 0.14 + 0.76 * lv ) );
    // A soft rim on the lit side (none at the very edge, where the outline is).
    float fres = 1.0 - max( dot( n, v ), 0.0 );
    float rim = smoothstep( 0.55, 0.8, fres ) * ( 1.0 - smoothstep( 0.9, 0.98, fres ) );
    col += ( sunColor * 0.10 + skyAmbient * 0.06 ) * rim * lv;
    // A small cartoon highlight on hair.
    vec3 h = normalize( v + sunDir );
    if ( kind == 3.0 ) col += sunColor * smoothstep( 0.90, 0.95, dot( n, h ) ) * sh * 0.10;
    // The face's features: nearly flat, a touch of the light.
    col = mix( col, base * ( amb * 0.55 + sunColor * ( 0.40 + 0.12 * sh ) ), ink );
    vec3 haze = fogColor + sunColor * 0.12 * pow( max( dot( -v, sunDir ), 0.0 ), 6.0 );
    finalColor = vec4( mix( col, haze, fogF ), 1.0 );
}
)";

}   // namespace evergreen
