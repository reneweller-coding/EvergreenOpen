/**
 * @file CommandLine.cpp
 * @brief The answers of the command line (CommandLine.h). A file of its own: windows.h and raylib.h do not share one.
 * @author Rene Weller
 */
#include "CommandLine.h"

#include <cstdio>

#ifdef _WIN32
#include <windows.h>

#include <io.h>
#endif

namespace evergreen
{

namespace
{

/** @brief Windows: a window program has no console; it writes into the one it was started from, unless it is redirected. */
void findConsole()
{
#ifdef _WIN32
    const auto lost = []( FILE *f ) { return _fileno( f ) < 0 || _get_osfhandle( _fileno( f ) ) < 0; };
    const bool out = lost( stdout ), err = lost( stderr );
    if ( ( !out && !err ) || !AttachConsole( ATTACH_PARENT_PROCESS ) ) return;
    FILE *f = nullptr;
    if ( out ) freopen_s( &f, "CONOUT$", "w", stdout );
    if ( err ) freopen_s( &f, "CONOUT$", "w", stderr );
#endif
}

}   // namespace

const char *commandLineHelp()
{
    return "Evergreen Open " EVERGREEN_VERSION "\n"
           "\n"
           "Usage: Evergreen [options]     (without options: the game)\n"
           "\n"
           "The display and the sound of this run\n"
           "  --windowed, --fullscreen      in a window, over the whole screen\n"
           "  --size WxH                    the window's size, e.g. 1280x800\n"
           "  --graphics 0|1|2              low, medium, high\n"
           "  --lang de|en                  the language\n"
           "  --mute                        no sound\n"
           "  --touch                       the touch buttons, the mouse is a finger\n"
           "  --settings-dir PATH           another folder for the settings and the save (tests: always give one)\n"
           "\n"
           "What to play\n"
           "  --play                        straight into a round\n"
           "  --course N, --hole N          the course (from 0), the first hole (from 1)\n"
           "  --holes 3|9|9b|18             the round's length\n"
           "  --players 1-4, --character N, --difficulty 0-2\n"
           "  --season 0-3, --weather 0-6, --xmas 0|1, --feast newyear|easter|lantern|birthday|none\n"
           "\n"
           "Test runs (hidden window; the player's own save stays untouched only with --settings-dir)\n"
           "  --screenshot F.png --shot-at S [--shot-every S], --quit-after S, --page NAME\n"
           "  --film SOUND.f32              raw pictures to the standard output, the sound into the file (tools/make_video.py)\n"
           "  --demo, --soak, --demo-speed N, --bench, --script FILE|\"COMMANDS\" [--out DIR]\n"
           "  --sim [--check] [--suite NAME], --shader-check [--glsl es|desktop]\n"
           "\n"
           "  --version, --help             this version, this list\n"
           "\n"
           "All options: docs/ARCHITECTURE.md, \"Command line\".\n";
}

int commandLineAnswer( bool help, bool version, const std::string &wrong )
{
    if ( !help && !version && wrong.empty() ) return -1;
    findConsole();
    if ( help )
        std::fputs( commandLineHelp(), stdout );
    else if ( version )
        std::puts( "Evergreen Open " EVERGREEN_VERSION );
    else
        std::fprintf( stderr, "Evergreen: %s (--help lists the options)\n", wrong.c_str() );
    std::fflush( stdout );
    std::fflush( stderr );
    return help || version ? 0 : 2;
}

}   // namespace evergreen
