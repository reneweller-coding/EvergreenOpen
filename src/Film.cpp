/**
 * @file Film.cpp
 * @brief The film of a run (Film.h).
 * @author Rene Weller
 */
#include "Film.h"

#include "Audio.h"
#include "Synth.h"

#include <raylib.h>
#include <rlgl.h>

#include <cstdio>
#include <string>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace evergreen
{

namespace
{
std::FILE *g_pictures = nullptr;   ///< the standard output, from filmTakeOutput() to Film::open()
}

void filmTakeOutput()
{
    std::fflush( stdout );
#ifdef _WIN32
    const int out = _dup( _fileno( stdout ) );
    if ( out < 0 ) return;
    _setmode( out, _O_BINARY );
    _dup2( _fileno( stderr ), _fileno( stdout ) );
    g_pictures = _fdopen( out, "wb" );
#else
    const int out = dup( STDOUT_FILENO );
    if ( out < 0 ) return;
    dup2( STDERR_FILENO, STDOUT_FILENO );
    g_pictures = fdopen( out, "wb" );
#endif
}

Film::~Film()
{
    if ( m_pictures ) std::fclose( m_pictures );
    if ( m_sound ) std::fclose( m_sound );
}

bool Film::open( const std::string &sound )
{
    m_pictures = g_pictures;
    g_pictures = nullptr;
    m_sound = m_pictures ? std::fopen( sound.c_str(), "wb" ) : nullptr;
    return m_pictures && m_sound;
}

void Film::frame( Audio &audio )
{
    const int      w = GetRenderWidth(), h = GetRenderHeight();
    unsigned char *pixels = rlReadScreenPixels( w, h );
    const bool     fine = std::fwrite( pixels, 4, static_cast<size_t>( w ) * h, m_pictures ) == static_cast<size_t>( w ) * h;
    MemFree( pixels );
    constexpr unsigned Samples = static_cast<unsigned>( synth::Rate / 60 );
    static_assert( synth::Rate % 60 == 0 );
    std::vector<float> mix( Samples * 2, 0.0f );
    audio.pull( mix.data(), Samples );
    std::fwrite( mix.data(), sizeof( float ), mix.size(), m_sound );
    if ( !fine )   // whoever reads has gone
    {
        std::fclose( m_pictures );
        m_pictures = nullptr;
    }
}

}   // namespace evergreen
