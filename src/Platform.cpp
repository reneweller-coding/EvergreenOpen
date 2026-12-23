/**
 * @file Platform.cpp
 * @brief Android specifics through the NDK and JNI (the app is a NativeActivity without Java code).
 * @author Rene Weller
 */
#include "Platform.h"

#include <raylib.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>

#if defined( __ANDROID__ )
#include <EGL/egl.h>
#include <dlfcn.h>
#include <unistd.h>
#include <android/configuration.h>
#include <android/log.h>
#include <sys/system_properties.h>
#include <android_native_app_glue.h>
#include <jni.h>

/** @brief raylib's Android backend keeps the app; this is its accessor (not in raylib.h). */
extern "C" struct android_app *GetAndroidApp( void );
#else
#if !defined( _WIN32 )
#include <unistd.h>
#endif
/** @brief GLFW (raylib's desktop platform) finds the context's functions, desktop GL and GLES alike. */
extern "C" void ( *glfwGetProcAddress( const char *name ) )( void );
#endif

namespace evergreen
{

#if defined( __ANDROID__ )

namespace
{

/** @brief Attaches the calling thread to the VM for the lifetime of the object. */
struct JniScopeS
{
    JNIEnv *m_env = nullptr;
    bool    m_attached = false;
    JavaVM *m_vm = nullptr;

    JniScopeS()
    {
        android_app *app = GetAndroidApp();
        if ( !app || !app->activity ) return;
        m_vm = app->activity->vm;
        if ( m_vm->GetEnv( reinterpret_cast<void **>( &m_env ), JNI_VERSION_1_6 ) == JNI_EDETACHED )
        {
            if ( m_vm->AttachCurrentThread( &m_env, nullptr ) == JNI_OK ) m_attached = true;
            else m_env = nullptr;
        }
    }
    ~JniScopeS()
    {
        if ( m_attached ) m_vm->DetachCurrentThread();
    }
    JniScopeS( const JniScopeS & ) = delete;
    JniScopeS &operator=( const JniScopeS & ) = delete;

    /** @return a pending Java exception was cleared (and logged) */
    bool failed( const char *what )
    {
        if ( !m_env || !m_env->ExceptionCheck() ) return false;
        m_env->ExceptionClear();
        __android_log_print( ANDROID_LOG_WARN, "Evergreen", "JNI: %s threw", what );
        return true;
    }
};

/** @return the activity's decor view (a local reference) or null */
jobject decorView( JniScopeS &jni )
{
    JNIEnv *env = jni.m_env;
    if ( !env ) return nullptr;
    jobject activity = GetAndroidApp()->activity->clazz;
    jclass  actCls = env->GetObjectClass( activity );
    jmethodID getWindow = env->GetMethodID( actCls, "getWindow", "()Landroid/view/Window;" );
    jobject   window = getWindow ? env->CallObjectMethod( activity, getWindow ) : nullptr;
    if ( jni.failed( "getWindow" ) || !window ) return nullptr;
    jclass    winCls = env->GetObjectClass( window );
    jmethodID getDecor = env->GetMethodID( winCls, "getDecorView", "()Landroid/view/View;" );
    jobject   decor = getDecor ? env->CallObjectMethod( window, getDecor ) : nullptr;
    if ( jni.failed( "getDecorView" ) ) return nullptr;
    return decor;
}

}   // namespace

bool onAndroid()
{
    return true;
}

std::string androidDataDir()
{
    android_app *app = GetAndroidApp();
    return app && app->activity && app->activity->internalDataPath ? app->activity->internalDataPath : "";
}

std::string androidExternalDir()
{
    android_app *app = GetAndroidApp();
    return app && app->activity && app->activity->externalDataPath ? app->activity->externalDataPath : "";
}

float screenDpi()
{
    android_app *app = GetAndroidApp();
    if ( app && app->config )
    {
        const int d = AConfiguration_getDensity( app->config );
        if ( d > 0 && d < 0xFFFE ) return static_cast<float>( d );
    }
    return 320.0f;
}

void enterImmersive()
{
    // Done on the UI thread by MainActivity.java (sticky immersive); the cut-out mode comes from the theme.
}

void setFakeSafeArea( const SafeAreaS & )
{
}

SafeAreaS safeArea()
{
    static SafeAreaS cached;
    static double    stamp = -10.0;
    if ( GetTime() - stamp < 1.0 ) return cached;
    stamp = GetTime();
    SafeAreaS s;
    JniScopeS jni;
    jobject   decor = decorView( jni );
    if ( decor )
    {
        JNIEnv   *env = jni.m_env;
        jclass    viewCls = env->GetObjectClass( decor );
        jmethodID getInsets = env->GetMethodID( viewCls, "getRootWindowInsets", "()Landroid/view/WindowInsets;" );
        jobject   ins = getInsets ? env->CallObjectMethod( decor, getInsets ) : nullptr;
        if ( !jni.failed( "getRootWindowInsets" ) && ins )
        {
            jclass insCls = env->GetObjectClass( ins );
            auto   geti = [&]( const char *name ) -> float
            {
                jmethodID m = env->GetMethodID( insCls, name, "()I" );
                if ( !m ) return env->ExceptionClear(), 0.0f;
                const jint v = env->CallIntMethod( ins, m );
                return jni.failed( name ) ? 0.0f : static_cast<float>( v );
            };
            s.m_left = geti( "getSystemWindowInsetLeft" );
            s.m_top = geti( "getSystemWindowInsetTop" );
            s.m_right = geti( "getSystemWindowInsetRight" );
            s.m_bottom = geti( "getSystemWindowInsetBottom" );
            jmethodID getCut = env->GetMethodID( insCls, "getDisplayCutout", "()Landroid/view/DisplayCutout;" );
            jobject   cut = getCut ? env->CallObjectMethod( ins, getCut ) : nullptr;
            if ( !jni.failed( "getDisplayCutout" ) && cut )
            {
                jclass cutCls = env->GetObjectClass( cut );
                auto   getc = [&]( const char *name ) -> float
                {
                    jmethodID m = env->GetMethodID( cutCls, name, "()I" );
                    if ( !m ) return env->ExceptionClear(), 0.0f;
                    const jint v = env->CallIntMethod( cut, m );
                    return jni.failed( name ) ? 0.0f : static_cast<float>( v );
                };
                s.m_left = std::max( s.m_left, getc( "getSafeInsetLeft" ) );
                s.m_top = std::max( s.m_top, getc( "getSafeInsetTop" ) );
                s.m_right = std::max( s.m_right, getc( "getSafeInsetRight" ) );
                s.m_bottom = std::max( s.m_bottom, getc( "getSafeInsetBottom" ) );
            }
        }
    }
    cached = s;
    return cached;
}

#else   // desktop

bool onAndroid()
{
    return false;
}

std::string androidDataDir()
{
    return "";
}

std::string androidExternalDir()
{
    return "";
}

float screenDpi()
{
    const float shortSide = static_cast<float>( std::max( 1, std::min( GetScreenWidth(), GetScreenHeight() ) ) );
    return shortSide / 68.0f * 25.4f;
}

void enterImmersive()
{
}

namespace
{
SafeAreaS g_fakeSafe;   // --safe-inset
}

void setFakeSafeArea( const SafeAreaS &area )
{
    g_fakeSafe = area;
}

SafeAreaS safeArea()
{
    return g_fakeSafe;
}

#endif

int deviceMemoryMb()
{
#if defined( _WIN32 )
    return 0;
#else
    const long pages = sysconf( _SC_PHYS_PAGES ), size = sysconf( _SC_PAGE_SIZE );
    return pages > 0 && size > 0 ? static_cast<int>( static_cast<long long>( pages ) * size / ( 1024 * 1024 ) ) : 0;
#endif
}

void *glFunction( const char *name )
{
#if defined( __ANDROID__ )
    // eglGetProcAddress gives the core functions only from EGL 1.5 on; libGLESv3 is linked, so dlsym finds them too.
    void *f = reinterpret_cast<void *>( eglGetProcAddress( name ) );
    return f ? f : dlsym( RTLD_DEFAULT, name );
#else
    return reinterpret_cast<void *>( glfwGetProcAddress( name ) );
#endif
}

std::string debugSwitch( const char *name )
{
#if defined( __ANDROID__ )
    char value[PROP_VALUE_MAX] = {};
    __system_property_get( ( std::string( "debug.ev." ) + name ).c_str(), value );
    return value;
#else
    std::string env = "EVERGREEN_";
    for ( const char *c = name; *c; ++c ) env += static_cast<char>( std::toupper( static_cast<unsigned char>( *c ) ) );
    const char *v = std::getenv( env.c_str() );
    return v ? v : "";
#endif
}

const char *glRendererName()
{
    using GetStringF = const unsigned char *( * )( unsigned );
    static GetStringF get = nullptr;
    if ( !IsWindowReady() ) return "";
    if ( !get ) get = reinterpret_cast<GetStringF>( glFunction( "glGetString" ) );
    const unsigned char *s = get ? get( 0x1F01 /* GL_RENDERER */ ) : nullptr;
    return s ? reinterpret_cast<const char *>( s ) : "";
}

}   // namespace evergreen
