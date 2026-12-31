/**
 * @file main.cpp
 * @brief Entry point: settings, the window (hidden and unfocused for test runs), the game loop; or the checks.
 *
 * Command line (see docs/ARCHITECTURE.md): --help, --version, --sim [--check] [--suite NAME] [--seed N], --skeleton, --demo, --play,
 * --course N, --hole N, --start tee|approach|green|rough|edge, --no-intro, --closeup [--angle A], --character N, --difficulty N,
 * --lang de|en, --graphics N, --size WxH, --windowed, --fullscreen, --mute, --screenshot file.png --shot-at S
 * [--shot-every S], --script FILE|"COMMANDS" [--out DIR], --quit-after S, --scorecard, --title, --bench, --settings-dir PATH, --daily-date JJJJ-MM-TT.
 *
 * @author Rene Weller
 */
#include "Config.h"
#include "CrashLog.h"
#include "GraphicsAuto.h"
#include "AudioTest.h"
#include "CommandLine.h"
#include "Bench.h"
#include "Critters.h"
#include "Daily.h"
#include "Golfer.h"
#include "Film.h"
#include "Game.h"
#include "IconPng.h"
#include "InputScript.h"
#include "Platform.h"
#include "ShaderCheck.h"
#include "Sim.h"
#include "Skin.h"
#include "SystemLanguage.h"
#include "Ui.h"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#ifdef _WIN32
// A laptop with two GPUs: the fast one, please (NVIDIA's and AMD's drivers look for these names in the program).
extern "C"
{
__declspec( dllexport ) unsigned long NvOptimusEnablement = 1;
__declspec( dllexport ) int           AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace
{

/**
 * @brief Prints the golfer's rig, its meshes and the clips of the motion capture libraries.
 * @return 0 when they load
 */
int printSkeleton()
{
    SetTraceLogLevel( LOG_WARNING );
    SetConfigFlags( FLAG_WINDOW_HIDDEN | FLAG_WINDOW_UNFOCUSED );
    InitWindow( 64, 64, "skeleton" );
    const std::string    dir = evergreen::assetsDir() + "/models/quaternius/";
    evergreen::SkinModel m;
    if ( !m.load( dir + "Superhero_Male_FullBody.gltf", dir + "anim_library2.glb" ) ) return 1;
    for ( int b = 0; b < m.bones(); ++b )
    {
        const Transform &t = m.bindPose( b );
        std::printf( "  %2d %-16s at %6.3f %6.3f %6.3f\n", b, m.boneName( b ).c_str(), t.translation.x, t.translation.y, t.translation.z );
    }
    for ( int i = 0; i < m.m_body.meshCount; ++i )
        std::printf( "  mesh %d: %d vertices, skinned %d\n", i, m.m_body.meshes[i].vertexCount, m.m_skinned[i] ? 1 : 0 );
    m.addClips( dir + "anim_library.glb" );
    m.addClips( dir + "anim_library2.glb" );
    std::printf( "clips %d\n", m.clips() );
    CloseWindow();
    return 0;
}

}   // namespace

/**
 * @brief Starts the game.
 * @param[in] argc  argument count
 * @param[in] argv  arguments
 * @return 0 when all went well
 */
int main( int argc, char **argv )
{
    using namespace evergreen;
    const LaunchS launch = parseCommandLine( argc, argv );
    // Before anything is touched: a list, the version, or an option nobody knows (it must not start the player's own game).
    if ( const int code = commandLineAnswer( launch.m_help, launch.m_version, launch.m_wrong ); code >= 0 ) return code;
    if ( !launch.m_film.empty() ) filmTakeOutput();
    if ( !launch.m_settingsDir.empty() ) setSettingsDir( launch.m_settingsDir );
    if ( !launch.m_dailyDate.empty() )
    {
        const int day = parseDate( launch.m_dailyDate );
        if ( day == 0 )
        {
            std::fprintf( stderr, "--daily-date wants JJJJ-MM-TT, not \"%s\"\n", launch.m_dailyDate.c_str() );
            return 1;
        }
        dailySetToday( day );
    }
    InputScript script;   // --script: key presses from a list, in a hidden run that saves (InputScript.h)
    if ( !launch.m_script.empty() )
    {
        if ( !settingsDirOverridden() )
        {
            std::fprintf( stderr, "--script saves like a player: give it a settings folder of its own (--settings-dir)\n" );
            return 1;
        }
        if ( !script.load( launch.m_script, launch.m_out ) ) return 1;
    }
    if ( launch.m_sim ) return runSimulation( launch.m_check, launch.m_suite, launch.m_seed );
    if ( launch.m_skeleton ) return printSkeleton();
    if ( launch.m_shaderCheck ) return runShaderCheck( launch );
    if ( !launch.m_audioTest.empty() ) return runAudioTest( launch.m_audioTest, launch.m_out );

    const bool background = launch.background();
    if ( !background || settingsDirOverridden() )   // the player's own folder holds only the logs of real runs
    {
        const std::string dir = onAndroid() && !androidExternalDir().empty() ? androidExternalDir() : dataDir();   // Android: where a cable reaches it
        logOpen( std::filesystem::path( std::u8string( dir.begin(), dir.end() ) ) );
    }

    // The slow parts of the start that need no GL begin at once on worker threads: the critters' models and (on the
    // desktop; Android reads its assets only once the window is up) the golfers' clip libraries.
    critterPrebuildStart();
    if ( !onAndroid() ) Golfer::prefetch( assetsDir() );

    SettingsS  settings;
    const bool hadFile = loadSettings( settings );
    // The Deck: fullscreen. High runs there in its own render profile (Renderer.h: shadow map 2048, a cheaper mirror,
    // earlier far versions): about 7.5 ms median, 10 ms at 95 % on the pond holes (was 11 / 15 ms; medium 6 / 7 ms).
    if ( !hadFile && runningOnSteamDeck() ) settings.m_fullscreen = true;
    if ( !hadFile ) settings.m_language = languageGuess( systemLanguage() );
    if ( launch.m_display >= 0 ) settings.m_fullscreen = launch.m_display == 1;

    SetTraceLogLevel( launch.background() || onAndroid() ? LOG_INFO : LOG_WARNING );   // Android: the log is the only way to see inside
    // A test run (a screenshot, a set end) stays in the background: a hidden window that takes no focus.
    SetConfigFlags( FLAG_WINDOW_RESIZABLE | ( launch.m_bench || launch.m_demoSpeed > 1 ? 0 : FLAG_VSYNC_HINT ) | ( onAndroid() ? 0 : FLAG_MSAA_4X_HINT ) |
                    ( background ? FLAG_WINDOW_HIDDEN | FLAG_WINDOW_UNFOCUSED : 0 ) );
    int w = launch.m_width ? launch.m_width : settings.m_windowWidth;
    int h = launch.m_height ? launch.m_height : settings.m_windowHeight;
    InitWindow( onAndroid() ? 0 : w, onAndroid() ? 0 : h, "Evergreen Open" );   // Android: 0 = the whole display, no letterbox
    if ( !IsWindowReady() )
    {
        logLine( "no window: OpenGL 3.3 is missing" );
        if ( !background )
            trapMessage( settings.m_language == 1 ? "Evergreen Open needs a graphics driver with OpenGL 3.3. Please update the driver of your graphics card."
                                                  : "Evergreen Open braucht einen Grafiktreiber mit OpenGL 3.3. Bitte aktualisiere den Treiber deiner Grafikkarte." );
        return 5;
    }
    if ( !hadFile ) settings.m_graphics = graphicsGuess( runningOnSteamDeck() || onAndroid() ? "" : glRendererName() );
    if ( launch.m_bench ) benchEnable();
    benchStartup( "window" );
    if ( onAndroid() ) Golfer::prefetch( assetsDir() );
    if ( onAndroid() ) enterImmersive();   // Android: the window is the whole screen, the system bars hidden
    setFakeSafeArea( { launch.m_inset[0], launch.m_inset[1], launch.m_inset[2], launch.m_inset[3] } );
    if ( launch.m_uiScale > 0.0f )
        Ui::setUserScale( launch.m_uiScale );
    else if ( onAndroid() || launch.m_touch )
    {
        // A phone's screen is small: the HUD and menus grow up to 1.15 times on screens below about 11 cm short side (a tablet keeps 1).
        const float shortMm = static_cast<float>( std::min( GetScreenWidth(), GetScreenHeight() ) ) / screenDpi() * 25.4f;
        Ui::setUserScale( std::clamp( 1.0f + ( 110.0f - shortMm ) / 42.0f * 0.15f, 1.0f, 1.15f ) );
    }
    const int monitor = GetCurrentMonitor();
    const int mw = onAndroid() ? 0 : GetMonitorWidth( monitor ), mh = onAndroid() ? 0 : GetMonitorHeight( monitor );
    if ( !launch.m_width && mw > 0 && ( w > mw * 9 / 10 || h > mh * 9 / 10 ) )
    {
        w = mw * 4 / 5;
        h = mh * 4 / 5;
        SetWindowSize( w, h );
    }
    if ( mw > 0 && !background )
    {
        const Vector2 mpos = GetMonitorPosition( monitor );
        SetWindowPosition( static_cast<int>( mpos.x ) + ( mw - w ) / 2, static_cast<int>( mpos.y ) + ( mh - h ) / 2 );
    }
    SetWindowMinSize( 640, 400 );
    SetExitKey( KEY_NULL );
    // The icon: the flag on the green (tools/make_icon.py draws it; the program file has it from res/).
    Image icon = LoadImageFromMemory( ".png", IconPng, static_cast<int>( sizeof( IconPng ) ) );
    if ( icon.data ) SetWindowIcon( icon );
    UnloadImage( icon );
    if ( settings.m_fullscreen && !background && !onAndroid() ) ToggleBorderlessWindowed();
    SetTargetFPS( 0 );

    int exitCode = 0;
    {
        Game game( settings, launch );
        game.init();
        double lastSave = GetTime();
        const bool glCheck = std::getenv( "EVERGREEN_GL_CHECK" ) != nullptr;
        while ( !WindowShouldClose() && !game.wantsQuit() )
        {
            const float dt = std::min( GetFrameTime(), 0.05f );
            crashTest( GetTime() );
            for ( int k = 1; k < launch.m_demoSpeed && !game.wantsQuit(); ++k )   // test runs: fast-forward
            {
                if ( script.active() ) script.step( game );
                if ( !game.wantsQuit() ) game.frame( dt, false );
                if ( script.active() ) PollInputEvents();   // a pressed key is pressed for one step only
            }
            if ( script.active() ) script.step( game );
            if ( !game.wantsQuit() ) game.frame( dt );
            if ( script.failed() ) break;
            if ( glCheck ) rlCheckErrors();   // EVERGREEN_GL_CHECK=1: OpenGL errors logged as warnings, frame by frame
            // Android: the system may kill a paused app without a word, and raylib blocks inside EndDrawing while the app is in
            // the background, so the settings are written every few seconds (a few kilobytes) instead of only at the end.
            // Elsewhere twice a minute: a crash or a Deck that runs flat costs a hole at most, not the evening.
            if ( ( onAndroid() || !( launch.m_demo || background ) ) && GetTime() - lastSave > ( onAndroid() ? 4.0 : 30.0 ) )
            {
                lastSave = GetTime();
                saveSettings( settings );
            }
        }
        if ( !launch.m_width && !onAndroid() && !IsWindowState( FLAG_BORDERLESS_WINDOWED_MODE ) )
        {
            settings.m_windowWidth = GetScreenWidth();
            settings.m_windowHeight = GetScreenHeight();
        }
        // Test runs never write the player's settings.
        if ( !launch.m_demo && ( !background || script.active() ) ) saveSettings( settings );   // a script's run has a folder of its own
        game.shutdown();
        exitCode = script.failed() ? 4 : game.exitCode();
    }
    CloseWindow();
    logClose();
    return exitCode;
}
