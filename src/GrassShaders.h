/**
 * @file GrassShaders.h
 * @brief The grass's GLSL (both dialects, see Shaders.h): the hole's ground as mown and wild grass, the blades that stand
 *        on it near the camera, and the plants among them (tufts, flowers, heather).
 *
 * The ground is LitFs with its mode fixed to GROUND and grassGround() in place of the older ground (groundSource()), so
 * the light, the shadows and the haze stay LitFs's own. The blades and the plants are lit per vertex with the same
 * formulas (GrassLight): their fragment stage only writes the colour, which keeps thousands of small triangles cheap.
 *
 * What the programs read of a hole (Grass::build()):
 * - grassGrid (1 m, floats, filtered by hand): x the ground's height, y the mowing stripes' coordinate, z the shade at the
 *   trees' feet with the lanterns' light on top of it (in whole numbers 0..255), w the trees' baked sun shadow;
 * - grassTone (1 m): rgb the wild ground's colour, a how much heather grows there;
 * - grassField (0.5 m): signed distances (metres, inside positive) to the edges of the mown grass (r), of the green
 *   (g) and of the sand (a), and the wild grass's height (b).
 *
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace evergreen
{

/// How far the signed distances of grassField reach either way (m), and the tallest wild grass it can hold (m).
constexpr float GrassFieldReach = 4.0f, GrassFieldTall = 0.5f;
/// How many places can be pressed down at once (Grass.h grassPress()).
constexpr int GrassPresses = 10;

/** @brief What the ground, the blades and the plants share: the gusts, the stripes, the wild ground's tufts. */
inline const char *GrassCommonGlsl = R"(
uniform vec4 gust;          // xy how far the gusts have drifted (m), z the wind's strength 0..1, w the way they run (a turn, radians)
uniform vec4 grassFair;     // rgb the fairway, a the stripes' contrast
uniform sampler2D grassField;
uniform sampler2D grassTone;
// A gust running over the grass: 0 calm .. 1 the middle of it. Fronts lying across the wind, drifting downwind.
float gustAt( vec2 p )
{
    vec2 r = p - gust.xy, d = vec2( cos( gust.w ), sin( gust.w ) );
    vec2 q = vec2( dot( r, d ) * 0.115, dot( r, vec2( -d.y, d.x ) ) * 0.042 );
    q.x += 0.9 * noise( q.yx * vec2( 1.7, 0.6 ) + 9.0 );
    float w = noise( q ) * 0.72 + noise( q * 2.7 + 5.0 ) * 0.28;
    return smoothstep( 0.42, 0.74, w );
}
// The mown fairway: a light and a dark stripe side by side (the blades lie away from the eye or towards it).
vec3 stripeTone( float band, float strength )
{
    vec3 light = grassFair.rgb * vec3( 1.10, 1.075, 1.02 ), dark = grassFair.rgb * vec3( 0.86, 0.91, 0.92 );
    return mix( grassFair.rgb, mix( dark, light, band ), grassFair.a * strength );
}
uniform vec4 grassFlower[3];  // rgb the landscape's blossoms, a the share of the blades that carry one where they grow
uniform vec4 grassLeaf[3];    // rgb what lies in the grass (leaves, petals), a the share of the blades that are one
uniform vec4 grassClump;      // rgb the ground between the wild grass's clumps, a how much of it shows
uniform vec3 grassCalm;       // the calm ground round the ball: its middle and its radius (0: none)
// Where the wild grass stands in clumps: 1 in one, 0 in a gap.
float clumpAt( vec2 p ) { return smoothstep( 0.32, 0.54, noise( p * 0.9 + 21.0 ) * 0.62 + noise( p * 2.3 + 4.0 ) * 0.38 ); }
// 1 beside the ball: nothing small and light lies there that looks like one.
// No branch on the radius alone: it changes with the camera, and radeonsi builds the uniforms a branch hangs on into the
// program: a new one, 50 ms on the Deck, for every new value.
float calmAt( vec2 p ) { return 1.0 - smoothstep( 0.55 * grassCalm.z, max( grassCalm.z, 1e-3 ), distance( p, grassCalm.xy ) ); }
// How thick the flowers stand and the leaves lie (over(): how open the sky is there; the leaves gather under the trees).
float flowersAt( vec2 p, float wild ) { return smoothstep( 0.5 - 0.08 * groundTheme.y, 0.7 - 0.08 * groundTheme.y, noise( p * 0.07 + 2.0 ) ) * smoothstep( 0.45, 0.85, wild ) * groundTheme.y; }
float leavesAt( vec2 p, float wild, float open ) { return groundTheme.z * ( 0.25 + 0.75 * ( 1.0 - smoothstep( 0.55, 0.95, open ) ) ) * ( 0.35 + 0.65 * wild ) * ( 0.5 + noise( p * 0.25 + 7.0 ) ); }
// Light snow: thicker the wilder the ground, thinner under the trees and towards the cleared fairway; beside the ball
// the grass shows through.
float snowAt( vec2 p, float wild, float open, float dm )
{
    float drift = noise( p * 0.21 + 3.0 ) * 0.6 + noise( p * 1.3 ) * 0.4;
    float c = seasonLook.x * clamp( 0.5 + 0.55 * wild + ( drift - 0.5 ) * 0.9, 0.0, 1.0 ) * mix( 0.55, 1.0, smoothstep( 0.45, 0.9, open ) );
    return c * ( 1.0 - 0.75 * smoothstep( -0.9, 0.1, dm ) ) * ( 1.0 - 0.75 * calmAt( p ) );
}
// The dark takes the heather's purple: under the blue light it would glow.
vec3 atNight( vec3 c ) { return mix( c, vec3( dot( c, vec3( 0.34, 0.5, 0.16 ) ) ) * vec3( 1.06, 1.0, 0.80 ), 0.75 * clamp( weatherFx.w - 1.0, 0.0, 1.0 ) ); }
// Signed metres from an edge, out of the field's 0..1.
float fieldMetres( float v ) { return ( v - 0.5 ) * 8.0; }
)";

/**
 * @brief The hole's ground (put into LitFs before main()): the short grass in clear mowing stripes, the green lighter
 *        and finer in its checker, the semirough and the rough darker, taller and more tousled the wilder they are; every
 *        edge drawn from a distance field: a soft shade at the foot of the taller grass, a lit lip where it ends.
 */
inline const char *GrassGroundGlsl = R"(
uniform vec4 grassTip;      // rgb the wild blades' tips over the ground's colour, a how tousled the wild ground looks
uniform vec2 grassUnder;    // x the blades' density (0: none stand), y full density up to here (m)
uniform vec4 grassBloom;    // rgb the heather's spikes, a how much of them is in flower
uniform float grassDew;     // dew drops 0..1
void grassGround( float fragDist, inout vec3 n, vec3 v, inout vec3 base, inout float spec, inout float specPow, inout float ao, inout float baked, inout float wetSheen )
{
    vec2 p = fragPos.xz;
    vec2 dpx = dFdx( p ), dpy = dFdy( p );
    float fw = max( length( abs( dpx ) + abs( dpy ) ), 1e-4 );
    float near = 1.0 - smoothstep( 0.02, 0.09, fw );
    vec2 uv = ( p - groundRect.xy ) * groundRect.zw;
    vec4 field = texture( grassField, uv );
    vec4 m = texture( groundMask, uv );
    float wild = fragUv.y;
    float dm = fieldMetres( field.r ), dg = fieldMetres( field.g ), ds = fieldMetres( field.a );
    float wm = max( fwidth( dm ), 0.02 ), wg = max( fwidth( dg ), 0.02 ), ws = max( fwidth( ds ), 0.02 );
    float mown = smoothstep( -0.6 * wm, 0.6 * wm, dm );
    float green = smoothstep( -0.6 * wg, 0.6 * wg, dg );
    float sand = smoothstep( -0.6 * ws, 0.6 * ws, ds );
    float collar = smoothstep( 0.18, 0.32, m.g ) * mown;
    bool heathland = groundTheme.w > 0.0;   // heather grows here (the heath, the coast)

    // The wild grass: big soft patches, tufts with shade between them (evened out where they get finer than a pixel), a
    // lighter sheen where a gust lays the blades over.
    float g = noise( p * 0.55 ) * 0.6 + noise( p * 2.1 ) * 0.4;
    vec4 tone = texture( grassTone, uv );
    vec3 rough = tone.rgb * ( 0.98 + 0.12 * ( g - 0.5 ) );
    // Close by the short leaves' strokes, two ways; between the blades that stand there the ground lies in their shade.
    float strokes = near > 0.0 ? noise( vec2( p.x * 47.0 + p.y * 31.0, p.y * 24.0 - p.x * 13.0 ) ) * 0.5 + noise( vec2( p.x * 21.0 - p.y * 17.0, p.y * 45.0 + p.x * 34.0 ) ) * 0.5 : 0.5;
    float share = min( 1.0, grassUnder.y / max( fragDist, 0.1 ) ), among = grassUnder.x * share * sqrt( share );
    rough *= ( 1.0 - 0.30 * among * ( 0.35 + 0.65 * wild ) ) * ( 1.0 + ( strokes - 0.5 ) * ( 0.22 + 0.24 * wild ) * near );
    float paint = texDetail * ( 1.0 - smoothstep( 0.08, 0.5, fw ) );
    if ( paint > 0.0 ) rough *= 1.0 + ( texture( detailTex, p * 0.29 ).g - 0.5 ) * 0.5 * paint * ( 0.3 + 0.7 * wild );
    if ( heathland && detail < 0.5 )
    {
        // Low: no plants stand there, the cushions are painted: one finer noise more, evened out where it gets too fine.
        vec3 mauve = mix( mix( vec3( 0.34, 0.30, 0.21 ), vec3( 0.47, 0.31, 0.43 ), landLook.x ), vec3( 0.49, 0.31, 0.21 ), landLook.y );
        float cush = mix( 0.5, noise( p * 3.7 + 3.0 ), 1.0 - smoothstep( 0.12, 0.45, fw ) ) * 0.62 + g * 0.38;
        vec3 heath = mix( vec3( 0.29, 0.28, 0.19 ), mauve * ( 0.82 + 0.5 * cush ), smoothstep( 0.30, 0.66, cush ) );
        rough = mix( rough, atNight( heath ), 0.85 * smoothstep( 0.1, 0.5, tone.a ) );
    }
    if ( detail > 0.5 && mown < 0.999 )
    {
        float show = 1.0 - smoothstep( 0.35, 1.6, fw );
        if ( show > 0.0 )
        {
            float t1 = noise( p * 1.15 + 3.0 ), t2 = noise( p * 3.3 );
            float tuft = smoothstep( 0.28, 0.78, t1 * 0.62 + t2 * 0.38 );
            float k = grassTip.a * wild * show;
            rough *= mix( vec3( 1.0 ), mix( vec3( 0.80, 0.84, 0.88 ), mix( vec3( 1.0 ), grassTip.rgb, 0.58 ), tuft ), k );
        }
        if ( grassClump.a > 0.0 )
        {
            // Bare ground between the clumps (the dunes' sand, the terraces' stony earth); evened out far away.
            float gap = mix( 0.42, 1.0 - clumpAt( p ), show );
            rough = mix( rough, grassClump.rgb * ( 0.88 + 0.24 * g ) * ( 1.0 + ( strokes - 0.5 ) * 0.2 * near ), grassClump.a * gap * smoothstep( 0.25, 0.8, wild ) );
        }
        rough *= 1.0 + 0.40 * gust.z * ( gustAt( p ) - 0.3 ) * smoothstep( 0.3, 0.9, wild );
        float pk = 0.0, calm = calmAt( p );
        if ( heathland )
        {
            // The heather: cushions over the rough, a green-brown undertone between them, purple in late summer's bloom,
            // russet in autumn; the heath's semirough is short straw-coloured grass with a cushion here and there.
            float hp = smoothstep( 0.16, 0.5, tone.a + 0.3 * ( noise( p * 1.3 + 7.0 ) - 0.5 ) );
            float cush = noise( p * 1.6 ) * 0.6 + noise( p * 4.1 + 3.0 ) * 0.4;
            float bloom = groundTheme.x < 5.0 ? 0.8 * grassBloom.a : landLook.x;
            vec3 mauve = mix( vec3( 0.34, 0.30, 0.21 ), vec3( 0.49, 0.31, 0.45 ), bloom );
            mauve = mix( mauve, vec3( 0.50, 0.30, 0.20 ), landLook.y );
            vec3 heath = mix( vec3( 0.27, 0.27, 0.18 ), atNight( mauve ), smoothstep( 0.28, 0.66, cush ) ) * ( 0.84 + 0.30 * noise( p * 9.0 ) );
            heath *= ( 1.0 + 0.2 * gust.z * ( gustAt( p ) - 0.3 ) ) * ( 1.0 - 0.24 * among ) * ( 1.0 + ( strokes - 0.5 ) * 0.5 * near );
            rough = mix( rough, heath, hp * 0.94 );
            float hb = dots( p, 0.1, 0.04, ( 0.7 * bloom + 0.25 * landLook.y ) * hp * smoothstep( 0.4, 0.7, cush ), fw, pk ) * ( 1.0 - 0.85 * among );
            rough = mix( rough, atNight( mix( vec3( 0.68, 0.43, 0.65 ), vec3( 0.62, 0.34, 0.24 ), landLook.y ) ), hb * 0.7 );
        }
        if ( groundTheme.y > 0.0 )
        {
            // A scatter of the landscape's flowers.
            float fl = dots( p, 0.45 / sqrt( max( groundTheme.y, 0.3 ) ), 0.04, min( 0.5 * flowersAt( p, wild ), 0.95 ), fw, pk );
            rough = mix( rough, pk < 0.42 ? grassFlower[0].rgb : pk < 0.76 ? grassFlower[1].rgb : grassFlower[2].rgb, fl * ( 1.0 - calm ) * ( 1.0 - 0.9 * among ) );
        }
        if ( groundTheme.z > 0.0 )
        {
            // Fallen leaves or petals: thick under the trees, thin in the open.
            float lf = dots( p + 0.37, 0.11, mix( 0.05, 0.036, near ), min( leavesAt( p, wild, fragUv2.x ) * ( 1.0 - 0.5 * among ), 0.95 ), fw, pk );
            rough = mix( rough, ( pk < 0.4 ? grassLeaf[0].rgb : pk < 0.72 ? grassLeaf[1].rgb : grassLeaf[2].rgb ) * ( 0.86 + 0.2 * strokes ) * ( 1.0 - 0.22 * among ), lf * ( 1.0 - calm ) * 0.92 );
        }
        if ( grassDew > 0.0 )
        {
            // Morning dew: a pale veil over the wild grass towards the light, drops glinting close by.
            float veil = pow( max( 1.0 - v.y, 0.0 ), 3.0 ) * ( 0.4 + 0.6 * noise( p * 0.13 + 5.0 ) );
            rough = mix( rough, rough * vec3( 0.96, 1.06, 1.12 ) + vec3( 0.05, 0.07, 0.08 ), 0.6 * grassDew * veil );
            float drop = step( 0.982, hash( floor( p * 26.0 ) ) ) * near;
            spec = max( spec, drop * grassDew * 0.8 );
            specPow = mix( specPow, 24.0, drop );
        }
    }
    if ( seasonLook.w > 0.0 ) rough = mix( rough, rough * vec3( 1.03, 1.08, 0.9 ), seasonLook.w * 0.5 * wild );   // spring
    float cover = 0.0;
    if ( seasonLook.x > 0.0 )
    {
        cover = snowAt( p, wild, fragUv2.x, dm ) * smoothstep( 0.3, 0.62, n.y );
        cover *= 1.0 - 0.22 * smoothstep( 0.55, 0.75, noise( p * 6.5 ) ) * near;
        rough = mix( rough, vec3( 0.86, 0.89, 0.94 ) * ( 0.95 + 0.07 * noise( p * 0.9 ) ), cover );
        float glit = step( 0.985, hash( floor( p * 30.0 ) ) ) * near * cover;
        spec = max( spec, glit * 0.9 );
        specPow = mix( specPow, 120.0, glit );
    }

    // The mown grass: stripes along the hole (they lead the eye to the pin), a fainter cut across, a fine nap close by.
    float s = fragUv2.y, c = fragUv.x;
    float sw = max( fwidth( s ), 1e-4 ), cw = max( fwidth( c ), 1e-4 );
    float band = smoothstep( -1.4 * sw, 1.4 * sw, sin( s * 3.14159 ) * 0.318 );
    float across = smoothstep( -1.4 * cw, 1.4 * cw, sin( c * 3.14159 ) * 0.318 );
    band = mix( band, 0.5, smoothstep( 0.45, 1.1, sw ) );
    across = mix( across, 0.5, smoothstep( 0.45, 1.1, cw ) );
    vec3 fair = stripeTone( band, 1.0 ) * ( 1.0 + ( across - 0.5 ) * 0.07 ) * ( 0.98 + 0.06 * ( g - 0.5 ) );
    float nap = near > 0.0 ? strokes * 0.6 + noise( p * 71.0 ) * 0.4 : 0.5;
    fair *= 1.0 + ( nap - 0.5 ) * 0.42 * near;
    if ( paint > 0.0 ) fair *= 1.0 + ( texture( detailTex, p * 0.37 ).r - 0.5 ) * 0.22 * paint;

    // The green: the lightest and finest grass, its checker of two cuts; the collar round it a shade deeper.
    vec2 gp = p - greenFrame.xy;
    float a1 = dot( gp, greenFrame.zw ) / 2.0, a2 = dot( gp, vec2( -greenFrame.w, greenFrame.z ) ) / 2.0;
    float w1 = max( fwidth( a1 ), 1e-4 ), w2 = max( fwidth( a2 ), 1e-4 );
    float b1 = smoothstep( -1.4 * w1, 1.4 * w1, sin( a1 * 3.14159 ) * 0.318 ), b2 = smoothstep( -1.4 * w2, 1.4 * w2, sin( a2 * 3.14159 ) * 0.318 );
    b1 = mix( b1, 0.5, smoothstep( 0.45, 1.1, w1 ) ), b2 = mix( b2, 0.5, smoothstep( 0.45, 1.1, w2 ) );
    vec3 gcol = greenCol * ( 1.0 + ( b1 - 0.5 ) * 0.13 + ( b2 - 0.5 ) * 0.09 ) * ( 0.985 + 0.03 * g ) * ( 1.0 + ( nap - 0.5 ) * 0.15 * near );
    vec3 fringe = mix( grassFair.rgb, greenCol, 0.25 ) * vec3( 0.88, 0.92, 0.88 ) * ( 1.0 + ( nap - 0.5 ) * 0.16 * near );
    fair = mix( fair, fringe, collar );

    if ( seasonLook.y > 0.0 )
    {
        // Winter: the cleared fairways, tees and greens keep a fine rime, a dusting of snow along their edges.
        float fr = seasonLook.y * ( 0.6 + 0.4 * noise( p * 2.3 ) ) * ( 1.0 - 0.5 * near );
        vec3 rime = vec3( 0.05, 0.06, 0.08 );
        fair = mix( fair, fair * vec3( 0.94, 1.0, 1.04 ) + rime, 0.75 * fr ), gcol = mix( gcol, gcol * vec3( 0.94, 1.0, 1.04 ) + rime, 0.55 * fr );
        float dust = ( 1.0 - smoothstep( 0.0, 1.6, dm ) ) * smoothstep( 0.42, 0.62, noise( p * 1.7 + 9.0 ) * 0.6 + noise( p * 5.0 ) * 0.4 );
        fair = mix( fair, vec3( 0.86, 0.89, 0.94 ), 0.55 * seasonLook.y * dust );
        wetSheen = max( wetSheen, 0.35 * fr * mown );
        spec = max( spec, 0.08 * fr * mown );
    }
    base = mix( rough, fair, mown );
    base = mix( base, gcol, green );

    // The edges stand a little higher: the taller grass falls off to the shorter one in a short round bank (a lit or a
    // shaded lip, as the sun stands), with a soft shade at its foot. From afar a thin darker line keeps the outline.
    float bank = ( 1.0 - smoothstep( 0.05, 0.55, abs( dm + 0.22 ) ) ) * ( 1.0 - smoothstep( 0.12, 0.45, fw ) );
    float step2 = ( 1.0 - smoothstep( 0.03, 0.30, abs( dg + 0.08 ) ) ) * ( 1.0 - smoothstep( 0.06, 0.3, fw ) );
    vec2 sunFlat = normalize( sunDir.xz + vec2( 1e-4 ) );
    float shadeMown = 1.0, shadeGreen = 1.0;
    if ( bank > 0.0 || step2 > 0.0 )
    {
        vec2 ex = vec2( 0.7 * groundRect.z * 0.5, 0.0 ), ez = vec2( 0.0, 0.7 * groundRect.w * 0.5 );
        vec4 fx = texture( grassField, uv + ex ) - texture( grassField, uv - ex ), fz = texture( grassField, uv + ez ) - texture( grassField, uv - ez );
        vec2 gm = vec2( fx.r, fz.r ), gg = vec2( fx.g, fz.g );
        gm /= max( length( gm ), 1e-3 ), gg /= max( length( gg ), 1e-3 );
        n = normalize( n + vec3( gm.x, 0.0, gm.y ) * 0.5 * bank * ( 1.0 - sand ) + vec3( gg.x, 0.0, gg.y ) * 0.22 * step2 );
        shadeMown = 0.55 + 0.45 * clamp( dot( gm, sunFlat ) + 0.2, 0.0, 1.0 );
        shadeMown = 1.15 - shadeMown;
    }
    float line = max( 0.16, 0.9 * wm );
    float foot = smoothstep( -0.25 * line, 0.15 * line, dm ) * ( 1.0 - smoothstep( 0.2 * line, 1.5 * line, dm ) ) * ( 1.0 - smoothstep( 0.8, 3.0, wm ) );
    base *= 1.0 - 0.42 * shadeMown * foot * ( 1.0 - sand );
    base *= 1.0 + 0.05 * bank * step( dm, 0.0 ) * ( 1.0 - sand );   // the lip's light tips
    float gline = max( 0.05, 0.8 * wg );
    float gfoot = ( 1.0 - smoothstep( 0.0, 1.5 * gline, abs( dg - 0.3 * gline ) ) ) * ( 1.0 - smoothstep( 0.4, 1.6, wg ) );
    base *= 1.0 - 0.20 * gfoot;

    // The path (the heath's: pale sand, soft and trodden).
    if ( m.a > 0.0 )
    {
        vec2 warp = vec2( noise( p * 1.1 ), noise( p * 1.1 + 17.0 ) ) - 0.5;
        float ma = texture( groundMask, uv + warp * 0.4 * groundRect.zw ).a;
        float path = smoothstep( 0.42, 0.58, ma );
        float pk = 0.0;
        float pebble = dots( p, 0.09, 0.03, 0.6 * ( 1.0 - landLook.z ), fw, pk );
        vec3 grav = vec3( 0.82, 0.74, 0.60 ) * ( 0.9 + 0.15 * noise( p * 3.0 ) ) * ( 1.0 + ( pk - 0.5 ) * 0.35 * pebble );
        vec3 sandy = vec3( 0.88, 0.81, 0.64 ) * ( 0.88 + 0.12 * noise( p * 0.7 ) + 0.06 * noise( p * 5.0 ) );
        grav = mix( grav, sandy, landLook.z );
        grav = mix( grav, vec3( 0.84, 0.86, 0.9 ), 0.45 * seasonLook.x * noise( p * 1.7 + 4.0 ) );   // winter: a dusting of snow
        float worn = smoothstep( 0.4, 0.8, ma );
        base = mix( base, mix( base * vec3( 1.1, 1.0, 0.85 ), grav, worn ), path );
    }
    // Sand: rake lines, grain, the grass's lip over it with its shade.
    float turfLip = ( 1.0 - smoothstep( 0.0, 0.38, abs( ds + 0.19 ) ) ) * ( 1.0 - smoothstep( 0.1, 0.5, fw ) );
    base *= 1.0 + 0.14 * turfLip * ( 1.0 - sand ) * ( 1.0 - green );
    if ( sand > 0.0 )
    {
        float rk = dot( p, vec2( 0.6, 0.8 ) ) * 14.0 + noise( p * 0.6 ) * 7.0;
        float rake = sin( rk ) * ( 1.0 - smoothstep( 0.5, 2.0, max( fwidth( rk ), 1e-4 ) ) );
        float grain = noise( p * 18.0 ) * near;
        vec3 sandCol = vec3( 0.95, 0.87, 0.69 ) * ( 0.95 + 0.06 * rake * ( 1.0 - landLook.z ) + 0.06 * grain );
        if ( paint > 0.0 ) sandCol *= 1.0 + ( texture( detailTex, p * 0.33 ).b - 0.5 ) * 0.35 * paint;
        vec3 scrape = vec3( 0.91, 0.85, 0.71 ) * ( 0.88 + 0.16 * noise( p * 0.35 + 2.0 ) + 0.05 * grain );
        sandCol = mix( sandCol, scrape, landLook.z );
        sandCol *= 1.0 - 0.34 * ( 1.0 - smoothstep( 0.0, max( 0.45, 1.5 * ws ), ds ) );
        base = mix( base, sandCol, sand );
        spec = 0.05 * sand;
    }
    if ( weatherFx.y > 0.0 )
    {
        // Wet grass after the rain: the mown grass darker with a soft sheen, the rough a little darker.
        float mownWet = mown * ( 1.0 - sand );
        wetSheen = weatherFx.y * mownWet;
        base *= 1.0 - 0.10 * wetSheen - 0.05 * weatherFx.y * ( 1.0 - mownWet ) * ( 1.0 - sand );
        spec = max( spec, 0.28 * wetSheen * ( 0.7 + 0.3 * noise( p * 3.0 ) ) );
        specPow = mix( specPow, 60.0, wetSheen );
    }
    ao = fragUv2.x;
    baked = fragColor.a;
}
)";

/** @brief The blades' and the plants' vertex stage: what they read, the ground under a point, the light on it. */
inline const char *GrassVertexGlsl = R"(
uniform mat4 mvp;
uniform float time;
uniform vec3 windSway;
uniform vec3 camPos;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform vec2 mist;
uniform vec4 weatherFx;
uniform vec3 cloudShadow;
uniform sampler2D shadowMap;
uniform sampler2DShadow shadowCmp;
uniform float shadowHw;
uniform mat4 lightVP;
uniform float shadowOn;
uniform float shadeLift;
uniform vec4 seasonLook;
uniform vec4 groundRect;
uniform vec4 greenFrame;
uniform vec4 groundTheme;
uniform vec4 landLook;
uniform sampler2D grassGrid;
uniform vec4 grassTip;      // rgb the wild blades' tips over the ground's colour, a how tousled the wild ground looks
uniform vec4 grassStraw;    // rgb a blade gone to straw, a how many are
uniform vec4 grassBloom;    // rgb the heather's spikes, a how much of them is in flower
uniform vec4 grassView;     // x full density up to here (m), y the last blades (m), z a pixel's size at 1 m, w the density 0..1
uniform vec4 grassTall;     // x the fairway's height (m), y one over the rough's, z how much the wind moves the wild blades, w the tufts' reach (m)
uniform float grassDew;     // dew drops 0..1
uniform vec4 pressA[10];    // places pressed down: from xy to zw (x, z)
uniform vec4 pressB[10];    // x radius (0: none, nor any after it), y the height that stays 0..1, z how far the blades lean out
uniform vec3 pressRound;    // a circle round them all: middle, radius squared (0: none)
out vec3 vCol;
float hash( vec2 p ) { return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 ); }
float noise( vec2 p )
{
    vec2 i = floor( p ), f = fract( p );
    f = f * f * ( 3.0 - 2.0 * f );
    return mix( mix( hash( i ), hash( i + vec2( 1.0, 0.0 ) ), f.x ), mix( hash( i + vec2( 0.0, 1.0 ) ), hash( i + vec2( 1.0, 1.0 ) ), f.x ), f.y );
}
)";

/** @brief ... its functions (after GrassCommonGlsl). */
inline const char *GrassVertexFunctionsGlsl = R"(
float lampLit = 0.0;   // the lanterns' light at the point gridAt() read last 0..1
// The hole's grid at a point (filtered by hand: float textures need no filtering in GLES 3) and the ground's slope.
vec4 gridAt( vec2 uv, out vec2 slope )
{
    ivec2 size = textureSize( grassGrid, 0 );
    vec2 t = uv * vec2( size ) - 0.5;
    ivec2 i = clamp( ivec2( floor( t ) ), ivec2( 0 ), size - 2 );
    vec2 f = clamp( t - vec2( i ), 0.0, 1.0 );
    vec4 a = texelFetch( grassGrid, i, 0 ), b = texelFetch( grassGrid, i + ivec2( 1, 0 ), 0 );
    vec4 c = texelFetch( grassGrid, i + ivec2( 0, 1 ), 0 ), d = texelFetch( grassGrid, i + ivec2( 1, 1 ), 0 );
    slope = vec2( mix( b.x - a.x, d.x - c.x, f.y ), mix( c.x - a.x, d.x - b.x, f.x ) );
    if ( weatherFx.w > 0.3 )
    {
        vec4 l = floor( vec4( a.z, b.z, c.z, d.z ) );
        lampLit = mix( mix( l.x, l.y, f.x ), mix( l.z, l.w, f.x ), f.y ) / 255.0 * smoothstep( 0.3, 0.85, weatherFx.w );
    }
    a.z = fract( a.z ), b.z = fract( b.z ), c.z = fract( c.z ), d.z = fract( d.z );
    return mix( mix( a, b, f.x ), mix( c, d, f.x ), f.y );
}
// Where the grass is pressed down (the ball's nest, the golfer's feet, the putting line): x the height that stays, yz the
// way the blades lean out.
vec3 pressed( vec2 p )
{
    vec3 r = vec3( 1.0, 0.0, 0.0 );
    vec2 far = p - pressRound.xy;
    if ( dot( far, far ) >= pressRound.z ) return r;
    // Every one of them, no way out at the first empty one: see calmAt().
    for ( int k = 0; k < 10; ++k )
    {
        vec2 a = pressA[k].xy, ab = pressA[k].zw - a;
        vec2 q = p - a - ab * clamp( dot( p - a, ab ) / max( dot( ab, ab ), 1e-6 ), 0.0, 1.0 );
        float l = length( q ), in1 = 1.0 - smoothstep( 0.45 * pressB[k].x, max( pressB[k].x, 1e-3 ), l + ( 1.0 - step( 1e-4, pressB[k].x ) ) );
        r.x = min( r.x, mix( 1.0, pressB[k].y, in1 ) );
        r.yz += q / max( l, 1e-3 ) * in1 * pressB[k].z;
    }
    return r;
}
float cloudShade( vec2 p )
{
    if ( cloudShadow.z <= 0.0 ) return 1.0;
    vec2 cp = p * 0.005 + cloudShadow.xy;
    float c = noise( cp ) * 0.65 + noise( cp * 2.7 + 3.0 ) * 0.35;
    return 1.0 - cloudShadow.z * smoothstep( 0.45, 0.7, c );
}
// How much sun a point gets: the shadow map, the baked shade beyond it, the clouds (LitFs's rules, one tap).
float sunAt( vec3 at, float baked )
{
    float sh = baked;
    if ( shadowOn > 0.5 )
    {
        vec4 lp = lightVP * vec4( at, 1.0 );
        vec3 q = lp.xyz / lp.w * 0.5 + 0.5;
        if ( q.x > 0.0 && q.x < 1.0 && q.y > 0.0 && q.y < 1.0 && q.z < 1.0 )
        {
            float z = q.z - 0.0006;
            float lit = shadowHw > 0.5 ? textureLod( shadowCmp, vec3( q.xy, z ), 0.0 ) : ( z > textureLod( shadowMap, q.xy, 0.0 ).r ? 0.0 : 1.0 );
            vec2 e = min( q.xy, 1.0 - q.xy );
            sh = mix( baked, lit, smoothstep( 0.0, 0.12, min( e.x, e.y ) ) );
        }
    }
    return sh * cloudShade( at.xz );
}
// The light on a blade as LitFs lights the ground it stands on, with the sun shining through its upper part.
vec3 lightOn( vec3 albedo, vec3 n, float ao, float sh, float through, vec3 toEye )
{
    float ndl = max( ( dot( n, sunDir ) + 0.15 ) / 1.15, 0.0 );
    vec3 amb = mix( groundAmbient, skyAmbient, n.y * 0.5 + 0.5 ) * ao;
    float back = pow( max( dot( -toEye, sunDir ), 0.0 ), 4.0 ) * 0.45 * through;
    return albedo * ( amb * mix( min( 0.88 + shadeLift, 1.0 ), 1.0, sh ) + sunColor * ( ndl + back ) * sh ) + ( albedo * 0.9 + 0.06 ) * vec3( 1.0, 0.69, 0.36 ) * lampLit;
}
vec3 hazed( vec3 col, vec3 at, vec3 toEye, float dist )
{
    float f = 1.0 - exp( -dist * fogDensity );
    vec3 haze = fogColor + sunColor * 0.12 * pow( max( dot( -toEye, sunDir ), 0.0 ), 6.0 );
    f = max( f, mist.x * ( 1.0 - exp( -dist * 0.006 ) ) * exp( -max( at.y - mist.y, 0.0 ) / 7.0 ) );
    return mix( col, haze, clamp( f, 0.0, 1.0 ) );
}
)";

/**
 * @brief The blades: a tile of them (Grass.cpp) laid out over the ground round the camera, one instance a tile. Every
 *        blade has a rank: the higher ranks sink into the ground first as the distance grows, the ones left get wider, so
 *        the meadow thins out without a jump.
 */
inline const char *GrassBladeVs = R"(
in vec3 vertexPosition;     // xz the root in the tile, y how far up the blade 0..1
in vec2 vertexTexCoord;     // x the side -1..1 (0 at the tip), y the blade's rank 0..1
in vec2 vertexTexCoord2;    // x the way it leans 0..1 (a turn), y its size against its neighbours
in vec4 grassTile;          // xy its corner on the ground, zw the cosine and the sine of its turn
void main()
{
    const vec4 Gone = vec4( 2.0, 2.0, 2.0, 1.0 );
    mat2 turned = mat2( grassTile.z, -grassTile.w, grassTile.w, grassTile.z );
    vec3 root = vec3( 0.0 );
    root.xz = grassTile.xy + turned * vertexPosition.xz;
    vec2 p = root.xz;
    vCol = vec3( 0.0 );
    float t = vertexPosition.y, rank = vertexTexCoord.y;
    vec2 uv = ( p - groundRect.xy ) * groundRect.zw;
    gl_Position = Gone;
    if ( uv.x < 0.004 || uv.y < 0.004 || uv.x > 0.996 || uv.y > 0.996 ) return;
    vec4 field = textureLod( grassField, uv, 0.0 );
    float dm = fieldMetres( field.r ), dg = fieldMetres( field.g ), ds = fieldMetres( field.a );
    if ( dg > -0.03 || ds > -0.05 ) return;
    vec2 slope;
    vec4 grid = gridAt( uv, slope );
    root.y = grid.x;
    float d = distance( camPos, root );
    float keep = grassView.w * min( 1.0, pow( grassView.x / max( d, 0.1 ), 1.5 ) );
    float grow = clamp( ( keep - rank ) / ( 0.35 * keep + 0.01 ), 0.0, 1.0 );
    grow *= ( 1.0 - smoothstep( grassView.y * 0.66, grassView.y, d ) ) * smoothstep( 0.3, 1.2, d );
    bool mown = dm > 0.0;
    if ( mown ) grow *= 1.0 - smoothstep( 7.0, 15.0, d );   // too short to see from farther off
    if ( grow <= 0.0 ) return;
    vec4 tone = textureLod( grassTone, uv, 0.0 );
    float r1 = hash( p * 3.7 ), r2 = hash( p * 5.3 + 2.0 );
    // What stands there: a blade of grass, a sprig of heather, a blossom at the blades' height, a leaf lying among them.
    // (Between the dunes' clumps the thin edge of a heather patch would be single sticks in the sand.)
    bool sprig = !mown && r2 < tone.a * ( grassClump.a > 0.0 ? smoothstep( 0.2, 0.5, tone.a ) : 1.0 ), blossom = false, fallen = false;
    float tall = field.b * 0.5, wild = clamp( tall * grassTall.y, 0.0, 1.0 ), snow = 0.0, r3 = hash( p * 2.9 + 11.0 );
    if ( !mown )
    {
        if ( grassClump.a > 0.0 && !sprig )
        {
            float gap = grassClump.a * ( 1.0 - clumpAt( p ) ) * smoothstep( 0.25, 0.8, wild );
            if ( gap > 0.30 + 0.35 * r1 ) return;
            tall *= 1.0 - gap;
        }
        if ( d < 32.0 && !sprig )
        {
            float open = 1.0 - calmAt( p );
            blossom = r3 < grassFlower[0].a * flowersAt( p, wild ) * open;
            fallen = !blossom && r3 > 1.0 - grassLeaf[0].a * leavesAt( p, wild, grid.z ) * open;
        }
        if ( seasonLook.x > 0.0 )
        {
            // The snow buries the lower ones and most of the short grass.
            snow = snowAt( p, wild, grid.z, dm );
            if ( hash( p * 7.1 + 4.0 ) < 0.6 * snow ) return;
            tall *= 1.0 - 0.3 * snow;
        }
    }
    float len = mown ? grassTall.x * ( 0.7 + 0.6 * r1 ) : tall * vertexTexCoord2.y * ( 0.62 + 0.76 * noise( p * 0.8 + 3.0 ) );
    if ( sprig ) len *= 0.8;
    vec3 press = pressed( p );
    len *= grow * press.x;
    if ( len < 0.006 && !fallen ) return;

    // Its shape: a leaf of grass, widest a third up, leaning its own way and with the wind.
    float turn = vertexTexCoord2.x * 6.2832;
    vec2 lean = turned * vec2( cos( turn ), sin( turn ) );
    float g = gustAt( p );
    vec3 toEye = ( camPos - root ) / d;
    len *= 1.0 - smoothstep( 0.3, 0.65, toEye.y ) * smoothstep( 12.0, 30.0, d );   // seen from high above: only dots
    vec2 own = vec2( lean.y, -lean.x ), face = normalize( vec2( toEye.z, -toEye.x ) + vec2( 1e-5 ) );
    vec2 side = normalize( mix( own, dot( own, face ) < 0.0 ? -face : face, 0.65 ) );
    float wider = min( inversesqrt( max( keep / grassView.w, 0.02 ) ), 5.0 ), nearby = 1.0 - smoothstep( 2.0, 9.0, d );
    float half1 = mown ? 0.0065 : sprig ? 0.011 + 0.03 * len : 0.007 + 0.045 * len;
    half1 *= wider * ( 0.8 + 0.4 * r2 ) * ( 1.0 - 0.34 * nearby );
    half1 = max( half1, 0.6 * grassView.z * d );
    half1 *= mix( 0.8, 1.0, min( t * 3.0, 1.0 ) ) * mix( 0.45, 1.0, grow * press.x );
    float calm = 1.0 - smoothstep( 25.0, 60.0, d );   // far blades stand still: no shimmer
    float sway = sin( time * ( 1.7 + r1 ) + p.x * 0.7 + p.y * 0.5 + r1 * 6.0 ) * ( 0.05 + 0.07 * g ) * ( 0.3 + gust.z );
    vec2 blow = windSway.xy * gust.z * ( 0.16 + 0.75 * g ) * grassTall.z + vec2( windSway.y, -windSway.x ) * sway * 0.6 + windSway.xy * sway;
    vec2 bend = lean * ( mown ? 0.25 : sprig ? 0.15 : 0.22 + 0.4 * r1 ) + blow * calm * ( sprig ? 0.5 : 1.0 ) + press.yz;
    float b = length( bend );
    if ( b > 0.9 ) bend *= 0.9 / b, b = 0.9;
    vec3 at = root;
    if ( fallen )
    {
        // Flat on the blades, a little tilted.
        float size = ( 0.026 + 0.018 * r1 ) * wider * grow;
        at.xz += lean * ( t * 2.0 - 1.0 ) * size + own * vertexTexCoord.x * size * ( t < 0.3 ? 0.45 : 0.75 );
        at.y += 0.25 * len + 0.012 + ( t - 0.5 ) * size * ( r2 - 0.3 );
    }
    else if ( blossom )
    {
        // A small bell at the end of a stem nobody sees among the blades, nodding with them.
        float size = ( 0.017 + 0.010 * r2 ) * wider * mix( 0.4, 1.0, grow * press.x );
        at.xz += bend * len * 1.1 + side * vertexTexCoord.x * size * ( t < 0.3 ? 0.55 : 1.0 );
        at.y += len * ( 1.12 - 0.45 * b * b ) + ( t - 0.4 ) * 1.9 * size;
    }
    else
    {
        at.xz += bend * len * t * t + side * half1 * vertexTexCoord.x;
        at.y += len * t * ( 1.0 - 0.45 * b * b * t ) - 0.012;
    }

    // Its colour: out of the ground's own at the root, lighter and warmer to the tip, the whole blade lighter in a gust.
    vec3 ground, tip;
    float rootShade = 0.62;
    if ( mown )
    {
        float band = smoothstep( -0.1, 0.1, sin( grid.y * 3.14159 ) * 0.318 );
        ground = stripeTone( band, 1.0 );
        tip = ground * mix( vec3( 1.02 ), vec3( 1.20, 1.15, 1.08 ), r1 );
        rootShade = 0.86;
        if ( seasonLook.y > 0.0 ) ground = mix( ground, ground * vec3( 0.94, 1.0, 1.04 ) + vec3( 0.05, 0.06, 0.08 ), 0.4 ), tip = mix( tip, vec3( 0.74, 0.80, 0.82 ), 0.35 * r2 );
    }
    else
    {
        ground = tone.rgb;
        tip = ground * grassTip.rgb * ( 0.90 + 0.28 * r1 );
        if ( hash( p * 1.9 + 7.0 ) < grassStraw.a ) tip = mix( tip, grassStraw.rgb * ( 0.86 + 0.28 * r1 ), 0.7 );
        if ( sprig )
        {
            ground = mix( ground, vec3( 0.26, 0.26, 0.17 ), 0.5 );
            vec3 spike = mix( grassBloom.rgb, grassBloom.rgb * vec3( 0.80, 0.82, 0.98 ), hash( p * 6.1 ) ) * ( 0.80 + 0.32 * r1 );
            tip = atNight( mix( ground * 1.5, spike, hash( p * 2.3 + 1.0 ) < grassBloom.a ? 1.0 : 0.25 ) );
        }
        if ( seasonLook.w > 0.0 ) ground *= mix( vec3( 1.0 ), vec3( 1.03, 1.08, 0.9 ), 0.5 * seasonLook.w );
        if ( seasonLook.x > 0.0 )
        {
            // Out of the snow at the foot, rime on the tip.
            ground = mix( ground, vec3( 0.80, 0.83, 0.88 ), snow );
            tip = mix( tip, vec3( 0.88, 0.90, 0.94 ), 0.25 + 0.45 * r1 );
            rootShade = mix( rootShade, 0.92, snow );
        }
        if ( grassDew > 0.0 && r3 < 0.10 && t > 0.9 && nearby > 0.0 ) tip += vec3( 0.9, 1.0, 1.05 ) * grassDew * nearby * pow( 0.5 + 0.5 * sin( time * 1.6 + r2 * 40.0 + dot( camPos.xz, vec2( 3.0 ) ) ), 3.0 );
    }
    float up = sprig ? smoothstep( 0.15, 0.6, t ) : t;
    vec3 col = mix( ground * rootShade, tip, up );
    // Farther off a blade is a pixel or two: its shaded foot goes first, then its light tip comes closer to the ground's.
    float flat1 = smoothstep( 8.0, 26.0, d ), flat2 = smoothstep( 20.0, 60.0, d );
    col = mix( col, ground + ( tip - ground ) * ( 0.25 + 0.55 * up ) * ( 1.0 - 0.55 * flat2 ), flat1 );
    if ( blossom || fallen )
    {
        vec3 c0 = blossom ? grassFlower[0].rgb : grassLeaf[0].rgb, c1 = blossom ? grassFlower[1].rgb : grassLeaf[1].rgb, c2 = blossom ? grassFlower[2].rgb : grassLeaf[2].rgb;
        col = ( r2 < 0.42 ? c0 : r2 < 0.76 ? c1 : c2 ) * ( blossom ? 0.78 + 0.27 * t : 0.80 + 0.24 * r1 );
    }
    col *= 1.0 + ( mown ? 0.06 : 0.46 ) * gust.z * ( g - 0.25 ) * ( 0.35 + 0.65 * t );
    if ( weatherFx.y > 0.0 ) col *= 1.0 - 0.08 * weatherFx.y;
    vec3 n = normalize( vec3( -slope.x, 1.0, -slope.y ) + vec3( side.x, 0.0, side.y ) * ( 0.25 + 0.3 * nearby ) * vertexTexCoord.x );
    float sh = sunAt( root + vec3( 0.0, 0.05, 0.0 ), grid.w );
    col = lightOn( col, n, grid.z, sh, mown ? 0.3 * t : t, toEye );
    vCol = hazed( col, at, toEye, d );
    gl_Position = mvp * vec4( at, 1.0 );
}
)";

/** @brief The plants among the grass (tufts, flower clumps, heather): instanced meshes of their own colours. */
inline const char *GrassPlantVs = R"(
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
in mat4 instanceTransform;
void main()
{
    vec3 root = instanceTransform[3].xyz;
    vec2 p = root.xz;
    float d = distance( camPos, root );
    vCol = vec3( 0.0 );
    gl_Position = vec4( 2.0, 2.0, 2.0, 1.0 );
    float r = hash( p * 3.7 );
    // Each sinks into the ground at its own distance: no edge where they end.
    float reach = grassTall.w * ( 0.55 + 0.45 * r );
    float grow = ( 1.0 - smoothstep( reach * 0.72, reach, d ) ) * smoothstep( 0.5, 2.2, d );
    if ( grow <= 0.0 ) return;
    vec3 press = pressed( p );
    grow *= press.x;
    vec2 uv = ( p - groundRect.xy ) * groundRect.zw, slope;
    vec4 grid = gridAt( uv, slope );
    vec4 tone = textureLod( grassTone, uv, 0.0 );
    vec3 o = mat3( instanceTransform ) * vertexPosition;
    float height = length( instanceTransform[1].xyz ), h = max( vertexPosition.y, 0.0 );
    float g = gustAt( p );
    float sway = sin( time * ( 1.5 + r ) + p.x * 0.7 + p.y * 0.5 + r * 6.0 ) * ( 0.05 + 0.08 * g ) * ( 0.3 + gust.z );
    o *= vec3( mix( 1.0, grow, 0.5 ), grow, mix( 1.0, grow, 0.5 ) );
    o.xz += ( windSway.xy * ( gust.z * ( 0.1 + 0.5 * g ) + sway ) + press.yz * 0.6 ) * h * h * height * grow;
    vec3 at = root + o;
    vec3 toEye = ( camPos - root ) / d;
    vec3 n = normalize( mat3( instanceTransform ) * vertexNormal );
    if ( dot( n, toEye ) < 0.0 && abs( vertexNormal.y ) < 0.3 ) n = -n;
    // The foot takes the ground's colour: the plant grows out of the grass.
    vec3 col = vertexColor.rgb * ( 0.9 + 0.2 * r );
    col = mix( tone.rgb * 0.7, col, smoothstep( 0.0, 0.45, h ) );
    col *= 1.0 + 0.14 * gust.z * ( g - 0.25 ) * h;
    if ( grassBloom.a > 0.0 && col.b > col.g ) col = atNight( col );   // heather
    if ( seasonLook.x > 0.0 ) col = mix( col, vec3( 0.88, 0.90, 0.94 ), seasonLook.x * smoothstep( 0.35, 1.0, h ) * ( 0.3 + 0.4 * r ) );   // rime
    n = normalize( mix( n, normalize( vec3( -slope.x, 1.0, -slope.y ) ), 0.45 ) );
    float sh = sunAt( root + vec3( 0.0, 0.08, 0.0 ), grid.w );
    col = lightOn( col, n, grid.z * ( 0.75 + 0.25 * vertexColor.a ), sh, h, toEye );
    vCol = hazed( col, at, toEye, d );
    gl_Position = mvp * vec4( at, 1.0 );
}
)";

/** @brief The blades' and the plants' fragment stage. */
inline const char *GrassFs = R"(
in vec3 vCol;
out vec4 finalColor;
void main() { finalColor = vec4( vCol, 1.0 ); }
)";

/** @return a vertex stage of the grass: what it reads and its functions, then its main() */
inline std::string grassVertexSource( const char *stage )
{
    return std::string( GrassVertexGlsl ) + GrassCommonGlsl + GrassVertexFunctionsGlsl + stage;
}

/**
 * @brief The ground's program: the lit fragment stage with its mode fixed to GROUND (the compiler drops the others) and
 *        grassGround() put in.
 * @param[in] litFs  LitFs
 * @return the fragment stage
 */
inline std::string groundSource( const char *litFs )
{
    std::string       s = std::string( "#define EVERGREEN_GRASS_GROUND\n" ) + litFs;
    const std::string mode = "uniform int mode;", entry = "void main()";
    if ( const size_t at = s.find( mode ); at != std::string::npos )
        s.replace( at, mode.size(), "const int mode = 8;" );
    if ( const size_t at = s.find( entry ); at != std::string::npos )
        s.insert( at, std::string( GrassCommonGlsl ) + GrassGroundGlsl );
    return s;
}

}   // namespace evergreen
