/**
 * @file Documents.cpp
 * @brief documentsFolder() (SaveBackup.h) and openFolder() (GhostShare.h), in a file of their own: windows.h and
 *        raylib.h do not share one.
 * @author Rene Weller
 */
#include "Platform.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#ifdef _WIN32
#include <windows.h>

#include <knownfolders.h>
#include <shellapi.h>
#include <shlobj.h>
#endif

namespace evergreen
{

std::filesystem::path documentsFolder()
{
#if defined( _WIN32 )
    PWSTR                 w = nullptr;
    std::filesystem::path out;
    if ( SUCCEEDED( SHGetKnownFolderPath( FOLDERID_Documents, 0, nullptr, &w ) ) && w ) out = w;
    CoTaskMemFree( w );
    return out;
#elif defined( __ANDROID__ )
    // The shared storage's Documents: the app's own files folder is ".../0/Android/data/<app>/files".
    const std::string ext = androidExternalDir();
    const size_t      at = ext.find( "/Android/data/" );
    return at == std::string::npos ? std::filesystem::path() : std::filesystem::path( ext.substr( 0, at ) ) / "Documents";
#else
    if ( const char *d = std::getenv( "XDG_DOCUMENTS_DIR" ); d && *d ) return d;
    const char *home = std::getenv( "HOME" );
    if ( !home || !*home ) return {};
    // What the desktop set up (user-dirs.dirs: XDG_DOCUMENTS_DIR="$HOME/Dokumente"), else ~/Documents.
    const char                 *cfg = std::getenv( "XDG_CONFIG_HOME" );
    const std::filesystem::path base = cfg && *cfg ? std::filesystem::path( cfg ) : std::filesystem::path( home ) / ".config";
    std::ifstream               in( base / "user-dirs.dirs" );
    std::string                 line;
    while ( std::getline( in, line ) )
    {
        const std::string key = "XDG_DOCUMENTS_DIR=\"";
        if ( line.rfind( key, 0 ) != 0 || line.back() != '"' ) continue;
        std::string v = line.substr( key.size(), line.size() - key.size() - 1 );
        if ( v.rfind( "$HOME", 0 ) == 0 ) v = std::string( home ) + v.substr( 5 );
        if ( !v.empty() && v != std::string( home ) && v != std::string( home ) + "/" ) return v;
    }
    return std::filesystem::path( home ) / "Documents";
#endif
}

bool canOpenFolder()
{
#if defined( _WIN32 )
    return true;
#else
    return false;   // the Deck's game mode has no file manager, Android none that shows the app's folder
#endif
}

void openFolder( const std::filesystem::path &folder )
{
#if defined( _WIN32 )
    std::error_code ec;
    if ( std::filesystem::is_directory( folder, ec ) ) ShellExecuteW( nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL );
#else
    (void)folder;
#endif
}

}   // namespace evergreen
