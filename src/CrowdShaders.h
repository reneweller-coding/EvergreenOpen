/**
 * @file CrowdShaders.h
 * @brief The spectators' shader: many figures in one call. Its fragment stage is the golfers' own (FigureShaders.h, the
 *        painted face, the cel light), with what is a uniform there read from the figure's row of a small palette; so
 *        whatever changes the golfers changes the spectators too. The instance's matrix carries 16 numbers instead of a
 *        transform (packCrowd() in CrowdLayer.cpp writes them).
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace evergreen
{

/// The instance: [0] where (xyz), the heading; [1] size, the palette's row + how far gone it is (0 .. 0.99), the lean (side,
/// ahead), the head (turn, nod); [2] the head's tilt and size, the left hand x and y, both hands' z, the right hand x and y;
/// [3] eyes open, their shape, smile, mouth open; brows up, worried, mouth round, blush; the carried thing's tilt (side,
/// ahead); the eyes' look (x, y). Pairs share a float with 12 bits each, fours with 6.
inline const char *CrowdVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
in mat4 instanceTransform;
uniform mat4 matView;
uniform mat4 matProjection;
uniform float outline;
uniform float crowdTime;
uniform vec3 camPos;
uniform vec3 neckAt;
uniform sampler2D texture0;
out vec3 fragPos;
out vec3 fragNormal;
out vec4 fragColor;
out vec2 fragUv;
out vec3 objPos;
flat out vec4 who;
vec2 two( float p ) { float a = floor( p / 4096.0 ); return vec2( a, p - a * 4096.0 ) / 4095.0; }
mat3 turn( float yaw, float pitch, float roll )
{
    float cy = cos( yaw ), sy = sin( yaw ), cp = cos( pitch ), sp = sin( pitch ), cr = cos( roll ), sr = sin( roll );
    return mat3( cy, 0.0, -sy, 0.0, 1.0, 0.0, sy, 0.0, cy ) * mat3( 1.0, 0.0, 0.0, 0.0, cp, sp, 0.0, -sp, cp ) * mat3( cr, sr, 0.0, -sr, cr, 0.0, 0.0, 0.0, 1.0 );
}
void main()
{
    mat4 I = instanceTransform;
    float size = I[1].x, row = floor( I[1].y );
    vec2 lean = ( two( I[1].z ) - 0.5 ) * 1.2, headTurn = ( two( I[1].w ) - 0.5 ) * 4.0, headMore = two( I[2].x );
    vec2 lxy = two( I[2].y ), zz = two( I[2].z ), rxy = two( I[2].w );
    vec3 handL = vec3( lxy.x * 1.6 - 0.8, lxy.y * 1.6, zz.x * 1.6 - 0.6 ), handR = vec3( rxy.x * 1.6 - 0.8, rxy.y * 1.6, zz.y * 1.6 - 0.6 );
    int role = int( vertexColor.r * 255.0 + 0.5 ), part = int( vertexColor.b * 255.0 + 0.5 );
    vec3 p = vertexPosition, n = vertexNormal;
    float kind = floor( vertexTexCoord.x + 0.5 );
    objPos = p;
    if ( part == 1 )
    {
        mat3 R = turn( headTurn.x, headTurn.y, ( headMore.x - 0.5 ) * 1.6 );
        p = neckAt + R * ( ( p - neckAt ) * ( 0.5 + headMore.y ) );
        n = R * n;
    }
    else if ( part == 2 || part == 3 )
    {
        // From the shoulder over the elbow to the hand: a soft bend whose length stays the arm's.
        float s = part == 2 ? 1.0 : -1.0, t = vertexColor.a;
        vec3 S = vec3( 0.128 * s, 0.685, 0.0 ), H = part == 2 ? handL : handR;
        vec3 a = H - S;
        float d = max( length( a ), 1e-3 );
        vec3 dir = a / d, want = vec3( s * 0.62, -0.75, -0.30 );
        vec3 o = normalize( want - dir * dot( want, dir ) + vec3( 1e-4, 0.0, 0.0 ) );
        float h = sqrt( max( 0.345 * 0.345 - d * d, 0.0 ) ) * 0.85;
        vec3 C = ( S + H ) * 0.5 + o * h;
        vec3 q = mix( mix( S, C, t ), mix( C, H, t ), t );
        vec3 T = normalize( mix( C - S, H - C, t ) );
        vec3 X = normalize( cross( T, o ) ), Y = cross( T, X );
        objPos = vec3( ( 0.15 + 0.30 * t ) * s, 0.5 + p.y, p.x );
        p = q + X * p.x + Y * p.y + T * p.z;
        n = X * n.x + Y * n.y + T * n.z;
    }
    else if ( part == 4 )
    {
        vec2 tilt = ( two( I[3].z ) - 0.5 ) * 4.0;
        mat3 R = turn( 0.0, tilt.y, tilt.x );
        if ( kind == 7.0 )
        {
            // A little flag's cloth: waves run to its free end.
            float u = -p.x / 0.25;
            float ph = crowdTime * 7.0 + row * 1.7;
            p.z += sin( ph - u * 5.0 ) * 0.030 * u;
            p.y += sin( ph * 0.7 - u * 4.0 ) * 0.010 * u - 0.03 * u * u;
            n = normalize( n + vec3( cos( ph - u * 5.0 ) * 0.55 * u, 0.0, 0.0 ) * sign( n.z ) );
        }
        p = handR + R * p;
        n = R * n;
    }
    // The lean: from the feet up, more the higher.
    p.xz += lean * p.y * ( 0.35 + 0.65 * p.y );
    float c = cos( I[0].w ), k = sin( I[0].w );
    mat3 Y = mat3( c, 0.0, -k, 0.0, 1.0, 0.0, k, 0.0, c );
    vec3 wp = I[0].xyz + Y * ( p * size ), wn = normalize( Y * n );
    float line = vertexTexCoord.y;
    if ( outline > 0.0 ) wp += wn * outline * line * ( 1.0 + length( camPos - wp ) * 0.055 );
    fragPos = wp;
    fragNormal = wn;
    fragColor = vec4( texelFetch( texture0, ivec2( role, int( row ) ), 0 ).rgb * ( vertexColor.g * 1.275 ), 1.0 );
    fragUv = vec2( kind == 7.0 ? 0.0 : kind, line );
    who = vec4( I[1].y, I[3].x, I[3].y, I[3].w );
    gl_Position = matProjection * matView * vec4( wp, 1.0 );
}
)";

/// What the golfers' fragment stage gets as uniforms and a spectator has of its own.
inline const char *CrowdOwn[] = { "vec3 cTop;",  "vec3 cTop2;", "vec3 cHair;", "vec3 cIris;", "vec4 outfit;",
                                  "vec3 vee;",   "vec3 headC;", "vec3 headR;", "vec4 expr0;", "vec4 expr1;",
                                  "vec4 expr2;", "vec4 face;",  "vec4 face2;", "vec4 face3;", "vec4 face4;",
                                  "vec2 face5;", "vec3 cBrow;" };

/// The crowd's main(): unpacks the figure's row into those, then the golfers' own.
inline const char *CrowdFsMain = R"(
flat in vec4 who;
uniform sampler2D texture0;
vec4 pal( int c ) { return texelFetch( texture0, ivec2( c, int( floor( who.x ) ) ), 0 ); }
vec4 four( float p )
{
    vec4 r;
    r.x = floor( p / 262144.0 ); p -= r.x * 262144.0;
    r.y = floor( p / 4096.0 ); p -= r.y * 4096.0;
    r.z = floor( p / 64.0 ); r.w = p - r.z * 64.0;
    return r / 63.0;
}
void main()
{
    // Somebody who would stand before the ball is left out: thinned away dot by dot.
    float gone = fract( who.x ) / 0.96;
    if ( gone > 0.0 )
    {
        ivec2 q = ivec2( gl_FragCoord.xy ) & 3;
        int b = ( ( q.x ^ q.y ) & 1 ) * 8 + ( q.y & 1 ) * 4 + ( ( ( q.x ^ q.y ) & 2 ) >> 1 ) * 2 + ( ( q.y & 2 ) >> 1 );
        if ( ( float( b ) + 0.5 ) / 16.0 < gone ) discard;
    }
    float kind = floor( fragUv.x + 0.5 );
    if ( kind == 6.0 && outline <= 0.0 )
    {
        // A lantern's light, warmer towards its rim.
        float k = max( dot( normalize( fragNormal ), normalize( camPos - fragPos ) ), 0.0 );
        vec3 c = fragColor.rgb * mix( vec3( 0.95, 0.80, 0.66 ), vec3( 1.25, 1.15, 0.98 ), k );
        finalColor = vec4( mix( c, fogColor, clamp( 1.0 - exp( -length( fragPos - camPos ) * fogDensity ), 0.0, 1.0 ) ), 1.0 );
        return;
    }
    headC = vec3( 0.0, 0.925, 0.0 );
    headR = vec3( 0.19 );
    cTop = pal( 2 ).rgb;
    cTop2 = pal( 3 ).rgb;
    vec4 d2 = floor( pal( 18 ) * 255.0 + 0.5 );
    outfit = vec4( d2.y > 0.5 ? 3.0 : 0.0, d2.x, 0.0, 13.0 );
    vee = vec3( 0.0, 0.0, 0.05 );
    if ( kind == 2.0 )
    {
        cIris = pal( 12 ).rgb;
        cBrow = pal( 13 ).rgb;
        vec4 d0 = floor( pal( 16 ) * 255.0 + 0.5 ), d1 = floor( pal( 17 ) * 255.0 + 0.5 );
        vec4 a = four( who.y ), b = four( who.z );
        float l = floor( who.w / 4096.0 );
        vec2 look = vec2( l, who.w - l * 4096.0 ) / 4095.0 * 2.0 - 1.0;
        expr0 = vec4( a.x * 1.25, a.y * 2.0, b.x * 2.0 - 1.0, b.y * 2.0 - 1.0 );
        expr1 = vec4( a.z * 2.0 - 1.0, a.w, b.z, b.w );
        expr2 = vec4( look * 1.25, 0.0, 0.0 );
        face = vec4( d1.x, d0.x / 128.0, d0.y, d0.w / 255.0 );
        face2 = vec4( 1.05, 0.35, 0.0, 1.0 );
        face3 = vec4( d1.w / 128.0, d0.z, 0.0, 1.0 );
        face4 = vec4( d1.y / 255.0, 0.0, d1.z, 0.0 );
        face5 = vec2( d2.z > 0.5 ? 0.02 : 0.0, 1.0 );
    }
    figureMain();
    // Whoever carries a lantern stands in its light, and the neighbours too.
    if ( d2.w < 2.5 && outline <= 0.0 )
    {
        float k = 1.0 - smoothstep( 0.05, 0.75, abs( objPos.y - 0.45 ) );
        vec3 glow = d2.w < 1.5 ? pal( 10 ).rgb * vec3( 1.0, 0.80, 0.55 ) : vec3( 0.62, 0.42, 0.18 );
        finalColor.rgb += ( fragColor.rgb * 0.6 + 0.12 ) * glow * ( 0.10 + 0.34 * k );
    }
}
)";

/**
 * @brief Makes the crowd's fragment stage out of the golfers'.
 * @param[in]  figure  FigureFs
 * @param[out] missed  how many of the expected uniforms were not found in it (0: all is well)
 * @return the program's text (for shaderSource())
 */
inline std::string crowdFragment( const char *figure, int *missed = nullptr )
{
    std::string s = figure;
    int         bad = 0;
    for ( const char *own : CrowdOwn )
    {
        const std::string u = std::string( "uniform " ) + own;
        const size_t      at = s.find( u );
        if ( at == std::string::npos )
        {
            ++bad;
            s = std::string( own ) + "\n" + s;
            continue;
        }
        s.replace( at, u.size(), own );
    }
    const size_t m = s.find( "void main()" );
    if ( m == std::string::npos )
        ++bad;
    else
        s.replace( m, 11, "void figureMain()" );
    if ( missed ) *missed = bad;
    return s + CrowdFsMain;
}

/** @brief The shadow map's fragment stage: somebody left out of the picture still casts a shadow. */
inline const char *CrowdDepthFs = R"(
out vec4 finalColor;
void main() { finalColor = vec4( 1.0 ); }
)";

}   // namespace evergreen
