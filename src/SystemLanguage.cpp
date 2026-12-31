/**
 * @file SystemLanguage.cpp
 * @brief The system's language (SystemLanguage.h), in a file of its own: windows.h and raylib.h do not share one.
 * @author Rene Weller
 */
#include "SystemLanguage.h"

#include <cctype>
#include <cstdlib>
#include <string>

#if defined( _WIN32 )
#include <windows.h>
#elif defined( __ANDROID__ )
#include <android/configuration.h>
#include <android_native_app_glue.h>

/** @brief raylib's Android backend keeps the app; this is its accessor (not in raylib.h). */
extern "C" struct android_app *GetAndroidApp( void );
#endif

namespace evergreen
{

std::string systemLanguage()
{
#if defined( _WIN32 )
    // The language Windows shows its own menus in, not the region's number format.
    wchar_t name[LOCALE_NAME_MAX_LENGTH] = {};
    if ( LCIDToLocaleName( MAKELCID( GetUserDefaultUILanguage(), SORT_DEFAULT ), name, LOCALE_NAME_MAX_LENGTH, 0 ) <= 0 ) return "";
    std::string out;
    for ( const wchar_t *c = name; *c; ++c ) out += *c < 128 ? static_cast<char>( *c ) : '?';
    return out;
#elif defined( __ANDROID__ )
    const android_app *app = GetAndroidApp();
    if ( !app || !app->config ) return "";
    char code[2] = {};
    AConfiguration_getLanguage( app->config, code );
    return code[0] ? std::string( code, 2 ) : "";
#else
    for ( const char *name : { "LC_ALL", "LC_MESSAGES", "LANG" } )   // the order POSIX gives them
        if ( const char *v = std::getenv( name ); v && *v ) return v;
    return "";
#endif
}

int languageGuess( const std::string &tag )
{
    const auto low = [&]( size_t k ) { return k < tag.size() ? std::tolower( static_cast<unsigned char>( tag[k] ) ) : 0; };
    const bool german = low( 0 ) == 'd' && low( 1 ) == 'e' && !std::isalpha( low( 2 ) );   // "de", "de-CH", "de_DE.UTF-8", not "den"
    return german ? 0 : 1;
}

}   // namespace evergreen
