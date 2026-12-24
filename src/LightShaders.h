/**
 * @file LightShaders.h
 * @brief The programs of the light's extras (LightPost.*): soft contact shadows read off the depth buffer, sun shafts,
 *        and the sky with heaped clouds. Written for both dialects like Shaders.h.
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

/** @brief One over the distance at half the frame's size, in one half float: what the programs below read again and again. */
inline const char *DistanceFs = R"(
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;   // the scene's depth
uniform vec4 lens;            // x near, y far
void main()
{
    // Always the same one of the four pixels, or the ground's slope from one pixel to the next would count as a bend.
    vec2 size = vec2( textureSize( texture0, 0 ) );
    float z = texture( texture0, ( floor( fragTexCoord * size + 0.25 ) + 0.5 ) / size ).r * 2.0 - 1.0;
    finalColor = vec4( ( lens.y + lens.x - z * ( lens.y - lens.x ) ) / ( 2.0 * lens.x * lens.y ), 0.0, 0.0, 1.0 );
}
)";

/**
 * @brief Contact shadows at half the frame's size. No normals: opposite neighbours are compared with the point between
 *        them. One over the distance runs straight over a plane in the picture, so a flat ground gives nothing at any
 *        angle, and what stands on it darkens the corner. Four pairs, turned from pixel to pixel in a 4 x 4 pattern
 *        that ContactSoftFs evens out.
 */
inline const char *ContactFs = R"(
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;   // one over the distance (DistanceFs)
uniform vec4 lens;            // z the picture's height per metre at 1 m (uv), w height / width
void main()
{
    vec2 size = vec2( textureSize( texture0, 0 ) ), uv = fragTexCoord;
    float w0 = texture( texture0, uv ).r;
    float d = 1.0 / w0;
    float fade = 1.0 - smoothstep( 45.0, 110.0, d );
    if ( fade <= 0.0 )
    {
        finalColor = vec4( 1.0, w0, 0.0, 1.0 );
        return;
    }
    float reach = 0.28 + 0.022 * d;                          // metres
    float span = min( reach * w0 * lens.z, 0.16 );            // of the picture's height
    vec2 cell = mod( floor( gl_FragCoord.xy ), 4.0 );
    float turn = ( cell.x * 4.0 + cell.y ) * 0.19635 + mod( cell.x + cell.y, 2.0 ) * 0.09;
    float dark = 0.0;
    for ( int i = 0; i < 4; ++i )
    {
        float a = turn + float( i ) * 0.7854;
        float r = span * ( 0.22 + 0.26 * float( i ) );
        vec2 o = floor( vec2( cos( a ) * lens.w, sin( a ) ) * r * size + 0.5 ) / size;
        float wa = texture( texture0, uv + o ).r, wb = texture( texture0, uv - o ).r;
        float bend = ( 0.5 * ( wa + wb ) - w0 ) * d * d / reach;
        // Bent in: shade, if one of the two is really close by (rolling ground seen at a flat angle also bends, but
        // over many metres); much nearer than the reach: something else in front, no shade.
        float close = min( abs( 1.0 / wa - d ), abs( 1.0 / wb - d ) ) / reach;
        dark += smoothstep( 0.03, 0.45, bend ) * ( 1.0 - smoothstep( 1.0, 2.6, bend ) ) * ( 1.0 - smoothstep( 0.5, 1.4, close ) );
    }
    finalColor = vec4( 1.0 - fade * dark * 0.25, w0, 0.0, 1.0 );
}
)";

/** @brief Evens out the contact shadows' 4 x 4 pattern: the sixteen pixels round a point, those at another distance left out. */
inline const char *ContactSoftFs = R"(
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
void main()
{
    vec2 o = 1.0 / vec2( textureSize( texture0, 0 ) );
    float here = texture( texture0, fragTexCoord ).g;
    vec2 uv = fragTexCoord + 0.5 * o;
    vec2 a = texture( texture0, uv + vec2( -o.x, -o.y ) ).rg, b = texture( texture0, uv + vec2( o.x, -o.y ) ).rg;
    vec2 c = texture( texture0, uv + vec2( -o.x, o.y ) ).rg, d = texture( texture0, uv + vec2( o.x, o.y ) ).rg;
    vec4 w = 1.0 / ( 0.08 + abs( vec4( a.g, b.g, c.g, d.g ) / max( here, 1e-6 ) - 1.0 ) );
    finalColor = vec4( dot( vec4( a.r, b.r, c.r, d.r ), w ) / dot( w, vec4( 1.0 ) ), here, 0.0, 1.0 );
}
)";

/**
 * @brief Sun shafts at a quarter of the frame's size, two passes: from each point towards the sun, how much open sky
 *        lies on the way; what stands before the sky throws its streaks. The second pass fills the gaps between the
 *        first one's steps.
 */
inline const char *ShaftFs = R"(
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;   // the first pass: one over the distance (DistanceFs), the second: the first one's picture
uniform vec3 sunAt;           // the sun's place in the picture (it may lie outside), z height / width
uniform float second;
void main()
{
    vec2 way = sunAt.xy - fragTexCoord;
    float len = length( way * vec2( 1.0, sunAt.z ) );
    vec2 step1 = way * min( 0.55 / max( len, 1e-3 ), 1.0 ) / 10.0;
    float jitter = fract( 52.9829 * fract( dot( floor( gl_FragCoord.xy ), vec2( 0.06711, 0.00584 ) ) ) );
    float sum = 0.0;
    if ( second > 0.5 )
    {
        for ( int i = 0; i < 6; ++i ) sum += texture( texture0, fragTexCoord + step1 * ( ( float( i ) + jitter ) / 6.0 ) ).r;
        finalColor = vec4( vec3( sum / 6.0 ), 1.0 );
        return;
    }
    float weight = 0.0, w = 1.0;
    for ( int i = 0; i < 10; ++i )
    {
        vec2 uv = fragTexCoord + step1 * ( float( i ) + jitter );
        vec2 off = ( uv - sunAt.xy ) * vec2( 1.0, sunAt.z );
        float glow = exp( -dot( off, off ) * 5.0 );            // the sky is brightest round the sun
        vec2 inside = step( vec2( 0.0 ), uv ) * step( uv, vec2( 1.0 ) );
        sum += w * glow * step( texture( texture0, clamp( uv, 0.001, 0.999 ) ).r, 0.00018 ) * mix( 0.6, 1.0, inside.x * inside.y );
        weight += w;
        w *= 0.93;
    }
    finalColor = vec4( vec3( sum / weight ), 1.0 );
}
)";

/** @brief Bakes the clouds' noise once (repeats at its edges): r heaps, g where the clouds are, b fine edges, a veils. */
inline const char *CloudBakeFs = R"(
in vec2 fragTexCoord;
out vec4 finalColor;
float hash( vec2 p ) { return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 ); }
float noise( vec2 p, float n )
{
    vec2 i = floor( p ), f = fract( p );
    f = f * f * ( 3.0 - 2.0 * f );
    vec2 a = mod( i, n ), b = mod( i + 1.0, n );
    return mix( mix( hash( a ), hash( vec2( b.x, a.y ) ), f.x ), mix( hash( vec2( a.x, b.y ) ), hash( b ), f.x ), f.y );
}
// Round heaps: one minus the distance to the nearest of scattered points.
float heaps( vec2 p, float n )
{
    vec2 c = floor( p );
    float best = 1.0;
    for ( int j = -1; j <= 1; ++j )
        for ( int i = -1; i <= 1; ++i )
        {
            vec2 k = c + vec2( float( i ), float( j ) ), w = mod( k, n );
            vec2 at = k + 0.15 + 0.7 * vec2( hash( w + 3.1 ), hash( w + 7.7 ) );
            best = min( best, dot( p - at, p - at ) );
        }
    return 1.0 - sqrt( best );
}
void main()
{
    vec2 p = fragTexCoord;
    float h = heaps( p * 10.0, 10.0 ) * 0.52 + heaps( p * 22.0 + 0.3, 22.0 ) * 0.28 + heaps( p * 47.0 + 0.7, 47.0 ) * 0.20;
    float c = noise( p * 5.0, 5.0 ) * 0.5 + noise( p * 11.0 + 3.0, 11.0 ) * 0.32 + noise( p * 23.0, 23.0 ) * 0.18;
    float e = heaps( p * 40.0, 40.0 ) * 0.6 + heaps( p * 90.0, 90.0 ) * 0.4;
    float v = noise( p * vec2( 4.0, 16.0 ), 16.0 );
    v = mix( v, noise( p * vec2( 9.0, 40.0 ) + vec2( v * 1.0, 0.0 ), 72.0 ), 0.4 );
    finalColor = vec4( h, c, e, v );
}
)";

/**
 * @brief Fragment stage of the sky (with SkyVs, Shaders.h): heaped clouds from the baked noise, lit from the sun's side,
 *        thin at their edges towards it; a small bright sun in a wide soft glow. Night, dusk, rain and the rainbow as
 *        in SkyFs.
 */
inline const char *SkyHeapsFs = R"(
in vec3 dir;
uniform vec3 sunDir;
uniform vec3 zenith;
uniform vec3 horizon;
uniform vec3 fogColor;
uniform float clouds;
uniform vec2 drift;
uniform vec4 weatherFx;     // x rain, y wet, z the rainbow, w the evening's dusk
uniform sampler2D texture0; // the baked clouds (CloudBakeFs)
out vec4 finalColor;
float hash( vec2 p ) { return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 ); }
vec3 bowColor( float t )
{
    float hue = ( 1.0 - clamp( t, 0.0, 1.0 ) ) * 0.78;
    vec3 k = clamp( abs( fract( hue + vec3( 0.0, 2.0 / 3.0, 1.0 / 3.0 ) ) * 6.0 - 3.0 ) - 1.0, 0.0, 1.0 );
    return k * k * ( 3.0 - 2.0 * k );
}
// How thick the clouds are over a place of their layer.
float heap( vec2 uv, float cover )
{
    vec4 t = texture( texture0, uv );
    float body = t.g + ( t.r - 0.5 ) * 0.55;
    return body - cover;
}
void main()
{
    vec3 d = normalize( dir );
    float h = max( d.y, 0.0 );
    float dusk = min( weatherFx.w, 1.0 ), night = clamp( weatherFx.w - 1.0, 0.0, 1.0 );
    float s = max( dot( d, sunDir ), 0.0 );
    vec3 col = mix( horizon, zenith, 1.0 - pow( 1.0 - min( h * 1.25, 1.0 ), 2.2 ) );
    float az = max( dot( normalize( d.xz + vec2( 1e-4 ) ), normalize( sunDir.xz + vec2( 1e-4 ) ) ), 0.0 );
    // The glow round the sun: wide and faint, then narrow, then the disc.
    vec3 warm = mix( vec3( 1.0, 0.93, 0.80 ), vec3( 1.0, 0.74, 0.50 ), clamp( 1.0 - sunDir.y * 2.6, 0.0, 1.0 ) );
    vec3 halo = warm * ( pow( s, 5.0 ) * 0.22 + pow( s, 26.0 ) * 0.42 + pow( s, 200.0 ) * 0.9 );
    col += ( halo + warm * pow( az, 3.0 ) * ( 1.0 - smoothstep( 0.0, 0.4, h ) ) * 0.10 ) * ( 1.0 - night );
    float disc = smoothstep( 0.99962, 0.99982, s ) * ( 1.0 - night );
    float moon = smoothstep( 0.99962, 0.99974, s ) * night;
    col = mix( col, vec3( 0.93, 0.95, 1.0 ) * ( 1.25 - 0.3 * smoothstep( 0.45, 0.75, texture( texture0, d.xy * 9.0 ).r ) ), moon );
    col += vec3( 0.55, 0.66, 0.95 ) * ( pow( s, 700.0 ) * 0.22 + pow( s, 30.0 ) * 0.07 ) * night;
    float c = 0.0;
    if ( d.y > 0.0 )
    {
        vec2 uv = d.xz / ( d.y + 0.16 ) * 0.085 + drift * 0.12;
        float cover = 0.66 - 0.34 * clouds;
        float body = heap( uv, cover );
        float fine = texture( texture0, uv * 3.1 + 0.37 ).b;
        body += ( fine - 0.55 ) * 0.16;
        c = smoothstep( 0.0, 0.085, body );
        // Lit from the sun's side: how much cloud lies towards it.
        vec2 to = normalize( sunDir.xz / ( sunDir.y + 0.16 ) - d.xz / ( d.y + 0.16 ) + vec2( 1e-4 ) );
        float towards = heap( uv + to * 0.012, cover ) + ( fine - 0.55 ) * 0.10;
        float lit = clamp( 0.62 + ( body - towards ) * 4.5 - max( body, 0.0 ) * 0.9, 0.0, 1.0 );
        vec3 bright = mix( vec3( 1.0, 0.995, 0.985 ), warm * 1.04, 0.10 + 0.40 * pow( s, 3.0 ) );
        vec3 shade = mix( horizon, zenith, 0.42 ) * 0.80 + vec3( 0.10, 0.09, 0.12 );
        bright = mix( bright, horizon * vec3( 0.85, 0.8, 0.95 ), 0.55 * dusk );
        bright = mix( bright, horizon * 1.25, night );
        vec3 cloud = mix( shade, bright, lit );
        // Thin edges before the sun shine.
        cloud += vec3( 1.0, 0.97, 0.90 ) * pow( s, 9.0 ) * ( 1.0 - smoothstep( 0.0, 0.22, body ) ) * 0.55 * ( 1.0 - night );
        float low = smoothstep( 0.015, 0.16, d.y );
        col = mix( col, mix( cloud, horizon, 0.45 * ( 1.0 - smoothstep( 0.05, 0.3, d.y ) ) ), c * 0.95 * low );
        float veil = smoothstep( 0.52, 0.86, texture( texture0, uv * vec2( 0.9, 0.9 ) + 0.21 ).a );
        col = mix( col, mix( horizon, bright, 0.6 ), veil * 0.30 * ( 1.0 - c ) * smoothstep( 0.05, 0.35, d.y ) );
        col = mix( col, mix( horizon, vec3( 0.82, 0.84, 0.88 ), 0.5 ), weatherFx.x * 0.35 * ( 1.0 - smoothstep( 0.0, 0.5, d.y ) ) );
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
    col += ( vec3( 1.0, 0.985, 0.93 ) * 4.0 * disc ) * ( 1.0 - 0.8 * c );
    col += vec3( 1.0, 0.55, 0.35 ) * pow( az, 2.0 ) * ( 1.0 - smoothstep( 0.0, 0.25, h ) ) * 0.22 * dusk * ( 1.0 - night );
    if ( weatherFx.z > 0.001 )
    {
        vec3 anti = normalize( vec3( -sunDir.x, -min( sunDir.y, 0.16 ), -sunDir.z ) );
        float ang = acos( clamp( dot( d, anti ), -1.0, 1.0 ) ) * 57.2958;
        float fade = smoothstep( -0.01, 0.06, d.y ) * ( 1.0 - smoothstep( 0.55, 0.9, d.y ) ) * weatherFx.z;
        float t1 = ( ang - 40.2 ) / 2.6;
        float b1 = smoothstep( -0.35, 0.1, t1 ) * ( 1.0 - smoothstep( 0.9, 1.3, t1 ) );
        float t2 = ( 53.6 - ang ) / 3.6;
        float b2 = smoothstep( -0.3, 0.1, t2 ) * ( 1.0 - smoothstep( 0.9, 1.3, t2 ) ) * 0.35;
        col += ( bowColor( t1 ) * b1 + bowColor( t2 ) * b2 ) * 0.32 * fade;
        col += vec3( 0.05 ) * ( 1.0 - smoothstep( 36.0, 40.0, ang ) ) * fade;
    }
    col = mix( col, fogColor, 1.0 - smoothstep( -0.03, 0.07, d.y ) );
    finalColor = vec4( col, 1.0 );
}
)";

}   // namespace evergreen
