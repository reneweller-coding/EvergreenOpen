/**
 * @file ShaderCheck.cpp
 * @brief Compiles every shader program in a dialect and reports the driver's messages (see ShaderCheck.h).
 * @author Rene Weller
 */
#include "ShaderCheck.h"

#include "CritterShaders.h"
#include "CrowdShaders.h"
#include "FigureShaders.h"
#include "FoliageShaders.h"
#include "LightShaders.h"
#include "GrassShaders.h"
#include "Shaders.h"

#include <raylib.h>
#include <rlgl.h>

#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

namespace evergreen
{

namespace
{

std::vector<std::string> g_messages;   ///< raylib's log lines of the program being compiled

/** @brief Keeps the log of one compile so it can be printed under the program's name. */
void collect( int level, const char *text, va_list args )
{
    char line[2048];
    std::vsnprintf( line, sizeof( line ), text, args );
    if ( level >= LOG_WARNING ) g_messages.emplace_back( line );
}

/** @brief raylib's default vertex stage in the given dialect (the post-processing programs use it). */
const char *DefaultVs = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
out vec2 fragTexCoord;
out vec4 fragColor;
uniform mat4 mvp;
void main()
{
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    gl_Position = mvp * vec4( vertexPosition, 1.0 );
}
)";

/** @brief One program of the game. */
struct ProgramS
{
    const char *m_name;
    const char *m_vs;
    const char *m_fs;
};

}   // namespace

int runShaderCheck( const LaunchS &launch )
{
    const GlslE dialect = launch.m_glsl == "es"        ? GlslE::ES_300
                          : launch.m_glsl == "desktop" ? GlslE::DESKTOP_330
                                                       : defaultGlsl();
    SetTraceLogLevel( LOG_INFO );
    SetTraceLogCallback( collect );
    SetConfigFlags( FLAG_WINDOW_HIDDEN | FLAG_WINDOW_UNFOCUSED );
    InitWindow( 64, 64, "shader check" );
    const std::string version = rlGetVersion() == RL_OPENGL_ES_30 ? "OpenGL ES 3.0 context" : "desktop GL context";
    std::printf( "shader check: GLSL %s on a %s (%s)\n", dialect == GlslE::ES_300 ? "ES 3.00" : "330", version.c_str(),
                 "" );

    const std::string           ground = groundSource( LitFs ), blades = grassVertexSource( GrassBladeVs ),
                                plants = grassVertexSource( GrassPlantVs );
    const std::string           crowd = crowdFragment( FigureFs );
    const std::vector<ProgramS> programs = {
        { "lit", LitVs, LitFs },
        { "lit instanced", InstVs, LitFs },
        { "lit skinned", SkinVs, LitFs },
        { "sky", SkyVs, SkyFs },
        { "depth", LitVs, DepthFs },
        { "depth instanced", InstVs, DepthFs },
        { "depth skinned", SkinVs, DepthFs },
        { "figure skinned", FigureSkinVs, FigureFs },
        { "figure rigid", FigureRigidVs, FigureFs },
        { "bright pass", DefaultVs, BrightFs },
        { "blur", DefaultVs, BlurFs },
        // The composite holds the depth of field; the lit programs the water's mirror (clip plane, mirrored winding)
        // and the weather (wet sheen, rain rings, drifting mist); the sky the rainbow.
        { "composite+dof", DefaultVs, CompositeFs },
        { "critter toon", CritterVs, CritterFs },
        { "foliage", FoliageVs, FoliageFs },
        { "foliage depth", FoliageDepthVs, FoliageDepthFs },
        { "distance", DefaultVs, DistanceFs },
        { "contact", DefaultVs, ContactFs },
        { "contact soft", DefaultVs, ContactSoftFs },
        { "sun shafts", DefaultVs, ShaftFs },
        { "cloud bake", DefaultVs, CloudBakeFs },
        { "sky heaps", SkyVs, SkyHeapsFs },
        { "ground", LitVs, ground.c_str() },
        { "grass blades", blades.c_str(), GrassFs },
        { "grass plants", plants.c_str(), GrassFs },
        { "crowd", CrowdVs, crowd.c_str() },
        { "crowd depth", CrowdVs, CrowdDepthFs }
    };
    int failed = 0;
    for ( const ProgramS &p : programs )
    {
        g_messages.clear();
        const std::string vs = shaderSource( dialect, p.m_vs ), fs = shaderSource( dialect, p.m_fs );
        const unsigned    v = rlCompileShader( vs.c_str(), RL_VERTEX_SHADER );
        const unsigned    f = rlCompileShader( fs.c_str(), RL_FRAGMENT_SHADER );
        unsigned          id = 0;
        if ( v && f ) id = rlLoadShaderProgram( v, f );
        const bool ok = id != 0;
        std::printf( "  %-16s %s\n", p.m_name, ok ? "ok" : "FAILED" );
        if ( !ok )
        {
            ++failed;
            for ( const std::string &m : g_messages ) std::printf( "      %s\n", m.c_str() );
        }
        if ( id ) rlUnloadShaderProgram( id );
    }
    std::printf( "shader check: %zu programs, %d failed\n", programs.size(), failed );
    CloseWindow();
    return failed == 0 ? 0 : 1;
}

}   // namespace evergreen
