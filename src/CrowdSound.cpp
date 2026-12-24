/**
 * @file CrowdSound.cpp
 * @brief The spectators' sounds (CrowdSound.h).
 * @author Rene Weller
 */
#include "CrowdSound.h"

#include "MathUtil.h"
#include "Music.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

bool gallerySound( SoundE s )
{
    return s == SoundE::APPLAUSE_S || s == SoundE::APPLAUSE_M || s == SoundE::APPLAUSE_L || s == SoundE::OOH ||
           s == SoundE::AWW || s == SoundE::CHEER;
}

void galleryGains( float pan, float nearness, float &l, float &r )
{
    l = r = 1.0f;
    if ( nearness <= 0.0f ) return;
    // Equal power, never quite on one side only (the ears hear round the head), quieter from afar.
    const float a = ( std::clamp( pan, -1.0f, 1.0f ) * 0.78f + 1.0f ) * Pi / 4.0f,
                level = 0.42f + 0.78f * std::clamp( nearness, 0.0f, 1.0f );
    l = std::cos( a ) * 1.41421f * level, r = std::sin( a ) * 1.41421f * level;
}

synth::Stereo jingleAlone( SoundE s, uint32_t seed )
{
    const PieceE  sting = s == SoundE::JINGLE_PAR      ? PieceE::STING_PAR
                          : s == SoundE::JINGLE_BIRDIE ? PieceE::STING_BIRDIE
                          : s == SoundE::JINGLE_EAGLE  ? PieceE::STING_EAGLE
                                                       : PieceE::STING_ACE;
    synth::Stereo out;
    out.add( renderPiece( sting, seed ), 0.0, 1.0f );
    float top = 1e-6f;
    for ( const float v : out.m_l ) top = std::max( top, std::fabs( v ) );
    for ( const float v : out.m_r ) top = std::max( top, std::fabs( v ) );
    const float k = ( s == SoundE::JINGLE_PAR ? 0.34f : 0.5f ) / top;
    for ( float &v : out.m_l ) v *= k;
    for ( float &v : out.m_r ) v *= k;
    return out;
}

}   // namespace evergreen
