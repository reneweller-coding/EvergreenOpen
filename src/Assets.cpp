/**
 * @file Assets.cpp
 * @brief Whether a data file exists, also inside an Android APK.
 * @author Rene Weller
 */
#include "Assets.h"

#include <raylib.h>

#if defined( __ANDROID__ )
#include <android/asset_manager.h>
#include <android_native_app_glue.h>

extern "C" struct android_app *GetAndroidApp( void );
#endif

namespace evergreen
{

bool assetExists( const char *path )
{
#if defined( __ANDROID__ )
    // raylib's LoadFileData() reads the APK's assets, but FileExists() only looks at the file system.
    android_app *app = GetAndroidApp();
    if ( app && app->activity && app->activity->assetManager )
    {
        AAsset *a = AAssetManager_open( app->activity->assetManager, path, AASSET_MODE_UNKNOWN );
        if ( a )
        {
            AAsset_close( a );
            return true;
        }
    }
    return false;
#else
    return FileExists( path );
#endif
}

}   // namespace evergreen
