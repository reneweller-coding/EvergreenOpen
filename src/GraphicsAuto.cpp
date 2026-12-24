/**
 * @file GraphicsAuto.cpp
 * @brief The graphics level nobody chose (GraphicsAuto.h).
 * @author Rene Weller
 */
#include "GraphicsAuto.h"

#include <algorithm>
#include <initializer_list>

namespace evergreen
{

namespace
{

constexpr float Stretch = 3.0f;   ///< seconds watched at a time

/** @return the name holds one of the words */
bool holds( const std::string &name, std::initializer_list<const char *> words )
{
    return std::any_of( words.begin(), words.end(), [&]( const char *w ) { return name.find( w ) != std::string::npos; } );
}

/** @return no GPU at all: the processor draws */
bool software( const std::string &gpu )
{
    return holds( gpu, { "llvmpipe", "softpipe", "SwiftShader", "GDI Generic", "Basic Render" } );
}

}   // namespace

bool integratedGpu( const std::string &gpu )
{
    if ( software( gpu ) ) return true;
    if ( holds( gpu, { "Intel" } ) ) return !holds( gpu, { "Arc(TM) A", "Arc(TM) B", "Arc A", "Arc B" } );   // the Arc cards
    // AMD's: "AMD Radeon(TM) Graphics", "AMD Radeon(TM) Vega 8 Graphics", "AMD Radeon 780M Graphics"; Mesa adds the chip in brackets.
    if ( !holds( gpu, { "Radeon" } ) || holds( gpu, { "Radeon RX", "Radeon(TM) RX", "Radeon Pro", "Radeon(TM) Pro", "RX Vega", "Vega 56", "Vega 64" } ) ) return false;
    return holds( gpu, { "Radeon(TM) Graphics", "Radeon Graphics", "Vega", "610M", "660M", "680M", "740M", "760M", "780M", "840M", "860M", "880M", "890M" } );
}

int graphicsGuess( const std::string &gpu )
{
    if ( software( gpu ) ) return 0;
    if ( holds( gpu, { "Intel" } ) && holds( gpu, { "HD Graphics" } ) ) return 0;   // "HD" and "UHD": a fifth to a half of the Deck's speed
    if ( integratedGpu( gpu ) ) return 1;
    if ( holds( gpu, { "GeForce GT ", "GeForce MX", "GeForce 6", "GeForce 7", "GeForce 8", "GeForce 9", "GTX 6", "GTX 7", "Radeon R5", "Radeon R7", "Radeon HD" } ) )
        return 1;
    return 2;
}

float sceneScale( int level, int height, float most )
{
    const float lines = level <= 0 ? 648.0f : 900.0f;
    const float own = level >= 2 ? 1.0f : lines / static_cast<float>( std::max( height, 1 ) );
    return std::clamp( std::min( own, most ), 0.25f, 1.0f );
}

void GraphicsWatch::frame( float seconds, float wanted )
{
    if ( seconds <= 0.0f || seconds > 0.25f ) return;   // a hitch, a dragged window: not the machine's pace
    m_wanted = wanted;
    m_time += seconds;
    ++m_frames;
    if ( m_time < Stretch ) return;
    const float share = static_cast<float>( m_frames ) / m_time / std::max( m_wanted, 1.0f );
    ++m_seen;
    if ( share < 0.75f ) ++m_slow;   // 45 of 60
    if ( share < 0.45f ) ++m_bad;    // 27 of 60
    m_time = 0.0f;
    m_frames = 0;
}

int GraphicsWatch::verdict()
{
    // Most of what was seen, and at least twice: something else may have kept the machine busy for a moment.
    const int out = m_bad >= 2 && m_bad * 2 > m_seen ? 2 : m_slow >= 2 && m_slow * 2 > m_seen ? 1 : 0;
    *this = GraphicsWatch{};
    return out;
}

}   // namespace evergreen
