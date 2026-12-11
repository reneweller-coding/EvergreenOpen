/**
 * @file Renderer.cpp
 * @brief Shaders, shadow map, post-processing.
 * @author Rene Weller
 */
#include "Renderer.h"

#include "Shaders.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace evergreen
{

namespace
{

/** @return a program in the desktop dialect (a GLES build passes GlslE::ES_300 here) */
Shader load( const char *vs, const char *fs )
{
    const GlslE       d = GlslE::DESKTOP_330;
    const std::string v = vs ? shaderSource( d, vs ) : std::string();
    const std::string f = shaderSource( d, fs );
    return LoadShaderFromMemory( vs ? v.c_str() : nullptr, f.c_str() );
}

/** @return a render target, in half floats where the driver has them */
RenderTexture2D loadTarget( int w, int h, bool depth, bool hdr )
{
    RenderTexture2D t = {};
    t.id = rlLoadFramebuffer();
    if ( t.id == 0 ) return t;
    rlEnableFramebuffer( t.id );
    const int format = hdr ? PIXELFORMAT_UNCOMPRESSED_R16G16B16A16 : PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    t.texture.id = rlLoadTexture( nullptr, w, h, format, 1 );
    t.texture.width = w;
    t.texture.height = h;
    t.texture.format = format;
    t.texture.mipmaps = 1;
    rlFramebufferAttach( t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0 );
    if ( depth )
    {
        t.depth.id = rlLoadTextureDepth( w, h, true );
        t.depth.width = w;
        t.depth.height = h;
        t.depth.format = 19;
        t.depth.mipmaps = 1;
        rlFramebufferAttach( t.id, t.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_RENDERBUFFER, 0 );
    }
    const bool ok = t.texture.id > 0 && rlFramebufferComplete( t.id );
    rlDisableFramebuffer();
    if ( !ok )
    {
        if ( t.texture.id > 0 ) rlUnloadTexture( t.texture.id );
        rlUnloadFramebuffer( t.id );
        return {};
    }
    return t;
}

/** @return a colour as 0..1 */
Vector3 rgb( Color c )
{
    return { c.r / 255.0f, c.g / 255.0f, c.b / 255.0f };
}

}   // namespace

LightS lightFor( MoodE mood )
{
    LightS l;
    switch ( mood )
    {
    case MoodE::MORNING:
        l.m_sunDir = { 0.6f, 0.32f, 0.6f };
        l.m_sunColor = { 1.05f, 0.95f, 0.85f };
        l.m_fogColor = { 0.80f, 0.84f, 0.88f };
        l.m_fogDensity = 0.0018f;
        l.m_horizon = { 0.88f, 0.88f, 0.86f };
        break;
    case MoodE::MIDDAY:
        l.m_sunDir = { -0.25f, 0.85f, 0.45f };
        l.m_sunColor = { 1.15f, 1.10f, 1.0f };
        l.m_grade = { 1.0f, 1.0f, 0.98f };
        break;
    case MoodE::EVENING:
        l.m_sunDir = { -0.55f, 0.16f, 0.82f };
        l.m_sunColor = { 1.25f, 0.82f, 0.55f };
        l.m_skyAmbient = { 0.40f, 0.40f, 0.55f };
        l.m_fogColor = { 0.90f, 0.72f, 0.62f };
        l.m_horizon = { 1.0f, 0.70f, 0.52f };
        l.m_zenith = { 0.26f, 0.36f, 0.66f };
        l.m_grade = { 1.06f, 0.98f, 0.9f };
        break;
    default:   // the golden afternoon
        l.m_sunDir = { -0.50f, 0.42f, 0.75f };
        l.m_sunColor = { 1.22f, 1.02f, 0.78f };
        l.m_skyAmbient = { 0.46f, 0.52f, 0.62f };
        l.m_groundAmbient = { 0.32f, 0.30f, 0.20f };
        l.m_fogColor = { 0.86f, 0.84f, 0.78f };
        l.m_horizon = { 0.95f, 0.88f, 0.76f };
        l.m_zenith = { 0.32f, 0.54f, 0.86f };
        break;
    }
    return l;
}

void Renderer::init()
{
    m_lit = load( LitVs, LitFs );
    m_inst = load( InstVs, LitFs );
    m_skin = load( SkinVs, LitFs );
    m_sky = load( SkyVs, SkyFs );
    m_inst.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib( m_inst, "instanceTransform" );
    for ( Shader *s : { &m_skin } )
    {
        s->locs[SHADER_LOC_BONE_MATRICES] = GetShaderLocation( *s, "boneMatrices" );
        s->locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( *s, "vertexBoneIds" );
        s->locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( *s, "vertexBoneWeights" );
    }
    m_litMode = GetShaderLocation( m_lit, "mode" );
    m_instMode = GetShaderLocation( m_inst, "mode" );
    const int body = static_cast<int>( LitModeE::BODY );
    SetShaderValue( m_skin, GetShaderLocation( m_skin, "mode" ), &body, SHADER_UNIFORM_INT );
    m_litMat = LoadMaterialDefault();
    m_litMat.shader = m_lit;
    m_instMat = LoadMaterialDefault();
    m_instMat.shader = m_inst;
    m_skyMat = LoadMaterialDefault();
    m_skyMat.shader = m_sky;
    m_dome = GenMeshSphere( 1.0f, 24, 32 );

    m_depth = load( LitVs, DepthFs );
    m_depthInst = load( InstVs, DepthFs );
    m_depthInst.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib( m_depthInst, "instanceTransform" );
    m_depthSkin = load( SkinVs, DepthFs );
    m_depthSkin.locs[SHADER_LOC_BONE_MATRICES] = GetShaderLocation( m_depthSkin, "boneMatrices" );
    m_depthSkin.locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( m_depthSkin, "vertexBoneIds" );
    m_depthSkin.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( m_depthSkin, "vertexBoneWeights" );
    m_depthMat = LoadMaterialDefault();
    m_depthMat.shader = m_depth;
    m_depthInstMat = LoadMaterialDefault();
    m_depthInstMat.shader = m_depthInst;
    makeShadowMap( m_shadowRes );
    const int slot = 10;
    uniform( "shadowMap", &slot, SHADER_UNIFORM_INT );
    const float off = 0.0f;
    uniform( "shadowOn", &off, SHADER_UNIFORM_FLOAT );
    setOutfit( { 70, 130, 200, 255 }, { 230, 225, 210, 255 }, { 245, 245, 245, 255 }, { 224, 178, 140, 255 } );

    m_bright = load( nullptr, BrightFs );
    m_blur = load( nullptr, BlurFs );
    m_composite = load( nullptr, CompositeFs );
    m_ready = true;
}

void Renderer::makeShadowMap( int size )
{
    if ( m_shadowMap.id > 0 )
    {
        rlUnloadTexture( m_shadowMap.depth.id );
        rlUnloadFramebuffer( m_shadowMap.id );
        m_shadowMap = {};
    }
    m_shadowRes = size;
    m_shadowMap.id = rlLoadFramebuffer();
    m_shadowMap.texture.width = m_shadowMap.texture.height = size;
    bool ok = m_shadowMap.id > 0;
    if ( ok )
    {
        rlEnableFramebuffer( m_shadowMap.id );
        m_shadowMap.depth.id = rlLoadTextureDepth( size, size, false );
        m_shadowMap.depth.width = m_shadowMap.depth.height = size;
        m_shadowMap.depth.format = 19;
        m_shadowMap.depth.mipmaps = 1;
        rlFramebufferAttach( m_shadowMap.id, m_shadowMap.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0 );
        ok = rlFramebufferComplete( m_shadowMap.id );
        rlDisableFramebuffer();
    }
    if ( !ok ) m_shadowMap.depth.id = 0;
    const float texel = 1.0f / static_cast<float>( size );
    uniform( "shadowTexel", &texel, SHADER_UNIFORM_FLOAT );
}

void Renderer::setQuality( int level )
{
    const int size = level >= 2 ? 4096 : 2048;
    if ( level > 0 && size != m_shadowRes ) makeShadowMap( size );
    m_shadowsOn = level > 0 && m_shadowMap.depth.id > 0;
    m_postOn = level > 0;
}

void Renderer::ensureTargets()
{
    const int w = std::max( GetRenderWidth(), 16 ), h = std::max( GetRenderHeight(), 16 );
    if ( w == m_rtW && h == m_rtH && m_scene.id > 0 ) return;
    for ( RenderTexture2D *t : { &m_scene, &m_glowA, &m_glowB } )
        if ( t->id > 0 ) UnloadRenderTexture( *t );
    m_scene = loadTarget( w, h, true, true );
    m_hdr = m_scene.id > 0;
    if ( !m_hdr ) m_scene = LoadRenderTexture( w, h );
    m_glowA = loadTarget( w / 4, h / 4, false, m_hdr );
    m_glowB = loadTarget( w / 4, h / 4, false, m_hdr );
    if ( m_glowA.id == 0 ) m_glowA = LoadRenderTexture( w / 4, h / 4 );
    if ( m_glowB.id == 0 ) m_glowB = LoadRenderTexture( w / 4, h / 4 );
    for ( RenderTexture2D *t : { &m_scene, &m_glowA, &m_glowB } ) SetTextureFilter( t->texture, TEXTURE_FILTER_BILINEAR );
    m_rtW = w;
    m_rtH = h;
}

void Renderer::shadowPass( Vector3 focus, float radius, const LightS &light, float time,
                           const std::function<void()> &casters )
{
    if ( !m_shadowsOn || !m_ready ) return;
    SetShaderValue( m_depthInst, GetShaderLocation( m_depthInst, "time" ), &time, SHADER_UNIFORM_FLOAT );
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    Camera3D      lc = {};
    lc.target = focus;
    lc.position = focus + sun * 500.0f;
    lc.up = std::fabs( sun.y ) > 0.95f ? Vector3{ 0.0f, 0.0f, 1.0f } : Vector3{ 0.0f, 1.0f, 0.0f };
    lc.fovy = radius * 2.0f;
    lc.projection = CAMERA_ORTHOGRAPHIC;
    rlDrawRenderBatchActive();
    BeginTextureMode( m_shadowMap );
    ClearBackground( WHITE );
    rlSetClipPlanes( 1.0, 1000.0 );
    BeginMode3D( lc );
    m_lightVP = MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() );
    m_inShadowPass = true;
    rlDisableBackfaceCulling();
    casters();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    m_inShadowPass = false;
    EndMode3D();
    EndTextureMode();
    m_shadowValid = true;
}

void Renderer::composite()
{
    const float w = static_cast<float>( m_rtW ), h = static_cast<float>( m_rtH );
    const float qw = static_cast<float>( m_glowA.texture.width ), qh = static_cast<float>( m_glowA.texture.height );
    BeginTextureMode( m_glowA );
    ClearBackground( BLACK );
    if ( m_hdr )
    {
        const Vector2 texel = { 1.0f / w, 1.0f / h };
        const float   threshold = 1.15f;
        SetShaderValue( m_bright, GetShaderLocation( m_bright, "texel" ), &texel, SHADER_UNIFORM_VEC2 );
        SetShaderValue( m_bright, GetShaderLocation( m_bright, "threshold" ), &threshold, SHADER_UNIFORM_FLOAT );
        BeginShaderMode( m_bright );
        DrawTexturePro( m_scene.texture, { 0, 0, w, -h }, { 0, 0, qw, qh }, { 0, 0 }, 0.0f, WHITE );
        EndShaderMode();
    }
    EndTextureMode();
    for ( int pass = 0; pass < ( m_hdr ? 4 : 0 ); ++pass )
    {
        RenderTexture2D &from = pass % 2 == 0 ? m_glowA : m_glowB, &to = pass % 2 == 0 ? m_glowB : m_glowA;
        const float      reach = pass < 2 ? 1.2f : 2.6f;
        const Vector2    step = pass % 2 == 0 ? Vector2{ reach / qw, 0.0f } : Vector2{ 0.0f, reach / qh };
        SetShaderValue( m_blur, GetShaderLocation( m_blur, "stepUv" ), &step, SHADER_UNIFORM_VEC2 );
        BeginTextureMode( to );
        ClearBackground( BLACK );
        BeginShaderMode( m_blur );
        DrawTexturePro( from.texture, { 0, 0, qw, -qh }, { 0, 0, qw, qh }, { 0, 0 }, 0.0f, WHITE );
        EndShaderMode();
        EndTextureMode();
    }
    const Vector2 texel = { 1.0f / w, 1.0f / h };
    const float   strength = m_hdr ? 1.0f : 0.0f, tone = m_hdr ? 1.0f : 0.0f;
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "toneMap" ), &tone, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "texel" ), &texel, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "bloomStrength" ), &strength, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "grade" ), &m_grade, SHADER_UNIFORM_VEC3 );
    BeginShaderMode( m_composite );
    SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "bloom" ), m_glowA.texture );
    DrawTexturePro( m_scene.texture, { 0, 0, w, -h },
                    { 0, 0, static_cast<float>( GetScreenWidth() ), static_cast<float>( GetScreenHeight() ) }, { 0, 0 }, 0.0f,
                    WHITE );
    EndShaderMode();
}

void Renderer::shutdown()
{
    if ( !m_ready ) return;
    for ( RenderTexture2D *t : { &m_scene, &m_glowA, &m_glowB } )
        if ( t->id > 0 ) UnloadRenderTexture( *t );
    if ( m_shadowMap.id > 0 )
    {
        rlUnloadTexture( m_shadowMap.depth.id );
        rlUnloadFramebuffer( m_shadowMap.id );
    }
    for ( Shader *s : { &m_lit, &m_inst, &m_skin, &m_sky, &m_depth, &m_depthInst, &m_depthSkin, &m_bright, &m_blur, &m_composite } )
        UnloadShader( *s );
    UnloadMesh( m_dome );
    m_ready = false;
}

void Renderer::uniform( const char *name, const void *value, int type )
{
    for ( Shader *s : { &m_lit, &m_inst, &m_skin } ) SetShaderValue( *s, GetShaderLocation( *s, name ), value, type );
    for ( Shader &s : m_extra ) SetShaderValue( s, GetShaderLocation( s, name ), value, type );
}

void Renderer::addLitShader( Shader shader )
{
    m_extra.push_back( shader );
    const int   slot = 10;
    const float texel = 1.0f / static_cast<float>( m_shadowRes ), off = 0.0f;
    SetShaderValue( shader, GetShaderLocation( shader, "shadowMap" ), &slot, SHADER_UNIFORM_INT );
    SetShaderValue( shader, GetShaderLocation( shader, "shadowTexel" ), &texel, SHADER_UNIFORM_FLOAT );
    SetShaderValue( shader, GetShaderLocation( shader, "shadowOn" ), &off, SHADER_UNIFORM_FLOAT );
}

void Renderer::setOutfit( Color shirt, Color trousers, Color shoes, Color skin )
{
    const Vector3 a = rgb( shirt ), b = rgb( trousers ), c = rgb( shoes ), d = rgb( skin );
    SetShaderValue( m_skin, GetShaderLocation( m_skin, "shirtColor" ), &a, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_skin, GetShaderLocation( m_skin, "trousersColor" ), &b, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_skin, GetShaderLocation( m_skin, "shoesColor" ), &c, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_skin, GetShaderLocation( m_skin, "skinColor" ), &d, SHADER_UNIFORM_VEC3 );
}

void Renderer::begin( const Camera3D &camera, const LightS &light, float time, Vector3 wind )
{
    m_fog = light.m_fogColor;
    m_grade = light.m_grade;
    m_toTarget = m_postOn;
    const Color clear = { static_cast<unsigned char>( m_fog.x * 255 ), static_cast<unsigned char>( m_fog.y * 255 ),
                          static_cast<unsigned char>( m_fog.z * 255 ), 255 };
    if ( m_toTarget )
    {
        ensureTargets();
        BeginTextureMode( m_scene );
    }
    ClearBackground( clear );
    const float on = m_shadowValid ? 1.0f : 0.0f;
    uniform( "shadowOn", &on, SHADER_UNIFORM_FLOAT );
    if ( m_shadowValid )
    {
        for ( Shader *s : { &m_lit, &m_inst, &m_skin } ) SetShaderValueMatrix( *s, GetShaderLocation( *s, "lightVP" ), m_lightVP );
        for ( Shader &s : m_extra ) SetShaderValueMatrix( s, GetShaderLocation( s, "lightVP" ), m_lightVP );
        rlActiveTextureSlot( 10 );
        rlEnableTexture( m_shadowMap.depth.id );
        rlActiveTextureSlot( 0 );
    }
    rlSetClipPlanes( 0.05, 6000.0 );
    BeginMode3D( camera );
    m_camPos = camera.position;
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    uniform( "sunDir", &sun, SHADER_UNIFORM_VEC3 );
    uniform( "sunColor", &light.m_sunColor, SHADER_UNIFORM_VEC3 );
    uniform( "skyAmbient", &light.m_skyAmbient, SHADER_UNIFORM_VEC3 );
    uniform( "groundAmbient", &light.m_groundAmbient, SHADER_UNIFORM_VEC3 );
    uniform( "fogColor", &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    uniform( "fogDensity", &light.m_fogDensity, SHADER_UNIFORM_FLOAT );
    uniform( "camPos", &camera.position, SHADER_UNIFORM_VEC3 );
    uniform( "time", &time, SHADER_UNIFORM_FLOAT );
    uniform( "skyZenith", &light.m_zenith, SHADER_UNIFORM_VEC3 );
    uniform( "skyHorizon", &light.m_horizon, SHADER_UNIFORM_VEC3 );
    const Vector3 sway = { wind.x, wind.y, std::max( light.m_wind, wind.z ) };
    uniform( "windSway", &sway, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_depthInst, GetShaderLocation( m_depthInst, "windSway" ), &sway, SHADER_UNIFORM_VEC3 );
    const float   drift = time * 0.01f;
    const Vector3 cloud = { 0.8f * drift, 0.6f * drift, light.m_cloudShadow };
    uniform( "cloudShadow", &cloud, SHADER_UNIFORM_VEC3 );

    SetShaderValue( m_sky, GetShaderLocation( m_sky, "sunDir" ), &sun, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "zenith" ), &light.m_zenith, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "horizon" ), &light.m_horizon, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "fogColor" ), &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "clouds" ), &light.m_clouds, SHADER_UNIFORM_FLOAT );
    const Vector2 skyDrift = { time * 0.004f, time * 0.003f };
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "drift" ), &skyDrift, SHADER_UNIFORM_VEC2 );
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    const Matrix dome = MatrixMultiply( MatrixScale( 5000.0f, 5000.0f, 5000.0f ),
                                        MatrixTranslate( camera.position.x, camera.position.y, camera.position.z ) );
    DrawMesh( m_dome, m_skyMat, dome );
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
}

void Renderer::end()
{
    rlDrawRenderBatchActive();
    EndMode3D();
    if ( m_shadowValid )
    {
        rlActiveTextureSlot( 10 );
        rlDisableTexture();
        rlActiveTextureSlot( 0 );
    }
    if ( m_toTarget )
    {
        EndTextureMode();
        composite();
    }
    m_toTarget = false;
    m_shadowValid = false;
}

void Renderer::draw( const Mesh &mesh, LitModeE mode, const Matrix &transform, Color tint )
{
    if ( mesh.vertexCount == 0 ) return;
    if ( m_inShadowPass )
    {
        if ( mode == LitModeE::TERRAIN || mode == LitModeE::WATER || mode == LitModeE::UNLIT || mode == LitModeE::DECAL ) return;
        DrawMesh( mesh, m_depthMat, transform );
        return;
    }
    const bool blended = mode == LitModeE::WATER || mode == LitModeE::DECAL || tint.a < 255;
    if ( blended )
    {
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode( BLEND_ALPHA );
    }
    const int m = static_cast<int>( mode );
    SetShaderValue( m_lit, m_litMode, &m, SHADER_UNIFORM_INT );
    m_litMat.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    DrawMesh( mesh, m_litMat, transform );
    if ( blended )
    {
        EndBlendMode();
        rlEnableDepthMask();
    }
}

void Renderer::drawInstanced( const Mesh &mesh, LitModeE mode, const Matrix *transforms, int count )
{
    if ( mesh.vertexCount == 0 || count <= 0 ) return;
    if ( m_inShadowPass )
    {
        DrawMeshInstanced( mesh, m_depthInstMat, transforms, count );
        return;
    }
    const int m = static_cast<int>( mode );
    SetShaderValue( m_inst, m_instMode, &m, SHADER_UNIFORM_INT );
    DrawMeshInstanced( mesh, m_instMat, transforms, count );
}

void Renderer::drawSkinned( const Mesh &mesh, const Material &material, const Matrix *bones, int count,
                            const Matrix &transform )
{
    Mesh     m = mesh;
    Material mat = material;
    m.boneMatrices = const_cast<Matrix *>( bones );
    m.boneCount = count;
    mat.shader = m_inShadowPass ? m_depthSkin : m_skin;
    DrawMesh( m, mat, transform );
}

}   // namespace evergreen
