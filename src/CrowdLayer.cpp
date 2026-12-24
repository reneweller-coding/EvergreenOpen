/**
 * @file CrowdLayer.cpp
 * @brief The spectators on the screen: a decoration layer (Decor.h) that dresses the hole's people (Crowd.h,
 *        CrowdWear.h), lets them follow the game (CrowdActing.h) and draws them many at once (CrowdMesh.h,
 *        CrowdShaders.h). Whoever would stand between the camera and the ball, the golfer or the cup is left out of the
 *        picture. Costs nothing on a hole without spectators.
 * @author Rene Weller
 */
#include "Characters.h"
#include "Crowd.h"
#include "CrowdActing.h"
#include "CrowdMesh.h"
#include "CrowdShaders.h"
#include "CrowdWear.h"
#include "Critters.h"
#include "Decor.h"
#include "FigureShaders.h"
#include "MathUtil.h"
#include "Rivals.h"
#include "Season.h"
#include "Shaders.h"
#include "Weather.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace evergreen
{

namespace
{

constexpr float FarLine = 26.0f;        ///< farther than this from the camera: no outline
constexpr float FarSmall = 42.0f;       ///< ... no glasses, no beard's own mesh
constexpr float PersonalSpace = 2.4f;   ///< nearer than this to the camera nobody is drawn
constexpr int   PieceCount = static_cast<int>( CrowdPieceE::COUNT );

// The programs and the pieces: made once, kept for the program's life (like the critters').
Shader          g_shader{}, g_depth{};
Mesh            g_piece[PieceCount] = {};
bool            g_tried = false;
const Renderer *g_for = nullptr;
int             g_locOutline = -1, g_locNeck = -1, g_locTime = -1, g_locPart = -1, g_locNeckD = -1, g_locTimeD = -1;

/** @brief Compiles the crowd's programs. */
void makeShaders()
{
    if ( g_tried ) return;
    g_tried = true;
    const std::string vs = shaderSource( defaultGlsl(), CrowdVs ),
                      fs = shaderSource( defaultGlsl(), crowdFragment( FigureFs ).c_str() ),
                      ds = shaderSource( defaultGlsl(), CrowdDepthFs );
    auto              make = []( const std::string &v, const std::string &f )
    {
        Shader s = LoadShaderFromMemory( v.c_str(), f.c_str() );
        if ( s.id == 0 || s.id == rlGetShaderIdDefault() ) return Shader{};
        s.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib( s, "instanceTransform" );
        return s;
    };
    g_shader = make( vs, fs );
    g_depth = make( vs, ds );
    if ( g_shader.id > 0 )
        g_locOutline = GetShaderLocation( g_shader, "outline" ), g_locNeck = GetShaderLocation( g_shader, "neckAt" ),
        g_locTime = GetShaderLocation( g_shader, "crowdTime" ), g_locPart = GetShaderLocation( g_shader, "part" );
    if ( g_depth.id > 0 )
        g_locNeckD = GetShaderLocation( g_depth, "neckAt" ), g_locTimeD = GetShaderLocation( g_depth, "crowdTime" );
}

/** @brief The instances' buffers: a few in turn, so none is written while the GPU still reads it. */
struct RingS
{
    std::array<unsigned, 6> m_id{};       ///< the buffers
    std::array<size_t, 6>   m_room{};     ///< ... for so many instances
    size_t                  m_next = 0;   ///< the one to write next
};

RingS g_ring;   ///< the buffers (kept like the programs)

/** @brief Draws many pieces out of one buffer: one program, one palette, one set of uniforms for all calls. */
struct InstancesS
{
    /**
     * @brief Fills the next buffer and sets everything up.
     * @param[in] shader   the program
     * @param[in] all      the instances of every call
     * @param[in] palette  the figures' colours
     */
    InstancesS( const Shader &shader, const std::vector<float16> &all, const Texture2D &palette )
        : m_loc( static_cast<unsigned>( shader.locs[SHADER_LOC_MATRIX_MODEL] ) )
    {
        const size_t k = g_ring.m_next;
        g_ring.m_next = ( k + 1 ) % g_ring.m_id.size();
        if ( g_ring.m_room[k] < all.size() )
        {
            if ( g_ring.m_id[k] > 0 ) rlUnloadVertexBuffer( g_ring.m_id[k] );
            g_ring.m_room[k] = std::max<size_t>( 512, all.size() + all.size() / 2 );
            g_ring.m_id[k] =
                rlLoadVertexBuffer( nullptr, static_cast<int>( g_ring.m_room[k] * sizeof( float16 ) ), true );
        }
        m_buffer = g_ring.m_id[k];
        rlUpdateVertexBuffer( m_buffer, all.data(), static_cast<int>( all.size() * sizeof( float16 ) ), 0 );
        rlEnableShader( shader.id );
        rlSetUniformMatrix( shader.locs[SHADER_LOC_MATRIX_VIEW], rlGetMatrixModelview() );
        rlSetUniformMatrix( shader.locs[SHADER_LOC_MATRIX_PROJECTION], rlGetMatrixProjection() );
        const float white[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        if ( shader.locs[SHADER_LOC_COLOR_DIFFUSE] != -1 )
            rlSetUniform( shader.locs[SHADER_LOC_COLOR_DIFFUSE], white, SHADER_UNIFORM_VEC4, 1 );
        const int slot = 0;
        rlActiveTextureSlot( slot );
        rlEnableTexture( palette.id );
        rlSetUniform( shader.locs[SHADER_LOC_MAP_DIFFUSE], &slot, SHADER_UNIFORM_INT, 1 );
    }

    ~InstancesS()
    {
        rlDisableVertexArray();
        rlDisableVertexBuffer();
        rlDisableVertexBufferElement();
        rlActiveTextureSlot( 0 );
        rlDisableTexture();
        rlDisableShader();
    }

    InstancesS( const InstancesS & ) = delete;
    InstancesS &operator=( const InstancesS & ) = delete;

    /**
     * @brief A mesh, several times.
     * @param[in] mesh   the mesh (with its vertex array)
     * @param[in] first  its first instance in the buffer
     * @param[in] count  how many
     */
    void draw( const Mesh &mesh, int first, int count ) const
    {
        if ( mesh.vertexCount == 0 || !rlEnableVertexArray( mesh.vaoId ) ) return;
        rlEnableVertexBuffer( m_buffer );
        for ( unsigned i = 0; i < 4; ++i )
        {
            rlEnableVertexAttribute( m_loc + i );
            rlSetVertexAttribute( m_loc + i, 4, RL_FLOAT, false, static_cast<int>( sizeof( float16 ) ),
                                  first * static_cast<int>( sizeof( float16 ) ) + static_cast<int>( i * 16 ) );
            rlSetVertexAttributeDivisor( m_loc + i, 1 );
        }
        if ( mesh.indices )
            rlDrawVertexArrayElementsInstanced( 0, mesh.triangleCount * 3, nullptr, count );
        else
            rlDrawVertexArrayInstanced( 0, mesh.vertexCount, count );
    }

    unsigned m_loc = 0;      ///< the instance attribute's first place
    unsigned m_buffer = 0;   ///< the instances
};

/** @return a piece's mesh, built when it is first worn */
const Mesh &piece( int i )
{
    if ( g_piece[i].vertexCount == 0 ) g_piece[i] = crowdPiece( i, true );
    return g_piece[i];
}

/** @return two numbers 0..1 in one float, 12 bits each */
float two( float a, float b )
{
    return std::floor( clampf( a, 0.0f, 1.0f ) * 4095.0f + 0.5f ) * 4096.0f +
           std::floor( clampf( b, 0.0f, 1.0f ) * 4095.0f + 0.5f );
}

/** @return four numbers 0..1 in one float, 6 bits each */
float four( float a, float b, float c, float d )
{
    auto q = []( float v ) { return std::floor( clampf( v, 0.0f, 1.0f ) * 63.0f + 0.5f ); };
    return ( ( q( a ) * 64.0f + q( b ) ) * 64.0f + q( c ) ) * 64.0f + q( d );
}

/**
 * @brief A pose as the 16 numbers of an instance (CrowdShaders.h).
 * @param[in] at    the feet
 * @param[in] yaw   the body's heading
 * @param[in] size  its size
 * @param[in] head  the head's size
 * @param[in] row   the palette's row
 * @param[in] gone  how far it is left out of the picture 0..1
 * @param[in] q     the pose
 * @return the instance
 */
float16 packCrowd( Vector3 at, float yaw, float size, float head, int row, float gone, const CrowdPoseS &q )
{
    float16 m;
    m.v[0] = at.x, m.v[1] = at.y + q.m_up * size, m.v[2] = at.z, m.v[3] = yaw + q.m_turn;
    m.v[4] = size, m.v[5] = static_cast<float>( row ) + clampf( gone, 0.0f, 1.0f ) * 0.96f;
    m.v[6] = two( q.m_lean.x / 1.2f + 0.5f, q.m_lean.y / 1.2f + 0.5f );
    m.v[7] = two( q.m_headYaw / 4.0f + 0.5f, q.m_headPitch / 4.0f + 0.5f );
    m.v[8] = two( q.m_headRoll / 1.6f + 0.5f, head - 0.5f );
    m.v[9] = two( ( q.m_hand[0].x + 0.8f ) / 1.6f, q.m_hand[0].y / 1.6f );
    m.v[10] = two( ( q.m_hand[0].z + 0.6f ) / 1.6f, ( q.m_hand[1].z + 0.6f ) / 1.6f );
    m.v[11] = two( ( q.m_hand[1].x + 0.8f ) / 1.6f, q.m_hand[1].y / 1.6f );
    m.v[12] = four( q.m_eyes / 1.25f, q.m_eyeShape * 0.5f, q.m_smile * 0.5f + 0.5f, q.m_mouth );
    m.v[13] = four( q.m_brows * 0.5f + 0.5f, q.m_worry * 0.5f + 0.5f, q.m_round, q.m_blush );
    m.v[14] = two( q.m_prop.x / 4.0f + 0.5f, q.m_prop.y / 4.0f + 0.5f );
    m.v[15] = two( q.m_look.x * 0.5f + 0.5f, q.m_look.y * 0.5f + 0.5f );
    return m;
}

/** @brief The spectators. */
class CrowdLayer : public DecorLayer
{
public:
    void loadHole( const Terrain &terrain ) override;
    void unloadHole() override;
    void update( float dt, const DecorContextS &ctx ) override;
    void onEvent( const DecorEventS &e ) override;
    void draw( Renderer &r ) const override;
    bool cameraShot( Vector3 &pos, Vector3 &target ) const override;

private:
    /** @brief One of them. */
    struct PersonS
    {
        CrowdPersonS     m_who;           ///< the place, the size
        CrowdActor       m_actor;         ///< what they do
        CrowdWearS       m_wear;          ///< what they wear
        float            m_gone = 0.0f;   ///< left out of the picture 0..1
        int              m_row = 0;       ///< the palette's row
        std::vector<int> m_pieces;        ///< the meshes: the big ones first, then the small (from m_small on)
        size_t           m_small = 0;     ///< see m_pieces
        bool             m_dog = false;   ///< a dog
    };

    /** @brief A stand's rope or blanket. */
    struct ThingS
    {
        Mesh    m_mesh{};          ///< the mesh
        Vector3 m_at{};            ///< its middle
        float   m_reach = 1.0f;    ///< half its width
        float   m_height = 0.5f;   ///< its height
        float   m_gone = 0.0f;     ///< left out of the picture
        int     m_row = 0;         ///< the palette's row
    };

    CrowdPlanS           m_plan;              ///< who stands where
    std::vector<PersonS> m_people;            ///< everybody, the dogs too
    std::vector<ThingS>  m_things;            ///< ropes, blankets
    CrowdDayS            m_day;               ///< what they are dressed for
    Texture2D            m_palette{};         ///< a row a person: colours and the face's numbers
    Vector3              m_pin{};             ///< the pin
    float                m_time = 0.0f;       ///< seconds
    float                m_dayClock = 0.0f;   ///< seconds until the day is looked at again
    Vector3              m_from{};            ///< the last shot's start
    Vector3              m_ball{};            ///< the ball
    Vector3              m_eye{};             ///< the camera
    bool                 m_putt = false;      ///< the shot is a putt
    float                m_nearest = 1e9f;    ///< a rolling ball's least distance to the cup
    bool                 m_heard = false;     ///< the sound knows where they stand (Audio::setGallery())
    bool                 m_gasped = false;    ///< ... they saw it go by
    mutable std::array<std::vector<float16>, static_cast<size_t>( PieceCount )>
        m_lists;   ///< scratch: a piece's instances
    mutable std::array<int, static_cast<size_t>( PieceCount )>
                                 m_lined{};          ///< ... how many of them get an outline (the first ones)
    mutable std::vector<float16> m_flat;             ///< ... all of them, one after the other
    mutable std::vector<float16> m_thingList;        ///< the ropes and blankets, the near ones first
    mutable std::vector<size_t>  m_thingOf;          ///< ... which (index into m_things)
    mutable size_t               m_thingLined = 0;   ///< ... how many of them get an outline

    void dress();
    void listen( const DecorContextS &ctx );
    void cueAll( CrowdCueE cue, float strength, float share = 1.0f );
    void drawLists( bool shadow ) const;
};

void CrowdLayer::unloadHole()
{
    for ( ThingS &t : m_things )
        if ( t.m_mesh.vertexCount > 0 ) UnloadMesh( t.m_mesh );
    m_things.clear();
    m_people.clear();
    m_plan = CrowdPlanS{};
    if ( m_palette.id > 0 ) UnloadTexture( m_palette );
    m_palette = Texture2D{};
}

void CrowdLayer::loadHole( const Terrain &terrain )
{
    unloadHole();
    const int   level = crowdLevelLoaded();
    const float share = renderProfile().m_crowd;
    if ( level <= CROWD_NONE || share <= 0.0f || !renderProfile().m_meshes ) return;
    std::vector<ObstacleS> others;
    for ( const ObstacleS &o : terrain.obstacles() )
        if ( o.m_kind != ObstacleKindE::CROWD ) others.push_back( o );
    m_plan = crowdPlan( terrain, level, others );
    m_pin = terrain.pin();
    m_day = crowdDay();
    crowdFlagsNow( m_day.m_flag, m_day.m_flag2 );
    m_dayClock = 1.0f;
    for ( const CrowdPersonS &p : m_plan.m_people )
    {
        // Phones: the front ones of every stand stay.
        int inStand = 0;
        for ( const CrowdPersonS &q : m_plan.m_people ) inStand += q.m_stand == p.m_stand ? 1 : 0;
        if ( share < 1.0f &&
             p.m_rank >= std::max( 2, static_cast<int>( std::lround( share * static_cast<float>( inStand ) ) ) ) )
            continue;
        PersonS q;
        q.m_who = p;
        m_people.push_back( q );
    }
    for ( const CrowdStandS &s : m_plan.m_stands )
    {
        if ( s.m_dog )
        {
            PersonS q;
            q.m_dog = true;
            q.m_who.m_at = s.m_dogAt, q.m_who.m_yaw = s.m_dogYaw, q.m_who.m_size = 1.12f;
            q.m_who.m_seed = static_cast<unsigned>( std::fabs( s.m_dogAt.x * 37.0f + s.m_dogAt.z * 11.0f ) * 16.0f );
            m_people.push_back( q );
        }
        ThingS t;
        t.m_mesh = crowdStandMesh( s, [&terrain]( float x, float z ) { return terrain.heightAt( x, z ); }, true );
        t.m_at = s.m_at, t.m_reach = s.m_halfX, t.m_height = s.m_picnic ? 0.35f : 0.5f;
        if ( t.m_mesh.vertexCount > 0 ) m_things.push_back( t );
    }
    int row = 0;
    for ( PersonS &p : m_people ) p.m_row = row++;
    for ( ThingS &t : m_things ) t.m_row = row++;
    dress();
    for ( PersonS &p : m_people ) p.m_actor.start( p.m_who, p.m_wear.m_prop, p.m_wear.m_smile );
    m_nearest = 1e9f, m_gasped = false;
}

void CrowdLayer::dress()
{
    const int rows = static_cast<int>( m_people.size() + m_things.size() );
    if ( rows == 0 ) return;
    std::vector<Color> pixels( static_cast<size_t>( rows * ROLE_COUNT ), WHITE );
    const int          rival = crowdRival();
    CharacterS         rivalLook;
    if ( rival >= 0 ) rivalLook = rivalCharacter( rival );
    for ( PersonS &p : m_people )
    {
        p.m_wear = p.m_dog ? crowdDogWear( p.m_who.m_seed )
                           : crowdWear( p.m_who, m_day, p.m_who.m_rival && rival >= 0 ? &rivalLook : nullptr );
        std::copy( std::begin( p.m_wear.m_colors ), std::end( p.m_wear.m_colors ),
                   pixels.begin() + p.m_row * ROLE_COUNT );
        p.m_actor.carry( p.m_wear.m_prop, p.m_wear.m_smile );
        p.m_pieces.clear();
        auto add = [&p]( CrowdPieceE first, int variant = 0 )
        { p.m_pieces.push_back( static_cast<int>( first ) + variant ); };
        if ( p.m_dog )
        {
            add( CrowdPieceE::DOG ), add( CrowdPieceE::DOG_HEAD ), add( CrowdPieceE::DOG_TAIL );
            p.m_small = p.m_pieces.size();
            continue;
        }
        const CrowdWearS &w = p.m_wear;
        add( CrowdPieceE::TORSO ), add( CrowdPieceE::LEGS, static_cast<int>( w.m_legs ) );
        add( w.m_sleeves ? CrowdPieceE::ARMS_LONG : CrowdPieceE::ARMS_SHORT );
        add( CrowdPieceE::HEAD ), add( CrowdPieceE::HAIR, static_cast<int>( w.m_hair ) );
        if ( w.m_hat != CrowdHatE::NONE ) add( CrowdPieceE::HAT, static_cast<int>( w.m_hat ) - 1 );
        if ( w.m_prop != CrowdPropE::NONE ) add( CrowdPieceE::PROP, static_cast<int>( w.m_prop ) - 1 );
        if ( w.m_scarf ) add( CrowdPieceE::SCARF );
        p.m_small = p.m_pieces.size();
        if ( w.m_beard ) add( CrowdPieceE::BEARD );
        if ( w.m_glasses ) add( CrowdPieceE::GLASSES );
    }
    if ( m_day.m_dark )
        // A lantern lights the neighbours too.
        for ( const PersonS &p : m_people )
            for ( const PersonS &o : m_people )
            {
                Color &data = pixels[static_cast<size_t>( p.m_row * ROLE_COUNT + ROLE_DATA2 )];
                if ( data.a == 255 && o.m_wear.m_colors[ROLE_DATA2].a == 1 &&
                     Vector3Distance( p.m_who.m_at, o.m_who.m_at ) < 1.7f )
                    data.a = 2;
            }
    static const Color Ropes[][2] = { { { 208, 74, 66, 255 }, { 250, 246, 236, 255 } },
                                      { { 72, 132, 122, 255 }, { 250, 246, 236, 255 } },
                                      { { 226, 160, 60, 255 }, { 250, 246, 236, 255 } } };
    for ( const ThingS &t : m_things )
    {
        Color       *c = &pixels[static_cast<size_t>( t.m_row * ROLE_COUNT )];
        const Color *rope = Ropes[static_cast<size_t>( std::fabs( m_pin.x + m_pin.z ) ) % 3u];
        c[ROLE_LEGS] = { 166, 118, 76, 255 }, c[ROLE_ACC] = rope[0], c[ROLE_TOP2] = rope[1],
        c[ROLE_TOP] = { 222, 92, 84, 255 };
        c[ROLE_HAIR] = { 202, 152, 92, 255 }, c[ROLE_HAT] = { 252, 238, 214, 255 },
        c[ROLE_HAT2] = { 84, 146, 170, 255 };
        if ( t.m_height < 0.4f ) c[ROLE_ACC] = { 220, 58, 70, 255 };   // the cake's cherries
        if ( m_day.m_season == static_cast<int>( SeasonE::WINTER ) && t.m_height > 0.4f )
            c[ROLE_TOP2] = { 250, 252, 255, 255 };
    }
    if ( m_palette.id == 0 )
    {
        Image im{ pixels.data(), ROLE_COUNT, rows, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        m_palette = LoadTextureFromImage( im );
        SetTextureFilter( m_palette, TEXTURE_FILTER_POINT );
        SetTextureWrap( m_palette, TEXTURE_WRAP_CLAMP );
    }
    else
        UpdateTexture( m_palette, pixels.data() );
}

void CrowdLayer::cueAll( CrowdCueE cue, float strength, float share )
{
    for ( PersonS &p : m_people )
    {
        if ( static_cast<float>( ( p.m_who.m_seed >> 7 ) % 16u ) >= share * 16.0f ) continue;
        // Whoever stands far away joins in a little later and quieter.
        const float d = Vector3Distance( p.m_who.m_at, m_ball );
        p.m_actor.cue( cue, strength * clampf( 1.15f - d / 260.0f, 0.4f, 1.0f ), std::min( d * 0.004f, 0.4f ) );
    }
}

void CrowdLayer::onEvent( const DecorEventS &e )
{
    if ( m_people.empty() ) return;
    const Vector2 pin = { m_pin.x, m_pin.z };
    const float   d = Vector2Distance( { e.m_pos.x, e.m_pos.z }, pin ),
                  from = Vector2Distance( { m_from.x, m_from.z }, pin );
    switch ( e.m_kind )
    {
    case DecorEventE::HOLE_START:
        for ( PersonS &p : m_people )
            if ( Vector3Distance( p.m_who.m_at, e.m_pos ) < 40.0f )
                p.m_actor.cue( ( p.m_who.m_seed & 1u ) ? CrowdCueE::WAVE : CrowdCueE::CLAP, 0.5f, 0.6f );
        m_from = e.m_pos;
        break;
    case DecorEventE::SHOT_STRUCK:
        m_from = e.m_pos;
        m_nearest = 1e9f, m_gasped = false;
        break;
    case DecorEventE::BALL_LANDED:
        if ( from > 25.0f && d < 7.0f ) cueAll( CrowdCueE::CLAP, 0.55f, 0.7f );
        break;
    case DecorEventE::BALL_REST:
        if ( from > 14.0f )
        {
            if ( d < 2.2f )
                cueAll( CrowdCueE::CHEER, 0.7f );
            else if ( d < 6.0f )
                cueAll( CrowdCueE::CLAP, 0.9f );
            else if ( d < 16.0f )
                cueAll( CrowdCueE::CLAP, 0.55f, 0.85f );
            else if ( from - d > 90.0f )
                cueAll( CrowdCueE::CLAP, 0.5f, 0.6f );
        }
        else if ( m_putt && !m_gasped )
            cueAll( d < 0.7f ? CrowdCueE::SIGH : CrowdCueE::CLAP, d < 0.7f ? 0.4f : 0.25f, d < 0.7f ? 0.8f : 0.5f );
        break;
    case DecorEventE::SPLASH: cueAll( CrowdCueE::GASP, 0.8f ); break;
    case DecorEventE::HOLED:
    {
        const int over = e.m_strokes - e.m_par;
        // Kindly, however many it took.
        if ( over < 0 || e.m_strokes == 1 )
            cueAll( CrowdCueE::CHEER, 1.0f );
        else
            cueAll( CrowdCueE::CLAP, over == 0 ? 1.0f : 0.7f );
        break;
    }
    case DecorEventE::BUMP:
        for ( PersonS &p : m_people )
            if ( const float near = Vector3Distance( p.m_who.m_at, e.m_pos ); near < 3.0f )
                p.m_actor.cue( CrowdCueE::DUCK, 1.0f, near * 0.05f - 0.1f );
        break;
    }
}

void CrowdLayer::listen( const DecorContextS &ctx )
{
    if ( !ctx.m_audio || ( m_people.empty() && !m_heard ) ) return;
    m_heard = !m_people.empty();
    float pan = 0.0f, nearness = 0.0f, sum = 0.0f, nearest = 1e9f;
    // The nearer a stand, the more of the applause is its.
    const Vector3 ahead =
        Vector3Normalize( { ctx.m_cameraTarget.x - ctx.m_camera.x, 0.0f, ctx.m_cameraTarget.z - ctx.m_camera.z } );
    for ( const PersonS &p : m_people )
    {
        if ( p.m_dog ) continue;
        const float dx = p.m_who.m_at.x - ctx.m_camera.x, dz = p.m_who.m_at.z - ctx.m_camera.z;
        const float d = std::max( std::hypot( dx, dz ), 1.0f ), w = 1.0f / ( d * d );
        pan += w * ( -ahead.z * dx + ahead.x * dz ) / d;   // to the right of the view
        sum += w, nearest = std::min( nearest, d );
    }
    if ( sum > 0.0f ) pan /= sum, nearness = clampf( 1.12f - nearest / 150.0f, 0.02f, 1.0f );
    ctx.m_audio->setGallery( pan, nearness );
}

void CrowdLayer::update( float dt, const DecorContextS &ctx )
{
    listen( ctx );
    if ( m_people.empty() ) return;
    m_time = ctx.m_time;
    const Vector3 lastEye = m_eye;
    m_eye = ctx.m_camera;
    const CompanionFrameS &f = ctx.m_companion;
    m_putt = f.m_putt;
    if ( ctx.m_ball ) m_ball = ctx.m_ball->m_pos;
    if ( ( m_dayClock -= dt ) <= 0.0f )
    {
        // The dusk falls, the weather is another one: other things in the hands.
        m_dayClock = 1.0f;
        CrowdDayS day = crowdDay();
        crowdFlagsNow( day.m_flag, day.m_flag2 );
        if ( !( day == m_day ) ) m_day = day, dress();
    }
    CrowdSceneS s;
    s.m_ball = m_ball, s.m_golfer = ctx.m_golfer, s.m_pin = m_pin, s.m_time = m_time;
    s.m_hush = f.m_phase == CompanionPhaseE::SWING;
    s.m_flying = f.m_phase == CompanionPhaseE::FLIGHT && ctx.m_ball && ctx.m_ball->m_phase != BallPhaseE::HOLED;
    s.m_done = f.m_phase == CompanionPhaseE::HOLE_DONE;
    if ( s.m_flying && ctx.m_ball->m_phase == BallPhaseE::ROLL )
    {
        // Just past the cup: "ooh!"
        const float d = Vector2Distance( { m_ball.x, m_ball.z }, { m_pin.x, m_pin.z } );
        m_nearest = std::min( m_nearest, d );
        if ( !m_gasped && m_nearest < 0.16f && d > m_nearest + 0.12f ) m_gasped = true, cueAll( CrowdCueE::GASP, 0.7f );
    }
    const std::string &shot = critterCloseupKind();
    const bool         close = shot.rfind( "crowd", 0 ) == 0;
    if ( close )
    {
        // --critter-closeup crowd...: EVERGREEN_CROWD_CUE lets them do something over and over.
        static const char *cueEnv = std::getenv( "EVERGREEN_CROWD_CUE" );
        static float       clock = 1.0f;
        if ( cueEnv && ( clock -= dt ) <= 0.0f )
        {
            const std::string c = cueEnv;
            clock = 5.0f;
            cueAll( c == "cheer"  ? CrowdCueE::CHEER
                    : c == "gasp" ? CrowdCueE::GASP
                    : c == "sigh" ? CrowdCueE::SIGH
                    : c == "duck" ? CrowdCueE::DUCK
                    : c == "wave" ? CrowdCueE::WAVE
                                  : CrowdCueE::CLAP,
                    1.0f );
        }
    }
    const bool    cut = Vector3Distance( lastEye, m_eye ) > 2.5f;   // another camera: no fading, it is as it is
    const Vector3 golfer = { ctx.m_golfer.x, ctx.m_golfer.y + 0.6f, ctx.m_golfer.z };
    const bool    cup = Vector3Distance( m_ball, m_pin ) < 60.0f;
    const bool    photo = critterPhotoOn();   // the picture is the player's own: only nobody's coat before the lens
    auto          hides = [&]( Vector3 at, float height )
    {
        if ( close ) return false;
        if ( photo ) return Vector3Distance( { at.x, at.y + 0.6f, at.z }, m_eye ) < 0.9f;
        if ( Vector2Distance( { at.x, at.z }, { m_eye.x, m_eye.z } ) < PersonalSpace && m_eye.y < at.y + height + 1.0f )
            return true;
        if ( crowdBlocks( at, height, m_eye, m_ball ) || crowdBlocks( at, height, m_eye, golfer ) ) return true;
        return cup && crowdBlocks( at, height, m_eye, m_pin );
    };
    auto fade = [&]( float &gone, bool hide )
    {
        gone = cut || photo ? ( hide ? 1.0f : 0.0f )
                            : clampf( gone + ( hide ? dt : -dt ) / ( hide ? 0.18f : 0.45f ), 0.0f, 1.0f );
    };
    for ( PersonS &p : m_people )
    {
        s.m_dog = p.m_dog;
        p.m_actor.update( dt, s );
        float h = p.m_dog ? 0.45f : crowdHeight( p.m_who );
        if ( p.m_wear.m_prop == CrowdPropE::UMBRELLA || p.m_wear.m_prop == CrowdPropE::FLAG ) h += 0.25f;
        fade( p.m_gone, hides( p.m_who.m_at, h ) );
    }
    for ( ThingS &t : m_things )
    {
        bool               hide = false;
        const CrowdStandS *stand = nullptr;
        for ( const CrowdStandS &c : m_plan.m_stands )
            if ( Vector3Distance( c.m_at, t.m_at ) < 0.01f ) stand = &c;
        if ( stand )
            for ( float u = -1.0f; u < 1.01f && !hide; u += 0.4f )
            {
                const float x = u * stand->m_halfX, z = stand->m_rope ? CrowdRope : 0.0f, c = std::cos( stand->m_yaw ),
                            k = std::sin( stand->m_yaw );
                hide = hides( { stand->m_at.x + x * c + z * k, stand->m_at.y, stand->m_at.z - x * k + z * c },
                              t.m_height );
            }
        fade( t.m_gone, hide );
    }
}

void CrowdLayer::drawLists( bool shadow ) const
{
    // All instances in one buffer, filled once a pass; every call only looks at its own stretch of it. (DrawMeshInstanced
    // makes and frees a buffer and sends every uniform again for each call.)
    m_flat.clear();
    std::array<int, static_cast<size_t>( PieceCount )> first{};
    for ( size_t i = 0; i < m_lists.size(); ++i )
    {
        first[i] = static_cast<int>( m_flat.size() );
        m_flat.insert( m_flat.end(), m_lists[i].begin(), m_lists[i].end() );
    }
    const int thingsAt = static_cast<int>( m_flat.size() );
    m_flat.insert( m_flat.end(), m_thingList.begin(), m_thingList.end() );
    if ( m_flat.empty() ) return;
    rlDrawRenderBatchActive();
    InstancesS call( shadow ? g_depth : g_shader, m_flat, m_palette );

    const int  locNeck = shadow ? g_locNeckD : g_locNeck;
    const auto dogs = static_cast<size_t>( CrowdPieceE::DOG );
    auto       pieces = [&]( bool lined )
    {
        for ( size_t i = 0; i < m_lists.size(); ++i )
        {
            if ( i == 0 || i == dogs )
            {
                const Vector3 neck =
                    i == dogs ? Vector3{ 0.0f, DogNeckY, DogNeckZ } : Vector3{ 0.0f, CrowdNeckY, 0.0f };
                rlSetUniform( locNeck, &neck, SHADER_UNIFORM_VEC3, 1 );
            }
            const int n = lined ? m_lined[i] : static_cast<int>( m_lists[i].size() );
            if ( n > 0 ) call.draw( piece( static_cast<int>( i ) ), first[i], n );
        }
    };
    auto things = [&]( size_t count )
    {
        for ( size_t i = 0; i < count; ++i )
            call.draw( m_things[m_thingOf[i]].m_mesh, thingsAt + static_cast<int>( i ), 1 );
    };
    if ( shadow )
    {
        pieces( false );
        return;
    }
    const float none = 0.0f, line = 0.0065f, thin = 0.0055f;
    rlSetUniform( g_locOutline, &none, SHADER_UNIFORM_FLOAT, 1 );
    pieces( false );
    things( m_thingList.size() );
    // The outline: the backs, pushed out a little.
    rlSetCullFace( RL_CULL_FACE_FRONT );
    rlSetUniform( g_locOutline, &line, SHADER_UNIFORM_FLOAT, 1 );
    pieces( true );
    rlSetUniform( g_locOutline, &thin, SHADER_UNIFORM_FLOAT, 1 );
    things( m_thingLined );
    rlSetCullFace( RL_CULL_FACE_BACK );
    rlSetUniform( g_locOutline, &none, SHADER_UNIFORM_FLOAT, 1 );
}

void CrowdLayer::draw( Renderer &r ) const
{
    if ( m_people.empty() || r.inReflection() ) return;
    makeShaders();
    if ( g_shader.id == 0 || g_depth.id == 0 || m_palette.id == 0 ) return;
    if ( g_for != &r ) r.addLitShader( g_shader ), g_for = &r;
    const bool    shadow = r.inShadowPass();
    const Vector3 eye = m_eye;
    SetShaderValue( shadow ? g_depth : g_shader, shadow ? g_locTimeD : g_locTime, &m_time, SHADER_UNIFORM_FLOAT );
    if ( !shadow )
    {
        const int figure = 0;
        SetShaderValue( g_shader, g_locPart, &figure, SHADER_UNIFORM_INT );
    }
    std::vector<Vector3> glow;
    std::vector<Color>   glowC;
    std::vector<float>   glowR;
    for ( auto &l : m_lists ) l.clear();
    m_lined.fill( 0 );
    // The near ones first: the first of a list get the outline.
    for ( const bool near : { true, false } )
        for ( const PersonS &p : m_people )
        {
            if ( p.m_gone >= 0.99f && !shadow ) continue;
            const float d = Vector3Distance( p.m_who.m_at, eye );
            if ( ( d < FarLine ) != near ) continue;
            if ( shadow && d > 45.0f ) continue;
            const float size = p.m_who.m_size;
            if ( !r.inView( { p.m_who.m_at.x, p.m_who.m_at.y + 0.6f, p.m_who.m_at.z }, 1.3f ) ) continue;
            Vector3 at = p.m_who.m_at;
            if ( p.m_who.m_sits ) at.y -= CrowdSeat * size - 0.02f;
            const float16 m = packCrowd( at, p.m_who.m_yaw, size,
                                         p.m_dog           ? 1.0f
                                         : p.m_who.m_child ? 1.20f
                                                           : 1.0f,
                                         p.m_row, shadow ? 0.0f : p.m_gone, p.m_actor.pose() );
            const size_t  n = d < FarSmall && !shadow ? p.m_pieces.size() : p.m_small;
            for ( size_t i = 0; i < n; ++i )
            {
                m_lists[static_cast<size_t>( p.m_pieces[i] )].push_back( m );
                if ( near && !shadow ) ++m_lined[static_cast<size_t>( p.m_pieces[i] )];
            }
            if ( !shadow && p.m_gone < 0.5f &&
                 ( p.m_wear.m_prop == CrowdPropE::LANTERN || p.m_wear.m_prop == CrowdPropE::PAPER ) )
            {
                // A lantern's halo.
                const CrowdPoseS &q = p.m_actor.pose();
                const bool        paper = p.m_wear.m_prop == CrowdPropE::PAPER;
                const float       yaw = p.m_who.m_yaw + q.m_turn, c = std::cos( yaw ), k = std::sin( yaw );
                const Vector3     h = { q.m_hand[1].x, q.m_hand[1].y + ( paper ? 0.075f : -0.095f ),
                                        q.m_hand[1].z + ( paper ? 0.19f : 0.03f ) };
                glow.push_back( { at.x + ( h.x * c + h.z * k ) * size, at.y + ( h.y + q.m_up ) * size,
                                  at.z + ( -h.x * k + h.z * c ) * size } );
                Color g = p.m_wear.m_colors[ROLE_PROP];
                g.a = m_day.m_dark ? 92 : 30;
                glowC.push_back( g ), glowR.push_back( paper ? 0.42f : 0.34f );
            }
        }
    // The ropes and blankets: their own meshes, an instance each.
    m_thingList.clear(), m_thingOf.clear(), m_thingLined = 0;
    if ( !shadow )
    {
        const CrowdPoseS still;
        for ( const bool near : { true, false } )
            for ( size_t i = 0; i < m_things.size(); ++i )
            {
                const ThingS &t = m_things[i];
                if ( ( Vector3Distance( t.m_at, eye ) <= FarLine ) != near ) continue;
                if ( t.m_gone >= 0.99f || !r.inView( t.m_at, t.m_reach + 0.8f ) ) continue;
                m_thingList.push_back( packCrowd( t.m_at, 0.0f, 1.0f, 1.0f, t.m_row, t.m_gone, still ) );
                m_thingOf.push_back( i );
                m_thingLined += near ? 1 : 0;
            }
    }
    drawLists( shadow );
    if ( !shadow && !glow.empty() )
        r.drawSoftDots( glow.data(), glowC.data(), glowR.data(), static_cast<int>( glow.size() ), true );
}

bool CrowdLayer::cameraShot( Vector3 &pos, Vector3 &target ) const
{
    float              angle = 180.0f;
    const std::string &shot = critterCloseupKind( &angle );
    if ( shot.rfind( "crowd", 0 ) != 0 || m_plan.m_stands.empty() ) return false;
    // crowd, crowd1 .. crowd9: a stand from in front; crowd-picnic; crowd-face3: one person; crowd-dog.
    const std::string what = shot.substr( 5 );
    const float       side = ( angle - 180.0f ) * DegToRad;
    auto              frame = [&]( Vector3 at, float yaw, float y, float off, float up )
    {
        target = { at.x, at.y + y, at.z };
        pos = { at.x + std::sin( yaw + side ) * off, at.y + y + up, at.z + std::cos( yaw + side ) * off };
    };
    if ( what.rfind( "-face", 0 ) == 0 )
    {
        const size_t   i = static_cast<size_t>( std::max( 0, std::atoi( what.c_str() + 5 ) ) ) % m_people.size();
        const PersonS &p = m_people[i];
        frame( p.m_who.m_at, p.m_who.m_yaw, p.m_dog ? 0.25f : 0.62f * p.m_who.m_size, p.m_dog ? 1.4f : 2.0f, 0.15f );
        return true;
    }
    if ( what == "-rival" )
        for ( const PersonS &p : m_people )
            if ( p.m_who.m_rival )
            {
                frame( p.m_who.m_at, p.m_who.m_yaw, 0.62f, 2.0f, 0.15f );
                return true;
            }
    if ( what == "-dog" )
        for ( const PersonS &p : m_people )
            if ( p.m_dog )
            {
                frame( p.m_who.m_at, p.m_who.m_yaw, 0.25f, 1.6f, 0.2f );
                return true;
            }
    if ( what == "-picnic" )
        for ( const CrowdStandS &s : m_plan.m_stands )
            if ( s.m_picnic )
            {
                frame( s.m_at, s.m_yaw, 0.35f, 3.2f, 0.7f );
                return true;
            }
    const size_t       i = static_cast<size_t>( std::max( 0, std::atoi( what.c_str() ) ) ) % m_plan.m_stands.size();
    const CrowdStandS &s = m_plan.m_stands[i];
    frame( s.m_at, s.m_yaw, 0.55f, 4.2f, 0.45f );
    return true;
}

const DecorRegistrarS g_crowdLayer( []() -> std::unique_ptr<DecorLayer> { return std::make_unique<CrowdLayer>(); } );

}   // namespace

}   // namespace evergreen
