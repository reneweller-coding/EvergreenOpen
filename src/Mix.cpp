/**
 * @file Mix.cpp
 * @brief The mix's levels (Mix.h).
 * @author Rene Weller
 */
#include "Mix.h"

#include "Sfx.h"

#include <cmath>

namespace evergreen
{

float soundGain( SoundE s )
{
    // Decibels against the sound as it is made (docs/AUDIO.md: why, and the measured levels).
    float db = 0.0f;
    switch ( s )
    {
    case SoundE::SPLASH:
    case SoundE::JINGLE_BIRDIE:
    case SoundE::JINGLE_ACE:
    case SoundE::FANFARE_ROUND:
    case SoundE::FOX_YIP:
    case SoundE::CHIRP:
    case SoundE::PET_HAPPY:
    case SoundE::AWW:
    case SoundE::TOAST: db = -3.0f; break;
    case SoundE::JINGLE_EAGLE:
    case SoundE::DOG_WHINE:
    case SoundE::METER_CONFIRM: db = -4.0f; break;
    case SoundE::HIT_SAND:
    case SoundE::PERFECT:
    case SoundE::HIT_FAT:   // a fat strike is a dull one, not the loudest
    case SoundE::STING_UNLOCK: db = -2.0f; break;
    case SoundE::MOTIF_BOGEY:
    case SoundE::JINGLE_PAR: db = -1.0f; break;
    case SoundE::MENU_SELECT: db = -7.0f; break;
    case SoundE::MENU_BACK: db = -6.0f; break;
    case SoundE::DOG_YIP:
    case SoundE::HEDGEHOG_HUFF: db = 3.0f; break;
    default: break;
    }
    return std::pow( 10.0f, db / 20.0f );
}

std::string mixReport()
{
    std::string out = "music " + std::to_string( MixMusic ) + "\nbed " + std::to_string( MixBed ) + "\nambience " + std::to_string( MixAmbience ) +
                      "\nvoice " + std::to_string( MixVoice ) + "\n";
    for ( int i = 0; i < static_cast<int>( SoundE::COUNT ); ++i )
        out += std::string( "sfx_" ) + soundName( static_cast<SoundE>( i ) ) + " " + std::to_string( soundGain( static_cast<SoundE>( i ) ) ) + "\n";
    return out;
}

}   // namespace evergreen
