/**
 * @file FigureShaders.h
 * @brief The golfers' cel shading: soft light steps, a gentle rim, a dark warm outline (an inverted hull: the same
 *        mesh drawn again, pushed out along its normals, back faces only, as wide as each vertex asks), patterns on the
 *        clothes, and the painted cartoon face: big dark eyes with highlights that blink and turn into happy arcs or
 *        squeezed shut, small brows, a mouth from a little line to a wide open smile or an "o", rosy cheeks. From further
 *        away the face is drawn like a caricature: no stroke gets thinner than the picture can show, the brows, the
 *        mouth and what they say grow (paintFace(), `away`). Written for both dialects like Shaders.h (put through shaderSource()); the sun's shadow map and the frame's light come from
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
    "    if ( outline > 0.0 ) wp.xyz += wn * outline * line * ( 1.0 + length( camPos - wp.xyz ) * 0.055 );\n"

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
    mat4 skin = bone( int( vertexBoneIds.x ) ) * vertexBoneWeights.x + bone( int( vertexBoneIds.y ) ) * vertexBoneWeights.y +
                bone( int( vertexBoneIds.z ) ) * vertexBoneWeights.z + bone( int( vertexBoneIds.w ) ) * vertexBoneWeights.w;
    vec4 wp = matModel * ( skin * vec4( vertexPosition, 1.0 ) );
    vec3 wn = normalize( mat3( matModel ) * ( mat3( skin ) * vertexNormal ) );
    float line = vertexTexCoord.y;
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
 *        to the side; face: x freckles, y the eyes' size, z the eyes' shape (0 oval, 1 round, 2 beady), w sleepy lids;
 *        face2: the brows' thickness, arch, tilt (outer ends up), length; face3: the mouth's width, style (0 soft, 1 wide,
 *        2 ":3", 3 gap-toothed, 4 rosebud), dimples, the cheeks' blush; face4: wrinkles (laugh lines, crow's feet), the
 *        eyes' gap, lashes, the brows' height; face5: how much lower the mouth sits (in a beard), the nose's size; cBrow:
 *        the brows' colour. outfit.x 3: a rain jacket (zip, sheen); outfit.y
 *        3: gingham checks, 4: cable knit, 5: acorns.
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
uniform vec4 face2;
uniform vec4 face3;
uniform vec4 face4;
uniform vec2 face5;
uniform vec3 cBrow;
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

// The top's pattern on a colour: stripes (along t), argyle diamonds (on p), gingham checks, cable knit.
vec3 pattern( vec3 c, vec3 c2, vec2 p, float t )
{
    if ( outfit.y > 4.5 )
    {
        // Acorns (an album reward): little nuts under their caps, on a staggered grid.
        vec2 g = p * vec2( 8.0, 9.0 );
        g.x += mod( floor( g.y ), 2.0 ) * 0.5;
        vec2 q = fract( g ) - vec2( 0.5, 0.45 );
        float aa = fwidth( g.y ) * 3.0 + 0.02;
        float nut = 1.0 - smoothstep( 1.0 - aa, 1.0 + aa, length( q * vec2( 6.8, 5.0 + 2.5 * step( q.y, 0.0 ) ) ) );
        float cap = 1.0 - smoothstep( 1.0 - aa, 1.0 + aa, length( ( q - vec2( 0.0, 0.12 ) ) * vec2( 5.6, 10.0 ) ) );
        float stem = ( 1.0 - smoothstep( 0.025, 0.045, abs( q.x ) ) ) * step( 0.2, q.y ) * step( q.y, 0.31 );
        vec3 r = mix( c, mix( c2, vec3( 0.80, 0.56, 0.32 ), 0.5 ), nut );
        return mix( r, c2 * 0.8, max( cap, stem ) );
    }
    if ( outfit.y > 3.5 )
    {
        // Cable knit: braided columns between purl ribs, in the colour's own shades.
        float u = p.x * 15.0, cu = fract( u );
        float rope = fract( p.y * 22.0 + ( cu < 0.5 ? cu : 1.0 - cu ) * 1.3 );
        float braid = smoothstep( 0.0, 0.18, rope ) * smoothstep( 1.0, 0.62, rope );
        float rib = 0.5 + 0.5 * cos( cu * 12.566 );
        float k = mod( floor( u ), 2.0 ) < 0.5 ? braid : rib * 0.6 + 0.2;
        return mix( mix( c2, c, 0.35 ), c, k );
    }
    if ( outfit.y > 2.5 )
    {
        // Gingham: crossing bands, darker where they cross.
        vec2 g = p * 13.0;
        vec2 aa = fwidth( g ) + 1e-4;
        float a = smoothstep( 0.5 - aa.x, 0.5 + aa.x, abs( fract( g.x ) - 0.5 ) * 2.0 );
        float b = smoothstep( 0.5 - aa.y, 0.5 + aa.y, abs( fract( g.y ) - 0.5 ) * 2.0 );
        return mix( c2, c, ( a + b ) * 0.5 );
    }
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
    vec2 look = expr2.xy * vec2( 0.050, 0.040 );
    // How coarse the picture is: the head's angle per pixel (the less foreshortened way), and from it how far away the
    // face is (0 close up .. 1 a head of some fifty pixels).
    float px = min( length( dFdx( objPos ) ), length( dFdy( objPos ) ) ) / headR.x;
    float away = smoothstep( 0.010, 0.038, px );

    // Rosy cheeks, freckles.
    vec2 ck = ( vec2( abs( q.x ), q.y ) - vec2( 0.46, -0.30 ) ) / vec2( 0.10, 0.062 );
    float blush = min( ( 1.0 - smoothstep( 0.2, 1.0, length( ck ) ) ) * ( 0.32 + 0.4 * expr1.w ) * face3.w * ( 1.0 + 0.5 * away ), 1.0 );
    c = mix( c, c * vec3( 1.06, 0.70, 0.70 ) + vec3( 0.07, 0.0, 0.01 ), blush );
    if ( face.x > 0.5 )
    {
        vec2 fp = ( vec2( abs( q.x ), q.y ) - vec2( 0.46, -0.25 ) ) * 48.0;
        float dots = 1.0 - smoothstep( 0.16, 0.30, length( fract( fp ) - 0.5 ) );
        c = mix( c, c * vec3( 0.80, 0.62, 0.52 ), dots * step( length( fp ), 3.2 ) * step( hash( floor( fp ) ), 0.5 ) );
    }
    // The nose's soft shadow on the face.
    vec2 ns = ( q - vec2( 0.0, -0.262 - 0.018 * face5.y ) ) / ( vec2( 0.115, 0.080 ) * face5.y );
    c *= mix( vec3( 1.0 ), vec3( 0.86, 0.72, 0.66 ), 1.0 - smoothstep( 0.55, 1.0, length( ns ) ) );
    float eyeX = 0.33 + 0.02 * face.y + face4.y;
    if ( face4.x > 0.01 )
    {
        // Lines of a life of smiling: laugh lines beside the nose, crow's feet at the eyes' outer corners.
        vec2 a = vec2( abs( q.x ), q.y );
        float lw = 0.0065;
        float laugh = sdArc( vec2( a.y + 0.30, a.x - 0.135 - 0.02 * expr1.x ) * vec2( 1.0, -1.0 ), 0.06, 0.018 ) - lw;
        float crow = 1e3;
        vec2 o = vec2( eyeX + 0.135 * face.y + 0.02, -0.11 );
        for ( int i = 0; i < 3; ++i )
        {
            float an = ( float( i ) - 1.0 ) * 0.42;
            crow = min( crow, sdSeg( a, o + vec2( cos( an ), sin( an ) ) * 0.012, o + vec2( cos( an ), sin( an ) ) * 0.05 ) - lw * 0.9 );
        }
        float wr = ( 1.0 - smoothstep( -aa, aa, min( laugh, crow ) ) ) * face4.x;
        c = mix( c, c * vec3( 0.70, 0.54, 0.48 ), wr * 0.75 );
    }

    // The mouth: a line that smiles or frowns, open into a D (the upper teeth showing), or a round "o"; by style wide,
    // a ":3", a gap-toothed grin, a rosebud.
    float style = floor( face3.y + 0.5 );
    vec2 mq = q - vec2( expr2.w * 0.045, -0.385 - face5.x );
    mq.y -= expr2.w * ( 0.32 + 0.16 * away ) * mq.x;   // pulled to one side, that corner goes up: a wry smile
    float mw = 0.106 * face3.x * ( style == 1.0 ? 1.25 : style == 4.0 ? 0.76 : 1.0 ) * ( 1.0 + 0.60 * away );
    float lineW = max( style == 1.0 ? 0.0170 : style == 4.0 ? 0.0165 : 0.0148, 0.85 * px );
    float smile = expr1.x, open = expr1.y, rnd = expr1.z;
    float closedM = 1.0 - smoothstep( 0.04, 0.12, open );
    float dLine = sdArc( mq, mw, -smile * 0.054 * ( 1.0 + 0.85 * away ) ) - lineW;
    if ( style == 2.0 )
    {
        // ":3": two small arcs meeting under the nose.
        float ck2 = -max( smile, 0.2 ) * 0.042, hw = 0.042 * ( 1.0 + 0.45 * away );
        float cat = min( sdArc( mq - vec2( hw, 0.0 ), hw, ck2 ), sdArc( mq + vec2( hw, 0.0 ), hw, ck2 ) ) - max( 0.0135, 0.70 * px );
        dLine = mix( dLine, cat, closedM * step( 0.0, smile ) );
    }
    float mLine = 1.0 - smoothstep( -aa, aa, dLine );
    float x = mq.x / ( mw * 1.08 );
    float upper = -smile * 0.014 * ( 1.0 - x * x ) + 0.004;
    float lower = upper - open * 0.150 * ( 1.0 + 0.2 * away ) * sqrt( max( 1.0 - x * x, 0.0 ) );
    float dOpen = max( abs( mq.x ) - mw * 1.08, max( mq.y - upper, lower - mq.y ) );
    float opened = smoothstep( 0.04, 0.12, open );
    float mOpen = ( 1.0 - smoothstep( -aa, aa, dOpen ) ) * opened;
    float mRim = ( 1.0 - smoothstep( -aa, aa, abs( dOpen ) - lineW * 0.55 ) ) * opened;
    vec2 ro = vec2( 0.046, 0.058 ) * ( 0.6 + 0.7 * open ) * ( 1.0 + 0.25 * away );
    float mO = ( 1.0 - smoothstep( -aa, aa, ( length( mq / ro ) - 1.0 ) * ro.x ) ) * rnd;
    vec3 lips = style == 4.0 ? vec3( 0.66, 0.24, 0.28 ) : vec3( 0.36, 0.12, 0.11 );
    vec3 inner = mix( vec3( 0.36, 0.10, 0.10 ), vec3( 0.92, 0.46, 0.50 ), smoothstep( lower + 0.055, lower + 0.015, mq.y ) );
    // The upper teeth: a white band under the lip (a gap in the middle for the gap-toothed grin).
    float teethH = min( 0.034, ( upper - lower ) * 0.42 );
    float teeth = smoothstep( upper - teethH - aa, upper - teethH + aa, mq.y ) * smoothstep( 0.1, 0.25, open );
    if ( style == 3.0 ) teeth *= smoothstep( 0.010, 0.010 + aa, abs( mq.x ) );
    else teeth *= 1.0 - smoothstep( mw * 0.70, mw * 0.90, abs( mq.x ) );
    inner = mix( inner, vec3( 0.98, 0.96, 0.92 ), teeth );
    float mMain = max( max( mLine * ( 1.0 - opened ), mOpen ), mRim ) * ( 1.0 - rnd );
    if ( style == 3.0 )
    {
        // The gap-toothed one sticks the tip of the tongue out when it matters.
        float tip = smoothstep( 0.35, 0.6, -expr0.w ) * closedM * ( 1.0 - rnd );
        vec2 tq = ( mq - vec2( mw * 0.45, -0.018 ) ) / vec2( 0.034, 0.036 );
        float tg = ( 1.0 - smoothstep( -aa, aa, ( length( tq ) - 1.0 ) * 0.034 ) ) * step( mq.y, 0.004 ) * tip;
        c = mix( c, vec3( 0.90, 0.42, 0.46 ), tg );
        ink = max( ink, tg );
    }
    c = mix( c, mix( lips, inner, mOpen * ( 1.0 - mRim ) ), mMain );
    c = mix( c, vec3( 0.30, 0.09, 0.09 ), mO );
    ink = max( ink, max( mMain, mO ) );
    if ( face3.z > 0.5 )
    {
        // Dimples by the corners when smiling.
        vec2 dq = vec2( abs( mq.x ) - mw * 1.20, mq.y - upper - 0.012 );
        float dim = ( 1.0 - smoothstep( -aa, aa, sdArc( dq.yx, 0.019, 0.007 ) - 0.006 ) ) * smoothstep( 0.3, 0.75, smile );
        c = mix( c, c * vec3( 0.74, 0.55, 0.50 ), dim * 0.8 );
    }

    // The eyes: dark ovals with highlights; a line when closed; happy arcs; squeezed shut.
    float eyeOpen = clamp( expr0.x, 0.0, 1.25 ), shape = expr0.y;
    float eyeKind = floor( face.z + 0.5 );
    vec2 rb = eyeKind == 1.0 ? vec2( 0.136, 0.146 ) : eyeKind == 2.0 ? vec2( 0.078, 0.088 ) : vec2( 0.122, 0.155 );
    float eyeSize = face.y * ( 1.0 + 0.10 * away );
    vec2 r = vec2( rb.x, rb.y * max( eyeOpen, 0.08 ) );
    vec2 e = ( q - vec2( side * eyeX, -0.12 ) - look ) / eyeSize;
    float aaE = aa / eyeSize, thin = px / eyeSize;
    float fillOval = 1.0 - smoothstep( -aaE, aaE, ( length( e / r ) - 1.0 ) * min( r.x, r.y ) );
    float lid = 1.0 - smoothstep( -aaE, aaE, sdArc( e + vec2( 0.0, 0.01 ), 0.105, -0.034 ) - max( 0.016, 0.75 * thin ) );
    float closed = 1.0 - smoothstep( 0.12, 0.30, eyeOpen );
    float m0 = mix( fillOval, lid, closed );
    float m1 = 1.0 - smoothstep( -aaE, aaE, sdArc( e + vec2( 0.0, 0.04 ), 0.115, 0.080 ) - max( 0.023, 0.85 * thin ) );
    vec2 apex = vec2( -side * 0.05, 0.0 );
    float m2 = 1.0 - smoothstep( -aaE, aaE, min( sdSeg( e, apex, vec2( side * 0.08, 0.075 ) ), sdSeg( e, apex, vec2( side * 0.08, -0.075 ) ) ) - max( 0.020, 0.75 * thin ) );
    float w1 = clamp( shape, 0.0, 1.0 ), w2 = clamp( shape - 1.0, 0.0, 1.0 );
    float eye = mix( mix( m0, m1, w1 ), m2, w2 );
    vec3 dark = vec3( 0.08, 0.06, 0.07 ) + cIris * 0.10;
    float plain = ( 1.0 - closed ) * ( 1.0 - max( w1, w2 ) );
    vec3 ec = mix( dark, cIris * 1.0 + 0.05, smoothstep( 0.15, -0.90, e.y / r.y ) * ( 0.75 - 0.35 * away ) * plain );
    float k = r.y / 0.155;
    float kx = rb.x / 0.122;
    float hl = 1.0 - smoothstep( -aaE, aaE, length( e - vec2( 0.040 * kx, 0.056 * k ) ) - 0.040 * ( 1.0 - 0.10 * away ) * min( k * 1.2, 1.0 ) * min( kx * 1.15, 1.0 ) );
    float hl2 = 1.0 - smoothstep( -aaE, aaE, length( e - vec2( -0.042 * kx, -0.072 * k ) ) - 0.018 * min( k * 1.2, 1.0 ) );
    ec = mix( ec, vec3( 1.0 ), max( hl, hl2 * ( 0.9 - 0.8 * away ) ) * plain * fillOval );
    // Sleepy lids: the top of an open eye under a lid of skin with a soft line.
    float lidOn = step( 0.01, face.w ) * plain;
    float lidY = r.y * ( 1.0 - 1.15 * face.w ) - 0.012 * ( e.x / r.x ) * ( e.x / r.x );
    float under = smoothstep( lidY - aaE, lidY + aaE, e.y ) * lidOn;
    float lidLine = ( 1.0 - smoothstep( -aaE, aaE, abs( e.y - lidY ) - 0.011 ) ) * ( 1.0 - smoothstep( r.x * 0.95, r.x * 1.12, abs( e.x ) ) ) * lidOn;
    c = mix( c, ec, eye * ( 1.0 - under ) );
    c = mix( c, c * vec3( 0.93, 0.86, 0.84 ), eye * under );
    c = mix( c, dark, lidLine * 0.85 );
    ink = max( ink, max( eye * ( 1.0 - under ), lidLine * 0.85 ) );
    if ( face4.z > 0.5 )
    {
        // Lashes: a line along the upper lid and two little flicks at the outer top corner.
        float dl = max( abs( ( length( e / r ) - 1.0 ) * min( r.x, r.y ) ) - max( 0.010, 0.45 * thin ), 0.30 * r.y - e.y );
        for ( int i = 0; i < 2; ++i )
        {
            float an = 0.35 + 0.42 * float( i );
            vec2 p0 = vec2( side * r.x * cos( an ), max( r.y, 0.02 ) * sin( an ) );
            vec2 dir = normalize( vec2( side * ( 1.2 - 0.4 * float( i ) ), 1.0 ) );
            dl = min( dl, sdSeg( e, p0, p0 + dir * ( 0.050 + 0.018 * away ) ) - max( 0.0115, 0.45 * thin ) );
        }
        float lash = ( 1.0 - smoothstep( -aaE, aaE, dl ) ) * ( 1.0 - max( w1, w2 ) ) * ( 1.0 - under );
        c = mix( c, dark, lash );
        ink = max( ink, lash );
    }

    // The brows: short soft strokes, up when surprised, the inner ends up when worried (down when set on it).
    float raise = expr0.z + expr2.z * side, worry = expr0.w, say = 1.0 + 0.9 * away;
    vec2 bc = vec2( side * ( eyeX + 0.02 ), 0.120 + 0.05 * raise + face4.w + 0.030 * away ) + look * 0.4;
    // Along the brow: x' outwards; the inner end up when worried, the outer end by the tilt, an arch in the middle.
    float L = 0.062 * face2.w * ( 1.0 + 0.50 * away );
    vec2 bp = q - bc;
    float xo = bp.x * side;
    float yIn = 0.042 * worry * say, yOut = ( -0.018 * worry + 0.036 * face2.z ) * say;
    float slope = ( yOut - yIn ) / ( 2.0 * L );
    float xc = clamp( xo, -L, L );
    float yl = ( yIn + yOut ) * 0.5 + slope * xc + 0.026 * face2.y * ( 1.0 - ( xc / L ) * ( xc / L ) );
    float thick = max( 0.0185 * face2.x * ( 0.72 + 0.36 * ( 1.0 - ( xc / L ) * ( xc / L ) ) ), 1.05 * px );
    float dB = length( vec2( xo - xc, ( bp.y - yl ) / sqrt( 1.0 + slope * slope ) ) ) - thick;
    // Fair brows on fair skin keep a darker edge.
    float pale = 1.0 - smoothstep( 0.10, 0.30, dot( c - cBrow, vec3( 0.3, 0.55, 0.15 ) ) );
    float edge = ( 1.0 - smoothstep( -aa, aa, dB - max( 0.0085, 0.45 * px ) ) ) * pale;
    float brow = 1.0 - smoothstep( -aa, aa, dB + pale * 0.25 * px );
    c = mix( c, cBrow * vec3( 0.50, 0.46, 0.46 ), edge * 0.85 );
    c = mix( c, cBrow * ( 1.0 - 0.30 * away * ( 1.0 - pale ) ), brow );
    ink = max( ink, max( brow, edge * 0.85 ) );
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
        if ( outfit.x > 1.5 && outfit.x < 2.5 && objPos.z > vee.z && abs( objPos.x ) < ( objPos.y - vee.x ) * vee.y ) base = cTop2;
        // A rain jacket's zip down the front.
        if ( outfit.x > 2.5 && objPos.z > vee.z )
        {
            float zx = abs( objPos.x );
            base = mix( base, cTop2, 1.0 - smoothstep( 0.005, 0.007, zx ) );
            base = mix( base, base * 0.82, ( 1.0 - smoothstep( 0.0095, 0.0115, zx ) ) * smoothstep( 0.007, 0.0085, zx ) );
        }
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
    // A rain jacket's sheen.
    if ( outfit.x > 2.5 && ( kind == 1.0 || kind == 4.0 ) ) col += sunColor * smoothstep( 0.82, 0.92, dot( n, h ) ) * sh * 0.16;
    // The face's features: nearly flat, a touch of the light.
    col = mix( col, base * ( amb * 0.55 + sunColor * ( 0.40 + 0.12 * sh ) ), ink );
    vec3 haze = fogColor + sunColor * 0.12 * pow( max( dot( -v, sunDir ), 0.0 ), 6.0 );
    finalColor = vec4( mix( col, haze, fogF ), 1.0 );
}
)";

}   // namespace evergreen
