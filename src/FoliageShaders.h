/**
 * @file FoliageShaders.h
 * @brief The trees' own programs: crowns of leaf clusters. A cluster is a card of the leaf texture (Foliage.cpp) that
 *        turns to the eye (in the shadow map: to the sun), its light worked out per corner, so the fragment stage is one
 *        texture fetch and a few sums: many cards may lie over each other without costing much. The trunks, the crowns'
 *        dark cores and the conifers' boughs are plain triangles of the same mesh.
 *
 * What a vertex carries: position (a card's middle), normal (the crown's round shape), colour (alpha: how far out on
 * the crown, the occlusion), uv (into the leaf texture), uv2: a card's corner as an offset from its middle (prototype
 * units), or x >= 8: 9 bark, 10 a core, 11 a bough (a surface seen from both sides, darker from below).
 *
 * Written for both dialects like Shaders.h (shaderSource() adds the prelude).
 *
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

/// Where a cluster's corner goes: shared by the picture and the shadow map. Needs instanceTransform and the attributes.
/// (Quoted line by line: gcc 11 knows no raw string inside a #define.)
#define EVERGREEN_FOLIAGE_PLACE                                                                                                      \
    "\n"                                                                                                                             \
    "in vec3 vertexPosition;\n"                                                                                                      \
    "in vec2 vertexTexCoord;\n"                                                                                                      \
    "in vec3 vertexNormal;\n"                                                                                                        \
    "in vec4 vertexColor;\n"                                                                                                         \
    "in vec2 vertexTexCoord2;\n"                                                                                                     \
    "in mat4 instanceTransform;\n"                                                                                                   \
    "uniform mat4 mvp;\n"                                                                                                            \
    "uniform float time;\n"                                                                                                          \
    "uniform vec3 windSway;\n"                                                                                                       \
    "uniform vec4 facing;         // what the cards turn to: xyz the eye (w 1) or the direction of the sun (w 0, the shadow map)\n"  \
    "vec3 cardRight, cardUp;\n"                                                                                                      \
    "vec2 cardAt;                 // the corner, turned by the flutter, metres\n"                                                    \
    "vec3 foliagePlace( out vec3 middle )\n"                                                                                         \
    "{\n"                                                                                                                            \
    "    vec3 p = vertexPosition;\n"                                                                                                 \
    "    vec3 wp = ( instanceTransform * vec4( p, 1.0 ) ).xyz;\n"                                                                    \
    "    vec3 foot = instanceTransform[3].xyz;\n"                                                                                    \
    "    float wide = length( instanceTransform[0].xyz ), height = length( instanceTransform[1].xyz );\n"                            \
    "    // The whole tree sways as the plain instanced stage does it (Shaders.h InstVs), calmly, each on its own beat.\n"           \
    "    float h = max( p.y, 0.0 );\n"                                                                                               \
    "    float phase = foot.x * 0.13 + foot.z * 0.07;\n"                                                                             \
    "    float gust = 0.6 + 0.4 * sin( time * 0.35 - ( foot.x * windSway.x + foot.z * windSway.y ) * 0.02 );\n"                      \
    "    float swing = sin( time * 1.3 + phase ) * 0.7 + sin( time * 2.3 + phase * 1.7 ) * 0.3;\n"                                   \
    "    float tall = clamp( height / 12.0, 0.12, 1.5 );\n"                                                                          \
    "    wp.xz += windSway.xy * h * h * ( 0.25 + 0.75 * windSway.z ) * 0.35 * tall * gust * ( 0.6 + 0.4 * swing );\n"                \
    "    // The boughs and the clusters breathe on their own: a slow ripple running through the crown.\n"                            \
    "    float out2 = dot( p.xz, p.xz );\n"                                                                                          \
    "    float beat = phase * 2.0 + p.x * 9.0 + p.y * 7.0 - p.z * 8.0;\n"                                                            \
    "    float stir = 0.35 + 0.65 * windSway.z;\n"                                                                                   \
    "    middle = wp;\n"                                                                                                             \
    "    cardRight = vec3( 1.0, 0.0, 0.0 );\n"                                                                                       \
    "    cardUp = vec3( 0.0, 1.0, 0.0 );\n"                                                                                          \
    "    cardAt = vec2( 0.0 );\n"                                                                                                    \
    "    if ( vertexTexCoord2.x > 7.0 )\n"                                                                                           \
    "    {\n"                                                                                                                        \
    "        if ( vertexTexCoord2.x > 10.5 ) wp.y += sin( time * 1.1 + beat * 0.6 ) * out2 * 0.55 * height * stir * 0.35;\n"         \
    "        return wp;\n"                                                                                                           \
    "    }\n"                                                                                                                        \
    "    middle.y += sin( time * 1.2 + beat ) * 0.006 * height * stir;\n"                                                            \
    "    vec3 to = facing.xyz - middle * facing.w;\n"                                                                                \
    "    vec3 z = normalize( to );\n"                                                                                                \
    "    vec3 r = cross( vec3( 0.0, 1.0, 0.0 ), z );\n"                                                                              \
    "    r = dot( r, r ) < 1e-5 ? vec3( 1.0, 0.0, 0.0 ) : normalize( r );\n"                                                         \
    "    vec3 u = cross( z, r );\n"                                                                                                  \
    "    float a = 0.13 * stir * sin( time * 1.6 + beat * 1.7 );\n"                                                                  \
    "    float ca = cos( a ), sa = sin( a );\n"                                                                                      \
    "    vec2 k = vertexTexCoord2;\n"                                                                                                \
    "    k = vec2( k.x * ca - k.y * sa, k.x * sa + k.y * ca ) * vec2( wide, mix( wide, height, u.y * u.y ) );\n"                     \
    "    cardRight = r;\n"                                                                                                           \
    "    cardUp = u;\n"                                                                                                              \
    "    cardAt = k;\n"                                                                                                              \
    "    // A little towards the eye: the clusters stand before the crown's dark core.\n"                                            \
    "    return middle + r * k.x + u * k.y + z * abs( vertexTexCoord2.x ) * wide * 0.5;\n"                                           \
    "}\n"

/** @brief Vertex stage of the trees in the picture: the corner's place, its light, its haze. */
inline const char *FoliageVs = EVERGREEN_FOLIAGE_PLACE R"(
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform vec3 camPos;
uniform vec2 mist;
uniform vec3 cloudShadow;
uniform sampler2D shadowMap;
uniform sampler2DShadow shadowCmp;
uniform float shadowHw;
uniform mat4 lightVP;
uniform float shadowOn;
uniform float shadowTexel;
uniform vec4 seasonLook;     // x snow lying (Shaders.h)
out vec2 fragUv;
out vec3 fragBase;
out vec3 fragAmb;    // the light of the sky and the ground
out vec3 fragSun;    // the sun's light that reaches this place
out vec4 fragLit;    // x turned to the sun, y snow lying on it, z 1 a leaf 0 bark, w 1 a bough (two sides)
out vec3 fragGlow;   // the sun shining through the leaves
out vec4 fragHaze;   // the haze's colour, how much of it
float hash( vec2 p ) { return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 ); }
float noise( vec2 p )
{
    vec2 i = floor( p ), f = fract( p );
    f = f * f * ( 3.0 - 2.0 * f );
    return mix( mix( hash( i ), hash( i + vec2( 1.0, 0.0 ) ), f.x ), mix( hash( i + vec2( 0.0, 1.0 ) ), hash( i + vec2( 1.0, 1.0 ) ), f.x ), f.y );
}
float shadowTap( vec2 uv, float z )
{
    if ( shadowHw > 0.5 ) return textureLod( shadowCmp, vec3( uv, z ), 0.0 );
    return z > textureLod( shadowMap, uv, 0.0 ).r ? 0.0 : 1.0;
}
float sunAt( vec3 p )
{
    float lit = 1.0;
    if ( shadowOn > 0.5 )
    {
        vec4 lp = lightVP * vec4( p, 1.0 );
        vec3 q = lp.xyz / lp.w * 0.5 + 0.5;
        if ( q.x > 0.0 && q.x < 1.0 && q.y > 0.0 && q.y < 1.0 && q.z < 1.0 )
        {
            float o = 5.0 * shadowTexel, z = q.z - 0.0006;
            lit = 0.25 * ( shadowTap( q.xy + vec2( -o, -o * 0.4 ), z ) + shadowTap( q.xy + vec2( o * 0.4, -o ), z ) +
                           shadowTap( q.xy + vec2( -o * 0.4, o ), z ) + shadowTap( q.xy + vec2( o, o * 0.4 ), z ) );
            vec2 e = min( q.xy, 1.0 - q.xy );
            lit = mix( 1.0, lit, smoothstep( 0.0, 0.12, min( e.x, e.y ) ) );
        }
    }
    if ( cloudShadow.z > 0.0 )
    {
        vec2 cp = p.xz * 0.005 + cloudShadow.xy;
        lit *= 1.0 - cloudShadow.z * smoothstep( 0.45, 0.7, noise( cp ) * 0.65 + noise( cp * 2.7 + 3.0 ) * 0.35 );
    }
    return lit;
}
void main()
{
    vec3 middle;
    vec3 wp = foliagePlace( middle );
    float kind = vertexTexCoord2.x;
    bool card = kind < 7.0;
    // Between the near and the far version (Scenery::drawTrees()): the share of its clusters a version still shows, each
    // coming and going on its own; trunk and heart change over halfway.
    float share = instanceTransform[0].w;
    if ( share > 0.0 && ( card ? fract( sin( dot( vertexPosition, vec3( 91.7, 47.3, 73.1 ) ) ) * 4375.85 ) > share * 1.25 : share <= 0.5 ) )
    {
        gl_Position = vec4( 2.0, 2.0, 2.0, 1.0 );
        fragUv = vec2( 0.0 );
        fragBase = fragAmb = fragSun = fragGlow = vec3( 0.0 );
        fragLit = fragHaze = vec4( 0.0 );
        return;
    }
    float bark = kind > 8.5 && kind < 9.5 ? 1.0 : 0.0;
    vec3 v = camPos - wp;
    float dist = length( v );
    v /= dist;
    vec3 n = normalize( mat3( instanceTransform ) * vertexNormal );
    // Clusters on the crown's far side: hidden by its core, folded away before they cost anything.
    if ( card && dot( n, v ) < -0.45 && vertexColor.a > 0.02 )
    {
        gl_Position = vec4( 2.0, 2.0, 2.0, 1.0 );
        fragUv = vec2( 0.0 );
        fragBase = fragAmb = fragSun = fragGlow = vec3( 0.0 );
        fragLit = fragHaze = vec4( 0.0 );
        return;
    }
    // Each cluster a small round heap: its corners lean outwards.
    float wide = length( instanceTransform[0].xyz );
    if ( card ) n = normalize( n + ( cardRight * cardAt.x + cardUp * cardAt.y ) * ( 0.42 / max( abs( kind ) * wide, 1e-3 ) ) );
    float tint = fract( sin( dot( instanceTransform[3].xz, vec2( 12.9898, 78.233 ) ) ) * 43758.5453 );
    vec3 base = vertexColor.rgb;
    float pale = smoothstep( 0.5, 0.75, min( base.r, min( base.g, base.b ) ) ) * ( 1.0 - bark );   // blossom
    if ( bark < 0.5 )
    {
        // Each tree its own shade: some fresher, some deeper, some a little towards yellow (blossom: towards rose).
        base *= mix( 0.86 + 0.28 * tint, 0.87 + 0.15 * tint, pale );
        base = mix( base, base * mix( vec3( 1.16, 1.06, 0.78 ), vec3( 1.03, 0.80, 0.91 ), pale ), fract( tint * 7.0 ) * mix( 0.45, 0.85, pale ) );
    }
    float occ = vertexColor.a;
    float lit = sunAt( middle + sunDir * wide * ( bark > 0.5 ? 0.02 : 0.1 ) );
    fragSun = sunColor * lit;
    // Snow: on what looks up, less low down (nearly bare trunks).
    float snow = seasonLook.x * smoothstep( 0.18, 0.72, n.y ) * ( 0.55 + 0.45 * smoothstep( 0.05, 0.5, vertexPosition.y ) ) * ( 1.0 - 0.6 * bark ) * ( kind > 10.5 ? 0.74 : card || bark > 0.5 ? 1.0 : 0.4 );
    fragLit = vec4( dot( n, sunDir ), snow, 1.0 - bark, kind > 10.5 ? 1.0 : 0.0 );
    vec3 amb = mix( groundAmbient, skyAmbient, n.y * 0.5 + 0.5 );
    // Blossom scatters light: brighter in the shade, less blue.
    amb = mix( amb, vec3( dot( amb, vec3( 0.36, 0.4, 0.24 ) ) ) * vec3( 1.42, 1.36, 1.42 ), pale * 0.7 );
    fragAmb = amb * mix( 0.5 + 0.06 * pale, 1.08, occ ) * mix( 0.86, 1.0, lit );
    // Against the sun the leaves glow, most at the crown's rim where it is thin.
    float toSun = max( dot( -v, sunDir ), 0.0 );
    float rim = 1.0 - abs( dot( n, v ) );
    float through = ( 0.06 + 0.36 * pow( toSun, 3.0 ) + 0.62 * pow( toSun, 2.0 ) * rim * rim ) * occ * ( 1.0 - bark );
    // A little of it gets through the whole crown: its shaded side is green, not grey.
    fragGlow = sunColor * through * mix( 0.34, 1.0, lit );
    fragBase = base;
    fragUv = vertexTexCoord;
    float f = 1.0 - exp( -dist * fogDensity );
    if ( mist.x > 0.0 )
    {
        float drift = 0.7 + 0.6 * noise( wp.xz * 0.012 + vec2( time * 0.012, time * 0.007 ) );
        f = max( f, mist.x * drift * ( 1.0 - exp( -dist * 0.006 ) ) * exp( -max( wp.y - mist.y, 0.0 ) / 7.0 ) );
    }
    fragHaze = vec4( fogColor + sunColor * 0.12 * pow( toSun, 6.0 ), clamp( f, 0.0, 1.0 ) );
    gl_Position = mvp * vec4( wp, 1.0 );
}
)";

/** @brief Fragment stage of the trees: the leaf's shape and shade, a soft edge between its lit and its shaded side. */
inline const char *FoliageFs = R"(
in vec2 fragUv;
in vec3 fragBase;
in vec3 fragAmb;
in vec3 fragSun;
in vec4 fragLit;
in vec3 fragGlow;
in vec4 fragHaze;
uniform sampler2D texture0;   // the leaf texture: r shade, g towards yellow, b thin (shines through), a the shape
uniform float mirrored;
uniform vec4 seasonLook;
out vec4 finalColor;
void main()
{
    vec4 t = texture( texture0, fragUv );
    if ( t.a < 0.5 ) discard;
    float leaf = fragLit.z;
    vec3 base = fragBase * ( 0.56 + 0.88 * t.r );
    bool row = fragUv.y > 0.5 && fragUv.y < 0.625;   // TILE_BLOSSOM, TILE_TWIGS (whose g says where snow lies)
    bool twigs = row && fragUv.x > 0.5, blossom = row && fragUv.x < 0.5;
    base = twigs ? mix( base, vec3( 0.88, 0.90, 0.95 ), t.g * seasonLook.x )
                 : mix( base, base * vec3( 1.22, 1.10, 0.66 ), t.g * leaf );
    if ( fragLit.y > 0.0 && !twigs ) base = mix( base, vec3( 0.88, 0.90, 0.95 ) * ( 0.80 + 0.3 * t.r ), smoothstep( 0.25, 0.6, fragLit.y + ( t.r - 0.45 ) * 0.9 ) * 0.92 );
    // The sun: painted rather than computed, each leaf catches it or not.
    float d = fragLit.x + ( t.r - 0.5 ) * 0.7;
    float lit = mix( max( d, 0.0 ), smoothstep( -0.12, 0.5, d ) * ( 0.62 + 0.38 * clamp( d, 0.0, 1.0 ) ), leaf );
    vec3 amb = fragAmb;
    if ( fragLit.w > 0.5 && gl_FrontFacing == ( mirrored > 0.5 ) ) amb *= 0.55, lit *= 0.25;
    vec3 col = base * ( amb + fragSun * lit );
    col += base * ( blossom ? vec3( 0.98, 0.84, 0.94 ) : vec3( 1.12, 1.14, 0.62 ) ) * fragGlow * ( 0.35 + 0.65 * t.b );
    // The brightest leaves turn pale, not neon.
    float top = max( col.r, col.g );
    if ( blossom ) col /= 1.0 + 0.42 * max( top - 0.6, 0.0 );   // lit blossom keeps its form instead of running out into white
    col = mix( col, vec3( dot( col, vec3( 0.3, 0.6, 0.1 ) ) ) * ( blossom ? vec3( 1.02, 0.97, 1.03 ) : vec3( 1.02, 1.03, 0.76 ) ), clamp( ( top - 0.7 ) * 0.5, 0.0, 0.26 ) );
    finalColor = vec4( mix( col, fragHaze.rgb, fragHaze.a ), 1.0 );
}
)";

/**
 * @brief Vertex stage of the trees in the shadow map. A crown is one card (normal.z below -1.5: x, y its half axes),
 *        stretched to what its round body looks like from the sun, its picture turned as each tree likes (a bare crown's,
 *        below -2.5, stays upright and only swaps its sides).
 */
inline const char *FoliageDepthVs = EVERGREEN_FOLIAGE_PLACE R"(
out vec2 fragUv;
void main()
{
    vec3 middle;
    vec3 wp = foliagePlace( middle );
    if ( vertexNormal.z < -1.5 )
    {
        float any = fract( sin( dot( instanceTransform[3].xz, vec2( 12.9898, 78.233 ) ) ) * 43758.5453 );
        float a = vertexNormal.z < -2.5 ? 0.0 : any * 6.2832;
        float ca = cos( a ), sa = sin( a );
        vec2 k = vertexTexCoord2;
        if ( any > 0.5 ) k.x = -k.x;
        k = vec2( k.x * ca - k.y * sa, k.x * sa + k.y * ca );
        float across = vertexNormal.x * length( instanceTransform[0].xyz ), high = vertexNormal.y * length( instanceTransform[1].xyz ) * cardUp.y;
        float along = sqrt( high * high + across * across * ( 1.0 - cardUp.y * cardUp.y ) );
        wp = middle + cardRight * k.x * across + cardUp * k.y * along;
    }
    fragUv = vertexTexCoord;
    gl_Position = mvp * vec4( wp, 1.0 );
}
)";

/** @brief Fragment stage of the trees in the shadow map: the leaves' shapes let the light through between them. */
inline const char *FoliageDepthFs = R"(
in vec2 fragUv;
uniform sampler2D texture0;
out vec4 finalColor;
void main()
{
    if ( texture( texture0, fragUv ).a < 0.5 ) discard;
    finalColor = vec4( 1.0 );
}
)";

}   // namespace evergreen
