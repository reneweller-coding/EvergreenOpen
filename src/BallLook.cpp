/**
 * @file BallLook.cpp
 * @brief The ball's looks and trails (BallLook.h): names, what opens them, the readability on every ground, the
 *        balls' meshes (vertex colours on a fine sphere, MeshBuilder) and the particle trails as a decor layer
 *        (blossoms, leaves, little stars, soap bubbles drifting off the ball's path).
 * @author Rene Weller
 */
#include "BallLook.h"

#include "Career.h"
#include "CritterAlbum.h"
#include "Decor.h"
#include "Lang.h"
#include "MeshBuilder.h"
#include "MiniEvents.h"
#include "Rng.h"
#include "Stickers.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr int LookCount = static_cast<int>( BallLookE::COUNT );
constexpr int TrailCount = static_cast<int>( BallTrailE::COUNT );

/** @brief The album page that opens a look (-1: free). */
const int LookPage[LookCount] = { -1, -1, -1, -1, -1, REWARD_EARHAT, REWARD_BLOSSOM, REWARD_SKIPPER, REWARD_EDELWEISS, -1 };

/** @brief ... and a trail. */
const int TrailPage[TrailCount] = { -1, -1, REWARD_STRAWHAT, REWARD_ACORNS, REWARD_WOOLHAT, REWARD_SOUWESTER, REWARD_GOLDEN_TRAIL };

Mesh   g_meshes[LookCount] = {};
bool   g_built = false;
bool   g_picked = false;   ///< ballPickNote()

/** @return the sRGB channel as linear light */
float linear( unsigned char c )
{
    const float v = c / 255.0f;
    return v <= 0.04045f ? v / 12.92f : std::pow( ( v + 0.055f ) / 1.055f, 2.4f );
}

/** @return the relative luminance (WCAG) */
float luminance( Color c )
{
    return 0.2126f * linear( c.r ) + 0.7152f * linear( c.g ) + 0.0722f * linear( c.b );
}

/** @return the WCAG contrast ratio (>= 1) */
float contrastRatio( Color a, Color b )
{
    const float la = luminance( a ), lb = luminance( b );
    return ( std::max( la, lb ) + 0.05f ) / ( std::min( la, lb ) + 0.05f );
}

/** @brief CIELAB of an sRGB colour (D65). */
Vector3 lab( Color c )
{
    const float r = linear( c.r ), g = linear( c.g ), b = linear( c.b );
    const float x = ( 0.4124f * r + 0.3576f * g + 0.1805f * b ) / 0.95047f;
    const float y = 0.2126f * r + 0.7152f * g + 0.0722f * b;
    const float z = ( 0.0193f * r + 0.1192f * g + 0.9505f * b ) / 1.08883f;
    auto        f = []( float t ) { return t > 0.008856f ? std::cbrt( t ) : 7.787f * t + 16.0f / 116.0f; };
    return { 116.0f * f( y ) - 16.0f, 500.0f * ( f( x ) - f( y ) ), 200.0f * ( f( y ) - f( z ) ) };
}

/** @return a stable 0..1 for a direction (the snowball's lumps) */
float lumps( Vector3 n )
{
    return 0.5f + 0.25f * std::sin( n.x * 9.0f + 1.3f ) * std::sin( n.y * 8.0f + 0.4f ) + 0.25f * std::sin( n.z * 11.0f + n.x * 3.0f );
}

/** @return the colour of a look at a direction on the ball (+y up, +z the ladybird's head) */
Color patternAt( int look, Vector3 n )
{
    switch ( static_cast<BallLookE>( look ) )
    {
    case BallLookE::ROSE: return { 255, 184, 206, 255 };
    case BallLookE::SKY: return { 150, 200, 255, 255 };
    case BallLookE::LEMON: return { 255, 236, 120, 255 };
    case BallLookE::LILAC: return { 200, 170, 250, 255 };
    case BallLookE::LADYBIRD:
    {
        const Color red = { 222, 40, 38, 255 }, black = { 34, 28, 30, 255 };
        if ( n.z > 0.8f )
        {
            // the little head, with two white eyes
            for ( float sd : { 1.0f, -1.0f } )
                if ( Vector3Distance( n, Vector3Normalize( { sd * 0.3f, 0.32f, 0.9f } ) ) < 0.13f ) return { 250, 250, 246, 255 };
            return black;
        }
        if ( std::fabs( n.x ) < 0.05f && n.y > -0.3f ) return black;   // where the wing cases meet
        static const Vector3 spots[7] = { { 0.55f, 0.75f, 0.35f }, { -0.55f, 0.75f, 0.35f }, { 0.7f, 0.45f, -0.4f }, { -0.7f, 0.45f, -0.4f },
                                          { 0.35f, 0.85f, -0.4f }, { -0.35f, 0.85f, -0.4f }, { 0.0f, 0.3f, -0.95f } };
        for ( const Vector3 &s : spots )
            if ( Vector3Distance( n, Vector3Normalize( s ) ) < 0.3f ) return black;
        if ( n.y < -0.6f ) return black;   // the underside
        return red;
    }
    case BallLookE::STRAWBERRY:
    {
        const float phi = std::atan2( n.z, n.x );
        if ( n.y > 0.62f + 0.14f * std::cos( 5.0f * phi ) ) return n.y > 0.93f ? Color{ 70, 140, 52, 255 } : Color{ 92, 178, 66, 255 };   // the leaf cap
        // golden seeds in neat rows round the berry
        for ( int i = 0; i < 30; ++i )
        {
            const float y = 0.55f - 1.35f * ( i + 0.5f ) / 30.0f, r = std::sqrt( std::max( 0.0f, 1.0f - y * y ) ), a = i * 2.39996f;
            if ( Vector3Distance( n, { r * std::cos( a ), y, r * std::sin( a ) } ) < 0.11f ) return { 255, 222, 96, 255 };
        }
        return n.y < -0.85f ? Color{ 200, 34, 48, 255 } : Color{ 230, 50, 62, 255 };
    }
    case BallLookE::TENNIS:
    {
        const float lat = std::asin( clampf( n.y, -1.0f, 1.0f ) ), phi = std::atan2( n.z, n.x );
        if ( std::fabs( lat - 0.62f * std::sin( 2.0f * phi ) ) < 0.1f ) return { 250, 250, 240, 255 };
        return { 212, 234, 58, 255 };
    }
    case BallLookE::SNOWBALL:
    {
        const float k = lumps( n );
        return mixColor( { 206, 220, 242, 255 }, { 250, 252, 255, 255 }, smooth01( k * 1.4f - 0.1f ) );
    }
    default: return { 252, 252, 250, 255 };
    }
}

/** @brief Builds the mesh of a look: a fine sphere, the pattern in its vertex colours. */
Mesh buildBall( int look )
{
    MeshBuilder mb;
    const int   seg = 48, rings = 32;
    const bool  snow = look == static_cast<int>( BallLookE::SNOWBALL );
    auto        at = [&]( int i, int j, Vector3 &p, Vector3 &n )
    {
        const float th = Pi * j / rings, ph = 2.0f * Pi * i / seg;
        n = { std::sin( th ) * std::cos( ph ), std::cos( th ), std::sin( th ) * std::sin( ph ) };
        const float r = BallRadius * ( snow ? 0.94f + 0.12f * lumps( n ) : 1.0f );
        p = n * r;
    };
    for ( int j = 0; j < rings; ++j )
        for ( int i = 0; i < seg; ++i )
        {
            Vector3 p[4], n[4];
            at( i, j, p[0], n[0] );
            at( i + 1, j, p[1], n[1] );
            at( i + 1, j + 1, p[2], n[2] );
            at( i, j + 1, p[3], n[3] );
            const int tri[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };   // counter-clockwise seen from outside
            for ( const auto &t : tri )
                for ( int k : t ) mb.vertex( p[k], n[k], patternAt( look, n[k] ) );
        }
    return mb.build();
}

}   // namespace

const char *ballLookName( int look )
{
    switch ( static_cast<BallLookE>( std::clamp( look, 0, LookCount - 1 ) ) )
    {
    case BallLookE::ROSE: return L( "Rosa", "Pink" );
    case BallLookE::SKY: return L( "Himmelblau", "Sky blue" );
    case BallLookE::LEMON: return L( "Zitronengelb", "Lemon" );
    case BallLookE::LILAC: return L( "Flieder", "Lilac" );
    case BallLookE::LADYBIRD: return L( "Marienkäfer", "Ladybird" );
    case BallLookE::STRAWBERRY: return L( "Erdbeere", "Strawberry" );
    case BallLookE::TENNIS: return L( "Tennisball", "Tennis ball" );
    case BallLookE::SNOWBALL: return L( "Schneeball", "Snowball" );
    case BallLookE::GLOW: return L( "Glühball", "Glow ball" );
    default: return L( "Klassisch weiß", "Classic white" );
    }
}

const char *ballTrailName( int trail )
{
    switch ( static_cast<BallTrailE>( std::clamp( trail, 0, TrailCount - 1 ) ) )
    {
    case BallTrailE::NONE: return L( "keine", "none" );
    case BallTrailE::BLOSSOM: return L( "Blüten", "Blossoms" );
    case BallTrailE::LEAVES: return L( "Blätter", "Leaves" );
    case BallTrailE::STARS: return L( "Sternchen", "Little stars" );
    case BallTrailE::BUBBLES: return L( "Seifenblasen", "Soap bubbles" );
    case BallTrailE::GOLDEN: return L( "Gold", "Golden" );
    default: return L( "Sanft weiß", "Soft white" );
    }
}

bool ballPageDone( int page )
{
    if ( page < 0 || page >= REWARD_COUNT ) return false;
    // the sticker book's page that earns this reward, full (a course page: every animal of its landscape)
    for ( int p = 0; p < stickerPageCount(); ++p )
        if ( stickerPage( p ).m_reward == page ) return stickerPageComplete( p );
    // a reward without a page of its own (the golden trail: every animal of the album)
    return albumRewardEarned( page );
}

bool ballLookOpen( int look, const SettingsS &s )
{
    if ( look < 0 || look >= LookCount ) return false;
    if ( LookPage[look] < 0 || unlockAll( s ) ) return true;
    if ( look == static_cast<int>( BallLookE::SNOWBALL ) && s.m_season == static_cast<int>( SeasonE::WINTER ) ) return true;
    return ballPageDone( LookPage[look] );
}

bool ballTrailOpen( int trail, const SettingsS &s )
{
    if ( trail < 0 || trail >= TrailCount ) return false;
    return TrailPage[trail] < 0 || unlockAll( s ) || ballPageDone( TrailPage[trail] );
}

const char *ballLockHint( bool trail, int which )
{
    const int page = trail ? ( which >= 0 && which < TrailCount ? TrailPage[which] : -1 ) : ( which >= 0 && which < LookCount ? LookPage[which] : -1 );
    switch ( page )
    {
    case REWARD_EARHAT: return L( "Stickerheft: die Seite Lindenhain füllen.", "Sticker book: fill the Lindenhain page." );
    case REWARD_SOUWESTER: return L( "Stickerheft: die Seite Silbersee füllen.", "Sticker book: fill the Silbersee page." );
    case REWARD_SKIPPER: return L( "Stickerheft: die Seite Dünenkamm füllen.", "Sticker book: fill the Dünenkamm page." );
    case REWARD_ACORNS: return L( "Stickerheft: die Seite Goldbuche füllen.", "Sticker book: fill the Goldbuche page." );
    case REWARD_EDELWEISS: return L( "Stickerheft: die Seite Almwiese füllen – oder im Winter spielen.", "Sticker book: fill the Almwiese page – or play in winter." );
    case REWARD_BLOSSOM: return L( "Stickerheft: die Seite Kirschgarten füllen.", "Sticker book: fill the Kirschgarten page." );
    case REWARD_WOOLHAT: return L( "Stickerheft: die Seite Heidekamp füllen.", "Sticker book: fill the Heidekamp page." );
    case REWARD_STRAWHAT: return L( "Stickerheft: die Seite Rebenhang füllen.", "Sticker book: fill the Rebenhang page." );
    case REWARD_GOLDEN_TRAIL: return L( "Album: alle Tiere aller Plätze finden.", "Album: find every animal of every course." );
    default: return "";
    }
}

int ballLookOf( const SettingsS &s, int player )
{
    const int l = s.m_ball[std::clamp( player, 0, 3 )];
    return ballLookOpen( l, s ) ? l : 0;
}

int ballTrailOf( const SettingsS &s, int player )
{
    int t = s.m_trail[std::clamp( player, 0, 3 )];
    if ( !ballTrailOpen( t, s ) ) t = static_cast<int>( BallTrailE::SOFT );
    // the album's golden trail switched on (golden_trail) replaces the plain soft one
    if ( t == static_cast<int>( BallTrailE::SOFT ) && s.m_goldenTrail && ballTrailOpen( static_cast<int>( BallTrailE::GOLDEN ), s ) ) t = static_cast<int>( BallTrailE::GOLDEN );
    return t;
}

void ballCycleLook( SettingsS &s, int player, int dir )
{
    int &l = s.m_ball[std::clamp( player, 0, 3 )];
    l = ballLookOf( s, player );
    for ( int k = 0; k < LookCount; ++k )
    {
        l = ( l + ( dir < 0 ? LookCount - 1 : 1 ) ) % LookCount;
        if ( ballLookOpen( l, s ) ) break;
    }
}

void ballCycleTrail( SettingsS &s, int player, int dir )
{
    int &t = s.m_trail[std::clamp( player, 0, 3 )];
    const bool golden = ballTrailOf( s, player ) == static_cast<int>( BallTrailE::GOLDEN );
    t = ballTrailOf( s, player );
    for ( int k = 0; k < TrailCount; ++k )
    {
        t = ( t + ( dir < 0 ? TrailCount - 1 : 1 ) ) % TrailCount;
        if ( ballTrailOpen( t, s ) ) break;
    }
    if ( golden && t != static_cast<int>( BallTrailE::GOLDEN ) ) s.m_goldenTrail = false;   // chosen away from the album's switch
}

void ballPickNote()
{
    g_picked = true;
}

bool ballPickTake()
{
    const bool p = g_picked;
    g_picked = false;
    return p;
}

std::vector<Color> ballLookColours( int look )
{
    switch ( static_cast<BallLookE>( std::clamp( look, 0, LookCount - 1 ) ) )
    {
    case BallLookE::LADYBIRD: return { { 222, 40, 38, 255 }, { 34, 28, 30, 255 } };
    case BallLookE::STRAWBERRY: return { { 230, 50, 62, 255 }, { 92, 178, 66, 255 }, { 255, 222, 96, 255 } };
    case BallLookE::TENNIS: return { { 212, 234, 58, 255 }, { 250, 250, 240, 255 } };
    case BallLookE::SNOWBALL: return { { 244, 248, 255, 255 }, { 206, 220, 242, 255 } };
    case BallLookE::GLOW: return { { 186, 255, 170, 255 }, { 120, 230, 150, 255 } };
    default: return { patternAt( look, { 0.0f, 1.0f, 0.0f } ) };
    }
}

std::vector<Color> ballGroundColours( SurfaceE s, SeasonE season, ThemeE theme )
{
    const bool         winter = season == SeasonE::WINTER, autumn = season == SeasonE::AUTUMN || theme == ThemeE::AUTUMN;
    std::vector<Color> c;
    switch ( s )
    {
    case SurfaceE::TEE:
    case SurfaceE::FAIRWAY:
    case SurfaceE::FRINGE:
    case SurfaceE::PUTTING_GREEN:
        // mown grass in the sun and in the shade (the fairways and greens are cleared of snow in winter)
        c = { { 86, 150, 58, 255 }, { 56, 102, 40, 255 }, { 128, 176, 74, 255 } };
        if ( winter ) c.push_back( { 72, 118, 60, 255 } );
        if ( autumn ) c.push_back( { 126, 142, 62, 255 } );
        break;
    case SurfaceE::SEMIROUGH:
    case SurfaceE::ROUGH:
    case SurfaceE::FOREST:
    case SurfaceE::OB:
        c = { { 74, 126, 46, 255 }, { 48, 80, 34, 255 }, { 240, 238, 226, 255 } };   // the rough, its shade, its white flowers
        if ( theme == ThemeE::HEATH || theme == ThemeE::LINKS ) c.push_back( { 122, 78, 112, 255 } ), c.push_back( { 86, 74, 52, 255 } );
        if ( autumn ) c.push_back( { 214, 142, 42, 255 } ), c.push_back( { 190, 78, 30, 255 } ), c.push_back( { 120, 128, 58, 255 } );
        if ( theme == ThemeE::ORCHARD || season == SeasonE::SPRING ) c.push_back( { 250, 226, 232, 255 } );   // fallen petals
        if ( winter ) c.push_back( { 222, 228, 238, 255 } ), c.push_back( { 246, 248, 252, 255 } ), c.push_back( { 112, 124, 82, 255 } );
        break;
    case SurfaceE::BUNKER:
        c = { { 238, 218, 170, 255 }, { 204, 184, 140, 255 } };
        if ( winter ) c.push_back( { 230, 228, 226, 255 } );
        break;
    case SurfaceE::WATER:
        c = { { 70, 110, 130, 255 }, { 120, 160, 178, 255 } };
        if ( winter ) c.push_back( { 204, 216, 228, 255 } );   // the ice along the banks
        break;
    case SurfaceE::PATH:
        c = { { 200, 186, 150, 255 }, { 158, 144, 116, 255 } };
        if ( winter ) c.push_back( { 216, 218, 224, 255 } );
        break;
    default: c = { { 86, 150, 58, 255 } }; break;
    }
    return c;
}

bool ballReadable( Color ball, Color ground )
{
    return contrastRatio( ball, ground ) >= 1.6f || Vector3Distance( lab( ball ), lab( ground ) ) >= 35.0f;
}

bool ballHalo( int look, SurfaceE s, SeasonE season, ThemeE theme, Color &halo )
{
    const Color              main = ballLookColours( look ).front();
    const std::vector<Color> grounds = ballGroundColours( s, season, theme );
    bool                     need = false;
    for ( const Color &g : grounds ) need = need || !ballReadable( main, g );
    if ( !need ) return false;
    // the ring of the lightness that stands out best from both the ball and the worst ground
    const Color dark = { 34, 38, 52, 255 }, light = { 255, 255, 255, 255 };
    float       worstDark = contrastRatio( dark, main ), worstLight = contrastRatio( light, main );
    for ( const Color &g : grounds )
    {
        worstDark = std::min( worstDark, contrastRatio( dark, g ) );
        worstLight = std::min( worstLight, contrastRatio( light, g ) );
    }
    halo = worstDark >= worstLight ? dark : light;
    return true;
}

void ballLooksInit()
{
    if ( g_built ) return;
    for ( int l = 0; l < LookCount; ++l ) g_meshes[l] = buildBall( l );
    g_built = true;
}

void ballLooksRelease()
{
    if ( !g_built ) return;
    for ( Mesh &m : g_meshes )
        if ( m.vertexCount > 0 ) UnloadMesh( m ), m = {};
    g_built = false;
}

void ballDraw( Renderer &r, int look, Vector3 at, float scale, const Matrix &spin )
{
    if ( !g_built ) ballLooksInit();
    const Matrix m = MatrixMultiply( MatrixMultiply( MatrixScale( scale, scale, scale ), spin ), MatrixTranslate( at.x, at.y, at.z ) );
    r.draw( g_meshes[std::clamp( look, 0, LookCount - 1 )], look == static_cast<int>( BallLookE::GLOW ) ? LitModeE::UNLIT : LitModeE::PLAIN, m, WHITE );
}

void ballDrawRim( Renderer &r, Vector3 at, float scale, Color rim )
{
    if ( !g_built ) ballLooksInit();
    // the back faces of a slightly larger shell, flat in the rim's colour: a ring round the ball's outline (as the
    // critters' outlines are made)
    const float  k = scale * 1.24f;
    const Matrix m = MatrixMultiply( MatrixScale( k, k, k ), MatrixTranslate( at.x, at.y, at.z ) );
    rlDrawRenderBatchActive();
    rlSetCullFace( RL_CULL_FACE_FRONT );
    r.draw( g_meshes[0], LitModeE::UNLIT, m, { rim.r, rim.g, rim.b, 255 } );
    rlDrawRenderBatchActive();
    rlSetCullFace( RL_CULL_FACE_BACK );
}

Matrix ballRoll( Vector3 at )
{
    static Vector3    last = at;
    static Quaternion q = QuaternionIdentity();
    const Vector3     d = { at.x - last.x, 0.0f, at.z - last.z };
    const float       len = std::hypot( d.x, d.z );
    last = at;
    if ( len > 1e-5f && len < 3.0f )
    {
        // rolling without slipping about the axis across the way it goes (in the air it turns no faster than a
        // brisk roll, so the pattern stays a pattern)
        const Vector3 axis = { d.z / len, 0.0f, -d.x / len };
        const float   angle = std::min( len / BallRadius, 0.45f );
        q = QuaternionNormalize( QuaternionMultiply( QuaternionFromAxisAngle( axis, angle ), q ) );
    }
    return QuaternionToMatrix( q );
}

bool ballTrailRibbon( int trail, Color &color, float &width, float &grow )
{
    switch ( static_cast<BallTrailE>( trail ) )
    {
    case BallTrailE::NONE: return false;
    case BallTrailE::GOLDEN: color = { 255, 204, 72, 235 }, width = 0.09f, grow = 0.007f; return true;
    case BallTrailE::BLOSSOM: color = { 255, 214, 228, 110 }, width = 0.04f, grow = 0.003f; return true;
    case BallTrailE::LEAVES: color = { 236, 196, 110, 100 }, width = 0.04f, grow = 0.003f; return true;
    case BallTrailE::STARS: color = { 255, 244, 190, 110 }, width = 0.04f, grow = 0.003f; return true;
    case BallTrailE::BUBBLES: color = { 214, 236, 255, 100 }, width = 0.04f, grow = 0.003f; return true;
    default: color = { 255, 255, 255, 170 }, width = 0.05f, grow = 0.004f; return true;
    }
}

namespace
{

/**
 * @brief The particle trails: petals, leaves, stars or bubbles left along the ball's path in flight, each drifting
 *        its own way (petals float, leaves flutter down, stars twinkle where they were left, bubbles rise and wobble).
 */
class BallTrailLayer : public DecorLayer
{
public:
    void loadHole( const Terrain &terrain ) override
    {
        m_terrain = &terrain;
        m_bits.clear();
        m_have = false;
    }

    void unloadHole() override
    {
        m_terrain = nullptr;
        m_bits.clear();
    }

    void update( float dt, const DecorContextS &ctx ) override
    {
        m_time = ctx.m_time;
        if ( !m_terrain || !ctx.m_ball || !ctx.m_settings ) return;
        const JoyPlayS &play = joysPlay();
        const int       trail = ballTrailOf( *ctx.m_settings, play.m_player );
        const bool      flying = ctx.m_ball->m_phase == BallPhaseE::FLIGHT && !ctx.m_ball->m_landed && !play.m_putt && play.m_busy;
        const Vector3   b = ctx.m_ball->m_pos;
        if ( flying && m_have && trail >= static_cast<int>( BallTrailE::BLOSSOM ) && trail <= static_cast<int>( BallTrailE::BUBBLES ) )
        {
            const float step = Vector3Distance( b, m_last );
            m_carry += step < 20.0f ? step : 0.0f;
            const float every = trail == static_cast<int>( BallTrailE::BUBBLES ) ? 0.9f : 0.55f;
            while ( m_carry > every && m_bits.size() < 500 )
            {
                m_carry -= every;
                const float   u = m_carry / std::max( step, 1e-3f );
                const Vector3 p = Vector3Lerp( b, m_last, clampf( u, 0.0f, 1.0f ) );
                if ( Vector3Distance( p, ctx.m_camera ) < 3.0f ) continue;   // never a blizzard in front of the lens
                spawn( trail, p );
            }
        }
        else
            m_carry = 0.0f;
        m_last = b;
        m_have = true;
        for ( BitS &q : m_bits )
        {
            q.m_age += dt;
            const float sw = std::sin( q.m_age * 2.4f + q.m_phase );
            switch ( static_cast<BallTrailE>( q.m_kind ) )
            {
            case BallTrailE::BLOSSOM: q.m_pos = q.m_pos + Vector3{ sw * 0.35f, -0.35f + std::fabs( sw ) * 0.2f, std::cos( q.m_age * 1.7f + q.m_phase ) * 0.25f } * dt; break;
            case BallTrailE::LEAVES: q.m_pos = q.m_pos + Vector3{ sw * 0.6f, -0.75f + std::fabs( sw ) * 0.35f, std::cos( q.m_age * 2.0f + q.m_phase ) * 0.3f } * dt; break;
            case BallTrailE::BUBBLES: q.m_pos = q.m_pos + Vector3{ sw * 0.12f, 0.32f, std::cos( q.m_age * 1.9f + q.m_phase ) * 0.12f } * dt; break;
            default: break;   // the stars stay where they were left
            }
            const float g = m_terrain->heightAt( q.m_pos.x, q.m_pos.z ) + 0.03f;
            if ( q.m_pos.y < g ) q.m_pos.y = g, q.m_life = std::min( q.m_life, q.m_age + 0.8f );
        }
        std::erase_if( m_bits, []( const BitS &q ) { return q.m_age > q.m_life; } );
    }

    void draw( Renderer &r ) const override
    {
        if ( r.inShadowPass() || r.inReflection() || m_bits.empty() ) return;
        m_pts.clear();
        m_cols.clear();
        m_rads.clear();
        for ( const BitS &q : m_bits )
        {
            const float f = q.m_age / q.m_life;
            const float fade = clampf( ( 1.0f - f ) * 3.0f, 0.0f, 1.0f ) * clampf( q.m_age * 10.0f, 0.0f, 1.0f );
            const float d = Vector3Distance( r.cameraPosition(), q.m_pos );
            const float grow = 1.0f + d * 0.035f;   // far off they still read along the ball's path
            Color       c = q.m_color;
            if ( q.m_kind == static_cast<int>( BallTrailE::STARS ) )
            {
                // a twinkle: a bright little core that swells and dims, in a faint glow
                const float tw = 0.55f + 0.45f * std::sin( m_time * 9.0f + q.m_phase * 5.0f );
                m_pts.push_back( q.m_pos ), m_cols.push_back( { c.r, c.g, c.b, static_cast<unsigned char>( 70.0f * fade ) } ), m_rads.push_back( q.m_size * 2.6f * grow );
                c.a = static_cast<unsigned char>( c.a * fade * tw );
                m_pts.push_back( q.m_pos ), m_cols.push_back( c ), m_rads.push_back( q.m_size * ( 0.7f + 0.5f * tw ) * grow );
                continue;
            }
            if ( q.m_kind == static_cast<int>( BallTrailE::BUBBLES ) )
            {
                // a bubble: a faint pale disc with a bright highlight up on one side
                m_pts.push_back( q.m_pos ), m_cols.push_back( { c.r, c.g, c.b, static_cast<unsigned char>( c.a * fade ) } ), m_rads.push_back( q.m_size * grow );
                const Vector3 hi = q.m_pos + Vector3{ -0.3f, 0.35f, 0.0f } * ( q.m_size * grow );
                m_pts.push_back( hi ), m_cols.push_back( { 255, 255, 255, static_cast<unsigned char>( 230.0f * fade ) } ), m_rads.push_back( q.m_size * 0.3f * grow );
                continue;
            }
            c.a = static_cast<unsigned char>( c.a * fade );
            m_pts.push_back( q.m_pos ), m_cols.push_back( c ), m_rads.push_back( q.m_size * grow );
        }
        if ( !m_pts.empty() ) r.drawSoftDots( m_pts.data(), m_cols.data(), m_rads.data(), static_cast<int>( m_pts.size() ) );
    }

private:
    struct BitS
    {
        Vector3 m_pos{};
        float   m_age = 0.0f;
        float   m_life = 1.5f;
        float   m_size = 0.05f;
        float   m_phase = 0.0f;
        Color   m_color = WHITE;
        int     m_kind = 0;
    };

    void spawn( int trail, Vector3 p )
    {
        BitS q;
        q.m_kind = trail;
        q.m_phase = m_rng.range( 0.0f, 6.28f );
        q.m_pos = p + Vector3{ m_rng.range( -0.15f, 0.15f ), m_rng.range( -0.1f, 0.1f ), m_rng.range( -0.15f, 0.15f ) };
        const float u = m_rng.uniform();
        switch ( static_cast<BallTrailE>( trail ) )
        {
        case BallTrailE::BLOSSOM:
            q.m_color = u < 0.5f ? Color{ 255, 250, 252, 240 } : u < 0.85f ? Color{ 255, 196, 216, 240 } : Color{ 246, 150, 186, 240 };
            q.m_size = 0.045f, q.m_life = m_rng.range( 1.6f, 2.4f );
            break;
        case BallTrailE::LEAVES:
            q.m_color = u < 0.3f ? Color{ 236, 170, 50, 240 } : u < 0.55f ? Color{ 214, 96, 40, 240 } : u < 0.8f ? Color{ 150, 180, 70, 240 } : Color{ 186, 60, 40, 240 };
            q.m_size = 0.05f, q.m_life = m_rng.range( 1.6f, 2.4f );
            break;
        case BallTrailE::STARS:
            q.m_color = u < 0.6f ? Color{ 255, 246, 190, 255 } : Color{ 255, 255, 255, 255 };
            q.m_size = 0.04f, q.m_life = m_rng.range( 1.0f, 1.5f );
            break;
        default:
            q.m_color = u < 0.5f ? Color{ 200, 230, 255, 90 } : Color{ 236, 214, 255, 90 };
            q.m_size = m_rng.range( 0.06f, 0.11f ), q.m_life = m_rng.range( 1.8f, 2.6f );
            break;
        }
        m_bits.push_back( q );
    }

    const Terrain               *m_terrain = nullptr;
    std::vector<BitS>            m_bits;
    mutable std::vector<Vector3> m_pts;
    mutable std::vector<Color>   m_cols;
    mutable std::vector<float>   m_rads;
    Rng                          m_rng{ 1717 };
    Vector3                      m_last{};
    bool                         m_have = false;
    float                        m_carry = 0.0f;
    float                        m_time = 0.0f;
};

const DecorRegistrarS g_ballTrails( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<BallTrailLayer>(); } );

}   // namespace

}   // namespace evergreen
